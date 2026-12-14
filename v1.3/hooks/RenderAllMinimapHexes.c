/*
 * RenderAllMinimapHexes @ 0x42e760 - draws every cell of the minimap: centres
 * its area on the grid's centre cell, publishes the map and its scale for the
 * callback, and runs DrawMinimapHexCallback over the area.
 *
 * C port of the original: same calls, order and arguments. In the
 * MINIMAP_MOVE_COST mode (MOD_MinimapMoveCost) it first builds the colour
 * gradient and the map's cost range the callback colours by.
 */
#include "community.h"

#define DRAW_MINIMAP_HEX    ((void *)0x42e4d0)      /* hooked: hooks\DrawMinimapHexCallback.c */

static void __cdecl RenderAllMinimapHexes_Port(MinimapView *map)
{
    HexRange_SetCenter(&map->area, map->area.grid->centerCell);
    g_minimapDraw = map;
    g_minimapDrawScale = map->scale;
    if (MOD_MinimapMoveCost && map->mode == MINIMAP_MOVE_COST)
        MinimapMoveCost_Prepare(map->area.grid);
    HexRange_ForEach(&map->area, DRAW_MINIMAP_HEX);
}

DEFINE_HOOK(RenderAllMinimapHexes, 0x42e760, "\x53\x8B\x5C\x24\x08",
            RenderAllMinimapHexes_Port);
