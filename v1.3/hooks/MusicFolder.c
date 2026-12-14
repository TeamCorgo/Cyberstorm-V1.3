/*
 * MusicFolder.c - MOD_MusicFolder: the game's CD music comes from every .ogg file in
 * the MUSIC and community\music folders, not only Track02-04.ogg.
 *
 * The game plays its music CD through MCI (cdaudio); GOG's _inmm.dll answers those
 * calls with MUSIC\TrackNN.ogg. The game only ever asks for tracks 2-4: track 2 from
 * the Main Menu / MP Base screens (PlayMusicTrack), a random 2-4 from UpdateBattleSim
 * every 15 s while the CD is idle. With the switch on, the four CD functions below are
 * replaced and a thread here streams the files itself through the game's
 * libvorbisfile.dll and waveOut - _inmm.dll is left alone:
 *   battle (UpdateBattleSim)  a random file from either folder, not the last one again
 *   any other track N         TrackNN.ogg (MUSIC first), else a random file
 * UpdateMusicPlayer restarts an ended track as N - 2000 (original bug: menu music never
 * looped); the port adds the 2000 back, so menu music loops.
 * community\music is created when missing, as the place for players' own files.
 * With the switch off, or no .ogg in either folder, every port runs the original code.
 *
 * All four ports live in this one file so the feature comes out as one piece.
 */
#include "community.h"
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {                    /* g_CdAudio (0x513958) */
    MCIDEVICEID dwDeviceId;
    DWORD       dwSkipMediaCheck;
    DWORD       dwFirstTrack;
    DWORD       dwLastTrack;
    int         nPlaying;
} CdAudio;

#define StartCdPlaybackTmsf GAME_FN(0x47d310, void, (CdAudio *cd, int startTrack, int startSec, \
                                                     int endTrack, int endSec))
#define BATTLE_MUSIC_RET    0x44aca8    /* UpdateBattleSim, after PlayCdTrack(rand % 3 + 2) */

#define MAX_FILES   256
#define NBUF        4
#define BUFBYTES    0x8000              /* ~0.19 s of 44.1 kHz stereo per buffer */
#define OV_HOLE     (-3)                /* ov_read: gap in the data, keep reading */

enum { CMD_NONE, CMD_PLAY, CMD_STOP, CMD_QUIT };

typedef int (__cdecl *OvFopenFn)(const char *path, void *vf);
typedef int *(__cdecl *OvInfoFn)(void *vf, int link);      /* vorbis_info: version, channels, rate */
typedef long (__cdecl *OvReadFn)(void *vf, char *buf, int len, int bigendian, int word, int sgned,
                                 int *bitstream);
typedef int (__cdecl *OvClearFn)(void *vf);
typedef MCIERROR (WINAPI *MciSendFn)(MCIDEVICEID dev, UINT msg, DWORD_PTR flags, DWORD_PTR parms);

static OvFopenFn ov_fopen;
static OvInfoFn ov_info;
static OvReadFn ov_read;
static OvClearFn ov_clear;

static int g_state;                 /* 0 not loaded yet, 1 active, -1 off (original code) */
static char *g_files[MAX_FILES];    /* full paths, MUSIC's first */
static int g_count, g_last = -1;

static CRITICAL_SECTION g_cs;
static HANDLE g_thread, g_wake;
static int g_cmd;                   /* CMD_*, under g_cs */
static char g_next[MAX_PATH];       /* file for CMD_PLAY, under g_cs */
static volatile LONG g_playing;     /* a file is queued or playing */

/* mciSendCommandA as the game calls it: _INMM.dll's (GOG), else winmm's */
static MCIERROR SendMci(MCIDEVICEID dev, UINT msg, DWORD_PTR flags, DWORD_PTR parms)
{
    static MciSendFn send;

    if (send == NULL) {
        HMODULE inmm = GetModuleHandleA("_INMM.dll");

        if (inmm != NULL)
            send = (MciSendFn)(void *)GetProcAddress(inmm, "mciSendCommandA");
        if (send == NULL)
            send = mciSendCommandA;
    }
    return send(dev, msg, flags, parms);
}

/* ---------------------------------------------------------------------------
 * Player thread
 * ------------------------------------------------------------------------- */

/* next command (CMD_NONE if none), taking the file name for CMD_PLAY */
static int TakeCommand(char *path)
{
    int cmd;

    EnterCriticalSection(&g_cs);
    cmd = g_cmd;
    g_cmd = CMD_NONE;
    if (cmd == CMD_PLAY)
        strcpy_s(path, MAX_PATH, g_next);
    LeaveCriticalSection(&g_cs);
    return cmd;
}

static BOOL CommandPending(void)
{
    BOOL pending;

    EnterCriticalSection(&g_cs);
    pending = g_cmd != CMD_NONE;
    LeaveCriticalSection(&g_cs);
    return pending;
}

/* streams one file to the end or until a command arrives */
static void StreamFile(const char *path)
{
    static BYTE vf[4096] __attribute__((aligned(16)));     /* OggVorbis_File (~0x2d0 bytes) */
    static char data[NBUF][BUFBYTES];
    WAVEHDR hdr[NBUF];
    WAVEFORMATEX fmt;
    HWAVEOUT wo = NULL;
    HANDLE done = CreateEventA(NULL, FALSE, FALSE, NULL);
    HANDLE waits[2];
    const int *info;
    BOOL eof = FALSE;
    int i, busy, bitstream;

    if (ov_fopen(path, vf) != 0) {
        Log("MusicFolder: can't open %s\r\n", path);
        CloseHandle(done);
        return;
    }
    info = ov_info(vf, -1);
    if (info == NULL) {
        ov_clear(vf);
        CloseHandle(done);
        return;
    }
    memset(&fmt, 0, sizeof(fmt));
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = (WORD)info[1];
    fmt.nSamplesPerSec = (DWORD)info[2];
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = (WORD)(fmt.nChannels * 2);
    fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
    if (waveOutOpen(&wo, WAVE_MAPPER, &fmt, (DWORD_PTR)done, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        Log("MusicFolder: waveOutOpen failed for %s\r\n", path);
        ov_clear(vf);
        CloseHandle(done);
        return;
    }
    memset(hdr, 0, sizeof(hdr));
    for (i = 0; i < NBUF; i++) {
        hdr[i].lpData = data[i];
        hdr[i].dwBufferLength = BUFBYTES;
        waveOutPrepareHeader(wo, &hdr[i], sizeof(hdr[i]));
        hdr[i].dwFlags |= WHDR_DONE;
    }
    Log("MusicFolder: playing %s\r\n", path);

    waits[0] = g_wake;
    waits[1] = done;
    for (;;) {
        /* refill every finished buffer */
        for (i = 0; i < NBUF && !eof; i++) {
            DWORD len = 0;

            if (!(hdr[i].dwFlags & WHDR_DONE))
                continue;
            while (len < BUFBYTES) {
                long n = ov_read(vf, data[i] + len, (int)(BUFBYTES - len), 0, 2, 1, &bitstream);

                if (n == OV_HOLE)
                    continue;
                if (n <= 0) {
                    eof = TRUE;
                    break;
                }
                len += (DWORD)n;
            }
            if (len == 0)
                break;
            hdr[i].dwBufferLength = len;
            hdr[i].dwFlags &= ~WHDR_DONE;
            waveOutWrite(wo, &hdr[i], sizeof(hdr[i]));
        }
        if (eof) {
            busy = 0;
            for (i = 0; i < NBUF; i++)
                if (!(hdr[i].dwFlags & WHDR_DONE))
                    busy++;
            if (busy == 0)
                break;
        }
        if (CommandPending())
            break;
        WaitForMultipleObjects(2, waits, FALSE, INFINITE);
        if (CommandPending())
            break;
    }

    waveOutReset(wo);
    for (i = 0; i < NBUF; i++)
        waveOutUnprepareHeader(wo, &hdr[i], sizeof(hdr[i]));
    waveOutClose(wo);
    ov_clear(vf);
    CloseHandle(done);
}

static DWORD WINAPI PlayerThread(LPVOID arg)
{
    char path[MAX_PATH];
    int cmd;

    UNREFERENCED_PARAMETER(arg);
    for (;;) {
        cmd = TakeCommand(path);
        if (cmd == CMD_NONE) {
            WaitForSingleObject(g_wake, INFINITE);
            continue;
        }
        if (cmd == CMD_QUIT)
            break;
        if (cmd == CMD_PLAY)
            StreamFile(path);
        /* idle unless a newer command came in while this one played */
        EnterCriticalSection(&g_cs);
        if (g_cmd == CMD_NONE)
            InterlockedExchange(&g_playing, 0);
        LeaveCriticalSection(&g_cs);
    }
    return 0;
}

static void SendCommand(int cmd, const char *path)
{
    EnterCriticalSection(&g_cs);
    g_cmd = cmd;
    if (cmd == CMD_PLAY) {
        strcpy_s(g_next, sizeof(g_next), path);
        InterlockedExchange(&g_playing, 1);
    } else
        InterlockedExchange(&g_playing, 0);
    LeaveCriticalSection(&g_cs);
    SetEvent(g_wake);
}

/* ---------------------------------------------------------------------------
 * Playlist
 * ------------------------------------------------------------------------- */

/* adds <game>\<folder>\*.ogg to g_files; the folder is created when missing and `create` */
static void AddFolder(const char *folder, BOOL create)
{
    char dir[MAX_PATH], path[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE find;
    int before = g_count;

    if (!SiblingPath(GetModuleHandleA(NULL), folder, dir))
        return;
    if (create)
        CreateDirectoryA(dir, NULL);
    sprintf_s(path, sizeof(path), "%s\\*.ogg", dir);
    find = FindFirstFileA(path, &fd);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && g_count < MAX_FILES) {
                sprintf_s(path, sizeof(path), "%s\\%s", dir, fd.cFileName);
                g_files[g_count++] = _strdup(path);
            }
        } while (FindNextFileA(find, &fd));
        FindClose(find);
    }
    Log("MusicFolder: %d .ogg file(s) in %s\r\n", g_count - before, dir);
}

/* loads libvorbisfile.dll and lists the .ogg files once (on the first call with the
   switch on); TRUE when the ports should play - follows the switch from then on */
static BOOL MusicFolderActive(void)
{
    char dll[MAX_PATH];
    HMODULE vorbis;

    if (!MOD_MusicFolder)
        return FALSE;
    if (g_state != 0)
        return g_state > 0;
    g_state = -1;
    if (!SiblingPath(GetModuleHandleA(NULL), "libvorbisfile.dll", dll))
        return FALSE;
    vorbis = LoadLibraryA(dll);
    if (vorbis == NULL) {
        Log("MusicFolder: no libvorbisfile.dll - CD music as before\r\n");
        return FALSE;
    }
    ov_fopen = (OvFopenFn)(void *)GetProcAddress(vorbis, "ov_fopen");
    ov_info = (OvInfoFn)(void *)GetProcAddress(vorbis, "ov_info");
    ov_read = (OvReadFn)(void *)GetProcAddress(vorbis, "ov_read");
    ov_clear = (OvClearFn)(void *)GetProcAddress(vorbis, "ov_clear");
    if (!ov_fopen || !ov_info || !ov_read || !ov_clear) {
        Log("MusicFolder: libvorbisfile.dll lacks ov_fopen/ov_info/ov_read/ov_clear\r\n");
        return FALSE;
    }

    AddFolder("MUSIC", FALSE);
    AddFolder("community\\music", TRUE);
    if (g_count == 0)
        return FALSE;

    InitializeCriticalSection(&g_cs);
    g_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    g_thread = CreateThread(NULL, 0, PlayerThread, NULL, 0, NULL);
    if (g_thread == NULL) {
        Log("MusicFolder: CreateThread failed\r\n");
        return FALSE;
    }
    srand(GetTickCount());
    g_state = 1;
    return TRUE;
}

/* a random file index, not the last one played when there is a choice */
static int PickRandom(void)
{
    int i = rand() % g_count;

    if (g_count > 1 && i == g_last)
        i = (i + 1 + rand() % (g_count - 1)) % g_count;
    return i;
}

/* g_files index of TrackNN.ogg (MUSIC's before community\music's), or -1 */
static int FindTrack(int track)
{
    char name[16];
    int i;

    sprintf_s(name, sizeof(name), "Track%02d.ogg", track);
    for (i = 0; i < g_count; i++)
        if (lstrcmpiA(strrchr(g_files[i], '\\') + 1, name) == 0)
            return i;
    return -1;
}

/* ---------------------------------------------------------------------------
 * Ports
 * ------------------------------------------------------------------------- */

/* the CD music last started and not stopped since, for MusicFolder_Refresh */
static CdAudio *g_cd;               /* NULL when none */
static int g_cdTrack;
static BOOL g_cdBattle, g_cdFromFolder;

/* plays CD track nTrack (battle: the random battle pick) from the folders or the CD */
static void PlayTrack(CdAudio *cd, int nTrack, BOOL battle)
{
    int i;

    g_cd = cd;
    g_cdTrack = nTrack;
    g_cdBattle = battle;
    g_cdFromFolder = MusicFolderActive();
    if (!g_cdFromFolder) {
        StartCdPlaybackTmsf(cd, nTrack & 0xff, 0, nTrack + 1, 0);
        return;
    }
    if (nTrack < 1)
        g_cdTrack = nTrack += 2000;     /* UpdateMusicPlayer's restart passes track - 2000 */
    i = battle ? -1 : FindTrack(nTrack);
    if (i < 0)
        i = PickRandom();
    g_last = i;
    cd->nPlaying = 1;
    SendCommand(CMD_PLAY, g_files[i]);
}

/* PlayCdTrack @ 0x47d2f0 - plays CD track nTrack up to the start of the next one */
static void __cdecl PlayCdTrack_Port(CdAudio *cd, int nTrack)
{
    DWORD ret = (DWORD)(UINT_PTR)__builtin_return_address(0);

    PlayTrack(cd, nTrack, ret == BATTLE_MUSIC_RET);
}

/* IsCdAudioIdle @ 0x47d270 - 1 when the CD device is open and not playing */
static int __cdecl IsCdAudioIdle_Port(MCIDEVICEID *dev)
{
    MCI_STATUS_PARMS status;

    if (MusicFolderActive())
        return g_playing == 0;
    if (*dev == 0)
        return 0;
    status.dwItem = MCI_STATUS_MODE;
    SendMci(*dev, MCI_STATUS, MCI_WAIT | MCI_STATUS_ITEM, (DWORD_PTR)&status);
    return status.dwReturn != MCI_MODE_PLAY;
}

/* StopCdAudio @ 0x47d2c0 - stops CD playback */
static void __cdecl StopCdAudio_Port(CdAudio *cd)
{
    g_cd = NULL;
    if (g_state > 0)
        SendCommand(CMD_STOP, NULL);
    if (cd->dwDeviceId != 0)
        SendMci(cd->dwDeviceId, MCI_STOP, 0, 0);
    cd->nPlaying = 0;
}

/* CloseCdAudio @ 0x47d220 - stops and closes the CD device (ShutdownGameSystems) */
static void __cdecl CloseCdAudio_Port(CdAudio *cd)
{
    g_cd = NULL;
    if (g_state > 0) {
        SendCommand(CMD_QUIT, NULL);
        WaitForSingleObject(g_thread, 2000);
        CloseHandle(g_thread);
        g_state = -1;
    }
    if (cd->dwDeviceId == 0)
        return;
    SendMci(cd->dwDeviceId, MCI_STOP, 0, 0);
    cd->nPlaying = 0;
    SendMci(cd->dwDeviceId, MCI_CLOSE, 0, 0);
    cd->dwDeviceId = 0;
}

/* after Help > Mods saved the switches: when the switch changed where the current CD music
   comes from (folders / CD), stop it and start the same track again from the new source,
   so the old song doesn't keep playing next to the new one */
void MusicFolder_Refresh(void)
{
    CdAudio *cd = g_cd;

    if (cd == NULL || MusicFolderActive() == g_cdFromFolder)
        return;
    Log("MusicFolder: switch now %d - restarting CD track %d\r\n", MOD_MusicFolder, g_cdTrack);
    StopCdAudio_Port(cd);
    PlayTrack(cd, g_cdTrack, g_cdBattle);
}

DEFINE_HOOK(PlayCdTrack, 0x47d2f0, "\x8B\x54\x24\x08\x6A\x00", PlayCdTrack_Port);
DEFINE_HOOK(IsCdAudioIdle, 0x47d270, "\x56\x83\xEC\x10\x8B\x54\x24\x18", IsCdAudioIdle_Port);
DEFINE_HOOK(StopCdAudio, 0x47d2c0, "\x53\x8B\x5C\x24\x08", StopCdAudio_Port);
DEFINE_HOOK(CloseCdAudio, 0x47d220, "\x53\x56\x55\x8B\x5C\x24\x10", CloseCdAudio_Port);
