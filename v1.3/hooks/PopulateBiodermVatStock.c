/*
 * PopulateBiodermVatStock @ 0x43c17c - rebuilds the BioVat stock (+0x452,
 * count +0x131b) of bioderm types the company may buy. Callers: ResetCompany,
 * UnlockItemsForRank (each rank up) and EnterBiodermVatMode (each visit).
 *
 * The game considers types 0-19, or all 30 with the extended list (+0x131f:
 * multiplayer, hotseat and a debug command). A considered type is offered when
 * company rank >= its vatRank, its item (0x33 + type) is unlocked, the game is
 * multiplayer / hotseat, or it is an extended type (20-29); an offered type is
 * marked unlocked. Selection goes back to entry 1.
 *
 * Port: the single player list is every type with bioderms.csv's buyable
 * column set (tables\BiodermTypes.c; the game's 0-19 when unchanged), offered
 * by the same rules. The extended list is the game's, unchanged.
 */
#include "community.h"

#define AssignBiodermTypeByIndex    GAME_FN(0x435e43, void, (BYTE *bioderm, int type))

#define COMPANY_GAME_MODE(c)        (*(DWORD *)((c) + 0x426))
#define COMPANY_RANK(c)             (*(BYTE *)((c) + 0x43e))
#define COMPANY_VAT_STOCK(c)        ((c) + 0x452)
#define COMPANY_VAT_SEL(c)          (*(DWORD *)((c) + 0x1317))
#define COMPANY_VAT_COUNT(c)        (*(DWORD *)((c) + 0x131b))
#define COMPANY_EXTENDED_TYPES(c)   (*(DWORD *)((c) + 0x131f))
#define COMPANY_UNLOCKED(c)         ((c) + 0x6fc7)
#define BIODERM_SIZE                0x7e
#define VAT_RANK                    0x99    /* BiodermType bVatRank */
#define FIRST_BIODERM_ITEM          0x33    /* unlock bit of type 0 */
#define STANDARD_TYPES              20

static void __cdecl PopulateBiodermVatStock_Port(BYTE *company)
{
    BOOL extended = COMPANY_EXTENDED_TYPES(company) != 0;
    BOOL multiplayer = COMPANY_GAME_MODE(company) == 2 || COMPANY_GAME_MODE(company) == 3;
    int type;

    COMPANY_VAT_COUNT(company) = 0;
    for (type = 0; type < BIODERM_TYPE_COUNT; type++) {
        int bit = FIRST_BIODERM_ITEM + type;
        BYTE *unlocked = COMPANY_UNLOCKED(company) + bit / 8;

        if (!extended && !BiodermTypes_Buyable(type))
            continue;
        if (COMPANY_RANK(company) < BIODERM_TYPES[type][VAT_RANK] && !(*unlocked >> bit % 8 & 1) &&
            !multiplayer && !(extended && type >= STANDARD_TYPES))
            continue;
        AssignBiodermTypeByIndex(COMPANY_VAT_STOCK(company) + COMPANY_VAT_COUNT(company) * BIODERM_SIZE, type);
        COMPANY_VAT_COUNT(company)++;
        *unlocked |= (BYTE)(1 << bit % 8);
    }
    COMPANY_VAT_SEL(company) = 1;
}

DEFINE_HOOK(PopulateBiodermVatStock, 0x43c17c, "\x53\x56\x57\x55\x83\xEC\x04", PopulateBiodermVatStock_Port);
