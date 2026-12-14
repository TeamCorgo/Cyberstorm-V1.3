/*
 * HandleTopMenuInput @ 0x408d18 - Top Menu (title screen 0x4afa84) input step,
 * called by UpdateTopMenuScreen every frame: reads the clicked control into
 * 0x4afa24 - with none, the 'topmenu' hotspot under the cursor + 100 - and
 * returns the activated control's result from ProcessShellScreenInput.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_TopMenuLoadCareer is on. The General Menu (Single Player, Multi Player,
 * View Intro, View Credits, Exit Game, 20 px rows from y 23 in topmenu.box)
 * then gets Load Career below Single Player: Single Player moves up to the
 * free row at y 3 (the Multi Player page's top row) and the screen's 22-entry
 * control table is swapped for a copy with a clone of the Single Player item
 * in its old place (index 0x16, hotkey L, its own status bar text). It is shown and hidden with Single
 * Player - a menu item draws only its text, so hiding erases its row from the
 * panel background and showing forces a redraw - and its click is returned
 * as result 6 - the Single Player page's
 * Load Career, which UpdateTopMenuScreen handles as SetCompanyGameMode(1) and
 * LoadGameFromFile. CloseTopMenuScreen puts the original table back, so the
 * next LoadShellScreenLayout reads its 22 entries.
 *
 * The Single Player page then drops its own Load Career (item 5, y 42):
 * TopMenuLoadCareer_ConfigurePage hides it whenever a page is set up
 * (SwitchTopMenuSubmenu, and every frame here); Start Career, Quick
 * Encounter and Return keep their rows, so Return stays at the bottom.
 */
#include "community.h"
#include <string.h>

#define GetShellScreenClickedControl GAME_FN(0x42604d, int, (void *screen, void *input))
#define ProcessShellScreenInput      GAME_FN(0x425ba1, int, (void *screen))
#define RestoreTopMenuSubmenuArea    GAME_FN(0x408b0a, void, (void))   /* panel from buffer 1 */
#define ShowMessageViaUiDll          GAME_FN(0x477295, void, (const char *text))
#define HELP_RIGHT_CLICK    GAME_VAR(0x4afa28, int)   /* help control +0x24 */
#define LOAD_HELP_TEXT \
    "Load a saved single player career."
#define SetStatusTextString          GAME_FN(0x4762c5, void, (const char *text))  /* status id -1 */
#define AddDirtyRectXYWH             GAME_FN(0x47ac80, void, (void *list, int x, int y, int w, int h))

#define g_shellInput        ((void *)0x4bb78c)
#define TOPMENU_REGION      ((const char *)0x48a212)            /* "topmenu" */
#define g_topMenuClicked    GAME_VAR(0x4afa24, int)     /* control, or 100 + hotspot; help
                                                           control 0x4afa04 string index */
#define LOAD_STATUS_TEXT    "Load a saved career"

#define SCREEN_CONTROLS(s)  (*(BYTE ***)((BYTE *)(s) + 0x14))
#define SCREEN_COUNT(s)     (*(DWORD *)((BYTE *)(s) + 0x1c))

#define CTRL_RECT(c)        ((int *)(c))                      /* x, y, w, h */
#define CTRL_STATE(c)       (*(DWORD *)((BYTE *)(c) + 0x14))
#define CTRL_HOTKEY(c)      (*(int *)((BYTE *)(c) + 0x18))
#define CTRL_DRAWN(c)       (((BYTE *)(c))[0x17] & 1)
#define ITEM_TEXT(c)        (*(const char **)((BYTE *)(c) + 0x20))
#define STATE_DISPLAY       0x00e00000u                       /* 0 shown, 5 hidden */
#define STATE_HIDDEN        0x00a00000u

#define TOP_CONTROLS        0x16
#define IDX_SINGLE_PLAYER   0
#define IDX_MULTI_PLAYER    1
#define LOAD_RESULT         (TOP_CONTROLS + 1)
#define RESULT_LOAD_CAREER  6           /* the Single Player page's Load Career */
#define IDX_SP_LOAD_CAREER  5           /* the Single Player page's own Load Career */

static BYTE  g_load[0x2c];                      /* our menu item */
static BYTE *g_controls[TOP_CONTROLS + 1];
static BYTE **g_gameControls;                   /* the table we replaced */
static int   g_singleY;                         /* Single Player's own y */

static void Attach(BYTE *screen)
{
    BYTE **ctl = SCREEN_CONTROLS(screen);
    int *single = CTRL_RECT(ctl[IDX_SINGLE_PLAYER]);
    int row = CTRL_RECT(ctl[IDX_MULTI_PLAYER])[1] - single[1];
    /* drawn before we got here (the screen can reopen on the Single Player
       page, e.g. back from Quick Encounter): their text must come off */
    BOOL drawn = CTRL_DRAWN(ctl[IDX_SINGLE_PLAYER]) || CTRL_DRAWN(ctl[IDX_SP_LOAD_CAREER]);

    g_gameControls = ctl;
    memcpy(g_controls, ctl, TOP_CONTROLS * sizeof(*ctl));
    g_controls[TOP_CONTROLS] = g_load;

    memcpy(g_load, ctl[IDX_SINGLE_PLAYER], sizeof(g_load));   /* vtable, font, colours, rect */
    ITEM_TEXT(g_load) = "~L~Load Career";
    CTRL_HOTKEY(g_load) = 'L' << 8;
    *(WORD *)(g_load + 0x16) &= 0xfef9;                 /* ResetMenuItem */
    *(DWORD *)(g_load + 0x24) = 0;
    g_singleY = single[1];
    single[1] -= row;

    SCREEN_CONTROLS(screen) = g_controls;
    SCREEN_COUNT(screen) = TOP_CONTROLS + 1;
    TopMenuLoadCareer_ConfigurePage(screen);
    if (drawn)
        RestoreTopMenuSubmenuArea();    /* moved / now hidden items' text */
    InvalidateShellScreenControls(screen);
}

/* after ConfigureTopMenuSubmenu: the Single Player page's Load Career stays hidden */
void TopMenuLoadCareer_ConfigurePage(void *screen)
{
    BYTE *item;

    if (g_gameControls == NULL || SCREEN_CONTROLS(screen) != g_controls)
        return;
    item = g_controls[IDX_SP_LOAD_CAREER];
    CTRL_STATE(item) = (CTRL_STATE(item) & ~STATE_DISPLAY) | STATE_HIDDEN;
}

void TopMenuLoadCareer_Detach(void *screen)
{
    if (g_gameControls == NULL || SCREEN_CONTROLS(screen) != g_controls)
        return;
    CTRL_RECT(g_gameControls[IDX_SINGLE_PLAYER])[1] = g_singleY;
    SCREEN_CONTROLS(screen) = g_gameControls;
    SCREEN_COUNT(screen) = TOP_CONTROLS;
    g_gameControls = NULL;
}

/* per frame: attach on a freshly opened screen, show Load Career with Single Player */
static void UpdateLoadItem(BYTE *screen)
{
    BOOL hidden;

    if (!MOD_TopMenuLoadCareer) {
        if (SCREEN_CONTROLS(screen) == g_controls) {
            TopMenuLoadCareer_Detach(screen);
            RestoreTopMenuSubmenuArea();
            InvalidateShellScreenControls(screen);
        }
        return;
    }
    if (SCREEN_CONTROLS(screen) != g_controls) {
        if (SCREEN_COUNT(screen) != TOP_CONTROLS)
            return;
        Attach(screen);
    }
    TopMenuLoadCareer_ConfigurePage(screen);
    hidden = (CTRL_STATE(g_controls[IDX_SINGLE_PLAYER]) & STATE_DISPLAY) == STATE_HIDDEN;
    if (hidden == ((CTRL_STATE(g_load) & STATE_DISPLAY) == STATE_HIDDEN))
        return;
    CTRL_STATE(g_load) = (CTRL_STATE(g_load) & ~STATE_DISPLAY) | (hidden ? STATE_HIDDEN : 0);
    if (hidden) {
        /* a menu item draws only its text: take it off the panel (buffer 1
           holds the panel background, as SwitchTopMenuSubmenu uses) and let
           the page's items redraw over the edge rows */
        const int *r = CTRL_RECT(g_load);
        CopyBufferRect(DISPLAY, 1, 0, r[0], r[1], r[0], r[1], r[2], r[3]);
        AddDirtyRectXYWH(DIRTY_RECT, r[0], r[1], r[2], r[3]);
        InvalidateShellScreenControls(screen);
    } else {
        g_load[0x17] &= 0xfe;   /* its last-drawn state is stale while hidden */
    }
}

static int __cdecl HandleTopMenuInput_Port(BYTE *screen)
{
    int clicked, hotspot, result;

    if (*(void **)(screen + 0x10) == NULL)
        return 0;
    UpdateLoadItem(screen);

    clicked = GetShellScreenClickedControl(screen, g_shellInput);
    g_topMenuClicked = clicked;
    if (clicked < 0) {
        hotspot = LoadPlyAndFindHotspotUnderMouse(TOPMENU_REGION);
        if (hotspot >= 0)
            g_topMenuClicked = hotspot + 100;
    }
    if (clicked == TOP_CONTROLS && SCREEN_CONTROLS(screen) == g_controls) {
        /* the help control shows its screen's first string id + this index
           (here an unrelated string): give the status bar our own text */
        g_topMenuClicked = -1;
        SetStatusTextString(LOAD_STATUS_TEXT);
    }
    result = ProcessShellScreenInput(screen);
    /* a right-click registered by the help control pops up its string -
       none for our control, so show our own */
    if (clicked == TOP_CONTROLS && SCREEN_CONTROLS(screen) == g_controls && HELP_RIGHT_CLICK != 0) {
        HELP_RIGHT_CLICK = 0;
        ShowMessageViaUiDll(LOAD_HELP_TEXT);
    }

    if (result == LOAD_RESULT && SCREEN_CONTROLS(screen) == g_controls)
        return RESULT_LOAD_CAREER;
    return result;
}

DEFINE_HOOK(HandleTopMenuInput, 0x408d18, "\x53\x8B\x5C\x24\x08",
            HandleTopMenuInput_Port);
