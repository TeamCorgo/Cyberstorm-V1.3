/*
 * Combat_AnimateBeam @ 0x45e7d0 - plays a beam weapon's attack (WeaponFx kind
 * 1), called by Combat_SpawnProjectile: fx->shots bursts, each with the fire
 * sound and `frames` redrawn frames while moving units keep moving. The beam
 * itself is drawn by the scene renderer from SHOT_FX.
 * C port of the original: same calls, order and arguments.
 */
#include "community.h"

static void __cdecl Combat_AnimateBeam_Port(Combat *combat, const int *from, const int *to,
                                            const Weapon *weapon, int slot, Shot *shot)
{
    const WeaponFx *fx = WEAPON_FX[weapon->type];
    const WeaponSoundSet *sound = WEAPON_SOUNDS[weapon->type];
    int width, detail, frames, shots, burst, frame, i;
    int dx, dy;

    UNREFERENCED_PARAMETER(slot);

    width = (fx->width * combat->zoom + 8) / 16;
    SHOT_FX->width = width < 1 ? 1 : width > 5 ? 5 : width;
    SHOT_FX->colors = BEAM_COLOR_RAMPS + fx->colorRamp * 9;

    dx = shot->dst.x - shot->src.x;
    dy = shot->dst.y - shot->src.y;
    SHOT_FX->segments = (int)(Math_IntegerSqrt((DWORD)dx * dx + (DWORD)dy * dy) / fx->segmentLen + 2);

    /* animation length follows the FX setting for this shooter's side */
    detail = combat->player == *(const int *)(shot->src.unit + 8) ? g_fxDetailOwn : g_fxDetailOther;
    frames = detail * fx->duration / 10 + 1;
    shots = fx->shots;

    if (Particle_AllocWithDepth(-3, shot) == NULL)
        ShowFatalErrorDialog(STR_FXOUT_C, 0x146, NULL);

    for (burst = 0; burst < shots; burst++) {
        if (burst == 0 || fx->soundEveryShot)
            Audio_PlaySoundAtRange(from, sound, 0, 0,
                                   weapon->_33 > weapon->_2f ? weapon->_33 : weapon->_2f);

        for (frame = 0; frame < frames; frame++) {
            SHOT_FX->from[0] = from[0];
            SHOT_FX->from[1] = from[1];
            SHOT_FX->to[0] = to[0];
            SHOT_FX->to[1] = to[1];
            SHOT_FX->frame = frame;
            SHOT_FX->fx = fx;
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
    }
}

DEFINE_HOOK(Combat_AnimateBeam, 0x45e7d0, "\x53\x56\x57\x55\x83\xEC\x14\x8B\x6C\x24\x3C",
            Combat_AnimateBeam_Port);
