/*
 * PART_SENSOR - the sensors (Herc slot 8, TECHTXT 0x1f5 + id): the game's
 * item table at 0x49c470, 18 rows of 0x27 bytes.
 *
 * Patched in place like PART_COMPUTER (tables\PartComputer.c; see there for
 * why): PartSensor_Load snapshots the game's rows the first time, restores
 * them on every load, then applies the "sensor" rows of the shared parts CSV on top
 * (tables\Parts.c: community\originals\parts.csv or community\parts.csv by MOD_Parts).
 * One row per sensor:
 *
 *     kind,part,id,range,sightGrade,powerDrain,mass,price,repairPct,rank,damageTaken,fullAt,failsAt
 *     sensor,Standard Sensor 7.22 Amplitude,1,4,4,0,50,100,100,0,1000,100,0
 *
 * Fields (Ghidra):
 *   range       +0x1f  sight radius in hexes (RevealAroundCell). Scaled by the
 *                      part's condition and an accessory of type 8, at least 3
 *                      (GetHercSlotEffectiveStats); 0 = sees nothing
 *   sightGrade  +0x23  line-of-sight eye height: row of the table at 0x4905d8
 *                      {99, 5, 4, 3, 2} (0 = sees over any terrain, 4 = lowest)
 *   powerDrain  +0x1b  energy per turn (CalcHercSystemsPowerDrain)
 *   mass, price, repairPct, rank, damageTaken, fullAt, failsAt: the item
 *                      header, as in tables\PartComputer.c
 * Bytes not listed (+0x08, +0x0f..+0x16) keep the game's value.
 *
 * A row replaces those fields of that sensor; a sensor with no row keeps the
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
    { "range",       0x1f, 4, 0, 100 },
    { "sightGrade",  0x23, 4, 0, 4 },     /* row of the 5-entry table at 0x4905d8 */
    { "powerDrain",  0x1b, 4, 0, 1000000 },
    { "mass",        0x17, 4, 0, 1000000 },
    { "price",       0x0b, 4, 0, 100000000 },
    { "repairPct",   0x0a, 1, 0, 255 },
    { "rank",        0x09, 1, 0, 255 },
    { "damageTaken", 0x02, 4, 0, 100000 },
    { "fullAt",      0x06, 1, 0, 255 },
    { "failsAt",     0x07, 1, 0, 255 },
};

static BYTE g_orig[PART_SENSOR_COUNT][PART_SENSOR_SIZE];
static BOOL g_haveOrig;

static BYTE *Row(int id)
{
    return PART_SENSOR + id * PART_SENSOR_SIZE;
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

    if (!SkipName(&line) || !ReadField(&line, 0, PART_SENSOR_COUNT - 1, &id))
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

    for (id = 0; id < PART_SENSOR_COUNT; id++) {
        const BYTE *row = Row(id);

        if (memcmp(row, g_orig[id], PART_SENSOR_SIZE) == 0)
            continue;
        Log("PART_SENSOR[%d] differs from the game's\r\n", id);
        for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
            long was = GetField(g_orig[id], &g_fields[i]), now = GetField(row, &g_fields[i]);

            if (was != now)
                Log("  %s: %ld -> %ld\r\n", g_fields[i].name, was, now);
        }
        changed++;
    }
    Log("PART_SENSOR: %d rows differ from the game's\r\n", changed);
}

void PartSensor_Load(const PartsCsv *csv)
{
    const char *row;
    DWORD old;
    int n = 0, rows = 0;

    if (!VirtualProtect(PART_SENSOR, sizeof(g_orig), PAGE_READWRITE, &old)) {
        Log("PART_SENSOR: VirtualProtect failed (%lu) - using the game's sensors\r\n",
            GetLastError());
        return;
    }
    if (!g_haveOrig) {
        memcpy(g_orig, PART_SENSOR, sizeof(g_orig));
        g_haveOrig = TRUE;
    }
    memcpy(PART_SENSOR, g_orig, sizeof(g_orig));

    if (csv != NULL) {
        while (Parts_NextRow(csv, "sensor", &n, &row)) {
            if (ApplyRow(row))
                rows++;
            else
                Log("%s line %d: bad sensor row, skipped\r\n", csv->name, n);
        }
        Log("%s: %d sensor rows applied\r\n", csv->name, rows);
    }
    VirtualProtect(PART_SENSOR, sizeof(g_orig), old, &old);
    LogChanges();
}
