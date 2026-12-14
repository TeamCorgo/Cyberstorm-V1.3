/*
 * CloseHercBuyScreen @ 0x416bfa - closes the HercBuy screen if open: frees
 * SHELLHRC.bmx (+0x4c), clears the left panel, stops the hb_buy.flx player
 * (+0x5d) and marks it closed.
 *
 * C port of the original: same calls and order. On top of it the screen gets
 * its own control table back from HandleHercBuyInput's Load button
 * (MOD_HercBayLoadButton), so the next open lays out 49 controls again.
 */
#include "community.h"

static void __cdecl CloseHercBuyScreen_Port(BYTE *screen)
{
    if (*(void **)(screen + 0x10) == NULL)
        return;
    HercBuyLoadButton_Detach(screen);
    FreeResourceMemory(*(void **)(screen + 0x4c));
    *(void **)(screen + 0x4c) = NULL;
    CopyBufferRect(DISPLAY, 1, 0, 0, 0, 0, 0, 0x104, 0x1e0);
    Surface_BlitToDisplay(DISPLAY);
    StopFlicAnimation((int)(screen + 0x5d));
    *(void **)(screen + 0x10) = NULL;
}

DEFINE_HOOK(CloseHercBuyScreen, 0x416bfa, "\x53\x8B\x5C\x24\x08",
            CloseHercBuyScreen_Port);
