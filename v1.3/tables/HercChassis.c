/*
 * HERC_CHASSIS - the chassis (Herc slot 0, TECHTXT 0x97 + id): the game's
 * item table at 0x494a98, 34 rows of 0x2d5 bytes.
 *
 * Patched in place like PART_COMPUTER (tables\PartComputer.c; see there for
 * why): HercChassis_Load snapshots the game's rows the first time, restores
 * them on every load, then applies a CSV from community.dll's folder on top, picked
 * by MOD_Chassis: community\originals\chassis.csv (0) or community\chassis.csv
 * (1). One row per chassis:
 *
 *     part,id,sprite,targetSize,turnCost,standCost,crouchCost,climb1..climb7,descend1..descend7,
 *       mass,price,repairPct,rank,damageTaken,fullAt,failsAt,gameArt,gameFootprint,muzzlePoints
 *     (one line in the file)
 *
 * Fields (Ghidra):
 *   sprite      (not in the row) the sprite type units of this chassis get,
 *                       0..33 - the game uses the chassis id. It picks the
 *                       art (GetSpriteFrame loads HRC<sprite>*.ANX), the
 *                       footprint and the animation setup, all from the
 *                       sprite type table (0x4a0cb0 + sprite x 0x3c).
 *                       Applied by hooks\CreateUnitActorAtCell.c when a unit
 *                       is placed, and on a reload (Help > Mods) to units
 *                       already on the map when the footprint stays the same
 *                       (ApplyToLiveUnits) - else from the next battle.
 *                       Muzzle points (+0x2d1) and targetSize stay with the
 *                       chassis, and enemy group placement
 *                       (GenerateEnemyGroup) still sizes by the chassis's own
 *                       footprint
 *   targetSize  +0x279  added to the hit chance of shots at this chassis
 *                       (CalcWeaponHitChance)
 *   turnCost    +0x27d  energy to turn one hex side (HandleMovePopupCommand)
 *   standCost   +0x285  energy to stand up from crouched (ActorPowerUp)
 *   crouchCost  +0x289  energy to crouch (ForceUnitPowerDown)
 *   climb1..7   +0x28d  extra move cost going 1..7 height steps up, and
 *   descend1..7 +0x2ad    down (BuildTerrainMoveCostTable: x Herc mass
 *                         factor / drive power, like the terrain costs)
 *   mass, price, repairPct, rank, damageTaken, fullAt, failsAt: the item
 *                       header, as in tables\PartComputer.c
 * Not columns, keep the game's value:
 *   +0x1b..+0x270  the per-slot layout, 23 x 0x1a bytes - its own file,
 *                  slots.csv (ApplySlotRow below)
 *   +0x2d1         pointer to the muzzle point table: 6 facings x 18 bytes,
 *                  where each weapon's shots leave the sprite
 *                  (GetWeaponMuzzleScreenPos)
 *   +0x08, +0x0f..+0x16, +0x271, +0x275, +0x281, +0x2a9, +0x2c9, +0x2cd
 *                  (no reader found)
 * After failsAt the CSV shows, for information only (never read):
 *   gameArt       the art the game draws this chassis with: HRC<id>*.ANX -
 *                 GetSpriteFrame loads HRC%03d%c%d.ANX, letter = the
 *                 animation state (A + state), digit = facing; a missing
 *                 file falls back to HRC023B0.ANX
 *   gameFootprint from the sprite type table (0x4a0cbc + id x 0x3c):
 *                 the unit's size on the map (GetSpriteFootprintRadius)
 *   muzzlePoints  whether +0x2d1 has a muzzle table
 *
 * A row replaces those fields of that chassis; a chassis with no row keeps
 * the game's values, so without the file the table is the game's. The part
 * name (quoted if it holds a comma) is only for people and isn't read, nor is
 * anything after failsAt. Numbers are decimal or 0x hex, separated by ',' or
 * ';'. Blank lines (also all-separator ones), '#' notes and header lines
 * (starting "part,") are skipped; a bad row is logged and skipped.
 *
 * The same switch also loads slots.csv (originals\slots.csv), the per-slot
 * layout inside these rows - see ApplySlotRow below.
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
    WORD        offset;     /* chassis rows are 0x2d5 bytes */
    BYTE        size;
    long        min, max;
} PartField;

static const PartField g_fields[] = {
    { "targetSize",   0x279, 4, -1000, 1000 },
    { "turnCost",     0x27d, 4, 0, 1000000 },
    { "standCost",    0x285, 4, 0, 1000000 },
    { "crouchCost",   0x289, 4, 0, 1000000 },
    { "climb1",       0x28d, 4, 0, 1000000 },
    { "climb2",       0x291, 4, 0, 1000000 },
    { "climb3",       0x295, 4, 0, 1000000 },
    { "climb4",       0x299, 4, 0, 1000000 },
    { "climb5",       0x29d, 4, 0, 1000000 },
    { "climb6",       0x2a1, 4, 0, 1000000 },
    { "climb7",       0x2a5, 4, 0, 1000000 },
    { "descend1",     0x2ad, 4, 0, 1000000 },
    { "descend2",     0x2b1, 4, 0, 1000000 },
    { "descend3",     0x2b5, 4, 0, 1000000 },
    { "descend4",     0x2b9, 4, 0, 1000000 },
    { "descend5",     0x2bd, 4, 0, 1000000 },
    { "descend6",     0x2c1, 4, 0, 1000000 },
    { "descend7",     0x2c5, 4, 0, 1000000 },
    { "mass",         0x017, 4, 0, 1000000 },
    { "price",        0x00b, 4, 0, 100000000 },
    { "repairPct",    0x00a, 1, 0, 255 },
    { "rank",         0x009, 1, 0, 255 },
    { "damageTaken",  0x002, 4, 0, 1000000 },
    { "fullAt",       0x006, 1, 0, 255 },
    { "failsAt",      0x007, 1, 0, 255 },
};

static BYTE g_orig[HERC_CHASSIS_COUNT][HERC_CHASSIS_SIZE];
static BOOL g_haveOrig;

static BYTE *Row(int id)
{
    return HERC_CHASSIS + id * HERC_CHASSIS_SIZE;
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

/* sprite type each chassis id is drawn with (the sprite column): not a row
   field - hooks\CreateUnitActorAtCell.c asks HercChassis_SpriteType */
static int g_sprite[HERC_CHASSIS_COUNT];

int HercChassis_SpriteType(int type)
{
    return type >= 0 && type < HERC_CHASSIS_COUNT ? g_sprite[type] : type;
}

/* a changed sprite column reaches units already on the map right away (a
   reload from Help > Mods), not only units placed later: every unit still
   drawn with its chassis's previous sprite type (prev) gets the new one.
   Only when the footprint stays the same - a bigger or smaller one would
   need the hex occupancy redone around other units, so those wait for the
   next battle. */
static void ApplyToLiveUnits(const int *prev)
{
    int id, changed = 0, deferred = 0;

    for (id = 1; id <= g_unitCount; id++) {
        BYTE *unit = GetActorById(id);
        BYTE *sprite;
        void *herc;
        int base, cur, want;

        if (unit == NULL || (herc = *(void **)(unit + 0x18)) == NULL)
            continue;
        base = GetHercChassisId(herc);
        if (base >= HERC_CHASSIS_COUNT)
            continue;
        sprite = UNIT_MOVER(unit);
        cur = *(WORD *)(sprite + 0x0c);
        want = g_sprite[base];
        if (cur == want || cur != prev[base])
            continue;
        if (SPRITE_FOOTPRINT(cur) != SPRITE_FOOTPRINT(want)) {
            deferred++;
            continue;
        }
        *(WORD *)(sprite + 0x0c) = (WORD)want;
        sprite[0x0b] = 1;                       /* InvalidateSprite: reproject */
        changed++;
    }
    if (changed)
        COMBAT->refreshFlags |= 7;              /* redraw the battle view */
    if (changed || deferred)
        Log("HERC_CHASSIS: sprite changed on %d units on the map, %d wait for the next battle "
            "(different footprint)\r\n", changed, deferred);
}

/* apply one CSV row "part,id,sprite,<g_fields>[,...]" */
static BOOL ApplyRow(const char *line)
{
    long id, sprite, v[ARRAYSIZE(g_fields)];
    BYTE *row;
    int i;

    if (!SkipName(&line) || !ReadField(&line, 0, HERC_CHASSIS_COUNT - 1, &id) ||
        !ReadField(&line, 0, HERC_CHASSIS_COUNT - 1, &sprite))
        return FALSE;
    for (i = 0; i < (int)ARRAYSIZE(g_fields); i++)
        if (!ReadField(&line, g_fields[i].min, g_fields[i].max, &v[i]))
            return FALSE;
    g_sprite[id] = sprite;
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

    for (id = 0; id < HERC_CHASSIS_COUNT; id++) {
        const BYTE *row = Row(id);

        BOOL differs = FALSE;

        if (g_sprite[id] != id) {
            Log("HERC_CHASSIS[%d] differs from the game's\r\n", id);
            Log("  sprite: %d -> %d (HRC%03d*.ANX)\r\n", id, g_sprite[id], g_sprite[id]);
            differs = TRUE;
        }
        for (i = 0; i < (int)ARRAYSIZE(g_fields); i++) {
            long was = GetField(g_orig[id], &g_fields[i]), now = GetField(row, &g_fields[i]);

            if (was == now)
                continue;
            if (!differs)
                Log("HERC_CHASSIS[%d] differs from the game's\r\n", id);
            Log("  %s: %ld -> %ld\r\n", g_fields[i].name, was, now);
            differs = TRUE;
        }
        changed += differs;
    }
    Log("HERC_CHASSIS: %d rows differ from the game's\r\n", changed);
}

/* ---------------------------------------------------------------------------
 * slots.csv - the per-slot layout inside each chassis row: 23 entries of
 * HERC_SLOT_SIZE bytes from +0x1b, one per Herc slot. One CSV row per chassis
 * and slot:
 *
 *     chassis,id,slot,slotName,exists,hitFront,hitFrontSideA,hitRearSideA,hitRear,hitRearSideB,hitFrontSideB,armorCover,damagePct,fitsItems,hardpoints,sizeClass,fitsNames
 *     Shadow,1,3,leg,1,12,20,20,12,0,0,0,60,1 2,,,Standard / Reinforced
 *
 * Fields (entry offsets; Ghidra):
 *   exists      +0x00  the chassis has this slot (0 = none)
 *   hit*        +0x02..+0x07  weight of this slot being the one hit, by the
 *                      hex direction the shot comes from (PickHitLocationByAngle,
 *                      mixed between the two nearest sides; the chassis slot
 *                      also gets +25 from 0x493f88). Also the armor-coverage
 *                      share in the damage popup (CalcSlotArmorShare). Only
 *                      chassis ids below 9 (player Hercs) roll a hit location
 *   armorCover  +0x08  after a slot is picked, a (armorCover x chassis
 *                      effectiveness / 100) % chance the hit lands on the
 *                      chassis (slot 0) instead
 *   damagePct   +0x09  % of the hit's damage this slot takes
 *                      (ApplyWeaponHitDamage, the blast callback)
 *   +0x16, a 32-bit mask of what may be fitted (EnumerateHercSlotUpgrades),
 *   written as a list of bit numbers (space separated, "all" or "none") in
 *   the column for the slot's group - the other two are ignored on that row:
 *     fitsItems   slots 1-10: the item ids that fit (bit n = item id n)
 *     hardpoints  weapon slots 11-18: the hardpoint numbers of this slot; a
 *                 weapon fits if its own mount list (weapon +0x1b) has one
 *     sizeClass   internal slots 19-22: the size classes of this slot; a
 *                 device fits if its mounts (parts.csv internal rows) has one
 *   fitsNames   what fits, by name - for people, never read
 * Not columns (no reader found): +0x01, +0x0d..+0x15. slotName is for people.
 * A blank cell keeps the value; rows are matched by id and slot.
 * ------------------------------------------------------------------------- */

#define HERC_SLOTS      23
#define HERC_SLOT_BASE  0x1b
#define HERC_SLOT_SIZE  0x1a

static const PartField g_slotFields[] = {
    { "exists",        0x00, 1, 0, 255 },
    { "hitFront",      0x02, 1, 0, 255 },
    { "hitFrontSideA", 0x03, 1, 0, 255 },
    { "hitRearSideA",  0x04, 1, 0, 255 },
    { "hitRear",       0x05, 1, 0, 255 },
    { "hitRearSideB",  0x06, 1, 0, 255 },
    { "hitFrontSideB", 0x07, 1, 0, 255 },
    { "armorCover",    0x08, 1, 0, 255 },
    { "damagePct",     0x09, 4, 0, 100000 },
};
#define SLOT_FITS       0x16    /* DWORD bit mask */
#define FIRST_WEAPON    11
#define FIRST_INTERNAL  19

/* the fits column each slot group uses, after g_slotFields */
static const char *const g_fitsColumns[3] = { "fitsItems", "hardpoints", "sizeClass" };

static int FitsColumn(int slot)
{
    return slot >= FIRST_INTERNAL ? 2 : slot >= FIRST_WEAPON ? 1 : 0;
}

static BYTE *Slot(int id, int slot)
{
    return Row(id) + HERC_SLOT_BASE + slot * HERC_SLOT_SIZE;
}

/* the cell at *p is blank: step past its separator */
static BOOL SkipBlank(const char **p)
{
    const char *s = *p;

    while (*s == ' ' || *s == '\t')
        s++;
    if (*s != ',' && *s != ';' && *s != '\0' && *s != '\r' && *s != '\n')
        return FALSE;
    *p = s + (*s == ',' || *s == ';');
    return TRUE;
}

/* read a list of bit numbers 0..31 separated by spaces, or "all" / "none",
   into a mask, and the separator after it */
static BOOL ReadBitList(const char **p, DWORD *mask)
{
    const char *s = *p;
    char *end;
    long bit;

    while (*s == ' ' || *s == '\t')
        s++;
    *mask = 0;
    if (_strnicmp(s, "all", 3) == 0) {
        *mask = 0xffffffff;
        s += 3;
    } else if (_strnicmp(s, "none", 4) == 0) {
        s += 4;
    } else {
        while (*s >= '0' && *s <= '9') {
            bit = strtol(s, &end, 10);
            if (bit > 31)
                return FALSE;
            *mask |= 1ul << bit;
            s = end;
            while (*s == ' ' || *s == '\t')
                s++;
        }
    }
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == ',' || *s == ';')
        s++;
    else if (*s != '\0' && *s != '\r' && *s != '\n')
        return FALSE;
    *p = s;
    return TRUE;
}

/* apply one CSV row "chassis,id,slot,slotName,<g_slotFields>,fitsItems,
   hardpoints,sizeClass[,...]" */
static BOOL ApplySlotRow(const char *line)
{
    long id, slot, v;
    DWORD mask;
    BYTE *e;
    int i;

    if (!SkipName(&line) || !ReadField(&line, 0, HERC_CHASSIS_COUNT - 1, &id) ||
        !ReadField(&line, 0, HERC_SLOTS - 1, &slot) || !SkipName(&line))
        return FALSE;
    e = Slot(id, slot);
    for (i = 0; i < (int)ARRAYSIZE(g_slotFields); i++) {
        if (SkipBlank(&line))
            continue;
        if (!ReadField(&line, g_slotFields[i].min, g_slotFields[i].max, &v))
            return FALSE;
        memcpy(e + g_slotFields[i].offset, &v, g_slotFields[i].size);
    }
    for (i = 0; i < (int)ARRAYSIZE(g_fitsColumns); i++) {
        if (SkipBlank(&line))
            continue;
        if (!ReadBitList(&line, &mask))
            return FALSE;
        if (i == FitsColumn(slot))
            memcpy(e + SLOT_FITS, &mask, sizeof(mask));
    }
    return TRUE;
}

/* a fits mask as its bit list ("all", "none" or "0 4 9") */
static void FormatBitList(char *buf, size_t size, DWORD mask)
{
    size_t n = 0;
    int bit;

    if (mask == 0xffffffff || mask == 0) {
        strcpy_s(buf, size, mask ? "all" : "none");
        return;
    }
    buf[0] = '\0';
    for (bit = 0; bit < 32; bit++)
        if (mask >> bit & 1)
            n += _snprintf_s(buf + n, size - n, _TRUNCATE, n ? " %d" : "%d", bit);
}

static void LogSlotChanges(void)
{
    char was_[100], now_[100];
    int id, slot, i, changed = 0;

    for (id = 0; id < HERC_CHASSIS_COUNT; id++)
        for (slot = 0; slot < HERC_SLOTS; slot++) {
            const BYTE *now = Slot(id, slot);
            const BYTE *was = g_orig[id] + HERC_SLOT_BASE + slot * HERC_SLOT_SIZE;

            if (memcmp(now, was, HERC_SLOT_SIZE) == 0)
                continue;
            Log("HERC_SLOTS[%d][%d] differs from the game's\r\n", id, slot);
            for (i = 0; i < (int)ARRAYSIZE(g_slotFields); i++) {
                long a = GetField(was, &g_slotFields[i]), b = GetField(now, &g_slotFields[i]);

                if (a != b)
                    Log("  %s: %ld -> %ld\r\n", g_slotFields[i].name, a, b);
            }
            if (*(const DWORD *)(was + SLOT_FITS) != *(const DWORD *)(now + SLOT_FITS)) {
                FormatBitList(was_, sizeof(was_), *(const DWORD *)(was + SLOT_FITS));
                FormatBitList(now_, sizeof(now_), *(const DWORD *)(now + SLOT_FITS));
                Log("  %s: %s -> %s\r\n", g_fitsColumns[FitsColumn(slot)], was_, now_);
            }
            changed++;
        }
    Log("HERC_SLOTS: %d slots differ from the game's\r\n", changed);
}

/* read one CSV from community.dll's folder, handing each data row to apply; lines
   starting with header (and '#', blank or all-separator lines) are skipped */
static void ReadCsv(HMODULE self, const char *csv, const char *header, BOOL (*apply)(const char *))
{
    char path[MAX_PATH], line[4096];     /* fitsNames can be long */
    size_t headerLen = strlen(header);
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
            line[0] == ',' || line[0] == ';' || _strnicmp(line, header, headerLen) == 0)
            continue;
        if (apply(line))
            rows++;
        else
            Log("%s line %d: bad row, skipped\r\n", csv, n);
    }
    fclose(f);
    Log("%s: %d rows applied\r\n", csv, rows);
}

void HercChassis_Load(HMODULE self)
{
    DWORD old;
    int i, prev[HERC_CHASSIS_COUNT];

    /* first, so every chassis keeps its own art even if the rest fails */
    for (i = 0; i < HERC_CHASSIS_COUNT; i++) {
        prev[i] = g_haveOrig ? g_sprite[i] : i;
        g_sprite[i] = i;
    }

    if (!VirtualProtect(HERC_CHASSIS, sizeof(g_orig), PAGE_READWRITE, &old)) {
        Log("HERC_CHASSIS: VirtualProtect failed (%lu) - using the game's chassis\r\n",
            GetLastError());
        return;
    }
    if (!g_haveOrig) {
        memcpy(g_orig, HERC_CHASSIS, sizeof(g_orig));
        g_haveOrig = TRUE;
    }
    memcpy(HERC_CHASSIS, g_orig, sizeof(g_orig));

    /* relative to community.dll's folder */
    ReadCsv(self, MOD_Chassis ? "community\\chassis.csv" : "community\\originals\\chassis.csv",
            "part,", ApplyRow);
    ReadCsv(self, MOD_Chassis ? "community\\slots.csv" : "community\\originals\\slots.csv",
            "chassis,", ApplySlotRow);

    VirtualProtect(HERC_CHASSIS, sizeof(g_orig), old, &old);
    LogChanges();
    LogSlotChanges();
    ApplyToLiveUnits(prev);
}
