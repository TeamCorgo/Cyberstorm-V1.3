/*
 * GetPoolString @ 0x47c350 - string `id` of a string pool (misc\strpool.c):
 * a pointer into the loaded pool, and its length in pool->len. A pool that
 * isn't loaded is, with `load` set, loaded for the call and the string
 * copied into pool->copy.
 *
 * C port of the original: same lookup, calls and errors. On top of it, the
 * weapon names: TECH_TEXT entry SLOT_TECHTXT_BASE(11) + type is
 * "name\0shortName\0", read through here by every name reader
 * (GetHercItemName, GetHercItemAltLabel, GetPoolSecondaryText and the buy
 * catalog, component lists, descriptions, unlock texts). When weapons.csv
 * renames a weapon (Weapons_Name), the entry is rebuilt with the new
 * name(s) - the other one kept from the game's - in a buffer of its own per
 * weapon, which stays put: callers keep these pointers (AddHercItemToList,
 * BuildHercBuyCatalog). Stock herc design names renamed by MOD_SimpleHercBay
 * come from SimpleHercBay_DesignName (hooks\BuildHercBuyCatalog.c), Cybrid
 * unit names from cybrid_units.csv from CybridConfigs_Name
 * (tables\CybridConfigs.c).
 */
#include "community.h"
#include <string.h>

/* the original lookup, one pool: the string or NULL */
static char *Lookup(StringPool *pool, int id, int load)
{
    const int *data = pool->data, *e;
    char *s;
    int i;

    pool->len = 0;
    if (id == 0)
        return NULL;
    if (data != NULL && data[0] <= id && id <= data[1]) {
        e = data + 6;
        if (data[5] == 0) {
            e += id - data[0];
            s = (char *)data + e[0];
            pool->len = e[1] - e[0];
            if (pool->len == 0)
                pool->len = (int)strlen(s) + 1;
            return s;
        }
        for (i = 0; i < pool->data[2]; i++, e += 2) {
            if (id == e[1]) {
                s = (char *)pool->data + e[0];
                pool->len = e[2] - e[0];
                if (pool->len == 0)
                    pool->len = (int)strlen(s) + 1;
                return s;
            }
        }
    }
    if (!load || pool->data != NULL)
        return NULL;
    if (g_resourcesOpen) {
        if (pool->file == NULL)
            ShowFatalErrorDialog(STR_STRPOOL_C, 0x3b, NULL);
        pool->data = LoadResourceFile(RESOURCE_FILES, pool->file, 1, NULL, 0);
    }
    if (pool->data == NULL)
        return NULL;
    s = Lookup(pool, id, 0);
    if (s != NULL) {
        if (pool->copy == NULL || pool->len >= pool->copySize)
            ShowFatalErrorDialog(STR_STRPOOL_C, 0x94, NULL);
        memcpy(pool->copy, s, pool->len);
        s = pool->copy;
    }
    if (pool->data != NULL) {
        FreeResourceMemory(pool->data);
        pool->data = NULL;
    }
    return s;
}

/* per weapon type: the rebuilt entry, and whether its rename was logged */
static char g_entry[GAME_WEAPON_TYPES][WEAPON_NAME_MAX + WEAPON_SHORT_NAME_MAX + 2];
static BOOL g_logged[GAME_WEAPON_TYPES];

void GetPoolString_Reset(void)
{
    memset(g_logged, 0, sizeof(g_logged));
}

/* entry `game` (the game's "name\0shortName\0", or NULL) of weapon `type`
   with weapons.csv's names; NULL = not renamed */
static char *WeaponEntry(StringPool *pool, int type, const char *game)
{
    const char *name = Weapons_Name(type, 0), *shortName = Weapons_Name(type, 1);
    const char *gameName = game != NULL ? game : "";
    const char *gameShort = gameName + strlen(gameName) + 1;
    char *e = g_entry[type];
    size_t n;

    if (name == NULL && shortName == NULL)
        return NULL;
    if (game == NULL || *gameShort == '\0')
        gameShort = gameName;          /* no short name: the readers show the full one */
    if (name == NULL)
        name = gameName;
    if (shortName == NULL)
        shortName = gameShort;
    if (game != NULL && strcmp(name, gameName) == 0 && strcmp(shortName, gameShort) == 0)
        return NULL;
    if (!g_logged[type]) {
        Log("PART_WEAPON[%d] name: \"%s\" / \"%s\" -> \"%s\" / \"%s\"\r\n",
            type, gameName, gameShort, name, shortName);
        g_logged[type] = TRUE;
    }
    n = strlen(name) + 1;
    memcpy(e, name, n);
    memcpy(e + n, shortName, strlen(shortName) + 1);
    pool->len = (int)(n + strlen(shortName) + 1);
    return e;
}

static char * __cdecl GetPoolString_Port(StringPool *pool, int id, int load)
{
    char *s = Lookup(pool, id, load), *renamed;
    int type = id - SLOT_TECHTXT_BASE(SLOT_FIRST_WEAPON);

    if ((renamed = SimpleHercBay_DesignName(pool, id)) != NULL)
        return renamed;
    if (pool == TECH_TEXT && (renamed = CybridConfigs_Name(pool, id)) != NULL)
        return renamed;

    if (pool != TECH_TEXT || id == 0 || type < 0 || type >= GAME_WEAPON_TYPES)
        return s;
    renamed = WeaponEntry(pool, type, s);
    return renamed != NULL ? renamed : s;
}

DEFINE_HOOK(GetPoolString, 0x47c350, "\x53\x56\x57\x55\x89\xE5\x8B\x5D\x14",
            GetPoolString_Port);
