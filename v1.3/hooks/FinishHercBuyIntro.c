/*
 * FinishHercBuyIntro @ 0x416d9d - AnimateHercBuyScreen state 1 of the Herc Buy
 * screen: when the hb_buy.flx intro has finished (or at detail <= 50, which
 * never plays it) it draws the herc picture, dims the list area and switches
 * to state 2 (list active).
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_SkipHercBaseAnimations is on. The original plays the flic until
 * UpdateFlicAnimation reports it finished (bit 4); the switch takes the
 * low-detail path at once instead - stop the flic, draw the static panel and
 * the selected herc's picture - then the dim, copy and list setup.
 */
#include "community.h"

#define SCREEN_FLIC(s)      ((int *)((BYTE *)(s) + 0x5d))       /* hb_buy.flx player */
#define SCREEN_STATE(s)     (*((BYTE *)(s) + 0x50))             /* AnimateHercBuyScreen state */
#define SCREEN_IMAGES(s)    (*(BYTE **)((BYTE *)(s) + 0x4c))    /* chassis picture table */
#define SCREEN_SELECTED(s)  (*((BYTE *)(s) + 0xfd2))            /* selected list row */
#define SCREEN_CHASSIS(s)   ((BYTE *)(s) + 0x79a)               /* chassis id by row */
#define FLIC_FINISHED       0x04

static void __cdecl FinishHercBuyIntro_Port(BYTE *screen)
{
    int *flic = SCREEN_FLIC(screen);

    if (MOD_SkipHercBaseAnimations || g_detailLevel < 0x33) {
        StopFlicAnimation((int)flic);
        DrawImageResource(DISPLAY, (int *)(g_shellImages + 0x10c), 0x177, 0x2b);
        DrawImageResource(DISPLAY, (int *)(SCREEN_IMAGES(screen) + 4), 0, 0);
        DrawImageResource(DISPLAY, (int *)(SCREEN_IMAGES(screen) + 4 +
                                           SCREEN_CHASSIS(screen)[SCREEN_SELECTED(screen)] * 0xc), 0, 0);
        Surface_BlitToDisplay(DISPLAY);
    }
    else {
        if ((UpdateFlicAnimation(flic, (int)SHELL_BACKBUF) & FLIC_FINISHED) == 0)
            return;
        StopFlicAnimation((int)flic);
    }
    DrawDimmedRect(0xc, 0x1f, 0xd9, 0x1a9);
    CopyBufferRect(DISPLAY, 0, 1, 0, 0, 0, 0, 0x104, 0x1e0);
    SCREEN_STATE(screen) = 2;
    SetHercBuyButtonsState(screen);
    InvalidateShellScreenControls(screen);
    DrawShellScreenControls(screen);
}

DEFINE_HOOK(FinishHercBuyIntro, 0x416d9d, "\x53\x56\x8B\x5C\x24\x0C",
            FinishHercBuyIntro_Port);
