/*
 * Credits.c - Help > Credits dialog (IDD_CREDITS in mods.rc). Names with
 * clickable SysLink hyperlinks that open in the default browser. Runs in the
 * Mods dialog's Common Controls 6 activation context (SysLink needs it) and
 * follows the system app mode, light or dark.
 */
#include "mods.h"
#include <commctrl.h>
#include <shellapi.h>
#include <uxtheme.h>

#define DWMWA_DARK_MODE 20  /* DWMWA_USE_IMMERSIVE_DARK_MODE */
#define DWMWA_CORNERS   33  /* 2 = rounded */

static BOOL    g_dark;
static HBRUSH  g_bg;
static HFONT   g_titleFont;

static BOOL IsSystemDark(void)
{
    DWORD light = 1, size = sizeof(light);

    RegGetValueA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 "AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
    return light == 0;
}

static void SetDwmAttr(HWND hwnd, DWORD attr, DWORD value)
{
    typedef HRESULT (WINAPI *SetAttr)(HWND, DWORD, LPCVOID, DWORD);
    HMODULE dwm = LoadLibraryA("dwmapi.dll");
    SetAttr set = dwm ? (SetAttr)(void *)GetProcAddress(dwm, "DwmSetWindowAttribute") : NULL;

    if (set != NULL)
        set(hwnd, attr, &value, sizeof(value));
    if (dwm != NULL)
        FreeLibrary(dwm);
}

static void InitDialog(HWND dlg)
{
    LOGFONTA lf;
    HDC dc = GetDC(dlg);
    HWND btn = GetDlgItem(dlg, IDOK);

    g_dark = IsSystemDark();
    g_bg = CreateSolidBrush(g_dark ? RGB(0x2b, 0x2b, 0x2b) : RGB(0xff, 0xff, 0xff));
    GetObjectA((HFONT)SendMessageA(dlg, WM_GETFONT, 0, 0), sizeof(lf), &lf);
    lf.lfHeight = -MulDiv(12, GetDeviceCaps(dc, LOGPIXELSY), 72);
    lf.lfWeight = FW_SEMIBOLD;
    ReleaseDC(dlg, dc);
    g_titleFont = CreateFontIndirectA(&lf);
    SendDlgItemMessageA(dlg, IDC_CREDITS_TITLE, WM_SETFONT, (WPARAM)g_titleFont, FALSE);

    SetDwmAttr(dlg, DWMWA_DARK_MODE, g_dark);
    SetDwmAttr(dlg, DWMWA_CORNERS, 2);
    if (g_dark)
        SetWindowTheme(btn, L"DarkMode_Explorer", NULL);
}

static INT_PTR CALLBACK CreditsProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        InitDialog(dlg);
        return TRUE;

    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        SetBkColor((HDC)wp, g_dark ? RGB(0x2b, 0x2b, 0x2b) : RGB(0xff, 0xff, 0xff));
        SetTextColor((HDC)wp, g_dark ? RGB(0xff, 0xff, 0xff) : RGB(0x1a, 0x1a, 0x1a));
        return (INT_PTR)g_bg;

    case WM_NOTIFY: {
        const NMHDR *hdr = (const NMHDR *)lp;

        if (hdr->code == NM_CLICK || hdr->code == NM_RETURN) {
            const NMLINK *link = (const NMLINK *)lp;

            ShellExecuteW(dlg, L"open", link->item.szUrl, NULL, NULL, SW_SHOWNORMAL);
            return TRUE;
        }
        break;
    }

    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        break;

    case WM_DESTROY:
        DeleteObject(g_bg);
        DeleteObject(g_titleFont);
        g_bg = NULL;
        g_titleFont = NULL;
        break;
    }
    return FALSE;
}

void ShowCreditsDialog(HWND owner)
{
    HMODULE self;
    ACTCTXA ctx = { sizeof(ctx) };
    HANDLE actCtx;
    ULONG_PTR cookie = 0;
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_LINK_CLASS };

    if (!GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCTSTR)ShowCreditsDialog, &self))
        return;
    ctx.dwFlags = ACTCTX_FLAG_HMODULE_VALID | ACTCTX_FLAG_RESOURCE_NAME_VALID;
    ctx.hModule = self;
    ctx.lpResourceName = MAKEINTRESOURCEA(IDR_MODS_MANIFEST);
    actCtx = CreateActCtxA(&ctx);
    if (actCtx != INVALID_HANDLE_VALUE)
        ActivateActCtx(actCtx, &cookie);
    InitCommonControlsEx(&icc);     /* registers SysLink (inside the v6 context) */
    DialogBoxParamA(self, MAKEINTRESOURCEA(IDD_CREDITS), owner, CreditsProc, 0);
    if (actCtx != INVALID_HANDLE_VALUE) {
        DeactivateActCtx(0, cookie);
        ReleaseActCtx(actCtx);
    }
}
