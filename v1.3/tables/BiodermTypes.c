/*
 * BIODERM_TYPES - the 30 bioderm types (the BioVat's pilots): the records
 * g_apBiodermTypes (0x493cd8) points at, 0x1ac bytes each, and the
 * BiodermTraits sets (0x18 bytes) they point at.
 *
 * Patched in place like HERC_CHASSIS (tables\HercChassis.c): BiodermTypes_Load
 * snapshots the game's records the first time, restores them on every load,
 * then applies a CSV from community.dll's folder on top, picked by
 * MOD_Bioderms: community\originals\bioderms.csv (0) or community\bioderms.csv
 * (1). One row per type; the header names are plain words for people
 * (g_fields, g_traitFields), in this order:
 *
 *     Bioderm, ID, Lifespan, Price, Base Health, Base Stability, Stability Floor,
 *     Toxin Limit, Command, Starting Rank, Max Rank, BioVat Company Rank,
 *     Sold in BioVat, Promotion Reward Rank, Voice, <skill> Start / Max /
 *     Growth Curve for Energy, Missile, Cannon, Plasma, ELF, Advanced Tech
 *     (Piloting: Start / Max only), XP for Rank 2 .. XP for Rank 26, then the
 *     traits columns
 *
 * Fields (Ghidra):
 *   Lifespan    +0x0d  age limit: dies of old age at bAge = lifespan x 10
 *                      (AgeBioderm); ageing starts per the traits fields
 *   Price       +0x0e  BioVat price (GetBiodermStat BSTAT_PRICE)
 *   Base Health +0x12  max Health = base + rank - 1, capped at 99; above 99
 *                      the bioderm never dies (ApplyLifeSupportTurn, AgeBioderm)
 *   Base Stability +0x13  max Stab = base + rank - 1, capped at 99
 *   Stability Floor +0x14  Stab below it costs Health each turn (AdjustBiodermHealth)
 *   Toxin Limit +0x15  toxins above rank + limit - 1 cost Health and Stab
 *   Command     +0x16  0 = no Command training in VR (RollBiodermSkillGain);
 *                      a new bioderm starts at command / 10
 *   <skill> Start / Max / Growth Curve  +0x17  aSkills: 7 x {base, max, slope
 *                      (short)}: a new bioderm's skill value and cap; base..max
 *                      and slope also build the type's skill curves (+0xaa,
 *                      InitBiodermTypeCurves). The slope only shapes skill
 *                      growth from firing (FireUnitWeapon -> BCMD_TRAIN_SKILL
 *                      with the weapon's skill, ScaleSkillByDecayTable); VR
 *                      training reads the curve's base..max with its own bend
 *                      (RollBiodermSkillGain). No weapon uses skill 6, so the
 *                      Piloting slope is not a column (keeps the game's value)
 *   XP for Rank 2..26  +0x33  aXpTable[rank - 1]: total experience (dwXp,
 *                      never reset) at which a bioderm of rank r - 1 reaches
 *                      rank r, one rank per award (BiodermDoCommand 0x6f)
 *   Starting Rank +0x97  a new bioderm's rank
 *   Max Rank    +0x98  last rank that still promotes; also scales the
 *                      graze / wound Stab loss
 *   BioVat Company Rank +0x99  company rank at which the BioVat offers the
 *                      type (PopulateBiodermVatStock, single player, types
 *                      sold in the BioVat)
 *   Sold in BioVat  (not in the record) 1 = in the single player BioVat list:
 *                      the game's list is ids 0-19, fixed in code - see
 *                      hooks\PopulateBiodermVatStock.c (BiodermTypes_Buyable).
 *                      Multiplayer and hotseat always offer all 30
 *   Promotion Reward Rank  (not in the record) the company rank (0-14; 0 = a
 *                      new career) whose promotion adds this type to the
 *                      roster: g_RankTable[rank].nFreeBiodermType, one type per
 *                      rank, read by ApplyCompanyRankBenefits (single player
 *                      only). Blank = none. A row taking a rank another type
 *                      had leaves that type without one
 *   Voice       +0x9b  radio voice: -1 / -2 = the two voice cycles, else a sound id
 *   traits      +0xa6  pointer to a BiodermTraits set: the bytes +0x00..+0x11
 *                      except the unread +0x06/+0x07 are the last columns;
 *                      +0x0b bStabWarnMargin keeps the game's 10 (it only
 *                      sets bStatus bit 2, which nothing reads);
 *                      +0x12 bPlacidexDoseCycle keeps the game's 1 (presses
 *                      per working Placidex dose, an "equals" check on a
 *                      byte counter saved with the pilot)
 *                      (g_traitFields; see BiodermTraits in Ghidra for each
 *                      reader). The game shares one set between several
 *                      types, so a type with a row points at its own copy
 *                      in this DLL (g_traits) instead - saves store the type
 *                      index, never this pointer.
 * Not columns, keep the game's value: +0x00 type id, +0x01 name (copied into
 * each new bioderm; the bioderm column is only for people), +0x9a, +0x9f..+0xa4
 * (no reader), +0xa5 bFrozen (BiodermDoCommand skips every command after
 * BCMD_GET_NAME: no damage, death, ageing, XP, drugs or training; 0 in all
 * 30 types - only the hidden g_BiodermTypeDefault has 1, the type of
 * g_PlaceholderPilot that every Cybrid unit shares, so it never changes).
 * The curves (+0xaa..+0x1a9) are rebuilt from the skills after every load,
 * exactly as InitBiodermTypeCurves does.
 *
 * Bioderms already in the roster read every field live through their pType
 * except what is copied at creation: Starting Rank, Command / 10 and each
 * skill's Start / Max. The BioVat stock is re-created on each visit.
 *
 * Number and row rules as tables\HercChassis.c. community.log lists the rows
 * that differ from the game's at startup.
 */
#include "community.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* one CSV column: offset, size in bytes (1, 2 or 4) and allowed range */
typedef struct {
    const char *name;
    WORD        offset;
    BYTE        size;
    long        min, max;
} BioField;

/* the CSV header names (for people: also what community.log prints) */
#define SKILL_FIELDS(n, name) \
    { name " Start",        0x17 + 4 * (n), 1, 0, 99 }, \
    { name " Max",          0x18 + 4 * (n), 1, 0, 99 }, \
    { name " Growth Curve", 0x19 + 4 * (n), 2, -100, 100 }
/* total experience a bioderm of rank r - 1 needs to reach rank r */
#define XP_FIELD(r)  { "XP for Rank " #r, 0x33 + 4 * ((r) - 2), 4, 0, 10000000 }

/* type record columns, in CSV order */
static const BioField g_fields[] = {
    { "Lifespan",            0x0d, 1, 1, 25 },  /* bAge (a byte) reaches lifespan x 10 */
    { "Price",               0x0e, 4, 0, 100000000 },
    { "Base Health",         0x12, 1, 0, 255 },
    { "Base Stability",      0x13, 1, 0, 255 },
    { "Stability Floor",     0x14, 1, 0, 255 },
    { "Toxin Limit",         0x15, 1, 0, 255 },
    { "Command",             0x16, 1, 0, 255 },
    { "Starting Rank",       0x97, 1, 1, 25 },
    { "Max Rank",            0x98, 1, 1, 25 },  /* 0 would divide by zero */
    { "BioVat Company Rank", 0x99, 1, 0, 255 },
    /* "Sold in BioVat" and "Promotion Reward Rank" come here (not record fields) */
    { "Voice",               0x9b, 4, -2, 100000 },
    SKILL_FIELDS(0, "Energy"), SKILL_FIELDS(1, "Missile"), SKILL_FIELDS(2, "Cannon"),
    SKILL_FIELDS(3, "Plasma"), SKILL_FIELDS(4, "ELF"), SKILL_FIELDS(5, "Advanced Tech"),
    /* no Piloting Growth Curve: no weapon trains Piloting (see aSkills above) */
    { "Piloting Start", 0x17 + 4 * 6, 1, 0, 99 }, { "Piloting Max", 0x18 + 4 * 6, 1, 0, 99 },
    XP_FIELD(2),  XP_FIELD(3),  XP_FIELD(4),  XP_FIELD(5),  XP_FIELD(6),
    XP_FIELD(7),  XP_FIELD(8),  XP_FIELD(9),  XP_FIELD(10), XP_FIELD(11),
    XP_FIELD(12), XP_FIELD(13), XP_FIELD(14), XP_FIELD(15), XP_FIELD(16),
    XP_FIELD(17), XP_FIELD(18), XP_FIELD(19), XP_FIELD(20), XP_FIELD(21),
    XP_FIELD(22), XP_FIELD(23), XP_FIELD(24), XP_FIELD(25), XP_FIELD(26),
};
#define SOURCE_COLUMN   10      /* g_fields index the two columns come before */
#define TYPE_TRAITS     0xa6    /* BiodermTraits * */
#define TYPE_CURVES     0xaa    /* Curve[7], 8 ints each */
#define SKILL_COUNT     7

/* traits set columns, after g_fields */
static const BioField g_traitFields[] = {
    { "Ageing Starts (% of Lifespan)",          0x00, 1, 0, 100 },
    { "Ageing Loss",                            0x01, 1, 0, 255 },
    { "Old Age Starts (% of Lifespan)",         0x02, 1, 0, 100 },
    { "Old Age Loss",                           0x03, 1, 0, 255 },
    { "Health Loss per Turn (Too Many Toxins)", 0x04, 1, 0, 255 },
    { "Health Loss per Turn (Low Stability)",   0x05, 1, 0, 255 },
    { "Stability Loss per Turn (Too Many Toxins)", 0x08, 1, 0, 255 },
    { "Stability Loss (Graze)",                 0x09, 1, 0, 255 },
    { "Stability Loss (Wound)",                 0x0a, 1, 0, 255 },
    { "Jackup Skill Boost",                     0x0c, 1, 0, 255 },
    { "Jackup Toxins",                          0x0d, 1, 0, 255 },
    { "Jackup Stability Loss",                  0x0e, 1, 0, 255 },
    { "Jackup Boost Fade per Turn",             0x0f, 1, 0, 255 },
    { "Placidex Toxins",                        0x10, 1, 0, 255 },
    { "Placidex Stability Gain",                0x11, 1, 0, 255 },
};

/* every type record and traits set lies in one span of .data, from the first
   traits set to the end of the last type (Boto) */
#define SPAN_START      0x4907fc
#define SPAN_END        (0x493980 + BIODERM_TYPE_SIZE)

static BYTE g_orig[BIODERM_TYPE_COUNT][BIODERM_TYPE_SIZE];
static BOOL g_haveOrig;
/* each type's own traits set once its row is applied (see the traits field) */
static BYTE g_traits[BIODERM_TYPE_COUNT][BIODERM_TRAITS_SIZE];
/* the buyable column (hooks\PopulateBiodermVatStock.c); the game's: ids 0-19 */
static BOOL g_buyable[BIODERM_TYPE_COUNT];
#define GAME_BUYABLE(id)    ((id) < 20)
/* the game's free bioderm type of each rank */
static short g_origFree[RANK_COUNT];
/* the promotionRank column of each applied row (-1 = blank), NO_ROW without one */
static int g_promo[BIODERM_TYPE_COUNT];
#define NO_ROW              (-2)

static BYTE *Type(int id)
{
    return BIODERM_TYPES[id];
}

static short *FreeType(int rank)
{
    return (short *)(RANK_TABLE + rank * RANK_ENTRY_SIZE + RANK_FREE_BIODERM);
}

/* the rank whose promotion grants type id in a free-type list, or -1 */
static int PromotionRank(const short *free, int stride, int id)
{
    int rank;

    for (rank = 0; rank < RANK_COUNT; rank++)
        if (*(const short *)((const BYTE *)free + rank * stride) == id)
            return rank;
    return -1;
}

BOOL BiodermTypes_Buyable(int type)
{
    return type >= 0 && type < BIODERM_TYPE_COUNT && g_buyable[type];
}

/* the traits set a type record points at */
static const BYTE *TraitsOf(const BYTE *row)
{
    return (const BYTE *)(UINT_PTR)*(const DWORD *)(row + TYPE_TRAITS);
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

/* skip the bioderm name column (plain, or "quoted" with "" escapes) and its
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

static BOOL ReadFields(const char **p, const BioField *f, int count, long *v)
{
    int i;

    for (i = 0; i < count; i++)
        if (!ReadField(p, f[i].min, f[i].max, &v[i]))
            return FALSE;
    return TRUE;
}

static void PutFields(BYTE *row, const BioField *f, int count, const long *v)
{
    int i;

    for (i = 0; i < count; i++)
        memcpy(row + f[i].offset, &v[i], f[i].size);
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

/* apply one CSV row "bioderm,id,<g_fields up to vatRank>,buyable,promotionRank,
   <rest of g_fields>,<g_traitFields>[,...]"; promotionRank may be blank */
static BOOL ApplyRow(const char *line)
{
    long id, buyable, promo = -1, v[ARRAYSIZE(g_fields)], t[ARRAYSIZE(g_traitFields)];
    BYTE *row;
    DWORD ptr;

    if (!SkipName(&line) || !ReadField(&line, 0, BIODERM_TYPE_COUNT - 1, &id) ||
        !ReadFields(&line, g_fields, SOURCE_COLUMN, v) ||
        !ReadField(&line, 0, 1, &buyable) ||
        (!SkipBlank(&line) && !ReadField(&line, 0, RANK_COUNT - 1, &promo)) ||
        !ReadFields(&line, g_fields + SOURCE_COLUMN, ARRAYSIZE(g_fields) - SOURCE_COLUMN, v + SOURCE_COLUMN) ||
        !ReadFields(&line, g_traitFields, ARRAYSIZE(g_traitFields), t))
        return FALSE;
    g_buyable[id] = buyable != 0;
    g_promo[id] = (int)promo;           /* the rank table is built after all rows */
    row = Type(id);
    PutFields(row, g_fields, ARRAYSIZE(g_fields), v);
    /* the game's set (from the restored record) keeps the unread bytes */
    memcpy(g_traits[id], TraitsOf(g_orig[id]), BIODERM_TRAITS_SIZE);
    PutFields(g_traits[id], g_traitFields, ARRAYSIZE(g_traitFields), t);
    ptr = (DWORD)(UINT_PTR)g_traits[id];
    memcpy(row + TYPE_TRAITS, &ptr, sizeof(ptr));
    return TRUE;
}

/* the free bioderm of each rank from the promotionRank column: the game's
   table, with every type that has a row moved to its column's rank. One type
   per rank - a rank in two rows goes to the later one (logged); a type without
   a row keeps its rank unless a row takes it */
static void ApplyPromotions(void)
{
    int claimed[RANK_COUNT], id, rank;

    for (rank = 0; rank < RANK_COUNT; rank++) {
        claimed[rank] = -1;
        if (*FreeType(rank) >= 0 && g_promo[*FreeType(rank)] != NO_ROW)
            *FreeType(rank) = -1;
    }
    for (id = 0; id < BIODERM_TYPE_COUNT; id++) {
        if ((rank = g_promo[id]) < 0)
            continue;
        if (claimed[rank] >= 0)
            Log("bioderms.csv: Promotion Reward Rank %d is in the rows of types %d and %d - type %d kept, "
                "type %d gets none\r\n", rank, claimed[rank], id, id, claimed[rank]);
        claimed[rank] = id;
        *FreeType(rank) = (short)id;
    }
}

/* InitBiodermTypeCurves: curve n = {shape 2, bend = slope, x base..max ->
   y 0..100, 0 below, 100 above} */
static void BuildCurves(BYTE *row)
{
    int n;

    for (n = 0; n < SKILL_COUNT; n++) {
        const BYTE *skill = row + 0x17 + 4 * n;
        int c[8];

        c[0] = 2;
        c[1] = *(const short *)(skill + 2);
        c[2] = skill[0];
        c[3] = 0;
        c[4] = 0;
        c[5] = skill[1];
        c[6] = 100;
        c[7] = 100;
        memcpy(row + TYPE_CURVES + n * sizeof(c), c, sizeof(c));
    }
}

static long GetField(const BYTE *row, const BioField *f)
{
    return f->size == 1 ? row[f->offset] : f->size == 2 ? *(const short *)(row + f->offset)
                                                        : *(const long *)(row + f->offset);
}

/* log the fields of f that differ; returns TRUE if any did (header first) */
static BOOL LogFields(const BYTE *was, const BYTE *now, const BioField *f, int count,
                      int id, BOOL differs)
{
    int i;

    for (i = 0; i < count; i++) {
        long a = GetField(was, &f[i]), b = GetField(now, &f[i]);

        if (a == b)
            continue;
        if (!differs)
            Log("BIODERM_TYPES[%d] differs from the game's\r\n", id);
        Log("  %s: %ld -> %ld\r\n", f[i].name, a, b);
        differs = TRUE;
    }
    return differs;
}

static void LogChanges(void)
{
    int id, changed = 0;

    for (id = 0; id < BIODERM_TYPE_COUNT; id++) {
        const BYTE *row = Type(id);
        BOOL differs = LogFields(g_orig[id], row, g_fields, ARRAYSIZE(g_fields), id, FALSE);
        int was = PromotionRank(g_origFree, sizeof(short), id);
        int now = PromotionRank(FreeType(0), RANK_ENTRY_SIZE, id);

        if (g_buyable[id] != GAME_BUYABLE(id) || was != now) {
            if (!differs)
                Log("BIODERM_TYPES[%d] differs from the game's\r\n", id);
            if (g_buyable[id] != GAME_BUYABLE(id))
                Log("  Sold in BioVat: %d -> %d\r\n", GAME_BUYABLE(id), g_buyable[id]);
            if (was != now)
                Log("  Promotion Reward Rank: %d -> %d\r\n", was, now);
            differs = TRUE;
        }
        differs = LogFields(TraitsOf(g_orig[id]), TraitsOf(row), g_traitFields,
                            ARRAYSIZE(g_traitFields), id, differs);
        changed += differs;
    }
    Log("BIODERM_TYPES: %d rows differ from the game's\r\n", changed);
}

/* read one CSV from community.dll's folder, handing each data row to apply; lines
   starting with header (and '#', blank or all-separator lines) are skipped */
static void ReadCsv(HMODULE self, const char *csv, const char *header, BOOL (*apply)(const char *))
{
    char path[MAX_PATH], line[2048];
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

void BiodermTypes_Load(HMODULE self)
{
    DWORD old, oldRanks;
    int id, rank;

    /* first, so the BioVat keeps the game's list even if the rest fails */
    for (id = 0; id < BIODERM_TYPE_COUNT; id++) {
        g_buyable[id] = GAME_BUYABLE(id);
        g_promo[id] = NO_ROW;
    }

    /* the records (and their traits sets) must be where this file expects them */
    for (id = 0; id < BIODERM_TYPE_COUNT; id++) {
        DWORD addr = (DWORD)(UINT_PTR)Type(id);
        DWORD traits = *(const DWORD *)(g_haveOrig ? g_orig[id] + TYPE_TRAITS : Type(id) + TYPE_TRAITS);

        if (addr < SPAN_START || addr + BIODERM_TYPE_SIZE > SPAN_END ||
            traits < SPAN_START || traits + BIODERM_TRAITS_SIZE > SPAN_END) {
            Log("BIODERM_TYPES: type %d is not the game's record - using the game's types\r\n", id);
            return;
        }
    }
    if (!VirtualProtect((void *)SPAN_START, SPAN_END - SPAN_START, PAGE_READWRITE, &old)) {
        Log("BIODERM_TYPES: VirtualProtect failed (%lu) - using the game's types\r\n", GetLastError());
        return;
    }
    if (!VirtualProtect(RANK_TABLE, RANK_COUNT * RANK_ENTRY_SIZE, PAGE_READWRITE, &oldRanks)) {
        Log("BIODERM_TYPES: VirtualProtect failed (%lu) - using the game's types\r\n", GetLastError());
        VirtualProtect((void *)SPAN_START, SPAN_END - SPAN_START, old, &old);
        return;
    }
    if (!g_haveOrig) {
        for (id = 0; id < BIODERM_TYPE_COUNT; id++)
            memcpy(g_orig[id], Type(id), BIODERM_TYPE_SIZE);
        for (rank = 0; rank < RANK_COUNT; rank++)
            g_origFree[rank] = *FreeType(rank);
        g_haveOrig = TRUE;
    }
    /* the curves are the game's working copy: leave them, they are rebuilt
       below. The traits pointer goes back to the game's set */
    for (id = 0; id < BIODERM_TYPE_COUNT; id++)
        memcpy(Type(id), g_orig[id], TYPE_CURVES);
    for (rank = 0; rank < RANK_COUNT; rank++)
        *FreeType(rank) = g_origFree[rank];

    /* relative to community.dll's folder */
    ReadCsv(self, MOD_Bioderms ? "community\\bioderms.csv" : "community\\originals\\bioderms.csv",
            "Bioderm,", ApplyRow);
    ApplyPromotions();
    for (id = 0; id < BIODERM_TYPE_COUNT; id++)
        BuildCurves(Type(id));

    VirtualProtect(RANK_TABLE, RANK_COUNT * RANK_ENTRY_SIZE, oldRanks, &oldRanks);
    VirtualProtect((void *)SPAN_START, SPAN_END - SPAN_START, old, &old);
    LogChanges();
}
