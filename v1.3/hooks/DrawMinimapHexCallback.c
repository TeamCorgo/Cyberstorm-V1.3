/*
 * DrawMinimapHexCallback @ 0x42e4d0 - HexRange_ForEach callback of
 * RenderAllMinimapHexes: colours one minimap cell by g_minimapDraw->mode and
 * draws it as a scale x scale square (or a 2x2 dot at scale 2, from the fast
 * terrain cache's precomputed position). Cells never explored get the fog colour.
 *
 * C port of the original: same calls, order and arguments, plus one mode
 * while MOD_MinimapMoveCost is on: MINIMAP_MOVE_COST ("Show Movement Cost",
 * added to the Mini-Map menu below) colours each cell by the cost of moving
 * into it, in the 8 colours Show Elevation uses: cheapest as the lowest ground,
 * most costly as the highest. The bands go by rank among the costs found on
 * the map, not by value, so one very costly feature doesn't squeeze the rest
 * into one band.
 *
 * The cost is the game's own (GetTerrainMoveCost with no "from" cell): terrain
 * type base cost + feature class cost, as BuildTerrainMoveCostTable sets them
 * up before scaling them for the selected herc. That scaling multiplies every
 * cost by the same factor, so the gradient is the same for every herc. Climb
 * and descend costs depend on the neighbour you come from, so they're left out.
 */
#include "community.h"
#include <string.h>     /* memmove */

#define CMD_MINIMAP_ORE       0x75ac  /* Mini-Map > Show Ore Locations in CSTORM.EXE's APPMENU */
#define CMD_MINIMAP_MOVE_COST 0x7F01  /* our Mini-Map > Show Movement Cost (unused by the game) */

/* bands: the elevation colours (MINIMAP_TERRAIN_COLOR, height h drawn with
   [7 - h]), cheapest = lowest ground's colour, costliest = highest ground's */
#define COST_BANDS  8
#define BAND_COLOR(b) MINIMAP_TERRAIN_COLOR[COST_BANDS - 1 - (b)]
#define COST_MAX_DISTINCT 256

static int  g_costs[COST_MAX_DISTINCT];         /* distinct costs on the map, ascending */
static int  g_costCount;                        /* set by MinimapMoveCost_Prepare */

/* cost of moving into `c`, unscaled (BuildTerrainMoveCostTable + GetTerrainMoveCost) */
static int CellMoveCost(const HexCell *c)
{
    int cost = 0, extra;

    if (c->type < TERRAIN_TYPES) {
        cost = TERRAIN_BASE_COST(c->type);
        extra = (cost - 16) * 60 / 20;          /* base costs above 16 cost 3x extra */
        if (extra > 0)
            cost += extra;
    }
    if (c->feature >= 1 && c->feature <= 64)
        cost += FEATURE_COST_TERM(c->feature) * 4 + 16;
    else if (c->feature == 65)
        cost += FEATURE_SPECIAL_COST;
    return cost < 2 ? 1 : cost;
}

/* index of the first g_costs[] entry >= cost */
static int CostRank(int cost)
{
    int lo = 0, hi = g_costCount, mid;

    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (g_costs[mid] < cost)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

void MinimapMoveCost_Prepare(const HexGrid *grid)
{
    int i, cost, r;

    /* distinct costs on the map, sorted (a handful of terrain/feature combinations) */
    g_costCount = 0;
    for (i = 1; i < grid->cellCount; i++) {
        cost = CellMoveCost(&grid->cells[i]);
        r = CostRank(cost);
        if ((r < g_costCount && g_costs[r] == cost) || g_costCount == COST_MAX_DISTINCT)
            continue;
        memmove(&g_costs[r + 1], &g_costs[r], (g_costCount - r) * sizeof(g_costs[0]));
        g_costs[r] = cost;
        g_costCount++;
    }
}

/* cheapest cost on the map -> band 0, costliest -> the last */
static int MoveCostColor(const HexCell *c)
{
    int r = CostRank(CellMoveCost(c)), band = 0;

    if (r >= g_costCount)
        r = g_costCount - 1;
    if (g_costCount > 1)
        band = (r * (COST_BANDS - 1) + (g_costCount - 1) / 2) / (g_costCount - 1);
    return BAND_COLOR(band);
}

static int __cdecl DrawMinimapHexCallback_Port(HexRange *area)
{
    MinimapView *map;
    const HexCell *c;
    int cell = area->cell, xy[2], color = 0, scale;

    if (cell == 0)
        return 0;
    c = &area->grid->cells[cell];

    if (g_minimapDrawScale == 2) {
        xy[0] = g_fastTerrainCache[cell * 8 + 4];
        xy[1] = g_fastTerrainCache[cell * 8 + 5];
    } else {
        map = g_minimapDraw;
        xy[0] = area->col - map->area.grid->centerCol;
        xy[1] = area->row - map->area.grid->centerRow;
        RotateHexOffset(xy, map->facing);
        xy[0] = xy[0] * map->scale + map->centerX;
        xy[1] = xy[1] * (map->scale >> 1) + map->centerY;
    }

    if (g_minimapFog != NULL && g_minimapFog->explored[cell] == 0) {
        color = GUI_COLOR(GUI_COLOR_FOG);
    } else {
        switch (g_minimapDraw->mode) {
        case MINIMAP_MOVE_COST:
            if (MOD_MinimapMoveCost) {
                color = MoveCostColor(c);
                break;
            }
            /* switched off since: elevation (the original has no mode 5 and
               would draw with whatever EBX held) */
            /* fall through */
        case MINIMAP_ELEVATION:
            color = MINIMAP_TERRAIN_COLOR[7 - (c->height & 7)];
            break;
        case MINIMAP_TERRAIN_TYPE:
            if (c->feature == 'B')
                color = GUI_COLOR(GUI_COLOR_ORE);
            else if (c->feature == 'A')
                color = GUI_COLOR(GUI_COLOR_FEATURE_A);
            else
                color = MINIMAP_TERRAIN_COLOR[c->type >> 1 & 7];
            break;
        case MINIMAP_TERRAIN_COLORS:
            if (c->feature == 'B')
                color = GUI_COLOR(GUI_COLOR_ORE);
            else if (c->feature == 'A')
                color = GUI_COLOR(GUI_COLOR_FEATURE_A);
            else
                color = TERRAIN_HEIGHT_COLORS[c->type * 8 + c->height];
            break;
        case MINIMAP_SENSOR_RANGE:
            color = g_minimapFog->visible[cell] == 0 ? 0x48 : 0x4b;
            break;
        case MINIMAP_ORE:
            color = MINIMAP_ORE_COLOR[GetCellOreValue(area->grid, cell) / 10];
            break;
        }
    }

    if (g_minimapDrawScale == 2) {
        PlotPixel2x2(xy[0], xy[1], 2, color);
        return 0;
    }
    SetDrawColors(DISPLAY, color, color);
    scale = g_minimapDraw->scale;
    DrawRectangle(DISPLAY, xy[0] - (scale >> 1), xy[1] - (scale >> 1), scale, scale);
    return 0;
}

DEFINE_HOOK(DrawMinimapHexCallback, 0x42e4d0, "\x53\x56\x57\x55\x83\xEC\x10",
            DrawMinimapHexCallback_Port);

/* ---------------------------------------------------------------------------
 * Mini-Map > Show Movement Cost. mods\mods.c's WM_INITMENUPOPUP hook passes
 * every popup here and the game window's WM_COMMANDs back.
 * ------------------------------------------------------------------------- */

/* position of item `id` directly in `menu` (MF_BYCOMMAND would also search
   its submenus, e.g. find Mini-Map's items from the Battle popup), or -1 */
static int ItemPos(HMENU menu, UINT id)
{
    int i, n = GetMenuItemCount(menu);

    for (i = 0; i < n; i++)
        if (GetMenuItemID(menu, i) == id)
            return i;
    return -1;
}

BOOL MinimapMenu_OnInitPopup(HMENU popup)
{
    int pos = ItemPos(popup, CMD_MINIMAP_ORE), own = ItemPos(popup, CMD_MINIMAP_MOVE_COST);
    UINT ore;

    if (pos < 0)
        return FALSE;
    if (!MOD_MinimapMoveCost) {
        if (own >= 0)
            DeleteMenu(popup, own, MF_BYPOSITION);
        return TRUE;
    }
    if (own < 0)
        InsertMenuA(popup, pos + 1, MF_BYPOSITION | MF_STRING, CMD_MINIMAP_MOVE_COST,
                    "Show Movement Cost");
    ore = GetMenuState(popup, pos, MF_BYPOSITION);
    /* usable whenever Show Ore Locations is */
    EnableMenuItem(popup, CMD_MINIMAP_MOVE_COST,
                   MF_BYCOMMAND | (ore & (MF_GRAYED | MF_DISABLED)));
    return TRUE;
}

BOOL MinimapMenu_OnCommand(int id)
{
    if (id != CMD_MINIMAP_MOVE_COST || !MOD_MinimapMoveCost)
        return FALSE;
    /* what HandleBattleHotkeys does for the game's own Mini-Map commands */
    MINIMAP_RECT_IN[0] = MINIMAP_MOVE_COST;
    SetMinimapRect(MINIMAP, MINIMAP_RECT_IN);
    COMBAT->refreshFlags |= COMBAT_REDRAW_MINIMAP;
    return TRUE;
}
