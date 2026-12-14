/*
 * Combat_ApplyAreaDamage @ 0x45ca10 - damages every hex within the weapon's
 * blast radius around `impactHex`, called by Combat_FireWeapon after the
 * attack animation (hit, or a miss with an area weapon). Fills AREA_DAMAGE
 * (positions, bearing, range falloff, the weapon's sound set) and runs the game's
 * per-hex callback AREA_DAMAGE_HEX over the range; a casualty it reports goes
 * to Combat_ProcessPilotCasualty. Nothing happens without a unit on
 * `shooterHex`.
 * C port of the original: same calls, order and arguments, except while
 * MOD_MissesHitWhereTheyLand is on: a one-ring weapon without missExplodes
 * (lasers, guns: their misses damage only by the mod) landing on an empty
 * hex plays no hit sound - the callback plays it at the centre whatever is
 * there, and with one ring nothing else in it reads the sound set.
 */
#include "community.h"

static void __cdecl Combat_ApplyAreaDamage_Port(Combat *combat, int impactHex, int shooterHex,
                                                const Weapon *weapon)
{
    AreaDamage *ad = AREA_DAMAGE;
    HexRange range;
    DWORD dist;
    int dx, dy, center;

    UNREFERENCED_PARAMETER(combat);

    if (impactHex == 0 || shooterHex == 0)
        return;

    HexCoord_ToScreenOffset(HEX_MAP, ad->shooterPos, shooterHex);
    IndexToHexCoord(HEX_MAP, ad->shooterCoord, shooterHex);
    HexCoord_ToScreenOffset(HEX_MAP, ad->impactPos, impactHex);
    IndexToHexCoord(HEX_MAP, ad->impactCoord, impactHex);

    ad->weapon = weapon;
    ad->baseWeapon = &WEAPON_STATS[weapon->type];
    ad->sound = WEAPON_SOUNDS[weapon->type];
    ad->shooter = Combat_GetEntryByMapIndex(shooterHex);
    ad->casualty = NULL;
    ad->_38 = 0;
    ad->bearing = Vec2_ComputeBearing(ad->impactPos, ad->shooterPos);
    ad->_5c = 0;
    ad->result[0] = 0;
    ad->result[1] = 0;

    if (ad->shooter == NULL)
        return;

    /* damage drops with the shot's range, never below 10% */
    dx = ad->shooterPos[0] - ad->impactPos[0];
    dy = ad->shooterPos[1] - ad->impactPos[1];
    dist = (Math_IntegerSqrt((DWORD)dy * dy + (DWORD)dx * dx) + 100) / 1000;
    ad->damagePct = Math_LerpClamp(weapon->falloffStart, 100, weapon->falloffEnd, 0, (int)dist);
    if (ad->damagePct < 10)
        ad->damagePct = 10;

    center = Iso_HitTestTile(HEX_MAP, ad->impactCoord);
    HexRange_InitStruct(&range, HEX_MAP, weapon->blast - 1);
    HexRange_SetCenter(&range, center);
    if (weapon->blast < 1 || weapon->blast > 4)
        ShowFatalErrorDialog(STR_APPLY_C, 0x1bf, NULL);
    if (MOD_MissesHitWhereTheyLand && weapon->blast < 2 && !weapon->missExplodes &&
        center != 0 && g_hexOccupant[center * 2] <= 0)
        ad->sound = NULL;
    HexRange_ForEach(&range, AREA_DAMAGE_HEX);

    if (ad->casualty != NULL && ad->result[1] != 0)
        Combat_ProcessPilotCasualty(COMBAT, ad->casualty, NULL, 0x4b7);
}

DEFINE_HOOK(Combat_ApplyAreaDamage, 0x45ca10, "\x53\x56\x57\x83\xEC\x28\x8B\x7C\x24\x3C",
            Combat_ApplyAreaDamage_Port);
