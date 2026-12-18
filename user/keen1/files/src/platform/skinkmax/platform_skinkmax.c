// platform_skinkmax.c: Implements the platform subsystem for Skink Max,
// from Linux itself (libskinkmax) and the core's chips, in place of SDL:
//
//   events  : SDL's, for input.c to map as it maps SDL's own:
//             - the keys of the console the game runs on, its
//               keycodes as SDL's scancodes for them
//             - the first two pads, as Omnispeak's port has them: their
//               X and Y as axes 0 and 1, their d-pad as hat 0, their
//               buttons in SDL's game controller order (A, B, X, Y, Back,
//               Guide, Start, the sticks' buttons, the shoulders)
//             - the first mouse's motion and buttons
//   time    : CLOCK_MONOTONIC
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
#include <linux/input.h>

#include "SDL.h"

#include "platform/platform.h"
#include <dosgus.h>
#include <libskinkmax.h>

#define PC_PIT_RATE 1193182

/* ----------------------------------------------------------------- time */

void CK_PlatformSleepMs(unsigned int ms) {
    SM_Sleep((int)ms);
}

uint32_t CK_PlatformGetTicks(void) {
    return (uint32_t)(SM_Micros() / 1000);
}

/* ------------------------------------------------------------ the events */

#define SKINKMAX_EVENT_QUEUE 256
static SDL_Event skinkmax_events[SKINKMAX_EVENT_QUEUE];
static int skinkmax_eventHead, skinkmax_eventCount;

static void skinkmax_pushEvent(const SDL_Event *event) {
    if (skinkmax_eventCount == SKINKMAX_EVENT_QUEUE) {
        return;
    }
    skinkmax_events[(skinkmax_eventHead + skinkmax_eventCount) % SKINKMAX_EVENT_QUEUE] = *event;
    skinkmax_eventCount++;
}

/* The keyboard: Linux's keycodes as SDL's scancodes, as SDL's own
 * (src/events/scancodes_linux.h) has them */
static const SDL_Scancode skinkmax_scancodes[KEY_COMPOSE + 1] = {
    [KEY_ESC] = SDL_SCANCODE_ESCAPE,
    [KEY_1] = SDL_SCANCODE_1,
    [KEY_2] = SDL_SCANCODE_2,
    [KEY_3] = SDL_SCANCODE_3,
    [KEY_4] = SDL_SCANCODE_4,
    [KEY_5] = SDL_SCANCODE_5,
    [KEY_6] = SDL_SCANCODE_6,
    [KEY_7] = SDL_SCANCODE_7,
    [KEY_8] = SDL_SCANCODE_8,
    [KEY_9] = SDL_SCANCODE_9,
    [KEY_0] = SDL_SCANCODE_0,
    [KEY_MINUS] = SDL_SCANCODE_MINUS,
    [KEY_EQUAL] = SDL_SCANCODE_EQUALS,
    [KEY_BACKSPACE] = SDL_SCANCODE_BACKSPACE,
    [KEY_TAB] = SDL_SCANCODE_TAB,
    [KEY_Q] = SDL_SCANCODE_Q,
    [KEY_W] = SDL_SCANCODE_W,
    [KEY_E] = SDL_SCANCODE_E,
    [KEY_R] = SDL_SCANCODE_R,
    [KEY_T] = SDL_SCANCODE_T,
    [KEY_Y] = SDL_SCANCODE_Y,
    [KEY_U] = SDL_SCANCODE_U,
    [KEY_I] = SDL_SCANCODE_I,
    [KEY_O] = SDL_SCANCODE_O,
    [KEY_P] = SDL_SCANCODE_P,
    [KEY_LEFTBRACE] = SDL_SCANCODE_LEFTBRACKET,
    [KEY_RIGHTBRACE] = SDL_SCANCODE_RIGHTBRACKET,
    [KEY_ENTER] = SDL_SCANCODE_RETURN,
    [KEY_LEFTCTRL] = SDL_SCANCODE_LCTRL,
    [KEY_A] = SDL_SCANCODE_A,
    [KEY_S] = SDL_SCANCODE_S,
    [KEY_D] = SDL_SCANCODE_D,
    [KEY_F] = SDL_SCANCODE_F,
    [KEY_G] = SDL_SCANCODE_G,
    [KEY_H] = SDL_SCANCODE_H,
    [KEY_J] = SDL_SCANCODE_J,
    [KEY_K] = SDL_SCANCODE_K,
    [KEY_L] = SDL_SCANCODE_L,
    [KEY_SEMICOLON] = SDL_SCANCODE_SEMICOLON,
    [KEY_APOSTROPHE] = SDL_SCANCODE_APOSTROPHE,
    [KEY_GRAVE] = SDL_SCANCODE_GRAVE,
    [KEY_LEFTSHIFT] = SDL_SCANCODE_LSHIFT,
    [KEY_BACKSLASH] = SDL_SCANCODE_BACKSLASH,
    [KEY_Z] = SDL_SCANCODE_Z,
    [KEY_X] = SDL_SCANCODE_X,
    [KEY_C] = SDL_SCANCODE_C,
    [KEY_V] = SDL_SCANCODE_V,
    [KEY_B] = SDL_SCANCODE_B,
    [KEY_N] = SDL_SCANCODE_N,
    [KEY_M] = SDL_SCANCODE_M,
    [KEY_COMMA] = SDL_SCANCODE_COMMA,
    [KEY_DOT] = SDL_SCANCODE_PERIOD,
    [KEY_SLASH] = SDL_SCANCODE_SLASH,
    [KEY_RIGHTSHIFT] = SDL_SCANCODE_RSHIFT,
    [KEY_KPASTERISK] = SDL_SCANCODE_KP_MULTIPLY,
    [KEY_LEFTALT] = SDL_SCANCODE_LALT,
    [KEY_SPACE] = SDL_SCANCODE_SPACE,
    [KEY_CAPSLOCK] = SDL_SCANCODE_CAPSLOCK,
    [KEY_F1] = SDL_SCANCODE_F1,
    [KEY_F2] = SDL_SCANCODE_F2,
    [KEY_F3] = SDL_SCANCODE_F3,
    [KEY_F4] = SDL_SCANCODE_F4,
    [KEY_F5] = SDL_SCANCODE_F5,
    [KEY_F6] = SDL_SCANCODE_F6,
    [KEY_F7] = SDL_SCANCODE_F7,
    [KEY_F8] = SDL_SCANCODE_F8,
    [KEY_F9] = SDL_SCANCODE_F9,
    [KEY_F10] = SDL_SCANCODE_F10,
    [KEY_NUMLOCK] = SDL_SCANCODE_NUMLOCKCLEAR,
    [KEY_SCROLLLOCK] = SDL_SCANCODE_SCROLLLOCK,
    [KEY_KP7] = SDL_SCANCODE_KP_7,
    [KEY_KP8] = SDL_SCANCODE_KP_8,
    [KEY_KP9] = SDL_SCANCODE_KP_9,
    [KEY_KPMINUS] = SDL_SCANCODE_KP_MINUS,
    [KEY_KP4] = SDL_SCANCODE_KP_4,
    [KEY_KP5] = SDL_SCANCODE_KP_5,
    [KEY_KP6] = SDL_SCANCODE_KP_6,
    [KEY_KPPLUS] = SDL_SCANCODE_KP_PLUS,
    [KEY_KP1] = SDL_SCANCODE_KP_1,
    [KEY_KP2] = SDL_SCANCODE_KP_2,
    [KEY_KP3] = SDL_SCANCODE_KP_3,
    [KEY_KP0] = SDL_SCANCODE_KP_0,
    [KEY_KPDOT] = SDL_SCANCODE_KP_PERIOD,
    [KEY_102ND] = SDL_SCANCODE_NONUSBACKSLASH,
    [KEY_F11] = SDL_SCANCODE_F11,
    [KEY_F12] = SDL_SCANCODE_F12,
    [KEY_KPENTER] = SDL_SCANCODE_KP_ENTER,
    [KEY_RIGHTCTRL] = SDL_SCANCODE_RCTRL,
    [KEY_KPSLASH] = SDL_SCANCODE_KP_DIVIDE,
    [KEY_SYSRQ] = SDL_SCANCODE_PRINTSCREEN,
    [KEY_RIGHTALT] = SDL_SCANCODE_RALT,
    [KEY_HOME] = SDL_SCANCODE_HOME,
    [KEY_UP] = SDL_SCANCODE_UP,
    [KEY_PAGEUP] = SDL_SCANCODE_PAGEUP,
    [KEY_LEFT] = SDL_SCANCODE_LEFT,
    [KEY_RIGHT] = SDL_SCANCODE_RIGHT,
    [KEY_END] = SDL_SCANCODE_END,
    [KEY_DOWN] = SDL_SCANCODE_DOWN,
    [KEY_PAGEDOWN] = SDL_SCANCODE_PAGEDOWN,
    [KEY_INSERT] = SDL_SCANCODE_INSERT,
    [KEY_DELETE] = SDL_SCANCODE_DELETE,
    [KEY_PAUSE] = SDL_SCANCODE_PAUSE,
    [KEY_LEFTMETA] = SDL_SCANCODE_LGUI,
    [KEY_RIGHTMETA] = SDL_SCANCODE_RGUI,
    [KEY_COMPOSE] = SDL_SCANCODE_APPLICATION,
};

static void skinkmax_key(int code, int pressed) {
    SDL_Event event;

    if ((code < 0) || (code > KEY_COMPOSE) || !skinkmax_scancodes[code]) {
        return;
    }
    memset(&event, 0, sizeof(event));
    event.type = pressed ? SDL_KEYDOWN : SDL_KEYUP;
    event.key.state = pressed ? SDL_PRESSED : SDL_RELEASED;
    event.key.keysym.scancode = skinkmax_scancodes[code];
    skinkmax_pushEvent(&event);
}

/* The pads */

#define SKINKMAX_MAX_JOYSTICKS 2

static const uint16_t skinkmax_buttonCodes[] = {
    BTN_SOUTH, BTN_EAST, BTN_WEST, BTN_NORTH, BTN_SELECT, BTN_MODE,
    BTN_START, BTN_THUMBL, BTN_THUMBR, BTN_TL, BTN_TR,
};
#define SKINKMAX_BUTTONS (int)(sizeof(skinkmax_buttonCodes) / sizeof(skinkmax_buttonCodes[0]))

static SM_Pad *skinkmax_joysticks[SKINKMAX_MAX_JOYSTICKS];
static int skinkmax_numJoysticks;

static void skinkmax_findJoysticks(void) {
    while (skinkmax_numJoysticks < SKINKMAX_MAX_JOYSTICKS) {
        SM_Pad *pad = SM_PadOpen(skinkmax_numJoysticks);
        if (!pad) {
            break;
        }
        skinkmax_joysticks[skinkmax_numJoysticks++] = pad;
    }
}

static void skinkmax_joystickEvent(SM_Pad *pad, int type, int code, int value, void *user) {
    int which = (int)(intptr_t)user;
    SDL_Event event;

    memset(&event, 0, sizeof(event));
    if (type == EV_ABS) {
        switch (code) {
        case ABS_X:
        case ABS_Y:
            event.type = SDL_JOYAXISMOTION;
            event.jaxis.which = which;
            event.jaxis.axis = (code == ABS_X) ? 0 : 1;
            event.jaxis.value = (int16_t)value;
            skinkmax_pushEvent(&event);
            break;
        case ABS_HAT0X:
        case ABS_HAT0Y:
            event.type = SDL_JOYHATMOTION;
            event.jhat.which = which;
            event.jhat.hat = 0;
            event.jhat.value = (uint8_t)SM_PadHat(pad, 0);
            skinkmax_pushEvent(&event);
            break;
        }
    } else if (type == EV_KEY) {
        for (int b = 0; b < SKINKMAX_BUTTONS; b++) {
            if (skinkmax_buttonCodes[b] != code) {
                continue;
            }
            event.type = value ? SDL_JOYBUTTONDOWN : SDL_JOYBUTTONUP;
            event.jbutton.which = which;
            event.jbutton.button = b;
            event.jbutton.state = value ? SDL_PRESSED : SDL_RELEASED;
            skinkmax_pushEvent(&event);
        }
    }
}

int CK_PlatformNumJoysticks(void) {
    return skinkmax_numJoysticks;
}

int CK_PlatformJoystickNumAxes(int joystick) {
    (void)joystick;
    return 2;
}

int CK_PlatformJoystickNumHats(int joystick) {
    return ((joystick >= 0) && (joystick < skinkmax_numJoysticks) && SM_PadNumHats(skinkmax_joysticks[joystick])) ? 1 : 0;
}

int CK_PlatformJoystickNumButtons(int joystick) {
    (void)joystick;
    return SKINKMAX_BUTTONS;
}

/* The mouse: libskinkmax's buttons (bit 0 left, 1 right, 2 middle) as SDL's */
static void skinkmax_readMouse(void) {
    static const uint8_t sdlButtons[3] = { SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT, SDL_BUTTON_MIDDLE };
    static unsigned lastButtons;
    unsigned buttons;
    int dx, dy, wheel;
    SDL_Event event;

    SM_PollMouse(&dx, &dy, &buttons, &wheel);
    if (dx || dy) {
        memset(&event, 0, sizeof(event));
        event.type = SDL_MOUSEMOTION;
        event.motion.xrel = dx;
        event.motion.yrel = dy;
        skinkmax_pushEvent(&event);
    }
    for (int b = 0; b < 3; b++) {
        if (((buttons ^ lastButtons) >> b) & 1) {
            memset(&event, 0, sizeof(event));
            event.type = ((buttons >> b) & 1) ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
            event.button.button = sdlButtons[b];
            event.button.state = ((buttons >> b) & 1) ? SDL_PRESSED : SDL_RELEASED;
            skinkmax_pushEvent(&event);
        }
    }
    lastButtons = buttons;
}

int CK_PlatformPollEvent(union SDL_Event *event) {
    if (!skinkmax_eventCount) {
        SM_PollKeyboard(skinkmax_key);
        for (int i = 0; i < skinkmax_numJoysticks; i++) {
            SM_PadPoll(skinkmax_joysticks[i], skinkmax_joystickEvent, (void *)(intptr_t)i);
        }
        skinkmax_readMouse();
    }
    if (!skinkmax_eventCount) {
        return 0;
    }
    *event = skinkmax_events[skinkmax_eventHead];
    skinkmax_eventHead = (skinkmax_eventHead + 1) % SKINKMAX_EVENT_QUEUE;
    skinkmax_eventCount--;
    return 1;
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
    if (!skinkmax_numJoysticks) {
        skinkmax_findJoysticks();
    }
    SM_MouseOpen();
    return true;
}

void CK_PlatformShutdown(void) {
    skinkmax_soundStop();
    for (int i = 0; i < skinkmax_numJoysticks; i++) {
        SM_PadClose(skinkmax_joysticks[i]);
    }
    skinkmax_numJoysticks = 0;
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
