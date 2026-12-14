/*
 * UpdatePlayerFogOfWar @ 0x44e940 - recomputes the viewing player's fog of war
 * (FOG_OF_WAR): when forced (`force`) or when the selected unit is the viewing
 * player's, and the viewing player isn't the AI side, it clears visibility and
 * reveals around each of that player's units (wrecks skipped), with the sensor
 * slot's effective stats as range. Anything newly seen marks the map, minimap
 * and panel for redraw.
 *
 * C port of the original: same stores, calls, order and arguments, except while
 * MOD_ShowPartlySeenBases is on. The game decides whether another player's unit
 * is seen from its centre hex alone (UNIT_CELL): CollectVisibleSprites skips
 * drawing it, and the brackets, minimap dot and click checks treat it as hidden,
 * though a visible edge hex of a multi-hex base can still be clicked and targeted
 * (TargetCellWithSelectedUnit checks the clicked hex). With the switch on, a
 * multi-hex unit with any of its hexes in view gets every hex it occupies
 * (footprint - 1 around the centre, as UpdateActorCellOccupancy stamps) marked
 * seen, so every one of those checks shows it and any hex its sprite covers can
 * be clicked and targeted.
 */
#include "community.h"

/* COMBAT fields */
#define COMBAT_SELECTED(c)      (*(BYTE **)((BYTE *)(c) + 0x38))   /* selected unit, NULL = none */
#define COMBAT_VIEW_PLAYER(c)   (*(int *)((BYTE *)(c) + 0x986))    /* = Combat.player */
#define COMBAT_AI_PLAYER(c)     (*(int *)((BYTE *)(c) + 0x98a))    /* Cybrid side */

#define UNIT_OWNER(u)           (*(int *)((u) + 0x08))
#define UNIT_HERC(u)            (*(void **)((u) + 0x18))
#define UNIT_SPRITE_TYPE(u)     (*(WORD *)((u) + 0x2c))
#define UNIT_CELL(u)            (*(int *)((u) + 0x42))             /* centre hex */

#define HERC_SLOT_SENSOR        8
#define COMBAT_REDRAW_FOG       0x07                               /* map, minimap and panel */

/* HexRange_ForEach callback: stop at the first hex in view */
static int g_partSeen;

static int __cdecl PartSeenHex(HexRange *area)
{
    if (area->cell != 0 && FOG_OF_WAR->visible[area->cell] != 0) {
        g_partSeen = 1;
        return 1;
    }
    return 0;
}

/* HexRange_ForEach callback: mark every hex seen */
static int __cdecl RevealHex(HexRange *area)
{
    if (area->cell != 0)
        SetCellVisibility(FOG_OF_WAR, area->cell, 1);
    return 0;
}

/* MOD_ShowPartlySeenBases: mark every hex of another player's multi-hex unit
   seen when any of them is */
static void RevealPartlySeenUnits(Combat *combat)
{
    BYTE *unit;
    HexRange area;
    int footprint;

    for (unit = GetFirstActor(); unit != NULL; unit = GetNextActor(unit)) {
        if (UNIT_OWNER(unit) == COMBAT_VIEW_PLAYER(combat) || UNIT_ANIM(unit) == UNIT_WRECK)
            continue;
        footprint = SPRITE_FOOTPRINT(UNIT_SPRITE_TYPE(unit));
        if (footprint < 2)
            continue;
        HexRange_InitStruct(&area, HEX_MAP, footprint - 1);
        HexRange_SetCenter(&area, UNIT_CELL(unit));
        g_partSeen = 0;
        HexRange_ForEach(&area, (void *)PartSeenHex);
        if (g_partSeen) {
            HexRange_InitStruct(&area, HEX_MAP, footprint - 1);
            HexRange_SetCenter(&area, UNIT_CELL(unit));
            HexRange_ForEach(&area, (void *)RevealHex);
        }
    }
}

static void __cdecl UpdatePlayerFogOfWar_Port(Combat *combat, int force)
{
    BYTE sensor[0x48];
    BYTE *unit;
    DWORD seen = 0;

    if (force == 0 && (COMBAT_SELECTED(combat) == NULL ||
                       UNIT_OWNER(COMBAT_SELECTED(combat)) != COMBAT_VIEW_PLAYER(combat)))
        return;
    if (COMBAT_VIEW_PLAYER(combat) == COMBAT_AI_PLAYER(combat))
        return;
    ClearFogVisibility(FOG_OF_WAR);
    for (unit = GetFirstActor(); unit != NULL; unit = GetNextActor(unit)) {
        if (UNIT_OWNER(unit) != COMBAT_VIEW_PLAYER(combat) || UNIT_ANIM(unit) == UNIT_WRECK)
            continue;
        seen |= RevealAroundCell(FOG_OF_WAR, UNIT_CELL(unit),
                                 GetHercSlotEffectiveStats(UNIT_HERC(unit), HERC_SLOT_SENSOR, sensor));
    }
    if (MOD_ShowPartlySeenBases)
        RevealPartlySeenUnits(combat);
    if (seen != 0)
        combat->refreshFlags |= COMBAT_REDRAW_FOG;
}

DEFINE_HOOK(UpdatePlayerFogOfWar, 0x44e940, "\x53\x56\x57\x55\x83\xEC\x28",
            UpdatePlayerFogOfWar_Port);
