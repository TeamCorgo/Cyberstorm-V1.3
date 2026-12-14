/*
 * Combat_AnimateBullet @ 0x45e430 - plays a bullet weapon's attack (WeaponFx
 * kind 0), called by Combat_SpawnProjectile: fx->shots bursts, each with the
 * fire sound and a bullet flying from `from` to `to` over `frames` frames while
 * moving units keep moving. With more than one burst, every burst (the first
 * too) is scattered around the aim point and one pause frame separates them.
 * The bullet itself is drawn by the scene renderer from SHOT_FX.
 * C port of the original: same calls, order and arguments.
 */
#include "community.h"

/* redraw the combat view once and wait for the next frame */
static void Bullet_DrawFrame(Combat *combat)
{
    int i;

    Render_DrawScene(combat);
    Render_UpdateCombatHUD(combat);
    g_clipRect = g_viewRect;

    for (i = 0; i < g_unitCount; i++) {
        BYTE *unit = g_units + i * UNIT_SIZE;

        if (UNIT_ANIM(unit) == UNIT_ANIM_MOVING)
            Unit_TickMovement(UNIT_MOVER(unit));
    }

    Audio_UpdateSoundBuffers(0);
    FrameRateLimiter_WaitAndFlip(COMBAT);
}

/* `to` is the caller's copy of the target; scattered bursts overwrite it */
static void __cdecl Combat_AnimateBullet_Port(Combat *combat, const int *from, int *to,
                                              const Weapon *weapon, int slot, Shot *shot)
{
    const WeaponFx *fx = WEAPON_FX[weapon->type];
    const WeaponSoundSet *sound = WEAPON_SOUNDS[weapon->type];
    int width, detail, frames, shots, burst, step;
    int aimX, aimY, half;
    DWORD spread;

    UNREFERENCED_PARAMETER(slot);

    width = (fx->width * combat->zoom + 8) / 16;
    SHOT_FX->width = width < 1 ? 1 : width > 5 ? 5 : width;
    SHOT_FX->segments = 0;
    SHOT_FX->fx = NULL;
    SHOT_FX->colors = BEAM_COLOR_RAMPS + fx->colorRamp * 9;

    /* flight time follows the FX setting for this shooter's side */
    detail = *(const int *)(shot->src.unit + 8) == combat->player ? g_fxDetailOwn : g_fxDetailOther;
    frames = detail * fx->travel / 20 + 1;
    shots = fx->shots;
    aimX = to[0];
    aimY = to[1];

    if (Particle_AllocWithDepth(-2, shot) == NULL)
        ShowFatalErrorDialog(STR_FXOUT_C, 0x104, NULL);

    for (burst = 0; burst < shots; burst++) {
        if (burst == 0 || fx->soundEveryShot)
            Audio_PlaySoundAtRange(from, sound, 0, 0,
                                   weapon->_33 > weapon->_2f ? weapon->_33 : weapon->_2f);

        /* multi-shot: every burst lands up to zoom/6 off the aim point */
        if (shots > 1) {
            spread = (DWORD)(combat->zoom / 3);
            half = (int)spread / 2;
            to[0] = aimX - half + (int)(LFSR_Advance(COMBAT_RNG) % spread);
            to[1] = aimY - half + (int)(LFSR_Advance(COMBAT_RNG) % spread);
        }

        for (step = 1; step <= frames; step++) {
            SHOT_FX->from[0] = from[0];
            SHOT_FX->from[1] = from[1];
            SHOT_FX->to[0] = (to[0] - from[0]) * step / frames + from[0];
            SHOT_FX->to[1] = (to[1] - from[1]) * step / frames + from[1];
            SHOT_FX->frame = frames - step;
            Bullet_DrawFrame(combat);
        }

        if (shots > 1 && burst != shots - 1) {
            SHOT_FX->frame = 8;
            Bullet_DrawFrame(combat);
        }
    }
}

DEFINE_HOOK(Combat_AnimateBullet, 0x45e430, "\x53\x56\x57\x55\x83\xEC\x20\x8B\x74\x24\x48",
            Combat_AnimateBullet_Port);
