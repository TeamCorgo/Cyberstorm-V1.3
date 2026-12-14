/*
 * game.h - CSTORM.EXE addresses used by the hooks: structs, objects, globals
 * and functions. VAs are Ghidra's (image base 0x400000, no rebasing); names
 * match the Ghidra project.
 */
#ifndef GAME_H
#define GAME_H

#include <windows.h>

#define CSTORM_IMAGE_BASE   0x400000

/* call a game function / access a game global by address. Every game function
   used here takes stack args with caller cleanup (Watcom stack convention =
   __cdecl). */
#define GAME_FN(addr, ret, args)    ((ret (__cdecl *) args)(UINT_PTR)(addr))
#define GAME_VAR(addr, type)        (*(type *)(UINT_PTR)(addr))

/* ---------------------------------------------------------------------------
 * Structs
 * ------------------------------------------------------------------------- */

/* The shell app object (DAT_004a7058, set up by StaticInit_GameApp) - passed
   to every screen handler. Fields are unaligned. */
#pragma pack(push, 1)
typedef struct GameApp GameApp;
typedef void (__cdecl *GameAppMethod)(GameApp *app, int arg);
struct GameApp {
    DWORD          active;        /* +0x00  GameLoop runs the shell while nonzero */
    GameAppMethod *vtbl;          /* +0x04  0x48c898 */
    BYTE           _08[0x0c];
    BYTE           side;          /* +0x14  campaign attacking side (0-2) */
    BYTE           _15[0x2e];
    BYTE           input[4];      /* +0x43  Input_PollButtonState block (device enable bits) */
    DWORD          buttons;       /* +0x47  mouse bits from the last poll, see MOUSE_* */
    DWORD          returnScreen;  /* +0x4b */
    DWORD          screen;        /* +0x4f  GameApp_DispatchScreenEvents switches on this */
    DWORD          menuArg;       /* +0x53  3rd argument of the main-menu Inits */
};
#pragma pack(pop)
C_ASSERT(FIELD_OFFSET(GameApp, side) == 0x14);
C_ASSERT(FIELD_OFFSET(GameApp, input) == 0x43);
C_ASSERT(FIELD_OFFSET(GameApp, menuArg) == 0x53);

/* The combat object (COMBAT, 0x4d2460) - passed to the combat renderers */
#pragma pack(push, 1)
typedef struct {
    BYTE  _000[0x2c];
    BYTE  refreshFlags;   /* +0x02c  set by unit/HUD/target changes (0x04: a unit died) */
    BYTE  _02d[0x959];
    int   player;         /* +0x986  compared with a shooter's owner: own vs other FX setting */
    BYTE  _98a[0x617];
    int   zoom;           /* +0xfa1  view scale, 16 = 1:1 */
    int   facing;         /* +0xfa5  view facing 0..5 (the minimap turns with it) */
} Combat;
#pragma pack(pop)
C_ASSERT(FIELD_OFFSET(Combat, player) == 0x986);
C_ASSERT(FIELD_OFFSET(Combat, zoom) == 0xfa1);

/* A weapon's stat block: a WEAPON_STATS entry, or the scaled copy
   Combat_FireWeapon makes of one (Unit_GetStatBlock_Scaled) */
#pragma pack(push, 1)
typedef struct {
    BYTE  _00;
    BYTE  type;           /* +0x01  index into WEAPON_STATS / WEAPON_FX / WEAPON_SOUNDS */
    BYTE  _02[0x22];
    signed char falloffStart; /* +0x24  blast damage by range (shooter to impact, /1000): */
    signed char falloffEnd;   /* +0x25    100% up to falloffStart, 0% at falloffEnd */
    BYTE  _26[0x09];
    int   _2f;            /* +0x2f  the larger of these two is the fire */
    int   _33;            /* +0x33    sound's range (Audio_PlaySoundAtRange) */
    BYTE  _37[0x05];
    signed char blast;    /* +0x3c  area damage reaches blast - 1 hexes out (1..4) */
    BYTE  missExplodes;   /* +0x3d  a miss still hits where it lands (as with blast 2+) */
    BYTE  _3e[0x08];
} Weapon;
#pragma pack(pop)
C_ASSERT(FIELD_OFFSET(Weapon, _33) == 0x33);
C_ASSERT(FIELD_OFFSET(Weapon, blast) == 0x3c);
C_ASSERT(sizeof(Weapon) == 0x46);

/* A weapon type's attack animation (WEAPON_FX entry) */
#pragma pack(push, 1)
typedef struct {
    BYTE  kind;           /* +0x00  0 beam (moving bolt: lasers, 'bullet' hook), 1 arc (ELF:
                                    'beam' hook), 2 shell (unrotated sprite, muzzle flash:
                                    'missile' hook), 3 missile (sprite faces its flight: 'explosive' hook) */
    signed char fireAnim; /* +0x01  shooter's firing animation (Unit_PlayAnimation), 0 = none */
    signed char shots;    /* +0x02  bursts per attack */
    BYTE  launchDelay;    /* +0x03  kinds 2/3: projectile i starts i x this behind (InitProjectile) */
    BYTE  soundEveryShot; /* +0x04  0: fire sound on the first burst only */
    BYTE  _05;            /* +0x05  never read */
    BYTE  speedProfile;   /* +0x06  kinds 2/3: row of the 0x4a26e0 table (speed, accel, max, min) */
    BYTE  _07;            /* +0x07  never read */
    BYTE  arcHeight;      /* +0x08  kinds 2/3: lob height = this x range / Weapon+0x21 x 50 / 1000 */
    BYTE  colorRamp;      /* +0x09  beam/arc: index into BEAM_COLOR_RAMPS */
    BYTE  width;          /* +0x0a  width x zoom / 16, clamped 1..5 */
    BYTE  travel;         /* +0x0b  beam: frames per burst = FX setting x this / 20 + 1;
                                    arc: jitterMin (DrawLightningBolt jitter = (+0x0c - this) x zoom / 16) */
    BYTE  jitterMax;      /* +0x0c  arc */
    BYTE  duration;       /* +0x0d  arc: frames per burst = FX setting x this / 10 + 1 */
    DWORD segmentLen;     /* +0x0e  arc: length / this + 2 = segments */
} WeaponFx;
#pragma pack(pop)
C_ASSERT(FIELD_OFFSET(WeaponFx, segmentLen) == 0x0e);

/* A weapon type's sounds (WEAPON_SOUNDS entry): 4 slots, slot 0 = fire.
   Read by Audio_PlaySoundAtRange. */
#pragma pack(push, 1)
typedef struct {
    short sound;          /* Audio_PlaySoundEffect id */
    BYTE  params[4];      /* volume/pitch-style base + spread bytes */
    WORD  _pad;
} WeaponSound;
typedef struct {
    WeaponSound slot[4];
} WeaponSoundSet;
#pragma pack(pop)
C_ASSERT(sizeof(WeaponSoundSet) == 0x20);

/* WEAPON_FX entry of a shell weapon (kind 2; the hook calls it missile): same header as WeaponFx,
   its own fields from +0x09 */
#pragma pack(push, 1)
typedef struct {
    BYTE  kind;           /* +0x00  2 */
    signed char fireAnim; /* +0x01 */
    signed char shots;    /* +0x02  missiles per attack (the animation has room for 20) */
    BYTE  launchDelay;    /* +0x03  see WeaponFx */
    BYTE  soundEveryShot; /* +0x04  0: one fire sound at launch, else one per missile */
    BYTE  _05;
    BYTE  speedProfile;   /* +0x06 */
    BYTE  _07;
    BYTE  arcHeight;      /* +0x08 */
    BYTE  sprite;         /* +0x09  Projectile_AllocSprite(sprite, spriteArg): scale = arg x 10 */
    BYTE  spriteArg;      /* +0x0a */
    BYTE  launchFx;       /* +0x0b  Particle_SpawnWeaponEffect on the shooter (muzzle), 0 = none */
    BYTE  launchFxArg;    /* +0x0c  its scale (x 16) */
    BYTE  launchFx2;      /* +0x0d  2nd effect; + shooter byte +0x26 when nonzero */
    BYTE  launchFx2Arg;   /* +0x0e */
    BYTE  launchFx2Flags; /* +0x0f  effect byte +7 */
    BYTE  trail[5];       /* +0x10  Projectile_InitTumbleAndTrail: see PROJECTILE_TRAIL */
} MissileFx;
#pragma pack(pop)
C_ASSERT(FIELD_OFFSET(MissileFx, trail) == 0x10);

/* WEAPON_FX entry of a missile weapon (kind 3; the hook calls it explosive): same header as WeaponFx,
   its own fields from +0x09 */
#pragma pack(push, 1)
typedef struct {
    BYTE  kind;           /* +0x00  3 */
    signed char fireAnim; /* +0x01 */
    signed char shots;    /* +0x02  shells per attack (the animation has room for 20) */
    BYTE  launchDelay;    /* +0x03  see WeaponFx */
    BYTE  soundEveryShot; /* +0x04  0: one fire sound at launch, else one per shell */
    BYTE  _05;
    BYTE  speedProfile;   /* +0x06 */
    BYTE  _07;
    BYTE  arcHeight;      /* +0x08 */
    BYTE  _09;            /* +0x09  never read */
    BYTE  sprite;         /* +0x0a  Projectile_AllocSprite(sprite, spriteArg) */
    BYTE  spriteArg;      /* +0x0b */
    BYTE  trail[5];       /* +0x0c  Projectile_InitTumbleAndTrail: see PROJECTILE_TRAIL */
} ExplosiveFx;
#pragma pack(pop)
C_ASSERT(FIELD_OFFSET(ExplosiveFx, trail) == 0x0c);

/* MissileFx/ExplosiveFx trail[] (SetProjectileEffects):
   [0] trail puff sprite and [1] its scale (x 10), 0 = no trail;
   [2] puff effect byte +0x0b (0 = 1);
   [3] ground shadow sprite (0xff = the projectile's) and [4] its scale
       (0xff = projectile scale / 14); shown only on longer flights */

/* An attack (Combat_BuildActionStruct; Combat_SpawnProjectile's param_6):
   shooter end, target end and a tail */
#pragma pack(push, 1)
typedef struct {
    int         mapIndex;     /* +0x00  hex, index into g_hexVisibility */
    BYTE        _04[0x08];
    int         x, y;         /* +0x0c  position */
    BYTE        _14[0x30];
    BYTE       *unit;         /* +0x44  src: the shooter or NULL (+8 = owning player) */
    int         unitId;       /* +0x48  dst: the target unit's id (GetActorById), 0 = none */
    BYTE        _4c[0x08];
} ShotEnd;
typedef struct {
    ShotEnd     src;          /* +0x00 */
    ShotEnd     dst;          /* +0x54 */
    BYTE        _a8[0x0c];
} Shot;
#pragma pack(pop)
C_ASSERT(sizeof(ShotEnd) == 0x54);
C_ASSERT(FIELD_OFFSET(Shot, dst) == 0x54);
C_ASSERT(sizeof(Shot) == 0xb4);

/* One missile/shell in flight (Combat_AnimateMissile and
   Combat_AnimateExplosive keep an array on their stack) */
#pragma pack(push, 1)
typedef struct {
    BYTE  _00[0x40];
    int   finished;       /* +0x40  returned by Projectile_AdvanceTick */
    BYTE  _44[0x08];
    int   soundPlayed;    /* +0x4c  this projectile's fire sound played */
    BYTE  _50[0x3c];
} Projectile;
#pragma pack(pop)
C_ASSERT(sizeof(Projectile) == 0x8c);

/* The effect the scene renderer draws while an attack animates (SHOT_FX,
   0x4dcc38) - set by Combat_AnimateBullet / Combat_AnimateBeam */
typedef struct {
    int             from[2];  /* +0x00 */
    int             to[2];    /* +0x08  bullet: current head position */
    int             frame;    /* +0x10  beam: 0,1,2..  bullet: frames left, 8 between bursts */
    const BYTE     *colors;   /* +0x14  colour ramp */
    int             width;    /* +0x18 */
    int             segments; /* +0x1c  beam; 0 for bullets */
    const WeaponFx *fx;       /* +0x20  beam; NULL for bullets */
} ShotFx;
C_ASSERT(FIELD_OFFSET(ShotFx, fx) == 0x20);

/* State of one area-damage pass (AREA_DAMAGE, 0x4dcbc0): set up by
   Combat_ApplyAreaDamage, read by its per-hex callback AREA_DAMAGE_HEX */
#pragma pack(push, 1)
typedef struct {
    const Weapon         *weapon;          /* +0x00 */
    const Weapon         *baseWeapon;      /* +0x04  WEAPON_STATS entry of weapon->type */
    int                   shooterPos[2];   /* +0x08  HexCoord_ToScreenOffset of the shooter's hex */
    int                   shooterCoord[2]; /* +0x10  IndexToHexCoord of it */
    int                   impactPos[2];    /* +0x18  same for the impact hex */
    int                   impactCoord[2];  /* +0x20 */
    int                   bearing;         /* +0x28  Vec2_ComputeBearing(impactPos, shooterPos) */
    int                   damagePct;       /* +0x2c  range falloff, 10..100 */
    BYTE                 *shooter;         /* +0x30  unit on the shooter's hex; none = no damage */
    BYTE                 *casualty;        /* +0x34  set by the callback */
    int                   _38;             /* +0x38 */
    BYTE                  _3c[0x04];
    const WeaponSoundSet *sound;           /* +0x40  WEAPON_SOUNDS entry, for the callback */
    BYTE                  _44[0x18];
    int                   _5c;             /* +0x5c */
    int                   result[2];       /* +0x60  read back by Combat_FireWeapon for the HUD;
                                                     result[1] + casualty -> pilot casualty */
} AreaDamage;
#pragma pack(pop)
C_ASSERT(FIELD_OFFSET(AreaDamage, sound) == 0x40);
C_ASSERT(FIELD_OFFSET(AreaDamage, result) == 0x60);

/* A string pool (misc\strpool.c: InitStringPool/LoadStringPool/GetPoolString).
   data is the loaded .bin: ints first id, last id, entry count, ?, ?,
   search mode, then from +0x18 either one offset per id (mode 0; the
   string's length = the next offset - this one, 0 = strlen + 1) or
   {offset, id} pairs searched for the id. Offsets are from data. */
typedef struct {
    const char *file;     /* +0x00  e.g. "TechTxt.bin" */
    char       *copy;     /* +0x04  where a string of an unloaded pool is copied */
    int         copySize; /* +0x08 */
    int        *data;     /* +0x0c  NULL = not loaded */
    int         len;      /* +0x10  length of the last string returned, NULs included */
} StringPool;
C_ASSERT(sizeof(StringPool) == 0x14);

/* A map cell (HexGrid.cells) */
#pragma pack(push, 1)
typedef struct {
    BYTE  type;           /* +0x00  terrain type 0..14 */
    BYTE  height;         /* +0x01 */
    BYTE  _02;
    BYTE  feature;        /* +0x03  feature class ('A' = 0x41, 'B' = 0x42 ore deposit, 0 = none) */
    BYTE  _04[0x08];
} HexCell;
#pragma pack(pop)
C_ASSERT(sizeof(HexCell) == 0x0c);

/* A hex grid (HEX_MAP) */
#pragma pack(push, 1)
typedef struct {
    BYTE     _00[0x10];
    int      centerCol;   /* +0x10 */
    int      centerRow;   /* +0x14 */
    int      centerCell;  /* +0x18 */
    BYTE     _1c[0x0c];
    int      cellCount;   /* +0x28  cells are 1..cellCount - 1, 0 = none */
    BYTE     _2c[0x18];
    HexCell *cells;       /* +0x44 */
    BYTE     _48[0x08];
} HexGrid;
#pragma pack(pop)
C_ASSERT(FIELD_OFFSET(HexGrid, cells) == 0x44);
C_ASSERT(sizeof(HexGrid) == 0x50);

/* hexes within a radius of a center (HexRange_InitStruct/SetCenter/ForEach;
   Ghidra: HexArea). HexRange_ForEach sets col/row/cell before each callback. */
typedef struct {
    HexGrid *grid;        /* +0x00 */
    int      col;         /* +0x04 */
    int      row;         /* +0x08 */
    int      cell;        /* +0x0c  0 = off the map */
    BYTE     _10[0x18];
} HexRange;
C_ASSERT(sizeof(HexRange) == 0x28);

/* The battle minimap (MINIMAP; Ghidra: MinimapView) */
typedef struct {
    HexRange area;        /* +0x00 */
    int      mode;        /* +0x28  MINIMAP_* */
    int      _2c[2];
    int      scale;       /* +0x34  pixels per cell, 2..8 */
    int      _38[4];
    int      centerX;     /* +0x48 */
    int      centerY;     /* +0x4c */
    int      facing;      /* +0x50  0..5 */
    int      _54;
} MinimapView;
C_ASSERT(FIELD_OFFSET(MinimapView, mode) == 0x28);
C_ASSERT(sizeof(MinimapView) == 0x58);

/* MinimapView.mode, set from the Mini-Map menu (HandleBattleHotkeys) */
#define MINIMAP_ELEVATION       0   /* Show Elevation        0x75a8 */
#define MINIMAP_TERRAIN_TYPE    1   /* Show Terrain Type     0x75aa */
#define MINIMAP_TERRAIN_COLORS  2   /* Show Terrain Colors   0x75a9 */
#define MINIMAP_SENSOR_RANGE    3   /* Show Sensor Range     0x75ab */
#define MINIMAP_ORE             4   /* Show Ore Locations    0x75ac */
#define MINIMAP_MOVE_COST       5   /* Community: Show Movement Cost (hooks\DrawMinimapHexCallback.c) */

/* fog of war (g_minimapFog) */
typedef struct {
    BYTE  _00[0x0c];
    BYTE *explored;       /* +0x0c  per cell, 0 = never seen */
    BYTE *visible;        /* +0x10  per cell, 0 = not in sensor range now */
} FogOfWar;

/* unit table (g_units, g_unitCount entries of UNIT_SIZE bytes) */
#define UNIT_SIZE           0x98
#define UNIT_ANIM(u)        (*(BYTE *)((u) + 0x25))   /* 0x11 = wreck */
#define UNIT_ANIM_MOVING    0x0c                      /* ticked by the attack animations */
#define UNIT_MOVER(u)       ((u) + 0x20)              /* Unit_TickMovement's argument */
#define UNIT_WRECK          0x11                      /* UNIT_ANIM of a destroyed unit or base */
#define CHASSIS_VERMINUS    9                         /* GetHercChassisId of a Verminus (first Cybrid chassis) */
#define CHASSIS_HERC_CARRIER 0x1f                     /* GetHercChassisId of the Herc Carrier */
#define UNIT_REMOVED(u)     (*(BYTE *)((u) + 0x89))   /* off the map: GetFirstActor & co. skip it */

/* vtbl slot 2: Game_Shutdown(app, nextMode) @ 0x4011ac - next GameLoop mode,
   0 = exit the game */
#define GAMEAPP_SHUTDOWN    2

/* app->buttons mouse bits (Input_PollAllDevices): button down now; the same
   bit << 2 = down at the previous poll */
#define MOUSE_LEFT          0x10
#define MOUSE_RIGHT         0x20
#define MOUSE_PRESSED(b, m)  (((b) & ((m) | (m) << 2)) == (m))
#define MOUSE_RELEASED(b, m) (((b) & ((m) | (m) << 2)) == (m) << 2)

/* ---------------------------------------------------------------------------
 * Objects
 * ------------------------------------------------------------------------- */

#define TITLE_SCREEN        ((void *)0x4afa84)   /* screen 1; Ghidra: PreBattleScreen_* */
#define SCORE_SCREEN        ((void *)0x4afbfc)
#define MAIN_MENU_SCREEN    ((void *)0x4aebe0)
#define NEW_OR_CONTINUE     ((void *)0x4b82fc)
#define SKIRMISH_SETUP      ((void *)0x4b7904)
#define CAMPAIGN            ((void *)0x4c934c)
#define TITLE_FLX_TIMER     ((void *)0x4ae5ac)   /* title music/FLX replay, 9 s */
#define ATTRACT_TIMER       ((void *)0x4a7040)   /* idle intro movie replay, 2 min */
#define DISPLAY             ((void *)0x513888)
#define DIRTY_RECT          ((void *)0x51391c)
#define SHELL_BACKBUF       ((void *)0x511948)
#define SHELL_SURFACE       ((void *)0x511958)
#define SHELL_PALETTE       ((void *)0x511968)
#define PALETTE_PATCH_SRC   ((void *)0x4b1aea)
#define COMBAT              ((Combat *)0x4d2460)
#define SHOT_FX             ((ShotFx *)0x4dcc38)
#define COMBAT_RNG          ((DWORD *)0x4d3e04)        /* LFSR_Advance state */
#define HEX_MAP             ((void *)0x4d3594)         /* the battle's hex grid */
#define CELL_OCCUPANT_HEX   ((void *)0x4575a0)         /* HexRange_ForEach callback: StampCellOccupantCallback */
#define g_stampOccupant     GAME_VAR(0x4d4278, int)    /* CELL_OCCUPANT_HEX in: the actor id it writes */
#define MP_SETUP_NET        ((void *)0x4f6624)         /* BroadcastTurnTimeLimit's argument */
#define MINIMAP             ((MinimapView *)0x4d3698)  /* g_Minimap */
#define MINIMAP_RECT_IN     ((int *)0x4d36f0)          /* SetMinimapRect input: mode, x, y, scale, facing */
#define COMBAT_REDRAW_MINIMAP 0x02                     /* Combat.refreshFlags: UpdateMinimap redraws every cell */
#define AREA_DAMAGE         ((AreaDamage *)0x4dcbc0)
#define AREA_DAMAGE_HEX     ((void *)0x45c220)         /* per-hex callback (LAB_0045c220, no Ghidra function) */
#define FIND_FREE_CELL      ((void *)0x456ca0)         /* HexRange_ForEach callback: FindFreeCellForUnitCallback */
#define STR_ACTORADD_C      ((const char *)0x4a0514)   /* "sim\actoradd.c" */

/* sprite types (a unit's sprite type is its chassis id by default): 0x3c
   bytes each from 0x4a0cb0 - draw mode, animation setup, footprint, mobile
   flag, muzzle data. Read by GetSpriteFrame, which loads the art
   HRC%03d%c%d.ANX by sprite type. */
#define SPRITE_TYPE_SIZE    0x3c
#define SPRITE_FOOTPRINT(t) GAME_VAR(0x4a0cbc + (t) * SPRITE_TYPE_SIZE, int)  /* map size, 1 = one hex */

/* per weapon type (Weapon.type, 0..75): Herc slots 11-18 item table
   (PTR_DAT_00493d94[11 * 5] .. [18 * 5]), rows by item id = type, 0 =
   empty - patched in place by tables\Weapons.c (Ghidra: g_aItemWeapon) */
#define WEAPON_STATS        ((const Weapon *)0x49cb38)
/* PTR_DAT_004a2c58, GAME_WEAPON_TYPES entries of WEAPON_FX_MAX bytes at most
   (by kind: beam 0x0c, arc 0x14, shell 0x18, missile 0x14) - read only
   by Combat_SpawnProjectile and the four Combat_Animate* functions, whose
   ports read community.dll's WEAPON_FX (tables\Weapons.c) instead. */
#define GAME_WEAPON_FX      ((const WeaponFx *const *)0x4a2c58)
#define WEAPON_FX_MAX       0x18
#define WEAPON_FX_KINDS     4
/* DAT_004a32e8, GAME_WEAPON_TYPES entries - the game reads it only in
   Combat_ApplyAreaDamage, Combat_AnimateBullet, Combat_AnimateBeam,
   Combat_AnimateMissile, Combat_AnimateExplosive and Combat_SpawnProjectile.
   Their ports read community.dll's WEAPON_SOUNDS (tables\Weapons.c) instead;
   a hook that couldn't be installed (community.log SKIP/FAIL) still reads this one. */
#define GAME_WEAPON_SOUNDS  ((const WeaponSoundSet *const *)0x4a32e8)
#define GAME_WEAPON_TYPES   76                         /* 0 = Empty .. 75 = EMP */
/* item slot tables (g_aSlotTables, 0x14 bytes per Herc slot 0..21: rows,
   row size, TECH_TEXT id of item 0, row count, category) */
#define SLOT_TECHTXT_BASE(slot) GAME_VAR(0x493d94 + (slot) * 0x14 + 8, int)
#define SLOT_FIRST_WEAPON   11                         /* weapon slots 11-18 */
/* TechTxt.bin: item names, entry SLOT_TECHTXT_BASE + item id = "full name\0short
   name\0" (GetHercItemName / GetHercItemAltLabel, GetPoolSecondaryText) */
#define TECH_TEXT           ((StringPool *)0x511e04)
/* HelpLink.bin: help topic names, entry id = "#<topic>" (1..67) */
#define MANUAL_TOPICS       ((StringPool *)0x511eb8)
#define g_nHelpContextId    GAME_VAR(0x4a420c, int)    /* the current screen's help topic id */
#define RESOURCE_FILES      ((void *)0x511ecc)         /* LoadResourceFile's archive set */
#define STR_STRPOOL_C       ((const char *)0x4a49e8)   /* "misc\strpool.c" */
/* targeting computers: Herc slot 9 item table (PTR_DAT_00493d94[9 * 5]),
   rows by item id, 0 = none - patched in place by tables\PartComputer.c */
#define PART_COMPUTER       ((BYTE *)0x49c730)
#define PART_COMPUTER_COUNT 12
#define PART_COMPUTER_SIZE  0x27
/* life support: Herc slot 10 item table (PTR_DAT_00493d94[10 * 5]),
   rows by item id, 0 = none - patched in place by tables\PartLife.c */
#define PART_LIFE           ((BYTE *)0x49c904)
#define PART_LIFE_COUNT     11
#define PART_LIFE_SIZE      0x33
/* sensors: Herc slot 8 item table (PTR_DAT_00493d94[8 * 5]), rows by
   item id, 0 = none - patched in place by tables\PartSensor.c */
#define PART_SENSOR         ((BYTE *)0x49c470)
#define PART_SENSOR_COUNT   18
#define PART_SENSOR_SIZE    0x27
/* shields: Herc slot 7 item table (PTR_DAT_00493d94[7 * 5]), rows by
   item id, 0 = none - patched in place by tables\PartShield.c */
#define PART_SHIELD         ((BYTE *)0x49c100)
#define PART_SHIELD_COUNT   16
#define PART_SHIELD_SIZE    0x37
/* shield factor per weapon type (signed byte, 50 = x1): a hit on a Herc
   is scaled to damage x this / 50 before the shield split
   (CalcShieldAbsorption, ApplyShieldHit). Every shield row's +0x1b points
   here. Shown, read-only, as the weaponFactor column of the parts.csv shield rows
   (tables\PartShield.c) */
#define SHIELD_VS_WEAPON    ((signed char *)0x49aae4)
/* batteries: Herc slot 6 item table (PTR_DAT_00493d94[6 * 5]), rows by
   item id, 0 = none - patched in place by tables\PartBattery.c */
#define PART_BATTERY        ((BYTE *)0x49bc7c)
#define PART_BATTERY_COUNT  33
#define PART_BATTERY_SIZE   0x23
/* reactors: Herc slot 5 item table (PTR_DAT_00493d94[5 * 5]), rows by
   item id, 0 = none - patched in place by tables\PartReactor.c */
#define PART_REACTOR        ((BYTE *)0x49ba2c)
#define PART_REACTOR_COUNT  19
#define PART_REACTOR_SIZE   0x1f
/* legs: Herc slots 3 and 4 item table (PTR_DAT_00493d94[3 * 5] and
   [4 * 5]), rows by item id, 0 = none - patched in place by
   tables\PartLeg.c */
#define PART_LEG            ((BYTE *)0x49b8cc)
#define PART_LEG_COUNT      13
#define PART_LEG_SIZE       0x1b
/* drives: Herc slot 2 item table (PTR_DAT_00493d94[2 * 5]), rows by
   item id, 0 = none - patched in place by tables\PartDrive.c */
#define PART_DRIVE          ((BYTE *)0x49b5c4)
#define PART_DRIVE_COUNT    25
#define PART_DRIVE_SIZE     0x1f
/* armors: Herc slot 1 item table (PTR_DAT_00493d94[1 * 5]), rows by
   item id, 0 = minimal - patched in place by tables\PartArmor.c */
#define PART_ARMOR          ((BYTE *)0x49ac64)
#define PART_ARMOR_COUNT    32
#define PART_ARMOR_SIZE     0x4b
/* armor materials: 8 tables of 8 ints, damage % by weapon damage class
   (Weapon +0x1f); an armor row's +0x1f points at one */
#define ARMOR_MATERIALS     ((BYTE *)0x49ab64)
#define ARMOR_MATERIAL_COUNT 8
#define ARMOR_MATERIAL_SIZE 0x20
/* internal devices: Herc slots 19-22 item table (PTR_DAT_00493d94[19 * 5]
   .. [22 * 5]), rows by item id, 0 = empty - patched in place by
   tables\PartInternal.c */
#define PART_INTERNAL       ((BYTE *)0x49e000)
#define PART_INTERNAL_COUNT 35
#define PART_INTERNAL_SIZE  0x47
/* chassis: Herc slot 0 item table (PTR_DAT_00493d94[0]), rows by
   chassis id - patched in place by tables\HercChassis.c */
#define HERC_CHASSIS        ((BYTE *)0x494a98)
#define HERC_CHASSIS_COUNT  34
#define HERC_CHASSIS_SIZE   0x2d5
/* bioderm types: g_apBiodermTypes, 30 pointers to BiodermType records, each
   pointing at a BiodermTraits set - patched in place by tables\BiodermTypes.c */
#define BIODERM_TYPES       ((BYTE **)0x493cd8)
#define BIODERM_TYPE_COUNT  30
#define BIODERM_TYPE_SIZE   0x1ac
#define BIODERM_TRAITS_SIZE 0x18
/* company ranks: g_RankTable, 15 RankEntry rows {promotion points, max
   Hercs, max Bioderms, free bioderm type (short, -1 = none), rank class,
   title} - free types patched by tables\BiodermTypes.c */
#define RANK_TABLE          ((BYTE *)0x494074)
#define RANK_COUNT          15
#define RANK_ENTRY_SIZE     0x10
#define RANK_FREE_BIODERM   0x06
/* Cybrid unit configs: g_aUnitConfigsType1to9, the enemy loadouts random
   forces and scripted spawns are built from (PickEnemyUnitConfig,
   CreateHercFromTemplate) - patched in place by tables\CybridConfigs.c */
#define CYBRID_CONFIGS      ((BYTE *)0x49efcc)
#define CYBRID_CONFIG_COUNT 51
#define CYBRID_CONFIG_SIZE  0x2f
/* Cybrid buildings: g_aUnitConfigsType10to16, same row layout (+ building
   kind and spawner fields) - also tables\CybridConfigs.c */
#define CYBRID_BUILDINGS      ((BYTE *)0x49f958)
#define CYBRID_BUILDING_COUNT 32
#define BEAM_COLOR_RAMPS    ((const BYTE *)0x4a342c)   /* 9 bytes per WeaponFx.colorRamp */

/* minimap palette colours (DrawMinimapHexCallback) */
#define MINIMAP_TERRAIN_COLOR ((const BYTE *)0x4904a4) /* g_abMinimapTerrainColor[8]: by height / type */
#define MINIMAP_ORE_COLOR   ((const BYTE *)0x4904ac)   /* g_abMinimapHeightColor: by ore value / 10 */
#define TERRAIN_HEIGHT_COLORS ((const BYTE *)0x4c7984) /* g_aTerrainHeightColors: 8 bands per terrain type */
/* GUI colours (BuildGuiColorTable: nearest palette index of 17 standard colours) */
#define GUI_COLOR(i)        GAME_VAR(0x4bc4bc + (i) * 4, int)
#define GUI_COLOR_FOG       0                          /* unexplored minimap cell */
#define GUI_COLOR_FEATURE_A 1                          /* minimap feature class 'A' */
#define GUI_COLOR_ORE       6                          /* minimap feature class 'B' (ore deposit) */

/* planet terrain move costs, before BuildTerrainMoveCostTable scales them for
   a herc (g_PlanetTerrain): base cost per terrain type (15 records of 0x27
   bytes), cost term per feature class 1..64 (8 bytes apart), and the cost of
   feature class 65 */
#define TERRAIN_TYPES       15
#define TERRAIN_BASE_COST(t)  GAME_VAR(0x4c6923 + (t) * 0x27, BYTE)
#define FEATURE_COST_TERM(c)  GAME_VAR(0x4c6b6b + (c) * 8, BYTE)
#define FEATURE_SPECIAL_COST  GAME_VAR(0x4c68c3, BYTE)

/* pointer to the build string ("Created: Dec 13 1996 ...", or the text the
   "Update About screen" patch puts there) - same pointer the original About
   passed to SetDlgItemTextA(hDlg, 201, ...). */
#define CSTORM_BUILD_STR    ((const char *const *)0x4a425c)
#define STR_ABOUT_ITEM200   ((const char *)0x4a4270)   /* "#####..." - About dialog item 200 */
#define STR_CSINTRO         ((const char *)0x48a0bd)   /* "csintro" */
#define STR_SEQUEL_ART      ((const char *)0x48a0c5)   /* "SEQUEL.ART" */
#define STR_FXOUT_C         ((const char *)0x4a3420)   /* "sim\fxout.c" */
#define STR_APPLY_C         ((const char *)0x4a2620)   /* "sim\apply.c" */

/* ---------------------------------------------------------------------------
 * Globals
 * ------------------------------------------------------------------------- */

#define g_titleFlxArmed     GAME_VAR(0x4ae5b8, DWORD)  /* 0: next TITLE_FLX_TIMER expiry only arms */
#define g_attractArmed      GAME_VAR(0x48e590, DWORD)  /* idle intro replay allowed (top menu) */
#define g_introEnabled      GAME_VAR(0x512370, DWORD)  /* ShellScreen_Init plays csintro only if set */
#define g_keyScan           GAME_VAR(0x4bb780, DWORD)  /* last key scancode, 1 = Esc */
#define g_inputPollPending  GAME_VAR(0x4bb798, DWORD)  /* next Input_PollButtonState reads devices */
#define g_gameMode          GAME_VAR(0x4c9772, DWORD)  /* CAMPAIGN+0x426, Campaign_SetGameMode */
#define g_scoreFromCampaign GAME_VAR(0x4d044f, BYTE)
#define g_sequelArtShown    GAME_VAR(0x51257c, DWORD)
#define g_palPatch          GAME_VAR(0x4b178e, DWORD)  /* palette options, read by every */
#define g_palAltMode        GAME_VAR(0x4affc6, DWORD)  /*   palette loader (LoadPaletteFile_PLX...) */
#define g_units             GAME_VAR(0x4d41e0, BYTE *) /* unit table, see UNIT_SIZE */
#define g_unitCount         GAME_VAR(0x4d41dc, int)
#define g_hexOccupant       GAME_VAR(0x4d35dc, int *)  /* per hex: 2 ints, [0] = actor id there (0 = free) */
#define g_spawnRng          ((DWORD *)0x51445c)        /* LFSR_Advance state for spawning */
#define HIT_RNG             ((DWORD *)0x4d3e08)        /* FireUnitWeapon: hit roll and miss scatter, seeded from g_spawnRng */
#define g_worldXpRate       GAME_VAR(0x4c927c, int)    /* WorldRecord +0x48: pilot XP per shot, % */
#define TERRAIN_VIEW        ((void *)0x4d360c)         /* g_TerrainView: world <-> screen */
#define WEAPONS_POPUP       ((void *)0x4d1a9c)
#define UNIT_REPORT         ((void *)0x4d214c)
#define NET_ACTION_QUEUE    ((void *)0x4faf48)
#define SHIELD_POPUP        ((void *)0x4d1ee4)         /* battle shield popup (aim dial) */
#define g_shieldPopupFacing GAME_VAR(0x4d1f38, int)    /* SHIELD_POPUP +0x54: dial's hex rotation */
#define g_shieldPopupFlags  GAME_VAR(0x4d1ebb, BYTE)   /* bit 0 cleared on every aim change */
#define g_shieldSnapKey     GAME_VAR(0x4bb7a4, DWORD)  /* modifier held: shield aim snaps to a hex side */
#define MISSION             ((void *)0x4dd0c0)         /* g_Mission */
#define FIRE_VOICE          ((const int *)0x4a0378)    /* g_anFireVoiceMessage, by CheckWeaponCanFire result */
#define g_freeCellNeed      GAME_VAR(0x4d4268, int)    /* FIND_FREE_CELL in: footprint - 1 + extra */
#define g_freeCellFound     GAME_VAR(0x4d4264, int)    /* FIND_FREE_CELL out: the hex, 0 = none */
#define UNIT_MAX            400
#define g_fxDetailOwn       GAME_VAR(0x4d3794, int)    /* combat FX settings (copied from options): */
#define g_fxDetailOther     GAME_VAR(0x4d3798, int)    /*   shots of COMBAT->player / of the others */
#define g_viewRect          GAME_VAR(0x4d382c, RECT)   /* combat viewport */
#define g_screenW           GAME_VAR(0x5138ac, int)    /* display size */
#define g_screenH           GAME_VAR(0x5138b0, int)
#define g_screenModeH       GAME_VAR(0x51255c, int)    /* below 500: battle screen 20 px shorter */
#define g_hexVisibility     GAME_VAR(0x4d3604, BYTE *) /* per hex, 0 = hidden by fog of war */
#define g_clipRect          GAME_VAR(0x5138fc, RECT)   /* clip rect of every blit routine */
#define g_detailLevel       GAME_VAR(0x512374, int)    /* graphics detail; <= 50 skips the Herc screens' intro flics */
#define g_shellImages       GAME_VAR(0x511dd4, BYTE *) /* shell image resource table (+0x100: Herc Manage panel picture) */
#define g_resourcesOpen     GAME_VAR(0x5121f0, DWORD)  /* archives open: pools may load */
#define g_minimapDraw       GAME_VAR(0x4c6298, MinimapView *) /* RenderAllMinimapHexes -> its callback */
#define g_minimapFog        GAME_VAR(0x4c629c, FogOfWar *)    /* SetMinimapFogOfWar, NULL = none */
#define FOG_OF_WAR          ((FogOfWar *)0x4d35f4)     /* g_FogOfWar: the viewing player's fog (visible = g_hexVisibility) */
#define g_minimapDrawScale  GAME_VAR(0x4c62a0, int)    /* g_minimapDraw->scale */
#define g_fastTerrainCache  GAME_VAR(0x4d35e8, BYTE *) /* 8 bytes per cell: +4/+5 minimap x/y at scale 2 */

/* ---------------------------------------------------------------------------
 * Functions
 * ------------------------------------------------------------------------- */

/* resources, string pools */
/* a whole resource file (flags bit 0: fatal if missing), or NULL */
#define LoadResourceFile                      GAME_FN(0x47c920, int *, (void *files, const char *name, int flags, int *buf, int arg))
#define FreeResourceMemory                    GAME_FN(0x47cb80, void, (void *block))
/* hooked: calling it runs hooks\GetPoolString.c */
#define GetPoolString                         GAME_FN(0x47c350, char *, (StringPool *pool, int id, int load))

/* timers */
#define Timer_Set                             GAME_FN(0x47abe0, void, (void *timer, DWORD ms))
#define Timer_HasElapsed                      GAME_FN(0x47ac20, int,  (void *timer))

/* LFSR random numbers (state = a DWORD such as g_spawnRng) and missions */
#define GetTickCountMs                        GAME_FN(0x47abc0, DWORD, (void))
#define RandomRange                           GAME_FN(0x47e1a0, int,  (DWORD *state, int min, int max))  /* min + step % (max-min+1) */
/* finishes a mission descriptor: seeds g_spawnRng with seed + 0x45, rolls the situation, pay */
#define FinalizeMissionParams                GAME_FN(0x4656a4, void, (int *mission, int mode, int flown, int won, int rank, int cybrid, int carrier))

/* screens */
#define Screen_GetCurrentEvent                GAME_FN(0x408d18, int,  (void *screen))
#define Screen_SetMode                        GAME_FN(0x408c7f, void, (void *screen, int mode))
#define Screen_CloseAndFadeOut                GAME_FN(0x408cca, void, (void *screen))
#define UI_UpdateTopMenu                      GAME_FN(0x4093b0, int,  (void *screen))  /* ignores its arg */
#define PreBattleScreen_Init                  GAME_FN(0x408b41, void, (void *screen, void *input, int arg))
#define PreBattleScreen_InitMusicAndFLX       GAME_FN(0x408e10, void, (void *screen))
#define ScoreScreen_Init                      GAME_FN(0x4094b9, void, (void *screen, void *input, int arg))
#define SkirmishSetup_Init                    GAME_FN(0x41ce63, void, (void *screen, void *input))
#define MainMenuScreen_Shutdown               GAME_FN(0x40791f, void, (void *screen))
#define InitMainMenuScreen                    GAME_FN(0x4074f0, void, (void *screen, void *input, int arg))
#define MainMenuScreen_NewOrContinue_Shutdown GAME_FN(0x41e6e4, void, (void *screen))
#define InitMainMenuScreen_NewOrContinue      GAME_FN(0x41dc45, void, (void *screen, void *input, int arg))

/* surfaces, palette, video */
#define Surface_ZeroPixelBuffer               GAME_FN(0x42742c, void, (void *surface))
#define Surface_BlitToDisplay                 GAME_FN(0x47b3a0, void, (void *surface))
#define Surface_ClearBuffer                   GAME_FN(0x47bab0, void, (void *surface, int color))
#define Screen_InvalidateDirtyRect            GAME_FN(0x4071ec, void, (void *surface))
#define Color_GetBlack                        GAME_FN(0x407200, int,  (void))
#define SnapshotRectState_AndInvalidate       GAME_FN(0x47ae20, void, (void *rect))
#define LoadBackgroundBitmap_AndBlit          GAME_FN(0x427d76, int,  (const char *file, void *palette))
#define BlitFullBitmap_ToDest                 GAME_FN(0x42754d, void, (void *src, void *dst, int x, int y))
#define PaletteScreen_FadeOut                 GAME_FN(0x42a0e0, void, (void))
#define PatchPaletteRange_FromSource          GAME_FN(0x47da40, void, (void *palette, void *src, int first, int count))
#define PostProcessLoadedPalette              GAME_FN(0x429f65, void, (void *palette, int mode))
#define SetPaletteRange_ClampedToUsableSlots  GAME_FN(0x47b430, void, (void *palette, int first, int count))
#define Video_PlayAVI                         GAME_FN(0x47520b, void, (const char *name))
#define SetDrawColors                         GAME_FN(0x47b930, void, (void *display, int outline, int fill))
#define DrawRectangle                         GAME_FN(0x47bad0, void, (void *display, int x, int y, int w, int h))
#define PlotPixel2x2                          GAME_FN(0x47f84e, void, (int x, int y, int unused, int color))

/* shell screen drawing and flics (a flic player is a screen's embedded object) */
#define DrawImageResource                     GAME_FN(0x47bff0, void, (void *surface, int *image, int x, int y))
#define DrawDimmedRect                        GAME_FN(0x40627a, void, (int x, int y, int w, int h))
#define CopyBufferRect                        GAME_FN(0x47bea0, void, (void *surface, int srcBuf, int dstBuf, int sx, int sy,                                                                        int dx, int dy, int w, int h))
#define UpdateFlicAnimation                   GAME_FN(0x426b21, DWORD, (int *flic, int surface))  /* bit 4 = finished */
#define StopFlicAnimation                     GAME_FN(0x426642, void, (int flic))

#define OpenFlicAnimation                     GAME_FN(0x426313, void, (int flic, const char *name, int speed, int reverse))
#define SetFlicSoundCues                      GAME_FN(0x42670d, void, (int flic, const void *cues))
#define LoadShellPalette                      GAME_FN(0x406150, void, (const char *name))
#define InvalidateShellScreenControls         GAME_FN(0x425f1c, void, (void *screen))  /* every control redraws */
#define DrawShellScreenControls               GAME_FN(0x425e1a, void, (void *screen))
#define ShowPilotPortrait                     GAME_FN(0x4122d8, void, (void *panel))
#define RebuildPilotMenu                      GAME_FN(0x4120fe, void, (void *panel, int arg))
#define AnimatePilotPanel                     GAME_FN(0x4110ad, void, (void *panel))
#define SetHercBuyButtonsState                GAME_FN(0x41733c, void, (void *screen))
#define ActivateMedLabPanel                   GAME_FN(0x40f940, void, (void *panel))
#define LoadPlyAndFindHotspotUnderMouse       GAME_FN(0x4298fa, int,  (const char *region))  /* hotspot index, -1 none */
#define g_mouseButtons      GAME_VAR(0x513a78, DWORD)  /* held mouse buttons, bit 0 = left (IsMouseButtonDown) */

#define GetCompanySummary                     GAME_FN(0x43d9e8, void, (void *campaign, BYTE *summary))   /* 0x30 bytes */
#define GameSprintf                           GAME_FN(0x47e0db, int,  (char *buf, const char *fmt, ...))
#define AssignTextControlString               GAME_FN(0x427e54, void, (void *control, const char *text))   /* text pointer +0x20 */

/* mission briefing text (BuildMissionBriefingText) */
#define SHELL_TEXT          ((StringPool *)0x511ddc)  /* shell string pool */
#define BuildMissionInfo                      GAME_FN(0x465994, void, (int *mission, int *info))   /* 0x5c-byte info */
#define WouldMissionPromote                   GAME_FN(0x44133c, int,  (void *campaign, int *info))
#define GetRegionName                         GAME_FN(0x465c67, char *, (int region))
#define GetWorldName                          GAME_FN(0x465c91, char *, (int region, int world))
#define SetFormatBuffer                       GAME_FN(0x47d400, void, (char *buf, int size))
#define FormatString                          GAME_FN(0x47d420, char *, (const char *fmt, ...))   /* into the format buffer */
#define ClearTextBuffer                       GAME_FN(0x475ff1, void, (void))                     /* 0x4fb944 */
#define AppendToTextBuffer                    GAME_FN(0x476014, void, (const char *text))
#define GameStrlen                            GAME_FN(0x47e42c, size_t, (const char *s))
#define GameAlloc                             GAME_FN(0x47eb98, void *, (size_t n))
#define GameFreeArray                         GAME_FN(0x47e044, void, (void *p))
#define GameMemset                            GAME_FN(0x47dfa0, void *, (void *p, int c, size_t n))
#define GameStrcpy                            GAME_FN(0x47eba5, char *, (char *dst, const char *src))

/* input, main loop */
#define Input_PollButtonState                 GAME_FN(0x427be8, void, (void *input))
#define Input_ClearState                      GAME_FN(0x47ddf0, void, (void))
#define Input_ProcessFrame                    GAME_FN(0x475887, void, (GameApp *app))
#define FrameRateLimiter_WaitAndFlip          GAME_FN(0x4758ac, void, (void *app))  /* GameApp or COMBAT */
#define ProcessWindowsMessages                GAME_FN(0x47a3bd, void, (void))
/* queues a key event as MainWndProc's WM_CHAR does: (scan code, character, 0); a menu command is (0, 0, id) */
#define PushKeyEvent                          GAME_FN(0x47de70, void, (int scan, int ch, int command))
#define ShowFatalErrorDialog                  GAME_FN(0x47d5a0, void, (const char *file, int line, const char *msg))
#define Math_IntegerSqrt                      GAME_FN(0x47f8ea, DWORD, (DWORD n))
#define LFSR_Advance                          GAME_FN(0x47e160, DWORD, (DWORD *state))  /* returns the new state */
#define Vec2_ComputeBearing                   GAME_FN(0x47ef20, int,  (const int *from, const int *to))
/* y0 up to x0, linear to y1 at x1, y1 beyond */
#define Math_LerpClamp                        GAME_FN(0x453c70, int,  (int x0, int y0, int x1, int y1, int x))

/* hex grid (HEX_MAP) */
#define HexCoord_ToScreenOffset               GAME_FN(0x42b1a0, void, (void *map, int *pos, int hex))
#define IndexToHexCoord                       GAME_FN(0x42b290, void, (void *map, int *coord, int hex))
#define Iso_HitTestTile                       GAME_FN(0x42b230, int,  (void *map, const int *coord))   /* -> hex */
#define HexRange_InitStruct                   GAME_FN(0x42caf0, HexRange *, (HexRange *r, void *map, int radius))
#define HexRange_SetCenter                    GAME_FN(0x42cb50, void, (HexRange *r, int hex))
#define HexRange_ForEach                      GAME_FN(0x42cf20, void, (HexRange *r, void *callback))
#define RotateHexOffset                       GAME_FN(0x42b3d0, void, (int *colRow, int facing))
#define GetCellOreValue                       GAME_FN(0x432d60, int,  (HexGrid *grid, int cell))

/* minimap */
#define SetMinimapRect                        GAME_FN(0x42e2d0, void, (MinimapView *map, const int *in))
/* hooked: calling it runs hooks\RenderAllMinimapHexes.c */
#define RenderAllMinimapHexes                 GAME_FN(0x42e760, void, (MinimapView *map))

/* combat */
#define Render_DrawScene                      GAME_FN(0x4554c0, void, (Combat *combat))
#define Render_UpdateCombatHUD                GAME_FN(0x44ad70, void, (Combat *combat))
#define InitDirtyTracker                      GAME_FN(0x47aec0, void, (void *tracker, const RECT *rect))
#define SetViewRect                           GAME_FN(0x42b990, void, (void *view, const int *xywh))
#define ApplyMissionVisibilityLimits          GAME_FN(0x44bba0, void, (Combat *combat))
#define Unit_TickMovement                     GAME_FN(0x457f90, DWORD, (BYTE *mover))
#define Unit_PlayAnimation                    GAME_FN(0x458c90, void, (BYTE *mover, int anim, int loop))  /* only from anim state 1 */
#define Combat_RemoveDeadEntries              GAME_FN(0x45fe90, void, (int arg))
#define Combat_GetEntryByMapIndex             GAME_FN(0x456590, BYTE *, (int hex))   /* unit on a hex or NULL */
#define GetActorById                          GAME_FN(0x456550, BYTE *, (int id))    /* g_units entry id (1-based) */
#define GetPlayerRecord                       GAME_FN(0x450a30, BYTE *, (Combat *combat, int player))
#define GetHercChassisId                      GAME_FN(0x439d02, BYTE, (void *herc))
#define RecalcHercStats                       GAME_FN(0x43aa62, void, (void *herc))
#define InitSprite                            GAME_FN(0x4573a0, void, (BYTE *sprite, int kind, int type, int scale, int flags))
#define SetSpriteState                        GAME_FN(0x4573f0, void, (BYTE *sprite, int state))
/* hooked: calling it runs hooks\UpdateActorCellOccupancy.c */
#define UpdateActorCellOccupancy              GAME_FN(0x4576d0, void, (BYTE *sprite, int actorId))
/* hooked: calling it runs hooks\CreateUnitActorAtCell.c */
#define CreateUnitActorAtCell                 GAME_FN(0x456d80, BYTE *, (int player, void *herc, void *pilot, \
                                                                         const int *colRow, int extra, int spriteType))
#define GetHercPowerLevel                     GAME_FN(0x438602, int,  (void *herc, int *now, int *max))  /* reactor energy left (+0x3d) */
#define TryUnitSpendEnergy                    GAME_FN(0x44e2c0, int,  (Combat *combat, BYTE *unit, int cost))
#define Combat_ProcessPilotCasualty           GAME_FN(0x453d40, void, (Combat *combat, BYTE *unit, const char *name, int msg))
/* StartPlayerTurn (hooks\StartPlayerTurn.c) and what it calls */
#define InflictBiodermWound                   GAME_FN(0x453d40, void, (Combat *combat, BYTE *unit, int amount, int msg))  /* same function */
#define HandlePilotDeath                      GAME_FN(0x453e40, void, (Combat *combat, BYTE *unit, int msg, int arg))
#define RequestEndTurn                        GAME_FN(0x44f670, void, (Combat *combat))
#define StartTurnAlarm                        GAME_FN(0x4546a0, void, (Combat *combat, int on))
#define FindOwnedActorFirst                   GAME_FN(0x456b60, BYTE *, (int player))
#define FindOwnedActorAfter                   GAME_FN(0x456c10, BYTE *, (BYTE *unit, int player))
#define GetFirstActor                         GAME_FN(0x456b20, BYTE *, (void))       /* skips UNIT_REMOVED */
#define GetNextActor                          GAME_FN(0x456bb0, BYTE *, (BYTE *unit))
#define GetHercSlotEffectiveness              GAME_FN(0x43842f, int,  (void *herc, int slot))   /* % */
#define GetBiodermStatusFlags                 GAME_FN(0x436db7, DWORD, (void *pilot))           /* bit 0 = alive */
#define HercTurnUpdate                        GAME_FN(0x43a2d5, void, (void *herc, void *pilot))
#define DistributeShieldStrength              GAME_FN(0x45ba00, void, (void *herc, int facing))
/* HandleShieldPopupInput (hooks\HandleShieldPopupInput.c) and what it calls */
#define ProcessShieldPopupInput               GAME_FN(0x444e61, int,  (void *popup))   /* action + 1, 0 = none */
#define DrawShieldPopup                       GAME_FN(0x444b20, void, (void *popup))
#define VectorAngle                           GAME_FN(0x47ef00, int,  (int *xy))       /* binary angle */
#define QueueActionShieldAim                  GAME_FN(0x472cc3, void, (void *queue, BYTE *unit, int angle, int radius))
#define FindHercAccessoryOfType               GAME_FN(0x43ac9c, int,  (void *herc, int type, int arg))  /* slot or 0 */
#define ApplyNearbyLeadershipBonus            GAME_FN(0x4507d0, void, (Combat *combat, BYTE *unit))
#define ClearCellOverlayMarks                 GAME_FN(0x432870, int,  (void *map))
#define SetupTerrainView                      GAME_FN(0x42b9e0, void, (void *view, const void *camera, int arg))
#define BuildUnitSelectionCycle               GAME_FN(0x4565e0, BYTE *, (int unitId))
#define SelectBattleUnit                      GAME_FN(0x44dd40, void, (Combat *combat, BYTE *unit))
#define UpdatePlayerFogOfWar                  GAME_FN(0x44e940, void, (Combat *combat, int arg))
/* UpdatePlayerFogOfWar (hooks\UpdatePlayerFogOfWar.c) and what it calls */
#define ClearFogVisibility                    GAME_FN(0x4331a0, void, (FogOfWar *fog))
#define RevealAroundCell                      GAME_FN(0x4333a0, DWORD, (FogOfWar *fog, int cell, const Weapon *sensor))  /* != 0: newly seen */
#define SetCellVisibility                     GAME_FN(0x4331e0, int,  (FogOfWar *fog, int cell, int visible))  /* explored + visible; 1 = changed */
#define RedrawBattleFrame                     GAME_FN(0x450b00, void, (Combat *combat))
#define RebuildUnitsMenu                      GAME_FN(0x44ffb0, void, (Combat *combat, int arg))
#define ShowBattlePopup                       GAME_FN(0x44a190, void, (Combat *combat, int popup))
#define RestoreAndFocusMainWindow             GAME_FN(0x477ef3, void, (void))
#define BroadcastTurnTimeLimit                GAME_FN(0x470197, void, (void *net))
#define ShowTurnStartScreen                   GAME_FN(0x449148, void, (Combat *combat))
#define SetMenuStateForScreen                 GAME_FN(0x477798, void, (int state))
#define StartMissionTurnChecks                GAME_FN(0x46350d, void, (void *mission))
/* DestroyActor (hooks\DestroyActor.c) and what it calls */
/* hooked: calling it runs hooks\DestroyActor.c */
#define DestroyActor                          GAME_FN(0x455ac0, void, (BYTE *unit))
#define InvalidateSprite                      GAME_FN(0x458d30, void, (BYTE *sprite))
#define ClearActorCellOccupancy               GAME_FN(0x457650, void, (BYTE *sprite))
#define QueueActionActorRemoved               GAME_FN(0x473421, void, (void *queue, BYTE *unit))
/* FireUnitWeapon (hooks\FireUnitWeapon.c) and what it calls */
#define BuildTargetingInfo                    GAME_FN(0x45a9f0, void, (Combat *combat, Shot *shot, int unitId, int target))
#define EvaluateAllWeapons                    GAME_FN(0x45d6b0, void, (void *evalCtx, Shot *shot, int arg))
#define CheckWeaponCanFire                    GAME_FN(0x45cc60, int,  (void *evalCtx, int slot))   /* 0 = can fire, else reason */
#define PlayVoiceMessage                      GAME_FN(0x46cbc6, void, (int id, int arg))
#define AngleToHexDirection                   GAME_FN(0x42b3a0, int,  (int angle))
#define SetActorFacing                        GAME_FN(0x455f70, void, (BYTE *unit, int dir))
#define GetHercSlotEffectiveStats             GAME_FN(0x43b044, const Weapon *, (void *herc, int slot, void *buf))  /* buf: 0x48 bytes */
#define GetHercSlotItemRecord                 GAME_FN(0x438374, void *, (void *herc, int slot, int arg))
#define InvalidateWeaponsPopup                GAME_FN(0x443d08, void, (void *popup))
#define SetWeaponsPopupTarget                 GAME_FN(0x443d14, void, (void *popup, int state, int a, int b))
#define SetUnitReportTarget                   GAME_FN(0x44869c, void, (void *report, BYTE *unit, int a, int b))
#define BindUnitReportActor                   GAME_FN(0x448511, void, (void *report, BYTE *unit))
#define IsCurrentPlayerLocal                  GAME_FN(0x44eb00, int,  (Combat *combat))
#define QueueActionFireWeapon                 GAME_FN(0x47352a, void, (void *queue, BYTE *unit, int cell, int slot, DWORD seed, DWORD chance))
#define ProjectSpriteToScreen                 GAME_FN(0x4577d0, void, (BYTE *sprite, void *view))
/* FireSelectedUnitWeapons (hooks\FireSelectedUnitWeapons.c) and what it calls */
/* hooked: calling it runs hooks\FireUnitWeapon.c */
#define FireUnitWeapon                        GAME_FN(0x452980, int,  (Combat *combat, BYTE *unit, int target, int slot, int chance))
#define ChooseWeaponToFire                    GAME_FN(0x45d830, int,  (void *evalCtx, Shot *shot, int minScore, int mode))  /* slot or -1 */
#define TryTargetReturnFire                   GAME_FN(0x44f520, int,  (Combat *combat))  /* the selected unit's target fires back */
#define GetWeaponMuzzleScreenPos              GAME_FN(0x4579e0, void, (BYTE *sprite, int *out, int slot, void *chassis, void *view))
#define RecordLastAttacker                    GAME_FN(0x463973, void, (void *mission, BYTE *unit, BYTE *target))
#define BiodermDoCommand                     GAME_FN(0x436138, void, (void *pilot, int cmd, int a, int b, int c))
#define WorldToScreen                         GAME_FN(0x42bf30, void, (void *view, int *out, const int *pos))
#define WorldToHexCell                        GAME_FN(0x42afb0, int,  (void *map, const int *pos))
#define ApproxDistance                        GAME_FN(0x47f87c, int,  (int dx, int dy))
#define PolarToVector                         GAME_FN(0x47ef50, void, (int *out, int dist, int angle))
/* hooked: calling them runs hooks\Combat_SpawnProjectile.c / hooks\Combat_ApplyAreaDamage.c */
#define Combat_SpawnProjectile                GAME_FN(0x45f560, void, (Combat *combat, const int *from, const int *to, const Weapon *weapon,                                                                        int slot, Shot *shot, const int *impact, int noImpactFx))
#define Combat_ApplyAreaDamage                GAME_FN(0x45ca10, void, (Combat *combat, int impactHex, int shooterHex, const Weapon *weapon))
#define Combat_SpawnImpactParticles           GAME_FN(0x460980, void, (const Weapon *weapon, const int *pos, int a, int b))
/* the game passes a 3rd argument the function ignores */
#define Particle_SpawnFromTable               GAME_FN(0x460bc0, void, (const Weapon *weapon, const int *pos, int unused))

/* attack animations, by WeaponFx kind (called by Combat_SpawnProjectile with 8
   arguments; bullet/beam use the first 6). All four are hooked: calling the
   address runs the hooks\ port (the original only if the hook couldn't be
   installed). */
#define Combat_AnimateBullet                  GAME_FN(0x45e430, void, (Combat *combat, int *from, int *to, const Weapon *weapon, \
                                                                       int slot, Shot *shot, const int *impact, int noImpactFx))
#define Combat_AnimateBeam                    GAME_FN(0x45e7d0, void, (Combat *combat, int *from, int *to, const Weapon *weapon, \
                                                                       int slot, Shot *shot, const int *impact, int noImpactFx))
#define Combat_AnimateMissile                 GAME_FN(0x45ea20, void, (Combat *combat, int *from, int *to, const Weapon *weapon, \
                                                                       int slot, Shot *shot, const int *impact, int noImpactFx))
#define Combat_AnimateExplosive               GAME_FN(0x45f010, void, (Combat *combat, int *from, int *to, const Weapon *weapon, \
                                                                       int slot, Shot *shot, const int *impact, int noImpactFx))
#define Particle_AllocWithDepth               GAME_FN(0x45fa20, int *, (int depth, Shot *shot))
#define Particle_SpawnWeaponEffect            GAME_FN(0x45faf0, void *, (int effect, int arg, const BYTE *unit, int slot, int flags))
#define Projectile_AllocSprite                GAME_FN(0x45fcd0, BYTE *, (int sprite, int arg))  /* pool particle: +5 sprite, +0x17 arg x 10 */
#define Projectile_InitSlot                   GAME_FN(0x45ada0, void, (Projectile *p, const void *fx, BYTE *sprite, int *from, int *to, \
                                                                       const Weapon *weapon, const Shot *shot, int index))
#define Projectile_InitTumbleAndTrail         GAME_FN(0x45b0b0, DWORD, (Projectile *p, int a, int b, int c, int d, int e))
/* one frame of flight (+ Projectile_CheckProximityDetonation when proximity != 0);
   returns p->finished, 0 = still flying */
#define Projectile_AdvanceTick                GAME_FN(0x45b740, int,  (Projectile *p, int proximity))
#define Projectile_CheckImpactPending         GAME_FN(0x45b7a0, int,  (const Projectile *p))

/* audio */
#define StartSoundEffect                      GAME_FN(0x46c461, int,  (int sound, int *arg))  /* same function */
#define Audio_PlaySoundEffect                 GAME_FN(0x46c461, void, (int sound, void *arg))
#define Audio_PlaySoundAtRange                GAME_FN(0x45dad0, void, (const int *pos, const WeaponSoundSet *set, int slot, int step, int range))
#define Audio_UpdateSoundBuffers              GAME_FN(0x46cbdb, void, (int arg))
/* sets the help topic id F1 opens (HelpLink.bin, g_nHelpContextId), returns the previous one */
#define SwapHelpContextId                     GAME_FN(0x476512, int,  (int id))

/* campaign, save games, network */
#define Campaign_SetGameMode                  GAME_FN(0x43dcfd, void, (void *campaign, DWORD mode))
#define Campaign_SetSingleMission             GAME_FN(0x43d6e3, void, (void *campaign, int single))
/* = ConsumePromotionPending; hooked: calling it runs hooks\ConsumePromotionPending.c */
#define Campaign_CheckAndConsumeFlag          GAME_FN(0x441399, int,  (void *campaign))
#define Campaign_SetAttackingSide             GAME_FN(0x4413b9, void, (void *campaign, int side))
#define Campaign_GenerateMissionSlots         GAME_FN(0x44052b, void, (void *campaign))
#define SaveGame_LoadFromFile                 GAME_FN(0x478d52, int,  (const char *path, int showStatus))
#define Network_InitMultiplayerSetup          GAME_FN(0x42490e, void, (GameApp *app))

#endif /* GAME_H */
