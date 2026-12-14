/*
 * CloseMainMenuScreen @ 0x40791f - closes the Herc Base (MainMenu) screen if
 * open: frees BASELITE.BMX (+0x64), stops the 17 ambient flics (+0x14e) and the
 * drop-in flic (+0x82), marks it closed, stops sound 0xc, fades the palette,
 * resets the display, rebuilds the Special menu and stops the music.
 *
 * C port of the original: same calls and order. On top of it the screen gets
 * its own control table back from HandleMainMenuInput's Save Game item
 * (MOD_HercBaseSaveButton), so the next open lays out 24 controls again.
 */
#include "community.h"

#define HaltSoundEffectById GAME_FN(0x46c3af, void, (int id))
#define ResetDisplayAndFlip GAME_FN(0x4010b0, void, (void))
#define RebuildSpecialMenu  GAME_FN(0x476ea0, void, (void))
#define StopMusic           GAME_FN(0x41cab0, void, (void *player))
#define MUSIC_PLAYER        ((void *)0x4b74f4)

static void __cdecl CloseMainMenuScreen_Port(BYTE *screen)
{
    int i;

    /* detach even when already closed: a close that skipped us must not
       leave the next open with our table or count */
    HercBaseSaveButton_Detach(screen);
    if (*(void **)(screen + 0x10) == NULL)
        return;
    if (*(void **)(screen + 0x64) != NULL)
        FreeResourceMemory(*(void **)(screen + 0x64));
    *(void **)(screen + 0x64) = NULL;
    for (i = 0; i < 0x11; i++)
        StopFlicAnimation((int)(screen + 0x14e + i * 0x90));
    StopFlicAnimation((int)(screen + 0x82));
    *(void **)(screen + 0x10) = NULL;
    HaltSoundEffectById(0xc);
    PaletteScreen_FadeOut();
    ResetDisplayAndFlip();
    RebuildSpecialMenu();
    StopMusic(MUSIC_PLAYER);
}

DEFINE_HOOK(CloseMainMenuScreen, 0x40791f, "\x53\x56\x8B\x44\x24\x0C",
            CloseMainMenuScreen_Port);
