/*
 * ShowFileDialogViaUiDll @ 0x477352 - the game's file Open/Save dialog: UI DLL
 * ordinal 4 with the caller's four arguments plus the exe path,
 * C:\SIERRA\CSTORM and a file pattern. Refocuses the main window first and
 * sets a 50 ms input debounce after. Returns the DLL's result (1 = OK).
 * Used by the save/load game and herc configuration functions.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_CareerSaveDefaultName is on. A single player career save
 * (SaveGameToFile) then starts with "<rank #> <career months> <rank title>" -
 * e.g. "03 030 Captain": rank index + 1 (2 digits), the career date in months
 * (it counts tenths of a year - Career Status shows 25 as "2.5" years - so
 * date * 12 / 10, rounded; 3 digits) and the
 * rank title - handed to the file dialog hooks (hooks\Shell.c) through
 * Shell_SetDefaultFileName for this one dialog. A save during a battle (the
 * shell object 0x4a7058 inactive - SaveGameToFile's own test for writing the
 * battle state) goes by MOD_BattleSaveDefaultName instead and adds the planet
 * and the turn: "03 030 Captain Mox 07" - the
 * world of the mission slot being played (campaign +0x410, GetWorldName as
 * the briefing names it) and the turn ShowTurnStartScreen shows (combat
 * +0x2be + 1, 2 digits).
 */
#include "community.h"
#include <stdio.h>

typedef int (__cdecl *UiDllFileDialogFn)(HWND owner, int mode, void *filter, void *defExt,
                                         char *path, const char *exe, const char *dir,
                                         const char *pattern);

#define g_mainWnd           GAME_VAR(0x51253c, HWND)
#define g_inputDebounce     GAME_VAR(0x512590, DWORD)   /* tick input is ignored until */
#define UiDll_FileDialog    GAME_VAR(0x512508, UiDllFileDialogFn)  /* ordinal 4 */
#define STR_EXE_PATH        ((const char *)0x4a4820)    /* "C:\SIERRA\CSTORM\CSTORM.EXE" */
#define STR_GAME_DIR        ((const char *)0x4a483c)    /* "C:\SIERRA\CSTORM" */
#define STR_PATTERN         ((const char *)0x4a4850)

/* SaveGameToFile's body: a call from in here is a game save */
#define SAVEGAME_START      0x4788db
#define SAVEGAME_END        0x478d52
#define GAME_MODE_CAMPAIGN  1

/* GetCompanySummary's out struct (0x30 bytes, hooks\RefreshCommCompanyStats.c) */
#define SUMMARY_RANK(s)     ((s)[0x00])
#define SUMMARY_TITLE(s)    (*(const char **)((s) + 0x04))
#define SUMMARY_DATE(s)     (*(DWORD *)((s) + 0x08))    /* tenths of a year */

/* in a battle: SaveGameToFile writes the battle state when this is 0 */
#define g_shellActive       GAME_VAR(0x4a7058, DWORD)
#define COMBAT_TURN(c)      (*(int *)((BYTE *)(c) + 0x2be))   /* 0-based */
#define CAMPAIGN_SLOT       (*(short *)((BYTE *)CAMPAIGN + 0x410))  /* mission played, -1 none */
#define CAMPAIGN_MISSION(i) ((int *)((BYTE *)CAMPAIGN + 8 + (i) * 0x58))
#define MISSION_REGION      0           /* mission descriptor, as ints */
#define MISSION_WORLD       1

/*
 * The battle's planet, or "". Reads region/world straight from the mission
 * descriptor (BuildMissionInfo copies them unchanged). Never call
 * BuildMissionInfo here: its PreviewMissionScript loads and then frees the
 * script in the live interpreter (0x4f30b4), so the battle loses its script
 * and the save is written without the script bytes (load: sinterp.c #1043).
 */
static const char *BattlePlanet(void)
{
    const int *mission;
    const char *world;

    if (CAMPAIGN_SLOT < 0)
        return "";
    mission = CAMPAIGN_MISSION(CAMPAIGN_SLOT);
    world = GetWorldName(mission[MISSION_REGION], mission[MISSION_WORLD]);
    return world != NULL ? world : "";
}

/* collapse runs of spaces to one and trim the ends (the game's title and
   world strings can carry padding, which gave names like "Beran  04") */
static void SingleSpace(char *s)
{
    char *out = s;
    const char *in;

    for (in = s; *in != '\0'; in++) {
        if (*in == ' ' && (out == s || out[-1] == ' '))
            continue;
        *out++ = *in;
    }
    if (out > s && out[-1] == ' ')
        out--;
    *out = '\0';
}

static void SetCareerSaveName(BOOL battle)
{
    BYTE s[0x30];
    char name[128];
    int n;

    GetCompanySummary(CAMPAIGN, s);
    n = sprintf_s(name, sizeof(name), "%02u %03lu %s", SUMMARY_RANK(s) + 1u,
                  (unsigned long)((SUMMARY_DATE(s) * 12 + 5) / 10),   /* months */
                  SUMMARY_TITLE(s) != NULL ? SUMMARY_TITLE(s) : "");
    if (battle && n > 0)
        sprintf_s(name + n, sizeof(name) - n, " %s %02d", BattlePlanet(), COMBAT_TURN(COMBAT) + 1);
    SingleSpace(name);
    Log("Save Game: default name \"%s\"\r\n", name);
    Shell_SetDefaultFileName(name);
}

static int __cdecl ShowFileDialogViaUiDll_Port(int mode, void *filter, void *defExt, char *path)
{
    DWORD ret = (DWORD)(UINT_PTR)__builtin_return_address(0);
    BOOL save = g_gameMode == GAME_MODE_CAMPAIGN && ret >= SAVEGAME_START && ret < SAVEGAME_END;
    BOOL battle = g_shellActive == 0;
    BOOL career = save && (battle ? MOD_BattleSaveDefaultName : MOD_CareerSaveDefaultName);
    int result;

    RestoreAndFocusMainWindow();
    if (career)
        SetCareerSaveName(battle);
    result = UiDll_FileDialog(g_mainWnd, mode, filter, defExt, path,
                              STR_EXE_PATH, STR_GAME_DIR, STR_PATTERN);
    if (career)
        Shell_SetDefaultFileName(NULL);
    g_inputDebounce = GetTickCountMs() + 0x32;
    return result;
}

DEFINE_HOOK(ShowFileDialogViaUiDll, 0x477352, "\x53\x56\x57\xE8\x99\x0B\x00\x00",
            ShowFileDialogViaUiDll_Port);
