/*
 * Build engine system layer for Skink Max.
 *
 * It takes the place of JFBuild's sdlayer2.c, as czduke's czlayer.c does,
 * which it began from, on libskinkmax:
 *
 *   video    : the framebuffer's 8-bit mode at the game's own 320x200,
 *              its palette the hardware's; two pages, flipped by panning
 *   keyboard : the console the game runs on, read raw
 *   mouse    : the first event device with X and Y movement and a left
 *              button
 *   timer    : CLOCK_MONOTONIC
 *
 * Duke Nukem 3D's and Shadow Warrior's both: GAME_ENV, from the Makefile,
 * names the game's environment variables (DUKE3D for DUKE3D_FPS ...);
 * BENCH_GAMEEXIT, if defined, has the benchmark quit by the game's own
 * gameexit, not the engine's quitevent, which Duke Nukem 3D doesn't read.
 *
 * Copyright (C) 2026 czduke contributors
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#define _GNU_SOURCE

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libskinkmax.h>

#include "build.h"
#include "baselayer.h"
#include "baselayer_priv.h"
#include "a.h"
#include "osd.h"

#define SRC_W 320
#define SRC_H 200

int displaycnt = 1;

/* ------------------------------------------------------------------ clock */

/* From 1 s, so the engine never sees a time of 0 */
static uint64_t now_us(void)
{
    return SM_Micros() + 1000000u;
}

static int timer_tps;
static uint64_t timer_last;
static void (*timer_callback)(void);

int inittimer(int tickspersecond, void (*callback)(void))
{
    if (timer_tps) return 0;
    timer_tps = tickspersecond;
    timer_last = now_us() * (uint64_t)timer_tps / 1000000u;
    timer_callback = callback;
    return 0;
}

void uninittimer(void)
{
    timer_tps = 0;
}

void sampletimer(void)
{
    uint64_t t;
    int n;

    if (!timer_tps) return;
    t = now_us() * (uint64_t)timer_tps / 1000000u;
    n = (int)(t - timer_last);
    if (n > 0) {
        totalclock += n;
        timer_last = t;
        if (timer_callback) for (; n > 0; n--) timer_callback();
    }
}

unsigned int getticks(void)      { return (unsigned int)(now_us() / 1000u); }
unsigned int getusecticks(void)  { return (unsigned int)now_us(); }
int gettimerfreq(void)           { return timer_tps; }

/* ------------------------------------------------------------------ video */

static unsigned char *frame;    /* the engine's 8-bit picture */
static palette_t shown_pal[256];
static int pal_valid;

void getvalidmodes(void)
{
    if (validmodecnt) return;
    addvalidmode(SRC_W, SRC_H, 8, 1, 0, 0, -1);
    addvalidmode(SRC_W, SRC_H, 8, 0, 0, 0, -1);
    sortvalidmodes();
}

/* There is one mode: whatever is asked for, the engine gets 8-bit 320x200 */
int setvideomode(int xdim, int ydim, int bitspp, int fullsc)
{
    int i, j, pitch;

    (void)xdim; (void)ydim;
    if (bitspp != 8) return -1;
    fullsc &= 255;

    if (frame && fullsc == fullscreen && !videomodereset) {
        OSD_ResizeDisplay(xres, yres);
        return 0;
    }

    if (!frame) {
        if (SM_FbSetMode(SRC_W, SRC_H, 8) < 0) {
            SM_ConsoleRestore();
            fflush(NULL);
            exit(1);
        }
        pal_valid = 0;
    }

    if (baselayer_videomodewillchange) baselayer_videomodewillchange();

    /* The engine draws into ordinary memory, which it reads back for its
     * translucency; each frame is then copied to the framebuffer. Rows 328
     * bytes apart, not jfbuild's 324: each starts on 8 bytes, so a row is
     * copied in 64-bit words (and still not a power of two apart) */
    pitch = SRC_W + 8;
    free(frame);
    frame = calloc(1, (size_t)pitch * (SRC_H + 1));
    if (!frame) return -1;

    frameplace = (intptr_t)frame;
    bytesperline = pitch;
    imageSize = bytesperline * SRC_H;
    numpages = 1;

    setvlinebpl(bytesperline);
    for (i = j = 0; i <= SRC_H; i++) {
        ylookup[i] = j;
        j += bytesperline;
    }

    xres = SRC_W;
    yres = SRC_H;
    bpp = 8;
    fullscreen = fullsc;

    videomodereset = 0;
    if (baselayer_videomodedidchange) baselayer_videomodedidchange();
    OSD_ResizeDisplay(xres, yres);
    setpalettefade(palfadergb.r, palfadergb.g, palfadergb.b, palfadedelta);
    return 0;
}

const char *getdisplayname(int display)
{
    return display == 0 ? "Skink Max" : NULL;
}

/* The frame rate, for measuring: frames shown and the time they took,
 * printed every GAME_ENV_FPS seconds when that's set */
static int fps_every;
static uint64_t fps_start;
static long fps_frames;

/* A benchmark: with GAME_ENV_BENCH=from,to, the frames shown between those
 * seconds after the start, and the game quits after them. Left alone, the
 * game plays its first demo then, in real time, so every run draws the
 * same scenes */
#ifdef BENCH_GAMEEXIT
extern void gameexit(const char *msg);
#define bench_quit() gameexit("")
#else
#define bench_quit() (quitevent = 1)
#endif
static uint64_t bench_start, bench_from, bench_to;
static long bench_frames;

static void count_frame(void)
{
    uint64_t t;

    if (bench_to) {
        t = now_us() - bench_start;
        if (t >= bench_from && t < bench_to) bench_frames++;
        if (t >= bench_to) {
            buildprintf("%s: bench: %ld frames from %.0f to %.0f s, %.2f fps\n", program_invocation_short_name,
                        bench_frames, bench_from / 1e6, bench_to / 1e6, bench_frames * 1e6 / (bench_to - bench_from));
            bench_to = 0;
            bench_quit();
        }
    }
    if (!fps_every) return;
    t = now_us();
    if (!fps_start) fps_start = t;
    fps_frames++;
    if (t - fps_start >= (uint64_t)fps_every * 1000000u) {
        buildprintf("%s: %ld frames in %.2f s, %.2f fps\n", program_invocation_short_name, fps_frames,
                (t - fps_start) / 1e6, fps_frames * 1e6 / (t - fps_start));
        fps_start = t;
        fps_frames = 0;
    }
}

void showframe(void)
{
    int i;

    if (!frame) return;

    if (!pal_valid || memcmp(shown_pal, curpalettefaded, sizeof(shown_pal)) != 0) {
        uint8_t rgb[256 * 3];

        for (i = 0; i < 256; i++) {
            rgb[i * 3] = curpalettefaded[i].r;
            rgb[i * 3 + 1] = curpalettefaded[i].g;
            rgb[i * 3 + 2] = curpalettefaded[i].b;
        }
        SM_FbSetColors(0, 256, rgb);
        memcpy(shown_pal, curpalettefaded, sizeof(shown_pal));
        pal_valid = 1;
    }

    SM_FbPresent(frame, bytesperline);
    count_frame();
}

int setpalette(int start, int num, unsigned char *dapal)
{
    (void)start; (void)num; (void)dapal; /* showframe() reads curpalettefaded */
    return 0;
}

int setsysgamma(float shadergamma, float sysgamma)
{
    (void)shadergamma; (void)sysgamma;
    return -1; /* the engine brightens the palette itself */
}

/* ------------------------------------------------------------------ input */

/* Linux keycodes (K_MEDIUMRAW's) used by name */
enum {
    EK_BACKSPACE = 14, EK_ENTER = 28, EK_LEFTCTRL = 29, EK_LEFTSHIFT = 42,
    EK_RIGHTSHIFT = 54, EK_KPENTER = 96, EK_RIGHTCTRL = 97
};

#define EK_MAX 0x2ff

/* Linux keycode -> PC scancode, as the Build engine and the game know them.
 * Keycodes 1..83, 87 and 88 are the AT set 1 scancodes already; the rest
 * are the "extended" keys. */
static unsigned char scancode_of(int code)
{
    if ((code >= 1 && code <= 83) || code == 87 || code == 88) return (unsigned char)code;
    switch (code) {
    case 96:  return 0x9c; /* keypad Enter */
    case 97:  return 0x9d; /* right Ctrl */
    case 98:  return 0xb5; /* keypad / */
    case 100: return 0xb8; /* right Alt */
    case 102: return 0xc7; /* Home */
    case 103: return 0xc8; /* Up */
    case 104: return 0xc9; /* Page Up */
    case 105: return 0xcb; /* Left */
    case 106: return 0xcd; /* Right */
    case 107: return 0xcf; /* End */
    case 108: return 0xd0; /* Down */
    case 109: return 0xd1; /* Page Down */
    case 110: return 0xd2; /* Insert */
    case 111: return 0xd3; /* Delete */
    case 119: return 0x59; /* Pause */
    default:  return 0;
    }
}

/* The character a key types, for save names, cheats and the console */
static unsigned char ascii_of(int code, int shift, int ctrl)
{
    static const char plain[] =
        "\0\033" "1234567890-=" "\010\011" "qwertyuiop[]" "\015\0" "asdfghjkl;'`" "\0\\" "zxcvbnm,./" "\0*\0 ";
    static const char shifted[] =
        "\0\033" "!@#$%^&*()_+" "\010\011" "QWERTYUIOP{}" "\015\0" "ASDFGHJKL:\"~" "\0|" "ZXCVBNM<>?" "\0*\0 ";
    unsigned char ch;

    if (code == EK_KPENTER) return 13;
    if (code < 0 || code >= (int)sizeof(plain) - 1) return 0;
    ch = (unsigned char)(shift ? shifted[code] : plain[code]);
    if (ctrl && ch >= 'a' && ch <= 'z') return (unsigned char)(ch - 'a' + 1);
    if (ctrl && ch >= 'A' && ch <= 'Z') return (unsigned char)(ch - 'A' + 1);
    return ch;
}

static int shift_down, ctrl_down;
static unsigned char held[EK_MAX + 1];
static char keynames[256][12];

static void push_scancode(int sc, int pressed)
{
    if (sc == OSD_CaptureKey(-1)) {
        if (pressed) OSD_ShowDisplay(-1);
        return;
    }
    if (OSD_HandleKey(sc, pressed) == 0) return;
    keystatus[sc] = (char)(pressed ? 1 : 0);
    keyfifo[keyfifoend] = sc;
    keyfifo[(keyfifoend + 1) & (KEYFIFOSIZ - 1)] = pressed ? 1 : 0;
    keyfifoend = (keyfifoend + 2) & (KEYFIFOSIZ - 1);
}

static void push_char(unsigned char ch)
{
    if (!ch || !OSD_HandleChar(ch)) return;
    if (((keyasciififoend + 1) & (KEYFIFOSIZ - 1)) == keyasciififoplc) return;
    keyasciififo[keyasciififoend] = ch;
    keyasciififoend = (keyasciififoend + 1) & (KEYFIFOSIZ - 1);
}

static void key_event(int code, int pressed)
{
    unsigned char sc;

    if (code <= 0 || code > EK_MAX) return;
    if (code == EK_LEFTSHIFT || code == EK_RIGHTSHIFT) shift_down = pressed;
    if (code == EK_LEFTCTRL || code == EK_RIGHTCTRL) ctrl_down = pressed;
    sc = scancode_of(code);

    if (pressed && held[code]) {
        /* The console repeats a held key's press: only typing repeats */
        push_char(ascii_of(code, shift_down, ctrl_down));
        return;
    }
    held[code] = (unsigned char)pressed;
    if (sc) push_scancode(sc, pressed);
    if (pressed) push_char(ascii_of(code, shift_down, ctrl_down));
}

static void name_keys(void)
{
    static const struct { unsigned char sc; const char *name; } named[] = {
        { 0x01, "Escape" }, { 0x0e, "Backspace" }, { 0x0f, "Tab" }, { 0x1c, "Enter" },
        { 0x1d, "Left Ctrl" }, { 0x2a, "Left Shift" }, { 0x36, "Right Shift" },
        { 0x38, "Left Alt" }, { 0x39, "Space" }, { 0x3a, "Caps Lock" }, { 0x45, "Num Lock" },
        { 0x46, "Scroll Lock" }, { 0x47, "Keypad 7" }, { 0x48, "Keypad 8" }, { 0x49, "Keypad 9" },
        { 0x4a, "Keypad -" }, { 0x4b, "Keypad 4" }, { 0x4c, "Keypad 5" }, { 0x4d, "Keypad 6" },
        { 0x4e, "Keypad +" }, { 0x4f, "Keypad 1" }, { 0x50, "Keypad 2" }, { 0x51, "Keypad 3" },
        { 0x52, "Keypad 0" }, { 0x53, "Keypad ." }, { 0x37, "Keypad *" }, { 0xb5, "Keypad /" },
        { 0x59, "Pause" }, { 0x9c, "Keypad Enter" },
        { 0x9d, "Right Ctrl" }, { 0xb8, "Right Alt" }, { 0xc7, "Home" }, { 0xc8, "Up" },
        { 0xc9, "Page Up" }, { 0xcb, "Left" }, { 0xcd, "Right" }, { 0xcf, "End" },
        { 0xd0, "Down" }, { 0xd1, "Page Down" }, { 0xd2, "Insert" }, { 0xd3, "Delete" },
    };
    int code, f;
    size_t i;

    memset(keynames, 0, sizeof(keynames));
    for (code = 2; code <= 53; code++) {
        unsigned char ch = ascii_of(code, 1, 0);
        if (ch > ' ' && ch < 127 && scancode_of(code)) {
            unsigned char lower = ascii_of(code, 0, 0);
            keynames[scancode_of(code)][0] = (char)((lower >= 'a' && lower <= 'z') ? ch : lower);
        }
    }
    for (f = 1; f <= 12; f++) {
        snprintf(keynames[f <= 10 ? 0x3a + f : 0x57 + (f - 11)], sizeof(keynames[0]), "F%d", f);
    }
    for (i = 0; i < sizeof(named) / sizeof(named[0]); i++) {
        snprintf(keynames[named[i].sc], sizeof(keynames[0]), "%s", named[i].name);
    }
}

/* The mouse's buttons as jfbuild's SDL layer numbers them: left 0, right
 * 1, middle 2, the wheel down 4 and up 5 (cleared once the game has read
 * them) */
static int mouse_on;

static void mouse_poll(void)
{
    int dx, dy, wheel;
    unsigned buttons;

    SM_PollMouse(&dx, &dy, &buttons, &wheel);
    mousex += dx;
    mousey += dy;
    mouseb = (mouseb & ~7) | (int)(buttons & 7);
    if (wheel) mouseb |= 1 << (wheel > 0 ? 5 : 4);
}

int initinput(void)
{
    inputdevices = 1;
    name_keys();
    return 0;
}

void uninitinput(void) { }

const char *getkeyname(int num)
{
    if ((unsigned)num >= 256) return NULL;
    return keynames[num];
}

const char *getjoyname(int what, int num) { (void)what; (void)num; return NULL; }

int initmouse(void)
{
    if (SM_MouseOpen() < 0) return -1;
    inputdevices |= 2;
    mouse_on = 1;
    mousex = mousey = 0;
    return 0;
}

void uninitmouse(void)
{
    mouse_on = 0;
}

void grabmouse(int a) { (void)a; mousex = mousey = 0; }

void readmousexy(int *x, int *y)
{
    if (!mouse_on) { *x = *y = 0; return; }
    *x = mousex;
    *y = mousey;
    mousex = mousey = 0;
}

void readmousebstatus(int *b)
{
    *b = mouse_on ? mouseb : 0;
    mouseb &= ~(1 << 4 | 1 << 5);
}

void releaseallbuttons(void) { }

/* ------------------------------------------------------------- lifecycle */

int handleevents(void)
{
    SM_PollKeyboard(key_event);
    mouse_poll();
    sampletimer();
    return 0;
}

int initsystem(void)
{
    const char *env;

    buildprintf("Skink Max system interface (framebuffer, console keyboard, evdev mouse)\n");
    env = getenv(GAME_ENV "_FPS");
    if (env && atoi(env) > 0) fps_every = atoi(env);
    env = getenv(GAME_ENV "_BENCH");
    if (env) {
        int from, to;
        if (sscanf(env, "%d,%d", &from, &to) == 2 && from >= 0 && to > from) {
            bench_start = now_us();
            bench_from = (uint64_t)from * 1000000u;
            bench_to = (uint64_t)to * 1000000u;
        }
    }
    atexit(uninitsystem);
    return 0;
}

void uninitsystem(void)
{
    uninitinput();
    uninittimer();
    SM_ConsoleRestore();
}

void initputs(const char *str) { (void)str; }
void debugprintf(const char *f, ...) { (void)f; }

/* No window system: messages go to the log, questions get the safe answer */
int wm_msgbox(const char *name, const char *fmt, ...)
{
    va_list va;

    fprintf(stderr, "%s: ", name ? name : program_invocation_short_name);
    va_start(va, fmt);
    vfprintf(stderr, fmt, va);
    va_end(va);
    fputc('\n', stderr);
    return 0;
}

int wm_ynbox(const char *name, const char *fmt, ...)
{
    va_list va;

    fprintf(stderr, "%s: ", name ? name : program_invocation_short_name);
    va_start(va, fmt);
    vfprintf(stderr, fmt, va);
    va_end(va);
    fputs(" (assuming 'No')\n", stderr);
    return 0;
}

int wm_filechooser(const char *initialdir, const char *initialfile, const char *type, int foropen, char **choice)
{
    (void)initialdir; (void)initialfile; (void)type; (void)foropen; (void)choice;
    return -1;
}

int wm_idle(void *ptr) { (void)ptr; return 0; }
void wm_setapptitle(const char *name) { (void)name; }
void wm_setwindowtitle(const char *name) { (void)name; }
void wm_allowbackgroundidle(int onf) { (void)onf; }
void wm_allowtaskswitching(int onf) { (void)onf; }

int startwin_open(void) { return 0; }
int startwin_close(void) { return 0; }
int startwin_puts(const char *s) { (void)s; return 0; }
int startwin_idle(void *s) { (void)s; return 0; }
int startwin_settitle(const char *s) { (void)s; return 0; }

int main(int argc, char *argv[])
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    _buildargc = argc;
    _buildargv = (const char **)argv;
    baselayer_init();
    return app_main(_buildargc, (char const * const *)_buildargv);
}
