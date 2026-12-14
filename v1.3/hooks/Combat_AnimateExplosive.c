/*
 * Combat_AnimateExplosive @ 0x45f010 - plays an explosive weapon's attack
 * (WEAPON_FX kind 3), called by Combat_SpawnProjectile: sets up fx->shots
 * shells aimed at `impact`, then redraws frames while moving units keep moving
 * until every shell has finished (each tick also checks proximity
 * detonation). The fire sound plays once up front, or once per shell when
 * fx->soundEveryShot is set.
 * C port of the original: same calls, order and arguments.
 */
#include "community.h"
#include <string.h>

#define MAX_SHELLS      20      /* size of the original's stack array; fx->shots isn't checked */

/* redraw the combat view once and wait for the next frame */
static void Explosive_DrawFrame(Combat *combat)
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

static void __cdecl Combat_AnimateExplosive_Port(Combat *combat, int *from, int *to, const Weapon *weapon,
                                                 int slot, const Shot *shot, const int *impact)
{
    const ExplosiveFx *fx = (const ExplosiveFx *)WEAPON_FX[weapon->type];
    const WeaponSoundSet *sound = WEAPON_SOUNDS[weapon->type];
    Projectile shells[MAX_SHELLS];
    Shot aim;
    BYTE *sprite;
    int shots, done, i;

    UNREFERENCED_PARAMETER(slot);

    if (!fx->soundEveryShot)
        Audio_PlaySoundAtRange(from, sound, 0, 0,
                               weapon->_33 > weapon->_2f ? weapon->_33 : weapon->_2f);

    /* the shells get a copy of the shot whose target is `impact` */
    aim = *shot;
    aim.dst.x = impact[0];
    aim.dst.y = impact[1];

    /* the original runs Projectile's constructor over the array first - it
       does nothing (0x45f890 returns `this`) */
    memset(shells, 0, sizeof(shells));

    shots = fx->shots;
    for (i = 0; i < shots; i++) {
        sprite = Projectile_AllocSprite(fx->sprite, fx->spriteArg);
        if (sprite == NULL)
            ShowFatalErrorDialog(STR_FXOUT_C, 0x1c8, NULL);
        sprite[8] = 0;
        Projectile_InitSlot(&shells[i], fx, sprite, from, to, weapon, &aim, i);
        Projectile_InitTumbleAndTrail(&shells[i], fx->trail[0], fx->trail[1], fx->trail[2],
                                      fx->trail[3], fx->trail[4]);
    }

    for (;;) {
        done = 1;
        for (i = 0; i < shots; i++) {
            if (Projectile_AdvanceTick(&shells[i], 1) == 0)
                done = 0;
            if (fx->soundEveryShot && Projectile_CheckImpactPending(&shells[i]) &&
                !shells[i].soundPlayed) {
                Audio_PlaySoundAtRange(from, sound, 0, 0,
                                       weapon->_33 > weapon->_2f ? weapon->_33 : weapon->_2f);
                shells[i].soundPlayed = 1;
            }
        }
        if (done)
            break;
        Explosive_DrawFrame(combat);
    }
}

DEFINE_HOOK(Combat_AnimateExplosive, 0x45f010, "\x53\x56\x57\x55\x81\xEC\xBC\x0B\x00\x00",
            Combat_AnimateExplosive_Port);
