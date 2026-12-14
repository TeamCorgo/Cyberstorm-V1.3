/*
 * PART_INTERNAL - the internal devices (Herc slots 19-22, one table for all
 * four; TECHTXT 0x321 + id): the game's item table at 0x49e000, 35 rows of
 * 0x47 bytes.
 *
 * Patched in place like PART_COMPUTER (tables\PartComputer.c; see there for
 * why): PartInternal_Load snapshots the game's rows the first time, restores
 * them on every load, then applies the "internal" rows of the shared parts CSV on top
 * (tables\Parts.c: community\originals\parts.csv or community\parts.csv by MOD_Parts). One row per device:
 *
 *     kind,part,id,type,mode,uses,mounts,activateEnergy,energyPerTurn,soundOn,soundOff,stateAfterUse,startOn,
 *       oreEnergyBase,oreEnergyPerOre,oreCapacity,oreYieldPct,ecmHitPct,blastWeapon,blastSize,
 *       gravityCut,gravityMin,teamHitBonus,ampSlot,ampAdd,ampPct,droneEnergyPerHex,droneRange,
 *       mass,price,repairPct,rank,damageTaken,fullAt,failsAt
 *     (one line in the file)
 *
 * +0x23..+0x2f mean something different for each type, so each meaning is
 * its own column (g_fields: types). A row fills only its type's columns and
 * leaves the others blank; a blank cell - in any column - keeps the game's
 * value, and a type's columns are ignored on rows of other types.
 *
 * Fields (Ghidra: ActivateHercAccessory, HercTurnUpdate, RecalcHercStats,
 * FindHercAccessoryOfType and the per-type readers named below):
 *   type           +0x1f  1 ore extractor, 2 nanorepair, 3 ECM, 4 self
 *                         detonator, 5 anti-grav, 7 team bonus, 9 amplifier,
 *                         10 resupply drone
 *   mode           +0x44  0 one-shot (asks first, then is used up), 1 toggle,
 *                         2 drone, 4 always on
 *   uses           +0x13  starting counter (Herc slot +0x15): nanorepair
 *                         repair points, drone trips; ore extractors fill it
 *   mounts         +0x1b  which internal slots take it: fits if this mask
 *                         and the chassis slot's fits mask (slots.csv)
 *                         share a bit (EnumerateHercSlotUpgrades)
 *   by type, +0x23..+0x2f:
 *     1 ore extractor (GetHercRechargeAmount, RechargeHercAccessory): moving
 *       onto ore costs (oreEnergyPerOre x ore + oreEnergyBase) / 100 energy
 *       and stores oreYieldPct % of the ore, up to oreCapacity
 *     3 ECM (CalcHercAccessoryDefense): ecmHitPct = % off enemy hit chance;
 *       several stack with diminishing returns
 *     4 self detonator: blastWeapon = the weapon whose blast it sets off (a
 *       WEAPON_STATS pointer, written as the weapon type here; the game uses
 *       70..74, B1..B5), blastSize = size of the burst effect
 *     5 anti-grav (RecalcHercMass): gravity - gravityCut, not below
 *       gravityMin
 *     7 team bonus: teamHitBonus = hit bonus for the whole side
 *     9 amplifier (ApplyHercAccessoryModifier): the stat of slot ampSlot (2
 *       drive, 7 shield regen, 8 sensor range) becomes
 *       stat x ampPct / 100 + ampAdd
 *     10 drone: activation costs activateEnergy + droneEnergyPerHex x hexes
 *       to the mobile base; out of range beyond droneRange
 *     (nanorepair's +0x23 - 50..80 by tier - has no reader: none in the
 *     code, and read breakpoints on ids 6-9 stayed silent through a damage +
 *     field repair in battle, 2026-09-25. So it has no column.)
 *   activateEnergy +0x33  energy to use it
 *   energyPerTurn  +0x37  energy each turn while it's on (HercTurnUpdate)
 *   soundOn        +0x3b  sound id played on use (0 = none)
 *   soundOff       +0x3f  sound id played when it turns off (0 = none)
 *   stateAfterUse  +0x43  on/off state after use (255 on, 0 off)
 *   startOn        +0x45  state at the start of a battle (RecalcHercStats)
 *   mass, price, repairPct, rank, damageTaken, fullAt, failsAt: the item
 *                         header, as in tables\PartComputer.c
 * Bytes not listed (+0x08, +0x0f..+0x12, +0x46) keep the game's value.
 *
 * A row replaces those fields of that device; a device with no row keeps the
 * game's values, so without the file the table is the game's. The part name
 * (quoted if it holds a comma) is only for people and isn't read, nor is
 * anything after failsAt. Numbers are decimal or 0x hex, separated by ',' or
 * ';'. Blank lines (also all-separator ones), '#' notes and header lines
 * (starting "kind,") are skipped; a bad row is logged and skipped.
 *
 * community.log lists the rows that differ from the game's at startup.
 */
#include "community.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

/* one CSV column: row offset, size in bytes (1 or 4), allowed range and the
   device type it belongs to (0 = every type) */
typedef struct {
    const char *name;
    BYTE        offset, size;
    long        min, max;
    int         type;
} PartField;

#define TYPE_ORE        1
#define TYPE_ECM        3
#define TYPE_DETONATOR  4   /* blastWeapon: stored as a WEAPON_STATS pointer */
#define TYPE_ANTIGRAV   5
#define TYPE_BONUS      7
#define TYPE_AMP        9
#define TYPE_DRONE      10

#define TYPE_OFFSET     0x1f

/* the detonator's blastWeapon column: the row holds WEAPON_STATS + value */
#define IS_BLAST_WEAPON(f)  ((f)->type == TYPE_DETONATOR && (f)->offset == 0x23)

static const PartField g_fields[] = {
    { "type",              TYPE_OFFSET, 4, 0, 255 },       /* first: the others depend on it */
    { "mode",              0x44, 1, 0, 255 },
    { "uses",              0x13, 4, 0, 1000000 },
    { "mounts",            0x1b, 4, LONG_MIN, LONG_MAX },  /* bit mask, written in hex */
    { "activateEnergy",    0x33, 4, 0, 1000000 },
    { "energyPerTurn",     0x37, 4, 0, 1000000 },
    { "soundOn",           0x3b, 4, 0, 100000 },
    { "soundOff",          0x3f, 4, 0, 100000 },
    { "stateAfterUse",     0x43, 1, 0, 255 },
    { "startOn",           0x45, 1, 0, 255 },
    { "oreEnergyBase",     0x23, 4, -1000000, 1000000, TYPE_ORE },
    { "oreEnergyPerOre",   0x27, 4, -1000000, 1000000, TYPE_ORE },
    { "oreCapacity",       0x2b, 4, 0, 1000000, TYPE_ORE },
    { "oreYieldPct",       0x2f, 4, 0, 10000, TYPE_ORE },
    { "ecmHitPct",         0x23, 4, 0, 100, TYPE_ECM },
    { "blastWeapon",       0x23, 4, 0, GAME_WEAPON_TYPES - 1, TYPE_DETONATOR },
    { "blastSize",         0x27, 4, 0, 1000000, TYPE_DETONATOR },
    { "gravityCut",        0x23, 4, -1000000, 1000000, TYPE_ANTIGRAV },
    { "gravityMin",        0x27, 4, 0, 1000000, TYPE_ANTIGRAV },
    { "teamHitBonus",      0x23, 4, -1000, 1000, TYPE_BONUS },
    { "ampSlot",           0x23, 4, 0, 22, TYPE_AMP },
    { "ampAdd",            0x27, 4, -1000000, 1000000, TYPE_AMP },
    { "ampPct",            0x2b, 4, 0, 100000, TYPE_AMP },
    { "droneEnergyPerHex", 0x23, 4, 0, 1000000, TYPE_DRONE },
    { "droneRange",        0x27, 4, 0, 1000, TYPE_DRONE },
    { "mass",              0x17, 4, 0, 1000000 },
    { "price",          0x0b, 4, 0, 100000000 },
    { "repairPct",      0x0a, 1, 0, 255 },
    { "rank",           0x09, 1, 0, 255 },
    { "damageTaken",    0x02, 4, 0, 100000 },
    { "fullAt",         0x06, 1, 0, 255 },
    { "failsAt",        0x07, 1, 0, 255 },
};

static BYTE g_orig[PART_INTERNAL_COUNT][PART_INTERNAL_SIZE];
static BOOL g_haveOrig;

static BYTE *Row(int id)
{
    return PART_INTERNAL + id * PART_INTERNAL_SIZE;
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

/* skip the part name column (plain, or "quoted" with "" escapes) and its
   separator */
static BOOL SkipName(const char **p)
{
    const char *s = *p;

    if (*s == '"') {
        for (s++; *s != '\0' && !(s[0] == '"' && s[1] != '"'); s += s[0] == '"' ? 2 : 1)
            ;
        if (*s++ != '"')
            return FALSE;
    } else {
        while (*s != ',' && *s != ';' && *s != '\0' && *s != '\r' && *s != '\n')
            s++;
    }
    if (*s != ',' && *s != ';')
        return FALSE;
    *p = s + 1;
    return TRUE;
}

/* apply one CSV row "part,id,<g_fields>[,...]" */
static BOOL ApplyRow(const char *line)
{
    long id, type, v[ARRAYSIZE(g_fields)];
    BOOL blank[ARRAYSIZE(g_fields)];
    BYTE *row;
    int i;

    if (!SkipName(&line) || !ReadField(&line, 0, PART_INTERNAL_COUNT - 1, &id, NULL))
        return FALSE;
    for (i = 0; i < (int)ARRAYSIZE(g_fields); i++)
        if (!ReadField(&line, g_fields[i].min, g_fields[i].max, &v[i], &blank[i]))
            return FALSE;
    row = Row(id);
    /* g_fields[0] is the type: the row's new one, or its current one if blank */
    type = blank[0] ? *(const long *)(row + TYPE_OFFSET) : v[0];
    for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
        if (blank[i] || (g_fields[i].type != 0 && g_fields[i].type != type))
            continue;
        if (IS_BLAST_WEAPON(&g_fields[i]))
            v[i] = (long)(UINT_PTR)(WEAPON_STATS + v[i]);
        memcpy(row + g_fields[i].offset, &v[i], g_fields[i].size);
    }
    return TRUE;
}

static long GetField(const BYTE *row, const PartField *f)
{
    long v = f->size == 1 ? row[f->offset] : *(const long *)(row + f->offset);

    if (IS_BLAST_WEAPON(f) && *(const long *)(row + TYPE_OFFSET) == TYPE_DETONATOR)
        v = (long)((const Weapon *)(UINT_PTR)v - WEAPON_STATS);
    return v;
}

/* the column means something for this row (its type's, or every type's) */
static BOOL Applies(const BYTE *row, const PartField *f)
{
    return f->type == 0 || f->type == *(const long *)(row + TYPE_OFFSET);
}

static void LogChanges(void)
{
    int id, i, changed = 0;

    for (id = 0; id < PART_INTERNAL_COUNT; id++) {
        const BYTE *row = Row(id);

        if (memcmp(row, g_orig[id], PART_INTERNAL_SIZE) == 0)
            continue;
        Log("PART_INTERNAL[%d] differs from the game's\r\n", id);
        for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
            long was = GetField(g_orig[id], &g_fields[i]), now = GetField(row, &g_fields[i]);

            if (was != now && (Applies(g_orig[id], &g_fields[i]) || Applies(row, &g_fields[i])))
                Log("  %s: %ld -> %ld\r\n", g_fields[i].name, was, now);
        }
        changed++;
    }
    Log("PART_INTERNAL: %d rows differ from the game's\r\n", changed);
}

void PartInternal_Load(const PartsCsv *csv)
{
    const char *row;
    DWORD old;
    int n = 0, rows = 0;

    if (!VirtualProtect(PART_INTERNAL, sizeof(g_orig), PAGE_READWRITE, &old)) {
        Log("PART_INTERNAL: VirtualProtect failed (%lu) - using the game's internal devices\r\n",
            GetLastError());
        return;
    }
    if (!g_haveOrig) {
        memcpy(g_orig, PART_INTERNAL, sizeof(g_orig));
        g_haveOrig = TRUE;
    }
    memcpy(PART_INTERNAL, g_orig, sizeof(g_orig));

    if (csv != NULL) {
        while (Parts_NextRow(csv, "internal", &n, &row)) {
            if (ApplyRow(row))
                rows++;
            else
                Log("%s line %d: bad internal row, skipped\r\n", csv->name, n);
        }
        Log("%s: %d internal rows applied\r\n", csv->name, rows);
    }
    VirtualProtect(PART_INTERNAL, sizeof(g_orig), old, &old);
    LogChanges();
}
