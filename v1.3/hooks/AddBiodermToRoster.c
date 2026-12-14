/*
 * AddBiodermToRoster @ 0x43bced - adds a new bioderm of type `type` to the end
 * of the company's pilot roster (0x7e-byte records at +0x1323, count +0x6fbf,
 * max +0x44a): initialises it from its type (AssignBiodermTypeByIndex), which
 * names it after the type ("Tola"), makes that name unique (MakeUniqueBiodermName:
 * "Tola:2", "Tola:3", ...), bumps the count and selects the new entry (+0x6fb7).
 * Returns the new count, or 0 when the roster is full. Callers: BuyBiodermFromVat
 * (Bio Room BioVat purchase) and ApplyCompanyRankBenefits (promotion bioderms).
 *
 * MOD_BiodermCommunityNames: a bioderm bought from the BioVat is named after a random
 * entry of community\names.csv instead of its type, preferring names no one
 * in the roster has yet; once all are taken the name repeats with the game's
 * ":N" suffix. The file is read at every purchase, so it can be edited while the
 * game runs. Missing or empty file = the type name, as the original. Bioderms
 * from promotions keep the type name. Off: the original.
 *
 * names.csv: the first column of each row is the name (at most
 * BIODERM_NAME_MAX characters, longer ones are cut and logged). A first row
 * reading "Name", blank rows and '#' rows are skipped; further columns (who the
 * name honours, notes) are ignored. Double quotes around a name are dropped.
 */
#include "community.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AssignBiodermTypeByIndex    GAME_FN(0x435e43, void, (char *bioderm, int type))
#define GetBiodermName16            GAME_FN(0x4372cd, void, (const char *bioderm, char *name))
#define CopyBiodermName16           GAME_FN(0x4372b6, void, (char *bioderm, const char *name))
#define MakeUniqueBiodermName       GAME_FN(0x43bbcc, int,  (BYTE *company, const char *name, char *bioderm))

#define COMPANY_BIODERMS(c)     ((char *)(c) + 0x1323)
#define BIODERM_SIZE            0x7e
#define COMPANY_BIODERM_COUNT(c) (*(DWORD *)((c) + 0x6fbf))
#define COMPANY_BIODERM_SEL(c)  (*(DWORD *)((c) + 0x6fb7))
#define COMPANY_BIODERM_MAX(c)  (*(DWORD *)((c) + 0x44a))

/* the record's name is its first 16 bytes, copied with strncpy(16): keep a NUL */
#define BIODERM_NAME_MAX        15

/* BuyBiodermFromVat's body: the call from it returns in here */
#define BUY_FROM_VAT_START      0x40dd64
#define BUY_FROM_VAT_END        (0x40dd64 + 1277)

#define NAMES_FILE              "community\\names.csv"
#define NAMES_MAX               1024

/* true if a roster bioderm other than `self` is called `name` (":N" ignored) */
static BOOL NameTaken(BYTE *company, const char *self, const char *name)
{
    char other[17];
    char *colon;
    DWORD i;

    for (i = 0; i < COMPANY_BIODERM_COUNT(company); i++) {
        const char *b = COMPANY_BIODERMS(company) + i * BIODERM_SIZE;

        if (b == self)
            continue;
        GetBiodermName16(b, other);
        other[16] = '\0';
        if ((colon = strrchr(other, ':')) != NULL && atoi(colon + 1) != 0)
            *colon = '\0';
        if (lstrcmpiA(other, name) == 0)
            return TRUE;
    }
    return FALSE;
}

/* the first column of a CSV line, unquoted and trimmed, cut to the name size;
   FALSE for rows without a name */
static BOOL ParseName(char *line, int number, char *name)
{
    char *p = line, *end;
    size_t n;

    if (number == 1 && (BYTE)p[0] == 0xef && (BYTE)p[1] == 0xbb && (BYTE)p[2] == 0xbf)
        p += 3;                             /* UTF-8 byte order mark */
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p == '"') {
        end = strchr(++p, '"');
    } else {
        end = p + strcspn(p, ",;\r\n");
    }
    if (end == NULL)
        end = p + strcspn(p, "\r\n");
    while (end > p && (end[-1] == ' ' || end[-1] == '\t'))
        end--;
    n = (size_t)(end - p);
    if (n == 0 || p[0] == '#' || (number == 1 && n == 4 && _strnicmp(p, "Name", 4) == 0))
        return FALSE;
    if (n > BIODERM_NAME_MAX) {
        Log("%s line %d: \"%.*s\" is longer than %d characters, cut\r\n",
            NAMES_FILE, number, (int)n, p, BIODERM_NAME_MAX);
        n = BIODERM_NAME_MAX;
    }
    memcpy(name, p, n);
    name[n] = '\0';
    return TRUE;
}

/* a random name from the CSV into `name`, preferring one no other roster
   bioderm has: 1 = an unused name, 2 = all were taken, 0 = the file is
   missing or holds no names */
static int PickName(BYTE *company, const char *self, char *name)
{
    static char (*names)[BIODERM_NAME_MAX + 1];
    static BOOL seeded;
    char path[MAX_PATH], line[512];
    HMODULE module;
    FILE *f = NULL;
    int count = 0, freeCount = 0, number = 0, pick, i;

    if (!seeded) {
        srand(GetTickCount() ^ GetCurrentProcessId());
        seeded = TRUE;
    }
    if (names == NULL && (names = malloc(NAMES_MAX * sizeof(*names))) == NULL)
        return 0;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)PickName, &module);
    if (!SiblingPath(module, NAMES_FILE, path) || fopen_s(&f, path, "r") != 0) {
        Log("%s not found - the bioderm keeps its type name\r\n", NAMES_FILE);
        return 0;
    }
    while (count < NAMES_MAX && fgets(line, sizeof(line), f) != NULL)
        if (ParseName(line, ++number, names[count]))
            count++;
    fclose(f);
    if (count == 0) {
        Log("%s has no names - the bioderm keeps its type name\r\n", NAMES_FILE);
        return 0;
    }

    /* move the free names to the front, then pick among them (or among all) */
    for (i = 0; i < count; i++) {
        if (!NameTaken(company, self, names[i])) {
            char tmp[BIODERM_NAME_MAX + 1];

            memcpy(tmp, names[freeCount], sizeof(tmp));
            memcpy(names[freeCount], names[i], sizeof(tmp));
            memcpy(names[i], tmp, sizeof(tmp));
            freeCount++;
        }
    }
    pick = rand() % (freeCount > 0 ? freeCount : count);
    memcpy(name, names[pick], BIODERM_NAME_MAX + 1);
    Log("BioVat bioderm named \"%s\" (%d of %d names unused)\r\n", name, freeCount, count);
    return freeCount > 0 ? 1 : 2;
}

static DWORD __cdecl AddBiodermToRoster_Port(BYTE *company, int type)
{
    UINT_PTR from = (UINT_PTR)__builtin_return_address(0);
    char name[28], *bioderm;
    DWORD count = COMPANY_BIODERM_COUNT(company);

    if (count == COMPANY_BIODERM_MAX(company))
        return 0;
    bioderm = COMPANY_BIODERMS(company) + count * BIODERM_SIZE;
    AssignBiodermTypeByIndex(bioderm, type);
    GetBiodermName16(bioderm, name);
    name[16] = '\0';
    /* an unused CSV name is stored as is: MakeUniqueBiodermName matches
       substrings, so "Ann" would become "Ann:1" next to an "Annie" */
    if (MOD_BiodermCommunityNames && from >= BUY_FROM_VAT_START && from < BUY_FROM_VAT_END &&
        PickName(company, bioderm, name) == 1)
        CopyBiodermName16(bioderm, name);
    else
        MakeUniqueBiodermName(company, name, bioderm);
    count = COMPANY_BIODERM_COUNT(company) + 1;
    COMPANY_BIODERM_COUNT(company) = count;
    COMPANY_BIODERM_SEL(company) = count;
    return count;
}

DEFINE_HOOK(AddBiodermToRoster, 0x43bced, "\x53\x56\x83\xEC\x1C", AddBiodermToRoster_Port);
