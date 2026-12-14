/*
 * PART_BATTERY - the batteries (Herc slot 6, TECHTXT 0x191 + id): the
 * game's item table at 0x49bc7c, 33 rows of 0x23 bytes.
 *
 * Patched in place like PART_COMPUTER (tables\PartComputer.c; see there for
 * why): PartBattery_Load snapshots the game's rows the first time, restores
 * them on every load, then applies the "battery" rows of the shared parts CSV on top
 * (tables\Parts.c: community\originals\parts.csv or community\parts.csv by MOD_Parts). One row per battery:
 *
 *     kind,part,id,capacity,charge,mass,price,repairPct,rank,damageTaken,fullAt,failsAt
 *     battery,Impr. Chemical Storage 120,1,120,0,50,291,90,0,400,100,0
 *
 * Fields (Ghidra):
 *   capacity    +0x1b  most energy the battery holds (Herc +0x45): filled to
 *                      this at the start of a battle (RecalcHercStats) and the
 *                      cap each turn (HercTurnUpdate); x the part's condition
 *   charge      +0x1f  energy added each turn on top of the reactor's unused
 *                      energy (HercTurnUpdate); x the part's condition. Only
 *                      the Cybrid batteries have any
 *   mass, price, repairPct, rank, damageTaken, fullAt, failsAt: the item
 *                      header, as in tables\PartComputer.c
 * Bytes not listed (+0x08, +0x0f..+0x16) keep the game's value.
 *
 * A row replaces those fields of that battery; a battery with no row keeps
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
    { "capacity",    0x1b, 4, 0, 1000000 },
    { "charge",      0x1f, 4, 0, 1000000 },
    { "mass",        0x17, 4, 0, 1000000 },
    { "price",       0x0b, 4, 0, 100000000 },
    { "repairPct",   0x0a, 1, 0, 255 },
    { "rank",        0x09, 1, 0, 255 },
    { "damageTaken", 0x02, 4, 0, 100000 },
    { "fullAt",      0x06, 1, 0, 255 },
    { "failsAt",     0x07, 1, 0, 255 },
};

static BYTE g_orig[PART_BATTERY_COUNT][PART_BATTERY_SIZE];
static BOOL g_haveOrig;

static BYTE *Row(int id)
{
    return PART_BATTERY + id * PART_BATTERY_SIZE;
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

    if (!SkipName(&line) || !ReadField(&line, 0, PART_BATTERY_COUNT - 1, &id))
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

    for (id = 0; id < PART_BATTERY_COUNT; id++) {
        const BYTE *row = Row(id);

        if (memcmp(row, g_orig[id], PART_BATTERY_SIZE) == 0)
            continue;
        Log("PART_BATTERY[%d] differs from the game's\r\n", id);
        for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
            long was = GetField(g_orig[id], &g_fields[i]), now = GetField(row, &g_fields[i]);

            if (was != now)
                Log("  %s: %ld -> %ld\r\n", g_fields[i].name, was, now);
        }
        changed++;
    }
    Log("PART_BATTERY: %d rows differ from the game's\r\n", changed);
}

void PartBattery_Load(const PartsCsv *csv)
{
    const char *row;
    DWORD old;
    int n = 0, rows = 0;

    if (!VirtualProtect(PART_BATTERY, sizeof(g_orig), PAGE_READWRITE, &old)) {
        Log("PART_BATTERY: VirtualProtect failed (%lu) - using the game's batteries\r\n",
            GetLastError());
        return;
    }
    if (!g_haveOrig) {
        memcpy(g_orig, PART_BATTERY, sizeof(g_orig));
        g_haveOrig = TRUE;
    }
    memcpy(PART_BATTERY, g_orig, sizeof(g_orig));

    if (csv != NULL) {
        while (Parts_NextRow(csv, "battery", &n, &row)) {
            if (ApplyRow(row))
                rows++;
            else
                Log("%s line %d: bad battery row, skipped\r\n", csv->name, n);
        }
        Log("%s: %d battery rows applied\r\n", csv->name, rows);
    }
    VirtualProtect(PART_BATTERY, sizeof(g_orig), old, &old);
    LogChanges();
}
