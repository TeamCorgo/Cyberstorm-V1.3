/*
 * ConsumePromotionPending @ 0x441399 - if the company's promotion-pending
 * flag (+0x446) is set, clears it and returns 1. Set by ResetCompany (a new
 * campaign: the rank 0 "intro" promotion) and ApplyMissionOutcomeToCompany
 * (a rank-up). Every caller that gets 1 opens the Promo screen with 999 (the
 * pending promotion's video, segments 0..12) and sets g_scoreFromCampaign,
 * which makes the Herc Bay play its greeting voice (0xd1) next time it opens;
 * on 0 it goes straight on to the Main Menu / Herc base. The callers are the
 * Title screen (new campaign), Mission Debrief, Comm screen, Herc Bay, Bio
 * Room, Top Menu, Mission Brief, OpenShell, UpdateShellState and
 * DispatchShellCommand.
 *
 * C port of the original, except while MOD_SkipPromotionVideos is on: the
 * flag is still consumed and g_scoreFromCampaign still set, but it returns 0,
 * so no caller plays the video. The final promotion is the exception: when
 * the company has reached the last rank (14, Victor, from winning the final
 * Gehenna mission) it returns 1 as the original does, so that video (promo
 * segment 14, which OpenPromoScreen forces at rank 14) still plays. The
 * promotion itself (rank, benefits) is applied by ApplyMissionOutcomeToCompany,
 * not by the video, and the Comm
 * screen's Communications > Previous Promotions buttons (one per rank up to
 * the company's) replay the videos without going through here.
 */
#include "community.h"

#define COMPANY_PROMOTION_PENDING(c)  (*(int *)((BYTE *)(c) + 0x446))
#define COMPANY_RANK(c)               (((const BYTE *)(c))[0x43e])
#define LAST_RANK                     14

static int __cdecl ConsumePromotionPending_Port(void *company)
{
    if (COMPANY_PROMOTION_PENDING(company) == 0)
        return 0;
    COMPANY_PROMOTION_PENDING(company) = 0;
    if (MOD_SkipPromotionVideos && COMPANY_RANK(company) != LAST_RANK) {
        g_scoreFromCampaign = 1;    /* what the caller sets after opening the video */
        return 0;
    }
    return 1;
}

DEFINE_HOOK(ConsumePromotionPending, 0x441399, "\x8B\x44\x24\x04\x83\xB8\x46\x04\x00\x00\x00",
            ConsumePromotionPending_Port);
