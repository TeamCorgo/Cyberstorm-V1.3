/*
 * GetBioRoomHotspotAtCursor @ 0x40cbbd - the Bio Room hotspot (station
 * button) under the mouse, region "bioroom": 0 MedLab, 1 VR, 2 Link/Standby,
 * 3 BioVat, -1 none. Its only caller, UpdateBioRoomScreen, then tests whether
 * the left button is down (held, not newly pressed) and if so plays the click
 * sound (5) and toggles that station - every frame.
 *
 * MOD_BioRoomSinglePress (bug fix): holding the button on a station replayed
 * the click every frame until the door flic finished (the toggle itself does
 * nothing while a station is opening/closing), and held through the close
 * flic it reopened the station. With the switch on a hotspot is reported only
 * on the frame the button goes down, so one press = one click and one toggle;
 * off, the hotspot under the mouse every frame, as the original.
 */
#include "community.h"

#define STR_BIOROOM         ((const char *)0x48a67f)    /* "bioroom" */
#define BUTTON_LEFT         1   /* IsMouseButtonDown(1) */

static BOOL s_wasDown;

static int __cdecl GetBioRoomHotspotAtCursor_Port(void *room)
{
    BOOL down = (g_mouseButtons & BUTTON_LEFT) != 0;
    BOOL pressed = down && !s_wasDown;
    int hotspot;

    (void)room;
    BioRoom_FilterKeyRepeat();      /* before the screen reads this frame's key */
    s_wasDown = down;
    hotspot = LoadPlyAndFindHotspotUnderMouse(STR_BIOROOM);
    return (pressed || !MOD_BioRoomSinglePress) ? hotspot : -1;
}

DEFINE_HOOK(GetBioRoomHotspotAtCursor, 0x40cbbd, "\x68\x7F\xA6\x48\x00",
            GetBioRoomHotspotAtCursor_Port);
