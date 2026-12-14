/*
 * BuildHercBuyCatalog @ 0x441456 - the Herc Buy list (BuildHercBuyList): every
 * stock design (g_aUnitConfigsType11to18, 0x49e9b8) whose fitted parts are all
 * unlocked for the company, then every saved custom design (list at company
 * +0x70d3). Returns the 0x19-byte row table (also kept in 0x4c9338) and
 * *count; the company's +0x70cf gets the count too (PurchaseHercDesign reads
 * it). Rows: +0 name, +4 second text, +8 price, +0xc chassis id, +0xd spare
 * power, +0x11 speed rating, +0x15 stock design index, or -1-n for the n'th
 * custom design.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_SimpleHercBay is on: only the stock designs in SHOWN_DESIGNS (the
 * eight "<chassis>: Base" designs, Shadow to Juggernaut) can be listed, still
 * only once their parts are unlocked; the rest are left out, as if locked.
 * They can still be owned (the new-company starter force in
 * SetCompanyGameMode is designs 0 Fast Shadow and 3 Seiki SunFire). The eight
 * are shown without ": Base" (SimpleHercBay_DesignName, read through
 * hooks\GetPoolString.c), and a herc bought from one gets that name.
 *
 * MOD_SimpleHercBay also changes stock designs themselves (SimpleHercBay_Apply,
 * patched in the game's table, so the buy list, its price and the bought herc
 * all agree): Shadow and Remora get the rank 0 battery and targeting
 * computer, so they are on sale from the start.
 */
#include "community.h"
#include <string.h>

#define DESIGNS             ((BYTE *)0x49e9b8)      /* g_aUnitConfigsType11to18, nameId 0 ends it */
#define DESIGN_SIZE         0x2f
#define DESIGN_NAME_ID(d)   (*(int *)(d))           /* TECH_TEXT id */
#define DESIGN_ITEMS(d)     ((d) + 0x18)            /* item id per slot, [0] = chassis */
#define HERC_SLOTS          0x17
#define CHASSIS_HAS_SLOT(c, s) (HERC_CHASSIS[(c) * HERC_CHASSIS_SIZE + 0x1b + (s) * 0x1a] != 0)

#define CUSTOM_NEXT(d)      (*(BYTE **)((d) + 0x28))
#define CUSTOM_ITEMS(d)     ((d) + 0x11)
#define COMPANY_CUSTOMS(c)  (*(BYTE **)((BYTE *)(c) + 0x70d3))
#define COMPANY_LISTCOUNT(c) (*(int *)((BYTE *)(c) + 0x70cf))

#define ROW_SIZE            0x19
#define g_hercBuyRows       GAME_VAR(0x4c9338, BYTE *)
#define g_hercBuyRowsUnset  GAME_VAR(0x4941d8, int)    /* 1 until the first list: nothing to free */
#define HERC_DESC_TEXT      ((StringPool *)0x511e18)   /* pool unidentified (also read by
                                                          BuildHercItemDescription) */
#define HERC_RECORD_SIZE    0x10b

#define IsItemUnlocked          GAME_FN(0x43d152, BOOL, (void *company, int bit))
#define GetPoolSecondaryText    GAME_FN(0x47c4f0, char *, (StringPool *pool, int id, int load))
#define CrtOperatorDeleteArray  GAME_FN(0x47e044, void, (void *block))
#define HeapAllocWrapper        GAME_FN(0x47eb98, void *, (UINT size))
#define CreateHercFromTemplate  GAME_FN(0x439df6, void, (char *herc, void *design, char *name))
#define SumHercPartsResaleValue GAME_FN(0x43ce5d, int, (void *company, char *herc))
#define CalcHercSparePower      GAME_FN(0x439218, int, (char *herc))
#define CalcHercSpeedRating     GAME_FN(0x4392a8, int, (char *herc))

/* the only stock designs MOD_SimpleHercBay keeps in the list (rows of DESIGNS) */
static const int SHOWN_DESIGNS[] = {
    15,     /* Shadow: Base */
    16,     /* Remora: Base */
    17,     /* Sensei: Base */
    18,     /* Ogre: Base */
    19,     /* Giant: Base */
    20,     /* Demon: Base */
    21,     /* Reaper: Base */
    22,     /* Juggrnt: Base */
};

/* stock design renames while MOD_SimpleHercBay is on: TECH_TEXT name id ->
   pool entry ("name\0shortName\0"; an empty short name shows the name) */
#define NAME(id, s)     { id, s "\0", sizeof(s "\0") }
static const struct {
    int         id;
    const char *entry;
    int         len;
} DESIGN_NAMES[] = {
    NAME(0x66, "Shadow"),       /* design 15, was "Shadow: Base" */
    NAME(0x68, "Remora"),       /* design 16, was "Remora: Base" */
    NAME(0x6a, "Sensei"),      /* design 17, was "Sensei: Base" */
    NAME(0x6c, "Ogre"),         /* design 18, was "Ogre: Base" */
    NAME(0x6e, "Giant"),        /* design 19, was "Giant: Base" */
    NAME(0x70, "Demon"),        /* design 20, was "Demon: Base" */
    NAME(0x72, "Reaper"),       /* design 21, was "Reaper: Base" */
    NAME(0x74, "Juggernaut"),   /* design 22, was "Juggrnt: Base" */
};

/* stock design part changes: design, slot, item id while MOD_SimpleHercBay is on */
static const struct {
    int  design, slot;
    BYTE item;
} DESIGN_PARTS[] = {
    { 15, 6, 1 },   /* Shadow: Chemical Storage 108 (rank 1) -> Impr. Chemical Storage 120 (rank 0) */
    { 15, 9, 1 },   /* Shadow: Bertrand-Altase TComp (rank 1) -> Lock-On 100 (rank 0) */
    { 16, 6, 1 },   /* Remora: Chemical Storage 108 (rank 1) -> Impr. Chemical Storage 120 (rank 0) */
    { 16, 9, 1 },   /* Remora: Bertrand-Altase TComp (rank 1) -> Lock-On 100 (rank 0) */
};
#define DESIGN_PART_COUNT   (int)(sizeof(DESIGN_PARTS) / sizeof(DESIGN_PARTS[0]))

void SimpleHercBay_Apply(void)
{
    static BYTE game[DESIGN_PART_COUNT];
    static BOOL saved;
    int i;
    BYTE *item;

    for (i = 0; i < DESIGN_PART_COUNT; i++) {
        item = DESIGN_ITEMS(DESIGNS + DESIGN_PARTS[i].design * DESIGN_SIZE) + DESIGN_PARTS[i].slot;
        if (!saved)
            game[i] = *item;
        *item = MOD_SimpleHercBay ? DESIGN_PARTS[i].item : game[i];
    }
    saved = TRUE;
}

char *SimpleHercBay_DesignName(StringPool *pool, int id)
{
    int i;

    if (!MOD_SimpleHercBay || pool != TECH_TEXT)
        return NULL;
    for (i = 0; i < (int)(sizeof(DESIGN_NAMES) / sizeof(DESIGN_NAMES[0])); i++) {
        if (DESIGN_NAMES[i].id == id) {
            pool->len = DESIGN_NAMES[i].len;
            return (char *)DESIGN_NAMES[i].entry;
        }
    }
    return NULL;
}

static BOOL IsDesignHidden(int design)
{
    int i;

    if (!MOD_SimpleHercBay)
        return FALSE;
    for (i = 0; i < (int)(sizeof(SHOWN_DESIGNS) / sizeof(SHOWN_DESIGNS[0])); i++)
        if (SHOWN_DESIGNS[i] == design)
            return FALSE;
    return TRUE;
}

/* every part fitted to a slot the chassis has is unlocked */
static BOOL AreDesignPartsUnlocked(void *company, const BYTE *items)
{
    int slot;

    for (slot = 0; slot < HERC_SLOTS; slot++)
        if (CHASSIS_HAS_SLOT(items[0], slot) && items[slot] != 0 &&
            !IsItemUnlocked(company, items[slot] + SLOT_TECHTXT_BASE(slot)))
            return FALSE;
    return TRUE;
}

static BOOL IsDesignListed(void *company, int design)
{
    return !IsDesignHidden(design) &&
           AreDesignPartsUnlocked(company, DESIGN_ITEMS(DESIGNS + design * DESIGN_SIZE));
}

static void FillRowStats(BYTE *row, void *company, char *herc)
{
    *(int *)(row + 8) = SumHercPartsResaleValue(company, herc);
    *(int *)(row + 0xd) = CalcHercSparePower(herc);
    *(int *)(row + 0x11) = CalcHercSpeedRating(herc);
}

/* how many rows the Herc Buy list would have for company */
int HercBuyCatalog_Count(void *company)
{
    int n = 0, design;
    BYTE *d;

    for (design = 0; DESIGN_NAME_ID(DESIGNS + design * DESIGN_SIZE) != 0; design++)
        if (IsDesignListed(company, design))
            n++;
    for (d = COMPANY_CUSTOMS(company); d != NULL; d = CUSTOM_NEXT(d))
        n++;
    return n;
}

static BYTE *__cdecl BuildHercBuyCatalog_Port(void *company, int *count)
{
    char herc[HERC_RECORD_SIZE + 1];
    BYTE custom[DESIGN_SIZE];
    int stock = 0, customs = 0, listed = 0, design, n;
    BYTE *d, *row;

    *count = 0;
    for (design = 0; DESIGN_NAME_ID(DESIGNS + design * DESIGN_SIZE) != 0; design++)
        if (IsDesignListed(company, design))
            stock++;
    for (d = COMPANY_CUSTOMS(company); d != NULL; d = CUSTOM_NEXT(d))
        customs++;
    *count = stock + customs;
    if (*count == 0)
        return NULL;

    COMPANY_LISTCOUNT(company) = *count;
    if (g_hercBuyRowsUnset == 0)
        CrtOperatorDeleteArray(g_hercBuyRows);
    else
        g_hercBuyRowsUnset = 0;
    g_hercBuyRows = HeapAllocWrapper((*count + 1) * ROW_SIZE);
    memset(g_hercBuyRows, 0, (*count + 1) * ROW_SIZE);

    for (design = 0; DESIGN_NAME_ID(DESIGNS + design * DESIGN_SIZE) != 0; design++) {
        d = DESIGNS + design * DESIGN_SIZE;
        if (listed >= *count || !IsDesignListed(company, design))
            continue;
        row = g_hercBuyRows + listed * ROW_SIZE;
        *(char **)row = GetPoolSecondaryText(TECH_TEXT, DESIGN_NAME_ID(d), 1);
        *(char **)(row + 4) = GetPoolString(HERC_DESC_TEXT, DESIGN_NAME_ID(d), 1);
        row[0xc] = DESIGN_ITEMS(d)[0];
        *(int *)(row + 0x15) = design;
        CreateHercFromTemplate(herc, d, NULL);
        FillRowStats(row, company, herc);
        listed++;
    }

    n = 1;
    for (d = COMPANY_CUSTOMS(company); d != NULL; d = CUSTOM_NEXT(d)) {
        row = g_hercBuyRows + listed * ROW_SIZE;
        *(BYTE **)row = d;                              /* its name is the record's first bytes */
        *(char **)(row + 4) = GetPoolString(SHELL_TEXT, 0x96, 1);
        row[0xc] = CUSTOM_ITEMS(d)[0];
        *(int *)(row + 0x15) = -n;
        memcpy(DESIGN_ITEMS(custom), CUSTOM_ITEMS(d), HERC_SLOTS);
        CreateHercFromTemplate(herc, custom, (char *)d);
        FillRowStats(row, company, herc);
        listed++;
        n++;
    }
    return g_hercBuyRows;
}

DEFINE_HOOK(BuildHercBuyCatalog, 0x441456, "\x53\x56\x57\x55\x81\xEC\x88\x02\x00\x00",
            BuildHercBuyCatalog_Port);
