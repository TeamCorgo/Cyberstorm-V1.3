/*
 * LayoutBattleScreen @ 0x44b9c0 - called once per battle by InitBattleSim:
 * clears the display, applies MINIMAP_RECT_IN to the minimap (with the view's
 * facing), lays out the battle screen regions for the display size (side
 * panel 0x94 wide with the minimap on top, map view, bottom bar), sets up their
 * dirty trackers and the map view rect, then applies the mission's
 * visibility limits.
 *
 * C port of the original: same calls, order and arguments, except the
 * minimap mode. The game keeps the last Mini-Map choice from battle to battle
 * (Show Elevation after startup); here every battle starts in community.ini
 * [MINIMAP] DefaultView (Elevation unless set).
 */
#include "community.h"
#include <string.h>     /* memcpy */

/* screen regions (inclusive rects, 0x4d381c..) */
#define RECT_SCREEN         GAME_VAR(0x4d381c, RECT)
#define RECT_VIEW           g_viewRect                  /* 0x4d382c */
#define RECT_MINIMAP        GAME_VAR(0x4d383c, RECT)
#define RECT_PANEL          GAME_VAR(0x4d384c, RECT)    /* side panel below the minimap */
#define RECT_BOTTOM         GAME_VAR(0x4d385c, RECT)    /* bar under the map view */

/* dirty trackers (0x28 bytes); the view's is copied to three more */
#define DIRTY_MINIMAP       ((void *)0x4d3c9c)
#define DIRTY_PANEL         ((void *)0x4d3cc4)
#define DIRTY_BOTTOM        ((void *)0x4d3cec)
#define DIRTY_VIEW          ((BYTE *)0x4d3d14)
#define DIRTY_VIEW_COPY1    ((BYTE *)0x4d3d3c)
#define DIRTY_VIEW_COPY2    ((BYTE *)0x4d3d8c)
#define DIRTY_VIEW_COPY3    ((BYTE *)0x4d3db4)
#define DIRTY_TRACKER_SIZE  0x28

#define MAP_VIEW            ((void *)0x4d360c)          /* SetViewRect target */
#define PANEL_W             0x94

static void __cdecl LayoutBattleScreen_Port(Combat *combat)
{
    int right = g_screenW - 1, h = g_screenH, xywh[4];

    if (g_screenModeH < 500)
        h -= 0x14;
    Surface_ClearBuffer(DISPLAY, 0);
    Surface_BlitToDisplay(DISPLAY);
    SnapshotRectState_AndInvalidate(DIRTY_RECT);

    MINIMAP_RECT_IN[0] = COMMUNITY_MinimapDefaultView;
    MINIMAP_RECT_IN[4] = combat->facing;
    SetMinimapRect(MINIMAP, MINIMAP_RECT_IN);

    SetRect(&RECT_MINIMAP, 0, 0, PANEL_W - 1, 0x8c);
    SetRect(&RECT_PANEL, 0, 0x8d, PANEL_W - 1, h - 1);
    SetRect(&RECT_VIEW, PANEL_W, 0, right, h - 0x57);
    SetRect(&RECT_BOTTOM, PANEL_W, h - 0x56, right, h - 1);
    SetRect(&RECT_SCREEN, 0, 0, right, h - 1);

    InitDirtyTracker(DIRTY_MINIMAP, &RECT_MINIMAP);
    InitDirtyTracker(DIRTY_PANEL, &RECT_PANEL);
    InitDirtyTracker(DIRTY_BOTTOM, &RECT_BOTTOM);
    InitDirtyTracker(DIRTY_VIEW, &RECT_VIEW);
    memcpy(DIRTY_VIEW_COPY1, DIRTY_VIEW, DIRTY_TRACKER_SIZE);
    memcpy(DIRTY_VIEW_COPY2, DIRTY_VIEW, DIRTY_TRACKER_SIZE);
    memcpy(DIRTY_VIEW_COPY3, DIRTY_VIEW, DIRTY_TRACKER_SIZE);

    xywh[0] = RECT_VIEW.left;
    xywh[1] = RECT_VIEW.top;
    xywh[2] = RECT_VIEW.right - RECT_VIEW.left + 1;
    xywh[3] = RECT_VIEW.bottom - RECT_VIEW.top + 1;
    SetViewRect(MAP_VIEW, xywh);
    ApplyMissionVisibilityLimits(combat);
}

DEFINE_HOOK(LayoutBattleScreen, 0x44b9c0, "\x53\x56\x57\x55\x83\xEC\x10",
            LayoutBattleScreen_Port);
