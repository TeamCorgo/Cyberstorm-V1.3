/*
 * CYBRID_CONFIGS / CYBRID_BUILDINGS - the Cybrid unit and building configs,
 * two of the game's UnitConfig tables (0x2f-byte rows; a row with nameId 0
 * ends a table, so rows can't be added):
 *
 *   CYBRID_CONFIGS    g_aUnitConfigsType1to9 at 0x49efcc, 51 rows - mobile
 *                     Cybrids. Rows 0-47 are Specter .. Nihilus, six tech
 *                     tiers each; 48-50 are Verminus (49 and 50 are only
 *                     picked by position, by sit410 / sit418 - keep the order)
 *   CYBRID_BUILDINGS  g_aUnitConfigsType10to16 at 0x49f958, 32 rows - Cybrid
 *                     bases and turrets
 *
 * Random enemy forces pick a row by class / building kind, tier, cost and
 * mission level (PickEnemyUnitConfig), scripted spawns use a row directly
 * (SpawnPendingScriptedUnit), and CreateHercFromTemplate then builds the unit
 * with the row's item in each of its 23 Herc slots.
 *
 * Patched in place like HERC_CHASSIS (tables\HercChassis.c): CybridConfigs_Load
 * snapshots the game's rows the first time, restores them on every load, then
 * applies a CSV from community.dll's folder on top of each table, each with
 * its own switch: MOD_Cybrid_Units picks community\originals\cybrid_units.csv (0)
 * or cybrid_units.csv (1), MOD_Cybrid_Buildings community\originals\cybrid_buildings.csv
 * (0) or cybrid_buildings.csv (1). MOD_Cybrid_V12 overrides both and reads
 * the v1.2 tables, community\1.2\cybrid_units.csv and cybrid_buildings.csv.
 * One row per config, all ids:
 *
 *     row,cybrid,name,cost,minLevel,rangeMin,rangeMax,tier,<slots>
 *     row,building,nameId,kind,spawnUnit,spawnInterval,spawnCount,cost,minLevel,tier,<slots>
 *     <slots> = chassis,armor,drive,leg1,leg2,reactor,battery,shield,sensor,
 *               targeting,life,w1..w8,int1..int4
 *
 * Fields (Ghidra):
 *   row        which config - rows are matched by it
 *   cybrid / building  for people only, never read
 *   name       unit rows: the unit's name as text (max 63 characters, quote
 *                     it if it holds a comma; blank = the game's). The row
 *                     keeps its nameId (+0x00, TECH_TEXT 851..901, one per
 *                     row) and GetPoolString serves this text for that id
 *                     (CybridConfigs_Name)
 *   nameId     +0x00  building rows: Tech text id of the name; 1..65535
 *   kind       +0x08  building kind PickEnemyUnitConfig matches (param_5)
 *                     when a mission asks for a building of that kind
 *   spawnUnit  +0x09  Cybrid chassis (9..17) a spawner building makes, 0 =
 *                     none. Only Construction Nodes (chassis 32) run the
 *                     spawner AI (AIBehaviorSpawner); elsewhere it's unused
 *   spawnInterval +0x0a  turns between spawns
 *   spawnCount +0x0b  units per spawn
 *   cost       +0x0c  force budget cost (PickEnemyUnitConfig takes the
 *                     dearest row within budget, else the cheapest)
 *   minLevel   +0x10  lowest mission level (company rank) the row is picked
 *                     at; 127 = never at random
 *   rangeMin   +0x11  near end of the AI's attack range band, in hexes
 *                     (UnitConfig bRangeMin -> LogicActor nMinRange +0x68):
 *                     AIBehaviorHunt moves again when the target is nearer,
 *                     AIAttackTarget wants a better shot outside the band,
 *                     and var 3 is the weapon damage at this range
 *   rangeMax   +0x12  far end of the band (bRangeMax -> nMaxRange +0x6c);
 *                     also how near its target a unit with a self detonator
 *                     must be to blow up (RunAIUnitFireOnly; Verminus: 1)
 *   tier       +0x13  tech tier (checked against GetRankTechLevel when a
 *                     budget is given)
 *   chassis..int4 +0x18..+0x2e  item id in Herc slot 0..22: chassis
 *                     (chassis.csv ids; on unit rows the class is chassis
 *                     - 8, so a new chassis moves the row to that Cybrid's
 *                     group; on building rows it sets the footprint used for
 *                     placement, GetEnemyConfigFootprint), armor, drive,
 *                     legs, reactor, battery, shield, sensor, targeting, life
 *                     support, weapons 1-8, internals 1-4. Ids as in
 *                     parts.csv / weapons.csv, 0 = empty. CreateHercFromTemplate
 *                     doesn't check them, so each is range-checked here.
 * Not columns, keep the game's value: +0x04 (sprite type, 0 on these rows),
 * +0x14..+0x17 (never read); on unit rows also +0x08..+0x0b (0 there).
 *
 * A row with no CSV line keeps the game's values. Numbers are decimal or 0x
 * hex, separated by ',' or ';'. Blank lines, '#' notes and header lines
 * (starting "row,") are skipped; a bad row is logged and skipped.
 *
 * community.log lists the rows that differ from the game's at startup.
 */
#include "community.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    WORD        offset;
    BYTE        size;
    long        min, max;
} PartField;

#define SLOT_BASE   0x18
#define SLOTS       23

/* unit rows: nameId (+0x00) is not a column - the name column renames it */
static const PartField g_unitFields[] = {
    { "cost",     0x0c, 4, 0, 1000000 },
    { "minLevel",  0x10, 1, 0, 255 },
    { "rangeMin",  0x11, 1, 0, 255 },
    { "rangeMax",  0x12, 1, 0, 255 },
    { "tier",      0x13, 1, 0, 255 },
};

/* spawnUnit is checked apart: 0 or a Cybrid chassis */
static const PartField g_buildingFields[] = {
    { "nameId",        0x00, 4, 1, 0xffff },
    { "kind",          0x08, 1, 0, 255 },
    { "spawnUnit",     0x09, 1, 0, CHASSIS_VERMINUS + 8 },
    { "spawnInterval", 0x0a, 1, 0, 255 },
    { "spawnCount",    0x0b, 1, 0, 20 },
    { "cost",          0x0c, 4, 0, 1000000 },
    { "minLevel",      0x10, 1, 0, 255 },
    { "tier",          0x13, 1, 0, 255 },
};
#define SPAWN_UNIT  0x09

/* slot columns and the largest item id each slot's table has */
static const struct {
    const char *name;
    long        max;
} g_slots[SLOTS] = {
    { "chassis",   HERC_CHASSIS_COUNT - 1 },
    { "armor",     PART_ARMOR_COUNT - 1 },
    { "drive",     PART_DRIVE_COUNT - 1 },
    { "leg1",      PART_LEG_COUNT - 1 },
    { "leg2",      PART_LEG_COUNT - 1 },
    { "reactor",   PART_REACTOR_COUNT - 1 },
    { "battery",   PART_BATTERY_COUNT - 1 },
    { "shield",    PART_SHIELD_COUNT - 1 },
    { "sensor",    PART_SENSOR_COUNT - 1 },
    { "targeting", PART_COMPUTER_COUNT - 1 },
    { "life",      PART_LIFE_COUNT - 1 },
    { "w1", GAME_WEAPON_TYPES - 1 }, { "w2", GAME_WEAPON_TYPES - 1 },
    { "w3", GAME_WEAPON_TYPES - 1 }, { "w4", GAME_WEAPON_TYPES - 1 },
    { "w5", GAME_WEAPON_TYPES - 1 }, { "w6", GAME_WEAPON_TYPES - 1 },
    { "w7", GAME_WEAPON_TYPES - 1 }, { "w8", GAME_WEAPON_TYPES - 1 },
    { "int1", PART_INTERNAL_COUNT - 1 }, { "int2", PART_INTERNAL_COUNT - 1 },
    { "int3", PART_INTERNAL_COUNT - 1 }, { "int4", PART_INTERNAL_COUNT - 1 },
};

typedef struct {
    const char      *name;      /* log name */
    BYTE            *base;
    int              count;
    const char      *csv, *ogCsv, *v12Csv;
    const BOOL      *mod;       /* picks csv (TRUE) or ogCsv; MOD_Cybrid_V12 picks v12Csv */
    const PartField *fields;
    int              fieldCount;
    BYTE            *orig;      /* count x CYBRID_CONFIG_SIZE */
    char           (*names)[CYBRID_NAME_MAX + 1];  /* name column per row, NULL = none */
} ConfigTable;

static BYTE g_unitOrig[CYBRID_CONFIG_COUNT][CYBRID_CONFIG_SIZE];
static BYTE g_buildingOrig[CYBRID_BUILDING_COUNT][CYBRID_CONFIG_SIZE];
static BOOL g_haveOrig[2];         /* per g_tables entry */
/* cybrid_units.csv names ("" = the game's), each row's rebuilt TECH_TEXT
   entry "name\0\0" (callers keep the pointer, so one buffer per row) and
   whether its rename was logged */
static char g_unitNames[CYBRID_CONFIG_COUNT][CYBRID_NAME_MAX + 1];
static char g_unitEntry[CYBRID_CONFIG_COUNT][CYBRID_NAME_MAX + 2];
static BOOL g_unitLogged[CYBRID_CONFIG_COUNT];

static const ConfigTable g_tables[] = {
    { "CYBRID_CONFIGS", CYBRID_CONFIGS, CYBRID_CONFIG_COUNT,
      "community\\cybrid_units.csv", "community\\originals\\cybrid_units.csv",
      "community\\1.2\\cybrid_units.csv",
      &MOD_Cybrid_Units, g_unitFields, ARRAYSIZE(g_unitFields), &g_unitOrig[0][0], g_unitNames },
    { "CYBRID_BUILDINGS", CYBRID_BUILDINGS, CYBRID_BUILDING_COUNT,
      "community\\cybrid_buildings.csv", "community\\originals\\cybrid_buildings.csv",
      "community\\1.2\\cybrid_buildings.csv",
      &MOD_Cybrid_Buildings, g_buildingFields, ARRAYSIZE(g_buildingFields), &g_buildingOrig[0][0], NULL },
};

static BYTE *Row(const ConfigTable *t, int row)
{
    return t->base + row * CYBRID_CONFIG_SIZE;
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

/* skip the name column (plain, or "quoted" with "" escapes) and its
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

/* apply one CSV row "row,cybrid,[name,]<fields>,<g_slots>[,...]" to table t */
static BOOL ApplyRow(const ConfigTable *t, const char *line)
{
    long row, v[ARRAYSIZE(g_buildingFields)], items[SLOTS];
    char name[CYBRID_NAME_MAX + 1] = "";
    BYTE *r;
    int i;

    if (!ReadField(&line, 0, t->count - 1, &row) || !SkipName(&line))
        return FALSE;
    if (t->names != NULL && !ReadName(&line, name, CYBRID_NAME_MAX))
        return FALSE;
    for (i = 0; i < t->fieldCount; i++) {
        if (!ReadField(&line, t->fields[i].min, t->fields[i].max, &v[i]))
            return FALSE;
        /* a spawner makes a Cybrid: 0 or Verminus .. Nihilus */
        if (t->fields[i].offset == SPAWN_UNIT && v[i] != 0 && v[i] < CHASSIS_VERMINUS)
            return FALSE;
    }
    for (i = 0; i < SLOTS; i++)
        if (!ReadField(&line, 0, g_slots[i].max, &items[i]))
            return FALSE;
    r = Row(t, row);
    for (i = 0; i < t->fieldCount; i++)
        memcpy(r + t->fields[i].offset, &v[i], t->fields[i].size);
    for (i = 0; i < SLOTS; i++)
        r[SLOT_BASE + i] = (BYTE)items[i];
    if (t->names != NULL)
        strcpy_s(t->names[row], sizeof(t->names[row]), name);
    return TRUE;
}

char *CybridConfigs_Name(StringPool *pool, int id)
{
    int row;
    size_t n;

    if (!g_haveOrig[0] || id == 0)
        return NULL;
    for (row = 0; row < CYBRID_CONFIG_COUNT; row++) {
        if (*(const long *)g_unitOrig[row] != id || g_unitNames[row][0] == '\0')
            continue;
        if (!g_unitLogged[row]) {
            Log("CYBRID_CONFIGS[%d] name (TECH_TEXT %d) -> \"%s\"\r\n", row, id, g_unitNames[row]);
            g_unitLogged[row] = TRUE;
        }
        n = strlen(g_unitNames[row]) + 1;
        memcpy(g_unitEntry[row], g_unitNames[row], n);
        g_unitEntry[row][n] = '\0';        /* no short name: readers show the full one */
        pool->len = (int)(n + 1);
        return g_unitEntry[row];
    }
    return NULL;
}

static long GetField(const BYTE *row, const PartField *f)
{
    return f->size == 1 ? row[f->offset] : *(const long *)(row + f->offset);
}

static void LogChanges(const ConfigTable *t)
{
    int row, i, changed = 0;

    for (row = 0; row < t->count; row++) {
        const BYTE *now = Row(t, row), *was = t->orig + row * CYBRID_CONFIG_SIZE;

        if (memcmp(now, was, CYBRID_CONFIG_SIZE) == 0)
            continue;
        Log("%s[%d] differs from the game's\r\n", t->name, row);
        for (i = 0; i < t->fieldCount; i++) {
            long a = GetField(was, &t->fields[i]), b = GetField(now, &t->fields[i]);

            if (a != b)
                Log("  %s: %ld -> %ld\r\n", t->fields[i].name, a, b);
        }
        for (i = 0; i < SLOTS; i++)
            if (was[SLOT_BASE + i] != now[SLOT_BASE + i])
                Log("  %s: %d -> %d\r\n", g_slots[i].name, was[SLOT_BASE + i], now[SLOT_BASE + i]);
        changed++;
    }
    Log("%s: %d rows differ from the game's\r\n", t->name, changed);
}

/* read table t's CSV (relative to community.dll's folder) onto its rows */
static void ReadCsv(HMODULE self, const ConfigTable *t)
{
    const char *csv = MOD_Cybrid_V12 ? t->v12Csv : *t->mod ? t->csv : t->ogCsv;
    char path[MAX_PATH], line[1024];
    FILE *f = NULL;
    int n = 0, rows = 0;

    if (!SiblingPath(self, csv, path) || fopen_s(&f, path, "r") != 0) {
        Log("%s not found - using the game's values\r\n", csv);
        return;
    }
    while (fgets(line, sizeof(line), f) != NULL) {
        n++;
        /* ',' / ';' first = an empty row as spreadsheets save it */
        if (line[0] == '#' || line[0] == '\r' || line[0] == '\n' ||
            line[0] == ',' || line[0] == ';' || _strnicmp(line, "row,", 4) == 0)
            continue;
        if (ApplyRow(t, line))
            rows++;
        else
            Log("%s line %d: bad row, skipped\r\n", csv, n);
    }
    fclose(f);
    Log("%s: %d rows applied\r\n", csv, rows);
}

void CybridConfigs_Load(HMODULE self)
{
    int i;

    for (i = 0; i < (int)ARRAYSIZE(g_tables); i++) {
        const ConfigTable *t = &g_tables[i];
        size_t size = t->count * CYBRID_CONFIG_SIZE;
        DWORD old;

        if (!VirtualProtect(t->base, size, PAGE_READWRITE, &old)) {
            Log("%s: VirtualProtect failed (%lu) - using the game's configs\r\n",
                t->name, GetLastError());
            continue;
        }
        if (!g_haveOrig[i]) {
            memcpy(t->orig, t->base, size);
            g_haveOrig[i] = TRUE;
        }
        memcpy(t->base, t->orig, size);
        if (t->names != NULL) {
            memset(t->names, 0, t->count * sizeof(t->names[0]));
            memset(g_unitLogged, 0, sizeof(g_unitLogged));
        }
        ReadCsv(self, t);
        VirtualProtect(t->base, size, old, &old);
        LogChanges(t);
    }
}
