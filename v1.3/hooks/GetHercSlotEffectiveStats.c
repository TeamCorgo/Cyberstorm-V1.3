/*
 * GetHercSlotEffectiveStats @ 0x43b044 - the item record of herc slot `slot`
 * with its stats scaled to the slot's effectiveness % (GetHercSlotEffectiveness:
 * condition x the planet's per-slot factor, WorldRecord.aSlotFactor). Returns the
 * catalog row itself when the slot is at 100% and isn't drive, shield or sensor
 * (the slots the amplifier devices boost); otherwise copies the row into `buf`
 * and scales it there:
 *   2 drive       speed +0x1b: amplifier (Overdrive Node), then the worst of
 *                 drive / left leg / right leg effectiveness
 *   5 reactor     +0x1b          6 battery  +0x1b, +0x1f
 *   7 shield      +0x27 scaled, +0x23 amplifier (Shield Amplification Crystal)
 *   8 sensor      range +0x1f: amplifier (Sensor Amplifier), then scaled, at
 *                 least 3; +0x1b scaled
 *   9 targeting   +0x1b, +0x1f, +0x23    10 life support  +0x1b .. +0x27
 *   11-18 weapons the fields picked by the damage flags +0x2a
 *   0, 1, 3, 4, 19+  copied, not scaled
 *
 * C port of the original: same calls, order and rounding, except while
 * MOD_SensorAmpAlwaysPlusOne is on and the planet's sensor factor is 0% (only
 * Charon, S3P2). The original adds the sensor amplifiers before scaling, so
 * there they are wiped out: (range + 1) x 0% -> raised to the minimum 3. With
 * the switch on, on such a planet the range is scaled and raised to 3 first and
 * the amplifiers add after (3 + 1 per switched-on, working Sensor Amplifier),
 * as long as the sensor itself still works (condition above its failsAt). Every
 * other planet keeps the original math.
 */
#include "community.h"

#define ApplyHercAccessoryModifier  GAME_FN(0x43ad4f, int, (void *herc, int slot, int value))

/* g_aSlotTables row size (0x14-byte entries, +4) */
#define SLOT_ROW_SIZE(slot)     GAME_VAR(0x493d94 + (slot) * 0x14 + 4, int)

#define SLOT_DRIVE      2
#define SLOT_LEG_L      3
#define SLOT_LEG_R      4
#define SLOT_REACTOR    5
#define SLOT_SHIELD     7
#define SLOT_SENSOR     8
#define SLOT_LIFE       10
#define SLOT_LAST_WEAPON 18
#define AMPLIFIED_SLOTS ((1 << SLOT_DRIVE) | (1 << SLOT_SHIELD) | (1 << SLOT_SENSOR))
#define SENSOR_MIN_RANGE 3

/* this planet's sensor %, g_WorldRecord.aSlotFactor[8] (WORLDS.DAT; 0 = Charon, S3P2) */
#define WORLD_SENSOR_FACTOR     GAME_VAR(0x4c924e + SLOT_SENSOR, BYTE)

#define HERC_SLOT_CONDITION(h, slot)  (((BYTE *)(h))[(slot) * 8 + 0x13])
#define CYBRID_MIN_CONDITION    30
#define CHASSIS_LAST_CYBRID     0x11                  /* Nihilus */

#define FIELD(b, off)   (*(int *)((b) + (off)))
#define SFIELD(b, off)  (*(signed char *)((b) + (off)))

/* value x eff %, rounded */
static int Scale(int value, int eff)
{
    return (value * eff + 50) / 100;
}

static void ScaleField(BYTE *buf, int off, int eff)
{
    FIELD(buf, off) = Scale(FIELD(buf, off), eff);
}

static void ScaleByte(BYTE *buf, int off, int eff)
{
    SFIELD(buf, off) = (signed char)Scale(SFIELD(buf, off), eff);
}

/* the sensor itself works: condition (Cybrids at least 30, as in
   GetHercSlotEffectiveness) above the row's failsAt (+7), whatever the planet */
static BOOL SensorWorks(void *herc, const BYTE *row)
{
    int condition = HERC_SLOT_CONDITION(herc, SLOT_SENSOR);
    int chassis;

    if (condition < CYBRID_MIN_CONDITION) {
        chassis = GetHercChassisId(herc);
        if (chassis >= CHASSIS_VERMINUS && chassis <= CHASSIS_LAST_CYBRID)
            condition = CYBRID_MIN_CONDITION;
    }
    return condition > row[7];
}

static int SensorRange(void *herc, const BYTE *row, int range, int eff)
{
    if (MOD_SensorAmpAlwaysPlusOne && WORLD_SENSOR_FACTOR == 0) {
        range = Scale(range, eff);
        if (range < SENSOR_MIN_RANGE)
            range = SENSOR_MIN_RANGE;
        if (SensorWorks(herc, row))
            range = ApplyHercAccessoryModifier(herc, SLOT_SENSOR, range);
        return range;
    }
    range = Scale(ApplyHercAccessoryModifier(herc, SLOT_SENSOR, range), eff);
    return range < SENSOR_MIN_RANGE ? SENSOR_MIN_RANGE : range;
}

static const Weapon *__cdecl GetHercSlotEffectiveStats_Port(void *herc, unsigned slot, BYTE *buf)
{
    BYTE *row = GetHercSlotItemRecord(herc, slot, -1);
    int eff = GetHercSlotEffectiveness(herc, slot);
    int legL, legR;
    BYTE flags;

    if (eff == 100 && ((1u << (slot & 0x1f)) & AMPLIFIED_SLOTS) == 0)
        return (const Weapon *)row;
    memcpy(buf, row, SLOT_ROW_SIZE(slot));

    if (slot == SLOT_DRIVE) {
        legL = GetHercSlotEffectiveness(herc, SLOT_LEG_L);
        legR = GetHercSlotEffectiveness(herc, SLOT_LEG_R);
        if (legL < legR)
            legR = legL;
        if (legR < eff)
            eff = legR;
        FIELD(buf, 0x1b) = ApplyHercAccessoryModifier(herc, SLOT_DRIVE, FIELD(buf, 0x1b));
        ScaleField(buf, 0x1b, eff);
    } else if (slot == SLOT_REACTOR) {
        ScaleField(buf, 0x1b, eff);
    } else if (slot == 6) {
        ScaleField(buf, 0x1b, eff);
        ScaleField(buf, 0x1f, eff);
    } else if (slot == SLOT_SHIELD) {
        ScaleField(buf, 0x27, eff);
        FIELD(buf, 0x23) = ApplyHercAccessoryModifier(herc, SLOT_SHIELD, FIELD(buf, 0x23));
    } else if (slot == SLOT_SENSOR) {
        FIELD(buf, 0x1f) = SensorRange(herc, row, FIELD(buf, 0x1f), eff);
        ScaleField(buf, 0x1b, eff);
    } else if (slot == 9) {
        ScaleField(buf, 0x1b, eff);
        ScaleField(buf, 0x1f, eff);
        ScaleField(buf, 0x23, eff);
    } else if (slot == SLOT_LIFE) {
        ScaleField(buf, 0x1b, eff);
        ScaleField(buf, 0x1f, eff);
        ScaleField(buf, 0x23, eff);
        ScaleField(buf, 0x27, eff);
    } else if (slot >= SLOT_FIRST_WEAPON && slot <= SLOT_LAST_WEAPON) {
        flags = buf[0x2a];
        if (flags & 1)
            ScaleByte(buf, 0x29, eff);
        if (flags & 2)
            ScaleByte(buf, 0x20, eff);
        if (flags & 4) {
            ScaleByte(buf, 0x21, eff);
            ScaleByte(buf, 0x22, eff);
            ScaleByte(buf, 0x23, eff);
            ScaleByte(buf, 0x24, eff);
            ScaleByte(buf, 0x25, eff);
        }
        if (flags & 8) {
            ScaleField(buf, 0x2f, eff);
            ScaleField(buf, 0x33, eff);
            ScaleField(buf, 0x37, eff);
        }
    }
    return (const Weapon *)buf;
}

DEFINE_HOOK(GetHercSlotEffectiveStats, 0x43b044, "\x53\x56\x57\x55\x83\xEC\x10",
            GetHercSlotEffectiveStats_Port);
