/*
 * AnimateBioRoom @ 0x40c8f1 - per-frame state machine of the Bio Room, on
 * room+0x56: 0 idle; opening 1 BioVat / 4 MedLab / 0x10 VR / 0x40 Standby, each
 * waiting for its door flic and then starting the station's loop flic (state
 * 2 / 8 / 0x20 / 0x80); closing 3 / 0xc / 0x30 / 0xc0, waiting for the close
 * flic and then starting biodlop1.flx (state 0). Always ends by animating the
 * pilot panel, except in state 0.
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_SkipHercBaseAnimations is on. The original only waits for the flic when
 * detail > 50 (opening) or DAT_0048e58c is set (closing). With the switch on,
 * every station's opening and closing flic is decoded in full in one tick
 * (sound cues muted), so its frames still paint the backdrop and palette.
 */
#include "community.h"

#define ROOM_STATE(r)       (*(DWORD *)((BYTE *)(r) + 0x56))
#define ROOM_FLIC(r)        ((int)((BYTE *)(r) + 0x74))
#define ROOM_PANEL_BUSY(r)  (*(WORD *)((BYTE *)(r) + 0x6e))
#define ROOM_FLIC_DIR(r)    (*(int *)((BYTE *)(r) + 0xc0))      /* flic +0x4c */
#define ROOM_VAT_LOOP(r)    (*(DWORD *)((BYTE *)(r) + 0x5e))
#define ROOM_MEDLAB_LOOP(r) (*(DWORD *)((BYTE *)(r) + 0x62))
#define ROOM_VR_LOOP(r)     (*(DWORD *)((BYTE *)(r) + 0x66))
#define ROOM_STANDBY_LOOP(r) (*(DWORD *)((BYTE *)(r) + 0x6a))

#define FLIC_NEXT_TICK(f)   ((f)[0x12])                         /* flic +0x48, frame timer */
#define FLIC_FINISHED       0x04
#define FLIC_SPEED          100
#define FLIC_REVERSE        1

#define STR_VATLOOP         ((const char *)0x48a687)
#define STR_MLLOOP          ((const char *)0x48a69e)
#define STR_VRLOOP          ((const char *)0x48a6a9)
#define STR_SBLOOP          ((const char *)0x48a6b4)
#define STR_BIODLOP1        ((const char *)0x48a6bf)
#define STR_MEDLAB_PLX      ((const char *)0x48a693)
#define STR_BIOROOM_PLX     ((const char *)0x48a6cc)
#define CUES_LOOP           ((const void *)0x48feb8)
#define PILOT_PANEL         ((void *)0x4b16a4)
#define MEDLAB_PANEL        ((void *)0x4b0c50)
#define g_closeWaitsForFlic GAME_VAR(0x48e58c, DWORD)
#define g_openPanelBits     GAME_VAR(0x4affbc, BYTE)    /* station panel still on screen */

/* MOD: decode every remaining frame of the room flic now, cues muted. Its frames
 * paint the station backdrop (BioVat's Create button art among it) and palette
 * that the next flic only deltas over, so it cannot simply be skipped. */
static void FastForwardFlic(BYTE *room)
{
    int *flic = (int *)ROOM_FLIC(room);
    int i;

    SetFlicSoundCues(ROOM_FLIC(room), NULL);
    for (i = 0; i < 2000; i++) {
        FLIC_NEXT_TICK(flic) = 0;
        if (flic[0x14] == 0 ||                  /* +0x50: not playing */
            (UpdateFlicAnimation(flic, (int)SHELL_BACKBUF) & FLIC_FINISHED))
            break;
    }
}

/* opening: the door flic done (or not played), true = start the loop flic */
static BOOL OpenDone(BYTE *room)
{
    if (g_detailLevel <= 0x32)
        return TRUE;
    if (MOD_SkipHercBaseAnimations) {
        FastForwardFlic(room);
        return TRUE;
    }
    return (UpdateFlicAnimation((int *)ROOM_FLIC(room), (int)SHELL_BACKBUF) & FLIC_FINISHED) != 0;
}

/* start a station's loop flic (reversed play) with the cues and the portrait */
static void StartLoop(BYTE *room, const char *flx, const void *cues)
{
    OpenFlicAnimation(ROOM_FLIC(room), flx, FLIC_SPEED, FLIC_REVERSE);
    SetFlicSoundCues(ROOM_FLIC(room), cues);
    ROOM_FLIC_DIR(room) = -1;
    ShowPilotPortrait(PILOT_PANEL);
}

/* closing: the close flic done (or not waited for), true = back to idle */
static void CloseStep(BYTE *room)
{
    if (MOD_SkipHercBaseAnimations) {
        /* the close flic used to cover the panel's slide-out; idle only once it
         * has cleared its open-panel bit, or the next station's panel waits on
         * it forever */
        FastForwardFlic(room);
        if (g_openPanelBits != 0)
            return;
    }
    else if (g_closeWaitsForFlic != 0 &&
        (UpdateFlicAnimation((int *)ROOM_FLIC(room), (int)SHELL_BACKBUF) & FLIC_FINISHED) == 0)
        return;
    OpenFlicAnimation(ROOM_FLIC(room), STR_BIODLOP1, FLIC_SPEED, FLIC_REVERSE);
    ROOM_FLIC_DIR(room) = -1;
    LoadShellPalette(STR_BIOROOM_PLX);
    ROOM_STATE(room) = 0;
    RebuildPilotMenu(PILOT_PANEL, 1);
}

static void __cdecl AnimateBioRoom_Port(BYTE *room)
{
    int *flic = (int *)ROOM_FLIC(room);

    switch (ROOM_STATE(room)) {
    case 0:
        UpdateFlicAnimation(flic, (int)SHELL_BACKBUF);
        if (ROOM_PANEL_BUSY(room) == 0) {
            InvalidateShellScreenControls(room);
            DrawShellScreenControls(room);
        }
        return;
    case 1:                             /* BioVat door (vatdoor.flx) */
        if (OpenDone(room)) {
            ROOM_STATE(room) = 2;
            ROOM_VAT_LOOP(room) = 1;
            StartLoop(room, STR_VATLOOP, CUES_LOOP);
        }
        break;
    case 4:                             /* MedLab door */
        if (OpenDone(room)) {
            ROOM_STATE(room) = 8;
            ROOM_MEDLAB_LOOP(room) = 1;
            OpenFlicAnimation(ROOM_FLIC(room), STR_MLLOOP, FLIC_SPEED, FLIC_REVERSE);
            LoadShellPalette(STR_MEDLAB_PLX);
            SetFlicSoundCues(ROOM_FLIC(room), CUES_LOOP);
            ROOM_FLIC_DIR(room) = -1;
            ShowPilotPortrait(PILOT_PANEL);
            ActivateMedLabPanel(MEDLAB_PANEL);
        }
        break;
    case 0x10:                          /* VR start (vrstart.flx) */
        if (OpenDone(room)) {
            ROOM_STATE(room) = 0x20;
            ROOM_VR_LOOP(room) = 1;
            StartLoop(room, STR_VRLOOP, NULL);
        }
        break;
    case 0x40:                          /* Standby */
        if (OpenDone(room)) {
            ROOM_STATE(room) = 0x80;
            ROOM_STANDBY_LOOP(room) = 1;
            StartLoop(room, STR_SBLOOP, NULL);
        }
        break;
    case 2: case 8: case 0x20: case 0x80:      /* station loops */
        UpdateFlicAnimation(flic, (int)SHELL_BACKBUF);
        break;
    case 3: case 0x30:                  /* BioVat / VR close (vdclose.flx, vrend.flx) */
        CloseStep(room);
        break;
    case 0xc: case 0xc0:                /* MedLab / Standby close */
        CloseStep(room);
        break;
    default:
        break;
    }
    AnimatePilotPanel(PILOT_PANEL);
}

DEFINE_HOOK(AnimateBioRoom, 0x40c8f1, "\x53\x56\x57\x8B\x5C\x24\x10",
            AnimateBioRoom_Port);
