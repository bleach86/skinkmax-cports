// platform_skinkmax.c: Implements the platform subsystem for Skink Max,
// from Linux itself (libskinkmax) and the core's chips, with
// libskinkmax-sdl's SDL for the keyboard, the mouse and the pads:
//
//   console : the one the game runs on, put back as it ends
//   sound   : the PC speaker on a voice of the GUS (/dev/gus), libgus's
//             gusspeaker.h, retuned as the speaker's timer was, at ticks
//             of the PC's timer, libskinkmax's
//   files   : the game's in ~/.local/share/games/<game> if there, else
//             in /usr/share/games/<game>, their names in either case;
//             Chocolate Keen's settings and the game's saves in
//             ~/.local/share/chocolate-keen, made if need be (both
//             $XDG_DATA_HOME's, if set)

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>

#include "SDL.h"

#include "platform/platform.h"
#include <gusspeaker.h>
#include <libskinkmax.h>

/* ----------------------------------------------------------------- time */

void CK_PlatformSleepMs(unsigned int ms) {
    SM_Sleep((int)ms);
}

/* ------------------------------------------------------------- the sound */

static bool skinkmax_gusOpen;
static bool skinkmax_timerRunning;

/* The speaker's timer counts down from divisor at 1.193182 MHz: a tone
 * of 1193182 / divisor Hz */
void CK_PlatformSpeaker(uint16_t divisor) {
    gus_speaker_tone(divisor ? SM_PIT_RATE / divisor : 0);
}

bool CK_PlatformSoundStart(void (*tick)(void), unsigned int divisor) {
    if (skinkmax_timerRunning) {
        return true;
    }
    skinkmax_gusOpen = gus_speaker_open() == 0;
    if (!skinkmax_gusOpen) {
        fprintf(stderr, SKINKMAX_GAME ": no GUS: %s\n", strerror(errno));
    }
    if (SM_TimerStart(tick, SM_PIT_NS(divisor)) != 0) {
        return false;
    }
    skinkmax_timerRunning = true;
    return true;
}

static void skinkmax_soundStop(void) {
    if (skinkmax_timerRunning) {
        SM_TimerStop();
        skinkmax_timerRunning = false;
    }
    if (skinkmax_gusOpen) {
        gus_speaker_close();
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
