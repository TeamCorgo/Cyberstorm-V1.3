/*
 * Combat_AnimateMissile @ 0x45ea20 - plays a missile weapon's attack (WEAPON_FX
 * kind 2), called by Combat_SpawnProjectile: sets up fx->shots missiles aimed
 * at `impact` plus two launch effects on the shooter, then redraws frames while
 * moving units keep moving until every missile has finished. The fire sound
 * plays once up front, or once per missile when fx->soundEveryShot is set.
 * C port of the original: same calls, order and arguments.
 */
#include "community.h"
#include <string.h>

#define MAX_MISSILES    20      /* size of the original's stack array; fx->shots isn't checked */

/* redraw the combat view once and wait for the next frame */
static void Missile_DrawFrame(Combat *combat)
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

static void __cdecl Combat_AnimateMissile_Port(Combat *combat, int *from, int *to, const Weapon *weapon,
                                               int slot, const Shot *shot, const int *impact)
{
    const MissileFx *fx = (const MissileFx *)WEAPON_FX[weapon->type];
    const WeaponSoundSet *sound = WEAPON_SOUNDS[weapon->type];
    Projectile missiles[MAX_MISSILES];
    Shot aim;
    BYTE *sprite;
    int shots, effect, done, i;

    if (!fx->soundEveryShot)
        Audio_PlaySoundAtRange(from, sound, 0, 0,
                               weapon->_33 > weapon->_2f ? weapon->_33 : weapon->_2f);

    /* the missiles get a copy of the shot whose target is `impact` */
    aim = *shot;
    aim.dst.x = impact[0];
    aim.dst.y = impact[1];

    /* the original runs Projectile's constructor over the array first - it
       does nothing (0x45f890 returns `this`) */
    memset(missiles, 0, sizeof(missiles));

    shots = fx->shots;
    for (i = 0; i < shots; i++) {
        sprite = Projectile_AllocSprite(fx->sprite, fx->spriteArg);
        if (sprite == NULL)
            ShowFatalErrorDialog(STR_FXOUT_C, 0x17e, NULL);
        Projectile_InitSlot(&missiles[i], fx, sprite, from, to, weapon, &aim, i);
        Projectile_InitTumbleAndTrail(&missiles[i], fx->trail[0], fx->trail[1], fx->trail[2],
                                      fx->trail[3], fx->trail[4]);
    }

    effect = fx->launchFx2;
    if (effect != 0)
        effect += shot->src.unit[0x26];
    Particle_SpawnWeaponEffect(fx->launchFx, fx->launchFxArg, shot->src.unit, slot, 0);
    Particle_SpawnWeaponEffect(effect, fx->launchFx2Arg, shot->src.unit, slot, fx->launchFx2Flags);

    for (;;) {
        done = 1;
        for (i = 0; i < shots; i++) {
            if (Projectile_AdvanceTick(&missiles[i], 0) == 0)
                done = 0;
            if (fx->soundEveryShot && Projectile_CheckImpactPending(&missiles[i]) &&
                !missiles[i].soundPlayed) {
                Audio_PlaySoundAtRange(from, sound, 0, 0,
                                       weapon->_33 > weapon->_2f ? weapon->_33 : weapon->_2f);
                missiles[i].soundPlayed = 1;
            }
        }
        if (done)
            break;
        Missile_DrawFrame(combat);
    }
}

DEFINE_HOOK(Combat_AnimateMissile, 0x45ea20, "\x53\x56\x57\x55\x81\xEC\xB8\x0B\x00\x00",
            Combat_AnimateMissile_Port);
