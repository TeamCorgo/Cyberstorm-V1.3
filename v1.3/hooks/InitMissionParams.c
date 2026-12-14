/*
 * InitMissionParams @ 0x465525 - fills a 0x58-byte mission descriptor (region,
 * world, type, difficulty, pay variant, seed [5], duration [6]) and finalizes
 * it. GenerateMissionSlots / RegenerateMissionSlotsAfterWin call it once per
 * slot, back to back.
 *
 * C port of the original: same stores, calls, order and arguments, except
 * while MOD_MissionSeed is on. The original seeds the descriptor with
 * GetTickCountMs() + 1, which only changes every ~15 ms, so every slot built in
 * one pass gets the same seed: the same terrain, spawn placement and script
 * rolls, and - because FinalizeMissionParams resets the shared LFSR (g_spawnRng)
 * to seed + 0x45 - the same "random" world pick for the next slot. With the
 * switch on, the seed is the tick plus a per-call counter, run through an
 * integer hash so consecutive seeds (and the LFSR states they start) are far
 * apart.
 *
 * Slots already in a save keep the seed they were stored with.
 */
#include "community.h"

#define MISSION_REGION(m)       ((m)[0])
#define MISSION_WORLD(m)        ((m)[1])
#define MISSION_TYPE(m)         ((m)[2])
#define MISSION_DIFFICULTY(m)   ((m)[3])
#define MISSION_VARIANT(m)      ((m)[4])
#define MISSION_SEED(m)         ((m)[5])
#define MISSION_DURATION(m)     ((m)[6])

/* tick + call counter, avalanche-mixed (murmur3 finalizer); never 0 */
static int MixSeed(DWORD tick)
{
    static DWORD calls;
    DWORD x = tick + 1 + (++calls) * 0x9E3779B1u;

    x ^= x >> 16;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;
    return (int)(x ? x : 1);
}

static void __cdecl InitMissionParams_Port(int *mission, int type, int region, int world,
                                           int difficulty, int variant)
{
    MISSION_REGION(mission) = region;
    MISSION_WORLD(mission) = world;
    MISSION_TYPE(mission) = type;
    MISSION_DIFFICULTY(mission) = difficulty;
    MISSION_VARIANT(mission) = variant;
    if (MOD_MissionSeed)
        MISSION_SEED(mission) = MixSeed(GetTickCountMs());
    else
        MISSION_SEED(mission) = (int)GetTickCountMs() + 1;
    MISSION_DURATION(mission) = RandomRange(g_spawnRng, 1, 3);
    FinalizeMissionParams(mission, 0, 0, 0, 0, 0, 0);
}

DEFINE_HOOK(InitMissionParams, 0x465525, "\x53\x8B\x5C\x24\x08\x8B\x44\x24\x10",
            InitMissionParams_Port);
