/*
 * PART_COMPUTER - the targeting computers (Herc slot 9, TECHTXT 0x227 + id):
 * the game's item table at 0x49c730, 12 rows of 0x27 bytes.
 *
 * Unlike WEAPON_SOUNDS this table isn't replaced but patched in place: about
 * 90 call sites read item rows through the generic slot table (0x493d94:
 * GetHercSlotItemRecord, GetHercSlotEffectiveStats, RecalcHercMass, the shop
 * and repair code, ...), so every reader sees the change without being
 * ported. PartComputer_Load snapshots the game's rows the first time, restores
 * them on every load, then applies the "computer" rows of the shared parts CSV on top
 * (tables\Parts.c: community\originals\parts.csv or community\parts.csv by MOD_Parts). One row per computer:
 *
 *     kind,part,id,hitBonus,rangeBonus,powerDrain,mass,price,repairPct,rank,damageTaken,fullAt,failsAt
 *     computer,Lock-On 100,1,5,5,1,50,100,90,0,1000,100,0
 *
 * Fields (Ghidra; the dwords are scaled by the part's condition in
 * GetHercSlotEffectiveStats):
 *   hitBonus    +0x1f  added to hit chance (CalcWeaponHitChance)
 *   rangeBonus  +0x23  % added to effective range (CalcWeaponRangeFactor)
 *   powerDrain  +0x1b  energy per turn (CalcHercSystemsPowerDrain)
 *   mass        +0x17  (RecalcHercMass)
 *   price       +0x0b  shop price (ApplyPriceDiscount callers)
 *   repairPct   +0x0a  repair cost = price x this / 100 (CalcHercSlotWearCost)
 *   rank        +0x09  company rank that unlocks it (UnlockItemsForRank)
 *   damageTaken +0x02  % of hit damage the part takes (area-damage callback)
 *   fullAt      +0x06  condition giving 100% effectiveness (GetHercSlotEffectiveness)
 *   failsAt     +0x07  condition at or below which it stops working
 * Bytes not listed (+0x08, +0x0f..+0x16) keep the game's value.
 *
 * A row replaces those fields of that computer; a computer with no row keeps
 * the game's values, so without the file the table is the game's. The part
 * name (quoted if it holds a comma) is only for people and isn't read, nor is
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
    { "hitBonus",    0x1f, 4, -1000, 1000 },
    { "rangeBonus",  0x23, 4, -100, 10000 },
    { "powerDrain",  0x1b, 4, 0, 1000000 },
    { "mass",        0x17, 4, 0, 1000000 },
    { "price",       0x0b, 4, 0, 100000000 },
    { "repairPct",   0x0a, 1, 0, 255 },
    { "rank",        0x09, 1, 0, 255 },
    { "damageTaken", 0x02, 4, 0, 100000 },
    { "fullAt",      0x06, 1, 0, 255 },
    { "failsAt",     0x07, 1, 0, 255 },
};

static BYTE g_orig[PART_COMPUTER_COUNT][PART_COMPUTER_SIZE];
static BOOL g_haveOrig;

static BYTE *Row(int id)
{
    return PART_COMPUTER + id * PART_COMPUTER_SIZE;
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

    if (!SkipName(&line) || !ReadField(&line, 0, PART_COMPUTER_COUNT - 1, &id))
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

    for (id = 0; id < PART_COMPUTER_COUNT; id++) {
        const BYTE *row = Row(id);

        if (memcmp(row, g_orig[id], PART_COMPUTER_SIZE) == 0)
            continue;
        Log("PART_COMPUTER[%d] differs from the game's\r\n", id);
        for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
            long was = GetField(g_orig[id], &g_fields[i]), now = GetField(row, &g_fields[i]);

            if (was != now)
                Log("  %s: %ld -> %ld\r\n", g_fields[i].name, was, now);
        }
        changed++;
    }
    Log("PART_COMPUTER: %d rows differ from the game's\r\n", changed);
}

void PartComputer_Load(const PartsCsv *csv)
{
    const char *row;
    DWORD old;
    int n = 0, rows = 0;

    if (!VirtualProtect(PART_COMPUTER, sizeof(g_orig), PAGE_READWRITE, &old)) {
        Log("PART_COMPUTER: VirtualProtect failed (%lu) - using the game's targeting computers\r\n",
            GetLastError());
        return;
    }
    if (!g_haveOrig) {
        memcpy(g_orig, PART_COMPUTER, sizeof(g_orig));
        g_haveOrig = TRUE;
    }
    memcpy(PART_COMPUTER, g_orig, sizeof(g_orig));

    if (csv != NULL) {
        while (Parts_NextRow(csv, "computer", &n, &row)) {
            if (ApplyRow(row))
                rows++;
            else
                Log("%s line %d: bad computer row, skipped\r\n", csv->name, n);
        }
        Log("%s: %d computer rows applied\r\n", csv->name, rows);
    }
    VirtualProtect(PART_COMPUTER, sizeof(g_orig), old, &old);
    LogChanges();
}
