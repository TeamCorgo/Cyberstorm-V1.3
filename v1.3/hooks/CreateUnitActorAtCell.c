/*
 * CreateUnitActorAtCell @ 0x456d80 - adds a unit (at most UNIT_MAX) for
 * `player` driving `herc` with `pilot`: clears the next g_units entry, rolls
 * its random byte, finds a free hex near `colRow` big enough for its
 * footprint (+ `extra` - 1), places it there with sprite type `spriteType`
 * (0 = the herc's chassis id), a random facing and the player's team colour.
 * Returns the unit, or NULL when the table is full. Called by
 * DeployBattleForces, SetupHotseatBattle, SpawnActorFromTemplate and
 * HandleActorSpawnMessage.
 *
 * C port of the original: same calls, order and arguments, with one change:
 * the sprite type goes through HercChassis_SpriteType (tables\HercChassis.c,
 * the sprite column of chassis.csv), so a chassis can use another
 * chassis's art, footprint and animation setup. Without a changed sprite
 * column that's the identity - the game's behaviour.
 *
 * MOD_ShieldsBiasOnLanding (with MOD_ShieldsForwardBias): a human player's
 * herc starts with its shields biased forward (Shields_ApplyLandingBias)
 * instead of the centred aim RecalcHercStats gives it. Single player and
 * hotseat only: in a network game the other machines rebuild the herc from
 * its spawn message with a centred aim, so they would disagree. The Herc
 * Carrier always lands centred.
 */
#include "community.h"
#include <string.h>

/* g_units entry (UNIT_SIZE bytes) fields the original sets */
#define UNIT_ID(u)          (*(int *)((u) + 0x00))
#define UNIT_04(u)          (*(int *)((u) + 0x04))
#define UNIT_PLAYER(u)      (*(int *)((u) + 0x08))
#define UNIT_HERC(u)        (*(void **)((u) + 0x18))
#define UNIT_PILOT(u)       (*(void **)((u) + 0x1c))
#define UNIT_SPRITE(u)      ((u) + 0x20)
#define UNIT_POS(u)         ((int *)((u) + 0x32))
#define UNIT_FACING(u)      (*(DWORD *)((u) + 0x46))
#define UNIT_RANDOM(u)      (*(BYTE *)((u) + 0x57))
#define UNIT_TEAMCOLOR(u)   (*(BYTE *)((u) + 0x5a))

#define PLAYER_UNIT(p)      (*(int *)((p) + 0x0c))    /* last unit added */
#define PLAYER_TEAMCOLOR(p) (*(BYTE *)((p) + 0xb4))

#define COMBAT_NETWORK(c)   (*(int *)((BYTE *)(c) + 0x2c2))
#define COMBAT_PLAYER_TYPE_OF(c, id) (*(int *)((BYTE *)(c) + ((id) - 1) * 0xbc + 0x2de))
#define PLAYER_HUMAN        1

#define FACING_STEP         0x2aaaaabc                /* one hex side, 60 degrees */
#define FREE_CELL_RADIUS    0x20

static BYTE *__cdecl CreateUnitActorAtCell_Port(int player, void *herc, void *pilot,
                                                const int *colRow, int extra, int spriteType)
{
    BYTE *unit, *rec;
    HexRange range;
    int id, hex, need;

    if (g_unitCount >= UNIT_MAX)
        return NULL;
    id = ++g_unitCount;
    unit = GetActorById(id);
    if (unit == NULL)
        ShowFatalErrorDialog(STR_ACTORADD_C, 0x5a, NULL);
    memset(unit, 0, UNIT_SIZE);
    UNIT_04(unit) = -1;
    unit[0x87] = 0;
    unit[0x88] = 1;                 /* pilot alive */
    unit[0x8a] = 1;
    unit[0x8b] = 1;
    unit[0x8e] = 0xff;              /* weapon mask: all */
    UNIT_ID(unit) = id;
    UNIT_PLAYER(unit) = player;
    UNIT_HERC(unit) = herc;
    UNIT_PILOT(unit) = pilot;
    UNIT_RANDOM(unit) = (BYTE)(LFSR_Advance(g_spawnRng) % 100);
    rec = GetPlayerRecord(COMBAT, player);
    PLAYER_UNIT(rec) = id;

    if (spriteType == 0)
        spriteType = GetHercChassisId(herc);
    spriteType = HercChassis_SpriteType(spriteType);     /* the one change */

    need = SPRITE_FOOTPRINT(spriteType) + extra - 1;
    RecalcHercStats(herc);
    if (Shields_BiasApplies(herc) && MOD_ShieldsBiasOnLanding && !COMBAT_NETWORK(COMBAT) &&
        COMBAT_PLAYER_TYPE_OF(COMBAT, player) == PLAYER_HUMAN)
        Shields_ApplyLandingBias(herc);
    hex = Iso_HitTestTile(HEX_MAP, colRow);
    if (hex == 0)
        ShowFatalErrorDialog(STR_ACTORADD_C, 0x73, NULL);
    if (g_hexOccupant[hex * 2] != 0) {
        /* taken: the nearest free hex the unit fits on */
        g_freeCellNeed = need;
        g_freeCellFound = 0;
        HexRange_InitStruct(&range, HEX_MAP, FREE_CELL_RADIUS);
        HexRange_SetCenter(&range, hex);
        HexRange_ForEach(&range, FIND_FREE_CELL);
        hex = g_freeCellFound;
        if (hex == 0)
            ShowFatalErrorDialog(STR_ACTORADD_C, 0x8c, NULL);
    }
    HexCoord_ToScreenOffset(HEX_MAP, UNIT_POS(unit), hex);
    InitSprite(UNIT_SPRITE(unit), 1, (short)spriteType, 99, 0);
    SetSpriteState(UNIT_SPRITE(unit), 1);                 /* standing */
    UNIT_FACING(unit) = (LFSR_Advance(g_spawnRng) % 6) * FACING_STEP;
    UpdateActorCellOccupancy(UNIT_SPRITE(unit), UNIT_ID(unit));
    UNIT_TEAMCOLOR(unit) = PLAYER_TEAMCOLOR(rec);
    return unit;
}

DEFINE_HOOK(CreateUnitActorAtCell, 0x456d80, "\x53\x56\x57\x55\x83\xEC\x2C\x8B\x6C\x24\x40",
            CreateUnitActorAtCell_Port);
