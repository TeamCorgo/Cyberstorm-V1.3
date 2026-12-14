/*
 * PART_ARMOR - the armors (Herc slot 1, TECHTXT 0xc9 + id): the game's item
 * table at 0x49ac64, 32 rows of 0x4b bytes.
 *
 * Patched in place like PART_COMPUTER (tables\PartComputer.c; see there for
 * why): PartArmor_Load snapshots the game's rows the first time, restores
 * them on every load, then applies the "armor" rows of the shared parts CSV on top
 * (tables\Parts.c: community\originals\parts.csv or community\parts.csv by MOD_Parts).
 * One row per armor:
 *
 *     kind,part,id,material,front,frontSideA,rearSideA,rear,rearSideB,frontSideB,reducePct,reducePctBroken,reduceFlat,reduceFlatBroken,mass,price,repairPct,rank,damageTaken,fullAt,failsAt,weaponFactor
 *     armor,Standard 5cm,1,0,100,100,100,100,100,100,6,1,0,0,100,200,10,0,0,100,0,all 50 (x1)
 *
 * Fields (Ghidra: the per-hex damage callback at 0x45c220, for the damage
 * that gets past the shield, on the part PickHitLocationByAngle chose):
 *   reduceFlat       +0x43  flat damage taken off each hit, from reduceFlat
 *   reduceFlatBroken +0x47    with the hit part at full condition to this at
 *                             condition 0 (linear); applied first
 *   reducePct        +0x3b  then % taken off, the same way (full .. 0)
 *   reducePctBroken  +0x3f
 *   front .. frontSideB +0x23..+0x37  damage % by the hex direction the hit
 *                      comes from relative to the Herc's facing (0 = front,
 *                      3 = rear; A/B are the two sides - which is left isn't
 *                      checked). 100 = normal; Assault armors use 60/80/150
 *   material    +0x1f  which of the 8 material tables (ARMOR_MATERIALS,
 *                      0x49ab64, 8 x 8 ints) gives a damage % per weapon
 *                      damage class (Weapon +0x1f): stored as a pointer,
 *                      written as 0..7 here
 *   mass, price, repairPct, rank, damageTaken, fullAt, failsAt: the item
 *                      header, as in tables\PartComputer.c
 * weaponFactor is the table +0x1b points at - SHIELD_VS_WEAPON, shared with
 * the shields (tables\PartShield.c), 50 = x1 for every weapon. It comes after
 * failsAt, so it's for information only and never read.
 * Bytes not listed (+0x08, +0x0f..+0x16, +0x1b) keep the game's value.
 *
 * A row replaces those fields of that armor; an armor with no row keeps the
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

/* one CSV column: row offset, size in bytes (1 or 4) and allowed range */
typedef struct {
    const char *name;
    BYTE        offset, size;
    long        min, max;
    BOOL        material;   /* stored as ARMOR_MATERIALS + value * 0x20 */
} PartField;

static const PartField g_fields[] = {
    { "material",         0x1f, 4, 0, ARMOR_MATERIAL_COUNT - 1, TRUE },
    { "front",            0x23, 4, 0, 10000 },
    { "frontSideA",       0x27, 4, 0, 10000 },
    { "rearSideA",        0x2b, 4, 0, 10000 },
    { "rear",             0x2f, 4, 0, 10000 },
    { "rearSideB",        0x33, 4, 0, 10000 },
    { "frontSideB",       0x37, 4, 0, 10000 },
    { "reducePct",        0x3b, 4, -1000, 100 },
    { "reducePctBroken",  0x3f, 4, -1000, 100 },
    { "reduceFlat",       0x43, 4, -100000, 100000 },
    { "reduceFlatBroken", 0x47, 4, -100000, 100000 },
    { "mass",             0x17, 4, 0, 1000000 },
    { "price",            0x0b, 4, 0, 100000000 },
    { "repairPct",        0x0a, 1, 0, 255 },
    { "rank",             0x09, 1, 0, 255 },
    { "damageTaken",      0x02, 4, 0, 100000 },
    { "fullAt",           0x06, 1, 0, 255 },
    { "failsAt",          0x07, 1, 0, 255 },
};

static BYTE g_orig[PART_ARMOR_COUNT][PART_ARMOR_SIZE];
static BOOL g_haveOrig;

static BYTE *Row(int id)
{
    return PART_ARMOR + id * PART_ARMOR_SIZE;
}

/* read the decimal or 0x hex number (min..max) at *p and the separator after
   it (or the end of the line), advancing *p past them */
static BOOL ReadField(const char **p, long min, long max, long *value)
{
    const char *s = *p;
    char *end;
    int neg = 0;

    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == '-') {
        neg = 1;
        s++;
    }
    *value = strtol(s, &end, s[0] == '0' && (s[1] == 'x' || s[1] == 'X') ? 16 : 10);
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
    long id, v[ARRAYSIZE(g_fields)];
    BYTE *row;
    int i;

    if (!SkipName(&line) || !ReadField(&line, 0, PART_ARMOR_COUNT - 1, &id))
        return FALSE;
    for (i = 0; i < (int)ARRAYSIZE(g_fields); i++)
        if (!ReadField(&line, g_fields[i].min, g_fields[i].max, &v[i]))
            return FALSE;
    row = Row(id);
    for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
        if (g_fields[i].material)
            v[i] = (long)(UINT_PTR)(ARMOR_MATERIALS + v[i] * ARMOR_MATERIAL_SIZE);
        memcpy(row + g_fields[i].offset, &v[i], g_fields[i].size);
    }
    return TRUE;
}

static long GetField(const BYTE *row, const PartField *f)
{
    long v = f->size == 1 ? row[f->offset] : *(const long *)(row + f->offset);

    return f->material ? (long)((v - (long)(UINT_PTR)ARMOR_MATERIALS) / ARMOR_MATERIAL_SIZE) : v;
}

static void LogChanges(void)
{
    int id, i, changed = 0;

    for (id = 0; id < PART_ARMOR_COUNT; id++) {
        const BYTE *row = Row(id);

        if (memcmp(row, g_orig[id], PART_ARMOR_SIZE) == 0)
            continue;
        Log("PART_ARMOR[%d] differs from the game's\r\n", id);
        for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
            long was = GetField(g_orig[id], &g_fields[i]), now = GetField(row, &g_fields[i]);

            if (was != now)
                Log("  %s: %ld -> %ld\r\n", g_fields[i].name, was, now);
        }
        changed++;
    }
    Log("PART_ARMOR: %d rows differ from the game's\r\n", changed);
}

void PartArmor_Load(const PartsCsv *csv)
{
    const char *row;
    DWORD old;
    int n = 0, rows = 0;

    if (!VirtualProtect(PART_ARMOR, sizeof(g_orig), PAGE_READWRITE, &old)) {
        Log("PART_ARMOR: VirtualProtect failed (%lu) - using the game's armors\r\n",
            GetLastError());
        return;
    }
    if (!g_haveOrig) {
        memcpy(g_orig, PART_ARMOR, sizeof(g_orig));
        g_haveOrig = TRUE;
    }
    memcpy(PART_ARMOR, g_orig, sizeof(g_orig));

    if (csv != NULL) {
        while (Parts_NextRow(csv, "armor", &n, &row)) {
            if (ApplyRow(row))
                rows++;
            else
                Log("%s line %d: bad armor row, skipped\r\n", csv->name, n);
        }
        Log("%s: %d armor rows applied\r\n", csv->name, rows);
    }
    VirtualProtect(PART_ARMOR, sizeof(g_orig), old, &old);
    LogChanges();
}
