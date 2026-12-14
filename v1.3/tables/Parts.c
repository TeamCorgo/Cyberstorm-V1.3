/*
 * parts.csv - one CSV for every Herc item table except the weapons
 * (tables\Weapons.c) and the chassis (tables\HercChassis.c), picked by
 * MOD_Parts: community\originals\parts.csv (0) or community\parts.csv (1), relative to
 * community.dll's folder.
 *
 * The first column of a row names the table it goes to; the rest is that
 * table's own row, as documented in its tables\Part<Kind>.c:
 *
 *     kind,part,id,mass,price,repairPct,rank,damageTaken,fullAt,failsAt
 *     leg,Standard,1,0,50,100,0,400,100,0
 *
 *     kind      table          file
 *     armor     PART_ARMOR     tables\PartArmor.c
 *     drive     PART_DRIVE     tables\PartDrive.c
 *     leg       PART_LEG       tables\PartLeg.c
 *     reactor   PART_REACTOR   tables\PartReactor.c
 *     battery   PART_BATTERY   tables\PartBattery.c
 *     shield    PART_SHIELD    tables\PartShield.c
 *     sensor    PART_SENSOR    tables\PartSensor.c
 *     computer  PART_COMPUTER  tables\PartComputer.c
 *     life      PART_LIFE      tables\PartLife.c
 *     internal  PART_INTERNAL  tables\PartInternal.c
 *
 * Each kind has its own header line ("kind,part,id,..."), skipped like blank
 * lines (also all-separator ones) and '#' notes. The kind may be followed by
 * ',' or ';'. A row of an unknown kind is logged and skipped.
 */
#include "community.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *kind;
    void      (*load)(const PartsCsv *csv);
} PartTable;

static const PartTable g_tables[] = {
    { "armor",    PartArmor_Load },
    { "drive",    PartDrive_Load },
    { "leg",      PartLeg_Load },
    { "reactor",  PartReactor_Load },
    { "battery",  PartBattery_Load },
    { "shield",   PartShield_Load },
    { "sensor",   PartSensor_Load },
    { "computer", PartComputer_Load },
    { "life",     PartLife_Load },
    { "internal", PartInternal_Load },
};

/* the rest of `line` after "<kind>," / "<kind>;", or NULL */
static const char *AfterKind(const char *line, const char *kind)
{
    size_t n = strlen(kind);

    if (_strnicmp(line, kind, n) != 0 || (line[n] != ',' && line[n] != ';'))
        return NULL;
    return line + n + 1;
}

static BOOL IsSkipped(const char *line)
{
    /* ',' / ';' first = an empty row as spreadsheets save it */
    return line[0] == '#' || line[0] == '\0' || line[0] == '\r' || line[0] == '\n' ||
           line[0] == ',' || line[0] == ';' || AfterKind(line, "kind") != NULL;
}

BOOL Parts_NextRow(const PartsCsv *csv, const char *kind, int *line, const char **row)
{
    while (*line < csv->count) {
        const char *rest = AfterKind(csv->lines[(*line)++], kind);

        if (rest != NULL) {
            *row = rest;
            return TRUE;
        }
    }
    return FALSE;
}

/* read the whole file, one heap string per line; FALSE if it can't be opened */
static BOOL ReadLines(HMODULE self, PartsCsv *csv)
{
    char path[MAX_PATH], line[512];
    FILE *f = NULL;
    int cap = 0;

    if (!SiblingPath(self, csv->name, path) || fopen_s(&f, path, "r") != 0)
        return FALSE;
    while (fgets(line, sizeof(line), f) != NULL) {
        if (csv->count == cap) {
            char **grown = realloc(csv->lines, (cap = cap ? cap * 2 : 256) * sizeof(*grown));

            if (grown == NULL)
                break;
            csv->lines = grown;
        }
        if ((csv->lines[csv->count] = _strdup(line)) == NULL)
            break;
        csv->count++;
    }
    fclose(f);
    return TRUE;
}

void Parts_Load(HMODULE self)
{
    PartsCsv csv = { MOD_Parts ? "community\\parts.csv" : "community\\originals\\parts.csv" };
    BOOL found = ReadLines(self, &csv);
    int i, t;

    if (!found) {
        Log("%s not found - using the game's parts (except weapons and chassis)\r\n", csv.name);
    } else {
        for (i = 0; i < csv.count; i++) {
            if (IsSkipped(csv.lines[i]))
                continue;
            for (t = 0; t < (int)ARRAYSIZE(g_tables); t++)
                if (AfterKind(csv.lines[i], g_tables[t].kind) != NULL)
                    break;
            if (t == (int)ARRAYSIZE(g_tables))
                Log("%s line %d: unknown kind, skipped\r\n", csv.name, i + 1);
        }
    }
    for (t = 0; t < (int)ARRAYSIZE(g_tables); t++)
        g_tables[t].load(found ? &csv : NULL);
    for (i = 0; i < csv.count; i++)
        free(csv.lines[i]);
    free(csv.lines);
}
