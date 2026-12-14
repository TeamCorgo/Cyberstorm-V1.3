/*
 * ShowMessageViaUiDll @ 0x477295 - shows a message box through the UI DLL:
 * ordinal 7 (flags 0), or in network games ordinal 8 with a 14 s timeout.
 * Refocuses the main window first, then plays click sound 0x19f and sets a
 * 50 ms input debounce.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_SkipLoadConfirmation is on. SaveGame_LoadFromFile ends a load with
 * "Game loaded successfully." plus "Returning to Herc Base." or "Entering the
 * battlefield." - a box whose only button is Done. Those two calls return at
 * once; everything around them (the Herc Base PushKeyEvent included) still runs.
 */
#include "community.h"

/* UI DLL ordinals 7/8, resolved at startup into these pointers */
typedef void (__cdecl *UiDllMessageFn)(HWND owner, const char *text, int flags, int timeoutMs);

#define g_netGame           GAME_VAR(0x4f5cdc, DWORD)  /* network game: timed box */
#define g_mainWnd           GAME_VAR(0x51253c, HWND)
#define g_inputDebounce     GAME_VAR(0x512590, DWORD)   /* tick input is ignored until */
#define UiDll_MessageBox    GAME_VAR(0x512514, UiDllMessageFn)  /* ordinal 7 */
#define UiDll_TimedMessage  GAME_VAR(0x512518, UiDllMessageFn)  /* ordinal 8 */

/* return addresses of SaveGame_LoadFromFile's two "Game loaded successfully." calls */
#define RET_LOADED_HERCBASE     0x4795fa
#define RET_LOADED_BATTLEFIELD  0x479638

static void __cdecl ShowMessageViaUiDll_Port(const char *text)
{
    if (MOD_SkipLoadConfirmation) {
        DWORD ret = (DWORD)(UINT_PTR)__builtin_return_address(0);
        if (ret == RET_LOADED_HERCBASE || ret == RET_LOADED_BATTLEFIELD)
            return;
    }
    if (g_netGame == 0) {
        RestoreAndFocusMainWindow();
        UiDll_MessageBox(g_mainWnd, text, 0, 0);
    }
    else {
        RestoreAndFocusMainWindow();
        UiDll_TimedMessage(g_mainWnd, text, 0, 14000);
    }
    StartSoundEffect(0x19f, NULL);
    g_inputDebounce = GetTickCountMs() + 0x32;
}

DEFINE_HOOK(ShowMessageViaUiDll, 0x477295, "\x53\x56\xA1\xDC\x5C\x4F\x00",
            ShowMessageViaUiDll_Port);
