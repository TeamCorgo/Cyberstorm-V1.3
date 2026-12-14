/*
 * CloseTopMenuScreen @ 0x408cca - closes the Top Menu (title screen) if open:
 * unloads the idle sounds, stops the herc promo flic (+0x55), marks it closed,
 * fades the palette, resets the display and halts its music (0x925).
 *
 * C port of the original: same calls and order. On top of it the screen gets
 * its own control table and Single Player row back from HandleTopMenuInput's
 * Load Career item (MOD_TopMenuLoadCareer), so the next open lays out 22
 * controls again.
 */
#include "community.h"

#define UnloadIdleSounds    GAME_FN(0x46c2d4, void, (int arg))
#define ResetDisplayAndFlip GAME_FN(0x4010b0, void, (void))
#define HaltMusicByTrackId  GAME_FN(0x41caf9, void, (void *player, int track))
#define MUSIC_PLAYER        ((void *)0x4b74f4)

static void __cdecl CloseTopMenuScreen_Port(BYTE *screen)
{
    if (*(void **)(screen + 0x10) == NULL)
        return;
    TopMenuLoadCareer_Detach(screen);
    UnloadIdleSounds(0);
    StopFlicAnimation((int)(screen + 0x55));
    *(void **)(screen + 0x10) = NULL;
    PaletteScreen_FadeOut();
    ResetDisplayAndFlip();
    HaltMusicByTrackId(MUSIC_PLAYER, 0x925);
}

DEFINE_HOOK(CloseTopMenuScreen, 0x408cca, "\x53\x8B\x5C\x24\x08",
            CloseTopMenuScreen_Port);
