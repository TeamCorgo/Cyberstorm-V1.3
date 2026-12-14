/*
 * HandleHercUpgradeInput @ 0x4199e8 - HercUpgrade input step (screen 0x4b700c,
 * called by UpdateHercUpgradeScreen every frame): picks the colour-remap mode
 * from the hovered control (0 none, 1 herc, 2 installed component, 3 component
 * list), tracks the two scroll bars in mode 5, then returns the activated
 * control's result from ProcessShellScreenInput (0 = none).
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_HercBaySaveButton or MOD_HercBayCycleButtons is on. The screen's
 * 98-entry control table is then swapped for a copy with three text push
 * buttons appended: Save (index 0x62, result 0x63), '<' (0x63, result 0x64)
 * and '>' (0x64, result 0x65). A switched-off button stays hidden.
 *
 * The stock button column (Repair, Sell, Done, Cancel, 65x20 at x 264,
 * y 385/407/429/451 in hbupgrad.box) is left as it is; ours sit right of it,
 * from x 332: Save beside Sell, '<' '>' side by side beside Done and Cancel.
 * That reaches past the area HideHercUpgradeMainPanel repaints (x 245..351
 * from y 370), so when one of ours hides we put buffer 1 (the background)
 * back under it ourselves (EraseButton).
 *
 * Save (MOD_HercBaySaveButton): as wide as '<' '>' together, Sell's row. Its
 * top 3 px overlap the herc picture control (0x58, y 75..410), which comes
 * first in the table and so takes a click there. Save posts menu command
 * 0x7537, File > Save Herc Configuration, which MainWndProc runs as
 * ExportSelectedHercDesign.
 *
 * '<' and '>' (MOD_HercBayCycleButtons): previous / next herc of the fleet,
 * also on the , and . keys (their hotkeys, scan codes 0x33 / 0x34, as in the
 * BioVat and in battle - and the mouse side buttons with MOD_MouseSideButtons).
 * A key acts once per press: Windows repeats a held key's event, so a repeat
 * of the , or . key still held since it last acted is dropped
 * (FilterKeyRepeat, as BioRoom_FilterKeyRepeat does in the Bio Room).
 * They are the battle side panel's previous / next unit arrows: pixel-hit
 * image buttons (InitPixelHitButton) on images 0x7f / 0x82 of simgui.bmx
 * (25x36: +0 normal, +1 pressed, +2 hover), which the shell does not load,
 * so we load it once ourselves. The images use only the shared GUI colours
 * (palette 209, 229..245), the same in the Herc Bay palette as in battle.
 * The stock pixel-hit draw and hit test read the battle's image table
 * (g_pbGuiImageData 0x4bb748, shellgui.bmx here), and the draw also prints
 * a help string over the button: so ours use a copy of the class vtable
 * with their own draw (no text) and a hit test that points 0x4bb748 at
 * simgui.bmx for the call. No auto-repeat (they act on release). Side by
 * side with a 2 px gap, centred on the height of Done and Cancel together.
 * If simgui.bmx cannot be loaded they fall back to '<' '>' text push
 * buttons, 22 px wide, as tall as Done and Cancel. Switching keeps this herc's changes as Done does
 * (CommitHercUpgradeChanges), closes the screen and opens it again on the
 * other herc - the same CloseHercUpgradeScreen / OpenHercUpgradeScreen pair
 * as leaving to Herc Manage and picking that herc there, with Herc Manage's
 * selection (0x4b5b50 +0x50) moved along so Done returns to a sane list.
 * OpenHercUpgradeScreen dims the left panel and saves the result as its
 * background (buffer 1), so a reopen would dim it again on every switch: the
 * panel's background is saved before and put back after. The reopened
 * screen draws no controls on its first frame (AnimateHercUpgradeScreen's
 * mode 1), which would show the left panel empty for a frame: our buttons are
 * attached and every control drawn at once instead. Disabled with a one-herc
 * fleet.
 *
 * All three follow Done's display state (shown / disabled / hidden), have
 * their own status bar and right-click help text, are hidden at once on any
 * other click (a view change redraws the controls before the next frame) and
 * are redrawn every main-view frame as AnimateHercUpgradeScreen does for the
 * stock buttons. CloseHercUpgradeScreen puts the original table back, so the
 * next LoadShellScreenLayout reads its 98 entries.
 *
 * Sell (MOD_HercBaySellNextHerc): the sell confirm's result (0x35) normally
 * makes UpdateHercUpgradeScreen sell, keep the changes, close the screen and
 * return to Herc Manage (the Herc Bay with no herc left). When another herc
 * remains we do that sale here instead (the same ExecuteSelectedHercSale /
 * ReturnHercUpgradeToMainView pair) and reopen the screen as '>' does on the
 * next herc: the one that took the sold one's place (RemoveHercFromFleet
 * moves the later hercs down one), or for the last herc of the list the new
 * last one. Herc Manage rebuilds its list from the working company when Done
 * returns to it. Selling the only herc keeps the game's own path. The reopen
 * starts from the sell confirm, not the main view '<' '>' leave from, and
 * the confirm view's drawing showed through on the new herc's panel: so the
 * left panel's background is saved when Sell is clicked (still the main
 * view), and that copy - not the one at the time of the sale - is put back
 * after the reopen, with the button column (where the confirm's Yes / No
 * were) cleared to its background before the controls are drawn.
 */
#include "community.h"
#include <string.h>

#define GetShellScreenClickedControl GAME_FN(0x42604d, int, (void *screen, void *input))
#define ProcessShellScreenInput      GAME_FN(0x425ba1, int, (void *screen))
#define BuildHercUpgradeRemap        GAME_FN(0x41b37c, void, (void *screen))
#define InitTextPushButton           GAME_FN(0x4284d5, void, (void *control, void *text, int hotkey))
#define ShowMessageViaUiDll          GAME_FN(0x477295, void, (const char *text))
#define SetStatusTextString          GAME_FN(0x4762c5, void, (const char *text))  /* status id -1 */
#define OpenHercUpgradeScreen        GAME_FN(0x4194c4, void, (void *screen, void *input, int chassis))
#define CloseHercUpgradeScreen       GAME_FN(0x419875, int, (void *screen))
#define CommitHercUpgradeChanges     GAME_FN(0x41b539, void, (void *screen))
#define ExecuteSelectedHercSale      GAME_FN(0x41b74c, void, (void *screen))
#define ReturnHercUpgradeToMainView  GAME_FN(0x41b69c, void, (void *screen))
#define GetHercByIndex               GAME_FN(0x43c40e, void *, (void *company, int index))  /* 1-based */
#define GetHercChassisId             GAME_FN(0x439d02, BYTE, (void *herc))
#define AddDirtyRectXYWH             GAME_FN(0x47ac80, void, (void *list, int x, int y, int w, int h))
#define HELP_RIGHT_CLICK    GAME_VAR(0x4b6d28, int)   /* help control +0x24 */
#define InitPixelHitButton           GAME_FN(0x453800, void, (void *control, int image, int repeat, DWORD user))
#define HitTestImagePixel            GAME_FN(0x453840, BYTE, (void *control, void *mouse))
#define UpdateControlDrawState       GAME_FN(0x426d74, BYTE, (void *control, int index, DWORD *prev))
#define g_pbGuiImageData    GAME_VAR(0x4bb748, BYTE *)  /* image table pixel-hit buttons draw from */
#define g_resourceFiles     ((void *)0x511ecc)

#define g_mousePos          ((void *)0x4bb78c)          /* x, y (PollInputState) */
#define g_workingCompany    ((void *)0x4a70b8)          /* the screen's copy of the company */
#define g_hercCount         GAME_VAR(0x4ae07b, int)     /* its herc count (+0x6fc3) */
#define g_manageSelected    GAME_VAR(0x4b5b50 + 0x50, BYTE)  /* Herc Manage's selected herc */
#define g_upgradeScroll1    GAME_VAR(0x4b6dac, int)     /* component list scroll position */
#define g_upgradeScroll2    GAME_VAR(0x4b6e34, int)     /* description scroll position */
#define g_upgradeHovered    GAME_VAR(0x4b6d24, int)     /* help control 0x4b6d04 string index */

#define SURFACE_BUFFER(s, i) (*(BYTE **)((BYTE *)(s) + 0xc + (i) * 4))
#define SURFACE_ROWS(s)     (*(const int **)((BYTE *)(s) + 0x1c))   /* row offsets */
#define LEFT_PANEL_W        0x104                             /* RestoreHercUpgradeLeftPanel */
#define LEFT_PANEL_H        0x1e0
#define BUTTON_AREA_X       0xf5                              /* SetHercUpgradeButtonsState */
#define BUTTON_AREA_Y       0x172
#define BUTTON_AREA_W       0x6b
#define BUTTON_AREA_H       0x6e

#define SCREEN_INPUT(s)     (*(void **)((BYTE *)(s) + 0x10))  /* shell +0x43: mask, flags */
#define SCREEN_CONTROLS(s)  (*(BYTE ***)((BYTE *)(s) + 0x14))
#define SCREEN_COUNT(s)     (*(DWORD *)((BYTE *)(s) + 0x1c))
#define SCREEN_ROWS(s)      (*(int *)((BYTE *)(s) + 0x3d8))   /* installed components */
#define SCREEN_HERC(s)      (*((BYTE *)(s) + 0x3dc))          /* 0-based fleet index */
#define SCREEN_HOVER(s)     (*(int *)((BYTE *)(s) + 0x4c5))
#define SCREEN_REMAP(s)     (*((BYTE *)(s) + 0x4c9))
#define SCREEN_MODE(s)      (*((BYTE *)(s) + 0x1a2))

#define CTRL_RECT(c)        ((int *)(c))                      /* x, y, w, h */
#define CTRL_STATE(c)       (*(DWORD *)((BYTE *)(c) + 0x14))
#define CTRL_HOTKEY(c)      (*(DWORD *)((BYTE *)(c) + 0x18))  /* scan code */
#define CTRL_TEXT(c)        (*(const char **)((BYTE *)(c) + 0x24))
#define STATE_DISPLAY       0x00e00000u                       /* 0 shown, 1 disabled, 5 hidden */
#define STATE_DISABLED      0x00200000u
#define STATE_HIDDEN        0x00a00000u

#define UPGRADE_CONTROLS    0x62
#define IDX_CANCEL          0x2e
#define IDX_DONE            0x2f
#define IDX_SELL            0x31
#define RESULT_SELL         (IDX_SELL + 1)                    /* opens the sell confirm */
#define RESULT_SELL_CONFIRMED 0x35                            /* the sell confirm's Yes */
#define CMD_SAVE_HERC_CONFIG 0x7537

#define SCAN_COMMA          0x33
#define SCAN_PERIOD         0x34
#define BUTTONS_X           332                 /* right of the stock column */
#define ARROW_W             22                  /* text fallback */
#define ARROW_GAP           2

#define SIMGUI_PREV_IMAGE   0x7f                /* battle side panel's previous unit */
#define SIMGUI_NEXT_IMAGE   0x82                /* and next unit arrows */
#define IMAGE_REC(data, i)  ((int *)((data) + (i) * 0xc + 4))
#define IMAGE_W(rec)        (*(WORD *)((BYTE *)(rec) + 4))
#define IMAGE_H(rec)        (*(WORD *)((BYTE *)(rec) + 6))
#define SOUND_HOVER         0x188               /* DrawPixelHitButton's */
#define FLAG_HOT            0x80000u
#define FLAG_PRESSED        0x20000u

/* our buttons, appended in this order: control index UPGRADE_CONTROLS + i,
   result UPGRADE_CONTROLS + i + 1 */
enum { BTN_SAVE, BTN_PREV, BTN_NEXT, BTN_COUNT };

static const struct {
    const char *label;
    int         image;          /* simgui.bmx, 0 = text push button */
    int         hotkey;
    const char *status;
    const char *help;
} k_buttons[BTN_COUNT] = {
    { "Save", 0, 0, "Save this HERC's configuration to a file",
      "Save this Herc's design to a Herc Configuration file.  You can load it later in the "
      "Herc Bay's purchase screen to add the design to the purchase list." },
    { "<", SIMGUI_PREV_IMAGE, SCAN_COMMA, "Previous HERC (,)",
      "Show the previous Herc in your fleet.  Changes made to this Herc are kept, as with "
      "Done.  Keyboard: , (comma)." },
    { ">", SIMGUI_NEXT_IMAGE, SCAN_PERIOD, "Next HERC (.)",
      "Show the next Herc in your fleet.  Changes made to this Herc are kept, as with "
      "Done.  Keyboard: . (period)." },
};

static BYTE  g_buttons[BTN_COUNT][0x2c];        /* text push (0x28) or pixel-hit (0x2c) */
static BOOL  g_isImage[BTN_COUNT];              /* pixel-hit, drawn from g_simGui */
static BYTE *g_simGui;                          /* simgui.bmx, loaded once */
static BOOL  g_simGuiTried;
static BYTE *g_controls[UPGRADE_CONTROLS + BTN_COUNT];
static BYTE **g_gameControls;                   /* the table we replaced */
static DWORD g_heldKey;                         /* , or . last acted on, while held */
static BOOL  g_shown[BTN_COUNT];                /* drawn and not erased since */
static BYTE  g_leftPanel[LEFT_PANEL_H][LEFT_PANEL_W];
static BYTE  g_sellPanel[LEFT_PANEL_H][LEFT_PANEL_W];  /* g_leftPanel as Sell was clicked */
static BOOL  g_sellPanelSaved;

static BOOL ButtonEnabled(int b)
{
    return b == BTN_SAVE ? MOD_HercBaySaveButton : MOD_HercBayCycleButtons;
}

/* our button index for control index `ctl`, -1 for a stock control */
static int ButtonAt(BYTE *screen, int ctl)
{
    if (SCREEN_CONTROLS(screen) != g_controls ||
        ctl < UPGRADE_CONTROLS || ctl >= UPGRADE_CONTROLS + BTN_COUNT)
        return -1;
    return ctl - UPGRADE_CONTROLS;
}

/* pixel-hit draw method (vtable slot 2): DrawPixelHitButton from g_simGui,
   without its help text */
static void __cdecl ArrowDraw(BYTE *c, int index)
{
    DWORD prev = *(DWORD *)(c + 0x20), flags;
    const int *r = CTRL_RECT(c);
    int image;

    if (!UpdateControlDrawState(c, index, (DWORD *)(c + 0x20)))
        return;
    flags = CTRL_STATE(c);
    image = *(int *)(c + 0x24);
    if (flags & FLAG_HOT)
        image += (flags & FLAG_PRESSED) ? 1 : 2;
    DrawImageResource(DISPLAY, IMAGE_REC(g_simGui, image), r[0], r[1]);
    AddDirtyRectXYWH(DIRTY_RECT, r[0], r[1], r[2], r[3]);
    if ((flags & FLAG_HOT) && !(prev & FLAG_HOT))
        StartSoundEffect(SOUND_HOVER, NULL);
}

/* hit test method (slot 4): HitTestImagePixel reads the battle's image table */
static int __cdecl ArrowHitTest(BYTE *c, void *mouse)
{
    BYTE *saved = g_pbGuiImageData;
    BYTE hit;

    g_pbGuiImageData = g_simGui;
    hit = HitTestImagePixel(c, mouse);
    g_pbGuiImageData = saved;
    return hit != 0;
}

/* the pixel-hit class (0x48dfb0) with our draw and hit test */
static void *const g_arrowVtbl[5] = {
    (void *)0x41235c,           /* DeletePixelHitButton */
    (void *)0x453a00,           /* ResetPixelHitButton */
    (void *)ArrowDraw,
    (void *)0x453a10,           /* HandlePixelHitButtonInput */
    (void *)ArrowHitTest,
};

static void Attach(BYTE *screen)
{
    BYTE **ctl = SCREEN_CONTROLS(screen);
    const int *sell = CTRL_RECT(ctl[IDX_SELL]);
    const int *done = CTRL_RECT(ctl[IDX_DONE]), *cancel = CTRL_RECT(ctl[IDX_CANCEL]);
    int span = cancel[1] + cancel[3] - done[1];
    int *r, b, w = ARROW_W, h = span;

    if (!g_simGuiTried) {
        g_simGuiTried = TRUE;
        g_simGui = (BYTE *)LoadResourceFile(g_resourceFiles, "simgui.bmx", 0, NULL, 0);
    }
    for (b = 0; b < BTN_COUNT; b++) {
        BYTE *c = g_buttons[b];

        if (CTRL_STATE(c) == 0) {
            g_isImage[b] = k_buttons[b].image != 0 && g_simGui != NULL;
            if (g_isImage[b]) {
                InitPixelHitButton(c, k_buttons[b].image, 0, 0);   /* no auto-repeat */
                *(void *const **)(c + 0x1c) = g_arrowVtbl;
            } else {
                InitTextPushButton(c, NULL, 0);
            }
        }
        memset(c + 0x10, 0, 4);
        *(WORD *)(c + 0x16) &= 0xfef9;      /* Reset{TextPush,PixelHit}Button */
        *(DWORD *)(c + 0x20) = 0;
    }
    g_gameControls = ctl;
    memcpy(g_controls, ctl, UPGRADE_CONTROLS * sizeof(*ctl));
    for (b = 0; b < BTN_COUNT; b++)
        g_controls[UPGRADE_CONTROLS + b] = g_buttons[b];

    /* '<' '>' side by side on the height of Done and Cancel together, Save
       above them in Sell's row */
    if (g_isImage[BTN_PREV]) {
        const int *img = IMAGE_REC(g_simGui, SIMGUI_PREV_IMAGE);
        w = IMAGE_W(img);
        h = IMAGE_H(img);
    }
    for (b = BTN_PREV; b <= BTN_NEXT; b++) {
        r = CTRL_RECT(g_buttons[b]);
        r[0] = BUTTONS_X + (b - BTN_PREV) * (w + ARROW_GAP);
        r[1] = done[1] + (span - h) / 2;
        r[2] = w;
        r[3] = h;
    }
    r = CTRL_RECT(g_buttons[BTN_SAVE]);
    r[0] = BUTTONS_X;
    r[1] = sell[1];
    r[2] = 2 * w + ARROW_GAP;
    r[3] = sell[3];
    memset(g_shown, 0, sizeof(g_shown));

    SCREEN_CONTROLS(screen) = g_controls;
    SCREEN_COUNT(screen) = UPGRADE_CONTROLS + BTN_COUNT;
    InvalidateShellScreenControls(screen);
}

/* take one of our buttons off the screen (they draw outside the area the
   game repaints when it hides the button column): buffer 1 holds the
   background */
static void EraseButton(int b)
{
    const int *r = CTRL_RECT(g_buttons[b]);

    if (!g_shown[b])
        return;
    g_shown[b] = FALSE;
    CopyBufferRect(DISPLAY, 1, 0, r[0], r[1], r[0], r[1], r[2], r[3]);
    AddDirtyRectXYWH(DIRTY_RECT, r[0], r[1], r[2], r[3]);
}

static void EraseButtons(void)
{
    int b;

    for (b = 0; b < BTN_COUNT; b++)
        EraseButton(b);
}

void HercUpgradeButtons_Detach(void *screen)
{
    if (g_gameControls == NULL || SCREEN_CONTROLS(screen) != g_controls)
        return;
    EraseButtons();
    SCREEN_CONTROLS(screen) = g_gameControls;
    SCREEN_COUNT(screen) = UPGRADE_CONTROLS;
    g_gameControls = NULL;
}

/* per frame: attach on a freshly opened screen, keep our buttons in step with Done */
static void UpdateButtons(BYTE *screen)
{
    DWORD done;
    int b;

    if (!MOD_HercBaySaveButton && !MOD_HercBayCycleButtons) {
        if (SCREEN_CONTROLS(screen) == g_controls) {
            HercUpgradeButtons_Detach(screen);
            InvalidateShellScreenControls(screen);
        }
        return;
    }
    if (SCREEN_CONTROLS(screen) != g_controls) {
        if (SCREEN_COUNT(screen) != UPGRADE_CONTROLS)
            return;
        Attach(screen);
    }
    done = CTRL_STATE(g_controls[IDX_DONE]) & STATE_DISPLAY;
    for (b = 0; b < BTN_COUNT; b++) {
        BYTE *c = g_buttons[b];
        DWORD display = done;

        if (!ButtonEnabled(b))
            display = STATE_HIDDEN;
        else if (b != BTN_SAVE && display == 0 && g_hercCount < 2)
            display = STATE_DISABLED;
        CTRL_STATE(c) = (CTRL_STATE(c) & ~STATE_DISPLAY) | display;
        if (g_isImage[b])
            *(int *)(c + 0x24) = k_buttons[b].image;
        else
            CTRL_TEXT(c) = k_buttons[b].label;  /* a control reset clears it */
        CTRL_HOTKEY(c) = k_buttons[b].hotkey;
        /* AnimateHercUpgradeScreen's main view repaints the herc picture over
           the button column each frame and clears the drawn bit of the stock
           buttons so they redraw on top; ours need the same or they flicker */
        if (SCREEN_MODE(screen) == 2)
            c[0x17] &= 0xfe;
        if (display == STATE_HIDDEN)
            EraseButton(b);
        else
            g_shown[b] = TRUE;
    }
}

/* the left panel's background (DISPLAY buffer 1, 8 bpp): save, or put back
   and show */
static void CopyLeftPanel(BYTE (*panel)[LEFT_PANEL_W], BOOL restore)
{
    BYTE *pixels = SURFACE_BUFFER(DISPLAY, 1);
    const int *rows = SURFACE_ROWS(DISPLAY);
    int y;

    for (y = 0; y < LEFT_PANEL_H; y++) {
        if (restore)
            memcpy(pixels + rows[y], panel[y], LEFT_PANEL_W);
        else
            memcpy(panel[y], pixels + rows[y], LEFT_PANEL_W);
    }
    if (restore) {
        CopyBufferRect(DISPLAY, 1, 0, 0, 0, 0, 0, LEFT_PANEL_W, LEFT_PANEL_H);
        AddDirtyRectXYWH(DIRTY_RECT, 0, 0, LEFT_PANEL_W, LEFT_PANEL_H);
    }
}

/* drop this frame's , or . key event if it is the auto-repeat of the key
   last acted on. Release is read from Windows (GetAsyncKeyState), so it is
   seen even when the key comes up while the game window is not focused; a
   mouse side button's key event (no key held) never counts as a repeat. */
static void FilterKeyRepeat(void)
{
    if (g_heldKey != 0 &&
        (GetAsyncKeyState((int)MapVirtualKeyA(g_heldKey, MAPVK_VSC_TO_VK)) & 0x8000) == 0)
        g_heldKey = 0;
    if (g_keyScan != SCAN_COMMA && g_keyScan != SCAN_PERIOD)
        return;
    if (g_keyScan == g_heldKey)
        g_keyScan = 0;      /* auto-repeat: no key this frame */
    else
        g_heldKey = g_keyScan;
}

/* keep this herc's changes (as Done), then reopen the screen on fleet
   herc `herc` (0-based). `panel`: the left panel's background to put back,
   NULL for the current one */
static void OpenHercAt(BYTE *screen, int herc, BYTE (*panel)[LEFT_PANEL_W])
{
    void *input = SCREEN_INPUT(screen);     /* Close clears it */
    BYTE chassis;

    CommitHercUpgradeChanges(screen);
    if (panel == NULL) {
        panel = g_leftPanel;
        CopyLeftPanel(panel, FALSE);
    }
    CloseHercUpgradeScreen(screen);         /* also detaches our buttons */
    g_manageSelected = (BYTE)herc;          /* OpenHercUpgradeScreen reads it */
    chassis = GetHercChassisId(GetHercByIndex(g_workingCompany, herc + 1));
    OpenHercUpgradeScreen(screen, input, chassis);
    CopyLeftPanel(panel, TRUE);             /* undo its second dimming */
    UpdateButtons(screen);                  /* attach now, not next frame */
    DrawShellScreenControls(screen);        /* no empty panel for a frame */
}

/* '<' / '>': the herc `step` places along the fleet, wrapping around */
static void SwitchHerc(BYTE *screen, int step)
{
    int count = g_hercCount;

    if (count < 2)
        return;
    OpenHercAt(screen, (SCREEN_HERC(screen) + step + count) % count, NULL);
}

/* the sell confirm's Yes: sell as UpdateHercUpgradeScreen does, then open the
   herc moved into the sold one's place - or, when the last of the list was
   sold, the new last one. FALSE (nothing done) when it is the only herc, for
   the game's return to the Herc Bay. */
static BOOL SellToNextHerc(BYTE *screen)
{
    int herc = SCREEN_HERC(screen);

    if (g_hercCount < 2)
        return FALSE;
    ExecuteSelectedHercSale(screen);
    ReturnHercUpgradeToMainView(screen);
    /* the confirm's Yes / No and value sit in the button column, which the
       new herc's picture covers only once it has streamed in */
    CopyBufferRect(DISPLAY, 1, 0, BUTTON_AREA_X, BUTTON_AREA_Y,
                   BUTTON_AREA_X, BUTTON_AREA_Y, BUTTON_AREA_W, BUTTON_AREA_H);
    AddDirtyRectXYWH(DIRTY_RECT, BUTTON_AREA_X, BUTTON_AREA_Y, BUTTON_AREA_W, BUTTON_AREA_H);
    OpenHercAt(screen, herc < g_hercCount ? herc : g_hercCount - 1,   /* count is one less now */
               g_sellPanelSaved ? g_sellPanel : NULL);
    g_sellPanelSaved = FALSE;
    return TRUE;
}

static int __cdecl HandleHercUpgradeInput_Port(BYTE *screen)
{
    int hovered, result, ours, b;

    if (*(void **)(screen + 0x10) == NULL)
        return 0;
    UpdateButtons(screen);
    if (MOD_HercBayCycleButtons)
        FilterKeyRepeat();

    hovered = GetShellScreenClickedControl(screen, g_mousePos);
    if (hovered != SCREEN_HOVER(screen)) {
        if (hovered == 0)
            SCREEN_REMAP(screen) = 1;
        else if (hovered >= 1 && hovered <= SCREEN_ROWS(screen))
            SCREEN_REMAP(screen) = 2;
        else if (hovered >= 0x18 && hovered < SCREEN_ROWS(screen) + 0x17)
            SCREEN_REMAP(screen) = 3;
        else
            SCREEN_REMAP(screen) = 0;
        BuildHercUpgradeRemap(screen);
    }
    SCREEN_HOVER(screen) = hovered;
    if (SCREEN_MODE(screen) == 5) {
        char pos = (char)g_upgradeScroll1;
        screen[0x3eb] = pos;
        if (pos != (char)screen[0x3ec]) {
            screen[0x3ec] = pos;
            *(DWORD *)(screen + 0x4ce) = 1;
        }
        *(int *)(screen + 0x421) = g_upgradeScroll2;
        if (g_upgradeScroll2 != *(int *)(screen + 0x425)) {
            *(int *)(screen + 0x425) = g_upgradeScroll2;
            *(DWORD *)(screen + 0x429) = 1;
        }
    }
    g_upgradeHovered = hovered;
    ours = ButtonAt(screen, hovered);
    if (ours >= 0) {
        /* the help control shows its screen's first string id + this index
           (here an unrelated string): give the status bar our own text */
        g_upgradeHovered = -1;
        SetStatusTextString(k_buttons[ours].status);
    }
    result = ProcessShellScreenInput(screen);
    /* a right-click registered by the help control pops up its string -
       none for our controls, so show our own */
    if (ours >= 0 && HELP_RIGHT_CLICK != 0) {
        HELP_RIGHT_CLICK = 0;
        ShowMessageViaUiDll(k_buttons[ours].help);
    }

    if (MOD_HercBaySellNextHerc) {
        if (result == RESULT_SELL) {
            /* the main view's background, before the confirm view draws */
            CopyLeftPanel(g_sellPanel, FALSE);
            g_sellPanelSaved = TRUE;
        } else if (result == RESULT_SELL_CONFIRMED && SellToNextHerc(screen)) {
            return 0;
        }
    }
    if (SCREEN_CONTROLS(screen) != g_controls || result == 0)
        return result;
    switch (ButtonAt(screen, result - 1)) {
    case BTN_SAVE: {
        HWND wnd = GetActiveWindow();
        if (wnd != NULL)
            PostMessageA(wnd, WM_COMMAND, CMD_SAVE_HERC_CONFIG, 0);
        return 0;
    }
    case BTN_PREV:
        SwitchHerc(screen, -1);
        return 0;
    case BTN_NEXT:
        SwitchHerc(screen, 1);
        return 0;
    }
    /* UpdateHercUpgradeScreen may now switch views (repair or sell confirm,
       component shop): SetHercUpgradeButtonsState hides Done, repaints the
       button column and redraws every control in this same frame, before
       ours would follow Done next frame - so hide them now. If the main view
       stays, the next frame shows them again with Done. */
    for (b = 0; b < BTN_COUNT; b++)
        CTRL_STATE(g_buttons[b]) = (CTRL_STATE(g_buttons[b]) & ~STATE_DISPLAY) | STATE_HIDDEN;
    EraseButtons();
    return result;
}

DEFINE_HOOK(HandleHercUpgradeInput, 0x4199e8, "\x53\x56\x8B\x5C\x24\x0C",
            HandleHercUpgradeInput_Port);
