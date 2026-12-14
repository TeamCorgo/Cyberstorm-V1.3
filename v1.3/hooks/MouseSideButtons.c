/*
 * MouseSideButtons.c - MOD_MouseSideButtons: the mouse Back / Forward buttons
 * act as the , and . keys on every screen (in battle: previous / next unit, see
 * HandleBattleHotkeys 0x44bcd0, scan codes 0x33 / 0x34).
 * Not a CSTORM.EXE function: MainWndProc (0x4797f4) has no WM_XBUTTON* case,
 * so a WH_GETMESSAGE hook on the game's thread queues the same key event its
 * WM_CHAR case would (PushKeyEvent(scan code, character, 0)), installed by
 * MouseSideButtons_Install from the loader once the game's hooks are in.
 */
#include "community.h"

#define MainWndProc 0x4797f4

static HHOOK g_hook;

/* true when hwnd is (inside) a window of the game's own class - not one of our
   dialogs or a CWARSDLL.DLL one */
static BOOL IsGameWindow(HWND hwnd)
{
    HWND root = hwnd ? GetAncestor(hwnd, GA_ROOT) : NULL;

    return root != NULL && GetClassLongPtrA(root, GCLP_WNDPROC) == MainWndProc;
}

static LRESULT CALLBACK MouseSideButtonsProc(int code, WPARAM wp, LPARAM lp)
{
    const MSG *msg = (const MSG *)lp;

    /* PM_NOREMOVE peeks see the message again when it is removed */
    if (code == HC_ACTION && wp == PM_REMOVE && MOD_MouseSideButtons &&
        (msg->message == WM_XBUTTONDOWN || msg->message == WM_XBUTTONDBLCLK) &&
        IsGameWindow(msg->hwnd)) {
        switch (GET_XBUTTON_WPARAM(msg->wParam)) {
        case XBUTTON1:      /* Back */
            PushKeyEvent(0x33, ',', 0);
            break;
        case XBUTTON2:      /* Forward */
            PushKeyEvent(0x34, '.', 0);
            break;
        }
    }
    return CallNextHookEx(NULL, code, wp, lp);
}

void MouseSideButtons_Install(void)
{
    g_hook = SetWindowsHookExA(WH_GETMESSAGE, MouseSideButtonsProc, NULL, GetCurrentThreadId());
    Log("Mouse side buttons: hook %s\r\n", g_hook ? "installed" : "failed");
}
