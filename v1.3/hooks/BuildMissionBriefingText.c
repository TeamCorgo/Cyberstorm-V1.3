/*
 * BuildMissionBriefingText @ 0x43e3ac - builds the Mission Briefing text for
 * mission slot 0..9 (planet, region, type, objectives, pay/bonus, promotion,
 * ...) in the game's text buffer and returns a heap copy (0x4c9344).
 *
 * C port of the original: same calls, order and arguments (FormatString
 * formats into the format buffer, AppendToTextBuffer adds it to the text),
 * plus - while MOD_PointsToNextRank is on - the rank points the mission earns
 * on the "Promotion: None" line, which becomes "Earns 3 rank points". The points are what
 * WouldMissionPromote adds: 3 for a Military mission (type 2), 1 otherwise.
 * When the next rank is earned by a chapter-finale (elite) mission instead
 * (its rank table entry is 0), the line reads "None (elite mission required)".
 * "Upon mission completion" (the mission promotes) is left alone, and so is
 * "None" at the top rank, where points no longer count.
 */
#include "community.h"
#include <stdio.h>

/* BuildMissionInfo's out struct, as ints (offsets from the original's frame) */
#define INFO_REGION        0    /* -0x5c */
#define INFO_WORLD         1
#define INFO_TYPE          2    /* 2 Military, 3 chapter finale */
#define INFO_PAY_B5        6    /* -0x44 */
#define INFO_BONUS_C3      7    /* -0x40: bonus block present */
#define INFO_VAL_BF        8
#define INFO_VAL_B4        9
#define INFO_VAL_9F        10
#define INFO_VAL_C4        11
#define INFO_TEXT_A        12   /* char * */
#define INFO_TEXT_B        13   /* char * */
#define INFO_VAL_AEE3_A    14
#define INFO_VAL_AEE3_B    15
#define INFO_VAL_DC        16
#define INFO_TEXT_C        17   /* char * */
#define INFO_VAL_DF        21
#define INFO_VAL_E0        22
#define INFO_INTS          23   /* 0x5c bytes */

/* text styling strings the formats take */
#define C17C ((const char *)0x49417c)
#define C184 ((const char *)0x494184)
#define C18C ((const char *)0x49418c)
#define C1A0 ((const char *)0x4941a0)
#define C1A8 ((const char *)0x4941a8)
#define C1B0 ((const char *)0x4941b0)
#define C1C8 ((const char *)0x4941c8)

#define S(a)          ((const char *)(a))
#define POOL(id)      GetPoolString(SHELL_TEXT, (id), 1)
#define TEXT_BUFFER   ((char *)0x4fb944)
#define FORMAT_BUFFER ((char *)0x50b944)
#define g_briefingText   GAME_VAR(0x4c9344, char *)
#define g_briefingUnset  GAME_VAR(0x4941e4, int)   /* no heap copy yet */
#define TYPE_TEXT_ID(t)  (*(const int *)(0x4941f4 + (t) * 8))
#define TYPE_TEXT_ARG(t) (*(const int *)(0x4941f8 + (t) * 8))

#define COMPANY_RANK  (*((BYTE *)CAMPAIGN + 0x43e))
#define LAST_RANK     14
/* RANK_TABLE (game.h): RankEntry +0 = credits needed */

static char *__cdecl BuildMissionBriefingText_Port(void *campaign, int slot)
{
    int info[INFO_INTS];
    int promotes, type;
    const char *a, *b;

    if (slot < 0 || slot > 9)
        return NULL;

    BuildMissionInfo((int *)((BYTE *)campaign + 8 + slot * 0x58), info);
    promotes = WouldMissionPromote(campaign, info);
    SetFormatBuffer(FORMAT_BUFFER, 0x4000);
    ClearTextBuffer();

    a = POOL(0x97);
    AppendToTextBuffer(FormatString(S(0x48adfc), C1C8, C1A0, C18C, a));
    AppendToTextBuffer(S(0x48ae06));

    b = GetRegionName(info[INFO_REGION]);
    a = POOL(0x99);
    AppendToTextBuffer(FormatString(S(0x48ae08), C1C8, C17C, a, C1B0, C184, b));

    b = GetWorldName(info[INFO_REGION], info[INFO_WORLD]);
    a = POOL(0x9a);
    AppendToTextBuffer(FormatString(S(0x48ae17), C17C, a, C1B0, C184, b));

    type = info[INFO_TYPE];
    b = POOL(type < 0 || type >= 4 ? 0xc9 : TYPE_TEXT_ID(type));
    a = POOL(0xc7);
    AppendToTextBuffer(FormatString(S(0x48ae24), C17C, a, C1B0, TYPE_TEXT_ARG(type), b));

    a = POOL(0xb4);
    AppendToTextBuffer(FormatString(S(0x48ae31), C17C, a, C1B0, C184, info[INFO_VAL_B4]));

    b = POOL(0xb6);
    a = POOL(0xb5);
    AppendToTextBuffer(FormatString(S(0x48ae3e), C17C, a, C1B0, C184, info[INFO_PAY_B5], b));

    /* "Promotion:" */
    a = POOL(0xb7);
    AppendToTextBuffer(FormatString(S(0x48ae4e), C17C, a, C1B0, C184));
    if (promotes) {
        a = POOL(0xba);                     /* Upon mission completion */
        AppendToTextBuffer(FormatString(S(0x48ae58), a));
    } else {
        a = POOL(0xc6);                     /* None */
        if (MOD_PointsToNextRank && COMPANY_RANK < LAST_RANK) {
            char line[96];
            int points = type == 2 ? 3 : 1;
            int need = *(const WORD *)(RANK_TABLE + (COMPANY_RANK + 1) * RANK_ENTRY_SIZE);
            if (need > 0)
                sprintf_s(line, sizeof(line), "Earns %d rank point%s", points, points == 1 ? "" : "s");
            else
                sprintf_s(line, sizeof(line), "%s (elite mission required)", a);
            AppendToTextBuffer(FormatString(S(0x48ae5c), line));
        } else {
            AppendToTextBuffer(FormatString(S(0x48ae5c), a));
        }
    }
    AppendToTextBuffer(S(0x48ae60));

    a = POOL(0xbc);
    AppendToTextBuffer(FormatString(S(0x48ae62), C17C, a));

    if (info[INFO_VAL_9F]) {
        a = POOL(0x9f);
        AppendToTextBuffer(FormatString(S(0x48ae69), C17C, C1A8, a, C1B0, C184, info[INFO_VAL_9F]));
    }

    b = POOL(0xc0);
    a = POOL(0xbf);
    AppendToTextBuffer(FormatString(S(0x48ae78), C17C, C1A8, a, C1B0, C184, info[INFO_VAL_BF], b));

    if (info[INFO_BONUS_C3]) {
        AppendToTextBuffer(S(0x48ae8a));
        a = POOL(0xc2);
        AppendToTextBuffer(FormatString(S(0x48ae8c), C17C, a));
        b = POOL(0xb1);
        a = POOL(0xc3);
        AppendToTextBuffer(FormatString(S(0x48ae93), C17C, C1A8, a, C1B0, C184, info[INFO_BONUS_C3], b));
        if (info[INFO_VAL_C4]) {
            a = POOL(0xc4);
            AppendToTextBuffer(FormatString(S(0x48aea5), C17C, C1A8, a, C1B0, C184, info[INFO_VAL_C4]));
        }
    }

    if (info[INFO_TEXT_A]) {
        AppendToTextBuffer(S(0x48aeb4));
        AppendToTextBuffer(FormatString(S(0x48aeb6), C1C8));
        AppendToTextBuffer((const char *)(UINT_PTR)info[INFO_TEXT_A]);
        AppendToTextBuffer(S(0x48aeb9));
    }
    if (info[INFO_TEXT_B]) {
        AppendToTextBuffer(S(0x48aebb));
        AppendToTextBuffer(FormatString(S(0x48aebd), C1C8, info[INFO_TEXT_B]));
    }

    AppendToTextBuffer(S(0x48aec3));
    AppendToTextBuffer(S(0x48aec5));
    a = POOL(0xdc);
    AppendToTextBuffer(FormatString(S(0x48aec7), C17C, C1A0, a, info[INFO_VAL_DC]));
    AppendToTextBuffer(S(0x48aed3));
    AppendToTextBuffer(FormatString(S(0x48aed5), C1C8));
    AppendToTextBuffer((const char *)(UINT_PTR)info[INFO_TEXT_C]);
    AppendToTextBuffer(S(0x48aed8));
    AppendToTextBuffer(S(0x48aeda));

    a = POOL(0xde);
    AppendToTextBuffer(FormatString(S(0x48aedc), C17C, a));
    AppendToTextBuffer(FormatString(S(0x48aee3), C184, C1A8, info[INFO_VAL_AEE3_A], C17C, info[INFO_VAL_AEE3_B]));
    AppendToTextBuffer(S(0x48aef4));

    a = POOL(0xdf);
    AppendToTextBuffer(FormatString(S(0x48aef6), C17C, a));
    AppendToTextBuffer(FormatString(S(0x48aefd), C17C, C1A8, info[INFO_VAL_DF]));
    AppendToTextBuffer(S(0x48af05));

    a = POOL(0xe0);
    AppendToTextBuffer(FormatString(S(0x48af07), C17C, a));
    AppendToTextBuffer(FormatString(S(0x48af0e), C17C, C1A8, info[INFO_VAL_E0]));
    AppendToTextBuffer(S(0x48af16));

    if (g_briefingUnset == 0)
        GameFreeArray(g_briefingText);
    else
        g_briefingUnset = 0;
    {
        size_t n = GameStrlen(TEXT_BUFFER) + 1;
        g_briefingText = (char *)GameAlloc(n);
        GameMemset(g_briefingText, 0, n);
        GameStrcpy(g_briefingText, TEXT_BUFFER);
    }
    return g_briefingText;
}

DEFINE_HOOK(BuildMissionBriefingText, 0x43e3ac, "\x53\x56\x57\x55\x89\xE5\x83\xEC\x5C",
            BuildMissionBriefingText_Port);
