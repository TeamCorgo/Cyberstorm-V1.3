/*
 * PART_WEAPON - everything about a weapon, one CSV row each: its stats (Herc
 * slots 11-18 item table), names, attack animation and sounds.
 *
 *   stats   the game's item table WEAPON_STATS at 0x49cb38, 76 rows of 0x46
 *           bytes, patched in place like PART_COMPUTER (tables\PartComputer.c;
 *           see there for why): snapshotted the first time, restored on every
 *           load
 *   names   TechTxt.bin entry 651 + id, handed out by hooks\GetPoolString.c
 *   WEAPON_FX, WEAPON_SOUNDS
 *           community.dll's own copies of the game's GAME_WEAPON_FX (PTR_DAT_004a2c58)
 *           and GAME_WEAPON_SOUNDS (DAT_004a32e8), one entry per weapon so
 *           weapons that share one in the game can be changed separately.
 *           Every game function reading those is ported in hooks\ and reads
 *           these instead.
 *
 * Row id = Weapon.type, the index of all of them (70..74 are the self
 * detonators' blasts B1..B5, 75 the EMP). Weapons_Load starts from the
 * game's values, then applies a CSV from community.dll's folder on top, picked by
 * MOD_Weapons: community\originals\weapons.csv (0) or community\weapons.csv (1).
 * One row per weapon:
 *
 *     name,shortName,id,ammo,mounts,damageClass,shotsPerTurn,maxRange,aimRange,aimZeroRange,
 *       falloffStart,falloffEnd,losFull,losMin,skill,conditionFlags,energy,
 *       dmgVsShield,dmgNoShield,dmgThroughShield,shieldOverflowPct,blastRings,missExplodes,
 *       ring0Dmg,ring0Hits,ring1Dmg,ring1Hits,ring2Dmg,ring2Hits,ring3Dmg,ring3Hits,
 *       mass,price,repairPct,rank,damageTaken,fullAt,failsAt,
 *       fxKind,fireAnim,shots,soundEveryShot,launchDelay,speedProfile,arcHeight,
 *       colorRamp,width,travel,jitterMin,jitterMax,duration,segmentLen,
 *       sprite,spriteScale,launchFx,launchFxScale,launchFx2,launchFx2Scale,launchFx2Flags,
 *       trailSprite,trailScale,trailArg,shadowSprite,shadowScale,
 *       fireSound,firePitch,firePitchSpread,fireVolume,fireVolumeSpread,
 *       shieldSound,..,hitSound,..,slot3Sound,..
 *     (one line in the file)
 *
 * Names (TechTxt.bin entry 651 + id holds "name\0shortName\0"):
 *   name           the full name: buy screen, descriptions, component lists
 *                  (at most WEAPON_NAME_MAX characters)
 *   shortName      the short name: the battle screen's weapons and systems
 *                  popups, damage list (at most WEAPON_SHORT_NAME_MAX)
 *   Blank keeps the game's name. The names aren't in WEAPON_STATS:
 *   hooks\GetPoolString.c hands them out in place of the TechTxt text
 *   (Weapons_Name).
 *
 * Fields (Ghidra: ItemWeapon; CheckWeaponCanFire, CalcWeaponHitChance,
 * CalcWeaponRangeFactor, FireUnitWeapon, ApplyAreaEffect,
 * ApplyBlastToCellCallback, ApplyShieldHit, GetHercSlotEffectiveStats).
 * Ranges are in km (the game's distance / 1000):
 *   ammo           +0x13  rounds (Herc slot +0x15, RefillHercSlotStore); 0 =
 *                         no ammo
 *   mounts         +0x1b  which weapon slots take it: fits if this mask and
 *                         the chassis slot's fits mask (slots.csv) share
 *                         a bit
 *   damageClass    +0x1f  row of the armor material tables (ARMOR_MATERIALS)
 *                         and of the world's damage class factors; a class
 *                         whose factor is 0 can't fire ("not a weapon")
 *   shotsPerTurn   +0x20  attacks per turn
 *   maxRange       +0x21  out of range beyond this
 *   aimRange       +0x22  hit chance base 135 up to this range, falling to
 *   aimZeroRange   +0x23    0 at this one
 *   falloffStart   +0x24  damage 100% up to this range, falling to 0% at
 *   falloffEnd     +0x25    falloffEnd (never below 10%)
 *   losFull        +0x26  line of sight % for 100% of the hit chance; 0 =
 *                         indirect fire: needs no line of sight, but the
 *                         target's terrain cover comes off the hit chance
 *   losMin         +0x27  can't fire at or below this line of sight % (-1:
 *                         never blocked)
 *   skill          +0x28  pilot skill used to hit (and trained by firing).
 *                         By the weapons using them: 0 laser, 1 missile,
 *                         2 cannon, 3 plasma/fusion, 4 flux, 5 particle/EMP
 *   conditionFlags +0x2a  what a damaged weapon loses (scaled by its
 *                         condition, GetHercSlotEffectiveStats): 2
 *                         shotsPerTurn, 4 the five ranges, 8 the three dmg
 *                         values (1 scales +0x29, which nothing reads, so it
 *                         has no column). Bits 1-8 also add notes to the
 *                         weapon's description
 *   energy         +0x2b  energy per attack
 *   dmgVsShield    +0x2f  % of a hit taken by the target's facing shield
 *   dmgNoShield    +0x33  % of a hit that reaches the Herc when that
 *                         shield is down
 *   dmgThroughShield +0x37 % of a hit that reaches the Herc past a shield
 *   shieldOverflowPct +0x3b % of the shield damage beyond what the shield
 *                         holds that also reaches the Herc
 *                         (a hit = SHIELD_VS_WEAPON factor x ring damage /
 *                         50 before these; ApplyShieldHit)
 *   blastRings     +0x3c  hexes hit: rings 0..blastRings-1 around the
 *                         impact (1..4; 1 = the target hex only). The AI
 *                         won't fire a weapon with 2+ rings when its own
 *                         units would take more than the enemy
 *   missExplodes   +0x3d  a miss still hits where it lands (always so with
 *                         2+ rings); 0 = a miss flies on past the target
 *   ringNDmg       +0x3e + 2N  damage of each hit in ring N (100 = full)
 *   ringNHits      +0x3f + 2N  hits in ring N; ring 0's hits are the rounds
 *                         of one attack (less than 10 hits: range falloff
 *                         cuts each hit's damage, else the number of hits)
 *   mass, price, repairPct, rank, damageTaken, fullAt, failsAt: the item
 *                         header, as in tables\PartComputer.c
 * Bytes not listed (+0x08, +0x0f..+0x12, +0x29) keep the game's value.
 *
 * Attack animation (WEAPON_FX entry, game.h WeaponFx/MissileFx/ExplosiveFx;
 * Ghidra: PlayBeamWeaponEffect, PlayArcWeaponEffect, PlayGunWeaponEffect,
 * PlayLauncherWeaponEffect, InitProjectile, DrawLightningBolt). fxKind picks
 * the entry's layout: 0 beam (moving bolt, 12 bytes), 1 arc (lightning, 20),
 * 2 shell (unrotated sprite + muzzle flash, 24), 3 missile (sprite faces its
 * flight, 20). A column is read only on rows of the kinds that have it (the
 * bytes differ by kind, g_fx) - leave it blank on the others:
 *   all kinds      fireAnim (shooter animation, 0 none), shots (bursts or
 *                  projectiles per attack, at most 20 for shell/missile),
 *                  soundEveryShot (0: the fire sound once)
 *   shell/missile  launchDelay (stagger between projectiles), speedProfile
 *                  (speed table row 0-11), arcHeight (lob height, 0 flat),
 *                  sprite/spriteScale (projectile sprite, scale x10),
 *                  trailSprite/trailScale/trailArg (puff trail, 0 none),
 *                  shadowSprite/shadowScale (255: from the projectile)
 *   shell          launchFx/launchFxScale, launchFx2/launchFx2Scale/
 *                  launchFx2Flags (muzzle effects on the shooter, scale x16)
 *   beam/arc       colorRamp (BEAM_COLOR_RAMPS index), width (x zoom/16,
 *                  1..5)
 *   beam           travel (frames per burst x FX detail)
 *   arc            jitterMin/jitterMax (bolt jitter), duration (frames per
 *                  burst x FX detail), segmentLen (bolt length per segment)
 * Changing fxKind switches the entry to that kind's layout: fill in all of
 * its columns. Bytes no column covers keep their value.
 *
 * Sounds (WEAPON_SOUNDS set, 4 slots; Ghidra: PlayWeaponSound): per slot
 * <slot>Sound (Audio_PlaySoundEffect id), <slot>Pitch, <slot>PitchSpread,
 * <slot>Volume, <slot>VolumeSpread. Slots: fire (0), shield (1: a hit on a
 * shield), hit (2: a hit on armor, and the blast centre), slot3 (never
 * played). Only fire's Pitch and Volume are read - the other slots' spreads
 * work from them. Which pair is pitch and which volume is inferred from the
 * clamps. A weapon with no sound set in the game (Empty) gets one when a
 * sound cell is filled in, its other cells 0.
 *
 * A row replaces those fields of that weapon; a weapon with no row keeps the
 * game's values, so without the file everything is the game's. A blank cell
 * keeps the game's value too. A name is quoted if it holds a comma or a
 * quote (a quote inside is doubled: """Jihad"" Missile System"). Anything
 * after slot3VolumeSpread isn't read. Numbers are decimal or 0x hex,
 * separated by ',' or ';'. Blank lines (also all-separator ones), '#' notes
 * and header lines (starting "name,") are skipped; a bad row is logged and
 * skipped.
 *
 * community.log lists the stats, animations and sounds that differ from the game's
 * at startup, and each renamed weapon the first time the game asks for its
 * name.
 */
#include "community.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define PART_WEAPON         ((BYTE *)WEAPON_STATS)
#define PART_WEAPON_COUNT   GAME_WEAPON_TYPES
#define PART_WEAPON_SIZE    sizeof(Weapon)

/* one CSV column: row offset, size in bytes (1 or 4) and allowed range; a
   1-byte column with a negative min is a signed byte */
typedef struct {
    const char *name;
    BYTE        offset, size;
    long        min, max;
} PartField;

static const PartField g_fields[] = {
    { "ammo",              0x13, 4, 0, 1000000 },
    { "mounts",            0x1b, 4, LONG_MIN, LONG_MAX },  /* bit mask, written in hex */
    { "damageClass",       0x1f, 1, 0, ARMOR_MATERIAL_COUNT - 1 },
    { "shotsPerTurn",      0x20, 1, 0, 127 },
    { "maxRange",          0x21, 1, 0, 127 },
    { "aimRange",          0x22, 1, 0, 127 },
    { "aimZeroRange",      0x23, 1, 0, 127 },
    { "falloffStart",      0x24, 1, 0, 127 },
    { "falloffEnd",        0x25, 1, 0, 127 },
    { "losFull",           0x26, 1, 0, 127 },
    { "losMin",            0x27, 1, -1, 127 },
    { "skill",             0x28, 1, 0, 127 },
    { "conditionFlags",    0x2a, 1, 0, 255 },
    { "energy",            0x2b, 4, 0, 1000000 },
    { "dmgVsShield",       0x2f, 4, 0, 100000 },
    { "dmgNoShield",       0x33, 4, 0, 100000 },
    { "dmgThroughShield",  0x37, 4, 0, 100000 },
    { "shieldOverflowPct", 0x3b, 1, 0, 127 },
    { "blastRings",        0x3c, 1, 0, 4 },                /* ApplyAreaEffect: 1..4, 0 only on Empty */
    { "missExplodes",      0x3d, 1, 0, 255 },
    { "ring0Dmg",          0x3e, 1, -128, 127 },
    { "ring0Hits",         0x3f, 1, -128, 127 },
    { "ring1Dmg",          0x40, 1, -128, 127 },
    { "ring1Hits",         0x41, 1, -128, 127 },
    { "ring2Dmg",          0x42, 1, -128, 127 },
    { "ring2Hits",         0x43, 1, -128, 127 },
    { "ring3Dmg",          0x44, 1, -128, 127 },
    { "ring3Hits",         0x45, 1, -128, 127 },
    { "mass",              0x17, 4, 0, 1000000 },
    { "price",             0x0b, 4, 0, 100000000 },
    { "repairPct",         0x0a, 1, 0, 255 },
    { "rank",              0x09, 1, 0, 255 },
    { "damageTaken",       0x02, 4, 0, 100000 },
    { "fullAt",            0x06, 1, 0, 255 },
    { "failsAt",           0x07, 1, 0, 255 },
};

/* an attack animation column: its byte in the entry for each kind (0 = the
   kind hasn't got it) and size (1, or 4 little-endian) */
typedef struct {
    const char *name;
    BYTE        offset[WEAPON_FX_KINDS];   /* beam, arc, shell, missile */
    BYTE        size;
} FxField;

/* after fxKind (entry byte 0) */
static const FxField g_fx[] = {
    { "fireAnim",       { 0x01, 0x01, 0x01, 0x01 }, 1 },
    { "shots",          { 0x02, 0x02, 0x02, 0x02 }, 1 },
    { "soundEveryShot", { 0x04, 0x04, 0x04, 0x04 }, 1 },
    { "launchDelay",    { 0,    0,    0x03, 0x03 }, 1 },
    { "speedProfile",   { 0,    0,    0x06, 0x06 }, 1 },
    { "arcHeight",      { 0,    0,    0x08, 0x08 }, 1 },
    { "colorRamp",      { 0x09, 0x09, 0,    0    }, 1 },
    { "width",          { 0x0a, 0x0a, 0,    0    }, 1 },
    { "travel",         { 0x0b, 0,    0,    0    }, 1 },
    { "jitterMin",      { 0,    0x0b, 0,    0    }, 1 },
    { "jitterMax",      { 0,    0x0c, 0,    0    }, 1 },
    { "duration",       { 0,    0x0d, 0,    0    }, 1 },
    { "segmentLen",     { 0,    0x0e, 0,    0    }, 4 },
    { "sprite",         { 0,    0,    0x09, 0x0a }, 1 },
    { "spriteScale",    { 0,    0,    0x0a, 0x0b }, 1 },
    { "launchFx",       { 0,    0,    0x0b, 0    }, 1 },
    { "launchFxScale",  { 0,    0,    0x0c, 0    }, 1 },
    { "launchFx2",      { 0,    0,    0x0d, 0    }, 1 },
    { "launchFx2Scale", { 0,    0,    0x0e, 0    }, 1 },
    { "launchFx2Flags", { 0,    0,    0x0f, 0    }, 1 },
    { "trailSprite",    { 0,    0,    0x10, 0x0c }, 1 },
    { "trailScale",     { 0,    0,    0x11, 0x0d }, 1 },
    { "trailArg",       { 0,    0,    0x12, 0x0e }, 1 },
    { "shadowSprite",   { 0,    0,    0x13, 0x0f }, 1 },
    { "shadowScale",    { 0,    0,    0x14, 0x10 }, 1 },
};

/* bytes of an entry by kind */
static const int g_fxKindSize[WEAPON_FX_KINDS] = { 0x0c, 0x14, 0x18, 0x14 };

/* sound columns: per slot the id, then params[0..3] */
#define SOUND_SLOTS     4
#define SOUND_COLUMNS   (SOUND_SLOTS * 5)

static BYTE g_orig[PART_WEAPON_COUNT][PART_WEAPON_SIZE];
static BOOL g_haveOrig;

/* [type][0] name, [type][1] shortName; "" = the game's */
static char g_names[PART_WEAPON_COUNT][2][WEAPON_NAME_MAX + 1];

/* one entry / set per weapon type, so a row changes that weapon only */
static BYTE g_fxEntries[WEAPON_TYPES][WEAPON_FX_MAX];
static WeaponSoundSet g_soundSets[WEAPON_TYPES];

const WeaponFx *g_weaponFx[WEAPON_TYPES];
const WeaponSoundSet *g_weaponSounds[WEAPON_TYPES];

static BYTE *Row(int id)
{
    return PART_WEAPON + id * PART_WEAPON_SIZE;
}

/* read the decimal or 0x hex number (min..max) at *p and the separator after
   it (or the end of the line), advancing *p past them. A blank cell sets
   *blank (if blank isn't NULL) instead. */
static BOOL ReadField(const char **p, long min, long max, long *value, BOOL *blank)
{
    const char *s = *p;
    char *end;
    int neg = 0;

    while (*s == ' ' || *s == '\t')
        s++;
    if (blank != NULL) {
        *blank = *s == ',' || *s == ';' || *s == '\0' || *s == '\r' || *s == '\n';
        if (*blank) {
            *p = s + (*s == ',' || *s == ';');
            return TRUE;
        }
    }
    if (*s == '-') {
        neg = 1;
        s++;
    }
    /* hex is read unsigned, so a mask like 0xf0000000 keeps its bits */
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        *value = (long)strtoul(s, &end, 16);
    else
        *value = strtol(s, &end, 10);
    if (end == s)
        return FALSE;
    if (neg)
        *value = -*value;
    if (*value < min || *value > max)
        return FALSE;
    while (*end == ' ' || *end == '\t')
        end++;
    if (*end == ',' || *end == ';')
        end++;
    else if (*end != '\0' && *end != '\r' && *end != '\n')
        return FALSE;
    *p = end;
    return TRUE;
}

/* read a name column (plain, or "quoted" with "" escapes; at most max
   characters, blank = "") into buf, advancing *p past it and its separator */
static BOOL ReadName(const char **p, char *buf, int max)
{
    const char *s = *p;
    int n = 0;

    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == '"') {
        for (s++; *s != '\0' && !(s[0] == '"' && s[1] != '"'); s += s[0] == '"' ? 2 : 1) {
            if (n == max)
                return FALSE;
            buf[n++] = *s;
        }
        if (*s++ != '"')
            return FALSE;
        while (*s == ' ' || *s == '\t')
            s++;
    } else {
        for (; *s != ',' && *s != ';' && *s != '\0' && *s != '\r' && *s != '\n'; s++) {
            if (n == max)
                return FALSE;
            buf[n++] = *s;
        }
        while (n > 0 && (buf[n - 1] == ' ' || buf[n - 1] == '\t'))
            n--;
    }
    buf[n] = '\0';
    if (*s != ',' && *s != ';')
        return FALSE;
    *p = s + 1;
    return TRUE;
}

/* set weapon `type`'s attack animation from its row's cells (kind blank =
   keep the entry's; an entry the game hasn't got stays without one) */
static void ApplyFx(int type, long kind, BOOL kindBlank, const long *v, const BOOL *blank)
{
    BYTE *e = g_fxEntries[type];
    int i;

    if (kindBlank) {
        if (g_weaponFx[type] == NULL)
            return;
        kind = e[0];
        if (kind >= WEAPON_FX_KINDS)
            return;
    } else {
        if (g_weaponFx[type] == NULL)
            memset(e, 0, WEAPON_FX_MAX);
        e[0] = (BYTE)kind;
        g_weaponFx[type] = (const WeaponFx *)e;
    }
    for (i = 0; i < (int)ARRAYSIZE(g_fx); i++)
        if (!blank[i] && g_fx[i].offset[kind] != 0)
            memcpy(e + g_fx[i].offset[kind], &v[i], g_fx[i].size);
}

/* set weapon `type`'s sounds from its row's cells */
static void ApplySounds(int type, const long *v, const BOOL *blank)
{
    WeaponSoundSet *set = &g_soundSets[type];
    int i;

    for (i = 0; i < SOUND_COLUMNS; i++)
        if (!blank[i])
            break;
    if (i == SOUND_COLUMNS)
        return;
    if (g_weaponSounds[type] == NULL) {
        memset(set, 0, sizeof(*set));
        g_weaponSounds[type] = set;
    }
    for (i = 0; i < SOUND_COLUMNS; i++) {
        if (blank[i])
            continue;
        if (i % 5 == 0)
            set->slot[i / 5].sound = (short)v[i];
        else
            set->slot[i / 5].params[i % 5 - 1] = (BYTE)v[i];
    }
}

/* apply one CSV row "name,shortName,id,<g_fields>,fxKind,<g_fx>,<sounds>[,...]" */
static BOOL ApplyRow(const char *line)
{
    char name[WEAPON_NAME_MAX + 1], shortName[WEAPON_SHORT_NAME_MAX + 1];
    long id, v[ARRAYSIZE(g_fields)], kind, fx[ARRAYSIZE(g_fx)], snd[SOUND_COLUMNS];
    BOOL blank[ARRAYSIZE(g_fields)], kindBlank, fxBlank[ARRAYSIZE(g_fx)], sndBlank[SOUND_COLUMNS];
    BYTE *row;
    int i;

    if (!ReadName(&line, name, WEAPON_NAME_MAX) ||
        !ReadName(&line, shortName, WEAPON_SHORT_NAME_MAX) ||
        !ReadField(&line, 0, PART_WEAPON_COUNT - 1, &id, NULL))
        return FALSE;
    for (i = 0; i < (int)ARRAYSIZE(g_fields); i++)
        if (!ReadField(&line, g_fields[i].min, g_fields[i].max, &v[i], &blank[i]))
            return FALSE;
    if (!ReadField(&line, 0, WEAPON_FX_KINDS - 1, &kind, &kindBlank))
        return FALSE;
    for (i = 0; i < (int)ARRAYSIZE(g_fx); i++)
        if (!ReadField(&line, 0, g_fx[i].size == 1 ? 255 : LONG_MAX, &fx[i], &fxBlank[i]))
            return FALSE;
    for (i = 0; i < SOUND_COLUMNS; i++)
        if (!ReadField(&line, 0, i % 5 == 0 ? 0x7fff : 255, &snd[i], &sndBlank[i]))
            return FALSE;

    row = Row(id);
    for (i = 0; i < (int)ARRAYSIZE(g_fields); i++)
        if (!blank[i])
            memcpy(row + g_fields[i].offset, &v[i], g_fields[i].size);
    strcpy_s(g_names[id][0], sizeof(g_names[id][0]), name);
    strcpy_s(g_names[id][1], sizeof(g_names[id][1]), shortName);
    ApplyFx(id, kind, kindBlank, fx, fxBlank);
    ApplySounds(id, snd, sndBlank);
    return TRUE;
}

const char *Weapons_Name(int type, int part)
{
    if (type < 0 || type >= PART_WEAPON_COUNT || g_names[type][part != 0][0] == '\0')
        return NULL;
    return g_names[type][part != 0];
}

static long GetField(const BYTE *row, const PartField *f)
{
    if (f->size == 4)
        return *(const long *)(row + f->offset);
    return f->min < 0 ? (signed char)row[f->offset] : row[f->offset];
}

static void LogChanges(void)
{
    int id, i, changed = 0;

    for (id = 0; id < PART_WEAPON_COUNT; id++) {
        const BYTE *row = Row(id);

        if (memcmp(row, g_orig[id], PART_WEAPON_SIZE) == 0)
            continue;
        Log("PART_WEAPON[%d] differs from the game's\r\n", id);
        for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
            long was = GetField(g_orig[id], &g_fields[i]), now = GetField(row, &g_fields[i]);

            if (was != now)
                Log("  %s: %ld -> %ld\r\n", g_fields[i].name, was, now);
        }
        changed++;
    }
    Log("PART_WEAPON: %d rows differ from the game's\r\n", changed);
}

/* bytes of an attack animation entry (its kind's size) */
static int FxSize(const void *fx)
{
    BYTE kind = *(const BYTE *)fx;

    return kind < WEAPON_FX_KINDS ? g_fxKindSize[kind] : WEAPON_FX_MAX;
}

/* an entry's bytes as hex, or "none" for a NULL entry */
static void FormatFx(char *buf, size_t size, const void *fx)
{
    const BYTE *b = fx;
    int i, n;

    if (fx == NULL) {
        strcpy_s(buf, size, "none");
        return;
    }
    n = FxSize(fx);
    for (i = 0; i < n; i++)
        _snprintf_s(buf + i * 3, size - i * 3, _TRUNCATE, "%02x ", b[i]);
    buf[n * 3 - 1] = '\0';
}

static void LogFxChanges(void)
{
    char was[WEAPON_FX_MAX * 3 + 1], now[WEAPON_FX_MAX * 3 + 1];
    int i, changed = 0;

    for (i = 0; i < WEAPON_TYPES; i++) {
        const WeaponFx *game = i < GAME_WEAPON_TYPES ? GAME_WEAPON_FX[i] : NULL;
        const WeaponFx *ours = g_weaponFx[i];

        if (game == NULL && ours == NULL)
            continue;
        if (game != NULL && ours != NULL && FxSize(game) == FxSize(ours) &&
            memcmp(game, ours, FxSize(ours)) == 0)
            continue;
        FormatFx(was, sizeof(was), game);
        FormatFx(now, sizeof(now), ours);
        Log("WEAPON_FX[%d] differs from the game's\r\n  %s\r\n  -> %s\r\n", i, was, now);
        changed++;
    }
    Log("WEAPON_FX: %d entries differ from the game's\r\n", changed);
}

/* one sound slot as "id {params} pad", or "none" for a NULL set */
static void FormatSound(char *buf, size_t size, const WeaponSoundSet *set, int slot)
{
    const WeaponSound *s;

    if (set == NULL) {
        strcpy_s(buf, size, "none");
        return;
    }
    s = &set->slot[slot];
    _snprintf_s(buf, size, _TRUNCATE, "0x%03x {%d,%d,%d,%d} %d", s->sound,
                s->params[0], s->params[1], s->params[2], s->params[3], s->_pad);
}

static void LogSoundChanges(void)
{
    char was[48], now[48];
    int i, slot, changed = 0;

    for (i = 0; i < WEAPON_TYPES; i++) {
        const WeaponSoundSet *game = i < GAME_WEAPON_TYPES ? GAME_WEAPON_SOUNDS[i] : NULL;
        const WeaponSoundSet *ours = g_weaponSounds[i];

        if (game == NULL && ours == NULL)
            continue;
        if (game != NULL && ours != NULL && memcmp(game, ours, sizeof(*ours)) == 0)
            continue;
        Log("WEAPON_SOUNDS[%d] differs from the game's\r\n", i);
        for (slot = 0; slot < SOUND_SLOTS; slot++) {
            if (game != NULL && ours != NULL &&
                memcmp(&game->slot[slot], &ours->slot[slot], sizeof(WeaponSound)) == 0)
                continue;
            FormatSound(was, sizeof(was), game, slot);
            FormatSound(now, sizeof(now), ours, slot);
            Log("  slot %d: %s -> %s\r\n", slot, was, now);
        }
        changed++;
    }
    Log("WEAPON_SOUNDS: %d entries differ from the game's\r\n", changed);
}

/* WEAPON_FX and WEAPON_SOUNDS = copies of the game's tables (types 0..75;
   the rest NULL) */
static void CopyGameFxAndSounds(void)
{
    int i;

    memset(g_fxEntries, 0, sizeof(g_fxEntries));
    for (i = 0; i < WEAPON_TYPES; i++) {
        const WeaponFx *fx = i < GAME_WEAPON_TYPES ? GAME_WEAPON_FX[i] : NULL;
        const WeaponSoundSet *set = i < GAME_WEAPON_TYPES ? GAME_WEAPON_SOUNDS[i] : NULL;

        if (fx != NULL)
            memcpy(g_fxEntries[i], fx, FxSize(fx));
        g_weaponFx[i] = fx != NULL ? (const WeaponFx *)g_fxEntries[i] : NULL;
        if (set != NULL)
            g_soundSets[i] = *set;
        g_weaponSounds[i] = set != NULL ? &g_soundSets[i] : NULL;
    }
}

void Weapons_Load(HMODULE self)
{
    /* relative to community.dll's folder */
    const char *csv = MOD_Weapons ? "community\\weapons.csv" : "community\\originals\\weapons.csv";
    char path[MAX_PATH], line[1024];
    FILE *f = NULL;
    DWORD old;
    int n = 0, rows = 0;

    CopyGameFxAndSounds();
    if (!VirtualProtect(PART_WEAPON, sizeof(g_orig), PAGE_READWRITE, &old)) {
        Log("PART_WEAPON: VirtualProtect failed (%lu) - using the game's weapons\r\n",
            GetLastError());
        return;
    }
    if (!g_haveOrig) {
        memcpy(g_orig, PART_WEAPON, sizeof(g_orig));
        g_haveOrig = TRUE;
    }
    memcpy(PART_WEAPON, g_orig, sizeof(g_orig));
    memset(g_names, 0, sizeof(g_names));
    GetPoolString_Reset();

    if (!SiblingPath(self, csv, path) || fopen_s(&f, path, "r") != 0) {
        Log("%s not found - using the game's weapons\r\n", csv);
    } else {
        while (fgets(line, sizeof(line), f) != NULL) {
            n++;
            /* ',' / ';' first = an empty row as spreadsheets save it */
            if (line[0] == '#' || line[0] == '\r' || line[0] == '\n' ||
                line[0] == ',' || line[0] == ';' || _strnicmp(line, "name,", 5) == 0)
                continue;
            if (ApplyRow(line))
                rows++;
            else
                Log("%s line %d: bad row, skipped\r\n", csv, n);
        }
        fclose(f);
        Log("%s: %d rows applied\r\n", csv, rows);
    }
    VirtualProtect(PART_WEAPON, sizeof(g_orig), old, &old);
    LogChanges();
    LogFxChanges();
    LogSoundChanges();
}

