/*
 * ExportSelectedHercDesign @ 0x41c7a3 - menu command 0x7537, File > Save Herc
 * Configuration, on the Herc Upgrade screen (also the Save button of
 * MOD_HercBaySaveButton, hooks\HandleHercUpgradeInput.c): SaveHercConfigFile
 * asks for a .hrc file and writes the selected herc's (+0x3dc) design to it.
 *
 * C port of the original: same call. While MOD_HercSaveDefaultName is on, the
 * file name box starts with "<tech #> <herc name>" - e.g. "02 Hammerfall": the
 * herc's technology level (the highest unlock rank of the parts in its 23
 * slots; Technology Level 0 = Ensign's) in 2 digits, then its name. The game
 * clears its path buffer before the dialog, so the name goes through
 * Shell_SetDefaultFileName to the file dialog hooks (hooks\Shell.c) for this
 * one dialog.
 *
 * While MOD_HercSaveAddsToBuyList is on, Save Herc Configuration also adds the
 * design to the Herc Buy list - even when the file dialog is cancelled or the
 * write fails - as if the file were loaded there with Load Herc
 * Configuration (LoadHercSummaryFromFile), without its dialog: the same
 * 0x2c-byte record (BuildHercSummary, what SaveHercSummaryToFile writes) is
 * appended to the custom design list (+0x70d3) of both the player company
 * and the Herc Bay working copy, so it stays whether or not the screen's
 * changes are kept. Skipped quietly when the list already holds the same
 * design (name, rank and parts), when the buy list is full (100, the limit
 * ImportHercDesignToBuyList enforces) or when the rank is too low.
 */
#include "community.h"
#include <stdio.h>
#include <string.h>

#define SaveHercConfigFile  GAME_FN(0x47852f, int, (void *company, int herc))
#define GetHercByIndex      GAME_FN(0x43c40e, BYTE *, (void *company, int index))  /* 1-based */
#define HercRecordNameText  GAME_FN(0x439d2c, const char *, (BYTE *herc))
#define BuildHercSummary    GAME_FN(0x43b912, char *, (char *summary, BYTE *herc))
#define CrtOperatorNew      GAME_FN(0x47ebcc, void *, (UINT size))
#define WORKING_COMPANY     ((void *)0x4a70b8)

#define SUMMARY_SIZE        0x2c        /* name[16], rank, 23 item ids, next */
#define SUMMARY_KEY         0x28        /* bytes that identify a design */
#define SUMMARY_RANK(s)     (((const BYTE *)(s))[0x10])
#define SUMMARY_NEXT(s)     (*(BYTE **)((BYTE *)(s) + 0x28))
#define COMPANY_CUSTOMS(c)  (*(BYTE **)((BYTE *)(c) + 0x70d3))
#define COMPANY_RANK(c)     (((const BYTE *)(c))[0x43e])
#define BUY_LIST_MAX        100

#define HERC_SLOTS          23          /* 0 chassis .. 22 internal 4 */
#define ITEM_RANK(item)     (((const BYTE *)(item))[0x09])   /* ItemHeader.unlockRank */

/* the herc's technology level: its most advanced part's unlock rank */
static int HercTechLevel(BYTE *herc)
{
    int slot, tech = 0;

    for (slot = 0; slot < HERC_SLOTS; slot++) {
        const BYTE *item = GetHercSlotItemRecord(herc, slot, -1);
        if (item != NULL && ITEM_RANK(item) > tech)
            tech = ITEM_RANK(item);
    }
    return tech;
}

/* append a copy of summary to company's custom designs, unless it's there */
static BOOL AddCustomDesign(void *company, const char *summary)
{
    BYTE *d, *last = NULL, *copy;

    for (d = COMPANY_CUSTOMS(company); d != NULL; d = SUMMARY_NEXT(d)) {
        if (memcmp(d, summary, SUMMARY_KEY) == 0)
            return FALSE;
        last = d;
    }
    copy = CrtOperatorNew(SUMMARY_SIZE);
    if (copy == NULL)
        return FALSE;
    memcpy(copy, summary, SUMMARY_SIZE);
    SUMMARY_NEXT(copy) = NULL;
    if (last == NULL)
        COMPANY_CUSTOMS(company) = copy;
    else
        SUMMARY_NEXT(last) = copy;
    return TRUE;
}

/* MOD_HercSaveAddsToBuyList: the saved design joins the Herc Buy list */
static void AddSavedDesignToBuyList(BYTE *rec)
{
    char summary[SUMMARY_SIZE];

    BuildHercSummary(summary, rec);
    if (SUMMARY_RANK(summary) > COMPANY_RANK(CAMPAIGN)) {
        Log("Save Herc Configuration: not added to the buy list (rank %d needed)\r\n",
            SUMMARY_RANK(summary));
        return;
    }
    if (HercBuyCatalog_Count(CAMPAIGN) >= BUY_LIST_MAX) {
        Log("Save Herc Configuration: not added to the buy list (list full)\r\n");
        return;
    }
    if (!AddCustomDesign(CAMPAIGN, summary)) {
        Log("Save Herc Configuration: already in the buy list\r\n");
        return;
    }
    AddCustomDesign(WORKING_COMPANY, summary);
    Log("Save Herc Configuration: added \"%.16s\" to the buy list\r\n", summary);
}

static void __cdecl ExportSelectedHercDesign_Port(BYTE *screen)
{
    int herc = screen[0x3dc];
    BYTE *rec = GetHercByIndex(WORKING_COMPANY, herc + 1);

    if (MOD_HercSaveDefaultName) {
        char name[64];

        if (rec != NULL) {
            sprintf_s(name, sizeof(name), "%02d %.18s", HercTechLevel(rec), HercRecordNameText(rec));
            Log("Save Herc Configuration: herc %d \"%s\"\r\n", herc + 1, name);
            Shell_SetDefaultFileName(name);
        }
    }
    SaveHercConfigFile(WORKING_COMPANY, herc);     /* 1 saved, 0 cancelled, -1 failed */
    if (MOD_HercSaveAddsToBuyList && rec != NULL)
        AddSavedDesignToBuyList(rec);
    Shell_SetDefaultFileName(NULL);
}

DEFINE_HOOK(ExportSelectedHercDesign, 0x41c7a3, "\x31\xC0\x8B\x54\x24\x04",
            ExportSelectedHercDesign_Port);
