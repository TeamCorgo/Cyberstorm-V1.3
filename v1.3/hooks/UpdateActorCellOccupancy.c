/*
 * UpdateActorCellOccupancy @ 0x4576d0 - moves a unit's id in the hex occupant
 * table (g_hexOccupant) from the hexes under its old cell (sprite +0x22) to
 * the hexes under its current position: one hex, or every hex within the
 * sprite type's footprint - 1. Called as units move, and by InitBattleSim for
 * every listed unit when a battle starts or a save is loaded.
 *
 * C port of the original: same stores, calls, order and arguments, except while
 * MOD_PersistentWrecks is on. A destroyed unit leaves its hexes
 * (DestroyActor -> ClearActorCellOccupancy), but a loaded save runs every
 * listed unit through here, wrecks included, and stamps them back: they would
 * then block movement and could be picked on the map. The original only meets
 * this for a unit destroyed in the turn the game was saved; with the switch on
 * wrecks stay listed for the whole battle (hooks\StartPlayerTurn.c), so a
 * wreck is left off the table.
 */
#include "community.h"

#define SPRITE_TYPE(s)      (*(WORD *)((s) + 0x0c))
#define SPRITE_POS(s)       ((int *)((s) + 0x12))      /* world x, y */
#define SPRITE_COLROW(s)    ((int *)((s) + 0x1a))
#define SPRITE_CELL(s)      (*(int *)((s) + 0x22))
#define SPRITE_ANIM(s)      ((s)[0x05])                /* = UNIT_ANIM of the unit */

static void SetOccupant(int cell, int footprint, int actorId)
{
    HexRange area;

    if (footprint < 2) {
        g_hexOccupant[cell * 2] = actorId;
        return;
    }
    g_stampOccupant = actorId;
    HexRange_InitStruct(&area, HEX_MAP, footprint - 1);
    HexRange_SetCenter(&area, cell);
    HexRange_ForEach(&area, CELL_OCCUPANT_HEX);
}

static void __cdecl UpdateActorCellOccupancy_Port(BYTE *sprite, int actorId)
{
    int footprint = SPRITE_FOOTPRINT(SPRITE_TYPE(sprite));

    if (MOD_PersistentWrecks && SPRITE_ANIM(sprite) == UNIT_WRECK)
        return;
    SetOccupant(SPRITE_CELL(sprite), footprint, 0);
    SPRITE_CELL(sprite) = WorldToHexCell(HEX_MAP, SPRITE_POS(sprite));
    IndexToHexCoord(HEX_MAP, SPRITE_COLROW(sprite), SPRITE_CELL(sprite));
    SetOccupant(SPRITE_CELL(sprite), footprint, actorId);
}

DEFINE_HOOK(UpdateActorCellOccupancy, 0x4576d0, "\x53\x56\x57\x83\xEC\x50",
            UpdateActorCellOccupancy_Port);
