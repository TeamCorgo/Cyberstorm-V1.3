/*
 * FireUnitWeapon @ 0x452980 - one attack of `unit`'s weapon `slot` at
 * `target` (a hex or unit; 0 = none). Checks the weapon can fire (a refusal
 * voices its reason to the owner), turns an idle unit to face the target,
 * pays the weapon's energy, rolls the hit (`chance` >= 0 overrides the
 * expected hit chance and the energy/can-fire refusals, used for network and
 * replayed shots), queues the shot for the network, plays the attack and
 * applies its damage, and gives the pilot XP. Returns 1 when it fired.
 *
 * A hit lands on the target (a unit: scattered over it) and damages the hexes
 * around it (Combat_ApplyAreaDamage). A miss is scattered around the target
 * by range and hit chance; only a weapon with 2+ blast rings or missExplodes
 * damages where it lands, every other miss is carried on past the target
 * (+10% + 500) and hits nothing.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_MissesHitWhereTheyLand is on: then every miss lands where it is
 * scattered and damages that hex, as missiles already do (the weapon's
 * stats are not changed; hooks\Combat_ApplyAreaDamage.c drops the hit sound
 * when such a shot lands on an empty hex).
 *
 * MOD_StopWhenShot: a reaction (opportunity) fire hit on a unit walking its
 * path stops it at the hex it just entered, the way spotting an enemy does
 * (OnActorEnteredCell sets the same stop flag). Reaction fire is a shot by a
 * player other than the one whose turn it is, at a walking unit of the
 * current player (TriggerReactionFire, called by UpdateSpriteStateMachine
 * just before it reads the flag).
 */
#include <string.h>
#include "community.h"

/* COMBAT fields */
#define COMBAT_FLAGS(c)         (*(BYTE *)((BYTE *)(c) + 0x2c))      /* = refreshFlags */
#define COMBAT_SELECTED(c)      (*(BYTE **)((BYTE *)(c) + 0x38))     /* selected unit or NULL */
#define COMBAT_TARGET_HERC(c)   ((BYTE *)(c) + 0x80)                 /* copy of the target's herc */
#define COMBAT_TARGET_HERC_SIZE 0x10b
#define COMBAT_NETWORK(c)       (*(int *)((BYTE *)(c) + 0x2c2))      /* network game */
#define COMBAT_TURN_PLAYER(c)   (*(int *)((BYTE *)(c) + 0x97e))      /* whose turn it is */
#define COMBAT_AI_PLAYER(c)     (*(int *)((BYTE *)(c) + 0x98a))      /* pays no weapon energy */
#define COMBAT_EVAL(c)          ((BYTE *)(c) + 0x9a6)                /* weapon evaluation (evalCtx) */
#define COMBAT_HIT_CHANCE(c, s) (*(DWORD *)((BYTE *)(c) + 0xa91 + (s) * 0x6e))  /* expected hit %, by slot */

/* g_units entry fields */
#define UNIT_ID(u)              (*(int *)(u))
#define UNIT_PLAYER(u)          (*(int *)((u) + 0x08))
#define UNIT_ORDER(u)           (*(int *)((u) + 0x0c))               /* cleared when the target is done */
#define UNIT_HERC(u)            (*(BYTE **)((u) + 0x18))
#define UNIT_PILOT(u)           (*(void **)((u) + 0x1c))
#define UNIT_SPRITE(u)          ((u) + 0x20)
#define UNIT_SPRITE_SIZE        0x68
#define UNIT_FACING(u)          (*(int *)((u) + 0x46))
#define UNIT_SCREEN(u)          ((const int *)((u) + 0x4a))          /* x, y on screen */
#define UNIT_HEIGHT(u)          (*(int *)((u) + 0x67))
#define UNIT_STOP(u)            ((u)[0x56])                          /* sprite +0x36: 3 = stop at this hex */
#define UNIT_ALIVE(u)           ((u)[0x88])                          /* pilot alive */
#define UNIT_ANIM_WALKING       4
#define STOP_AT_HEX             3
#define SPRITE_CELL(s)          (*(int *)((s) + 0x22))               /* = unit +0x42: its hex */

/* herc weapon slot counters (+0x69 + slot x 8): shots fired (up to 250), ammo */
#define HERC_SHOTS(h, s)        ((h)[0x69 + (s) * 8 + 3])
#define HERC_AMMO(h, s)         (*(int *)((h) + 0x69 + (s) * 8 + 4))

#define FACING_STEP             0x2aaaaabc      /* hex direction -> unit facing angle */
#define SCATTER_ANGLE_STEP      0xb60b61
#define CMD_PILOT_XP            0x6e            /* BiodermDoCommand: XP for a skill */
#define CMD_PILOT_STRESS        0x6f
#define POPUP_FIRING            0
#define POPUP_MISSED            1
#define POPUP_DAMAGE            2

/* unit sprite states the unit is at rest in (it turns to face the target) */
static BOOL AtRest(const BYTE *unit)
{
    switch (UNIT_ANIM(unit)) {
    case 1: case 7: case 0x0e: case 0x11: case 0x12:
        return TRUE;
    }
    return FALSE;
}

/* MOD_StopWhenShot: a reaction fire shot at the moving player's walking unit */
static BOOL IsReactionFireAtWalker(Combat *combat, const BYTE *unit, const BYTE *victim)
{
    return victim != NULL && UNIT_ANIM(victim) == UNIT_ANIM_WALKING &&
           UNIT_PLAYER(victim) == COMBAT_TURN_PLAYER(combat) &&
           UNIT_PLAYER(unit) != COMBAT_TURN_PLAYER(combat) && IsCurrentPlayerLocal(combat);
}

/* the weapon's miss still damages where it lands */
static BOOL MissExplodes(const Weapon *weapon)
{
    return weapon->blast > 1 || weapon->missExplodes || MOD_MissesHitWhereTheyLand;
}

static int __cdecl FireUnitWeapon_Port(Combat *combat, BYTE *unit, int target, int slot, int chance)
{
    Shot shot;
    BYTE sprite[UNIT_SPRITE_SIZE];
    BYTE stats[0x48];
    const Weapon *weapon;
    BYTE *victim, *herc;
    DWORD seed, hitChance;
    int reason, dir, shooterCell, hit;
    int muzzle[2], from[2], to[2], aim[2], pos[2];

    if (target == 0)
        return 0;
    if (unit == NULL || !UNIT_ALIVE(unit))
        return 0;

    BuildTargetingInfo(combat, &shot, UNIT_ID(unit), target);
    victim = GetActorById(shot.dst.unitId);
    seed = *g_spawnRng;
    *HIT_RNG = seed;
    EvaluateAllWeapons(COMBAT_EVAL(combat), &shot, 0);
    reason = CheckWeaponCanFire(COMBAT_EVAL(combat), slot);
    if (reason != 0 && chance < 0) {
        if (combat->player == UNIT_PLAYER(unit))
            PlayVoiceMessage(FIRE_VOICE[reason], 0);
        return 0;
    }

    dir = AngleToHexDirection(Vec2_ComputeBearing(&shot.src.x, &shot.dst.x));
    if (AtRest(unit) && (int)((DWORD)dir * FACING_STEP) != UNIT_FACING(unit)) {
        SetActorFacing(unit, dir);
        COMBAT_FLAGS(combat) |= 4;
    }

    weapon = GetHercSlotEffectiveStats(UNIT_HERC(unit), slot + SLOT_FIRST_WEAPON, stats);
    if (UNIT_PLAYER(unit) != COMBAT_AI_PLAYER(combat) &&
        !TryUnitSpendEnergy(combat, unit, *(const int *)((const BYTE *)weapon + 0x2b)) && chance < 0)
        return 0;

    if (victim != NULL)
        memcpy(COMBAT_TARGET_HERC(combat), UNIT_HERC(victim), COMBAT_TARGET_HERC_SIZE);
    if (combat->player == UNIT_PLAYER(unit)) {
        InvalidateWeaponsPopup(WEAPONS_POPUP);
        SetWeaponsPopupTarget(WEAPONS_POPUP, POPUP_FIRING, 0, 0);
    }

    herc = UNIT_HERC(unit);
    HERC_SHOTS(herc, slot) += HERC_SHOTS(herc, slot) != 250;
    HERC_AMMO(herc, slot) -= HERC_AMMO(herc, slot) != 0;

    hitChance = COMBAT_HIT_CHANCE(combat, slot);
    if (chance >= 0)
        hitChance = (DWORD)chance;
    hit = LFSR_Advance(HIT_RNG) % 100 < hitChance;
    if (COMBAT_NETWORK(combat) && IsCurrentPlayerLocal(combat))
        QueueActionFireWeapon(NET_ACTION_QUEUE, shot.src.unit, shot.dst.mapIndex, (BYTE)slot,
                              seed, hitChance);

    /* the shot leaves from the weapon's muzzle on the shooter's sprite */
    memcpy(sprite, UNIT_SPRITE(unit), UNIT_SPRITE_SIZE);
    ProjectSpriteToScreen(sprite, TERRAIN_VIEW);
    GetWeaponMuzzleScreenPos(sprite, muzzle, slot, GetHercSlotItemRecord(UNIT_HERC(unit), 0, -1),
                             TERRAIN_VIEW);
    shooterCell = SPRITE_CELL(sprite);
    Render_DrawScene(combat);
    Render_UpdateCombatHUD(combat);
    if (victim != NULL)
        RecordLastAttacker(MISSION, unit, victim);

    if (hit) {
        BiodermDoCommand(UNIT_PILOT(unit), CMD_PILOT_XP, ((const signed char *)weapon)[0x28],
                         g_worldXpRate * 40 / 100, 0);
        BiodermDoCommand(UNIT_PILOT(unit), CMD_PILOT_STRESS, 0x28, 0, 0);

        /* a unit is hit somewhere on its sprite, a hex in its middle */
        aim[0] = 0;
        aim[1] = 0;
        if (victim != NULL) {
            int half;

            aim[0] = UNIT_SCREEN(victim)[0];
            aim[1] = UNIT_SCREEN(victim)[1];
            half = combat->zoom / 2;
            aim[0] += (int)(LFSR_Advance(COMBAT_RNG) % (DWORD)combat->zoom) - half;
            half = combat->zoom / 2;
            aim[1] += (int)(LFSR_Advance(COMBAT_RNG) % (DWORD)combat->zoom) - half;
            aim[1] -= UNIT_HEIGHT(victim) / 5;
        } else {
            WorldToScreen(TERRAIN_VIEW, aim, &shot.dst.x);
        }
        to[0] = aim[0];
        to[1] = aim[1];
        from[0] = muzzle[0];
        from[1] = muzzle[1];
        Combat_SpawnProjectile(combat, from, to, weapon, slot, &shot, &shot.dst.x, 1);
        Combat_ApplyAreaDamage(combat, shot.dst.mapIndex, shooterCell, weapon);
        if (UNIT_PLAYER(unit) == combat->player)
            SetWeaponsPopupTarget(WEAPONS_POPUP, POPUP_DAMAGE, AREA_DAMAGE->result[0],
                                  AREA_DAMAGE->result[1]);
        if (victim != NULL && UNIT_PLAYER(victim) == combat->player)
            SetUnitReportTarget(UNIT_REPORT, unit, AREA_DAMAGE->result[0], AREA_DAMAGE->result[1]);
        if (MOD_StopWhenShot && IsReactionFireAtWalker(combat, unit, victim))
            UNIT_STOP(victim) = STOP_AT_HEX;
    } else {
        int dist, angle, f, spread, cell;

        BiodermDoCommand(UNIT_PILOT(unit), CMD_PILOT_XP, ((const signed char *)weapon)[0x28],
                         g_worldXpRate * 20 / 100, 0);
        BiodermDoCommand(UNIT_PILOT(unit), CMD_PILOT_STRESS, 0x0f, 0, 0);
        if (UNIT_PLAYER(unit) == combat->player)
            SetWeaponsPopupTarget(WEAPONS_POPUP, POPUP_MISSED, 0, 0);
        if (victim != NULL && UNIT_PLAYER(victim) == combat->player)
            SetUnitReportTarget(UNIT_REPORT, unit, -1, -1);

        /* scatter: wider the lower the hit chance */
        dist = ApproxDistance(shot.dst.x - shot.src.x, shot.dst.y - shot.src.y);
        angle = Vec2_ComputeBearing(&shot.src.x, &shot.dst.x);
        f = (int)((100 - hitChance) << 8) / 100;
        if (f < 1)
            f = 0;
        else if (f >= 0x100)
            f = 0x100;
        spread = (dist / 10) * f >> 8;
        spread += dist / 20;
        dist += RandomRange(HIT_RNG, -spread, spread);
        spread = (f * 15 >> 8) + 5;
        angle = (int)((DWORD)angle + (DWORD)RandomRange(HIT_RNG, -spread, spread) * SCATTER_ANGLE_STEP);
        if (!MissExplodes(weapon))
            dist += dist / 10 + 500;

        PolarToVector(pos, dist, angle);
        pos[0] += shot.src.x;
        pos[1] += shot.src.y;
        cell = WorldToHexCell(HEX_MAP, pos);
        WorldToScreen(TERRAIN_VIEW, aim, pos);
        to[0] = aim[0];
        to[1] = aim[1];
        from[0] = muzzle[0];
        from[1] = muzzle[1];
        Combat_SpawnProjectile(combat, from, to, weapon, slot, &shot, pos, 0);

        if (MissExplodes(weapon) && cell != 0) {
            Combat_ApplyAreaDamage(combat, cell, shooterCell, weapon);
            if (AREA_DAMAGE->result[0] != 0 || AREA_DAMAGE->result[1] != 0) {
                if (combat->player == UNIT_PLAYER(unit))
                    SetWeaponsPopupTarget(WEAPONS_POPUP, POPUP_DAMAGE, AREA_DAMAGE->result[0],
                                          AREA_DAMAGE->result[1]);
                if (victim != NULL && UNIT_PLAYER(victim) == combat->player)
                    SetUnitReportTarget(UNIT_REPORT, unit, AREA_DAMAGE->result[0],
                                        AREA_DAMAGE->result[1]);
            }
        }
    }

    if (victim != NULL && UNIT_PLAYER(victim) == combat->player)
        BindUnitReportActor(UNIT_REPORT, victim);
    /* a target that's off the map or wrecked: the order ends */
    if (victim != NULL && !(!UNIT_REMOVED(victim) && UNIT_ANIM(victim) != UNIT_WRECK))
        UNIT_ORDER(unit) = 0;
    if (unit == COMBAT_SELECTED(combat))
        COMBAT_FLAGS(combat) |= 0x10;
    return 1;
}

DEFINE_HOOK(FireUnitWeapon, 0x452980, "\x53\x56\x57\x55\x89\xE5\x81\xEC\xC0\x01\x00\x00",
            FireUnitWeapon_Port);
