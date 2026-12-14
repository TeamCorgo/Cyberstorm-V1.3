/*
 * HandleMainMenuInput @ 0x408360 - Herc Base (MainMenu screen 0x4aebe0) input
 * step, called by UpdateMainMenuScreen every frame: reads the clicked control,
 * re-shows the 11 menu items unless a popup is up (+0x146), and with nothing
 * clicked tracks the 'mainmenu' hotspot under the cursor - highlighting the
 * building (HighlightMainMenuButton) and its menu item (display state 2).
 * A keyboard pick of items 1..5 highlights its building. Returns the
 * activated control's result from ProcessShellScreenInput (0 = none).
 *
 * C port of the original: same calls, order and arguments, except while
 * MOD_HercBaseSaveButton, MOD_HercBaseRepairButton or MOD_HercBaseLinkButton
 * is on in single player. The menu (Herc Bay, Bioderm Facility, Herc Command
 * Center, Launch Mission, Return to General Menu, 20 px rows from y 37 in
 * mainmenu.box) then gets three items at the right edge of the 640x480
 * screen, 6 px in: "Save Game" level with Return to General Menu, "Quick
 * Repair" one row above it and "Auto Link" above that. The screen's 24-entry
 * control table is swapped for a copy with three clones of the Bioderm
 * Facility menu item appended: Save (index 0x18, result 0x19),
 * Repair (index 0x19, result 0x1a) and Link (index 0x1a, result
 * 0x1b), none with a hotkey. A menu item's text is left-aligned and clipped
 * to its width, so each is narrowed to 9 px past its text (GetTextWidth),
 * lining their text up on the right. They are hidden while the menu items are (popups) or when their mod is off, show their own status bar
 * text while hovered and post menu command 0x7531, File > Save Game, 0x7cf8,
 * Special > Quickly repair everything, or 0x7cf9, Special > AutoLink any
 * unlinked units. Auto Link first does what the Bioderm Link screen's Unlink
 * All and Autolink buttons do, with only the "Autolink engaged" voice, on
 * the campaign company itself (those buttons work on that screen's working
 * copy); its 0x7cf9 then finds nothing left to link and just refreshes the
 * menu. CloseMainMenuScreen puts the original table back, so the next
 * LoadShellScreenLayout reads its 24 entries.
 */
#include "community.h"
#include <string.h>

#define GetShellScreenClickedControl GAME_FN(0x42604d, int, (void *screen, void *input))
#define ProcessShellScreenInput      GAME_FN(0x425ba1, int, (void *screen))
#define HighlightMainMenuButton      GAME_FN(0x40823c, void, (void *screen, int index, int hover))
#define ShowMessageViaUiDll          GAME_FN(0x477295, void, (const char *text))
#define HELP_RIGHT_CLICK    GAME_VAR(0x4ae94c, int)   /* help control +0x24 */
#define SetStatusTextString          GAME_FN(0x4762c5, void, (const char *text))  /* status id -1 */
#define UnassignAllPilots            GAME_FN(0x43cd6c, void, (void *company))
#define AutoAssignPilotsToHercs      GAME_FN(0x43c844, int, (void *company))
#define GetTextWidth                 GAME_FN(0x47cc10, int, (void *font, const char *text))
#define g_appControlFonts            ((void **)0x48f368)     /* by menu item +0x2a */

#define g_shellInput        ((void *)0x4bb78c)
#define MAINMENU_REGION     ((const char *)0x48a1f6)            /* "mainmenu" */
#define g_mainMenuClicked   GAME_VAR(0x4ae948, int)     /* control, or 100 + hotspot; it is the
                                                           help control's (0x4ae928) string
                                                           index, shown as 0x259 + it */
#define MENU_ITEM(i)        ((BYTE *)0x4ae654 + (i) * 0x2c)   /* 11 menu items */

#define SCREEN_CONTROLS(s)  (*(BYTE ***)((BYTE *)(s) + 0x14))
#define SCREEN_COUNT(s)     (*(DWORD *)((BYTE *)(s) + 0x1c))
#define SCREEN_POPUP(s)     (*(int *)((BYTE *)(s) + 0x146))
#define SCREEN_PICKED(s)    (*(int *)((BYTE *)(s) + 0x14a))

#define CTRL_RECT(c)        ((int *)(c))                      /* x, y, w, h */
#define CTRL_STATE(c)       (*(DWORD *)((BYTE *)(c) + 0x14))
#define CTRL_HOTKEY(c)      (*(int *)((BYTE *)(c) + 0x18))
#define ITEM_TEXT(c)        (*(const char **)((BYTE *)(c) + 0x20))
#define ITEM_FONT(c)        (*((BYTE *)(c) + 0x2a))
#define STATE_DISPLAY       0x00e00000u                       /* 0 shown, 2 highlighted, 5 hidden */
#define STATE_HIGHLIGHT     0x00400000u
#define STATE_HIDDEN        0x00a00000u

#define MENU_CONTROLS       0x18
#define IDX_BIODERM         1           /* the second row */
#define IDX_HERCBAY         2           /* the top row */
#define SCREEN_W            640
#define ITEM_MARGIN         6
#define ITEM_TEXT_PAD       9           /* item width past its text */
#define GAME_MODE_CAMPAIGN  1

/* our items, appended in this order: control index MENU_CONTROLS + i,
   result MENU_CONTROLS + i + 1 */
enum { ITEM_SAVE, ITEM_REPAIR, ITEM_LINK, ITEM_COUNT };

static const struct {
    const char *text;
    int width;          /* clips the text, if its font is not loaded to measure it */
    int row;            /* menu row, 0 = Herc Bay */
    WORD command;
    const char *status;
    const char *help;
} k_items[ITEM_COUNT] = {
    { "Save Game", 104, 4, 0x7531, "Save the current game state",
      "Save your current career to a file.  You can return to it later with Load Career "
      "on the General menu." },
    { "Quick Repair", 114, 3, 0x7cf8, "Quickly repair everything",
      "Repair everything at once, as Special > Quickly repair everything does." },
    { "Auto Link", 86, 2, 0x7cf9, "Unlink all, then AutoLink every Herc",
      "Unlink every Bioderm, then link the best Bioderms to the best Hercs, as the Bioderm "
      "Link screen's Unlink All and Autolink buttons do." },
};

static BYTE  g_items[ITEM_COUNT][0x2c];
static BYTE *g_controls[MENU_CONTROLS + ITEM_COUNT];
static BYTE **g_gameControls;                   /* the table we replaced */

static BOOL ItemEnabled(int i)
{
    switch (i) {
    case ITEM_SAVE:   return MOD_HercBaseSaveButton;
    case ITEM_REPAIR: return MOD_HercBaseRepairButton;
    default:          return MOD_HercBaseLinkButton;
    }
}

/* our item index for control index `ctl`, -1 for the game's */
static int ItemAt(BYTE *screen, int ctl)
{
    if (SCREEN_CONTROLS(screen) != g_controls || ctl < MENU_CONTROLS ||
        ctl >= MENU_CONTROLS + ITEM_COUNT)
        return -1;
    return ctl - MENU_CONTROLS;
}

static void Attach(BYTE *screen)
{
    BYTE **ctl = SCREEN_CONTROLS(screen);
    const int *top = CTRL_RECT(ctl[IDX_HERCBAY]);
    const int *next = CTRL_RECT(ctl[IDX_BIODERM]);
    int i;

    g_gameControls = ctl;
    memcpy(g_controls, ctl, MENU_CONTROLS * sizeof(*ctl));
    for (i = 0; i < ITEM_COUNT; i++) {
        BYTE *item = g_items[i];
        int *r = CTRL_RECT(item);

        g_controls[MENU_CONTROLS + i] = item;
        memcpy(item, ctl[IDX_BIODERM], sizeof(g_items[i]));   /* vtable, font, colours, size */
        r[2] = k_items[i].width;
        if (g_appControlFonts[ITEM_FONT(item)] != NULL) {
            int w = GetTextWidth(g_appControlFonts[ITEM_FONT(item)], k_items[i].text);
            if (w > 0)
                r[2] = w + ITEM_TEXT_PAD;
        }
        r[0] = SCREEN_W - ITEM_MARGIN - r[2];
        r[1] = top[1] + k_items[i].row * (next[1] - top[1]);
        ITEM_TEXT(item) = k_items[i].text;
        CTRL_HOTKEY(item) = 0;                              /* no keyboard shortcut */
        *(WORD *)(item + 0x16) &= 0xfef9;                   /* ResetMenuItem */
        *(DWORD *)(item + 0x24) = 0;
    }

    SCREEN_CONTROLS(screen) = g_controls;
    SCREEN_COUNT(screen) = MENU_CONTROLS + ITEM_COUNT;
    InvalidateShellScreenControls(screen);
}

void HercBaseSaveButton_Detach(void *screen)
{
    if (g_gameControls == NULL || SCREEN_CONTROLS(screen) != g_controls)
        return;
    SCREEN_CONTROLS(screen) = g_gameControls;
    SCREEN_COUNT(screen) = MENU_CONTROLS;
    g_gameControls = NULL;
}

/* per frame: attach on a freshly opened screen, hide ours with the menu */
static void UpdateItems(BYTE *screen)
{
    DWORD display;
    int i;

    if ((!MOD_HercBaseSaveButton && !MOD_HercBaseRepairButton && !MOD_HercBaseLinkButton) ||
        g_gameMode != GAME_MODE_CAMPAIGN) {
        if (SCREEN_CONTROLS(screen) == g_controls) {
            HercBaseSaveButton_Detach(screen);
            InvalidateShellScreenControls(screen);
        }
        return;
    }
    if (SCREEN_CONTROLS(screen) != g_controls) {
        /* a reopen that bypassed Detach keeps our count on the game's table */
        if (SCREEN_COUNT(screen) == MENU_CONTROLS + ITEM_COUNT)
            SCREEN_COUNT(screen) = MENU_CONTROLS;
        if (SCREEN_COUNT(screen) != MENU_CONTROLS)
            return;
        Attach(screen);
    }
    /* only hidden or shown: Bioderm's highlight follows its building */
    display = (CTRL_STATE(g_controls[IDX_BIODERM]) & STATE_DISPLAY) == STATE_HIDDEN ?
              STATE_HIDDEN : 0;
    for (i = 0; i < ITEM_COUNT; i++)
        CTRL_STATE(g_items[i]) = (CTRL_STATE(g_items[i]) & ~STATE_DISPLAY) |
                                 (ItemEnabled(i) ? display : STATE_HIDDEN);
}

/* the Bioderm Link screen's Unlink All (ReleaseEveryPilotToStandby @ 0x41059d)
   then Autolink (AutoCrewHercsFromStandby @ 0x41060c), on the campaign company,
   with only Autolink's voice */
static void RelinkAll(void)
{
    UnassignAllPilots(CAMPAIGN);
    if (AutoAssignPilotsToHercs(CAMPAIGN)) {
        /* the button's 500 ms lead-in: queued alone, the clip's double start
           in the voice pump (0x46cd23, 0x46cd3e) is heard as a second "engaged" */
        PlayVoiceMessage(0, 500);
        PlayVoiceMessage(100, 0);                   /* "Autolink engaged" */
    }
}

static int __cdecl HandleMainMenuInput_Port(BYTE *screen)
{
    int clicked, hotspot, i, item, result;

    if (*(void **)(screen + 0x10) == NULL)
        return 0;

    clicked = GetShellScreenClickedControl(screen, g_shellInput);
    g_mainMenuClicked = clicked;
    if (SCREEN_POPUP(screen) == 0)
        for (i = 0; i < 11; i++)
            CTRL_STATE(MENU_ITEM(i)) &= ~STATE_DISPLAY;
    UpdateItems(screen);
    if (clicked < 0) {
        hotspot = SCREEN_POPUP(screen) == 0 ? LoadPlyAndFindHotspotUnderMouse(MAINMENU_REGION) : -1;
        HighlightMainMenuButton(screen, hotspot, 1);
        if (hotspot >= 0) {
            g_mainMenuClicked = hotspot + 100;
            if (hotspot <= 3)
                CTRL_STATE(MENU_ITEM(hotspot)) =
                    (CTRL_STATE(MENU_ITEM(hotspot)) & ~STATE_DISPLAY) + STATE_HIGHLIGHT;
        }
    }
    item = ItemAt(screen, clicked);
    if (item >= 0) {
        /* the help control shows string 0x259 + this index (here an unrelated
           one): give the status bar our own text instead */
        g_mainMenuClicked = -1;
        SetStatusTextString(k_items[item].status);
    }
    if (clicked >= 1 && clicked <= 5) {
        HighlightMainMenuButton(screen, clicked - 1, 0);
        SCREEN_PICKED(screen) = clicked;
    }
    result = ProcessShellScreenInput(screen);
    /* a right-click registered by the help control pops up its string -
       none for our controls, so show our own */
    if (item >= 0 && SCREEN_CONTROLS(screen) == g_controls && HELP_RIGHT_CLICK != 0) {
        HELP_RIGHT_CLICK = 0;
        ShowMessageViaUiDll(k_items[item].help);
    }

    item = result > 0 ? ItemAt(screen, result - 1) : -1;
    if (item >= 0) {
        HWND wnd = GetActiveWindow();
        if (wnd != NULL) {
            if (item == ITEM_LINK)
                RelinkAll();
            PostMessageA(wnd, WM_COMMAND, k_items[item].command, 0);
        }
        return 0;
    }
    return result;
}

DEFINE_HOOK(HandleMainMenuInput, 0x408360, "\x53\x56\x57\x8B\x74\x24\x10",
            HandleMainMenuInput_Port);
