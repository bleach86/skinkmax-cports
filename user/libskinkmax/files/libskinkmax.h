/*
 * libskinkmax: what a game ported to Skink Max stands on, in place of
 * SDL: the console it runs on, its keyboard, the mouse, the pads, the
 * framebuffer, the time and the sound's output. Each port's own copy of
 * this layer (Duke Nukem 3D's, from czduke's czlayer.c, then Rise of the
 * Triad's, Cave Story's, Omnispeak's ...) made one library.
 *
 *   console  : the one the game is started from, or, started from
 *              elsewhere (an X terminal, SSH), the first free one, in
 *              graphics mode, its modes put back as the game exits or
 *              on a fatal signal
 *   keyboard : that console's, read raw (K_MEDIUMRAW): Linux keycodes
 *   mouse    : the first event device with X and Y movement and a left
 *              button, through libinput, at skinkmax-config's speed and
 *              acceleration
 *   pads     : the event devices with X and Y axes and a joystick's or
 *              a pad's buttons
 *   screen   : /dev/fb0, in an 8-bit or a 32-bit mode two pages high,
 *              each frame drawn into the page not shown, then shown
 *   sound    : ALSA's default PCM, 16-bit, filled by a thread of its own
 *              with what the game makes, or with its sounds mixed
 *   time     : CLOCK_MONOTONIC
 *   timer    : a DOS game's timer interrupt, a thread ticking at its
 *              rate
 *
 * Messages begin with the program's name. Link with -lskinkmax.
 *
 * Copyright (C) 2026 Skink Max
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

#ifndef LIBSKINKMAX_H
#define LIBSKINKMAX_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ time */

/* Microseconds since the first call */
uint64_t SM_Micros(void);
/* Sleeps ms milliseconds, signals or not */
void SM_Sleep(int ms);

/* --------------------------------------------------------------- console */

/* The console in graphics mode with its keyboard raw: 0, or -1 with the
   reason printed. Its modes are put back at exit and on a fatal signal */
int SM_ConsoleOpen(void);
/* Defined, whatever it is, by a program (or its library) that stays on
   the terminal it was started from and never calls SM_ConsoleOpen */
extern const int SM_KeepTerminal __attribute__((weak));
/* Its modes put back now, after the hooks have run */
void SM_ConsoleRestore(void);
/* fn run as the console is put back, first, before its text mode
   (up to 8: the screen's mode, the sound ...) */
void SM_AtRestore(void (*fn)(void));
/* A DOS game's text screen, 80x25 cells of a character (code page 437)
   and its attribute, printed in colour once the console is back */
void SM_SetEndScreen(const uint16_t *cells);

/* -------------------------------------------------------------- keyboard */

/* key(code, pressed) for each key pressed or released since the last
   call: Linux's keycodes (KEY_ESC ...) */
void SM_PollKeyboard(void (*key)(int code, int pressed));
/* The console's descriptor, readable when a key is waiting (for poll),
   or -1 before SM_ConsoleOpen */
int SM_KeyboardFd(void);

/* --------------------------------------------------------- event devices */

/* The event devices in /dev/input order (event0, event1 ... event63) */
int SM_EventPaths(char paths[][32], int max);
/* Bit bit of an EVIOCGBIT array */
int SM_HasBit(const unsigned long *bits, int bit);

/* ----------------------------------------------------------------- mouse */

/* The mouse: 0, or -1 without one (printed either way). Its movement is
   libinput's, at the speed and with the acceleration skinkmax-config sets
   (ACCEL_SPEED= and ACCEL_PROFILE= in /etc/default/mouse), read as it
   opens and again as they change */
int SM_MouseOpen(void);
/* Its descriptor, libinput's, readable when it has moved (for poll), or
   -1 without one */
int SM_MouseFd(void);
/* The movement and wheel since the last call, and the buttons held
   (bit 0 left, 1 right, 2 middle) */
void SM_PollMouse(int *dx, int *dy, unsigned *buttons, int *wheel);
/* The same as events, in the order they came, so that a click between
   two calls isn't lost: movement is passed on before each button or
   wheel event, and at the end. Buttons 0 left, 1 right, 2 middle, 3 side,
   4 extra; any of the three callbacks may be NULL */
void SM_PollMouseEvents(void (*moved)(int dx, int dy),
						void (*button)(int n, int pressed),
						void (*wheel)(int clicks));

/* ------------------------------------------------------------------ pads */

typedef struct SM_Pad SM_Pad;

/* The hat's directions, as SDL's */
#define SM_HAT_CENTERED 0
#define SM_HAT_UP 1
#define SM_HAT_RIGHT 2
#define SM_HAT_DOWN 4
#define SM_HAT_LEFT 8

/* The pads and joysticks attached, found at the first call */
int SM_PadCount(void);
/* Pad index (0 up), or NULL; opening it again gives the same one */
SM_Pad *SM_PadOpen(int index);
void SM_PadClose(SM_Pad *pad);
/* Its name, as the device gives it */
const char *SM_PadName(const SM_Pad *pad);
/* Its axes (the hats' apart), hats and buttons; the buttons in code
   order, the joystick and pad ranges first, as SDL numbers them, but the
   triggers' buttons (BTN_TL2, BTN_TR2) last: see pad.c */
int SM_PadNumAxes(const SM_Pad *pad);
int SM_PadNumHats(const SM_Pad *pad);
int SM_PadNumButtons(const SM_Pad *pad);
/* Axis i's or button i's code (ABS_X, BTN_SOUTH ...) */
int SM_PadAxisCode(const SM_Pad *pad, int i);
int SM_PadButtonCode(const SM_Pad *pad, int i);
/* Axis i, -32768 to 32767 over its range; button i, 0 or 1; hat i, the
   SM_HAT_ directions held */
int SM_PadAxis(const SM_Pad *pad, int i);
int SM_PadButton(const SM_Pad *pad, int i);
int SM_PadHat(const SM_Pad *pad, int i);
/* Whether code is one of its buttons, and if it's held */
int SM_PadHasButton(const SM_Pad *pad, int code);
int SM_PadButtonHeld(const SM_Pad *pad, int code);
/* Its event device's descriptor, readable when it has changes (for
   poll) */
int SM_PadFd(const SM_Pad *pad);
/* Reads its events, keeping the state above. Each change also goes to
   event, if given, in the order they came: an axis's (type EV_ABS, its
   code, -32768 to 32767), a hat's (EV_ABS, ABS_HAT0X ..., -1, 0 or 1) or
   a button's (EV_KEY, its code, 0 or 1) */
void SM_PadPoll(SM_Pad *pad,
				void (*event)(SM_Pad *pad, int type, int code, int value,
							  void *user),
				void *user);
/* Every open pad's, without events */
void SM_PollPads(void);

/* ----------------------------------------------------------- controllers */

/* A pad as a game controller, as SDL's has it: its buttons by their
   places (A the bottom face button, X the left), and its axes, the
   sticks -32768 to 32767 and the triggers 0 (released) to 32767, each
   numbered as SDL numbers them */
enum
{
	SM_CONTROLLER_A,
	SM_CONTROLLER_B,
	SM_CONTROLLER_X,
	SM_CONTROLLER_Y,
	SM_CONTROLLER_BACK,
	SM_CONTROLLER_GUIDE,
	SM_CONTROLLER_START,
	SM_CONTROLLER_LEFTSTICK,
	SM_CONTROLLER_RIGHTSTICK,
	SM_CONTROLLER_LEFTSHOULDER,
	SM_CONTROLLER_RIGHTSHOULDER,
	SM_CONTROLLER_DPAD_UP,
	SM_CONTROLLER_DPAD_DOWN,
	SM_CONTROLLER_DPAD_LEFT,
	SM_CONTROLLER_DPAD_RIGHT,
	SM_CONTROLLER_BUTTONS
};

enum
{
	SM_CONTROLLER_LEFTX,
	SM_CONTROLLER_LEFTY,
	SM_CONTROLLER_RIGHTX,
	SM_CONTROLLER_RIGHTY,
	SM_CONTROLLER_TRIGGERLEFT,
	SM_CONTROLLER_TRIGGERRIGHT,
	SM_CONTROLLER_AXES
};

/* Whether it's a gamepad, with Linux's gamepad buttons, not a joystick */
int SM_PadIsController(const SM_Pad *pad);
/* A controller's button's code (BTN_SOUTH ...) and axis's (ABS_X ...);
   a trigger's digital button's, for a pad without analogue ones, and the
   hat's direction (SM_HAT_UP ...) a D-pad button is; each -1, or for the
   hat 0, if there isn't one */
int SM_ControllerButtonCode(int button);
int SM_ControllerAxisCode(int axis);
int SM_ControllerTriggerCode(int axis);
int SM_ControllerHat(int button);
/* SDL's names for them: "a", "dpup", "leftx", "lefttrigger" ...; NULL
   past the last */
const char *SM_ControllerButtonName(int button);
const char *SM_ControllerAxisName(int axis);
/* The pad's controller axis now, and its button, the D-pad's from its
   first hat too */
int SM_PadControllerAxis(const SM_Pad *pad, int axis);
int SM_PadControllerButton(const SM_Pad *pad, int button);

/* ---------------------------------------------------------------- screen */

/* /dev/fb0 in a width x height mode of bpp bits (8, with the hardware's
   palette, 16, RGB565, or 32, XRGB8888), two pages high, cleared; the
   console opened first. 0, or -1 with the reason printed. The console's
   mode comes back as it's restored */
int SM_FbSetMode(int width, int height, int bpp);
/* 8 bits: n colours from first, 3 bytes each (R, G, B) */
void SM_FbSetColors(int first, int n, const uint8_t *rgb);
/* The page not shown, and its pitch in bytes */
void *SM_FbBackPage(int *pitch);
/* The page not shown, shown: from the next vblank on, which this doesn't
   wait for, so what's drawn before it lands is on the screen */
void SM_FbFlip(void);
/* The same, back once it's on the screen: a frame a vblank at most, and
   the page not shown safe to draw into in parts */
void SM_FbFlipSync(void);
/* The mode's width x height pixels, as deep as it is, into the page not
   shown, their rows pitch bytes apart. The rows may start anywhere, and
   the last row is read a word past its end */
void SM_FbCopy(const uint8_t *pixels, int pitch);
/* SM_FbCopy, then SM_FbFlip */
void SM_FbPresent(const uint8_t *pixels, int pitch);

/* ----------------------------------------------------------------- sound */

/* The rate nearest this one that the sound card plays, for a game that can
   mix at any: the Sound Blaster 16 plays every one from 4000 to 48000 Hz,
   so it's the game's own, and nothing is resampled; a core without the
   card plays only 48000. (SM_AudioOpen takes any: ALSA resamples it) */
int SM_AudioRate(int rate);
/* ALSA's default PCM, 16-bit, rate and channels (interleaved), in periods
   of period frames, periods of them buffered; fill(user, buf, frames)
   called by a thread of its own for each, under the lock. 0, or -1 with
   the reason printed (no sound: the game goes on without) */
int SM_AudioOpen(int rate, int channels, int period, int periods,
				 void (*fill)(void *user, int16_t *buf, int frames),
				 void *user);
/* The thread stopped and the PCM closed */
void SM_AudioClose(void);
/* The frames played since the PCM was opened: those written, less those
   ALSA still holds (for following the sound, as a demo follows its
   music) */
uint64_t SM_AudioPlayed(void);
/* Paused, the PCM gets silence and fill isn't called */
void SM_AudioPause(int paused);
/* The lock fill runs under: around the game's changes to what it reads */
void SM_AudioLock(void);
void SM_AudioUnlock(void);

/* ------------------------------------------------------------------- mix */

/* A game's sounds, mixed for the PCM above, which is then this's: the
   game loads each once and plays it on a voice. They're mixed at the rate
   the card plays nearest the one asked for, the game's sounds' own, as a
   DOS game set its Sound Blaster to: on the SB16 a sound of that rate is
   added in as it is. One at another rate or pitch, or any on a core
   without the card, is resampled, with linear interpolation */
typedef struct SM_Sound SM_Sound;

/* 4000 to 48000 Hz, up to 64 voices, numbered from 0: 0, or -1 with the
   reason printed */
int SM_MixOpen(int rate, int voices);
void SM_MixClose(void);
/* A mono sound, copied: 8-bit unsigned samples or 16-bit signed. NULL if
   there's no memory or it's empty */
SM_Sound *SM_SoundNew(const void *samples, int frames, int bits, int rate);
/* Stopped wherever it plays, then freed */
void SM_SoundFree(SM_Sound *sound);
/* The sound from its start on a voice, in place of what it played. Pitch
   is 16.16: 0x10000 as it is, 0x20000 an octave up. Volumes 0 to 256 */
void SM_MixPlay(int voice, const SM_Sound *sound, uint32_t pitch, int left,
				int right);
void SM_MixVolume(int voice, int left, int right);
void SM_MixStop(int voice);
/* Whether the voice's sound hasn't ended */
int SM_MixPlaying(int voice);

/* ----------------------------------------------------------------- timer */

/* The rate the PC's timer chip counts at: a DOS game set its timer
   interrupt's as a divisor of it */
#define SM_PIT_RATE 1193182
/* A divisor's period in nanoseconds (0 counts 65536, as the chip's) */
#define SM_PIT_NS(divisor) \
	((uint64_t)((divisor) ? (divisor) : 65536) * 1000000000u / SM_PIT_RATE)

/* tick() every ns nanoseconds, on a thread of its own, as the timer
   interrupt called it: each tick's time counted from the one before's,
   not from when it ended, so the rate holds; fallen more than 50 ms
   behind (stopped in a debugger, say), from now on, the ticks missed
   dropped. One timer a program: 0, or -1 */
int SM_TimerStart(void (*tick)(void), uint64_t ns);
/* Every ns from the next tick on; the tick may call it */
void SM_TimerSetPeriod(uint64_t ns);
/* Until a tick has run, or ms milliseconds at most */
void SM_TimerWait(int ms);
/* The thread stopped, after the tick it may be running */
void SM_TimerStop(void);

#ifdef __cplusplus
}
#endif

#endif
