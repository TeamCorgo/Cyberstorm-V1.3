/*
 * RefreshCommCompanyStats @ 0x414933 - fills the Career Status values of the
 * Comm screen (OpenCommScreen, after the commscrn.box layout is loaded): one
 * text control per caption, from GetCompanySummary.
 *
 * C port of the original: same calls, order and arguments, plus - while
 * MOD_PointsToNextRank is on - a "Point to next promotion:" row under Ore
 * Mined (its hover/right-click help: HandleCommScreenInput.c).
 * The layout has no spare row there, but it does have an unused caption/value
 * pair below it (a4c, 0x4b2458 / 0x4b26fc: the original leaves the value
 * unfilled and fills the other spare row with a blank), so that pair is moved
 * up one row under Ore Mined, shown, and filled in.
 *
 * Points: the company's promotion credits (campaign +0x442; +1 per won
 * mission, +3 per won Military mission) against the credits the next rank
 * needs (RankEntry.wMoneyBonusUnits of g_RankTable[rank + 1], what
 * ApplyMissionOutcomeToCompany compares). A next rank whose entry is 0 is
 * earned by a chapter-finale (elite) mission, not by credits: "Elite".
 * The last rank has none: "-".
 */
#include "community.h"
#include <stdio.h>
#include <string.h>

/* GetCompanySummary's out struct (0x30 bytes) */
#define SUMMARY_TITLE(s)        (*(const char **)((s) + 0x04))
#define SUMMARY_DATE(s)         (*(DWORD *)((s) + 0x08))
#define SUMMARY_ORE(s)          (*(int *)((s) + 0x0c))
#define SUMMARY_CYBRIDS(s)      (*(int *)((s) + 0x10))
#define SUMMARY_ATTEMPTED(s)    (*(int *)((s) + 0x14))
#define SUMMARY_COMPLETED(s)    (*(int *)((s) + 0x18))
#define SUMMARY_HERCS(s)        ((s)[0x20])
#define SUMMARY_MAX_HERCS(s)    ((s)[0x21])
#define SUMMARY_BIODERMS(s)     ((s)[0x22])
#define SUMMARY_MAX_BIODERMS(s) ((s)[0x23])
#define SUMMARY_CREDITS(s)      (*(int *)((s) + 0x24))

/* value strings (the game's sprintf buffers) and their formats */
#define BUF_RANK         ((char *)0x4b1f44)
#define BUF_DATE         ((char *)0x4b1fa8)
#define BUF_ORE          ((char *)0x4b1fb4)
#define BUF_HERCS        ((char *)0x4b1fc0)
#define BUF_MAX_HERCS    ((char *)0x4b1fcc)
#define BUF_BIODERMS     ((char *)0x4b1fd8)
#define BUF_MAX_BIODERMS ((char *)0x4b1fe4)
#define BUF_CREDITS      ((char *)0x4b1ff0)
#define BUF_CYBRIDS      ((char *)0x4b1ffc)
#define BUF_ATTEMPTED    ((char *)0x4b2008)
#define BUF_COMPLETED    ((char *)0x4b2014)
#define FMT_STR          ((const char *)0x48a995)   /* "%s" */
#define FMT_DATE         ((const char *)0x48a998)   /* "%4d.%2d" */
#define FMT_ORE          ((const char *)0x48a9a0)
#define FMT_CYBRIDS      ((const char *)0x48a9a4)
#define FMT_ATTEMPTED    ((const char *)0x48a9a8)
#define FMT_COMPLETED    ((const char *)0x48a9ac)
#define FMT_HERCS        ((const char *)0x48a9b0)
#define FMT_MAX_HERCS    ((const char *)0x48a9b4)
#define FMT_BIODERMS     ((const char *)0x48a9b8)
#define FMT_MAX_BIODERMS ((const char *)0x48a9bc)
#define FMT_CREDITS      ((const char *)0x48a9c0)
#define STR_BLANK        ((const char *)0x48a9c4)   /* " " */

/* value text controls */
#define CTL_RANK         ((void *)0x4b2528)
#define CTL_DATE         ((void *)0x4b24c0)
#define CTL_ORE          ((void *)0x4b2730)
#define CTL_HERCS        ((void *)0x4b255c)
#define CTL_MAX_HERCS    ((void *)0x4b2590)
#define CTL_BIODERMS     ((void *)0x4b25c4)
#define CTL_MAX_BIODERMS ((void *)0x4b25f8)
#define CTL_CREDITS      ((void *)0x4b24f4)
#define CTL_CYBRIDS      ((void *)0x4b262c)
#define CTL_ATTEMPTED    ((void *)0x4b2660)
#define CTL_COMPLETED    ((void *)0x4b2694)
#define CTL_SPARE_BLANK  ((void *)0x4b26c8)

/* the rows the new one is placed by */
#define CAP_ORE          ((BYTE *)0x4b248c)         /* "Ore Mined" (a4d) */
#define CAP_LAST_STAT    ((BYTE *)0x4b23f0)         /* the caption row above it (a4a) */
#define VAL_ORE          ((BYTE *)0x4b2730)
#define CAP_SPARE        ((BYTE *)0x4b2458)         /* unused caption (a4c) */
#define VAL_SPARE        ((BYTE *)0x4b26fc)         /* its unused value */

/* control fields */
#define CTL_Y(c)         (*(int *)((c) + 4))
#define CTL_STATE(c)     (*(DWORD *)((c) + 0x14))   /* 0xa00000 bits = hidden */
#define CTL_STATE_MASK   0xff1fffffu

/* the campaign object (CAMPAIGN); the rank table is RANK_TABLE (game.h) */
#define COMPANY_RANK        (*((BYTE *)CAMPAIGN + 0x43e))
#define COMPANY_CREDITS     (*(int *)((BYTE *)CAMPAIGN + 0x442))
#define LAST_RANK           14

static char g_pointsText[16];

static void ShowPointsToNextRank(void)
{
    int pitch = CTL_Y(CAP_ORE) - CTL_Y(CAP_LAST_STAT);
    int rank = COMPANY_RANK, need = 0;

    if (rank < LAST_RANK)
        need = *(const WORD *)(RANK_TABLE + (rank + 1) * RANK_ENTRY_SIZE);
    if (need > 0)
        sprintf_s(g_pointsText, sizeof(g_pointsText), "%d",
                  need > COMPANY_CREDITS ? need - COMPANY_CREDITS : 0);
    else if (rank < LAST_RANK)
        strcpy_s(g_pointsText, sizeof(g_pointsText), "Elite");
    else
        strcpy_s(g_pointsText, sizeof(g_pointsText), "-");

    CTL_Y(CAP_SPARE) = CTL_Y(CAP_ORE) + pitch;
    CTL_Y(VAL_SPARE) = CTL_Y(VAL_ORE) + pitch;
    /* shown only where Ore Mined is: this can run while mission select (view 3,
       Career Status hidden) is up; SetCommScreenViewButtons shows it in view 2 */
    CTL_STATE(CAP_SPARE) = (CTL_STATE(CAP_SPARE) & CTL_STATE_MASK) | (CTL_STATE(CAP_ORE) & ~CTL_STATE_MASK);
    CTL_STATE(VAL_SPARE) = (CTL_STATE(VAL_SPARE) & CTL_STATE_MASK) | (CTL_STATE(VAL_ORE) & ~CTL_STATE_MASK);
    AssignTextControlString(CAP_SPARE, "Point to next promotion:");
    AssignTextControlString(VAL_SPARE, g_pointsText);
}

static void __cdecl RefreshCommCompanyStats_Port(void)
{
    BYTE s[0x30];

    GetCompanySummary(CAMPAIGN, s);
    GameSprintf(BUF_RANK, FMT_STR, SUMMARY_TITLE(s));
    GameSprintf(BUF_DATE, FMT_DATE, SUMMARY_DATE(s) / 10, SUMMARY_DATE(s) % 10);
    GameSprintf(BUF_ORE, FMT_ORE, SUMMARY_ORE(s));
    GameSprintf(BUF_CYBRIDS, FMT_CYBRIDS, SUMMARY_CYBRIDS(s));
    GameSprintf(BUF_ATTEMPTED, FMT_ATTEMPTED, SUMMARY_ATTEMPTED(s));
    GameSprintf(BUF_COMPLETED, FMT_COMPLETED, SUMMARY_COMPLETED(s));
    GameSprintf(BUF_HERCS, FMT_HERCS, (unsigned)SUMMARY_HERCS(s));
    GameSprintf(BUF_MAX_HERCS, FMT_MAX_HERCS, (unsigned)SUMMARY_MAX_HERCS(s));
    GameSprintf(BUF_BIODERMS, FMT_BIODERMS, (unsigned)SUMMARY_BIODERMS(s));
    GameSprintf(BUF_MAX_BIODERMS, FMT_MAX_BIODERMS, (unsigned)SUMMARY_MAX_BIODERMS(s));
    GameSprintf(BUF_CREDITS, FMT_CREDITS, SUMMARY_CREDITS(s));
    AssignTextControlString(CTL_RANK, BUF_RANK);
    AssignTextControlString(CTL_DATE, BUF_DATE);
    AssignTextControlString(CTL_ORE, BUF_ORE);
    AssignTextControlString(CTL_HERCS, BUF_HERCS);
    AssignTextControlString(CTL_MAX_HERCS, BUF_MAX_HERCS);
    AssignTextControlString(CTL_BIODERMS, BUF_BIODERMS);
    AssignTextControlString(CTL_MAX_BIODERMS, BUF_MAX_BIODERMS);
    AssignTextControlString(CTL_CREDITS, BUF_CREDITS);
    AssignTextControlString(CTL_CYBRIDS, BUF_CYBRIDS);
    AssignTextControlString(CTL_ATTEMPTED, BUF_ATTEMPTED);
    AssignTextControlString(CTL_COMPLETED, BUF_COMPLETED);
    AssignTextControlString(CTL_SPARE_BLANK, STR_BLANK);

    if (MOD_PointsToNextRank)
        ShowPointsToNextRank();
}

DEFINE_HOOK(RefreshCommCompanyStats, 0x414933, "\x53\x56\x57\x55\x83\xEC\x30\x89\xE0",
            RefreshCommCompanyStats_Port);
