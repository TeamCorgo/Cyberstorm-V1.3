/*
 * SetCommScreenViewButtons @ 0x413685 - shows/hides the Comm screen controls
 * for the current view (screen +0x1a4): 2 galaxy (Career Status, status
 * context 0x17), 3 star system / mission select (0x18), 6 Communications
 * (0x1a, rank buttons 0..rank +0x452 shown). Other views: no change.
 *
 * C port of the original: same SwapHelpContextId call, then the same
 * display-state writes (bits 21-23 of control +0x14: 0 shown, 5 hidden) in
 * the same order, kept as address lists.
 *
 * While MOD_PointsToNextRank is on, view 2 also shows the spare caption/value
 * pair that RefreshCommCompanyStats turns into the "Point to next promotion:" row.
 * The original never shows that pair (it is unused), but view 3 hides it, so
 * without this the row disappeared after visiting mission select.
 */
#include "community.h"

#define STATE_MASK  0xff1fffffu
#define STATE_HIDE  0xa00000u
#define ST(a)       (*(DWORD *)(a))
#define SHOW(a)     (ST(a) &= STATE_MASK)
#define HIDE(a)     (ST(a) = (ST(a) & STATE_MASK) + STATE_HIDE)

#define MISSION_BTN_STATE(i) (0x4b2ca0 + (i) * 0x2c + 0x14)   /* 9 mission buttons */
#define RANK_BTN_STATE(i)    (0x4b2764 + (i) * 0x2c + 0x14)   /* 14 rank buttons */

#define SPARE_CAP_STATE 0x4b246c   /* caption 0x4b2458 */
#define SPARE_VAL_STATE 0x4b2710   /* value 0x4b26fc */

static void ShowList(const DWORD *a, int n) { int i; for (i = 0; i < n; i++) SHOW(a[i]); }
static void HideList(const DWORD *a, int n) { int i; for (i = 0; i < n; i++) HIDE(a[i]); }

/* the Comm Status tail every view 2/3 path ends with */
static const DWORD k_tail[] = { 0x4b29e0, 0x4b2a0c, 0x4b2a38, 0x4b2a64, 0x4b2a90 };

/* view 3 */
static const DWORD k3_show[] = {
    0x4b2c18, 0x4b212c, 0x4b2ae4, 0x4b2b48, 0x4b2c4c, 0x4b2b7c, 0x4b2c80, 0x4b2b18 };
static const DWORD k3_hide[] = {
    0x4b21a0, 0x4b2230, 0x4b2264, 0x4b22cc, 0x4b2298, 0x4b24a0, 0x4b2300, 0x4b2334,
    0x4b2368, 0x4b239c, 0x4b23d0, 0x4b2404, 0x4b2438, 0x4b246c, 0x4b21d0, 0x4b205c,
    0x4b2200, 0x4b24d4, 0x4b2508, 0x4b253c, 0x4b2744, 0x4b2570, 0x4b25a4, 0x4b25d8,
    0x4b260c, 0x4b2640, 0x4b2674, 0x4b26a8, 0x4b26dc, 0x4b2710, 0x4b2084, 0x4b20b0,
    0x4b20dc, 0x4b2100 };

/* view 2 */
static const DWORD k2_hide[] = {
    0x4b212c, 0x4b2c18, 0x4b2ae4, 0x4b2b48, 0x4b2c4c, 0x4b2b7c, 0x4b2c80, 0x4b2034,
    0x4b2b18 };
static const DWORD k2_show_a[] = {
    0x4b2084, 0x4b20b0, 0x4b2100, 0x4b21a0, 0x4b2230, 0x4b2264, 0x4b22cc, 0x4b2298,
    0x4b24a0, 0x4b22cc, 0x4b2300, 0x4b2334, 0x4b2368, 0x4b239c, 0x4b23d0, 0x4b2404,
    0x4b2438 };
static const DWORD k2_hide_b[] = { 0x4b21d0, 0x4b205c, 0x4b2200 };
static const DWORD k2_show_c[] = {
    0x4b24d4, 0x4b2508, 0x4b253c, 0x4b2744, 0x4b2570, 0x4b25a4, 0x4b25d8, 0x4b260c,
    0x4b2640, 0x4b2674, 0x4b26a8, 0x4b26dc };

/* view 6 */
static const DWORD k6_hide_a[] = {
    0x4b2c18, 0x4b2ae4, 0x4b2b48, 0x4b2c4c, 0x4b2b7c, 0x4b2c80, 0x4b2034, 0x4b2b18,
    0x4b2084, 0x4b20b0, 0x4b2100, 0x4b21a0, 0x4b2230, 0x4b2264, 0x4b22cc, 0x4b2298,
    0x4b24a0, 0x4b2300, 0x4b2334, 0x4b2368, 0x4b239c, 0x4b23d0, 0x4b2404, 0x4b2438,
    0x4b246c };
static const DWORD k6_show_b[] = { 0x4b21d0, 0x4b205c, 0x4b2200 };
static const DWORD k6_hide_c[] = {
    0x4b24d4, 0x4b2508, 0x4b253c, 0x4b2744, 0x4b2570, 0x4b25a4, 0x4b25d8, 0x4b260c,
    0x4b2640, 0x4b2674, 0x4b26a8, 0x4b26dc, 0x4b2710, 0x4b212c };

static void __cdecl SetCommScreenViewButtons_Port(BYTE *screen)
{
    WORD view = *(WORD *)(screen + 0x1a4);
    int i;

    if (view == 3) {
        SwapHelpContextId(0x18);
        SHOW(0x4b2034);
        for (i = 0; i < 9; i++) SHOW(MISSION_BTN_STATE(i));
        ShowList(k3_show, ARRAYSIZE(k3_show));
        HideList(k3_hide, ARRAYSIZE(k3_hide));
        HideList(k_tail, ARRAYSIZE(k_tail));
    } else if (view == 2) {
        SwapHelpContextId(0x17);
        for (i = 0; i < 9; i++) HIDE(MISSION_BTN_STATE(i));
        for (i = 0; i < 14; i++) HIDE(RANK_BTN_STATE(i));
        HideList(k2_hide, ARRAYSIZE(k2_hide));
        ShowList(k2_show_a, ARRAYSIZE(k2_show_a));
        HideList(k2_hide_b, ARRAYSIZE(k2_hide_b));
        ShowList(k2_show_c, ARRAYSIZE(k2_show_c));
        HideList(k_tail, ARRAYSIZE(k_tail));
        if (MOD_PointsToNextRank) {
            SHOW(SPARE_CAP_STATE);
            SHOW(SPARE_VAL_STATE);
        }
    } else if (view == 6) {
        SwapHelpContextId(0x1a);
        for (i = 0; i <= (int)screen[0x452]; i++) SHOW(RANK_BTN_STATE(i));
        for (i = 0; i < 9; i++) HIDE(MISSION_BTN_STATE(i));
        HideList(k6_hide_a, ARRAYSIZE(k6_hide_a));
        ShowList(k6_show_b, ARRAYSIZE(k6_show_b));
        HideList(k6_hide_c, ARRAYSIZE(k6_hide_c));
        ShowList(k_tail, ARRAYSIZE(k_tail));
    }
}

DEFINE_HOOK(SetCommScreenViewButtons, 0x413685, "\x53\x8B\x5C\x24\x08\x66\x8B\x83\xA4\x01\x00\x00",
            SetCommScreenViewButtons_Port);
