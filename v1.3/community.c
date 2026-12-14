/*
 * community.dll - community patch DLL for Missionforce: Cyberstorm (CSTORM.EXE)
 *
 * CSTORM.EXE imports community.dll!CommunityVersion (patches.json "Load community.dll at
 * startup"), so Windows loads this DLL before any game code runs. DllMain then
 * reads the mod switches from community.ini, loads the tables (OG\*.csv, or
 * Mods\*.csv by mod switch) and installs every entry in g_hooks[] with
 * MinHook: each target's original entry bytes are verified first, then
 * overwritten with a jmp to our replacement. No caller/xref inside the game is
 * touched - only each function's own entry.
 *
 * Layout:
 *   community.c  this loader: log, community.ini mod switches, hook list, DllMain
 *   community.h  shared by the loader and every hook (how to add a hook)
 *   game.h       CSTORM.EXE addresses: structs, objects, globals, functions
 *   hooks\*.c    one file per replaced game function
 *   tables\*.c   one file per replaced game data table
 *   mods\        Help > Mods... menu item and its community.ini switches dialog
 *
 * Results are written to community\community.log next to the DLL.
 */
#include "community.h"
#include <stdio.h>
#include <string.h>
#include "MinHook.h"
#include "mods\mods.h"

/* ---------------------------------------------------------------------------
 * Hook list - one line per hooks\*.c descriptor
 * ------------------------------------------------------------------------- */

static const CommunityHook *const g_hooks[] = {
    &Hook_About,
    &Hook_GameFlow_ScreenDispatcher,
    &Hook_Combat_AnimateBeam,
    &Hook_Combat_AnimateBullet,
    &Hook_Combat_AnimateMissile,
    &Hook_Combat_AnimateExplosive,
    &Hook_Combat_SpawnProjectile,
    &Hook_Combat_ApplyAreaDamage,
    &Hook_FireUnitWeapon,
    &Hook_CreateUnitActorAtCell,
    &Hook_TryUnitTurnCost,
    &Hook_GetPoolString,
    &Hook_DrawMinimapHexCallback,
    &Hook_RenderAllMinimapHexes,
    &Hook_LayoutBattleScreen,
    &Hook_InitMissionParams,
    &Hook_CompleteHercManageIntroAnimation,
    &Hook_AnimateBioRoom,
    &Hook_GetBioRoomHotspotAtCursor,
    &Hook_HandleBioRoomHotspotSelect,
    &Hook_FinishHercBuyIntro,
    &Hook_BuildHercBuyCatalog,
    &Hook_RefreshCommCompanyStats,
    &Hook_SetCommScreenViewButtons,
    &Hook_HandleCommScreenInput,
    &Hook_BuildMissionBriefingText,
    &Hook_StartPlayerTurn,
    &Hook_UpdateActorCellOccupancy,
    &Hook_DestroyActor,
    &Hook_UpdatePlayerFogOfWar,
    &Hook_FireSelectedUnitWeapons,
    &Hook_ShowMessageViaUiDll,
    &Hook_GetHercSlotEffectiveStats,
    &Hook_HandleHercUpgradeInput,
    &Hook_CloseHercUpgradeScreen,
    &Hook_ExportSelectedHercDesign,
    &Hook_HandleHercBuyInput,
    &Hook_CloseHercBuyScreen,
    &Hook_HandleMainMenuInput,
    &Hook_CloseMainMenuScreen,
    &Hook_HandleTopMenuInput,
    &Hook_CloseTopMenuScreen,
    &Hook_SwitchTopMenuSubmenu,
    &Hook_ShowFileDialogViaUiDll,
    &Hook_AddBiodermToRoster,
    &Hook_PopulateBiodermVatStock,
    &Hook_HandleShieldPopupInput,
    &Hook_ConsumePromotionPending,
    &Hook_PlayCdTrack,
    &Hook_IsCdAudioIdle,
    &Hook_StopCdAudio,
    &Hook_CloseCdAudio,
};

/* ---------------------------------------------------------------------------
 * Mod switches - one line per MOD_<Name> declared in community.h
 * ------------------------------------------------------------------------- */

BOOL MOD_About;
BOOL MOD_Shell;
BOOL MOD_DirectExit;
BOOL MOD_RotateUsingBattery;
BOOL MOD_MinimapMoveCost;
BOOL MOD_MissionSeed;
BOOL MOD_SkipHercBaseAnimations;
BOOL MOD_PointsToNextRank;
BOOL MOD_Parts;
BOOL MOD_Weapons;
BOOL MOD_MissesHitWhereTheyLand;
BOOL MOD_Chassis;
BOOL MOD_Bioderms;
BOOL MOD_Cybrid_Units;
BOOL MOD_Cybrid_Buildings;
BOOL MOD_Cybrid_V12;
BOOL MOD_SensorAmpAlwaysPlusOne;
BOOL MOD_PersistentWrecks;
BOOL MOD_NoReturnFireBait;
BOOL MOD_StopWhenShot;
BOOL MOD_ShieldsForwardBias;
BOOL MOD_ShieldsBiasOnLanding;
BOOL MOD_SimpleHercBay;
BOOL MOD_HercBaySaveButton;
BOOL MOD_HercSaveDefaultName;
BOOL MOD_HercSaveAddsToBuyList;
BOOL MOD_CareerSaveDefaultName;
BOOL MOD_BattleSaveDefaultName;
BOOL MOD_HercBayLoadButton;
BOOL MOD_HercBaseSaveButton;
BOOL MOD_HercBaseRepairButton;
BOOL MOD_HercBaseLinkButton;
BOOL MOD_TopMenuLoadCareer;
BOOL MOD_ShowPartlySeenBases;
BOOL MOD_BioRoomSinglePress;
BOOL MOD_BiodermCommunityNames;
BOOL MOD_MouseSideButtons;
BOOL MOD_HercBayCycleButtons;
BOOL MOD_HercBaySellNextHerc;
BOOL MOD_SkipPromotionVideos;
BOOL MOD_SkipLoadConfirmation;
BOOL MOD_MusicFolder;

/*   section: community.ini section the key lives in ([TWEAK], [QOL], ...)
     key   : community.ini key and log name (= the variable's name)
     value : the switch
     def   : used (and written to community.ini) when the key is missing */
typedef struct {
    const char *section;
    const char *key;
    BOOL       *value;
    BOOL        def;
} CommunityMod;

/* MOD(section, name, def) - switch MOD_<name> in community.ini [section] */
#define MOD(section, name, def)  { section, "MOD_" #name, &MOD_##name, (def) }

static const CommunityMod g_mods[] = {
    MOD("BALANCE", Parts, TRUE),
    MOD("BALANCE", Weapons, TRUE),
    MOD("BALANCE", Chassis, TRUE),
    MOD("BALANCE", Bioderms, TRUE),
    MOD("BALANCE", Cybrid_Units, TRUE),
    MOD("BALANCE", Cybrid_Buildings, TRUE),
    MOD("BALANCE", Cybrid_V12, FALSE),
    MOD("TWEAK", MissesHitWhereTheyLand, FALSE),
    MOD("TWEAK", RotateUsingBattery, TRUE),
    MOD("TWEAK", PersistentWrecks, FALSE),
    MOD("TWEAK", NoReturnFireBait, TRUE),
    MOD("TWEAK", StopWhenShot, TRUE),
    MOD("TWEAK", ShieldsForwardBias, TRUE),
    MOD("TWEAK", ShieldsBiasOnLanding, TRUE),
    MOD("TWEAK", SensorAmpAlwaysPlusOne, TRUE),
    MOD("QOL", About, TRUE),
    MOD("QOL", Shell, TRUE),
    MOD("QOL", MinimapMoveCost, TRUE),
    MOD("QOL", MissionSeed, TRUE),
    MOD("QOL", PointsToNextRank, TRUE),
    MOD("QOL", ShowPartlySeenBases, TRUE),
    MOD("QOL", BioRoomSinglePress, TRUE),
    MOD("QOL", BiodermCommunityNames, TRUE),
    MOD("QOL", MusicFolder, TRUE),
    MOD("TIMESAVERS", SimpleHercBay, FALSE),
    MOD("TIMESAVERS", SkipLoadConfirmation, TRUE),
    MOD("TIMESAVERS", SkipPromotionVideos, FALSE),
    MOD("TIMESAVERS", SkipHercBaseAnimations, FALSE),
    MOD("TIMESAVERS", DirectExit, TRUE),
    MOD("TIMESAVERS", HercBaySaveButton, TRUE),
    MOD("TIMESAVERS", HercBayCycleButtons, TRUE),
    MOD("TIMESAVERS", HercBaySellNextHerc, TRUE),
    MOD("TIMESAVERS", MouseSideButtons, TRUE),
    MOD("TIMESAVERS", HercBayLoadButton, TRUE),
    MOD("TIMESAVERS", HercBaseSaveButton, TRUE),
    MOD("TIMESAVERS", HercBaseRepairButton, TRUE),
    MOD("TIMESAVERS", HercBaseLinkButton, TRUE),
    MOD("TIMESAVERS", TopMenuLoadCareer, TRUE),
    MOD("TIMESAVERS", HercSaveDefaultName, TRUE),
    MOD("TIMESAVERS", CareerSaveDefaultName, TRUE),
    MOD("TIMESAVERS", BattleSaveDefaultName, TRUE),
    MOD("TIMESAVERS", HercSaveAddsToBuyList, TRUE),
};

/* ---------------------------------------------------------------------------
 * Settings - community.ini values that aren't on/off switches
 * ------------------------------------------------------------------------- */

int COMMUNITY_MinimapDefaultView = MINIMAP_ELEVATION;
int COMMUNITY_ShieldsForwardBias = SHIELD_BIAS_DEFAULT;
int COMMUNITY_HelpMode = HELP_ONLINE;

const char *const COMMUNITY_MinimapViews[MINIMAP_VIEWS] = {
    "Elevation", "TerrainType", "TerrainColors", "SensorRange", "OreLocations", "MovementCost",
};

const char *const COMMUNITY_HelpModes[HELP_MODES] = { "Online", "Offline" };


/* ---------------------------------------------------------------------------
 * Loader
 * ------------------------------------------------------------------------- */

static HANDLE g_log = INVALID_HANDLE_VALUE;
static HMODULE g_self;

void Log(const char *fmt, ...)
{
    char buf[512];
    DWORD written;
    va_list ap;
    int n;

    if (g_log == INVALID_HANDLE_VALUE)
        return;
    va_start(ap, fmt);
    n = _vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, ap);
    va_end(ap);
    if (n < 0)
        n = (int)strlen(buf);
    WriteFile(g_log, buf, (DWORD)n, &written, NULL);
}

BOOL SiblingPath(HMODULE self, const char *name, char *path)
{
    DWORD n = GetModuleFileNameA(self, path, MAX_PATH);
    char *slash;

    if (n == 0 || n >= MAX_PATH)
        return FALSE;
    slash = strrchr(path, '\\');
    if (slash == NULL || (size_t)(slash + 1 - path) + strlen(name) + 1 > MAX_PATH)
        return FALSE;
    strcpy_s(slash + 1, MAX_PATH - (slash + 1 - path), name);
    return TRUE;
}

static void OpenLog(HMODULE self)
{
    char path[MAX_PATH];

    if (!SiblingPath(self, "community\\community.log", path))
        return;
    g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
}

/* a switch's value from another g_mods[] section it may have lived in before
   (moved to m->section, the old key removed), or -1 */
static int MoveFromOldSection(const CommunityMod *m, const char *ini)
{
    int j, v;

    for (j = 0; j < (int)ARRAYSIZE(g_mods); j++) {
        if (lstrcmpiA(g_mods[j].section, m->section) == 0)
            continue;
        v = (int)GetPrivateProfileIntA(g_mods[j].section, m->key, -1, ini);
        if (v != -1) {
            WritePrivateProfileStringA(g_mods[j].section, m->key, NULL, ini);
            Log("%s moved from [%s] to [%s]\r\n", m->key, g_mods[j].section, m->section);
            return v;
        }
    }
    return -1;
}

/* switches renamed since an older community.ini: [section] oldKey -> newKey */
static const struct {
    const char *section;
    const char *oldKey;
    const char *newKey;
} g_renamedMods[] = {
    { "BALANCE", "MOD_SensorAmpAfterPlanet", "MOD_SensorAmpAlwaysPlusOne" },
    { "TIMESAVERS", "MOD_SkipIntroPromo", "MOD_SkipPromotionVideos" },
};

/* a switch's value from the key it was renamed from (the old key removed), or -1 */
static int MoveFromOldName(const CommunityMod *m, const char *ini)
{
    int j, v;

    for (j = 0; j < (int)ARRAYSIZE(g_renamedMods); j++) {
        if (lstrcmpiA(g_renamedMods[j].newKey, m->key) != 0)
            continue;
        v = (int)GetPrivateProfileIntA(g_renamedMods[j].section, g_renamedMods[j].oldKey, -1, ini);
        if (v != -1) {
            WritePrivateProfileStringA(g_renamedMods[j].section, g_renamedMods[j].oldKey, NULL, ini);
            Log("%s renamed from [%s] %s\r\n", m->key, g_renamedMods[j].section, g_renamedMods[j].oldKey);
            return v;
        }
    }
    return -1;
}

/* set every g_mods[] switch from its community.ini section; a key not listed yet is added
   (with its value from an older section, else its default) so every switch shows
   up in the file */
static void ReadMods(HMODULE self)
{
    char ini[MAX_PATH];
    BOOL haveIni = SiblingPath(self, "community\\community.ini", ini);
    int i, v;

    for (i = 0; i < (int)ARRAYSIZE(g_mods); i++) {
        const CommunityMod *m = &g_mods[i];

        *m->value = m->def;
        if (haveIni) {
            v = (int)GetPrivateProfileIntA(m->section, m->key, -1, ini);
            if (v == -1) {
                v = MoveFromOldSection(m, ini);
                if (v == -1)
                    v = MoveFromOldName(m, ini);
                WritePrivateProfileStringA(m->section, m->key,
                                           (v == -1 ? m->def : v != 0) ? "1" : "0", ini);
            }
            if (v != -1)
                *m->value = v != 0;
        }
        Log("%s=%d\r\n", m->key, *m->value ? 1 : 0);
    }
}

/* read the non-switch settings (after ReadMods: they may depend on a switch);
   a missing key is added with its default */
static void ReadSettings(HMODULE self)
{
    char ini[MAX_PATH], view[32] = "";
    int i;

    COMMUNITY_MinimapDefaultView = -1;
    if (SiblingPath(self, "community\\community.ini", ini)) {
        GetPrivateProfileStringA("MINIMAP", "DefaultView", "", view, sizeof(view), ini);
        if (view[0] == '\0')
            WritePrivateProfileStringA("MINIMAP", "DefaultView",
                                       COMMUNITY_MinimapViews[MINIMAP_ELEVATION], ini);
    }
    for (i = 0; i < MINIMAP_VIEWS; i++)
        if (lstrcmpiA(view, COMMUNITY_MinimapViews[i]) == 0)
            COMMUNITY_MinimapDefaultView = i;
    if (COMMUNITY_MinimapDefaultView == -1) {
        if (view[0] != '\0')
            Log("MINIMAP DefaultView=%s unknown - using Elevation\r\n", view);
        COMMUNITY_MinimapDefaultView = MINIMAP_ELEVATION;
    }
    if (COMMUNITY_MinimapDefaultView == MINIMAP_MOVE_COST && !MOD_MinimapMoveCost)
        COMMUNITY_MinimapDefaultView = MINIMAP_ELEVATION;
    Log("MINIMAP DefaultView=%s\r\n", COMMUNITY_MinimapViews[COMMUNITY_MinimapDefaultView]);

    COMMUNITY_ShieldsForwardBias = SHIELD_BIAS_DEFAULT;
    if (SiblingPath(self, "community\\community.ini", ini)) {
        int v = (int)GetPrivateProfileIntA("TWEAK", "ShieldsForwardBias", -1, ini);

        if (v == -1) {
            char def[8];

            wsprintfA(def, "%d", SHIELD_BIAS_DEFAULT);
            WritePrivateProfileStringA("TWEAK", "ShieldsForwardBias", def, ini);
        } else
            COMMUNITY_ShieldsForwardBias = v < 0 ? 0 : v > SHIELD_BIAS_MAX ? SHIELD_BIAS_MAX : v;
    }
    Log("TWEAK ShieldsForwardBias=%d\r\n", COMMUNITY_ShieldsForwardBias);

    view[0] = '\0';
    COMMUNITY_HelpMode = -1;
    if (SiblingPath(self, "community\\community.ini", ini)) {
        GetPrivateProfileStringA("HELP", "Mode", "", view, sizeof(view), ini);
        if (view[0] == '\0')
            WritePrivateProfileStringA("HELP", "Mode", COMMUNITY_HelpModes[HELP_ONLINE], ini);
    }
    for (i = 0; i < HELP_MODES; i++)
        if (lstrcmpiA(view, COMMUNITY_HelpModes[i]) == 0)
            COMMUNITY_HelpMode = i;
    if (COMMUNITY_HelpMode == -1) {
        if (view[0] != '\0')
            Log("HELP Mode=%s unknown - using Online\r\n", view);
        COMMUNITY_HelpMode = HELP_ONLINE;
    }
    Log("HELP Mode=%s\r\n", COMMUNITY_HelpModes[COMMUNITY_HelpMode]);
}

/* true when addr..addr+len lies inside the host EXE image */
static BOOL InExeImage(const BYTE *exe, DWORD addr, SIZE_T len)
{
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)exe;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(exe + dos->e_lfanew);

    return addr >= (DWORD)(UINT_PTR)exe &&
           addr + len <= (DWORD)(UINT_PTR)exe + nt->OptionalHeader.SizeOfImage;
}

static void InstallHooks(HMODULE self)
{
    const BYTE *exe = (const BYTE *)GetModuleHandleA(NULL);
    int i, ok = 0, total = (int)ARRAYSIZE(g_hooks);
    MH_STATUS st;

    if ((UINT_PTR)exe != CSTORM_IMAGE_BASE) {
        Log("host EXE not at 0x%X - no hooks installed\r\n", CSTORM_IMAGE_BASE);
        return;
    }
    Parts_Load(self);
    Weapons_Load(self);
    HercChassis_Load(self);
    BiodermTypes_Load(self);
    CybridConfigs_Load(self);
    SimpleHercBay_Apply();
    if ((st = MH_Initialize()) != MH_OK) {
        Log("MH_Initialize failed: %s\r\n", MH_StatusToString(st));
        return;
    }

    for (i = 0; i < total; i++) {
        const CommunityHook *h = g_hooks[i];

        if (!InExeImage(exe, h->addr, h->origLen)) {
            Log("SKIP %-28s 0x%06X  outside EXE image\r\n", h->name, h->addr);
            continue;
        }
        if (memcmp((const void *)(UINT_PTR)h->addr, h->orig, h->origLen) != 0) {
            Log("SKIP %-28s 0x%06X  original bytes don't match\r\n", h->name, h->addr);
            continue;
        }
        st = MH_CreateHook((LPVOID)(UINT_PTR)h->addr, h->detour, NULL);
        if (st == MH_OK)
            st = MH_QueueEnableHook((LPVOID)(UINT_PTR)h->addr);
        if (st != MH_OK) {
            Log("FAIL %-28s 0x%06X  %s\r\n", h->name, h->addr, MH_StatusToString(st));
            continue;
        }
        Log("OK   %-28s 0x%06X\r\n", h->name, h->addr);
        ok++;
    }

    st = MH_ApplyQueued();
    if (st != MH_OK)
        Log("MH_ApplyQueued failed: %s\r\n", MH_StatusToString(st));
    Shell_Install();
    MouseSideButtons_Install();
    ManualTopicStub_Install();
    Log("%d/%d hooks installed\r\n", st == MH_OK ? ok : 0, total);
}

void CommunityRefresh(void)
{
    Log("--- refresh ---\r\n");
    ReadMods(g_self);
    ReadSettings(g_self);
    Parts_Load(g_self);
    Weapons_Load(g_self);
    HercChassis_Load(g_self);
    BiodermTypes_Load(g_self);
    CybridConfigs_Load(g_self);
    SimpleHercBay_Apply();
    MusicFolder_Refresh();
}

/* Imported by CSTORM.EXE so the loader pulls this DLL in at startup. */
__declspec(noinline) int WINAPI CommunityVersion(void)
{
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    UNREFERENCED_PARAMETER(reserved);

    switch (reason) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        g_self = hinst;
        OpenLog(hinst);
        Log("community.dll v%d\r\n", CommunityVersion());
        ReadMods(hinst);
        ReadSettings(hinst);
        InstallHooks(hinst);
        ModsMenu_Install();
        break;

    case DLL_PROCESS_DETACH:
        /* process exit (reserved != NULL): leave hooks alone, game is gone */
        if (g_log != INVALID_HANDLE_VALUE)
            CloseHandle(g_log);
        break;
    }
    return TRUE;
}
