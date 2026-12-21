/*
 * libskinkmax-sdl: the core the SDL 2 and SDL 3 front ends (sdl2.c,
 * sdl3.c) share, on libskinkmax: errors, paths, the keyboard as SDL's
 * scancodes, keycodes, modifiers and text, the mouse, the pads, and the
 * input's events as one kind each front end makes its own of; the pads
 * as game controllers too.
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

#ifndef SMSDL_CORE_H
#define SMSDL_CORE_H

#include <stdint.h>

#include <libskinkmax.h>

#include "include/SDL_scancode.h"

/* tables.c: SDL's own */
extern const char *const smsdl_scancode_names[SDL_NUM_SCANCODES];
extern const SDL_Scancode smsdl_linux_scancodes[];
extern const int smsdl_linux_scancodes_count;

/* The modifiers, as SDL 2's KMOD_ and SDL 3's SDL_KMOD_ */
#define SMSDL_LSHIFT 0x0001
#define SMSDL_RSHIFT 0x0002
#define SMSDL_LCTRL 0x0040
#define SMSDL_RCTRL 0x0080
#define SMSDL_LALT 0x0100
#define SMSDL_RALT 0x0200
#define SMSDL_LGUI 0x0400
#define SMSDL_RGUI 0x0800
#define SMSDL_NUM 0x1000
#define SMSDL_CAPS 0x2000
#define SMSDL_SHIFT (SMSDL_LSHIFT | SMSDL_RSHIFT)
#define SMSDL_CTRL (SMSDL_LCTRL | SMSDL_RCTRL)
#define SMSDL_ALT (SMSDL_LALT | SMSDL_RALT)

/* A keycode for a key that types no character: its scancode, marked */
#define SMSDL_SCANCODE_MASK (1u << 30)

/* SDL's mouse buttons */
#define SMSDL_BUTTON_LEFT 1
#define SMSDL_BUTTON_MIDDLE 2
#define SMSDL_BUTTON_RIGHT 3
#define SMSDL_BUTTON_X1 4
#define SMSDL_BUTTON_X2 5

/* ----------------------------------------------------------------- basics */

void smsdl_set_error(const char *fmt, ...)
	__attribute__((format(printf, 1, 2)));
const char *smsdl_error(void);
void smsdl_clear_error(void);

/* With the video: the mouse opened */
void smsdl_init(int video);
/* The console put back */
void smsdl_quit(void);
uint64_t smsdl_ticks_ms(void);

/* The program's folder, and the user's for it: $XDG_DATA_HOME/org/app/
   (~/.local/share/org/app/), made if it isn't there; free()d by the
   caller */
char *smsdl_base_path(void);
char *smsdl_pref_path(const char *org, const char *app);

/* On the console: the program's name, title and message, to stderr */
void smsdl_message(const char *title, const char *message);

/* ------------------------------------------------------------------- keys */

uint32_t smsdl_keycode(SDL_Scancode sc);
const char *smsdl_scancode_name(SDL_Scancode sc);
SDL_Scancode smsdl_scancode_from_name(const char *name);
/* A keycode's name: a character's as its capital, others their
   scancode's */
const char *smsdl_key_name(uint32_t key);
uint16_t smsdl_mod_state(void);
void smsdl_set_mod_state(uint16_t mod);
/* Each scancode, 1 while held */
const uint8_t *smsdl_keyboard_state(void);
void smsdl_text_input(int on);
int smsdl_text_input_active(void);

/* ------------------------------------------------------------------ mouse */

/* The pointer moves over w x h, counts of the mouse's to a pixel */
void smsdl_mouse_area(int w, int h, int counts);
/* The pointer, and the buttons held as SDL's mask */
uint32_t smsdl_mouse_state(int *x, int *y);
/* The movement since the last call, and the buttons */
uint32_t smsdl_mouse_relative(int *dx, int *dy);
void smsdl_mouse_warp(int x, int y);
/* While on, motion's movement is all of the mouse's, in the area's
   pixels, whether the pointer stopped at an edge or not */
void smsdl_mouse_relative_mode(int on);
int smsdl_mouse_relative_mode_on(void);

/* ------------------------------------------------------------------- pads */

#define SMSDL_PADS 4

int smsdl_pad_count(void);
SM_Pad *smsdl_pad_open(int index);
void smsdl_pad_close(SM_Pad *pad);
/* Its number, or -1 */
int smsdl_pad_index(SM_Pad *pad);
/* Its name, opened or not */
const char *smsdl_pad_name(int index);
/* Whether their changes come as events */
void smsdl_pad_events(int on);
int smsdl_pad_events_on(void);
/* The open pads' changes read */
void smsdl_pad_update(void);

/* ------------------------------------------------------------ controllers */

/* SDL's controller buttons and axes, as SDL 2 and 3 number them */
enum
{
	SMSDL_CONTROLLER_A,
	SMSDL_CONTROLLER_B,
	SMSDL_CONTROLLER_X,
	SMSDL_CONTROLLER_Y,
	SMSDL_CONTROLLER_BACK,
	SMSDL_CONTROLLER_GUIDE,
	SMSDL_CONTROLLER_START,
	SMSDL_CONTROLLER_LEFTSTICK,
	SMSDL_CONTROLLER_RIGHTSTICK,
	SMSDL_CONTROLLER_LEFTSHOULDER,
	SMSDL_CONTROLLER_RIGHTSHOULDER,
	SMSDL_CONTROLLER_DPAD_UP,
	SMSDL_CONTROLLER_DPAD_DOWN,
	SMSDL_CONTROLLER_DPAD_LEFT,
	SMSDL_CONTROLLER_DPAD_RIGHT,
	SMSDL_CONTROLLER_BUTTONS
};

enum
{
	SMSDL_CONTROLLER_LEFTX,
	SMSDL_CONTROLLER_LEFTY,
	SMSDL_CONTROLLER_RIGHTX,
	SMSDL_CONTROLLER_RIGHTY,
	SMSDL_CONTROLLER_TRIGGERLEFT,
	SMSDL_CONTROLLER_TRIGGERRIGHT,
	SMSDL_CONTROLLER_AXES
};

/* Whether pad index is a gamepad: one with Linux's gamepad buttons */
int smsdl_controller_is(int index);
/* The pad, as a controller too: it closes when it's closed as both */
SM_Pad *smsdl_controller_open(int index);
void smsdl_controller_close(SM_Pad *pad);
/* A stick's axis, -32768 to 32767; a trigger's, 0 to 32767 */
int smsdl_controller_axis(SM_Pad *pad, int axis);
int smsdl_controller_button(SM_Pad *pad, int button);
/* Whether a controller's changes come as its events */
void smsdl_controller_events(int on);
int smsdl_controller_events_on(void);

/* ----------------------------------------------------------------- events */

enum
{
	SMSDL_KEY,
	SMSDL_TEXT,
	SMSDL_MOTION,
	SMSDL_BUTTON,
	SMSDL_WHEEL,
	SMSDL_PAD_AXIS,
	SMSDL_PAD_HAT,
	SMSDL_PAD_BUTTON,
	SMSDL_CONTROLLER_AXIS,
	SMSDL_CONTROLLER_BUTTON
};

struct smsdl_event
{
	int type;
	int down, repeat;   /* key, button, pad's or controller's button */
	SDL_Scancode scancode; /* key */
	uint32_t keycode;
	uint16_t mod;
	int raw;            /* the key's Linux keycode */
	char text[8];       /* text */
	int x, y;           /* motion, button: the pointer */
	int xrel, yrel;     /* motion */
	int button;         /* mouse button, SDL's number */
	int clicks;         /* button: 1 a click, 2 a double-click ... */
	int wheel;          /* wheel: clicks away from the user */
	int which;          /* pad's number */
	int index, value;   /* pad's or controller's axis, hat or button */
};

/* The front end's: an event, made its own and queued */
void smsdl_front_emit(const struct smsdl_event *e);

/* What's waiting read, each event to smsdl_front_emit as it came */
void smsdl_poll(void);
/* Until something's waiting or ms milliseconds go by (-1: no limit) */
void smsdl_wait(int ms);

#endif
