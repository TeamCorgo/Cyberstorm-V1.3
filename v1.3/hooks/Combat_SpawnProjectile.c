/*
 * Combat_SpawnProjectile @ 0x45f560 - plays one weapon attack from `from` to
 * `to`, called by Combat_FireWeapon (`slot` = the shooter's weapon slot). A shot the player can't see (both ends' hexes hidden by fog of war, or
 * the whole line off one side of the combat view) only plays its fire sound.
 * Otherwise it starts the shooter's firing animation, runs the attack
 * animation for the weapon's WeaponFx kind, spawns the impact particles
 * (unless `noImpactFx`) and redraws the view.
 * C port of the original: same calls, order and arguments.
 */
#include "community.h"

static void __cdecl Combat_SpawnProjectile_Port(Combat *combat, const int *from, const int *to,
                                                const Weapon *weapon, int slot, Shot *shot,
                                                const int *impact, int noImpactFx)
{
    const WeaponFx *fx = WEAPON_FX[weapon->type];
    const WeaponSoundSet *sound = WEAPON_SOUNDS[weapon->type];
    const RECT *view = &g_viewRect;
    int fromCopy[2], toCopy[2];
    BOOL unseen = FALSE;
    int owner, detail;

    if (g_hexVisibility[shot->src.mapIndex] == 0 && g_hexVisibility[shot->dst.mapIndex] == 0)
        unseen = TRUE;
    if (from[0] < view->left && to[0] < view->left)
        unseen = TRUE;
    if (from[0] > view->right && to[0] > view->right)
        unseen = TRUE;
    if (from[1] < view->top && to[1] < view->top)
        unseen = TRUE;
    if (from[1] > view->bottom && to[1] > view->bottom)
        unseen = TRUE;

    if (unseen) {
        if (sound != NULL)
            Audio_PlaySoundAtRange(from, sound, 0, 0,
                                   weapon->_33 > weapon->_2f ? weapon->_33 : weapon->_2f);
        return;
    }

    Combat_RemoveDeadEntries(1);
    g_clipRect = g_viewRect;
    combat->refreshFlags &= ~1;

    if (fx->fireAnim != 0 && shot->src.unit != NULL)
        Unit_PlayAnimation(UNIT_MOVER(shot->src.unit), fx->fireAnim, -1);

    /* the animation gets its own copy of both points */
    fromCopy[0] = from[0];
    fromCopy[1] = from[1];
    toCopy[0] = to[0];
    toCopy[1] = to[1];

    switch (fx->kind) {
    case 0:
        Combat_AnimateBullet(combat, fromCopy, toCopy, weapon, slot, shot, impact, noImpactFx);
        break;
    case 1:
        Combat_AnimateBeam(combat, fromCopy, toCopy, weapon, slot, shot, impact, noImpactFx);
        break;
    case 2:
        Combat_AnimateMissile(combat, fromCopy, toCopy, weapon, slot, shot, impact, noImpactFx);
        break;
    case 3:
        Combat_AnimateExplosive(combat, fromCopy, toCopy, weapon, slot, shot, impact, noImpactFx);
        break;
    }

    if (noImpactFx == 0)
        Combat_SpawnImpactParticles(weapon, impact, 0, 1);

    /* extra particles at the highest FX setting of this shooter's side */
    owner = shot->src.unit != NULL ? *(const int *)(shot->src.unit + 8) : 0;
    detail = owner == COMBAT->player ? g_fxDetailOwn : g_fxDetailOther;
    if (detail >= 10 && noImpactFx == 0)
        Particle_SpawnFromTable(weapon, impact, 0);

    Combat_RemoveDeadEntries(0);
    Render_DrawScene(combat);
    Render_UpdateCombatHUD(combat);
}

DEFINE_HOOK(Combat_SpawnProjectile, 0x45f560, "\x53\x56\x57\x55\x89\xE5\x83\xEC\x44\x8B\x5D\x20",
            Combat_SpawnProjectile_Port);
