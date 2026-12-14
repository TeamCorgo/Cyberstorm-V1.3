/*
 * GameFlow_ScreenDispatcher @ 0x405338 - per-frame handler of the title
 * screen, called by GameApp_DispatchScreenEvents while app->screen == 1.
 * C port of the original: same calls, order and arguments, except while
 * MOD_DirectExit is on (exit quits at once, no SEQUEL.ART screen). A new
 * campaign's intro promo is the rank 0 promotion video: MOD_SkipPromotionVideos
 * skips it in hooks\ConsumePromotionPending.c (Campaign_CheckAndConsumeFlag).
 */
#include "community.h"

/* play csintro.avi and come back to a freshly initialised title screen */
static void Title_PlayIntroMovie(GameApp *app)
{
    Screen_CloseAndFadeOut(TITLE_SCREEN);
    Surface_ZeroPixelBuffer(SHELL_BACKBUF);
    Surface_BlitToDisplay(DISPLAY);
    Surface_ClearBuffer(DISPLAY, Color_GetBlack());
    Surface_BlitToDisplay(DISPLAY);
    Screen_InvalidateDirtyRect(DISPLAY);
    Video_PlayAVI(STR_CSINTRO);
    g_inputPollPending = 1;
    Input_PollButtonState(app->input);
    Surface_ZeroPixelBuffer(SHELL_BACKBUF);
    Surface_BlitToDisplay(DISPLAY);
    PreBattleScreen_Init(TITLE_SCREEN, app->input, 0);
}

/* switch to the menu screen of the current game mode (1: main menu, 2-3:
   new/continue); any other mode leaves the screen alone */
static void Title_OpenGameMenu(GameApp *app)
{
    DWORD mode = g_gameMode;
    int arg = (int)app->menuArg;

    if (mode == 1) {
        app->screen = 5;
        MainMenuScreen_Shutdown(MAIN_MENU_SCREEN);
        InitMainMenuScreen(MAIN_MENU_SCREEN, app->input, arg);
        app->returnScreen = 5;
    } else if (mode == 2 || mode == 3) {
        app->screen = 0x23;
        MainMenuScreen_NewOrContinue_Shutdown(NEW_OR_CONTINUE);
        InitMainMenuScreen_NewOrContinue(NEW_OR_CONTINUE, app->input, arg);
        app->returnScreen = 0x23;
    }
}

/* new campaign (events 10-12): leave the title screen for the score screen
   (campaign flag pending, mode 1) or the game menu. The caller then sets the
   attacking side. The promo screen ends by opening the game menu with arg 1;
   with MOD_SkipPromotionVideos the flag reads as clear and it goes there at
   once (g_scoreFromCampaign set by the hook: the Herc Bay greets a new
   campaign by it). */
static void Title_StartCampaign(GameApp *app)
{
    g_titleFlxArmed = 0;
    Screen_CloseAndFadeOut(TITLE_SCREEN);
    app->menuArg = 1;
    if (g_gameMode == 1 && Campaign_CheckAndConsumeFlag(CAMPAIGN)) {
        app->screen = 0x20;
        ScoreScreen_Init(SCORE_SCREEN, app->input, 999);
        g_scoreFromCampaign = 1;
    } else {
        Title_OpenGameMenu(app);
    }
}

/* Esc / exit: show SEQUEL.ART until a key or mouse release, then quit */
static void Title_ShowSequelArtAndQuit(GameApp *app)
{
    PaletteScreen_FadeOut();
    Surface_ClearBuffer(DISPLAY, 0);
    Surface_BlitToDisplay(DISPLAY);
    SnapshotRectState_AndInvalidate(DIRTY_RECT);

    if (LoadBackgroundBitmap_AndBlit(STR_SEQUEL_ART, SHELL_PALETTE)) {
        g_sequelArtShown = 1;
        BlitFullBitmap_ToDest(SHELL_SURFACE, SHELL_BACKBUF, 0, 0);
        if (g_palPatch)
            PatchPaletteRange_FromSource(SHELL_PALETTE, PALETTE_PATCH_SRC, 0xab, 0x25);
        PostProcessLoadedPalette(SHELL_PALETTE, g_palAltMode ? 3 : 1);
        SetPaletteRange_ClampedToUsableSlots(SHELL_PALETTE, 0, 0x100);
        ProcessWindowsMessages();
        Audio_PlaySoundEffect(0x1e, NULL);
        Surface_BlitToDisplay(DISPLAY);
        Input_ClearState();

        for (;;) {
            g_inputPollPending = 1;
            Input_PollButtonState(app->input);
            if (g_keyScan != 0 ||
                MOUSE_RELEASED(app->buttons, MOUSE_LEFT) ||
                MOUSE_RELEASED(app->buttons, MOUSE_RIGHT))
                break;
            Input_ProcessFrame(app);
            FrameRateLimiter_WaitAndFlip(app);
        }

        PaletteScreen_FadeOut();
        Surface_ClearBuffer(DISPLAY, 0);
        Surface_BlitToDisplay(DISPLAY);
        SnapshotRectState_AndInvalidate(DIRTY_RECT);
    }
    app->vtbl[GAMEAPP_SHUTDOWN](app, 0);
}

static void __cdecl GameFlow_ScreenDispatcher_Port(GameApp *app)
{
    int ev;

    /* replay the title music/FLX every 9 s (the first expiry only arms it) */
    if (Timer_HasElapsed(TITLE_FLX_TIMER)) {
        Timer_Set(TITLE_FLX_TIMER, 9000);
        if (g_titleFlxArmed)
            PreBattleScreen_InitMusicAndFLX(TITLE_SCREEN);
        else
            g_titleFlxArmed = 1;
    }

    if (g_introEnabled && g_attractArmed && Timer_HasElapsed(ATTRACT_TIMER)) {
        /* 2 minutes idle on the top menu: replay the intro movie */
        Title_PlayIntroMovie(app);
        Timer_Set(TITLE_FLX_TIMER, 9000);
        Timer_Set(ATTRACT_TIMER, 120000);
    } else {
        ev = Screen_GetCurrentEvent(TITLE_SCREEN);
        if (ev == 0 && g_keyScan == 1)      /* Esc */
            ev = 5;

        switch (ev) {
        case 1:
            Screen_SetMode(TITLE_SCREEN, 1);
            g_attractArmed = 0;
            break;

        case 2:
            SwapHelpContextId(8);     /* #Multi_Player_Menu */
            Screen_SetMode(TITLE_SCREEN, 2);
            g_attractArmed = 0;
            break;

        case 3:     /* intro movie */
            Title_PlayIntroMovie(app);
            Timer_Set(TITLE_FLX_TIMER, 9000);
            break;

        case 4:     /* score screen, back to the title afterwards */
            app->returnScreen = 1;
            app->screen = 0x20;
            Screen_CloseAndFadeOut(TITLE_SCREEN);
            ScoreScreen_Init(SCORE_SCREEN, app->input, 2000);
            Timer_Set(TITLE_FLX_TIMER, 9000);
            break;

        case 5:     /* exit */
            if (MOD_DirectExit)
                // User wants to quit the game, skip CS2 promotion nag
                app->vtbl[GAMEAPP_SHUTDOWN](app, 0);
            else
                Title_ShowSequelArtAndQuit(app);
            break;

        case 6:     /* load game */
            Campaign_SetGameMode(CAMPAIGN, 1);
            g_titleFlxArmed = 0;
            SaveGame_LoadFromFile(NULL, 1);
            break;

        case 7:
            Campaign_SetSingleMission(CAMPAIGN, 1);
            Campaign_SetGameMode(CAMPAIGN, 1);
            g_titleFlxArmed = 0;
            Screen_SetMode(TITLE_SCREEN, 3);
            break;

        case 8:
            Campaign_SetGameMode(CAMPAIGN, 0);
            g_titleFlxArmed = 0;
            Screen_CloseAndFadeOut(TITLE_SCREEN);
            app->screen = 0x22;
            SkirmishSetup_Init(SKIRMISH_SETUP, app->input);
            break;

        case 9:     /* back to the top menu */
            SwapHelpContextId(5);     /* #Main_Menu */
            g_titleFlxArmed = 0;
            Screen_SetMode(TITLE_SCREEN, 0);
            Timer_Set(ATTRACT_TIMER, 120000);
            g_attractArmed = 1;
            break;

        case 10:    /* new campaign, side 0 (the original sets it up front) */
            app->side = 0;
            Title_StartCampaign(app);
            Campaign_SetAttackingSide(CAMPAIGN, 0);
            Campaign_GenerateMissionSlots(CAMPAIGN);
            break;

        case 11:    /* new campaign, side 1 / 2 */
        case 12:
            Title_StartCampaign(app);
            app->side = (BYTE)(ev - 10);
            Campaign_SetAttackingSide(CAMPAIGN, ev - 10);
            Campaign_GenerateMissionSlots(CAMPAIGN);
            break;

        case 13:
            g_titleFlxArmed = 0;
            Screen_SetMode(TITLE_SCREEN, 1);
            break;

        case 16:    /* load game, mode 3 */
            Campaign_SetGameMode(CAMPAIGN, 3);
            if (SaveGame_LoadFromFile(NULL, 1)) {
                g_titleFlxArmed = 0;
                Screen_CloseAndFadeOut(TITLE_SCREEN);
                app->menuArg = 0;
                Title_OpenGameMenu(app);
            }
            break;

        case 17:    /* new game, mode 3 */
            Campaign_SetGameMode(CAMPAIGN, 3);
            g_titleFlxArmed = 0;
            Screen_CloseAndFadeOut(TITLE_SCREEN);
            app->menuArg = 1;
            Title_OpenGameMenu(app);
            break;

        case 18:
            Network_InitMultiplayerSetup(app);
            break;

        case 19:    /* back to the top menu, single mission */
            SwapHelpContextId(5);     /* #Main_Menu */
            Campaign_SetSingleMission(CAMPAIGN, 1);
            g_titleFlxArmed = 0;
            Screen_SetMode(TITLE_SCREEN, 0);
            Timer_Set(ATTRACT_TIMER, 120000);
            g_attractArmed = 1;
            break;
        }
    }

    /* top menu bar: a fresh left click on item 0 restarts the title music/FLX */
    ev = UI_UpdateTopMenu(TITLE_SCREEN);
    if (!MOUSE_PRESSED(app->buttons, MOUSE_LEFT))
        ev = -1;
    if (ev == 0) {
        Timer_Set(TITLE_FLX_TIMER, 9000);
        PreBattleScreen_InitMusicAndFLX(TITLE_SCREEN);
    }
}

DEFINE_HOOK(GameFlow_ScreenDispatcher, 0x405338, "\x53\x56\x57\x55\x89\xE5\x83\xEC\x0C\x8B\x5D\x14",
            GameFlow_ScreenDispatcher_Port);
