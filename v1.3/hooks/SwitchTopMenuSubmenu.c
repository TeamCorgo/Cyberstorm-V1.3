/*
 * SwitchTopMenuSubmenu @ 0x408c7f - Top Menu page change: puts the button
 * panel (0,200 270x280) back from buffer 1, shows it, stores the page (+0x4c)
 * and lets ConfigureTopMenuSubmenu show that page's items and hide the rest.
 *
 * C port of the original: same calls and order. On top of it, while
 * MOD_TopMenuLoadCareer is on, TopMenuLoadCareer_ConfigurePage hides the
 * Single Player page's Load Career (it is on the General Menu instead) before
 * anything draws the new page.
 */
#include "community.h"

#define ConfigureTopMenuSubmenu GAME_FN(0x4088c4, void, (void *screen))

static void __cdecl SwitchTopMenuSubmenu_Port(BYTE *screen, BYTE page)
{
    CopyBufferRect(DISPLAY, 1, 0, 0, 200, 0, 200, 0x10e, 0x118);
    Surface_BlitToDisplay(DISPLAY);
    screen[0x4c] = page;
    ConfigureTopMenuSubmenu(screen);
    TopMenuLoadCareer_ConfigurePage(screen);
}

DEFINE_HOOK(SwitchTopMenuSubmenu, 0x408c7f, "\x68\x18\x01\x00\x00",
            SwitchTopMenuSubmenu_Port);
