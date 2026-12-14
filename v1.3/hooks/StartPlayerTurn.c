/*
 * StartPlayerTurn @ 0x44fa30 - begins the current player's turn (UpdateBattleSim
 * phase 0, UpdateBattlePlayerInput, FinishMissionWithOutcome): life support
 * wounds, per-unit turn upkeep (HercTurnUpdate, free action, shields, bonus
 * income, leadership), then camera, selection, fog and the popup / menu state
 * for the player type.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_PersistentWrecks is on. Destroyed units and bases are never freed: they
 * stay in the unit table as wrecks (UNIT_ANIM 0x11, no longer on any hex), and
 * the original takes them off the map here by setting UNIT_REMOVED, which every
 * unit list skips. So a wreck lasts until the next player's turn starts. With
 * the switch on, wrecks keep UNIT_REMOVED clear and stay drawn for the rest of
 * the battle, except Verminus wrecks, which go as before; unpiloted Cybrids
 * that are not wrecks are still removed. Every unit loop already treats a
 * wreck as dead (UNIT_ANIM or pilot checks), as it must for the turn the unit
 * died in. hooks\UpdateActorCellOccupancy.c keeps a
 * loaded save from putting the wrecks back on their hexes, and
 * hooks\DestroyActor.c hides a new wreck on a hex that already shows one.
 */
#include <string.h>
#include "community.h"

/* COMBAT fields */
#define COMBAT_POPUP_PREV(c)    (*(int *)((BYTE *)(c) + 0x14))
#define COMBAT_POPUP(c)         (*(int *)((BYTE *)(c) + 0x18))
#define COMBAT_POPUP_NEXT(c)    (*(int *)((BYTE *)(c) + 0x1c))
#define COMBAT_POPUP_LAST(c)    (*(int *)((BYTE *)(c) + 0x20))   /* reopened for a human */
#define COMBAT_NETWORK(c)       (*(int *)((BYTE *)(c) + 0x2c2))
#define COMBAT_NO_ENEMY_SEEN(c) (*(int *)((BYTE *)(c) + 0x2c6))
#define COMBAT_PLAYER_TYPE_OF(c, id) (*(int *)((BYTE *)(c) + ((id) - 1) * 0xbc + 0x2de))
#define COMBAT_PLAYER_REC(c)    (*(BYTE **)((BYTE *)(c) + 0x97a))  /* current player's record */
#define COMBAT_PLAYER_ID(c)     (*(int *)((BYTE *)(c) + 0x97e))
#define COMBAT_PLAYER_TYPE(c)   (*(int *)((BYTE *)(c) + 0x982))
#define COMBAT_HOTSEAT(c)       (*(int *)((BYTE *)(c) + 0x10f1))
#define COMBAT_CAMERA(c)        ((BYTE *)(c) + 0xf95)              /* 8 dwords, view set up from it */
#define COMBAT_CAMERA_HOME(c)   ((BYTE *)(c) + 0xfb5)              /* restored at turn start */

/* player record fields */
#define PLAYER_INCOME(p)        (*(int *)((p) + 0x08))
#define PLAYER_LAST_UNIT(p)     (*(int *)((p) + 0x0c))             /* unit id selected last turn */

/* player types */
#define PLAYER_EMPTY            0
#define PLAYER_HUMAN            1
#define PLAYER_REMOTE           2
#define PLAYER_COMPUTER         3
#define PLAYER_REMOTE_COMPUTER  5

/* g_units entry fields */
#define UNIT_OWNER(u)           (*(int *)((u) + 0x08))
#define UNIT_HERC(u)            (*(BYTE **)((u) + 0x18))
#define UNIT_PILOT(u)           (*(BYTE **)((u) + 0x1c))
#define UNIT_FACING(u)          ((u)[0x26])
#define UNIT_SPRITE_TYPE(u)     (*(WORD *)((u) + 0x2c))            /* chassis id */
#define UNIT_CELL(u)            (*(int *)((u) + 0x42))
#define UNIT_WOUNDED(u)         ((u)[0x87])
#define UNIT_ALIVE(u)           ((u)[0x88])                        /* pilot alive */
#define UNIT_FREEUSED(u)        ((u)[0x8d])                        /* free action used */

#define HERC_REACTOR_COND(h)    ((h)[0x3b])                        /* reactor condition % */

/* life support (slot 10) wound per turn while damaged / destroyed: WorldRecord +0x17 / +0x18 */
#define SLOT_LIFE_SUPPORT       10
#define g_lifeWoundDamaged      GAME_VAR(0x4c924b, BYTE)
#define g_lifeWoundDestroyed    GAME_VAR(0x4c924c, BYTE)
#define WOUND_MAX               9999

#define ACCESSORY_BONUS         7                                  /* team hit bonus device */
#define BONUS_INCOME(rec)       (*(int *)((BYTE *)(rec) + 0x23))

#define CHASSIS_CYBRID_FIRST    9                                  /* Verminus */
#define CHASSIS_CYBRID_LAST     0x11

#define MSG_LIFE_SUPPORT        0x4b5
#define MSG_PILOT_DIED          0x4b7
#define BIODERM_ALIVE           1
#define BIODERM_CMD_LEAD        0x6f
#define POPUP_WAITING           7

/* MOD_PersistentWrecks: a wreck stays on the map, except a Verminus (by its
   chassis, not its sprite type, which chassis.csv can change) */
static BOOL KeepWreck(BYTE *unit)
{
    return MOD_PersistentWrecks && GetHercChassisId(UNIT_HERC(unit)) != CHASSIS_VERMINUS;
}

/* menu state: single player 10/11, network or hotseat/MP game modes 13/14 */
static int MenuState(Combat *c, BOOL human)
{
    BOOL multi = COMBAT_NETWORK(c) != 0 || g_gameMode == 2 || g_gameMode == 3;

    return (multi ? 0xd : 0xa) + !human;
}

static void __cdecl StartPlayerTurn_Port(Combat *c)
{
    BYTE *unit;
    DWORD before, after;
    int wound, eff, slot;

    if (COMBAT_PLAYER_TYPE_OF(c, COMBAT_PLAYER_ID(c)) == PLAYER_EMPTY) {
        RequestEndTurn(c);
        return;
    }
    PLAYER_INCOME(COMBAT_PLAYER_REC(c)) = 0;
    ApplyMissionVisibilityLimits(c);
    StartTurnAlarm(c, 0);

    for (unit = FindOwnedActorFirst(COMBAT_PLAYER_ID(c)); unit != NULL;
         unit = FindOwnedActorAfter(unit, COMBAT_PLAYER_ID(c))) {
        eff = GetHercSlotEffectiveness(UNIT_HERC(unit), SLOT_LIFE_SUPPORT);
        wound = 0;
        if (eff == 0)
            wound = g_lifeWoundDestroyed;
        else if (eff < 100)
            wound = g_lifeWoundDamaged;
        if (wound >= 0xff)
            wound = WOUND_MAX;
        if (wound != 0)
            InflictBiodermWound(c, unit, wound, MSG_LIFE_SUPPORT);
    }

    for (unit = FindOwnedActorFirst(COMBAT_PLAYER_ID(c)); unit != NULL;
         unit = FindOwnedActorAfter(unit, COMBAT_PLAYER_ID(c))) {
        UNIT_WOUNDED(unit) = 0;
        before = GetBiodermStatusFlags(UNIT_PILOT(unit));
        HercTurnUpdate(UNIT_HERC(unit), UNIT_PILOT(unit));
        after = GetBiodermStatusFlags(UNIT_PILOT(unit));
        if ((before & BIODERM_ALIVE) && !(after & BIODERM_ALIVE))
            HandlePilotDeath(c, unit, MSG_PILOT_DIED, 1);
        UNIT_FREEUSED(unit) = HERC_REACTOR_COND(UNIT_HERC(unit)) != 100;
        DistributeShieldStrength(UNIT_HERC(unit), UNIT_FACING(unit));
        slot = FindHercAccessoryOfType(UNIT_HERC(unit), ACCESSORY_BONUS, 1);
        if (slot != 0)
            PLAYER_INCOME(COMBAT_PLAYER_REC(c)) +=
                BONUS_INCOME(GetHercSlotItemRecord(UNIT_HERC(unit), slot, -1));
        if (GetBiodermStatusFlags(UNIT_PILOT(unit)) & BIODERM_ALIVE) {
            ApplyNearbyLeadershipBonus(c, unit);
            BiodermDoCommand(UNIT_PILOT(unit), BIODERM_CMD_LEAD, 0x28, 0, 0);
        }
    }

    /* take wrecks and unpiloted Cybrids off the map (wrecks stay with the switch on) */
    for (unit = GetFirstActor(); unit != NULL; unit = GetNextActor(unit)) {
        BOOL wreck = UNIT_ANIM(unit) == UNIT_WRECK;
        BOOL keep = wreck && KeepWreck(unit);

        if (wreck && !keep)
            UNIT_REMOVED(unit) = 1;
        if (UNIT_SPRITE_TYPE(unit) >= CHASSIS_CYBRID_FIRST &&
            UNIT_SPRITE_TYPE(unit) <= CHASSIS_CYBRID_LAST && !UNIT_ALIVE(unit) && !keep)
            UNIT_REMOVED(unit) = 1;
    }
    ClearCellOverlayMarks(HEX_MAP);

    if (COMBAT_PLAYER_TYPE(c) != PLAYER_COMPUTER && COMBAT_PLAYER_TYPE(c) != PLAYER_REMOTE_COMPUTER) {
        memcpy(COMBAT_CAMERA(c), COMBAT_CAMERA_HOME(c), 8 * sizeof(DWORD));
        SetupTerrainView(TERRAIN_VIEW, COMBAT_CAMERA(c), 0);
        unit = BuildUnitSelectionCycle(PLAYER_LAST_UNIT(COMBAT_PLAYER_REC(c)));
        if (unit == NULL || UNIT_OWNER(unit) != COMBAT_PLAYER_ID(c))
            FindOwnedActorFirst(COMBAT_PLAYER_ID(c));     /* result unused, as in the original */
        SelectBattleUnit(c, BuildUnitSelectionCycle(PLAYER_LAST_UNIT(COMBAT_PLAYER_REC(c))));
        UpdatePlayerFogOfWar(c, 0);
    }

    switch (COMBAT_PLAYER_TYPE(c)) {
    case PLAYER_HUMAN:
        RedrawBattleFrame(c);
        RebuildUnitsMenu(c, 1);
        COMBAT_POPUP(c) = 0;
        COMBAT_POPUP_PREV(c) = 0;
        COMBAT_POPUP_NEXT(c) = COMBAT_POPUP(c);
        ShowBattlePopup(c, COMBAT_POPUP_LAST(c));
        if (COMBAT_NETWORK(c) != 0 || COMBAT_HOTSEAT(c) != 0) {
            RestoreAndFocusMainWindow();
            BroadcastTurnTimeLimit(MP_SETUP_NET);
            StartTurnAlarm(c, 1);
        }
        ShowTurnStartScreen(c);
        SetMenuStateForScreen(MenuState(c, TRUE));
        break;
    case PLAYER_REMOTE:
    case PLAYER_REMOTE_COMPUTER:
        RedrawBattleFrame(c);
        SetMenuStateForScreen(MenuState(c, FALSE));
        COMBAT_POPUP(c) = 0;
        COMBAT_POPUP_NEXT(c) = COMBAT_POPUP(c);
        ShowBattlePopup(c, POPUP_WAITING);
        ApplyMissionVisibilityLimits(c);
        break;
    case PLAYER_COMPUTER:
        RedrawBattleFrame(c);
        StartMissionTurnChecks(MISSION);
        SetMenuStateForScreen(MenuState(c, FALSE));
        COMBAT_POPUP(c) = 0;
        COMBAT_POPUP_NEXT(c) = COMBAT_POPUP(c);
        ShowBattlePopup(c, POPUP_WAITING);
        break;
    }

    /* a human sees no enemy unit: +0x2c6 = 1 */
    if (COMBAT_PLAYER_TYPE(c) == PLAYER_HUMAN) {
        COMBAT_NO_ENEMY_SEEN(c) = 1;
        for (unit = GetFirstActor(); unit != NULL; unit = GetNextActor(unit)) {
            if (UNIT_ANIM(unit) != UNIT_WRECK && UNIT_OWNER(unit) != c->player &&
                g_hexVisibility[UNIT_CELL(unit)] != 0) {
                COMBAT_NO_ENEMY_SEEN(c) = 0;
                return;
            }
        }
    } else {
        COMBAT_NO_ENEMY_SEEN(c) = 0;
    }
}

DEFINE_HOOK(StartPlayerTurn, 0x44fa30, "\x53\x56\x57\x55\x89\xE5",
            StartPlayerTurn_Port);
