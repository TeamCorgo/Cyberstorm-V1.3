/*
 * community.h - shared by the community.dll loader (community.c) and every hook (hooks\*.c)
 *
 * Adding a hook:
 *   1. hooks\<GameFunction>.c - the replacement plus its descriptor:
 *          DEFINE_HOOK(<GameFunction>, addr, "orig bytes", detour);
 *   2. declare Hook_<GameFunction> below
 *   3. list &Hook_<GameFunction> in g_hooks[] in community.c
 * Game addresses go in game.h. Name the replacement <GameFunction>_Port: game.h
 * declares <GameFunction> itself (by address) when other code calls it - that
 * call runs the port (the original only if the hook couldn't be installed).
 *
 * Every hook is always installed and replaces the whole game function with a
 * C port. A hook that changes the game's behaviour does it behind a mod
 * switch MOD_<Name>, named for the change - the port keeps the original code
 * path and takes the changed one while the switch is on:
 *
 *      if (MOD_DirectExit) <changed> else <original>
 *
 * Adding a mod switch: declare MOD_<Name> below and list MOD("<SECTION>", <Name>, default)
 * in g_mods[] in community.c.
 *
 * community.ini, read once at startup before any hook goes in:
 *   [BALANCE] / [TWEAK] / [QOL] / ...
 *   MOD_<Name>=0/1 -> original / changed behaviour
 * Keys not listed yet are added there with their default.
 */
#ifndef COMMUNITY_H
#define COMMUNITY_H

#include <windows.h>
#include "game.h"

/* ---------------------------------------------------------------------------
 * Hook descriptors
 *   name      : log name (= the hooks\ file name)
 *   addr      : function entry VA in CSTORM.EXE
 *   orig      : expected original entry bytes (>= 5, covers MinHook's jmp);
 *               hook is skipped if they don't match (different EXE build or
 *               an old file patch still applied)
 *   detour    : our replacement - same calling convention as the original
 *               (game functions are __cdecl, Windows callbacks CALLBACK,
 *               register-arg helpers need a __declspec(naked) adapter)
 * ------------------------------------------------------------------------- */
typedef struct {
    const char *name;
    DWORD       addr;
    const char *orig;
    SIZE_T      origLen;
    LPVOID      detour;
} CommunityHook;

/* define const CommunityHook Hook_<name> */
#define DEFINE_HOOK(name, addr, bytes, detour) \
    const CommunityHook Hook_##name = { #name, (addr), (bytes), sizeof(bytes) - 1, (LPVOID)(detour) }

extern const CommunityHook Hook_About;                        /* hooks\About.c */
extern const CommunityHook Hook_GameFlow_ScreenDispatcher;    /* hooks\GameFlow_ScreenDispatcher.c */
extern const CommunityHook Hook_Combat_AnimateBeam;           /* hooks\Combat_AnimateBeam.c */
extern const CommunityHook Hook_Combat_AnimateBullet;         /* hooks\Combat_AnimateBullet.c */
extern const CommunityHook Hook_Combat_AnimateMissile;        /* hooks\Combat_AnimateMissile.c */
extern const CommunityHook Hook_Combat_AnimateExplosive;      /* hooks\Combat_AnimateExplosive.c */
extern const CommunityHook Hook_Combat_SpawnProjectile;       /* hooks\Combat_SpawnProjectile.c */
extern const CommunityHook Hook_Combat_ApplyAreaDamage;       /* hooks\Combat_ApplyAreaDamage.c */
extern const CommunityHook Hook_FireUnitWeapon;               /* hooks\FireUnitWeapon.c */
extern const CommunityHook Hook_CreateUnitActorAtCell;        /* hooks\CreateUnitActorAtCell.c */
extern const CommunityHook Hook_TryUnitTurnCost;              /* hooks\TryUnitTurnCost.c */
extern const CommunityHook Hook_GetPoolString;                /* hooks\GetPoolString.c */
extern const CommunityHook Hook_DrawMinimapHexCallback;       /* hooks\DrawMinimapHexCallback.c */
extern const CommunityHook Hook_RenderAllMinimapHexes;        /* hooks\RenderAllMinimapHexes.c */
extern const CommunityHook Hook_LayoutBattleScreen;           /* hooks\LayoutBattleScreen.c */
extern const CommunityHook Hook_InitMissionParams;            /* hooks\InitMissionParams.c */
extern const CommunityHook Hook_RefreshCommCompanyStats;      /* hooks\RefreshCommCompanyStats.c */
extern const CommunityHook Hook_SetCommScreenViewButtons;     /* hooks\SetCommScreenViewButtons.c */
extern const CommunityHook Hook_BuildMissionBriefingText;     /* hooks\BuildMissionBriefingText.c */
extern const CommunityHook Hook_FinishHercBuyIntro;           /* hooks\FinishHercBuyIntro.c */
extern const CommunityHook Hook_BuildHercBuyCatalog;          /* hooks\BuildHercBuyCatalog.c */
extern const CommunityHook Hook_AnimateBioRoom;                /* hooks\AnimateBioRoom.c */
extern const CommunityHook Hook_GetBioRoomHotspotAtCursor;    /* hooks\GetBioRoomHotspotAtCursor.c */
extern const CommunityHook Hook_HandleBioRoomHotspotSelect;   /* hooks\HandleBioRoomHotspotSelect.c */
extern const CommunityHook Hook_CompleteHercManageIntroAnimation; /* hooks\CompleteHercManageIntroAnimation.c */
extern const CommunityHook Hook_StartPlayerTurn;              /* hooks\StartPlayerTurn.c */
extern const CommunityHook Hook_UpdateActorCellOccupancy;     /* hooks\UpdateActorCellOccupancy.c */
extern const CommunityHook Hook_DestroyActor;                 /* hooks\DestroyActor.c */
extern const CommunityHook Hook_UpdatePlayerFogOfWar;         /* hooks\UpdatePlayerFogOfWar.c */
extern const CommunityHook Hook_FireSelectedUnitWeapons;      /* hooks\FireSelectedUnitWeapons.c */
extern const CommunityHook Hook_ShowMessageViaUiDll;          /* hooks\ShowMessageViaUiDll.c */
extern const CommunityHook Hook_GetHercSlotEffectiveStats;    /* hooks\GetHercSlotEffectiveStats.c */
extern const CommunityHook Hook_HandleHercUpgradeInput;       /* hooks\HandleHercUpgradeInput.c */
extern const CommunityHook Hook_CloseHercUpgradeScreen;       /* hooks\CloseHercUpgradeScreen.c */
extern const CommunityHook Hook_ExportSelectedHercDesign;     /* hooks\ExportSelectedHercDesign.c */
extern const CommunityHook Hook_HandleHercBuyInput;           /* hooks\HandleHercBuyInput.c */
extern const CommunityHook Hook_CloseHercBuyScreen;           /* hooks\CloseHercBuyScreen.c */
extern const CommunityHook Hook_HandleMainMenuInput;          /* hooks\HandleMainMenuInput.c */
extern const CommunityHook Hook_CloseMainMenuScreen;          /* hooks\CloseMainMenuScreen.c */
extern const CommunityHook Hook_HandleTopMenuInput;           /* hooks\HandleTopMenuInput.c */
extern const CommunityHook Hook_CloseTopMenuScreen;           /* hooks\CloseTopMenuScreen.c */
extern const CommunityHook Hook_SwitchTopMenuSubmenu;         /* hooks\SwitchTopMenuSubmenu.c */
extern const CommunityHook Hook_ShowFileDialogViaUiDll;       /* hooks\ShowFileDialogViaUiDll.c */
extern const CommunityHook Hook_HandleCommScreenInput;        /* hooks\HandleCommScreenInput.c */
extern const CommunityHook Hook_AddBiodermToRoster;           /* hooks\AddBiodermToRoster.c */
extern const CommunityHook Hook_PopulateBiodermVatStock;      /* hooks\PopulateBiodermVatStock.c */
extern const CommunityHook Hook_HandleShieldPopupInput;       /* hooks\HandleShieldPopupInput.c */
extern const CommunityHook Hook_ConsumePromotionPending;      /* hooks\ConsumePromotionPending.c */
extern const CommunityHook Hook_PlayCdTrack;                  /* hooks\MusicFolder.c */
extern const CommunityHook Hook_IsCdAudioIdle;                /* hooks\MusicFolder.c */
extern const CommunityHook Hook_StopCdAudio;                  /* hooks\MusicFolder.c */
extern const CommunityHook Hook_CloseCdAudio;                 /* hooks\MusicFolder.c */

/* ---------------------------------------------------------------------------
 * Mod switches (g_mods[] in community.c) - community.ini [<SECTION>] MOD_<Name>=0/1
 * ------------------------------------------------------------------------- */
extern BOOL MOD_About;                      /* our own About box instead of the game's dialog */
extern BOOL MOD_Shell;                      /* hooks\Shell.c: the Windows 11 file dialog for
                                               Load/Save instead of the old-style one */
extern BOOL MOD_DirectExit;                 /* hooks\GameFlow_ScreenDispatcher.c: exit quits at
                                               once, no SEQUEL.ART screen */
extern BOOL MOD_RotateUsingBattery;                /* hooks\TryUnitTurnCost.c: a herc can turn on battery
                                               power, as it can crouch/stand */
extern BOOL MOD_MinimapMoveCost;            /* hooks\DrawMinimapHexCallback.c: Mini-Map > Show
                                               Movement Cost, green (cheap) to red (costly) */
extern BOOL MOD_MissionSeed;                /* hooks\InitMissionParams.c: every mission gets its
                                               own well-mixed seed, so the mission slots no longer
                                               repeat the same planet, terrain and spawns */
extern BOOL MOD_SkipHercBaseAnimations;     /* hooks\CompleteHercManageIntroAnimation.c: the Herc
                                               Manage (upgrade) screen skips its hb_upg.flx intro;
                                               hooks\FinishHercBuyIntro.c: the Herc Buy screen
                                               skips its hb_buy.flx intro;
                                               hooks\AnimateBioRoom.c: the Bio Room skips its
                                               BioVat, VR, MedLab and Standby door flics */
extern BOOL MOD_PointsToNextRank;           /* hooks\RefreshCommCompanyStats.c: Career Status shows
                                               "Point to next promotion:" (points) under Ore Mined;
                                               hooks\HandleCommScreenInput.c: its hover and
                                               right-click help texts */
extern BOOL MOD_Parts;                      /* tables\Parts.c: armor, drive, leg, reactor, battery,
                                               shield, sensor, computer, life support and internal
                                               device stats from community\parts.csv, not originals\parts.csv */
extern BOOL MOD_Weapons;                    /* tables\Weapons.c: weapon stats, names, attack
                                               animations and sounds from community\weapons.csv,
                                               not originals\weapons.csv */
extern BOOL MOD_MissesHitWhereTheyLand;     /* hooks\FireUnitWeapon.c: every weapon's miss lands
                                               where it is scattered and damages that hex, not only
                                               missiles' and 2+ ring weapons';
                                               hooks\Combat_ApplyAreaDamage.c: no hit sound when
                                               such a shot lands on an empty hex */
extern BOOL MOD_PersistentWrecks;           /* hooks\StartPlayerTurn.c: destroyed units and bases
                                               stay on the map as wrecks, not gone at the next
                                               turn; hooks\UpdateActorCellOccupancy.c: a loaded
                                               save doesn't put them back on their hexes;
                                               hooks\DestroyActor.c: a hex keeps only its
                                               first wreck. Verminus wrecks still go at the
                                               next turn */
extern BOOL MOD_NoReturnFireBait;           /* hooks\FireSelectedUnitWeapons.c: in single player
                                               the target returns fire only for a shot that
                                               happens, not for clicks on a weapon that can't
                                               fire (recharging etc.), as in network games */
extern BOOL MOD_StopWhenShot;               /* hooks\FireUnitWeapon.c: a unit hit by reaction
                                               (opportunity) fire stops at the hex it is on,
                                               as when its sensors spot an enemy */
extern BOOL MOD_ShieldsForwardBias;         /* hooks\HandleShieldPopupInput.c: the shield
                                               popup's forward preset ('-') biases the
                                               shields by COMMUNITY_ShieldsForwardBias, not the
                                               game's fixed 24 */
extern BOOL MOD_ShieldsBiasOnLanding;       /* hooks\CreateUnitActorAtCell.c: with
                                               MOD_ShieldsForwardBias, a human player's herc
                                               lands with that forward bias instead of
                                               centred shields (not in network games) */
extern BOOL MOD_SimpleHercBay;             /* hooks\BuildHercBuyCatalog.c: the Herc Buy list
                                               offers only the eight "<chassis>: Base"
                                               stock designs (Shadow to Juggernaut),
                                               named without ": Base"; Shadow and
                                               Remora get rank 0 parts */
extern BOOL MOD_HercBaySaveButton;          /* hooks\HandleHercUpgradeInput.c: the Herc Upgrade
                                               screen gets a Save button (right of Sell,
                                               above < >) that runs File > Save Herc
                                               Configuration */
extern BOOL MOD_HercSaveDefaultName;        /* hooks\ExportSelectedHercDesign.c: the Save Herc
                                               Configuration dialog starts with "<tech #>
                                               <herc name>" */
extern BOOL MOD_HercSaveAddsToBuyList;     /* hooks\ExportSelectedHercDesign.c: Save Herc
                                               Configuration also adds the design to the
                                               Herc Buy list, as if loaded there (even if
                                               the file dialog is cancelled) */
extern BOOL MOD_CareerSaveDefaultName;      /* hooks\ShowFileDialogViaUiDll.c: a single player
                                               Save Game dialog at the base starts with
                                               "<rank #> <career months> <rank title>" */
extern BOOL MOD_BattleSaveDefaultName;      /* hooks\ShowFileDialogViaUiDll.c: ... and one in a
                                               battle with that plus "<planet> <turn>" */
extern BOOL MOD_HercBayLoadButton;          /* hooks\HandleHercBuyInput.c: the Herc Buy screen
                                               gets a Load button (Load, Done, Cancel) that runs
                                               File > Load Herc Configuration */
extern BOOL MOD_HercBaseSaveButton;         /* hooks\HandleMainMenuInput.c: the single player
                                               Herc Base menu gets a Save Game item in the
                                               bottom right corner that runs File > Save Game */
extern BOOL MOD_HercBaseRepairButton;       /* hooks\HandleMainMenuInput.c: the single player
                                               Herc Base menu gets a Quick Repair item above
                                               Save Game that runs Special > Quickly repair
                                               everything */
extern BOOL MOD_HercBaseLinkButton;         /* hooks\HandleMainMenuInput.c: the single player
                                               Herc Base menu gets an Auto Link item above
                                               Quick Repair that unlinks every Bioderm, then
                                               AutoLinks every Herc */
extern BOOL MOD_TopMenuLoadCareer;          /* hooks\HandleTopMenuInput.c: the General Menu
                                               gets Load Career below Single Player (the
                                               Single Player page's Load Career, which that
                                               page drops) */
extern BOOL MOD_ShowPartlySeenBases;        /* hooks\UpdatePlayerFogOfWar.c: another player's
                                               multi-hex base has all its hexes revealed
                                               (shown, targetable on every hex, on the
                                               minimap) when any of them is in view */
extern BOOL MOD_BioRoomSinglePress;         /* hooks\GetBioRoomHotspotAtCursor.c: a held mouse button
                                               on a Bio Room station clicks and toggles it once,
                                               not every frame; hooks\HandleBioRoomHotspotSelect.c:
                                               every key on the Bio Room screens acts
                                               once per press, not on auto-repeat */
extern BOOL MOD_SkipPromotionVideos;        /* hooks\ConsumePromotionPending.c: no career
                                               promotion video plays by itself (new campaign
                                               intro, rank-ups) except the final one (rank 14,
                                               Victor); Communications > Previous
                                               Promotions still replays them */
extern BOOL MOD_SkipLoadConfirmation;       /* hooks\ShowMessageViaUiDll.c: no "Game loaded
                                               successfully." box after a load */
extern BOOL MOD_BiodermCommunityNames;      /* hooks\AddBiodermToRoster.c: a bioderm bought
                                               from the BioVat is named after a random
                                               (preferably unused) entry of
                                               community\names.csv, not "<type>:N" */
extern BOOL MOD_MusicFolder;                /* hooks\MusicFolder.c: CD music is played from every
                                               .ogg in MUSIC and community\music (battles
                                               shuffle them), menu music loops */
extern BOOL MOD_MouseSideButtons;           /* hooks\MouseSideButtons.c: the mouse Back /
                                               Forward buttons act as the , and . keys
                                               (battle: previous / next unit) */
extern BOOL MOD_HercBayCycleButtons;        /* hooks\HandleHercUpgradeInput.c: the Herc Upgrade
                                               screen gets the battle's previous / next unit
                                               arrow buttons (and the , and .
                                               keys) for the previous / next herc */
extern BOOL MOD_HercBaySellNextHerc;        /* hooks\HandleHercUpgradeInput.c: selling a herc on
                                               the Herc Upgrade screen opens the next herc of
                                               the fleet (the new last one after selling the
                                               last), not Herc Manage */
/* hooks\HandleBioRoomHotspotSelect.c: MOD_BioRoomSinglePress - clear this
   frame's key event if it repeats a held key (once per frame) */
void BioRoom_FilterKeyRepeat(void);

extern BOOL MOD_Chassis;                /* tables\HercChassis.c: chassis from
                                               community\chassis.csv, not originals\chassis.csv */
extern BOOL MOD_Bioderms;               /* tables\BiodermTypes.c: bioderm types from
                                               community\bioderms.csv, not originals\bioderms.csv */
extern BOOL MOD_Cybrid_Units;              /* tables\CybridConfigs.c: Cybrid loadouts from
                                               community\cybrid_units.csv, not originals\cybrid_units.csv */
extern BOOL MOD_Cybrid_Buildings;            /* tables\CybridConfigs.c: Cybrid buildings from
                                               community\cybrid_buildings.csv, not originals\cybrid_buildings.csv */
extern BOOL MOD_Cybrid_V12;                 /* tables\CybridConfigs.c: Cybrid loadouts and buildings
                                               from community\1.2\ (overrides the two above) */
extern BOOL MOD_SensorAmpAlwaysPlusOne;     /* hooks\GetHercSlotEffectiveStats.c: on a 0%
                                               sensor planet (Charon) range is 3 + 1 per Sensor
                                               Amplifier while the sensor works; other planets
                                               keep the original math */

/* ---------------------------------------------------------------------------
 * Settings (community.c) - community.ini values that aren't on/off switches, read with the
 * switches
 * ------------------------------------------------------------------------- */

/* [MINIMAP] DefaultView=Elevation|TerrainType|TerrainColors|SensorRange|
   OreLocations|MovementCost: the minimap mode (MINIMAP_*) every battle starts in
   (hooks\LayoutBattleScreen.c); missing or unknown = Elevation, the base game's
   start. MovementCost reads as Elevation while MOD_MinimapMoveCost is off.
   Also set from the Mods dialog (mods\mods.c). */
#define MINIMAP_VIEWS 6
extern int COMMUNITY_MinimapDefaultView;
extern const char *const COMMUNITY_MinimapViews[MINIMAP_VIEWS];  /* the ini values, by mode */

/* [TWEAK] ShieldsForwardBias=0..48: the forward preset's aim radius while
   MOD_ShieldsForwardBias is on (hooks\HandleShieldPopupInput.c) - 0 spreads the
   shields evenly, 48 = the most forward the dial gives (the game's '-' is 24);
   missing = SHIELD_BIAS_DEFAULT. Out of range values are clamped. Also set from
   the Mods dialog. */
#define SHIELD_BIAS_MAX     48
#define SHIELD_BIAS_DEFAULT 24
extern int COMMUNITY_ShieldsForwardBias;

/* [HELP] Mode=Online|Offline: what the game's help (F1, compiled out in
   CSTORM.EXE) opens (hooks\ManualTopicStub.c) - the topic's Online URL or its
   Offline manual.pdf page from community\help.csv; missing or unknown =
   Online. Also set from the Mods dialog. */
#define HELP_ONLINE     0
#define HELP_OFFLINE    1
#define HELP_MODES      2
extern int COMMUNITY_HelpMode;
extern const char *const COMMUNITY_HelpModes[HELP_MODES];  /* the ini values, by mode */

/* hooks\HandleShieldPopupInput.c: MOD_ShieldsForwardBias is on and `herc` isn't
   the Herc Carrier (which keeps the game's shield behaviour) */
BOOL Shields_BiasApplies(void *herc);
/* hooks\HandleShieldPopupInput.c: aim a herc's shields with the forward preset
   at COMMUNITY_ShieldsForwardBias and redistribute them */
void Shields_ApplyLandingBias(void *herc);

/* ---------------------------------------------------------------------------
 * Tables (tables\*.c) - community.dll's replacements for game data tables. A table
 * replaces the game's only in code that reads it through the name below, so
 * every game function reading the original must be ported first.
 * ------------------------------------------------------------------------- */

/* weapon sound sets and attack animations by Weapon.type
   (tables\Weapons.c), replacing GAME_WEAPON_SOUNDS and GAME_WEAPON_FX:
   the game's tables with originals\weapons.csv or weapons.csv applied (MOD_Weapons),
   filled by Weapons_Load */
#define WEAPON_TYPES        256     /* Weapon.type is a byte; the game uses 0..75 */
extern const WeaponSoundSet *g_weaponSounds[WEAPON_TYPES];
#define WEAPON_SOUNDS       g_weaponSounds
extern const WeaponFx *g_weaponFx[WEAPON_TYPES];
#define WEAPON_FX           g_weaponFx

/* the parts CSV (tables\Parts.c): community\originals\parts.csv or community\parts.csv (MOD_Parts),
   read once per load and handed to every Part<Kind>_Load below - NULL when the
   file is missing, and each table then keeps the game's rows */
typedef struct {
    const char *name;   /* "community\\parts.csv", for the log */
    char      **lines;  /* the file, one string per line */
    int         count;
} PartsCsv;

/* load every table below from the parts CSV */
void Parts_Load(HMODULE self);

/* the next row of `kind` at or after csv->lines[*line]: *row = the text after
   "<kind>,", *line = its 1-based line number; FALSE at the end */
BOOL Parts_NextRow(const PartsCsv *csv, const char *kind, int *line, const char **row);

/* patch the game's targeting computer rows (PART_COMPUTER) in place from the
   "computer" rows of the parts CSV; restores the game's rows first, so it can
   run again */
void PartComputer_Load(const PartsCsv *csv);

/* the same for the life support rows (PART_LIFE, "life") */
void PartLife_Load(const PartsCsv *csv);

/* the same for the sensor rows (PART_SENSOR, "sensor") */
void PartSensor_Load(const PartsCsv *csv);

/* the same for the shield rows (PART_SHIELD, "shield") */
void PartShield_Load(const PartsCsv *csv);

/* the same for the battery rows (PART_BATTERY, "battery") */
void PartBattery_Load(const PartsCsv *csv);

/* the same for the reactor rows (PART_REACTOR, "reactor") */
void PartReactor_Load(const PartsCsv *csv);

/* the same for the leg rows (PART_LEG, "leg") */
void PartLeg_Load(const PartsCsv *csv);

/* the same for the drive rows (PART_DRIVE, "drive") */
void PartDrive_Load(const PartsCsv *csv);

/* the same for the armor rows (PART_ARMOR, "armor") */
void PartArmor_Load(const PartsCsv *csv);

/* the same for the internal device rows (PART_INTERNAL, "internal") */
void PartInternal_Load(const PartsCsv *csv);

/* the same for the weapon rows (WEAPON_STATS, MOD_Weapons), and fill
   WEAPON_FX, WEAPON_SOUNDS and the weapon names from the same CSV (EXE must be
   mapped at CSTORM_IMAGE_BASE; mod switches read first) */
void Weapons_Load(HMODULE self);

/* weapon names from the same CSV: the full (part 0) or short (part 1) name
   of weapon type `type`, or NULL to keep the game's. Read by
   hooks\GetPoolString.c. */
#define WEAPON_NAME_MAX         63
#define WEAPON_SHORT_NAME_MAX   40      /* the weapons popup prints "%d: %s" into 60 bytes */
const char *Weapons_Name(int type, int part);


/* forget the weapon names hooks\GetPoolString.c has built and logged (the
   names changed) */
void GetPoolString_Reset(void);

/* hooks\BuildHercBuyCatalog.c: MOD_SimpleHercBay - patch (or restore) the
   stock herc designs' parts; the renamed design's TECH_TEXT entry, else NULL */
void SimpleHercBay_Apply(void);
char *SimpleHercBay_DesignName(StringPool *pool, int id);
/* ... and the row count the Herc Buy list would have for a company */
int HercBuyCatalog_Count(void *company);

/* hooks\HandleHercUpgradeInput.c: MOD_HercBaySaveButton / MOD_HercBayCycleButtons -
   give the HercUpgrade screen back its own control table (CloseHercUpgradeScreen) */
void HercUpgradeButtons_Detach(void *screen);

/* hooks\HandleHercBuyInput.c: MOD_HercBayLoadButton - give the HercBuy screen
   back its own control table (CloseHercBuyScreen) */
void HercBuyLoadButton_Detach(void *screen);

/* hooks\HandleMainMenuInput.c: MOD_HercBaseSaveButton - give the MainMenu
   screen back its own control table (CloseMainMenuScreen) */
void HercBaseSaveButton_Detach(void *screen);

/* hooks\HandleTopMenuInput.c: MOD_TopMenuLoadCareer - give the Top Menu back
   its own control table and Single Player row (CloseTopMenuScreen) */
void TopMenuLoadCareer_Detach(void *screen);
/* ... and hide the Single Player page's own Load Career after a page set-up
   (SwitchTopMenuSubmenu) */
void TopMenuLoadCareer_ConfigurePage(void *screen);

/* the same for the chassis rows (HERC_CHASSIS, MOD_Chassis) */
void HercChassis_Load(HMODULE self);

/* the same for the bioderm types and traits (BIODERM_TYPES, MOD_Bioderms) */
void BiodermTypes_Load(HMODULE self);
/* bioderms.csv's buyable column: type is in the single player BioVat list
   (hooks\PopulateBiodermVatStock.c) */
BOOL BiodermTypes_Buyable(int type);

/* the same for the Cybrid loadouts (CYBRID_CONFIGS, MOD_Cybrid_Units) */
void CybridConfigs_Load(HMODULE self);
/* TECH_TEXT entry `id` ("name\0shortName\0") rebuilt with cybrid_units.csv's
   name when id is a Cybrid unit row's nameId and the CSV renamed it; else
   NULL. Sets pool->len like the lookup (hooks\GetPoolString.c) */
char *CybridConfigs_Name(StringPool *pool, int id);
#define CYBRID_NAME_MAX         63

/* the sprite type a unit of this sprite type / chassis id is drawn with: the
   sprite column of chassis.csv (the id itself when unchanged or out of
   range) - used by hooks\CreateUnitActorAtCell.c */
int HercChassis_SpriteType(int type);

/* ---------------------------------------------------------------------------
 * Minimap movement cost mode (hooks\DrawMinimapHexCallback.c)
 * ------------------------------------------------------------------------- */

/* build the gradient and the map's cost range for a MINIMAP_MOVE_COST redraw -
   called by hooks\RenderAllMinimapHexes.c before the cells are drawn */
void MinimapMoveCost_Prepare(const HexGrid *grid);

/* WM_INITMENUPOPUP (mods\mods.c): add/remove Show Movement Cost in the
   Mini-Map popup; TRUE if `popup` is the Mini-Map popup */
BOOL MinimapMenu_OnInitPopup(HMENU popup);

/* WM_COMMAND (mods\mods.c): TRUE if `id` was Show Movement Cost and was handled */
BOOL MinimapMenu_OnCommand(int id);

/* ---------------------------------------------------------------------------
 * Loader services (community.c)
 * ------------------------------------------------------------------------- */

/* append printf-style text to community.log (no-op if the log couldn't be opened) */
void Log(const char *fmt, ...);

/* path (MAX_PATH chars) of a file named `name` in the DLL's own folder */
BOOL SiblingPath(HMODULE self, const char *name, char *path);

/* re-read community.ini mod switches and reload the tables (hooks stay installed;
   every port checks its MOD_<Name> each call). Main thread only. */
void CommunityRefresh(void);

/* hooks\Shell.c: hooks comdlg32's GetOpenFileNameA/GetSaveFileNameA (after MH_Initialize) */
void Shell_Install(void);

/* hooks\MouseSideButtons.c: the WH_GETMESSAGE hook for MOD_MouseSideButtons -
   called by the loader after Shell_Install */
void MouseSideButtons_Install(void);

/* hooks\MusicFolder.c: restarts the current CD music when MOD_MusicFolder changed where
   it comes from - called by CommunityRefresh */
void MusicFolder_Refresh(void);

/* hooks\ManualTopicStub.c: points the game's help stub at our port (after the
   MinHook hooks) */
void ManualTopicStub_Install(void);

/* hooks\Shell.c: file name the next GetOpen/SaveFileNameA starts with when the game
   gives none (invalid file name characters dropped); NULL clears it */
void Shell_SetDefaultFileName(const char *name);

#endif /* COMMUNITY_H */
