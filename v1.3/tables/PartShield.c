/*
 * PART_SHIELD - the shields (Herc slot 7, TECHTXT 0x1c3 + id): the game's
 * item table at 0x49c100, 16 rows of 0x37 bytes.
 *
 * Patched in place like PART_COMPUTER (tables\PartComputer.c; see there for
 * why): PartShield_Load snapshots the game's rows the first time, restores
 * them on every load, then applies the "shield" rows of the shared parts CSV on top
 * (tables\Parts.c: community\originals\parts.csv or community\parts.csv by MOD_Parts).
 * One row per shield:
 *
 *     kind,part,id,maxShield,regen,powerDrain,mass,price,repairPct,rank,damageTaken,fullAt,failsAt,weaponFactor
 *     shield,Shield 300,1,300,15,1,100,100,100,0,1000,100,0,all 50 (x1),all 50 (x1)
 *
 * Fields (Ghidra):
 *   maxShield   +0x1f  shield points when full (RecalcHercStats, x the part's
 *                      condition; HercTurnUpdate caps regen at it), spread over
 *                      the 6 facings by DistributeShieldStrength
 *   regen       +0x23  shield points restored per turn (HercTurnUpdate; changed
 *                      by an accessory of type 7)
 *   powerDrain  +0x27  energy per turn (CalcHercSystemsPowerDrain; scaled by
 *                      the part's condition)
 *   mass, price, repairPct, rank, damageTaken, fullAt, failsAt: the item
 *                      header, as in tables\PartComputer.c
 * Bytes not listed keep the game's value: +0x08, +0x0f..+0x16, +0x1b and
 * +0x2b/+0x2f/+0x33 (80, 20, 5 in every row; no reader found).
 *
 * +0x1b points at SHIELD_VS_WEAPON (0x49aae4, the same table for every
 * shield): a signed byte per weapon type. CalcShieldAbsorption and
 * ApplyShieldHit scale a hit on a Herc to damage x it / 50 before splitting
 * it between the shield and what passes through. The game has 50 (x1) for
 * every weapon, so the mechanic does nothing. The CSV shows it as the last
 * column, weaponFactor, for information only - it comes after failsAt, so
 * it's never read.
 *
 * A row replaces those fields of that shield; a shield with no row keeps the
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
} PartField;

static const PartField g_fields[] = {
    { "maxShield",   0x1f, 4, 0, 1000000 },
    { "regen",       0x23, 4, 0, 1000000 },
    { "powerDrain",  0x27, 4, 0, 1000000 },
    { "mass",        0x17, 4, 0, 1000000 },
    { "price",       0x0b, 4, 0, 100000000 },
    { "repairPct",   0x0a, 1, 0, 255 },
    { "rank",        0x09, 1, 0, 255 },
    { "damageTaken", 0x02, 4, 0, 100000 },
    { "fullAt",      0x06, 1, 0, 255 },
    { "failsAt",     0x07, 1, 0, 255 },
};

static BYTE g_orig[PART_SHIELD_COUNT][PART_SHIELD_SIZE];
static BOOL g_haveOrig;

static BYTE *Row(int id)
{
    return PART_SHIELD + id * PART_SHIELD_SIZE;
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

    if (!SkipName(&line) || !ReadField(&line, 0, PART_SHIELD_COUNT - 1, &id))
        return FALSE;
    for (i = 0; i < (int)ARRAYSIZE(g_fields); i++)
        if (!ReadField(&line, g_fields[i].min, g_fields[i].max, &v[i]))
            return FALSE;
    row = Row(id);
    for (i = 0; i < (int)ARRAYSIZE(g_fields); i++)
        memcpy(row + g_fields[i].offset, &v[i], g_fields[i].size);
    return TRUE;
}

static long GetField(const BYTE *row, const PartField *f)
{
    return f->size == 1 ? row[f->offset] : *(const long *)(row + f->offset);
}

static void LogChanges(void)
{
    int id, i, changed = 0;

    for (id = 0; id < PART_SHIELD_COUNT; id++) {
        const BYTE *row = Row(id);

        if (memcmp(row, g_orig[id], PART_SHIELD_SIZE) == 0)
            continue;
        Log("PART_SHIELD[%d] differs from the game's\r\n", id);
        for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
            long was = GetField(g_orig[id], &g_fields[i]), now = GetField(row, &g_fields[i]);

            if (was != now)
                Log("  %s: %ld -> %ld\r\n", g_fields[i].name, was, now);
        }
        changed++;
    }
    Log("PART_SHIELD: %d rows differ from the game's\r\n", changed);}

void PartShield_Load(const PartsCsv *csv)
{
    const char *row;
    DWORD old;
    int n = 0, rows = 0;

    if (!VirtualProtect(PART_SHIELD, sizeof(g_orig), PAGE_READWRITE, &old)) {
        Log("PART_SHIELD: VirtualProtect failed (%lu) - using the game's shields\r\n",
            GetLastError());
        return;
    }
    if (!g_haveOrig) {
        memcpy(g_orig, PART_SHIELD, sizeof(g_orig));
        g_haveOrig = TRUE;
    }
    memcpy(PART_SHIELD, g_orig, sizeof(g_orig));

    if (csv != NULL) {
        while (Parts_NextRow(csv, "shield", &n, &row)) {
            if (ApplyRow(row))
                rows++;
            else
                Log("%s line %d: bad shield row, skipped\r\n", csv->name, n);
        }
        Log("%s: %d shield rows applied\r\n", csv->name, rows);
    }
    VirtualProtect(PART_SHIELD, sizeof(g_orig), old, &old);
    LogChanges();
}
