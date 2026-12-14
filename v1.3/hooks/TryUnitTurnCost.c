/*
 * TryUnitTurnCost @ 0x44e360 - pays for one facing step (rotate left/right in
 * the move popup, HandleMovePopupCommand) of COMBAT's selected unit: `cost` is
 * the chassis turn cost (+0x27d). Returns 1 when the turn may happen.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_RotateUsingBattery is on. The original checks the cost against the reactor
 * energy left this turn only (GetHercPowerLevel, herc +0x3d), so a herc
 * running on its battery (+0x45) can't turn once its free action is used -
 * although TryUnitSpendEnergy -> SpendHercEnergy would draw the shortfall
 * from the battery, the way ActorCrouch/ActorStand already do. With the
 * switch on, the check counts reactor energy + battery charge.
 */
#include "community.h"

/* COMBAT fields */
#define COMBAT_SELECTED(c)  (*(BYTE **)((BYTE *)(c) + 0x38))   /* selected unit or NULL */
#define COMBAT_HUMAN(c)     (*(int *)((BYTE *)(c) + 0x992))    /* active player is human */

/* g_units entry fields */
#define UNIT_HERC(u)        (*(BYTE **)((u) + 0x18))
#define UNIT_ALIVE(u)       ((u)[0x88])                         /* pilot alive */
#define UNIT_FREEUSED(u)    ((u)[0x8d])                         /* free action used */

#define HERC_BATTERY(h)     (*(int *)((h) + 0x45))              /* battery charge */

#define SOUND_NO_ENERGY     7

static BOOL CanAct(const BYTE *unit)
{
    return unit != NULL && UNIT_ALIVE(unit) && !UNIT_REMOVED(unit);
}

static int __cdecl TryUnitTurnCost_Port(Combat *combat, int cost)
{
    BYTE *unit = COMBAT_SELECTED(combat);
    int energy;

    if (!CanAct(unit))
        return 0;
    energy = GetHercPowerLevel(UNIT_HERC(unit), NULL, NULL);
    if (MOD_RotateUsingBattery)
        energy += HERC_BATTERY(UNIT_HERC(unit));
    if (energy < cost && UNIT_FREEUSED(COMBAT_SELECTED(combat))) {
        if (COMBAT_HUMAN(combat))
            StartSoundEffect(SOUND_NO_ENERGY, NULL);
        return 0;
    }
    if (!CanAct(COMBAT_SELECTED(combat)))
        return 0;
    return TryUnitSpendEnergy(combat, COMBAT_SELECTED(combat), cost);
}

DEFINE_HOOK(TryUnitTurnCost, 0x44e360, "\x53\x55\x8B\x5C\x24\x0C",
            TryUnitTurnCost_Port);
