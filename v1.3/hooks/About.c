/*
 * W?AppAbout$n(pnvuiuil)l @ 0x4781cf - DialogProc (stdcall) of the "AppAbout"
 * DialogBoxParamA in MainWndProc.
 * C port of the original: same calls, order and arguments, except while
 * MOD_About is on (our own About box instead of the game's dialog).
 */
#include "community.h"
#include <shellapi.h>
#include <stdio.h>
#include <windows.h>

static INT_PTR CALLBACK About_Port(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(wParam);
    UNREFERENCED_PARAMETER(lParam);

    switch (msg) {
    case WM_INITDIALOG:
        if (MOD_About) {
            SetDlgItemTextA(hDlg, 200, "V1.3 Community Patch");
            SetDlgItemTextA(hDlg, 201, "More info at: https://corgo.org/");
            return TRUE;
        } else {
            SetDlgItemTextA(hDlg, 200, STR_ABOUT_ITEM200);
            SetDlgItemTextA(hDlg, 201, *CSTORM_BUILD_STR);
            return TRUE;
        }
    case WM_COMMAND:
        EndDialog(hDlg, 1);
        //CommunityRefresh();   /* pick up community.ini edits made while the game runs */
        return FALSE;
    }
    return FALSE;
}

DEFINE_HOOK(About, 0x4781cf, "\x53\x8B\x44\x24\x0C\x3D\x10\x01\x00\x00",
            About_Port);
