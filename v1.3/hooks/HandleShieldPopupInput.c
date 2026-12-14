/*
 * HandleShieldPopupInput @ 0x444fbb - the battle's shield popup (SHIELD_POPUP)
 * for COMBAT's selected unit, called by UpdateBattleSim every frame. The
 * popup's own input (ProcessShieldPopupInput: dial drag, buttons) gives an
 * action; without one the keys act: '-' aims the shields forward, '=' spreads
 * them evenly. The aim is stored on the herc as an angle (+0xc9, binary angle
 * >> 24) and radius (+0xca, 0..48) and DistributeShieldStrength turns it into
 * the six sides' shares: the sides farthest from the aim point get the most,
 * so the forward preset stores the rear (0x80 = 180 deg, relative to facing).
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_ShieldsForwardBias is on. The forward preset ('-', or the popup action
 * that shares it) then uses COMMUNITY_ShieldsForwardBias as its radius instead of
 * the game's 24 (half the dial's 48): 0 spreads the shields evenly, 48 is the
 * strongest forward bias a drag on the dial can give. Split of the shield
 * total, front / front sides / rear sides / rear:
 *     0: 16.7 / 16.7 / 16.7 / 16.7 %
 *    24: 27.6 / 22.2 / 11.2 /  5.7 %  (the game's)
 *    48: 32.7 / 24.5 /  8.8 /  0.7 %
 * Network games send the stored radius (QueueActionShieldAim), so the other
 * players see the same split.
 *
 * Shields_ApplyLandingBias is MOD_ShieldsBiasOnLanding's half, called by
 * hooks\CreateUnitActorAtCell.c when a herc lands.
 *
 * The Herc Carrier is left out of both: its '-' keeps the game's 24 and it
 * lands with centred shields (Shields_BiasApplies).
 */
#include "community.h"

#define COMBAT_SELECTED(c)  (*(BYTE **)((BYTE *)(c) + 0x038))   /* selected unit */
#define COMBAT_NETWORK(c)   (*(int *)((BYTE *)(c) + 0x2c2))     /* network game */

#define UNIT_HERC(u)        (*(BYTE **)((u) + 0x18))
#define UNIT_FACING(u)      ((u)[0x26])

#define HERC_SHIELD_ANGLE(h)  ((h)[0xc9])                       /* aim angle >> 24 */
#define HERC_SHIELD_RADIUS(h) ((h)[0xca])                       /* aim radius, 0 = even */

/* ProcessShieldPopupInput result - 1 */
#define SHIELD_EQUALIZE     1   /* also '=' */
#define SHIELD_REDISTRIBUTE 2
#define SHIELD_FORWARD      4   /* also '-' */

#define SCAN_MINUS          0x0c
#define SCAN_EQUALS         0x0d

#define SOUND_SHIELD_SET    9
#define VOICE_SHIELDS_EVEN  0xd2
#define HEX_ANGLE           0x2aaaaabc                          /* one hex side, binary angle */
#define FORWARD_ANGLE       0x80                                /* stored angle: rear = front reinforced */
#define FORWARD_RADIUS      0x18
#define SHIELD_RADIUS_MAX   0x30

/* network game: tell the other players the selected herc's new aim */
static void SendShieldAim(void)
{
    BYTE *unit = COMBAT_SELECTED(COMBAT);
    BYTE *herc = UNIT_HERC(unit);

    if (COMBAT_NETWORK(COMBAT) && IsCurrentPlayerLocal(COMBAT))
        QueueActionShieldAim(NET_ACTION_QUEUE, unit, HERC_SHIELD_ANGLE(herc), HERC_SHIELD_RADIUS(herc));
}

/* MOD_ShieldsForwardBias is on and `herc` isn't the Herc Carrier */
BOOL Shields_BiasApplies(void *herc)
{
    return MOD_ShieldsForwardBias && GetHercChassisId(herc) != CHASSIS_HERC_CARRIER;
}

/* MOD_ShieldsForwardBias + MOD_ShieldsBiasOnLanding: a herc that just landed
   (RecalcHercStats centred its shields) starts with the forward preset */
void Shields_ApplyLandingBias(void *herc)
{
    BYTE *h = herc;

    HERC_SHIELD_ANGLE(h) = FORWARD_ANGLE;
    HERC_SHIELD_RADIUS(h) = (BYTE)COMMUNITY_ShieldsForwardBias;
    DistributeShieldStrength(h, 0);     /* the facing argument is unused */
}

static void __cdecl HandleShieldPopupInput_Port(Combat *combat)
{
    int action = ProcessShieldPopupInput(SHIELD_POPUP) - 1;
    BYTE *unit, *herc;
    int facing, angle, v[2];
    DWORD radius;

    if (action < 0) {
        if (g_keyScan == SCAN_MINUS)
            action = SHIELD_FORWARD;
        else if (g_keyScan == SCAN_EQUALS)
            action = SHIELD_EQUALIZE;
        else
            return;
    }
    unit = COMBAT_SELECTED(combat);
    herc = UNIT_HERC(unit);
    facing = UNIT_FACING(unit);

    switch (action) {
    case SHIELD_EQUALIZE:
        StartSoundEffect(SOUND_SHIELD_SET, NULL);
        PlayVoiceMessage(VOICE_SHIELDS_EVEN, 0);
        v[0] = v[1] = 0;
        angle = VectorAngle(v) + g_shieldPopupFacing * HEX_ANGLE;
        radius = Math_IntegerSqrt(v[0] * v[0] + v[1] * v[1]);
        if ((int)radius > SHIELD_RADIUS_MAX)
            radius = SHIELD_RADIUS_MAX;
        if (g_shieldSnapKey)
            angle = AngleToHexDirection(angle) * HEX_ANGLE;
        HERC_SHIELD_ANGLE(UNIT_HERC(COMBAT_SELECTED(COMBAT))) = (BYTE)((DWORD)angle >> 24);
        HERC_SHIELD_RADIUS(UNIT_HERC(COMBAT_SELECTED(COMBAT))) = (BYTE)radius;
        g_shieldPopupFlags &= ~1;
        DistributeShieldStrength(herc, facing);
        DrawShieldPopup(SHIELD_POPUP);
        SendShieldAim();
        break;

    case SHIELD_REDISTRIBUTE:
        DistributeShieldStrength(herc, facing);
        DrawShieldPopup(SHIELD_POPUP);
        break;

    case SHIELD_FORWARD:
        StartSoundEffect(SOUND_SHIELD_SET, NULL);
        HERC_SHIELD_ANGLE(herc) = FORWARD_ANGLE;
        HERC_SHIELD_RADIUS(herc) = (BYTE)(Shields_BiasApplies(herc) ? COMMUNITY_ShieldsForwardBias : FORWARD_RADIUS);
        DistributeShieldStrength(herc, facing);
        DrawShieldPopup(SHIELD_POPUP);
        SendShieldAim();
        g_shieldPopupFlags &= ~1;
        break;
    }
}

DEFINE_HOOK(HandleShieldPopupInput, 0x444fbb, "\x53\x56\x57\x83\xEC\x0C\x68\xE4\x1E\x4D\x00",
            HandleShieldPopupInput_Port);
