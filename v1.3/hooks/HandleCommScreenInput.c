/*
 * HandleCommScreenInput @ 0x412e91 - Comm screen input step: stores the
 * clicked control in screen +0x4c and 0x4b2ac8 (the help control 0x4b2aa8's
 * string index), takes the highlight bit off mission buttons 0..8, then runs
 * ProcessShellScreenInput.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_PointsToNextRank is on. The spare caption/value pair that
 * RefreshCommCompanyStats turns into the "Point to next promotion:" row
 * (controls 35 and 48) keeps the help strings of its original use, "Number
 * of worlds explored" (MINISH 0xa4c / 0xa59) and "The number of planets or
 * moons your units have explored." (PARASH 0xa4c / 0xa59), so the status bar
 * and right-click popup get our own texts for those two controls.
 */
#include "community.h"

#define GetShellScreenClickedControl GAME_FN(0x42604d, int, (void *screen, void *input))
#define ProcessShellScreenInput      GAME_FN(0x425ba1, int, (void *screen))
#define SetStatusTextString          GAME_FN(0x4762c5, void, (const char *text))  /* status id -1 */
#define ShowMessageViaUiDll          GAME_FN(0x477295, void, (const char *text))

#define g_shellInput        ((void *)0x4bb78c)
#define g_commClicked       GAME_VAR(0x4b2ac8, int)   /* help control 0x4b2aa8 string index */
#define HELP_RIGHT_CLICK    GAME_VAR(0x4b2acc, int)   /* help control +0x24 */

#define SCREEN_CLICKED(s)   (*(int *)((BYTE *)(s) + 0x4c))
#define MISSION_BTN_FLAGS(i) ((BYTE *)(0x4b2ca0 + (i) * 0x2c + 0x17))
#define MISSION_BUTTONS     9

#define IDX_SPARE_CAPTION   35      /* 0x4b2458 */
#define IDX_SPARE_VALUE     48      /* 0x4b26fc */

#define POINTS_STATUS_TEXT  "Points needed for the next rank promotion"
#define POINTS_HELP_TEXT \
    "The promotion points your company still needs to earn its next rank. " \
    "Each successful mission earns 1 point, and each successful Military " \
    "mission earns 3. \"Elite\" means points don't lead to the next " \
    "rank: complete the chapter's elite mission instead. A dash means you " \
    "already hold the highest rank."

static void __cdecl HandleCommScreenInput_Port(BYTE *screen)
{
    int clicked;
    BOOL points;

    if (*(void **)(screen + 0x10) == NULL)
        return;
    clicked = GetShellScreenClickedControl(screen, g_shellInput);
    g_commClicked = clicked;
    SCREEN_CLICKED(screen) = clicked;
    if (clicked >= 0 && clicked < MISSION_BUTTONS)
        *MISSION_BTN_FLAGS(clicked) &= 0xfe;

    points = MOD_PointsToNextRank &&
             (clicked == IDX_SPARE_CAPTION || clicked == IDX_SPARE_VALUE);
    if (points) {
        /* the help control would show the worlds-explored string */
        g_commClicked = -1;
        SetStatusTextString(POINTS_STATUS_TEXT);
    }
    ProcessShellScreenInput(screen);
    /* a right-click registered by the help control pops up its string -
       the old one for this row, so show our own */
    if (points && HELP_RIGHT_CLICK != 0) {
        HELP_RIGHT_CLICK = 0;
        ShowMessageViaUiDll(POINTS_HELP_TEXT);
    }
}

DEFINE_HOOK(HandleCommScreenInput, 0x412e91, "\x53\x8B\x5C\x24\x08\x83\x7B\x10\x00",
            HandleCommScreenInput_Port);
