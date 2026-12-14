/*
 * DestroyActor @ 0x455ac0 - destroys a unit or base: network notice (local
 * player's turn), pilot-alive cleared, herc systems, energy, battery and the
 * 0x18 bytes at herc +0xcb zeroed, sprite set to the wreck state (0x11) and
 * taken off its hexes, pilot killed (InflictBiodermWound 1000000). Then every
 * unit carried by it (+0x93 = its id, pilot alive) is destroyed too, and any
 * unit targeting it (+0xc) drops the target.
 *
 * C port of the original: same stores, calls, order and arguments, except while
 * MOD_PersistentWrecks is on. Wrecks then stay on the map
 * (hooks\StartPlayerTurn.c), so a hex could collect several: when a unit still
 * in the battle becomes a wreck on a hex (UNIT_CELL, the centre hex for a
 * multi-hex base) that already shows one, the new wreck is taken out of the
 * battle at once and the first stays. A Verminus wreck doesn't count, since it
 * goes at the next turn start anyway. Every machine in a network game runs
 * this for every destroyed unit, so they stay in step as long as they share
 * the switch.
 */
#include "community.h"

#define COMBAT_NETWORK(c)   (*(int *)((BYTE *)(c) + 0x2c2))
#define COMBAT_UNIT_DIED    0x04                        /* Combat.refreshFlags */

#define UNIT_ID(u)          (*(int *)(u))
#define UNIT_TARGET(u)      (*(int *)((u) + 0x0c))      /* unit id, 0 = none */
#define UNIT_HERC(u)        (*(BYTE **)((u) + 0x18))
#define UNIT_CELL(u)        (*(int *)((u) + 0x42))      /* kept when it leaves its hexes */
#define UNIT_WOUNDED(u)     ((u)[0x87])
#define UNIT_ALIVE(u)       ((u)[0x88])                 /* pilot alive */
#define UNIT_CARRIER(u)     (*(int *)((u) + 0x93))      /* id of the unit carrying it */

#define HERC_SLOT_STATE(h, i) ((h)[0x13 + (i) * 8])     /* 23 slots */
#define HERC_SLOTS          23
#define HERC_ENERGY(h)      (*(int *)((h) + 0x3d))
#define HERC_BATTERY(h)     (*(int *)((h) + 0x45))
#define HERC_4D(h)          (*(int *)((h) + 0x4d))
#define HERC_CB             0xcb

#define WOUND_KILL          1000000

/* TRUE if another wreck that stays on the map already shows on `unit`'s hex */
static BOOL HexHasWreck(const BYTE *unit)
{
    int i;

    for (i = 0; i < g_unitCount; i++) {
        BYTE *other = g_units + i * UNIT_SIZE;

        if (other != unit && UNIT_ANIM(other) == UNIT_WRECK && !UNIT_REMOVED(other) &&
            UNIT_CELL(other) == UNIT_CELL(unit) &&
            GetHercChassisId(UNIT_HERC(other)) != CHASSIS_VERMINUS)
            return TRUE;
    }
    return FALSE;
}

static void __cdecl DestroyActor_Port(BYTE *unit)
{
    BYTE *herc;
    int i;

    if (COMBAT_NETWORK(COMBAT) != 0 && IsCurrentPlayerLocal(COMBAT))
        QueueActionActorRemoved(NET_ACTION_QUEUE, unit);
    UNIT_ALIVE(unit) = 0;
    UNIT_WOUNDED(unit) = 1;
    herc = UNIT_HERC(unit);
    for (i = 0; i < HERC_SLOTS; i++)
        HERC_SLOT_STATE(herc, i) = 0;
    HERC_ENERGY(herc) = 0;
    HERC_BATTERY(herc) = 0;
    HERC_4D(herc) = 0;
    GameMemset(herc + HERC_CB, 0, 0x18);
    InvalidateSprite(UNIT_MOVER(unit));
    SetSpriteState(UNIT_MOVER(unit), UNIT_WRECK);
    ClearActorCellOccupancy(UNIT_MOVER(unit));
    if (MOD_PersistentWrecks && !UNIT_REMOVED(unit) && HexHasWreck(unit))
        UNIT_REMOVED(unit) = 1;
    InflictBiodermWound(COMBAT, unit, WOUND_KILL, 0);
    COMBAT->refreshFlags |= COMBAT_UNIT_DIED;

    for (i = 0; i < g_unitCount; i++) {
        BYTE *other = g_units + i * UNIT_SIZE;

        if (other != unit && UNIT_ALIVE(other) && UNIT_CARRIER(other) == UNIT_ID(unit))
            DestroyActor(other);
        if (UNIT_TARGET(other) == UNIT_ID(unit))
            UNIT_TARGET(other) = 0;
    }
}

DEFINE_HOOK(DestroyActor, 0x455ac0, "\x53\x56\x57\x55\x8B\x74\x24\x14",
            DestroyActor_Port);
