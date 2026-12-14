/* mods.c - "INI Toggle" dialog: community.ini [BALANCE], [TWEAK], [QOL] and [TIMESAVERS] mod switches,
 * each with a master box that shows all / none / some, one tab per section. Layout lives in
 * mods.rc. Loads from community.ini on open; Save writes back, Cancel discards. */
#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <shlwapi.h>
#include <vssym32.h>
#include "community.h"
#include "mods.h"

#ifdef _MSC_VER
#pragma comment(lib, "shlwapi.lib")
#endif

typedef struct {
    int         master;     /* children are master+1 .. master+count */
    const char *section;    /* community.ini section */
    int         count;
    const char *keys[18];
} CheckGroup;

static const CheckGroup g_groups[] = {
    { IDC_BALANCE, "BALANCE", 6, { "MOD_Parts", "MOD_Weapons", "MOD_Chassis",
                                   "MOD_Cybrid_Units", "MOD_Cybrid_Buildings",
                                   "MOD_Bioderms" } },
    { IDC_TWEAK, "TWEAK", 8, { "MOD_MissesHitWhereTheyLand", "MOD_RotateUsingBattery",
                               "MOD_PersistentWrecks", "MOD_NoReturnFireBait",
                               "MOD_StopWhenShot", "MOD_ShieldsForwardBias",
                               "MOD_ShieldsBiasOnLanding", "MOD_SensorAmpAlwaysPlusOne" } },
    { IDC_QOL,   "QOL",   9, { "MOD_About", "MOD_MinimapMoveCost", "MOD_Shell",
                               "MOD_MissionSeed", "MOD_PointsToNextRank",
                               "MOD_ShowPartlySeenBases", "MOD_BioRoomSinglePress",
                               "MOD_BiodermCommunityNames", "MOD_MusicFolder" } },
    { IDC_TIME,  "TIMESAVERS", 18, { "MOD_SimpleHercBay", "MOD_SkipLoadConfirmation",
                               "MOD_SkipPromotionVideos", "MOD_SkipHercBaseAnimations",
                               "MOD_DirectExit", "MOD_HercBaySaveButton",
                               "MOD_HercBayCycleButtons", "MOD_MouseSideButtons",
                               "MOD_HercBayLoadButton", "MOD_HercBaseSaveButton",
                               "MOD_TopMenuLoadCareer", "MOD_HercSaveDefaultName",
                               "MOD_CareerSaveDefaultName", "MOD_BattleSaveDefaultName",
                               "MOD_HercSaveAddsToBuyList", "MOD_HercBaseRepairButton",
                               "MOD_HercBaseLinkButton", "MOD_HercBaySellNextHerc" } },
};

/* Minimap Default View choices, in the game's Mini-Map menu order:
   community.ini [MINIMAP] DefaultView = COMMUNITY_MinimapViews[mode] */
static const struct {
    int         mode;
    const char *label;
} g_minimapViews[] = {
    { MINIMAP_ELEVATION,      "Elevation (Default)" },
    { MINIMAP_TERRAIN_COLORS, "Terrain Colors" },
    { MINIMAP_TERRAIN_TYPE,   "Terrain Type" },
    { MINIMAP_SENSOR_RANGE,   "Sensor Range" },
    { MINIMAP_ORE,            "Ore Locations" },
    { MINIMAP_MOVE_COST,      "Movement Cost" },
};

#define CMD_ABOUT  0x7662  /* Help > &About... in CSTORM.EXE's APPMENU */
#define CMD_MODS   0x7F00  /* our Help > &Mods (unused by the game) */
#define CMD_CREDITS 0x7F02 /* our Help > &Credits (0x7F01 is Mini-Map > Show Movement Cost) */

static char    g_ini[MAX_PATH];
static HHOOK   g_hook;
static WNDPROC g_gameWndProc;

/* master = checked if all children are, unchecked if none, mixed otherwise */
static void UpdateMaster(HWND dlg, const CheckGroup *g)
{
    int i, on = 0;

    for (i = 0; i < g->count; i++)
        on += IsDlgButtonChecked(dlg, g->master + 1 + i) == BST_CHECKED;
    CheckDlgButton(dlg, g->master,
                   on == g->count ? BST_CHECKED : on == 0 ? BST_UNCHECKED : BST_INDETERMINATE);
}

static void LoadGroup(HWND dlg, const CheckGroup *g)
{
    int i;

    for (i = 0; i < g->count; i++)
        CheckDlgButton(dlg, g->master + 1 + i,
                       GetPrivateProfileIntA(g->section, g->keys[i], 0, g_ini) ? BST_CHECKED : BST_UNCHECKED);
    UpdateMaster(dlg, g);
}

static void SaveGroup(HWND dlg, const CheckGroup *g)
{
    int i;

    for (i = 0; i < g->count; i++)
        WritePrivateProfileStringA(g->section, g->keys[i],
                                   IsDlgButtonChecked(dlg, g->master + 1 + i) == BST_CHECKED ? "1" : "0",
                                   g_ini);
}

/* Cybrids (v1.2) is outside the BALANCE group: it replaces Cybrid loadouts and
   Cybrid buildings, so it and those two are never checked together */
static void LoadCybridV12(HWND dlg)
{
    CheckDlgButton(dlg, IDC_BALANCE_CYBRIDV12,
                   GetPrivateProfileIntA("BALANCE", "MOD_Cybrid_V12", 0, g_ini) ? BST_CHECKED : BST_UNCHECKED);
    if (IsDlgButtonChecked(dlg, IDC_BALANCE_CYBRIDV12) == BST_CHECKED) {
        CheckDlgButton(dlg, IDC_BALANCE_CYBRIDS, BST_UNCHECKED);
        CheckDlgButton(dlg, IDC_BALANCE_CYBRIDBLDG, BST_UNCHECKED);
    }
}

static void SaveCybridV12(HWND dlg)
{
    WritePrivateProfileStringA("BALANCE", "MOD_Cybrid_V12",
                               IsDlgButtonChecked(dlg, IDC_BALANCE_CYBRIDV12) == BST_CHECKED ? "1" : "0",
                               g_ini);
}

/* after a click on id: clear the other side of the v1.2 / community choice */
static void ExclusiveCybrids(HWND dlg, int id)
{
    if (GetDlgItem(dlg, IDC_BALANCE_CYBRIDV12) == NULL)
        return;
    if (id == IDC_BALANCE_CYBRIDV12) {
        if (IsDlgButtonChecked(dlg, id) == BST_CHECKED) {
            CheckDlgButton(dlg, IDC_BALANCE_CYBRIDS, BST_UNCHECKED);
            CheckDlgButton(dlg, IDC_BALANCE_CYBRIDBLDG, BST_UNCHECKED);
        }
    } else if (IsDlgButtonChecked(dlg, IDC_BALANCE_CYBRIDS) == BST_CHECKED ||
               IsDlgButtonChecked(dlg, IDC_BALANCE_CYBRIDBLDG) == BST_CHECKED) {
        CheckDlgButton(dlg, IDC_BALANCE_CYBRIDV12, BST_UNCHECKED);
    }
}

/* fill the drop-down and select community.ini's DefaultView (Elevation if missing/unknown) */
static void LoadMinimapView(HWND dlg)
{
    HWND combo = GetDlgItem(dlg, IDC_MINIMAP_VIEW);
    char view[32];
    int i, sel = 0;

    GetPrivateProfileStringA("MINIMAP", "DefaultView", "", view, sizeof(view), g_ini);
    for (i = 0; i < (int)ARRAYSIZE(g_minimapViews); i++) {
        SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM)g_minimapViews[i].label);
        if (lstrcmpiA(view, COMMUNITY_MinimapViews[g_minimapViews[i].mode]) == 0)
            sel = i;
    }
    SendMessageA(combo, CB_SETCURSEL, sel, 0);
}

static void SaveMinimapView(HWND dlg)
{
    int sel = (int)SendDlgItemMessageA(dlg, IDC_MINIMAP_VIEW, CB_GETCURSEL, 0, 0);

    if (sel >= 0 && sel < (int)ARRAYSIZE(g_minimapViews))
        WritePrivateProfileStringA("MINIMAP", "DefaultView",
                                   COMMUNITY_MinimapViews[g_minimapViews[sel].mode], g_ini);
}

/* Help Documents choices, by HELP_* mode: community.ini [HELP] Mode = COMMUNITY_HelpModes[mode] */
static const char *const g_helpModes[HELP_MODES] = {
    "Online (Default)", "Offline (manual.pdf)",
};

/* fill the drop-down and select community.ini's Mode (Online if missing/unknown) */
static void LoadHelpMode(HWND dlg)
{
    HWND combo = GetDlgItem(dlg, IDC_HELP_MODE);
    char mode[32];
    int i, sel = HELP_ONLINE;

    GetPrivateProfileStringA("HELP", "Mode", "", mode, sizeof(mode), g_ini);
    for (i = 0; i < HELP_MODES; i++) {
        SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM)g_helpModes[i]);
        if (lstrcmpiA(mode, COMMUNITY_HelpModes[i]) == 0)
            sel = i;
    }
    SendMessageA(combo, CB_SETCURSEL, sel, 0);
}

static void SaveHelpMode(HWND dlg)
{
    int sel = (int)SendDlgItemMessageA(dlg, IDC_HELP_MODE, CB_GETCURSEL, 0, 0);

    if (sel >= 0 && sel < HELP_MODES)
        WritePrivateProfileStringA("HELP", "Mode", COMMUNITY_HelpModes[sel], g_ini);
}

/* Shields Forward Bias slider: community.ini [TWEAK] ShieldsForwardBias, 0 (even) to
   SHIELD_BIAS_MAX; it and Apply Bias on Landing are usable only while the
   Shields Forward Bias check box is on */
/* shown as 50% (0, even) .. 100% (SHIELD_BIAS_MAX); community.ini keeps the raw value */
static void ShowShieldBias(HWND dlg)
{
    char text[8];
    int v = (int)SendDlgItemMessageA(dlg, IDC_SHIELD_BIAS, TBM_GETPOS, 0, 0);

    wsprintfA(text, "%d%%", 50 + (v * 50 + SHIELD_BIAS_MAX / 2) / SHIELD_BIAS_MAX);
    SetDlgItemTextA(dlg, IDC_SHIELD_BIAS_VALUE, text);
}

static void EnableShieldBias(HWND dlg)
{
    BOOL on = IsDlgButtonChecked(dlg, IDC_TWEAK_SHIELDSFORWARDBIAS) == BST_CHECKED;

    if (GetDlgItem(dlg, IDC_SHIELD_BIAS) == NULL)   /* not the Tweaks page */
        return;
    EnableWindow(GetDlgItem(dlg, IDC_SHIELD_BIAS), on);
    /* the value label stays enabled (a disabled static draws embossed, doubled
       on the dark page); WM_CTLCOLORSTATIC greys it instead */
    InvalidateRect(GetDlgItem(dlg, IDC_SHIELD_BIAS_VALUE), NULL, TRUE);
    EnableWindow(GetDlgItem(dlg, IDC_TWEAK_SHIELDSBIASONLANDING), on);
}

static void LoadShieldBias(HWND dlg)
{
    int v = (int)GetPrivateProfileIntA("TWEAK", "ShieldsForwardBias", SHIELD_BIAS_DEFAULT, g_ini);

    SendDlgItemMessageA(dlg, IDC_SHIELD_BIAS, TBM_SETRANGE, FALSE, MAKELPARAM(0, SHIELD_BIAS_MAX));
    SendDlgItemMessageA(dlg, IDC_SHIELD_BIAS, TBM_SETPAGESIZE, 0, 6);
    SendDlgItemMessageA(dlg, IDC_SHIELD_BIAS, TBM_SETPOS, TRUE,
                        v < 0 ? 0 : v > SHIELD_BIAS_MAX ? SHIELD_BIAS_MAX : v);
    ShowShieldBias(dlg);
    EnableShieldBias(dlg);
}

static void SaveShieldBias(HWND dlg)
{
    char text[8];

    wsprintfA(text, "%d", (int)SendDlgItemMessageA(dlg, IDC_SHIELD_BIAS, TBM_GETPOS, 0, 0));
    WritePrivateProfileStringA("TWEAK", "ShieldsForwardBias", text, g_ini);
}

/* ---------------------------------------------------------------------------
 * The switches live on child pages, one per section, under a tab strip
 * (IDC_MODS_TABS, drawn here). The outer dialog (IDD_MODS) holds the strip,
 * the pages and the Save/Cancel buttons. Only the selected page is shown; a
 * page taller than the view gets its own vertical scroll bar.
 * ------------------------------------------------------------------------- */

#define SCROLL_LINE 16  /* pixels per arrow click; a wheel notch is 3 */

/* tabs in strip order, with their page templates */
static const struct {
    const char *label;
    int         page;
} g_tabs[] = {
    { "Balance Changes", IDD_MODS_BALANCE },
    { "Tweaks",          IDD_MODS_TWEAKS },
    { "Quality of Life", IDD_MODS_QOL },
    { "Time Savers",     IDD_MODS_TIME },
};
#define TAB_COUNT ((int)ARRAYSIZE(g_tabs))

static HWND g_pages[TAB_COUNT]; /* the pages while the dialog is open */
static int  g_tab;              /* selected tab, kept between openings */
static int  g_tabHot = -1;      /* tab under the mouse */

/* Windows 11 dialog look: content panel, footer with a hairline above it,
   selector-bar tabs with an accent underline, rounded window corners - in
   light or dark, following Settings > Personalization > Colors > app mode (live) */
typedef struct {
    COLORREF content, footer, divider, text, textOff, tabIdle, frame;
} Palette;

static const Palette g_lightPal = {
    RGB(0xff, 0xff, 0xff), RGB(0xf3, 0xf3, 0xf3), RGB(0xe5, 0xe5, 0xe5),
    RGB(0x1a, 0x1a, 0x1a), RGB(0xa0, 0xa0, 0xa0), RGB(0x5f, 0x5f, 0x5f),
    RGB(0xd5, 0xd5, 0xd5) };
static const Palette g_darkPal = {
    RGB(0x2b, 0x2b, 0x2b), RGB(0x20, 0x20, 0x20), RGB(0x1d, 0x1d, 0x1d),
    RGB(0xff, 0xff, 0xff), RGB(0x78, 0x78, 0x78), RGB(0xc5, 0xc5, 0xc5),
    RGB(0x4a, 0x4a, 0x4a) };

static const Palette *g_pal = &g_lightPal;
static BOOL     g_dark;
static COLORREF g_accent;               /* selected tab's underline */
static HBRUSH   g_contentBrush, g_footerBrush;
static HFONT    g_tabFont, g_tabBoldFont;

#define DWMWA_DARK_MODE     20  /* DWMWA_USE_IMMERSIVE_DARK_MODE: dark title bar */
#define DWMWA_CORNERS       33  /* DWMWA_WINDOW_CORNER_PREFERENCE, 2 = DWMWCP_ROUND */

/* DwmSetWindowAttribute(hwnd, attr, &value) - loaded at run time; older
   Windows ignores attributes it doesn't know */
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

/* app mode in Settings: AppsUseLightTheme = 0 means dark (missing = light) */
static BOOL IsSystemDark(void)
{
    DWORD light = 1, size = sizeof(light);

#ifdef MODS_TEST_DARK   /* dialog test builds only */
    return TRUE;
#endif
#ifdef MODS_TEST_LIGHT
    return FALSE;
#endif

    RegGetValueA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 "AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
    return light == 0;
}

/* Windows 11's accent fill: AccentPalette holds 8 RGBA entries (light 3..1,
   accent, dark 1..3, unused); light mode uses dark 1, dark mode light 2.
   Without it (older Windows) the classic highlight colour. */
static COLORREF GetAccentColor(BOOL dark)
{
    BYTE pal[32];
    DWORD size = sizeof(pal);
    const BYTE *c = pal + (dark ? 1 : 4) * 4;

    if (RegGetValueA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                     "AccentPalette", RRF_RT_REG_BINARY, NULL, pal, &size) != ERROR_SUCCESS ||
        size < sizeof(pal))
        return GetSysColor(COLOR_HIGHLIGHT);
    return RGB(c[0], c[1], c[2]);
}

/* the dialog font at `pt` points and `weight`, for the tab strip */
static HFONT CreateDialogFont(HWND dlg, int pt, int weight)
{
    LOGFONTA lf;
    HDC dc = GetDC(dlg);

    GetObjectA((HFONT)SendMessageA(dlg, WM_GETFONT, 0, 0), sizeof(lf), &lf);
    lf.lfHeight = -MulDiv(pt, GetDeviceCaps(dc, LOGPIXELSY), 72);
    lf.lfWeight = weight;
    ReleaseDC(dlg, dc);
    return CreateFontIndirectA(&lf);
}

static void DestroyTheme(void)
{
    DeleteObject(g_contentBrush);
    DeleteObject(g_footerBrush);
    DeleteObject(g_tabFont);
    DeleteObject(g_tabBoldFont);
    g_contentBrush = g_footerBrush = NULL;
    g_tabFont = g_tabBoldFont = NULL;
}

static BOOL CALLBACK SetChildTheme(HWND child, LPARAM dark)
{
    char cls[16];

    /* the drop-down's dark look is the common file dialog's */
    GetClassNameA(child, cls, sizeof(cls));
    if (lstrcmpiA(cls, "ComboBox") == 0)
        SetWindowTheme(child, dark ? L"DarkMode_CFD" : NULL, NULL);
    else
        SetWindowTheme(child, dark ? L"DarkMode_Explorer" : NULL, NULL);
    return TRUE;
}

/* pick the palette from the app mode and apply it to the dialog, the pages
   and every control (title bar, buttons, scroll bar), then repaint. Called
   when the dialog opens and again when the app mode or accent changes. */
static void ApplyTheme(HWND dlg)
{
    g_dark = IsSystemDark();
    g_pal = g_dark ? &g_darkPal : &g_lightPal;
    g_accent = GetAccentColor(g_dark);
    DeleteObject(g_contentBrush);
    DeleteObject(g_footerBrush);
    g_contentBrush = CreateSolidBrush(g_pal->content);
    g_footerBrush = CreateSolidBrush(g_pal->footer);
    if (g_tabFont == NULL) {
        g_tabFont = CreateDialogFont(dlg, 10, FW_NORMAL);
        g_tabBoldFont = CreateDialogFont(dlg, 10, FW_SEMIBOLD);
    }

    SetDwmAttr(dlg, DWMWA_DARK_MODE, g_dark);
    SetDwmAttr(dlg, DWMWA_CORNERS, 2);
    EnumChildWindows(dlg, SetChildTheme, g_dark);    /* also the pages and their controls */
    RedrawWindow(dlg, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
}

/* ---------------------------------------------------------------------------
 * Tab strip: a Windows 11 selector bar. Each tab is its label (semibold when
 * selected) with an accent underline under the selected one. Click a tab, or
 * focus the strip and use Left/Right/Home/End; Ctrl+Tab / Ctrl+Shift+Tab and
 * Ctrl+PgDn / Ctrl+PgUp work anywhere in the dialog (ModsMsgFilter). The strip
 * tells the dialog with WM_COMMAND(IDC_MODS_TABS, TABN_SELECT).
 * ------------------------------------------------------------------------- */

#define TABS_CLASS  "CommunityModsTabs"
#define TABN_SELECT 1

/* tab i's rectangle in the strip: labels in a row from the pages' left margin */
static void GetTabRect(HWND strip, HDC dc, int i, RECT *rc)
{
    RECT unit = { 14, 0, 10, 0 };   /* left margin, padding either side (dialog units) */
    HFONT old = (HFONT)SelectObject(dc, g_tabBoldFont);
    int x, n;
    SIZE sz;

    MapDialogRect(GetParent(strip), &unit);
    GetClientRect(strip, rc);
    x = unit.left - unit.right;     /* the first label lines up with the page's left margin */
    for (n = 0; n <= i; n++) {
        GetTextExtentPoint32A(dc, g_tabs[n].label, lstrlenA(g_tabs[n].label), &sz);
        rc->left = x;
        rc->right = x + sz.cx + 2 * unit.right;
        x = rc->right;
    }
    SelectObject(dc, old);
}

static int HitTestTab(HWND strip, int x, int y)
{
    HDC dc = GetDC(strip);
    POINT pt = { x, y };
    RECT rc;
    int i, hit = -1;

    for (i = 0; i < TAB_COUNT && hit < 0; i++) {
        GetTabRect(strip, dc, i, &rc);
        if (PtInRect(&rc, pt))
            hit = i;
    }
    ReleaseDC(strip, dc);
    return hit;
}

static void PaintTabs(HWND strip, HDC dc)
{
    RECT client, rc, line;
    HBRUSH accent;
    int i, thick = MulDiv(3, GetDeviceCaps(dc, LOGPIXELSY), 96);

    GetClientRect(strip, &client);
    FillRect(dc, &client, g_contentBrush);
    SetBkMode(dc, TRANSPARENT);
    for (i = 0; i < TAB_COUNT; i++) {
        GetTabRect(strip, dc, i, &rc);
        SelectObject(dc, i == g_tab ? g_tabBoldFont : g_tabFont);
        SetTextColor(dc, i == g_tab || i == g_tabHot ? g_pal->text : g_pal->tabIdle);
        rc.bottom -= 2 * thick;
        DrawTextA(dc, g_tabs[i].label, -1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        if (i == g_tab) {
            /* underline: a pill under the middle of the label */
            SetRect(&line, rc.left + (rc.right - rc.left) / 3, client.bottom - 2 * thick,
                    rc.right - (rc.right - rc.left) / 3, client.bottom - thick);
            accent = CreateSolidBrush(g_accent);
            SelectObject(dc, accent);
            SelectObject(dc, GetStockObject(NULL_PEN));
            RoundRect(dc, line.left, line.top, line.right + 1, line.bottom + 1, thick, thick);
            SelectObject(dc, GetStockObject(WHITE_BRUSH));
            DeleteObject(accent);
            if (GetFocus() == strip &&
                !(SendMessageA(strip, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
                SetTextColor(dc, g_pal->text);
                InflateRect(&rc, -2, 2);
                DrawFocusRect(dc, &rc);
            }
        }
    }
}

/* select tab i (wrapping) and tell the dialog */
static void SelectTab(HWND strip, int i)
{
    i = (i + TAB_COUNT) % TAB_COUNT;
    if (i == g_tab)
        return;
    g_tab = i;
    InvalidateRect(strip, NULL, TRUE);
    SendMessageA(GetParent(strip), WM_COMMAND, MAKEWPARAM(IDC_MODS_TABS, TABN_SELECT), (LPARAM)strip);
}

static LRESULT CALLBACK TabsWndProc(HWND strip, UINT msg, WPARAM wp, LPARAM lp)
{
    TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE };
    PAINTSTRUCT ps;
    int hot;

    switch (msg) {
    case WM_PAINT:
        PaintTabs(strip, BeginPaint(strip, &ps));
        EndPaint(strip, &ps);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_MOUSEMOVE:
        hot = HitTestTab(strip, (short)LOWORD(lp), (short)HIWORD(lp));
        if (hot != g_tabHot) {
            g_tabHot = hot;
            InvalidateRect(strip, NULL, FALSE);
        }
        tme.hwndTrack = strip;
        TrackMouseEvent(&tme);
        return 0;

    case WM_MOUSELEAVE:
        g_tabHot = -1;
        InvalidateRect(strip, NULL, FALSE);
        return 0;

    case WM_LBUTTONDOWN:
        hot = HitTestTab(strip, (short)LOWORD(lp), (short)HIWORD(lp));
        if (hot >= 0)
            SelectTab(strip, hot);
        return 0;

    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;

    case WM_KEYDOWN:
        switch (wp) {
        case VK_LEFT:  SelectTab(strip, g_tab - 1); return 0;
        case VK_RIGHT: SelectTab(strip, g_tab + 1); return 0;
        case VK_HOME:  SelectTab(strip, 0); return 0;
        case VK_END:   SelectTab(strip, TAB_COUNT - 1); return 0;
        }
        break;

    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(strip, NULL, FALSE);
        return 0;

    case WM_UPDATEUISTATE:      /* focus rect shown or hidden (Alt / Tab pressed) */
        DefWindowProcA(strip, msg, wp, lp);
        InvalidateRect(strip, NULL, FALSE);
        return 0;
    }
    return DefWindowProcA(strip, msg, wp, lp);
}

/* show the selected tab's page, hide the others */
static void ShowSelectedPage(void)
{
    int i;

    for (i = 0; i < TAB_COUNT; i++)
        if (g_pages[i] != NULL)
            ShowWindow(g_pages[i], i == g_tab ? SW_SHOW : SW_HIDE);
}

/* Ctrl+Tab family, seen by a WH_MSGFILTER hook while the dialog runs: the
   modal loop would otherwise hand them to the focused control */
static HHOOK g_msgFilter;
static HWND  g_tabStrip;

static LRESULT CALLBACK ModsMsgFilter(int code, WPARAM wp, LPARAM lp)
{
    const MSG *m = (const MSG *)lp;

    if (code == MSGF_DIALOGBOX && m->message == WM_KEYDOWN && g_tabStrip != NULL &&
        GetKeyState(VK_CONTROL) < 0) {
        if (m->wParam == VK_TAB) {
            SelectTab(g_tabStrip, g_tab + (GetKeyState(VK_SHIFT) < 0 ? -1 : 1));
            return 1;
        }
        if (m->wParam == VK_NEXT || m->wParam == VK_PRIOR) {
            SelectTab(g_tabStrip, g_tab + (m->wParam == VK_NEXT ? 1 : -1));
            return 1;
        }
    }
    return CallNextHookEx(g_msgFilter, code, wp, lp);
}

/* NM_CUSTOMDRAW for a check box on the page. Themed check boxes draw their
   label in the theme's (black) text colour whatever WM_CTLCOLOR* says, so in
   dark mode the box and label are drawn here; light mode keeps the default. */
static LRESULT DrawCheckBox(const NMCUSTOMDRAW *cd)
{
    HWND btn = cd->hdr.hwndFrom;
    HDC dc = cd->hdc;
    RECT rc = cd->rc, glyph, text;
    WCHAR label[128];
    LRESULT check, state;
    HTHEME theme;
    HFONT oldFont;
    SIZE size = { 13, 13 };
    int part;

    if (!g_dark || cd->dwDrawStage != CDDS_PREPAINT || cd->hdr.idFrom == IDC_SHIELD_BIAS)
        return CDRF_DODEFAULT;

    check = SendMessageW(btn, BM_GETCHECK, 0, 0);
    state = SendMessageW(btn, BM_GETSTATE, 0, 0);
    part = check == BST_CHECKED ? CBS_CHECKEDNORMAL :
           check == BST_INDETERMINATE ? CBS_MIXEDNORMAL : CBS_UNCHECKEDNORMAL;
    part += !IsWindowEnabled(btn) ? 3 : (state & BST_PUSHED) ? 2 : (state & BST_HOT) ? 1 : 0;

    FillRect(dc, &rc, g_contentBrush);
    theme = OpenThemeData(btn, L"Button");
    if (theme != NULL)
        GetThemePartSize(theme, dc, BP_CHECKBOX, part, NULL, TS_DRAW, &size);
    SetRect(&glyph, rc.left, rc.top + (rc.bottom - rc.top - size.cy) / 2,
            rc.left + size.cx, rc.top + (rc.bottom - rc.top - size.cy) / 2 + size.cy);
    if (theme != NULL) {
        DrawThemeBackground(theme, dc, BP_CHECKBOX, part, &glyph, NULL);
        CloseThemeData(theme);
    } else {
        DrawFrameControl(dc, &glyph, DFC_BUTTON, DFCS_BUTTONCHECK | (check == BST_CHECKED ? DFCS_CHECKED : 0));
    }

    GetWindowTextW(btn, label, ARRAYSIZE(label));
    oldFont = (HFONT)SelectObject(dc, (HFONT)SendMessageW(btn, WM_GETFONT, 0, 0));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, IsWindowEnabled(btn) ? g_pal->text : g_pal->textOff);
    SetRect(&text, glyph.right + size.cx / 3, rc.top, rc.right, rc.bottom);
    DrawTextW(dc, label, -1, &text, DT_SINGLELINE | DT_VCENTER | DT_CALCRECT);
    OffsetRect(&text, 0, (rc.bottom - rc.top - (text.bottom - text.top)) / 2 - (text.top - rc.top));
    DrawTextW(dc, label, -1, &text, DT_SINGLELINE);
    if ((cd->uItemState & CDIS_FOCUS) &&
        !(SendMessageW(btn, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
        InflateRect(&text, 1, 1);
        DrawFocusRect(dc, &text);
    }
    SelectObject(dc, oldFont);
    return CDRF_SKIPDEFAULT;
}

/* scroll the page to `pos` (clamped), moving its controls */
static void ScrollPageTo(HWND page, int pos)
{
    SCROLLINFO si = { sizeof(si), SIF_ALL };
    int max;

    /* no scroll bar (the content fits): nothing to scroll; si would be zeros */
    if (!GetScrollInfo(page, SB_VERT, &si))
        return;
    max = si.nMax - (int)si.nPage + 1;
    if (pos > max)
        pos = max;
    if (pos < 0)
        pos = 0;
    if (pos == si.nPos)
        return;
    ScrollWindowEx(page, 0, si.nPos - pos, NULL, NULL, NULL, NULL,
                   SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
    si.fMask = SIF_POS;
    si.nPos = pos;
    SetScrollInfo(page, SB_VERT, &si, TRUE);
}

/* fit the scroll bar to the page's visible height; it shows only while the
   content (the template height, kept in GWLP_USERDATA) is taller */
static void UpdatePageScroll(HWND page)
{
    SCROLLINFO si = { sizeof(si), SIF_RANGE | SIF_PAGE };
    RECT rc;

    GetClientRect(page, &rc);
    si.nMin = 0;
    si.nMax = (int)GetWindowLongPtrA(page, GWLP_USERDATA) - 1;
    si.nPage = (UINT)(rc.bottom - rc.top);
    SetScrollInfo(page, SB_VERT, &si, TRUE);
}

/* control `id`'s rectangle in page coordinates; FALSE if the page lacks it */
static BOOL GetCtrlRect(HWND page, int id, RECT *rc)
{
    HWND ctrl = GetDlgItem(page, id);

    if (ctrl == NULL)
        return FALSE;
    GetWindowRect(ctrl, rc);
    MapWindowPoints(NULL, page, (POINT *)rc, 2);
    return TRUE;
}

/* Like an HTML fieldset: a rounded frame around each group's switches (and
   the shield bias slider), from the page margin to the right margin, with
   the group's "Enable all" box breaking its top edge as the legend */
static void PaintGroupFrames(HWND page, HDC dc)
{
    static const int extras[] = { IDC_SHIELD_BIAS, IDC_SHIELD_BIAS_VALUE };
    RECT margin = { 14, 6, 0, 0 }, client, box, legend, rc;    /* dialog units */
    int i, j, radius = MulDiv(8, GetDeviceCaps(dc, LOGPIXELSY), 96);
    HPEN pen = CreatePen(PS_SOLID, 1, g_pal->frame);
    HGDIOBJ oldPen = SelectObject(dc, pen), oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));

    MapDialogRect(page, &margin);
    GetClientRect(page, &client);
    for (i = 0; i < (int)ARRAYSIZE(g_groups); i++) {
        const CheckGroup *g = &g_groups[i];

        if (!GetCtrlRect(page, g->master, &legend))
            continue;
        SetRect(&box, margin.left, (legend.top + legend.bottom) / 2,
                client.right - margin.left, legend.bottom);
        for (j = 1; j <= g->count; j++)
            if (GetCtrlRect(page, g->master + j, &rc) && rc.bottom > box.bottom)
                box.bottom = rc.bottom;
        for (j = 0; j < (int)ARRAYSIZE(extras); j++)
            if (GetCtrlRect(page, extras[j], &rc) && rc.bottom > box.bottom)
                box.bottom = rc.bottom;
        box.bottom += margin.top;

        SaveDC(dc);
        ExcludeClipRect(dc, legend.left - margin.top / 2, legend.top,
                        legend.right + margin.top / 2, legend.bottom);
        RoundRect(dc, box.left, box.top, box.right, box.bottom, radius, radius);
        RestoreDC(dc, -1);
    }
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

/* shrink each "Enable all" box to its label so the frame resumes after it:
   glyph + gap + text (as DrawCheckBox lays it out) + room for the focus rect */
static void FitLegends(HWND page)
{
    char label[64];
    SIZE text;
    RECT rc;
    HWND master;
    HDC dc;
    HGDIOBJ old;
    int i, glyph;

    for (i = 0; i < (int)ARRAYSIZE(g_groups); i++) {
        master = GetDlgItem(page, g_groups[i].master);
        if (master == NULL)
            continue;
        GetWindowTextA(master, label, sizeof(label));
        dc = GetDC(master);
        old = SelectObject(dc, (HFONT)SendMessageA(master, WM_GETFONT, 0, 0));
        GetTextExtentPoint32A(dc, label, lstrlenA(label), &text);
        glyph = MulDiv(13, GetDeviceCaps(dc, LOGPIXELSX), 96);
        SelectObject(dc, old);
        ReleaseDC(master, dc);
        GetClientRect(master, &rc);
        SetWindowPos(master, NULL, 0, 0, glyph + glyph / 3 + text.cx + 4, rc.bottom,
                     SWP_NOMOVE | SWP_NOZORDER);
    }
}

static INT_PTR CALLBACK ModsPageProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    SCROLLINFO si = { sizeof(si), SIF_ALL };
    PAINTSTRUCT ps;
    RECT rc;
    int i, j, id = LOWORD(wp);

    switch (msg) {
    case WM_INITDIALOG:     /* load what this page holds */
        GetClientRect(dlg, &rc);            /* still the template size = content size */
        SetWindowLongPtrA(dlg, GWLP_USERDATA, rc.bottom - rc.top);
        FitLegends(dlg);
        for (i = 0; i < (int)ARRAYSIZE(g_groups); i++)
            if (GetDlgItem(dlg, g_groups[i].master) != NULL)
                LoadGroup(dlg, &g_groups[i]);
        if (GetDlgItem(dlg, IDC_BALANCE_CYBRIDV12) != NULL) {
            LoadCybridV12(dlg);
            UpdateMaster(dlg, &g_groups[0]);
        }
        if (GetDlgItem(dlg, IDC_MINIMAP_VIEW) != NULL)
            LoadMinimapView(dlg);
        if (GetDlgItem(dlg, IDC_HELP_MODE) != NULL)
            LoadHelpMode(dlg);
        if (GetDlgItem(dlg, IDC_SHIELD_BIAS) != NULL)
            LoadShieldBias(dlg);
        return FALSE;

    case WM_CTLCOLORDLG:
        return (INT_PTR)g_contentBrush;

    case WM_PAINT:
        PaintGroupFrames(dlg, BeginPaint(dlg, &ps));
        EndPaint(dlg, &ps);
        return TRUE;

    case WM_CTLCOLORSTATIC:     /* labels and check boxes on the page */
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX:    /* the drop-down's list */
        SetBkColor((HDC)wp, g_pal->content);
        SetTextColor((HDC)wp, g_pal->text);
        if (GetDlgCtrlID((HWND)lp) == IDC_SHIELD_BIAS_VALUE &&
            IsDlgButtonChecked(dlg, IDC_TWEAK_SHIELDSFORWARDBIAS) != BST_CHECKED)
            SetTextColor((HDC)wp, g_pal->textOff);
        return (INT_PTR)g_contentBrush;

    case WM_NOTIFY:
        if (((const NMHDR *)lp)->code == NM_CUSTOMDRAW) {
            SetWindowLongPtrA(dlg, DWLP_MSGRESULT, DrawCheckBox((const NMCUSTOMDRAW *)lp));
            return TRUE;
        }
        break;

    case WM_SIZE:
        UpdatePageScroll(dlg);
        ScrollPageTo(dlg, GetScrollPos(dlg, SB_VERT));  /* re-clamp */
        return TRUE;

    case WM_VSCROLL:
        GetScrollInfo(dlg, SB_VERT, &si);
        switch (LOWORD(wp)) {
        case SB_LINEUP:        ScrollPageTo(dlg, si.nPos - SCROLL_LINE); break;
        case SB_LINEDOWN:      ScrollPageTo(dlg, si.nPos + SCROLL_LINE); break;
        case SB_PAGEUP:        ScrollPageTo(dlg, si.nPos - (int)si.nPage); break;
        case SB_PAGEDOWN:      ScrollPageTo(dlg, si.nPos + (int)si.nPage); break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: ScrollPageTo(dlg, si.nTrackPos); break;
        case SB_TOP:           ScrollPageTo(dlg, 0); break;
        case SB_BOTTOM:        ScrollPageTo(dlg, si.nMax); break;
        }
        return TRUE;

    case WM_MOUSEWHEEL:
        ScrollPageTo(dlg, GetScrollPos(dlg, SB_VERT) -
                          GET_WHEEL_DELTA_WPARAM(wp) * 3 * SCROLL_LINE / WHEEL_DELTA);
        return TRUE;

    case WM_HSCROLL:            /* the shield bias slider moved */
        if ((HWND)lp == GetDlgItem(dlg, IDC_SHIELD_BIAS)) {
            ShowShieldBias(dlg);
            return TRUE;
        }
        break;

    case WM_COMMAND:
        for (i = 0; i < (int)ARRAYSIZE(g_groups); i++) {
            const CheckGroup *g = &g_groups[i];

            if (id == g->master) {
                /* all checked -> clear all; otherwise -> check all */
                UINT set = IsDlgButtonChecked(dlg, id) == BST_CHECKED ? BST_UNCHECKED : BST_CHECKED;

                for (j = 1; j <= g->count; j++)
                    CheckDlgButton(dlg, id + j, set);
                ExclusiveCybrids(dlg, id);
                UpdateMaster(dlg, g);
                EnableShieldBias(dlg);
                return TRUE;
            }
            if (id > g->master && id <= g->master + g->count) {
                ExclusiveCybrids(dlg, id);
                UpdateMaster(dlg, g);
                EnableShieldBias(dlg);
                return TRUE;
            }
        }
        if (id == IDC_BALANCE_CYBRIDV12) {
            ExclusiveCybrids(dlg, id);
            UpdateMaster(dlg, &g_groups[0]);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

#define MANUAL_FILE     "community\\originals\\manual.pdf" /* installed from dist\community\originals */
#define MANUAL_PAGE     1                           /* the cover: no section to look up */
#define MANUAL_ONLINE   "https://www.corgo.org/cs-help/"

/* Offline Manual: manual.pdf at a page (the footer button: MANUAL_PAGE, the
   game's help: help.csv's Offline column). ShellExecute on the plain path
   opens page 1, and the #page fragment of a file: URL is dropped on the way to
   the default app, so the page is passed to the viewer itself: the default PDF
   app's exe (AssocQueryString) with its own page argument - Acrobat
   "/A page=N", SumatraPDF "-page N", a browser the file: URL with #page=N.
   Anything else opens in Edge, whose built-in viewer honours #page. */
static void RunViewer(HWND dlg, const char *exe, const char *args)
{
    ShellExecuteA(dlg, "open", exe, args, NULL, SW_SHOWNORMAL);
}

void Manual_OpenOffline(HWND dlg, int page)
{
    char path[MAX_PATH], url[MAX_PATH * 3 + 32], exe[MAX_PATH] = "", args[MAX_PATH * 3 + 64];
    DWORD exeLen = ARRAYSIZE(exe);
    const char *p, *name;
    char *out = url;
    HMODULE self;

    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)Manual_OpenOffline, &self);
    if (!SiblingPath(self, MANUAL_FILE, path))
        return;
    if (page < 1)
        page = 1;
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        MessageBoxA(dlg, "manual.pdf was not found in the game's files folder.", "V1.3 Community Patch",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    out += wsprintfA(out, "file:///");
    for (p = path; *p != '\0'; p++)
        out += *p == ' ' ? wsprintfA(out, "%%20") : wsprintfA(out, "%c", *p == '\\' ? '/' : *p);
    wsprintfA(out, "#page=%d", page);

    AssocQueryStringA(ASSOCF_NONE, ASSOCSTR_EXECUTABLE, ".pdf", "open", exe, &exeLen);
    name = strrchr(exe, '\\');
    name = name != NULL ? name + 1 : exe;
    if (StrStrIA(name, "acro") != NULL) {
        wsprintfA(args, "/A \"page=%d\" \"%s\"", page, path);
        RunViewer(dlg, exe, args);
    }
    else if (StrStrIA(name, "sumatra") != NULL) {
        wsprintfA(args, "-page %d \"%s\"", page, path);
        RunViewer(dlg, exe, args);
    }
    else if (StrStrIA(name, "msedge") != NULL || StrStrIA(name, "chrome") != NULL ||
             StrStrIA(name, "firefox") != NULL || StrStrIA(name, "brave") != NULL) {
        wsprintfA(args, "\"%s\"", url);
        RunViewer(dlg, exe, args);
    }
    else {
        wsprintfA(args, "\"%s\"", url);
        RunViewer(dlg, "msedge.exe", args);
    }
}

/* the page holding control `id` (NULL if none) */
static HWND PageOf(int id)
{
    int i;

    for (i = 0; i < TAB_COUNT; i++)
        if (g_pages[i] != NULL && GetDlgItem(g_pages[i], id) != NULL)
            return g_pages[i];
    return NULL;
}

/* lp of WM_INITDIALOG = community.dll's module, which holds the page templates */
static INT_PTR CALLBACK ModsDlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    RECT view, rc;
    PAINTSTRUCT ps;
    HWND page, after, focus;
    HDC dc;
    int i, id = LOWORD(wp);

    switch (msg) {
    case WM_INITDIALOG:
        ApplyTheme(dlg);        /* before the pages: they use the brushes */
        /* every page covers the hidden IDC_MODS_VIEW frame between the strip
           and the buttons; each goes after the previous one in the tab order */
        GetWindowRect(GetDlgItem(dlg, IDC_MODS_VIEW), &view);
        MapWindowPoints(NULL, dlg, (POINT *)&view, 2);
        g_tabStrip = GetDlgItem(dlg, IDC_MODS_TABS);
        after = g_tabStrip;
        for (i = 0; i < TAB_COUNT; i++) {
            g_pages[i] = CreateDialogParamA((HINSTANCE)lp, MAKEINTRESOURCEA(g_tabs[i].page), dlg,
                                            ModsPageProc, 0);
            if (g_pages[i] == NULL) {
                EndDialog(dlg, IDCANCEL);
                return TRUE;
            }
            SetWindowPos(g_pages[i], after, view.left, view.top, view.right - view.left,
                         view.bottom - view.top, SWP_NOACTIVATE);
            after = g_pages[i];
        }
        if (g_tab < 0 || g_tab >= TAB_COUNT)
            g_tab = 0;
        g_tabHot = -1;
        ShowSelectedPage();
        g_msgFilter = SetWindowsHookExA(WH_MSGFILTER, ModsMsgFilter, NULL, GetCurrentThreadId());
        ApplyTheme(dlg);        /* again, now the pages and their controls exist */
        return TRUE;

    case WM_SETTINGCHANGE:      /* app mode switched between light and dark */
        if (lp != 0 && lstrcmpiA((const char *)lp, "ImmersiveColorSet") == 0)
            ApplyTheme(dlg);
        break;

    case WM_DWMCOLORIZATIONCOLORCHANGED:    /* accent colour changed */
        ApplyTheme(dlg);
        break;

    case WM_CTLCOLORDLG:        /* the footer: everything the strip and page don't cover */
        return (INT_PTR)g_footerBrush;

    case WM_CTLCOLORBTN:
        SetBkColor((HDC)wp, g_pal->footer);
        return (INT_PTR)g_footerBrush;

    case WM_PAINT:              /* hairline between the page and the footer */
        dc = BeginPaint(dlg, &ps);
        GetWindowRect(GetDlgItem(dlg, IDC_MODS_VIEW), &view);
        MapWindowPoints(NULL, dlg, (POINT *)&view, 2);
        GetClientRect(dlg, &rc);
        rc.top = view.bottom;
        rc.bottom = rc.top + 1;
        SetBkColor(dc, g_pal->divider);
        ExtTextOutA(dc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
        EndPaint(dlg, &ps);
        return TRUE;

    case WM_MOUSEWHEEL:     /* the wheel scrolls the page wherever the pointer is */
        if (g_pages[g_tab] != NULL)
            SendMessageA(g_pages[g_tab], WM_MOUSEWHEEL, wp, lp);
        return TRUE;

    case WM_COMMAND:
        if (id == IDC_MODS_TABS && HIWORD(wp) == TABN_SELECT) {
            /* focus on a page being hidden would be lost: move it to the strip */
            focus = GetFocus();
            ShowSelectedPage();
            if (focus != NULL && focus != g_tabStrip && !IsWindowVisible(focus))
                SetFocus(g_tabStrip);
            return TRUE;
        }
        if (id == IDC_MANUAL_OFFLINE) {
            Manual_OpenOffline(dlg, MANUAL_PAGE);
            return TRUE;
        }
        if (id == IDC_MANUAL_ONLINE) {
            ShellExecuteA(dlg, "open", MANUAL_ONLINE, NULL, NULL, SW_SHOWNORMAL);
            return TRUE;
        }
        if (id == IDOK) {
            for (i = 0; i < (int)ARRAYSIZE(g_groups); i++)
                if ((page = PageOf(g_groups[i].master)) != NULL)
                    SaveGroup(page, &g_groups[i]);
            if ((page = PageOf(IDC_BALANCE_CYBRIDV12)) != NULL)
                SaveCybridV12(page);
            if ((page = PageOf(IDC_MINIMAP_VIEW)) != NULL)
                SaveMinimapView(page);
            if ((page = PageOf(IDC_HELP_MODE)) != NULL)
                SaveHelpMode(page);
            if ((page = PageOf(IDC_SHIELD_BIAS)) != NULL)
                SaveShieldBias(page);
        }
        if (id == IDOK || id == IDCANCEL) {
            EndDialog(dlg, id);
            return TRUE;
        }
        break;

    case WM_DESTROY:
        if (g_msgFilter != NULL)
            UnhookWindowsHookEx(g_msgFilter);
        g_msgFilter = NULL;
        g_tabStrip = NULL;
        for (i = 0; i < TAB_COUNT; i++)
            g_pages[i] = NULL;
        DestroyTheme();
        break;
    }
    return FALSE;
}

INT_PTR ShowModsDialog(HWND owner)
{
    HMODULE self; /* community.dll, which holds the dialog resource and sits next to the community folder */
    ACTCTXA ctx = { sizeof(ctx) };
    WNDCLASSA wc = { 0 };
    HANDLE actCtx;
    ULONG_PTR cookie = 0;
    INT_PTR ret;

    GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                      (LPCTSTR)ShowModsDialog, &self);
    if (!SiblingPath(self, "community\\community.ini", g_ini))
        return IDCANCEL;

    /* the tab strip's class, which IDD_MODS names (fails harmlessly once registered) */
    wc.lpfnWndProc = TabsWndProc;
    wc.hInstance = self;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = TABS_CLASS;
    RegisterClassA(&wc);

    /* CSTORM.EXE has no manifest, so its windows get the Windows 95 controls:
       run the dialog in our own activation context (mods.manifest,
       Common Controls 6) for themed check boxes, buttons and scroll bar */
    ctx.dwFlags = ACTCTX_FLAG_HMODULE_VALID | ACTCTX_FLAG_RESOURCE_NAME_VALID;
    ctx.hModule = self;
    ctx.lpResourceName = MAKEINTRESOURCEA(IDR_MODS_MANIFEST);
    actCtx = CreateActCtxA(&ctx);
    if (actCtx != INVALID_HANDLE_VALUE)
        ActivateActCtx(actCtx, &cookie);
    ret = DialogBoxParamA(self, MAKEINTRESOURCEA(IDD_MODS), owner, ModsDlgProc, (LPARAM)self);
    if (actCtx != INVALID_HANDLE_VALUE) {
        DeactivateActCtx(0, cookie);
        ReleaseActCtx(actCtx);
    }
    return ret;
}

/* ---------------------------------------------------------------------------
 * Help > Mods... menu item. A WH_CALLWNDPROC hook on the game's thread sees
 * every WM_INITMENUPOPUP: when the popup holding About opens, "&Mods..." is
 * inserted above it (again if the game rebuilt its menu) and the window that owns
 * the menu is subclassed once so it gets our WM_COMMAND. The Mini-Map popup's
 * Show Movement Cost item (hooks\DrawMinimapHexCallback.c) rides on the same hook.
 * ------------------------------------------------------------------------- */

static LRESULT CALLBACK ModsWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_COMMAND && LOWORD(wp) == CMD_MODS && lp == 0) {
        if (ShowModsDialog(hwnd) == IDOK)
            CommunityRefresh();   /* apply the saved switches right away */
        return 0;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == CMD_CREDITS && lp == 0) {
        ShowCreditsDialog(hwnd);
        return 0;
    }
    if (msg == WM_COMMAND && lp == 0 && MinimapMenu_OnCommand(LOWORD(wp)))
        return 0;
    return CallWindowProcA(g_gameWndProc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK ModsHookProc(int code, WPARAM wp, LPARAM lp)
{
    const CWPSTRUCT *cwp = (const CWPSTRUCT *)lp;

    if (code == HC_ACTION && cwp->message == WM_INITMENUPOPUP) {
        HMENU popup = (HMENU)cwp->wParam;
        BOOL ours = MinimapMenu_OnInitPopup(popup);     /* Mini-Map > Show Movement Cost */

        if (GetMenuState(popup, CMD_ABOUT, MF_BYCOMMAND) != (UINT)-1) {
            if (GetMenuState(popup, CMD_MODS, MF_BYCOMMAND) == (UINT)-1)
                InsertMenuA(popup, CMD_ABOUT, MF_BYCOMMAND | MF_STRING, CMD_MODS, "&Mods");
            if (GetMenuState(popup, CMD_CREDITS, MF_BYCOMMAND) == (UINT)-1)
                InsertMenuA(popup, CMD_ABOUT, MF_BYCOMMAND | MF_STRING, CMD_CREDITS, "&Credits");
            ModifyMenuA(popup, CMD_ABOUT, MF_BYCOMMAND | MF_STRING, CMD_ABOUT, "&About");  /* game's own item: drop its "..." too */
            ours = TRUE;
        }
        if (ours && g_gameWndProc == NULL) {
            g_gameWndProc = (WNDPROC)SetWindowLongPtrA(cwp->hwnd, GWLP_WNDPROC, (LONG_PTR)ModsWndProc);
            Log("Mods menu: added to window %p\r\n", cwp->hwnd);
        }
    }
    return CallNextHookEx(NULL, code, wp, lp);
}

void ModsMenu_Install(void)
{
    g_hook = SetWindowsHookExA(WH_CALLWNDPROC, ModsHookProc, NULL, GetCurrentThreadId());
    Log("Mods menu: hook %s\r\n", g_hook ? "installed" : "failed");
}
