/*
 * CloseHercUpgradeScreen @ 0x419875 - closes the HercUpgrade screen if open:
 * frees the DMGHRC stream buffer (+0x68) and file (+0x4c), marks it closed
 * and unloads its string pool. Returns the herc count, 0 if it wasn't open.
 *
 * C port of the original: same calls and order. On top of it the screen gets
 * its own control table back from HandleHercUpgradeInput's Save, < and >
 * buttons (MOD_HercBaySaveButton / MOD_HercBayCycleButtons), so the next
 * open lays out 98 controls again.
 */
#include "community.h"

#define FreeGlobalMemory    GAME_FN(0x47eb40, void, (HGLOBAL mem))
#define FileStreamClose     GAME_FN(0x47e5a0, void, (void *stream))
#define UnloadStringPool    GAME_FN(0x47c320, void, (void *pool))
#define g_hercCount         GAME_VAR(0x4ae07b, int)

static int __cdecl CloseHercUpgradeScreen_Port(BYTE *screen)
{
    HGLOBAL buf;

    if (*(void **)(screen + 0x10) == NULL)
        return 0;
    HercUpgradeButtons_Detach(screen);
    buf = *(HGLOBAL *)(screen + 0x68);
    if (buf != NULL)
        FreeGlobalMemory(buf);
    FileStreamClose(screen + 0x4c);
    *(void **)(screen + 0x10) = NULL;
    UnloadStringPool((void *)0x511df0);
    return g_hercCount;
}

DEFINE_HOOK(CloseHercUpgradeScreen, 0x419875, "\x53\x56\x8B\x5C\x24\x0C",
            CloseHercUpgradeScreen_Port);
