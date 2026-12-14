/*
 * HandleBioRoomHotspotSelect @ 0x404a70 - the Bio Room's station and pilot
 * keys, run by UpdateShellState while the Bio Room or one of its station
 * panels is up (skipped while a popup holds input, 0x4affc2 == 0xd0). A new
 * left click on a pilot-panel hotspot, or else this frame's key event (scan
 * code): M MedLab, V VR training, L Link/Standby, B BioVat (R = 5, nothing).
 * With that station's panel open (shell state 0xf / 0x11 / 0x10 / 0xc) it
 * commits and closes it back to the Bio Room (state 8); otherwise it hides
 * the portrait and asks the Bio Room to open it (SetBioRoomPendingPanel 1..4,
 * toggled by UpdateBioRoomScreen). Then the pilot panel: 1 or '.' next pilot,
 * 2 or ',' previous, 0x1e rename.
 *
 * C port of the original, plus MOD_BioRoomSinglePress: Windows repeats a
 * held key's event, so a held station key re-toggled the station (click sound
 * each time) over and over. With the switch on, every key on the Bio Room
 * screens acts once per press: BioRoom_FilterKeyRepeat clears this frame's key
 * event (g_keyScan) when it repeats a key still held since it last acted.
 * Nothing happens on release. It runs first thing each frame - from
 * GetBioRoomHotspotAtCursor in the room itself, before its Esc/button checks,
 * else here (station panels, where this runs alone).
 */
#include "community.h"

#define SHELL_INPUT(s)       ((int)((BYTE *)(s) + 0x43))
#define SHELL_INPUT_FLAGS(s) (*(DWORD *)((BYTE *)(s) + 0x47))
#define SHELL_STATE(s)       (*(DWORD *)((BYTE *)(s) + 0x4f))
#define INPUT_NEW_LEFT(f)    (((f) & 0x50) == 0x10)

#define STATE_BIOROOM       8
#define STATE_BIOVAT        0xc
#define STATE_MEDLAB        0xf
#define STATE_STANDBY       0x10
#define STATE_VR            0x11

#define SCAN_R              0x13
#define SCAN_L              0x26
#define SCAN_V              0x2f
#define SCAN_B              0x30
#define SCAN_M              0x32
#define SCAN_COMMA          0x33
#define SCAN_PERIOD         0x34

#define PILOT_NEXT          1
#define PILOT_PREV          2
#define PILOT_RENAME        0x1e

#define BIOROOM             ((void *)0x4aff6c)
#define PILOT_PANEL         ((void *)0x4b16a4)
#define BIOVAT_PANEL        ((void *)0x4b01c8)
#define VR_PANEL            ((void *)0x4b07f8)
#define MEDLAB_PANEL        ((void *)0x4b0c50)
#define STANDBY_PANEL       ((void *)0x4b0e18)
#define STR_RET_BIOVAT      ((const char *)0x48a085)
#define STR_RET_MEDLAB      ((const char *)0x48a08d)
#define STR_RET_VR          ((const char *)0x48a095)
#define STR_RET_STANDBY     ((const char *)0x48a09d)

#define g_popupInput        GAME_VAR(0x4affc2, DWORD)  /* 0xd0: a popup holds input */
#define g_keyScan           GAME_VAR(0x4bb780, DWORD)  /* this frame's key event, scan code */
#define g_bioRoomReturning  GAME_VAR(0x4b1788, WORD)
#define g_bioVatClosed      GAME_VAR(0x4b0214, WORD)
#define g_vrClosed          GAME_VAR(0x4b0844, WORD)
#define g_medLabClosed      GAME_VAR(0x4b0c9c, WORD)
#define g_standbyClosed     GAME_VAR(0x4b0e64, WORD)
#define g_bioVat_4a83ce     GAME_VAR(0x4a83ce, BYTE)   /* cleared on close, not identified */

#define GetPilotPanelHotspotAtCursor  GAME_FN(0x411e7c, int,  (void *panel))
#define HandlePilotPanelInput         GAME_FN(0x411dc6, int,  (void *panel))
#define SelectNextPilot               GAME_FN(0x411e8a, void, (void *panel))
#define SelectPreviousPilot           GAME_FN(0x411ec2, void, (void *panel))
#define RenamePilot                   GAME_FN(0x411f75, void, (void *panel))
#define HidePilotPortrait             GAME_FN(0x4122c9, void, (void *panel))
#define SetBioRoomPendingPanel        GAME_FN(0x40c537, void, (void *room, int panel))
#define CommitBioVatChanges           GAME_FN(0x40e261, void, (void *panel))
#define CommitVRTrainingChanges       GAME_FN(0x40f40b, void, (void *panel))
#define CommitMedLabChanges           GAME_FN(0x40fb73, void, (void *panel))
#define CommitStandbyChanges          GAME_FN(0x41066e, void, (void *panel))
#define ReturnToBioRoomFromVat        GAME_FN(0x40c10c, void, (void *room, int input, const char *arg))
#define ReturnToBioRoomFromMedLab     GAME_FN(0x40c1e2, void, (void *room, int input, const char *arg))
#define ReturnToBioRoomFromVRTraining GAME_FN(0x40c2a0, void, (void *room, int input, const char *arg))
#define ReturnToBioRoomFromStandby    GAME_FN(0x40c374, void, (void *room, int input, const char *arg))

static DWORD s_heldKey;     /* MOD: last key acted on, while still held */
static BOOL  s_filtered;    /* BioRoom_FilterKeyRepeat already ran this frame */

/* MOD: drop this frame's key event if it is the auto-repeat of a held key.
   Release is read from Windows (GetAsyncKeyState), so it is seen even when
   the key comes up while the game window is not focused. */
void BioRoom_FilterKeyRepeat(void)
{
    if (s_filtered || !MOD_BioRoomSinglePress)
        return;
    s_filtered = TRUE;
    if (s_heldKey != 0 &&
        (GetAsyncKeyState((int)MapVirtualKeyA(s_heldKey, MAPVK_VSC_TO_VK)) & 0x8000) == 0)
        s_heldKey = 0;
    if (g_keyScan == 0)
        return;
    if (g_keyScan == s_heldKey)
        g_keyScan = 0;      /* auto-repeat: no key this frame */
    else
        s_heldKey = g_keyScan;
}

/* this frame's key: 0 MedLab, 1 VR, 2 Standby, 3 BioVat, 5 R, -1 other */
static int StationKey(DWORD scan)
{
    switch (scan) {
    case SCAN_M: return 0;
    case SCAN_V: return 1;
    case SCAN_L: return 2;
    case SCAN_B: return 3;
    case SCAN_R: return 5;
    default:     return -1;
    }
}

static void __cdecl HandleBioRoomHotspotSelect_Port(BYTE *shell)
{
    int sel, cmd;

    BioRoom_FilterKeyRepeat();
    s_filtered = FALSE;     /* this runs last each frame */
    if (g_popupInput == 0xd0)
        return;

    sel = GetPilotPanelHotspotAtCursor(PILOT_PANEL);
    if (!INPUT_NEW_LEFT(SHELL_INPUT_FLAGS(shell)))
        sel = -1;
    if (sel < 0)
        sel = StationKey(g_keyScan);

    switch (sel) {
    case 0:
        if (SHELL_STATE(shell) == STATE_MEDLAB) {
            CommitMedLabChanges(MEDLAB_PANEL);
            g_bioRoomReturning = 1;
            g_medLabClosed = 1;
            ReturnToBioRoomFromMedLab(BIOROOM, SHELL_INPUT(shell), STR_RET_MEDLAB);
            SHELL_STATE(shell) = STATE_BIOROOM;
        } else {
            HidePilotPortrait(PILOT_PANEL);
            SetBioRoomPendingPanel(BIOROOM, 1);
            g_medLabClosed = 0;
        }
        break;
    case 1:
        if (SHELL_STATE(shell) == STATE_VR) {
            CommitVRTrainingChanges(VR_PANEL);
            g_bioRoomReturning = 1;
            g_vrClosed = 1;
            ReturnToBioRoomFromVRTraining(BIOROOM, SHELL_INPUT(shell), STR_RET_VR);
            SHELL_STATE(shell) = STATE_BIOROOM;
        } else {
            HidePilotPortrait(PILOT_PANEL);
            SetBioRoomPendingPanel(BIOROOM, 2);
            g_vrClosed = 0;
        }
        break;
    case 2:
        if (SHELL_STATE(shell) == STATE_STANDBY) {
            CommitStandbyChanges(STANDBY_PANEL);
            g_bioRoomReturning = 1;
            g_standbyClosed = 1;
            ReturnToBioRoomFromStandby(BIOROOM, SHELL_INPUT(shell), STR_RET_STANDBY);
            SHELL_STATE(shell) = STATE_BIOROOM;
        } else {
            HidePilotPortrait(PILOT_PANEL);
            SetBioRoomPendingPanel(BIOROOM, 3);
            g_standbyClosed = 0;
        }
        break;
    case 3:
        if (SHELL_STATE(shell) == STATE_BIOVAT) {
            CommitBioVatChanges(BIOVAT_PANEL);
            g_bioRoomReturning = 1;
            g_bioVatClosed = 2;
            ReturnToBioRoomFromVat(BIOROOM, SHELL_INPUT(shell), STR_RET_BIOVAT);
            SHELL_STATE(shell) = STATE_BIOROOM;
            g_bioVat_4a83ce = 0;
        } else {
            HidePilotPortrait(PILOT_PANEL);
            SetBioRoomPendingPanel(BIOROOM, 4);
            g_bioVatClosed = 0;
        }
        break;
    default:
        break;
    }

    cmd = HandlePilotPanelInput(PILOT_PANEL);
    if (cmd == 0) {
        if (g_keyScan == SCAN_COMMA)
            cmd = PILOT_PREV;
        else if (g_keyScan == SCAN_PERIOD)
            cmd = PILOT_NEXT;
    }
    if (cmd == PILOT_NEXT)
        SelectNextPilot(PILOT_PANEL);
    else if (cmd == PILOT_PREV)
        SelectPreviousPilot(PILOT_PANEL);
    else if (cmd == PILOT_RENAME)
        RenamePilot(PILOT_PANEL);
}

DEFINE_HOOK(HandleBioRoomHotspotSelect, 0x404a70, "\x53\x57\x8B\x5C\x24\x0C",
            HandleBioRoomHotspotSelect_Port);
