// platform_skinkmax.c: Implements the platform subsystem for Skink Max,
// from Linux itself (libskinkmax) and the core's chips, with
// libskinkmax-sdl's SDL for the keyboard, the mouse and the pads:
//
//   console : the one the game runs on, put back as it ends
//   sound   : the PC speaker, as a looped square wave on a voice of the
//             GUS (/dev/gus, through libgus, as Skink Max's Omnispeak
//             has it), retuned as the speaker's
//             timer was, at ticks of the PC's timer from a thread
//   files   : the game's in ~/.local/share/games/<game> if there, else
//             in /usr/share/games/<game>, their names in either case;
//             Chocolate Keen's settings and the game's saves in
//             ~/.local/share/chocolate-keen, made if need be (both
//             $XDG_DATA_HOME's, if set)

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>

#include "SDL.h"

#include "platform/platform.h"
#include <dosgus.h>
#include <libskinkmax.h>

#define PC_PIT_RATE 1193182

/* ----------------------------------------------------------------- time */

void CK_PlatformSleepMs(unsigned int ms) {
    SM_Sleep((int)ms);
}

/* ------------------------------------------------------------- the sound */

/* Timer 1's rate, at whose ticks the library's commands reach the card,
 * and the length of its queue */
#define GUS_TICKS_PER_SECOND 140
#define GUS_QUEUE_SIZE 4096
/* The fewest voices the card plays, at 44.1 kHz; the speaker's is the
 * first */
#define GUS_VOICES 14
#define PC_VOICE 0
/* One cycle of a square wave, played at this many times the tone's
 * frequency, at a quarter of full volume (Chocolate Doom's
 * SQUARE_WAVE_AMP, 0x2000 of 0x7fff) */
#define PC_WAVE_LENGTH 16
#define PC_VOLUME (16384 / 4)

static bool skinkmax_gusOpen;
static int skinkmax_pcFrequency; // what the voice plays, 0: silent

static void skinkmax_gusStart(void) {
    uint8_t square[PC_WAVE_LENGTH];
    gus_wave_t wave;
    gus_layer_t layer;
    gus_instrument_t instrument;

    if (gus_open(0, GUS_QUEUE_SIZE, 0) < 0) {
        fprintf(stderr, SKINKMAX_GAME ": no GUS: %s\n", strerror(errno));
        return;
    }

    __gus_lock();
    gus_reset(GUS_VOICES, 0);
    gus_do_tempo(GUS_TICKS_PER_SECOND);

    for (int i = 0; i < PC_WAVE_LENGTH; i++) {
        square[i] = (i < PC_WAVE_LENGTH / 2) ? 0xff : 0x01;
    }
    memset(&wave, 0, sizeof(wave));
    memset(&layer, 0, sizeof(layer));
    memset(&instrument, 0, sizeof(instrument));
    wave.format = GUS_WAVE_INVERT | GUS_WAVE_LOOP;
    wave.begin.ptr = square;
    wave.size = PC_WAVE_LENGTH;
    wave.loop_start = 0;
    wave.loop_end = wave.size << 4;
    layer.wave = &wave;
    instrument.mode = layer.mode = wave.mode = GUS_INSTR_SIMPLE;
    instrument.number.instrument = 1;
    instrument.info.layer = &layer;

    if (gus_memory_alloc(&instrument) == 0) {
        // Looping silently until the speaker sounds
        gus_do_voice_start(PC_VOICE, 1, 1000 * PC_WAVE_LENGTH, 0, 7 << 10);
        gus_do_flush();
        skinkmax_gusOpen = true;
    }
    __gus_unlock();

    if (!skinkmax_gusOpen) {
        gus_close(0);
        fprintf(stderr, SKINKMAX_GAME ": no room in the GUS's memory\n");
    }
}

/* The speaker's timer counts down from divisor at 1.193182 MHz: a tone
 * of 1193182 / divisor Hz */
void CK_PlatformSpeaker(uint16_t divisor) {
    int frequency = divisor ? PC_PIT_RATE / divisor : 0;

    if (!skinkmax_gusOpen || (frequency == skinkmax_pcFrequency)) {
        return;
    }
    __gus_lock();
    if (frequency == 0) {
        gus_do_voice_volume(PC_VOICE, 0);
    } else {
        gus_do_voice_frequency(PC_VOICE, frequency * PC_WAVE_LENGTH);
        if (skinkmax_pcFrequency == 0) {
            gus_do_voice_volume(PC_VOICE, PC_VOLUME);
        }
    }
    gus_do_flush();
    __gus_unlock();
    skinkmax_pcFrequency = frequency;
}

/* The PC's timer, a thread */
static void (*skinkmax_tick)(void);
static unsigned int skinkmax_tickDivisor;
static volatile bool skinkmax_timerRunning;
static pthread_t skinkmax_timerThread;

static void *skinkmax_timer(void *arg) {
    struct timespec next, now;
    long long nextNs, nowNs;

    (void)arg;
    clock_gettime(CLOCK_MONOTONIC, &now);
    nextNs = (long long)now.tv_sec * 1000000000LL + now.tv_nsec;

    while (skinkmax_timerRunning) {
        nextNs += (long long)skinkmax_tickDivisor * 1000000000LL / PC_PIT_RATE;
        next.tv_sec = (time_t)(nextNs / 1000000000LL);
        next.tv_nsec = (long)(nextNs % 1000000000LL);
        while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL) == EINTR) {
        }
        skinkmax_tick();

        // Fallen far behind (stopped in a debugger, say): from now on
        clock_gettime(CLOCK_MONOTONIC, &now);
        nowNs = (long long)now.tv_sec * 1000000000LL + now.tv_nsec;
        if (nowNs - nextNs > 50000000LL) {
            nextNs = nowNs;
        }
    }
    return NULL;
}

bool CK_PlatformSoundStart(void (*tick)(void), unsigned int divisor) {
    if (skinkmax_timerRunning) {
        return true;
    }
    skinkmax_gusStart();
    skinkmax_tick = tick;
    skinkmax_tickDivisor = divisor;
    skinkmax_timerRunning = true;
    if (pthread_create(&skinkmax_timerThread, NULL, skinkmax_timer, NULL) != 0) {
        skinkmax_timerRunning = false;
        return false;
    }
    return true;
}

static void skinkmax_soundStop(void) {
    if (skinkmax_timerRunning) {
        skinkmax_timerRunning = false;
        pthread_join(skinkmax_timerThread, NULL);
    }
    if (skinkmax_gusOpen) {
        gus_close(0);
        skinkmax_gusOpen = false;
    }
}

/* ------------------------------------------------------- start and stop */

bool CK_PlatformStart(void) {
    if (SM_ConsoleOpen() != 0) {
        fprintf(stderr, SKINKMAX_GAME ": no console to run on\n");
        return false;
    }
    // The keyboard's, the mouse's and the pads' events, SDL's
    SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK);
    return true;
}

void CK_PlatformShutdown(void) {
    skinkmax_soundStop();
    SM_ConsoleRestore();
}

/* ------------------------------------------------------------ the files */

// $XDG_DATA_HOME, or ~/.local/share
static bool skinkmax_dataHome(char *out, size_t size) {
    const char *data = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    int written;

    if (data && *data) {
        written = snprintf(out, size, "%s", data);
    } else if (home && *home) {
        written = snprintf(out, size, "%s/.local/share", home);
    } else {
        return false;
    }
    return (written > 0) && ((size_t)written < size);
}

// dir/name, name as it is in dir in whatever case (the game asks in
// upper case, as DOS's names were; copies may be in either)
static bool skinkmax_gameFilePath(const char *dir, const char *name, char *outPath, size_t outPathSize) {
    DIR *d = opendir(dir);
    struct dirent *entry = NULL;
    int written;

    if (d) {
        while ((entry = readdir(d)) && strcasecmp(entry->d_name, name)) {
        }
    }
    written = snprintf(outPath, outPathSize, "%s/%s", dir, entry ? entry->d_name : name);
    if (d) {
        closedir(d);
    }
    return (written > 0) && ((size_t)written < outPathSize);
}

bool CK_PlatformBuildExternalGameDataPath(const char *relativePath, char *outPath, size_t outPathSize) {
    char dir[512];
    size_t len;

    if (!skinkmax_dataHome(dir, sizeof(dir))) {
        return false;
    }
    len = strlen(dir);
    if (len + sizeof("/games/" SKINKMAX_GAME) > sizeof(dir)) {
        return false;
    }
    strcat(dir, "/games/" SKINKMAX_GAME);
    return skinkmax_gameFilePath(dir, relativePath, outPath, outPathSize);
}

bool CK_PlatformBuildRoDataPath(const char *relativePath, char *outPath, size_t outPathSize) {
    return skinkmax_gameFilePath("/usr/share/games/" SKINKMAX_GAME, relativePath, outPath, outPathSize);
}

void CK_PlatformEnsureRwMiscDir(void) {
    char path[512];
    size_t len;

    if (!skinkmax_dataHome(path, sizeof(path))) {
        return;
    }
    len = strlen(path);
    if (len + sizeof("/chocolate-keen") > sizeof(path)) {
        return;
    }
    // Each directory down to it, as mkdir -p
    strcat(path, "/chocolate-keen");
    for (char *slash = strchr(path + 1, '/'); slash; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        mkdir(path, 0755);
        *slash = '/';
    }
    mkdir(path, 0755);
}

bool CK_PlatformBuildRwMiscPath(const char *filename, char *outPath, size_t outPathSize) {
    char base[512];
    int written;

    if (!skinkmax_dataHome(base, sizeof(base))) {
        return false;
    }
    written = snprintf(outPath, outPathSize, "%s/chocolate-keen/%s", base, filename);
    return (written > 0) && ((size_t)written < outPathSize);
}

/* ------------------------------------------------ the input as upstream's */

// As input_stub.c: no platform input of its own, and no launcher
void CK_PlatformPrepareInput(void) {
}

bool CK_PlatformPollInputState(CK_PlatformInputState_T *state) {
    (void)state;
    return false;
}

void CK_PlatformApplyInputPolicy(const CK_PlatformInputState_T *state, bool isWaitingForCharInput) {
    (void)state;
    (void)isWaitingForCharInput;
}

uint16_t CK_PlatformPreferredPlayer1ControlType(uint16_t currentControlType, int numOfJoysticks) {
    (void)numOfJoysticks;
    return currentControlType;
}

void CK_PlatformApplyDefaultJoystickCalibration(int16_t joystickCtrl[4][3]) {
    (void)joystickCtrl;
}

bool CK_PlatformShouldAutoShowLauncher(int availableEpisodes) {
    (void)availableEpisodes;
    return false;
}
