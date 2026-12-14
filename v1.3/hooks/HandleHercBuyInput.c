/*
 * HandleHercBuyInput @ 0x416c65 - HercBuy input step (screen 0x4b416c, called
 * by UpdateHercBuyScreen every frame): tracks the list scroll position,
 * un-highlights the previously clicked row, highlights the row (0..14) under a
 * click and stores the selected entry, then returns the activated control's
 * result from ProcessShellScreenInput (0 = none).
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_HercBayLoadButton is on. The list view's Done and Cancel buttons
 * (80x20 at y 427/449 in hercbuy.box) then get a Load button above them at
 * y 405: the screen's 49-entry control table is swapped for a copy with our
 * push button appended (index 0x31, result 0x32), with its own status bar
 * text. Load follows Done's display state; when it hides with Done (the details view puts its own Purchase and
 * Cancel buttons in their places and repaints nothing above them) the screen
 * pixels it covers are put back - saved when the list first comes up (state
 * 2), before Load is drawn; buffer 1 doesn't hold the panel art there. It
 * posts menu command 0x7538, File > Load Herc
 * Configuration, which MainWndProc runs as ImportHercDesignToBuyList.
 * CloseHercBuyScreen puts the original table back, so the next
 * LoadShellScreenLayout reads its 49 entries.
 */
#include "community.h"
#include <string.h>

#define GetShellScreenClickedControl GAME_FN(0x42604d, int, (void *screen, void *input))
#define ProcessShellScreenInput      GAME_FN(0x425ba1, int, (void *screen))
#define InitTextPushButton           GAME_FN(0x4284d5, void, (void *control, void *text, int hotkey))
#define ShowMessageViaUiDll          GAME_FN(0x477295, void, (const char *text))
#define HELP_RIGHT_CLICK    GAME_VAR(0x4b3f7c, int)   /* help control +0x24 */
#define LOAD_HELP_TEXT \
    "Load a Herc design from a Herc Configuration file and add it to the purchase list."
#define SetStatusTextString          GAME_FN(0x4762c5, void, (const char *text))  /* status id -1 */
#define AddDirtyRectXYWH             GAME_FN(0x47ac80, void, (void *list, int x, int y, int w, int h))
#define SetTextControlColor          GAME_FN(0x427e60, void, (void *control, int color))
#define SetLabelColor                GAME_FN(0x428caf, void, (void *control, int color))

#define g_shellInput        ((void *)0x4bb78c)
#define g_buyScroll         GAME_VAR(0x4b395c, int)     /* list scroll position */
#define g_buyHovered        GAME_VAR(0x4b3f78, int)     /* help control 0x4b3f58 string index */
#define LOAD_STATUS_TEXT    "Load a HERC configuration from a file"
#define ROW_LABEL(i)        ((BYTE *)0x4b39e4 + (i) * 0x2c)   /* 15 herc name labels */
#define ROW_PRICE(i)        ((BYTE *)0x4b3c78 + (i) * 0x31)   /* 15 price texts */

#define SCREEN_CONTROLS(s)  (*(BYTE ***)((BYTE *)(s) + 0x14))
#define SCREEN_COUNT(s)     (*(DWORD *)((BYTE *)(s) + 0x1c))
#define SCREEN_ROW(s)       (*(int *)((BYTE *)(s) + 0xee))    /* highlighted row */

#define CTRL_RECT(c)        ((int *)(c))                      /* x, y, w, h */
#define CTRL_STATE(c)       (*(DWORD *)((BYTE *)(c) + 0x14))
#define CTRL_TEXT(c)        (*(const char **)((BYTE *)(c) + 0x24))
#define STATE_DISPLAY       0x00e00000u                       /* 0 shown, 1 disabled, 5 hidden */
#define STATE_HIDDEN        0x00a00000u

#define BUY_CONTROLS        0x31
#define IDX_DONE            0x1f        /* y 427; Cancel (0x1e) is below it */
#define LOAD_RESULT         (BUY_CONTROLS + 1)
#define CMD_LOAD_HERC_CONFIG 0x7538
#define LOAD_MAX_W          128
#define LOAD_MAX_H          32

#define SCREEN_STATE(s)     (*((BYTE *)(s) + 0x50))           /* 2 = list active */
#define SURFACE_BUFFER(s, i) (*(BYTE **)((BYTE *)(s) + 0xc + (i) * 4))
#define SURFACE_ROWS(s)     (*(const int **)((BYTE *)(s) + 0x1c))   /* row offsets */

static BYTE  g_load[0x28];                      /* our text push button */
static BYTE *g_controls[BUY_CONTROLS + 1];
static BYTE **g_gameControls;                   /* the table we replaced */
static BYTE  g_under[LOAD_MAX_H][LOAD_MAX_W];   /* background under Load */
static BOOL  g_haveUnder;

static void Attach(BYTE *screen)
{
    BYTE **ctl = SCREEN_CONTROLS(screen);
    int *done = CTRL_RECT(ctl[IDX_DONE]), *r = CTRL_RECT(g_load);

    if (CTRL_STATE(g_load) == 0)
        InitTextPushButton(g_load, NULL, 0);
    g_gameControls = ctl;
    memcpy(g_controls, ctl, BUY_CONTROLS * sizeof(*ctl));
    g_controls[BUY_CONTROLS] = g_load;

    r[0] = done[0];
    r[1] = done[1] - (done[3] + 2);     /* one row above Done, same 2 px gap */
    r[2] = done[2];
    r[3] = done[3];
    memset(g_load + 0x10, 0, 4);
    *(WORD *)(g_load + 0x16) &= 0xfef9;     /* ResetTextPushButton */
    *(DWORD *)(g_load + 0x20) = 0;
    g_haveUnder = FALSE;

    SCREEN_CONTROLS(screen) = g_controls;
    SCREEN_COUNT(screen) = BUY_CONTROLS + 1;
    InvalidateShellScreenControls(screen);
}

void HercBuyLoadButton_Detach(void *screen)
{
    if (g_gameControls == NULL || SCREEN_CONTROLS(screen) != g_controls)
        return;
    SCREEN_CONTROLS(screen) = g_gameControls;
    SCREEN_COUNT(screen) = BUY_CONTROLS;
    g_gameControls = NULL;
}

/* the screen pixels under Load (DISPLAY buffer 0, 8 bpp): saved before it is
   first drawn, put back when it hides */
static void CopyUnder(BOOL restore)
{
    const int *r = CTRL_RECT(g_load);
    BYTE *pixels = SURFACE_BUFFER(DISPLAY, 0);
    const int *rows = SURFACE_ROWS(DISPLAY);
    int y, w = min(r[2], LOAD_MAX_W), h = min(r[3], LOAD_MAX_H);

    for (y = 0; y < h; y++) {
        BYTE *p = pixels + rows[r[1] + y] + r[0];
        if (restore)
            memcpy(p, g_under[y], w);
        else
            memcpy(g_under[y], p, w);
    }
    if (restore)
        AddDirtyRectXYWH(DIRTY_RECT, r[0], r[1], w, h);
}

/* per frame: attach on a freshly opened screen, keep Load in step with Done */
static void UpdateLoadButton(BYTE *screen)
{
    DWORD state;

    if (!MOD_HercBayLoadButton) {
        if (SCREEN_CONTROLS(screen) == g_controls) {
            HercBuyLoadButton_Detach(screen);
            InvalidateShellScreenControls(screen);
        }
        return;
    }
    if (SCREEN_CONTROLS(screen) != g_controls) {
        if (SCREEN_COUNT(screen) != BUY_CONTROLS)
            return;
        Attach(screen);
    }
    if (!g_haveUnder) {
        /* hidden until the list is up, then keep what it will cover */
        if (SCREEN_STATE(screen) != 2) {
            CTRL_STATE(g_load) = (CTRL_STATE(g_load) & ~STATE_DISPLAY) | STATE_HIDDEN;
            return;
        }
        CopyUnder(FALSE);
        g_haveUnder = TRUE;
    }
    state = CTRL_STATE(g_controls[IDX_DONE]) & STATE_DISPLAY;
    if (state == STATE_HIDDEN && (CTRL_STATE(g_load) & STATE_DISPLAY) != STATE_HIDDEN)
        CopyUnder(TRUE);    /* nothing repaints above the details buttons */
    CTRL_STATE(g_load) = (CTRL_STATE(g_load) & ~STATE_DISPLAY) | state;
    CTRL_TEXT(g_load) = "Load";     /* a control reset clears it */
}

static int __cdecl HandleHercBuyInput_Port(BYTE *screen)
{
    int hovered, row, result;
    char pos;

    if (*(void **)(screen + 0x10) == NULL)
        return 0;
    UpdateLoadButton(screen);

    pos = (char)g_buyScroll;
    screen[0xfd5] = pos;
    if (pos != (char)screen[0xfd6]) {
        screen[0xfd6] = pos;
        *(DWORD *)(screen + 0x55) = 1;
    }
    row = SCREEN_ROW(screen);
    SetTextControlColor(ROW_PRICE(row), 2);
    SetLabelColor(ROW_LABEL(row), 2);
    ROW_PRICE(row)[0x17] &= 0xfe;
    ROW_LABEL(row)[0x17] &= 0xfe;

    hovered = GetShellScreenClickedControl(screen, g_shellInput);
    if (hovered >= 0 && hovered <= 0xe) {
        screen[0xfd2] = (BYTE)(screen[0xfd5] + (char)hovered);
        SetTextControlColor(ROW_PRICE(hovered), 0xf);
        SetLabelColor(ROW_LABEL(hovered), 0xf);
        SCREEN_ROW(screen) = hovered;
    }
    g_buyHovered = hovered;
    if (hovered == BUY_CONTROLS && SCREEN_CONTROLS(screen) == g_controls) {
        /* the help control shows its screen's first string id + this index
           (here an unrelated string): give the status bar our own text */
        g_buyHovered = -1;
        SetStatusTextString(LOAD_STATUS_TEXT);
    }
    result = ProcessShellScreenInput(screen);
    /* a right-click registered by the help control pops up its string -
       none for our control, so show our own */
    if (hovered == BUY_CONTROLS && SCREEN_CONTROLS(screen) == g_controls && HELP_RIGHT_CLICK != 0) {
        HELP_RIGHT_CLICK = 0;
        ShowMessageViaUiDll(LOAD_HELP_TEXT);
    }

    if (result == LOAD_RESULT && SCREEN_CONTROLS(screen) == g_controls) {
        HWND wnd = GetActiveWindow();
        if (wnd != NULL)
            PostMessageA(wnd, WM_COMMAND, CMD_LOAD_HERC_CONFIG, 0);
        return 0;
    }
    return result;
}

DEFINE_HOOK(HandleHercBuyInput, 0x416c65, "\x53\x56\x83\xEC\x04",
            HandleHercBuyInput_Port);
