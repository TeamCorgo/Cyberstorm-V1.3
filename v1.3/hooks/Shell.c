/*
 * Shell.c - GetOpenFileNameA / GetSaveFileNameA (comdlg32) for the game's
 * Load/Save/Open dialogs (MFC CFileDialog inside CWARSDLL.DLL).
 * Not a CSTORM.EXE function: MinHook goes on the two Windows exports, installed
 * by Shell_Install from the loader once the game's hooks are in.
 *
 * Same calls as the original except while MOD_Shell is on: the OPENFILENAME is
 * shown with the Windows Vista+ Common Item Dialog (IFileOpenDialog /
 * IFileSaveDialog) - the Windows 11 file dialog with the navigation pane,
 * libraries, search, and dark mode when the system app mode is dark - and the
 * chosen path is written back into the OPENFILENAME. Anything the new dialog
 * can't express (multi-select, custom templates) or can't create goes to the
 * original.
 *
 * Either way the next file dialog can be given a starting file name with
 * Shell_SetDefaultFileName (hooks\ExportSelectedHercDesign.c: the herc's name),
 * used when the game passes none.
 */
#define COBJMACROS
#include "community.h"
#include "mods\mods.h"
#include <commdlg.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <string.h>
#include "MinHook.h"

typedef BOOL (WINAPI *PFN_OFN)(LPOPENFILENAMEA);

static PFN_OFN g_origOpen;
static PFN_OFN g_origSave;

#define MAX_FILTERS 16

/* uxtheme ordinal 135: AllowDarkModeForApp (1809) / SetPreferredAppMode (1903+),
   1 = follow the system app mode, returns the previous mode; ordinal 136
   FlushMenuThemes. The mode is per process, so the dialog turns it on only
   while it is shown - left on, it makes the game's own menus follow the
   system dark theme too. */
typedef int (WINAPI *SetPreferredAppModeFn)(int);

static SetPreferredAppModeFn GetSetMode(void)
{
    HMODULE ux = LoadLibraryA("uxtheme.dll");

    return ux ? (SetPreferredAppModeFn)(void *)GetProcAddress(ux, MAKEINTRESOURCEA(135)) : NULL;
}

/* follow the system app mode; returns the mode to restore, -1 if unavailable */
static int AllowDark(void)
{
    SetPreferredAppModeFn set = GetSetMode();

    return set != NULL ? set(1) : -1;
}

static void RestoreAppMode(int prev)
{
    typedef void (WINAPI *FlushFn)(void);
    SetPreferredAppModeFn set = GetSetMode();
    FlushFn flush = (FlushFn)(void *)GetProcAddress(GetModuleHandleA("uxtheme.dll"), MAKEINTRESOURCEA(136));

    if (prev < 0 || set == NULL)
        return;
    set(prev);
    if (flush != NULL)
        flush();
}

static void ToWide(const char *s, WCHAR *w, int cch)
{
    if (MultiByteToWideChar(CP_ACP, 0, s, -1, w, cch) == 0)
        w[0] = L'\0';
}

/* the new dialog: TRUE = shown (*result holds the outcome), FALSE = couldn't be
   built, caller falls back to the original */
static BOOL ShowItemDialog(LPOPENFILENAMEA ofn, BOOL save, BOOL *result)
{
    IFileDialog *dlg = NULL;
    IShellItem *item = NULL;
    COMDLG_FILTERSPEC spec[MAX_FILTERS];
    WCHAR *text = NULL, *w;
    WCHAR tmp[MAX_PATH], *name = NULL;
    char dir[MAX_PATH] = "";
    const char *p;
    DWORD opts, fos = 0;
    UINT n = 0, idx;
    HRESULT hr, init;
    BOOL shown = FALSE;
    int textLen = 0;

    *result = FALSE;
    init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    hr = CoCreateInstance(save ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog, NULL,
                          CLSCTX_INPROC_SERVER, &IID_IFileDialog, (void **)&dlg);
    if (FAILED(hr))
        goto done;

    /* "Description\0*.ext;*.ext\0...\0" -> wide pairs in one buffer */
    if (ofn->lpstrFilter != NULL) {
        for (p = ofn->lpstrFilter; *p != '\0'; p += strlen(p) + 1)
            textLen += (int)strlen(p) + 1;
        text = (WCHAR *)LocalAlloc(LPTR, (textLen + 1) * sizeof(WCHAR));
        if (text == NULL)
            goto done;
        w = text;
        for (p = ofn->lpstrFilter; *p != '\0' && n < MAX_FILTERS; ) {
            spec[n].pszName = w;
            ToWide(p, w, (int)(text + textLen - w));
            w += wcslen(w) + 1;
            p += strlen(p) + 1;
            if (*p == '\0')
                break;
            spec[n].pszSpec = w;
            ToWide(p, w, (int)(text + textLen - w));
            w += wcslen(w) + 1;
            p += strlen(p) + 1;
            n++;
        }
        if (n > 0) {
            IFileDialog_SetFileTypes(dlg, n, spec);
            idx = ofn->nFilterIndex >= 1 && ofn->nFilterIndex <= n ? ofn->nFilterIndex : 1;
            IFileDialog_SetFileTypeIndex(dlg, idx);
        }
    }

    opts = 0;
    IFileDialog_GetOptions(dlg, &opts);
    fos = opts | FOS_FORCEFILESYSTEM;
    if (ofn->Flags & OFN_OVERWRITEPROMPT)   fos |= FOS_OVERWRITEPROMPT;
    if (ofn->Flags & OFN_FILEMUSTEXIST)     fos |= FOS_FILEMUSTEXIST;
    if (ofn->Flags & OFN_PATHMUSTEXIST)     fos |= FOS_PATHMUSTEXIST;
    if (ofn->Flags & OFN_CREATEPROMPT)      fos |= FOS_CREATEPROMPT;
    if (ofn->Flags & OFN_NOCHANGEDIR)       fos |= FOS_NOCHANGEDIR;
    if (ofn->Flags & OFN_NODEREFERENCELINKS) fos |= FOS_NODEREFERENCELINKS;
    IFileDialog_SetOptions(dlg, fos);

    if (ofn->lpstrTitle != NULL) {
        ToWide(ofn->lpstrTitle, tmp, MAX_PATH);
        IFileDialog_SetTitle(dlg, tmp);
    }
    if (ofn->lpstrDefExt != NULL) {
        ToWide(ofn->lpstrDefExt, tmp, MAX_PATH);
        IFileDialog_SetDefaultExtension(dlg, tmp);
    }

    /* start folder: lpstrInitialDir, else the folder of a full path in lpstrFile */
    if (ofn->lpstrInitialDir != NULL)
        strncpy_s(dir, sizeof(dir), ofn->lpstrInitialDir, _TRUNCATE);
    if (ofn->lpstrFile != NULL && ofn->lpstrFile[0] != '\0') {
        char file[MAX_PATH];
        char *slash;

        strncpy_s(file, sizeof(file), ofn->lpstrFile, _TRUNCATE);
        slash = strrchr(file, '\\');
        if (slash != NULL) {
            if (dir[0] == '\0') {
                *slash = '\0';
                strcpy_s(dir, sizeof(dir), file);
                *slash = '\\';
            }
            ToWide(slash + 1, tmp, MAX_PATH);
        } else {
            ToWide(file, tmp, MAX_PATH);
        }
        if (tmp[0] != L'\0') {
            name = tmp;
            IFileDialog_SetFileName(dlg, name);
        }
    }
    if (dir[0] != '\0') {
        WCHAR wdir[MAX_PATH];

        ToWide(dir, wdir, MAX_PATH);
        if (SUCCEEDED(SHCreateItemFromParsingName(wdir, NULL, &IID_IShellItem, (void **)&item))) {
            IFileDialog_SetFolder(dlg, item);
            IShellItem_Release(item);
            item = NULL;
        }
    }

    shown = TRUE;
    hr = IFileDialog_Show(dlg, ofn->hwndOwner);
    if (FAILED(hr))
        goto done;      /* cancelled (or closed): *result stays FALSE */

    if (SUCCEEDED(IFileDialog_GetResult(dlg, &item))) {
        WCHAR *path = NULL;

        if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path))) {
            int len = WideCharToMultiByte(CP_ACP, 0, path, -1, NULL, 0, NULL, NULL);

            if (ofn->lpstrFile != NULL && len > 0 && (DWORD)len <= ofn->nMaxFile) {
                const char *s, *dot;

                WideCharToMultiByte(CP_ACP, 0, path, -1, ofn->lpstrFile, len, NULL, NULL);
                s = strrchr(ofn->lpstrFile, '\\');
                ofn->nFileOffset = (WORD)(s ? s + 1 - ofn->lpstrFile : 0);
                dot = strrchr(ofn->lpstrFile + ofn->nFileOffset, '.');
                ofn->nFileExtension = (WORD)(dot ? dot + 1 - ofn->lpstrFile : 0);
                if (IFileDialog_GetFileTypeIndex(dlg, &idx) == S_OK)
                    ofn->nFilterIndex = idx;
                *result = TRUE;
            }
            CoTaskMemFree(path);
        }
        IShellItem_Release(item);
    }

done:
    if (dlg != NULL)
        IFileDialog_Release(dlg);
    if (text != NULL)
        LocalFree(text);
    if (SUCCEEDED(init))
        CoUninitialize();
    return dlg != NULL && shown;
}

static BOOL Shell_Run(LPOPENFILENAMEA ofn, BOOL save, PFN_OFN orig)
{
    HMODULE self;
    ACTCTXA ctx = { sizeof(ctx) };
    HANDLE actCtx = INVALID_HANDLE_VALUE;
    ULONG_PTR cookie = 0;
    BOOL result = FALSE, shown;
    int appMode;

    if (!MOD_Shell || ofn == NULL || ofn->lStructSize < sizeof(OPENFILENAMEA) - 12 ||
        (ofn->Flags & (OFN_ALLOWMULTISELECT | OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE)))
        return orig(ofn);

    /* CSTORM.EXE has no manifest: run in our own Common Controls 6 context
       (the Mods dialog's) so the dialog is themed, not Windows 95 style */
    if (GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                          GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          (LPCTSTR)Shell_Install, &self)) {
        ctx.dwFlags = ACTCTX_FLAG_HMODULE_VALID | ACTCTX_FLAG_RESOURCE_NAME_VALID;
        ctx.hModule = self;
        ctx.lpResourceName = MAKEINTRESOURCEA(IDR_MODS_MANIFEST);
        actCtx = CreateActCtxA(&ctx);
        if (actCtx != INVALID_HANDLE_VALUE)
            ActivateActCtx(actCtx, &cookie);
    }
    appMode = AllowDark();
    shown = ShowItemDialog(ofn, save, &result);
    RestoreAppMode(appMode);
    if (actCtx != INVALID_HANDLE_VALUE) {
        DeactivateActCtx(0, cookie);
        ReleaseActCtx(actCtx);
    }
    return shown ? result : orig(ofn);
}

/* Shell_SetDefaultFileName: the next save dialog's file name, "" = none */
static char g_defaultName[MAX_PATH];

void Shell_SetDefaultFileName(const char *name)
{
    char *d = g_defaultName;

    if (name != NULL) {
        for (; *name != '\0' && d < g_defaultName + sizeof(g_defaultName) - 1; name++)
            if ((unsigned char)*name >= ' ' && strchr("\\/:*?\"<>|", *name) == NULL)
                *d++ = *name;
        while (d > g_defaultName && (d[-1] == ' ' || d[-1] == '.'))
            d--;
    }
    *d = '\0';
}

/* the game's lpstrFile is empty or a wildcard pattern: put the default name
   in place of its file part (any folder in front is kept). Used by the next
   file dialog of either kind - the game's UI DLL may show a save as an Open
   dialog - then cleared. */
static void ApplyDefaultName(LPOPENFILENAMEA ofn, const char *api)
{
    char *file, *slash;

    if (g_defaultName[0] == '\0')
        return;
    if (ofn == NULL || ofn->lpstrFile == NULL) {
        Log("%s: default name \"%s\" not used (no file buffer)\r\n", api, g_defaultName);
    } else {
        slash = strrchr(ofn->lpstrFile, '\\');
        file = slash != NULL ? slash + 1 : ofn->lpstrFile;
        if (*file != '\0' && strpbrk(file, "*?") == NULL)
            Log("%s: default name \"%s\" not used (game gave \"%s\")\r\n",
                api, g_defaultName, ofn->lpstrFile);
        else if ((DWORD)(file - ofn->lpstrFile) + strlen(g_defaultName) + 1 > ofn->nMaxFile)
            Log("%s: default name \"%s\" not used (buffer %lu chars)\r\n",
                api, g_defaultName, ofn->nMaxFile);
        else {
            strcpy(file, g_defaultName);
            Log("%s: file name \"%s\"\r\n", api, ofn->lpstrFile);
        }
    }
    g_defaultName[0] = '\0';    /* one dialog only */
}

static BOOL WINAPI GetOpenFileNameA_Port(LPOPENFILENAMEA ofn)
{
    ApplyDefaultName(ofn, "GetOpenFileNameA");
    return Shell_Run(ofn, FALSE, g_origOpen);
}

static BOOL WINAPI GetSaveFileNameA_Port(LPOPENFILENAMEA ofn)
{
    ApplyDefaultName(ofn, "GetSaveFileNameA");
    return Shell_Run(ofn, TRUE, g_origSave);
}

static BOOL HookExport(const char *name, LPVOID detour, LPVOID *orig)
{
    HMODULE dll = LoadLibraryA("comdlg32.dll");
    LPVOID target = dll ? (LPVOID)GetProcAddress(dll, name) : NULL;
    MH_STATUS st;

    if (target == NULL) {
        Log("SKIP %-28s comdlg32 export not found\r\n", name);
        return FALSE;
    }
    st = MH_CreateHook(target, detour, orig);
    if (st == MH_OK)
        st = MH_EnableHook(target);
    Log("%-4s %-28s comdlg32\r\n", st == MH_OK ? "OK" : "FAIL", name);
    return st == MH_OK;
}

void Shell_Install(void)
{
    HookExport("GetOpenFileNameA", (LPVOID)GetOpenFileNameA_Port, (LPVOID *)&g_origOpen);
    HookExport("GetSaveFileNameA", (LPVOID)GetSaveFileNameA_Port, (LPVOID *)&g_origSave);
}
