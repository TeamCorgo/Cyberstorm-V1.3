/*
 * CompleteHercManageIntroAnimation @ 0x418776 - AnimateHercManageScreen state
 * 1 of the Herc Manage (upgrade) screen: when the hb_upg.flx intro has
 * finished (or at detail <= 50, which never plays it) dims the list area,
 * copies the right panel from the back buffer and moves to state 2.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_SkipHercBaseAnimations is on. The original plays the flic until
 * UpdateFlicAnimation reports it finished (bit 4); the switch takes the
 * low-detail path at once instead - the static panel picture the game draws
 * at low detail (state 0 skips it at high detail), then the dim and copy -
 * and stops the flic as the original does when it ends.
 */
#include "community.h"

#define SCREEN_FLIC(s)      ((int *)((BYTE *)(s) + 0xba))   /* hb_upg.flx player */
#define SCREEN_STATE(s)     (*((BYTE *)(s) + 0xad))         /* AnimateHercManageScreen state */
#define FLIC_FINISHED       0x04

static void ShowIntroEnd(BYTE *screen)
{
    UNREFERENCED_PARAMETER(screen);
    DrawDimmedRect(0x11, 0x1f, 0xd4, 0x1a9);
    CopyBufferRect(DISPLAY, 0, 1, 0xfa, 0, 0xfa, 0, 0x186, 0x1e0);
}

static void __cdecl CompleteHercManageIntroAnimation_Port(BYTE *screen)
{
    if (MOD_SkipHercBaseAnimations) {
        /* what state 0 draws at low detail */
        DrawImageResource(DISPLAY, (int *)(g_shellImages + 0x100), 0xf4, 0);
        ShowIntroEnd(screen);
        StopFlicAnimation((int)SCREEN_FLIC(screen));
    }
    else if (g_detailLevel < 0x33) {
        ShowIntroEnd(screen);
    }
    else {
        if ((UpdateFlicAnimation(SCREEN_FLIC(screen), (int)SHELL_BACKBUF) & FLIC_FINISHED) == 0)
            return;
        ShowIntroEnd(screen);
        StopFlicAnimation((int)SCREEN_FLIC(screen));
    }
    SCREEN_STATE(screen) = 2;
}

DEFINE_HOOK(CompleteHercManageIntroAnimation, 0x418776, "\x53\x56\x8B\x5C\x24\x0C",
            CompleteHercManageIntroAnimation_Port);
