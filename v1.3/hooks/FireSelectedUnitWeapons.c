/*
 * FireSelectedUnitWeapons @ 0x44f290 - COMBAT's selected unit fires weapon
 * `slot` at its target (unit +0xc); slot < 0 picks one with ChooseWeaponToFire
 * (none: `voice` set makes the viewing player hear 0x18a/0x18b). The target
 * may then return fire (TryTargetReturnFire, a 50% roll). Called by
 * HandleWeaponSelectInput (weapon buttons), HandlePlayerMapClick and
 * AIAttackTarget. Returns FireUnitWeapon's result.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_NoReturnFireBait is on. In single player the original rolls whether
 * the shot comes before or after the return fire and whether the target
 * returns fire, and ignores whether the shot happened - so clicking a weapon
 * that can't fire (recharging, reloading, no ammo or energy) is a free 50%
 * roll for the enemy to waste a shot back. Network games already return fire
 * only after a shot that happened. With the switch on, single player keeps
 * its two rolls and their order, but the target returns fire only for a shot
 * that happens: after the shot, FireUnitWeapon's result; before it,
 * CheckWeaponCanFire for the weapon (FireUnitWeapon's own first test).
 * That test covers energy too (reason 7: reactor + battery < the weapon's
 * energy per shot, AI exempt), the same amount and pool FireUnitWeapon's
 * TryUnitSpendEnergy then spends, so it can't fail after the test passes.
 */
#include "community.h"

/* COMBAT fields */
#define COMBAT_SELECTED(c)  (*(BYTE **)((BYTE *)(c) + 0x038))   /* selected unit or NULL */
#define COMBAT_NETWORK(c)   (*(int *)((BYTE *)(c) + 0x2c2))     /* network game */
#define COMBAT_HUMAN(c)     (*(int *)((BYTE *)(c) + 0x992))     /* active player is human */
#define COMBAT_EVAL(c)      ((BYTE *)(c) + 0x9a6)               /* weapon evaluation context */
#define COMBAT_EVAL_A85(c, i) (*(int *)((BYTE *)(c) + 0xa85 + (i) * 0x6e))  /* per-weapon eval flag */

/* g_units entry fields */
#define UNIT_ID(u)          (*(int *)((u) + 0x00))
#define UNIT_PLAYER(u)      (*(int *)((u) + 0x08))
#define UNIT_TARGET(u)      (*(int *)((u) + 0x0c))
#define UNIT_ALIVE(u)       ((u)[0x88])                         /* pilot alive */

#define POPUP_WEAPONS       2
#define VOICE_CANT_FIRE     0x18a                               /* +1: no weapon eval clear */
#define WEAPON_SLOTS        8

static BOOL CanAct(const BYTE *unit)
{
    return unit != NULL && UNIT_ALIVE(unit) && !UNIT_REMOVED(unit);
}

static int FireSelected(Combat *combat, int slot)
{
    BYTE *unit = COMBAT_SELECTED(combat);

    if (!CanAct(unit))
        return 0;
    return FireUnitWeapon(combat, unit, UNIT_TARGET(unit), slot, -1);
}

/* MOD_NoReturnFireBait: would FireUnitWeapon get past its can-fire test? */
static BOOL ShotCanHappen(Combat *combat, int slot)
{
    BYTE *unit = COMBAT_SELECTED(combat);
    Shot shot;

    if (!CanAct(unit) || UNIT_TARGET(unit) == 0)
        return FALSE;
    BuildTargetingInfo(combat, &shot, UNIT_ID(unit), UNIT_TARGET(unit));
    EvaluateAllWeapons(COMBAT_EVAL(combat), &shot, 0);
    return CheckWeaponCanFire(COMBAT_EVAL(combat), slot) == 0;
}

static int __cdecl FireSelectedUnitWeapons_Port(Combat *combat, int slot, int voice)
{
    BYTE *unit;
    DWORD returns, after;
    int result = 0, i;

    if (COMBAT_HUMAN(combat))
        ShowBattlePopup(combat, POPUP_WEAPONS);
    if (slot < 0) {
        Shot shot;

        unit = COMBAT_SELECTED(combat);
        if (!CanAct(unit) || UNIT_TARGET(unit) == 0)
            return 0;
        BuildTargetingInfo(combat, &shot, UNIT_ID(unit), UNIT_TARGET(unit));
        slot = ChooseWeaponToFire(COMBAT_EVAL(combat), &shot, 0, 0);
        if (slot < 0) {
            if (UNIT_PLAYER(unit) == combat->player && voice) {
                BOOL anyClear = FALSE;

                for (i = 0; i < WEAPON_SLOTS; i++)
                    if (COMBAT_EVAL_A85(combat, i) == 0) {
                        anyClear = TRUE;
                        break;
                    }
                PlayVoiceMessage(VOICE_CANT_FIRE + !anyClear, 0);
            }
            return 0;
        }
    }

    if (COMBAT_NETWORK(combat)) {
        returns = LFSR_Advance(g_spawnRng) % 2;
        if (!FireSelected(combat, slot))
            return 0;
        for (i = 0; i < (int)returns; i++)
            TryTargetReturnFire(combat);
        return 1;
    }

    /* single player: does the target return fire, and does the shot come first? */
    returns = LFSR_Advance(g_spawnRng) % 2;
    after = LFSR_Advance(g_spawnRng) % 2;
    if (after)
        result = FireSelected(combat, slot);
    if (MOD_NoReturnFireBait && !(after ? result != 0 : ShotCanHappen(combat, slot)))
        returns = 0;
    for (i = 0; i < (int)returns; i++)
        TryTargetReturnFire(combat);
    if (!after)
        result = FireSelected(combat, slot);
    return result;
}

DEFINE_HOOK(FireSelectedUnitWeapons, 0x44f290, "\x53\x56\x57\x55\x89\xE5\x81\xEC\xBC\x00\x00\x00",
            FireSelectedUnitWeapons_Port);
