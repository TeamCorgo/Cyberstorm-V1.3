/*
 * ManualTopicStub @ 0x476412 - the game's help entry point (F1 = the current
 * screen's topic, the Communications Strategy Tips button, the Bio Room pilot
 * panel's bioderm bio): called with a HelpLink.bin topic id (MANUAL_TOPICS),
 * -1 = the current screen's (g_nHelpContextId, set by SwapHelpContextId). The
 * shipped EXE has the help compiled out: the stub is a lone RET, and
 * OpenManualTopic right after it (MANUAL\MVIEWER2.EXE on the topic) is dead
 * code.
 *
 * COMMUNITY_HelpMode ([HELP] Mode) picks what opens, from the topic's row in
 * community\help.csv (read on each call):
 *   Online   its Online URL in the browser, else the online guide's contents
 *   Offline   manual.pdf at its Offline page, else page 1
 *
 * help.csv: header row, then MVB,Online,Offline - MVB the topic name as
 * HelpLink.bin has it ("#Tutorial"), Online its URL, Offline its manual.pdf
 * page.
 *
 * Not in g_hooks[]: MinHook can't hook a 1-byte function, so
 * ManualTopicStub_Install writes the jmp itself over the stub and the first
 * bytes of the dead OpenManualTopic.
 */
#include "community.h"
#include "mods\mods.h"
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STUB_ADDR       0x476412
#define STUB_BYTES      "\xC3\x56\x57\x55\x81"  /* ret | OpenManualTopic: push esi/edi/ebp, sub esp */
#define HELP_FILE       "community\\help.csv"
#define HELP_INDEX_URL  "https://www.corgo.org/cs-help/index.html"
#define COL_ONLINE      1
#define COL_OFFLINE     2

/* column `col` (0 = MVB) of topic `name`'s row in HELP_FILE into out, else FALSE */
static BOOL FindHelpColumn(const char *name, int col, char *out, size_t size)
{
    char path[MAX_PATH], line[1024], *field, *end;
    HMODULE module;
    FILE *f = NULL;
    BOOL found = FALSE;
    int i;

    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)FindHelpColumn, &module);
    if (!SiblingPath(module, HELP_FILE, path) || fopen_s(&f, path, "r") != 0) {
        Log("%s not found\r\n", HELP_FILE);
        return FALSE;
    }
    while (!found && fgets(line, sizeof(line), f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if ((field = strchr(line, ',')) == NULL)
            continue;
        *field++ = '\0';
        if (strcmp(line, name) != 0)
            continue;
        for (i = 1; i < col && field != NULL; i++)
            if ((field = strchr(field, ',')) != NULL)
                field++;
        if (field == NULL)
            break;
        end = field + strcspn(field, ",");
        *end = '\0';
        if (*field != '\0' && (size_t)(end - field) < size) {
            memcpy(out, field, (size_t)(end - field) + 1);
            found = TRUE;
        }
    }
    fclose(f);
    return found;
}

static void __cdecl ManualTopicStub_Port(int topic)
{
    char value[1024];
    const char *name;
    int page;

    if (topic < 0)
        topic = g_nHelpContextId;
    name = GetPoolString(MANUAL_TOPICS, topic, 1);
    if (name == NULL)
        name = "";
    if (COMMUNITY_HelpMode == HELP_OFFLINE) {
        page = FindHelpColumn(name, COL_OFFLINE, value, sizeof(value)) ? atoi(value) : 1;
        Log("help topic %d \"%s\" -> manual.pdf page %d\r\n", topic, name, page);
        Manual_OpenOffline(NULL, page);
        return;
    }
    if (!FindHelpColumn(name, COL_ONLINE, value, sizeof(value)))
        strcpy_s(value, sizeof(value), HELP_INDEX_URL);
    Log("help topic %d \"%s\" -> %s\r\n", topic, name, value);
    ShellExecuteA(NULL, "open", value, NULL, NULL, SW_SHOWNORMAL);
}

void ManualTopicStub_Install(void)
{
    BYTE *stub = (BYTE *)(UINT_PTR)STUB_ADDR;
    DWORD old;

    if (memcmp(stub, STUB_BYTES, sizeof(STUB_BYTES) - 1) != 0) {
        Log("SKIP %-28s 0x%06X  original bytes don't match\r\n", "ManualTopicStub", STUB_ADDR);
        return;
    }
    if (!VirtualProtect(stub, 5, PAGE_EXECUTE_READWRITE, &old)) {
        Log("FAIL %-28s 0x%06X  VirtualProtect\r\n", "ManualTopicStub", STUB_ADDR);
        return;
    }
    stub[0] = 0xE9;     /* jmp ManualTopicStub_Port */
    *(DWORD *)(stub + 1) = (DWORD)(UINT_PTR)ManualTopicStub_Port - (STUB_ADDR + 5);
    VirtualProtect(stub, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), stub, 5);
    Log("OK   %-28s 0x%06X\r\n", "ManualTopicStub", STUB_ADDR);
}
