/*
 * libskinkmax-sdl: the core the SDL 2 and SDL 3 front ends share
 * (core.h), on libskinkmax. Gathered from the SDL layers of Skink Max's
 * ports of Cave Story, OpenTyrian, The Ur-Quan Masters and Wolfenstein
 * 3-D:
 *
 *   keys      : the console's keyboard, raw, as SDL's scancodes, with
 *               SDL's default (US) keymap's keycodes and the modifiers
 *               held; while text input is on, the characters the keys
 *               type on a US keyboard as text
 *   mouse     : libskinkmax's, as a pointer over the screen and as its
 *               movement, its five buttons and its wheel
 *   pads      : libskinkmax's; axes, hats and buttons numbered as SDL's
 *               Linux driver numbers them, their changes as events; and
 *               as SDL's game controllers, Linux's gamepad buttons by
 *               where they are (A south, B east, X west, Y north), the
 *               d-pad's buttons or hat as the d-pad, the sticks and
 *               triggers as theirs (Cosmo-Engine's port's)
 *
 * One poll() over the keyboard, the mouse and the pads, then reads of
 * just those with something to read: games poll several hundred times a
 * second.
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

#define _GNU_SOURCE

#include "core.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>
#include <linux/input.h>

/* ----------------------------------------------------------------- basics */

static char error[256];

void smsdl_set_error(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(error, sizeof(error), fmt, ap);
	va_end(ap);
}

const char *smsdl_error(void)
{
	return error;
}

void smsdl_clear_error(void)
{
	error[0] = '\0';
}

void smsdl_init(int video)
{
	static int mouse_tried;

	SM_Micros(); /* the ticks count from here */
	if (video && !mouse_tried)
	{
		mouse_tried = 1;
		SM_MouseOpen();
	}
}

void smsdl_quit(void)
{
	SM_ConsoleRestore();
}

uint64_t smsdl_ticks_ms(void)
{
	return SM_Micros() / 1000;
}

char *smsdl_base_path(void)
{
	char path[PATH_MAX];
	ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - 1);
	char *slash;

	if (n <= 0)
	{
		smsdl_set_error("/proc/self/exe: %s", strerror(errno));
		return NULL;
	}
	path[n] = '\0';
	slash = strrchr(path, '/');
	if (!slash)
		return NULL;
	slash[1] = '\0';
	return strdup(path);
}

/* SDL's, on Unix: $XDG_DATA_HOME, or ~/.local/share, then org/app/,
 * each folder made if it isn't there */
char *smsdl_pref_path(const char *org, const char *app)
{
	const char *base = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
	char path[PATH_MAX], *p;
	int n;

	if (!app)
	{
		smsdl_set_error("no app name");
		return NULL;
	}
	if (org && !*org)
		org = NULL;
	if (base && *base)
		n = snprintf(path, sizeof(path), "%s/%s%s%s/", base, org ? org : "",
					 org ? "/" : "", app);
	else if (home && *home)
		n = snprintf(path, sizeof(path), "%s/.local/share/%s%s%s/", home,
					 org ? org : "", org ? "/" : "", app);
	else
	{
		smsdl_set_error("neither $XDG_DATA_HOME nor $HOME is set");
		return NULL;
	}
	if (n < 0 || n >= (int)sizeof(path))
	{
		smsdl_set_error("the path's too long");
		return NULL;
	}
	for (p = path + 1; *p; p++)
	{
		if (*p != '/')
			continue;
		*p = '\0';
		if (mkdir(path, 0700) < 0 && errno != EEXIST)
		{
			smsdl_set_error("%s: %s", path, strerror(errno));
			return NULL;
		}
		*p = '/';
	}
	return strdup(path);
}

void smsdl_message(const char *title, const char *message)
{
	fprintf(stderr, "%s: %s: %s\n", program_invocation_short_name,
			title ? title : "", message ? message : "");
}

/* ------------------------------------------------------------------- keys */

static uint8_t key_down[SDL_NUM_SCANCODES];
static uint16_t mods;
static int text_on;

/* What the keys from A to / type on a US keyboard, from SDL_SCANCODE_A
 * (4) on, unshifted and shifted; SDL's default keymap is the unshifted */
static const char us_plain[] = "abcdefghijklmnopqrstuvwxyz1234567890\r\033\b\t "
							   "-=[]\\#;'`,./";
static const char us_shift[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\r\033\b\t "
							   "_+{}|~:\"~<>?";

uint32_t smsdl_keycode(SDL_Scancode sc)
{
	if (sc >= SDL_SCANCODE_A && sc < SDL_SCANCODE_A + (int)sizeof(us_plain) - 1)
		return (unsigned char)us_plain[sc - SDL_SCANCODE_A];
	if (sc == SDL_SCANCODE_DELETE)
		return 0x7f;
	return (uint32_t)sc | SMSDL_SCANCODE_MASK;
}

const char *smsdl_scancode_name(SDL_Scancode sc)
{
	const char *name;

	if ((int)sc < 0 || sc >= SDL_NUM_SCANCODES)
		return "";
	name = smsdl_scancode_names[sc];
	return name ? name : "";
}

SDL_Scancode smsdl_scancode_from_name(const char *name)
{
	int i;

	if (!name || !*name)
		return SDL_SCANCODE_UNKNOWN;
	for (i = 0; i < SDL_NUM_SCANCODES; i++)
	{
		if (smsdl_scancode_names[i] &&
			strcasecmp(name, smsdl_scancode_names[i]) == 0)
			return (SDL_Scancode)i;
	}
	return SDL_SCANCODE_UNKNOWN;
}

const char *smsdl_key_name(uint32_t key)
{
	static char name[8];

	if (key & SMSDL_SCANCODE_MASK)
		return smsdl_scancode_name((SDL_Scancode)(key & ~SMSDL_SCANCODE_MASK));
	switch (key)
	{
	case '\r':
		return "Return";
	case '\033':
		return "Escape";
	case '\b':
		return "Backspace";
	case '\t':
		return "Tab";
	case ' ':
		return "Space";
	case 0x7f:
		return "Delete";
	}
	if (key > ' ' && key < 0x7f)
	{
		name[0] = (char)toupper((int)key);
		name[1] = '\0';
		return name;
	}
	return "";
}

uint16_t smsdl_mod_state(void)
{
	return mods;
}

void smsdl_set_mod_state(uint16_t mod)
{
	mods = mod;
}

const uint8_t *smsdl_keyboard_state(void)
{
	return key_down;
}

void smsdl_text_input(int on)
{
	text_on = on;
}

int smsdl_text_input_active(void)
{
	return text_on;
}

static uint16_t mod_of(SDL_Scancode sc)
{
	switch (sc)
	{
	case SDL_SCANCODE_LSHIFT:
		return SMSDL_LSHIFT;
	case SDL_SCANCODE_RSHIFT:
		return SMSDL_RSHIFT;
	case SDL_SCANCODE_LCTRL:
		return SMSDL_LCTRL;
	case SDL_SCANCODE_RCTRL:
		return SMSDL_RCTRL;
	case SDL_SCANCODE_LALT:
		return SMSDL_LALT;
	case SDL_SCANCODE_RALT:
		return SMSDL_RALT;
	case SDL_SCANCODE_LGUI:
		return SMSDL_LGUI;
	case SDL_SCANCODE_RGUI:
		return SMSDL_RGUI;
	default:
		return 0;
	}
}

/* The character a key types, shifted or not: printable ones only */
static char typed(SDL_Scancode sc)
{
	char c;

	if (sc < SDL_SCANCODE_A || sc >= SDL_SCANCODE_A + (int)sizeof(us_plain) - 1)
		return 0;
	c = (mods & SMSDL_SHIFT) ? us_shift[sc - SDL_SCANCODE_A]
							 : us_plain[sc - SDL_SCANCODE_A];
	if ((mods & SMSDL_CAPS) && c >= 'a' && c <= 'z')
		c = (char)(c - 'a' + 'A');
	else if ((mods & SMSDL_CAPS) && c >= 'A' && c <= 'Z')
		c = (char)(c - 'A' + 'a');
	return c >= ' ' && c < 0x7f ? c : 0;
}

static void key_event(int code, int pressed)
{
	struct smsdl_event e;
	SDL_Scancode sc;
	char c;

	if (code < 0 || code >= smsdl_linux_scancodes_count)
		return;
	sc = smsdl_linux_scancodes[code];
	if (sc == SDL_SCANCODE_UNKNOWN)
		return;
	if (!pressed && !key_down[sc])
		return;

	/* Held modifiers; Caps Lock and Num Lock turned over by their
	   presses */
	if (pressed && !key_down[sc])
	{
		if (sc == SDL_SCANCODE_CAPSLOCK)
			mods ^= SMSDL_CAPS;
		else if (sc == SDL_SCANCODE_NUMLOCKCLEAR)
			mods ^= SMSDL_NUM;
	}
	if (pressed)
		mods |= mod_of(sc);
	else
		mods &= (uint16_t)~mod_of(sc);

	memset(&e, 0, sizeof(e));
	e.type = SMSDL_KEY;
	e.down = pressed;
	/* The console sends a held key's repeats as more presses */
	e.repeat = pressed && key_down[sc];
	key_down[sc] = (uint8_t)pressed;
	e.scancode = sc;
	e.keycode = smsdl_keycode(sc);
	e.mod = mods;
	e.raw = code;
	smsdl_front_emit(&e);

	/* Text, after its key, as SDL sends it */
	if (pressed && text_on && !(mods & (SMSDL_CTRL | SMSDL_ALT)) &&
		(c = typed(sc)) != 0)
	{
		memset(&e, 0, sizeof(e));
		e.type = SMSDL_TEXT;
		e.text[0] = c;
		smsdl_front_emit(&e);
	}
}

/* ------------------------------------------------------------------ mouse */

/* The pointer in counts, over the area's pixels times counts */
static int area_w = 640, area_h = 480, area_counts = 1;
static int mouse_x = 320, mouse_y = 240;
static int rel_x, rel_y;
/* In relative mode, the movement not yet a whole pixel */
static int relative_mode, frac_x, frac_y;
static uint32_t mouse_held; /* SDL's mask */

void smsdl_mouse_area(int w, int h, int counts)
{
	if (w <= 0 || h <= 0 || counts <= 0)
		return;
	area_w = w;
	area_h = h;
	area_counts = counts;
	mouse_x = w / 2 * counts;
	mouse_y = h / 2 * counts;
}

uint32_t smsdl_mouse_state(int *x, int *y)
{
	if (x)
		*x = mouse_x / area_counts;
	if (y)
		*y = mouse_y / area_counts;
	return mouse_held;
}

uint32_t smsdl_mouse_relative(int *dx, int *dy)
{
	int px = rel_x / area_counts, py = rel_y / area_counts;

	if (dx)
		*dx = px;
	if (dy)
		*dy = py;
	rel_x -= px * area_counts;
	rel_y -= py * area_counts;
	return mouse_held;
}

void smsdl_mouse_relative_mode(int on)
{
	relative_mode = on;
	frac_x = frac_y = 0;
}

int smsdl_mouse_relative_mode_on(void)
{
	return relative_mode;
}

void smsdl_mouse_warp(int x, int y)
{
	if (x < 0)
		x = 0;
	if (x > area_w - 1)
		x = area_w - 1;
	if (y < 0)
		y = 0;
	if (y > area_h - 1)
		y = area_h - 1;
	mouse_x = x * area_counts;
	mouse_y = y * area_counts;
}

static void mouse_moved(int dx, int dy)
{
	int old_x = mouse_x / area_counts, old_y = mouse_y / area_counts;
	struct smsdl_event e;

	rel_x += dx;
	rel_y += dy;
	mouse_x += dx;
	mouse_y += dy;
	if (mouse_x < 0)
		mouse_x = 0;
	if (mouse_x > area_w * area_counts - 1)
		mouse_x = area_w * area_counts - 1;
	if (mouse_y < 0)
		mouse_y = 0;
	if (mouse_y > area_h * area_counts - 1)
		mouse_y = area_h * area_counts - 1;

	memset(&e, 0, sizeof(e));
	e.type = SMSDL_MOTION;
	e.x = mouse_x / area_counts;
	e.y = mouse_y / area_counts;
	if (relative_mode)
	{
		/* All of it, the pointer stopped at the edges or not */
		frac_x += dx;
		frac_y += dy;
		e.xrel = frac_x / area_counts;
		e.yrel = frac_y / area_counts;
		frac_x -= e.xrel * area_counts;
		frac_y -= e.yrel * area_counts;
	}
	else
	{
		e.xrel = e.x - old_x;
		e.yrel = e.y - old_y;
	}
	if (e.xrel || e.yrel)
		smsdl_front_emit(&e);
}

/* SDL's defaults: presses no more than this far apart, in time and in
 * pixels, are one double-click (or triple ...) */
#define CLICK_MS 500
#define CLICK_RADIUS 32

static void mouse_button(int n, int pressed)
{
	/* SDL's numbers for libskinkmax's: left, right, middle, side, extra */
	static const int sdl_button[5] = { SMSDL_BUTTON_LEFT, SMSDL_BUTTON_RIGHT,
									   SMSDL_BUTTON_MIDDLE, SMSDL_BUTTON_X1,
									   SMSDL_BUTTON_X2 };
	static struct
	{
		uint64_t ms;
		int x, y, count;
	} clicks[5];
	struct smsdl_event e;
	uint32_t bit;

	if (n < 0 || n >= 5)
		return;
	bit = 1u << (sdl_button[n] - 1);
	if (!pressed == !(mouse_held & bit))
		return;
	if (pressed)
		mouse_held |= bit;
	else
		mouse_held &= ~bit;
	memset(&e, 0, sizeof(e));
	e.type = SMSDL_BUTTON;
	e.down = pressed;
	e.button = sdl_button[n];
	e.x = mouse_x / area_counts;
	e.y = mouse_y / area_counts;
	if (pressed)
	{
		uint64_t now = smsdl_ticks_ms();

		if (now >= clicks[n].ms + CLICK_MS ||
			abs(e.x - clicks[n].x) > CLICK_RADIUS ||
			abs(e.y - clicks[n].y) > CLICK_RADIUS)
			clicks[n].count = 0;
		clicks[n].ms = now;
		clicks[n].x = e.x;
		clicks[n].y = e.y;
		if (clicks[n].count < 255)
			clicks[n].count++;
	}
	e.clicks = clicks[n].count;
	smsdl_front_emit(&e);
}

static void mouse_wheel(int clicks)
{
	struct smsdl_event e;

	memset(&e, 0, sizeof(e));
	e.type = SMSDL_WHEEL;
	e.wheel = clicks;
	smsdl_front_emit(&e);
}

/* ------------------------------------------------------------------- pads */

/* An SDL joystick is an SM_Pad, and so is a game controller, opened as
 * either or both */
#define PAD_JOYSTICK 1
#define PAD_CONTROLLER 2

static SM_Pad *pad_open[SMSDL_PADS];
static int pad_users[SMSDL_PADS];
static int pad_events_enabled = 1, controller_events_enabled = 1;

/* The d-pad's directions from the hat, as last sent */
static int pad_hat_dpad[SMSDL_PADS];

int smsdl_pad_count(void)
{
	return SM_PadCount();
}

static SM_Pad *open_as(int index, int user, const char *what)
{
	SM_Pad *pad;

	if (index < 0 || index >= SMSDL_PADS || !(pad = SM_PadOpen(index)))
	{
		smsdl_set_error("no %s %d", what, index);
		return NULL;
	}
	pad_open[index] = pad;
	pad_users[index] |= user;
	return pad;
}

static void close_as(SM_Pad *pad, int user)
{
	int i = smsdl_pad_index(pad);

	if (i < 0)
		return;
	pad_users[i] &= ~user;
	if (pad_users[i])
		return;
	pad_open[i] = NULL;
	pad_hat_dpad[i] = 0;
	SM_PadClose(pad);
}

SM_Pad *smsdl_pad_open(int index)
{
	return open_as(index, PAD_JOYSTICK, "joystick");
}

void smsdl_pad_close(SM_Pad *pad)
{
	close_as(pad, PAD_JOYSTICK);
}

int smsdl_pad_index(SM_Pad *pad)
{
	int i;

	for (i = 0; pad && i < SMSDL_PADS; i++)
	{
		if (pad_open[i] == pad)
			return i;
	}
	return -1;
}

const char *smsdl_pad_name(int index)
{
	static char name[128];
	SM_Pad *pad;

	if (index < 0 || index >= SMSDL_PADS)
		return NULL;
	if (pad_open[index])
		return SM_PadName(pad_open[index]);
	pad = SM_PadOpen(index);
	if (!pad)
		return NULL;
	snprintf(name, sizeof(name), "%s", SM_PadName(pad));
	SM_PadClose(pad);
	return name;
}

void smsdl_pad_events(int on)
{
	pad_events_enabled = on;
}

int smsdl_pad_events_on(void)
{
	return pad_events_enabled;
}

/* ------------------------------------------------------------ controllers */

/* SDL's controller buttons, by Linux's codes */
static const uint16_t controller_buttons[SMSDL_CONTROLLER_BUTTONS] = {
	[SMSDL_CONTROLLER_A] = BTN_SOUTH,
	[SMSDL_CONTROLLER_B] = BTN_EAST,
	[SMSDL_CONTROLLER_X] = BTN_WEST,
	[SMSDL_CONTROLLER_Y] = BTN_NORTH,
	[SMSDL_CONTROLLER_BACK] = BTN_SELECT,
	[SMSDL_CONTROLLER_GUIDE] = BTN_MODE,
	[SMSDL_CONTROLLER_START] = BTN_START,
	[SMSDL_CONTROLLER_LEFTSTICK] = BTN_THUMBL,
	[SMSDL_CONTROLLER_RIGHTSTICK] = BTN_THUMBR,
	[SMSDL_CONTROLLER_LEFTSHOULDER] = BTN_TL,
	[SMSDL_CONTROLLER_RIGHTSHOULDER] = BTN_TR,
	[SMSDL_CONTROLLER_DPAD_UP] = BTN_DPAD_UP,
	[SMSDL_CONTROLLER_DPAD_DOWN] = BTN_DPAD_DOWN,
	[SMSDL_CONTROLLER_DPAD_LEFT] = BTN_DPAD_LEFT,
	[SMSDL_CONTROLLER_DPAD_RIGHT] = BTN_DPAD_RIGHT,
};

/* SDL's controller axes, by Linux's codes; the triggers' digital buttons
 * too, for pads without analogue ones */
static const uint16_t controller_axes[SMSDL_CONTROLLER_AXES] = {
	[SMSDL_CONTROLLER_LEFTX] = ABS_X,
	[SMSDL_CONTROLLER_LEFTY] = ABS_Y,
	[SMSDL_CONTROLLER_RIGHTX] = ABS_RX,
	[SMSDL_CONTROLLER_RIGHTY] = ABS_RY,
	[SMSDL_CONTROLLER_TRIGGERLEFT] = ABS_Z,
	[SMSDL_CONTROLLER_TRIGGERRIGHT] = ABS_RZ,
};
static const uint16_t trigger_buttons[2] = { BTN_TL2, BTN_TR2 };

/* The d-pad's buttons from the hat's SM_HAT_ directions */
static const struct
{
	int hat;
	int button;
} hat_dpad[4] = {
	{ SM_HAT_UP, SMSDL_CONTROLLER_DPAD_UP },
	{ SM_HAT_DOWN, SMSDL_CONTROLLER_DPAD_DOWN },
	{ SM_HAT_LEFT, SMSDL_CONTROLLER_DPAD_LEFT },
	{ SM_HAT_RIGHT, SMSDL_CONTROLLER_DPAD_RIGHT },
};

int smsdl_controller_is(int index)
{
	SM_Pad *pad;
	int is;

	if (index < 0 || index >= SMSDL_PADS)
		return 0;
	if (pad_open[index])
		return SM_PadHasButton(pad_open[index], BTN_SOUTH);
	pad = SM_PadOpen(index);
	if (!pad)
		return 0;
	is = SM_PadHasButton(pad, BTN_SOUTH);
	SM_PadClose(pad);
	return is;
}

SM_Pad *smsdl_controller_open(int index)
{
	if (!smsdl_controller_is(index))
	{
		smsdl_set_error("joystick %d isn't a gamepad", index);
		return NULL;
	}
	return open_as(index, PAD_CONTROLLER, "game controller");
}

void smsdl_controller_close(SM_Pad *pad)
{
	close_as(pad, PAD_CONTROLLER);
}

/* Axis i's position among the pad's, or -1 */
static int axis_of(SM_Pad *pad, int code)
{
	int k;

	for (k = 0; k < SM_PadNumAxes(pad); k++)
	{
		if (SM_PadAxisCode(pad, k) == code)
			return k;
	}
	return -1;
}

int smsdl_controller_axis(SM_Pad *pad, int axis)
{
	int k, v;

	if (!pad || axis < 0 || axis >= SMSDL_CONTROLLER_AXES)
		return 0;
	k = axis_of(pad, controller_axes[axis]);
	v = k >= 0 ? SM_PadAxis(pad, k) : -32768;
	if (axis < SMSDL_CONTROLLER_TRIGGERLEFT)
		return k >= 0 ? v : 0;
	/* A trigger: 0 released, 32767 pulled */
	if (k < 0)
		return SM_PadButtonHeld(pad,
								trigger_buttons[axis -
												SMSDL_CONTROLLER_TRIGGERLEFT])
				   ? 32767
				   : 0;
	return (v + 32768) / 2 > 32767 ? 32767 : (v + 32768) / 2;
}

int smsdl_controller_button(SM_Pad *pad, int button)
{
	int i = smsdl_pad_index(pad), d;

	if (i < 0 || button < 0 || button >= SMSDL_CONTROLLER_BUTTONS)
		return 0;
	if (SM_PadButtonHeld(pad, controller_buttons[button]))
		return 1;
	for (d = 0; d < 4; d++)
	{
		if (hat_dpad[d].button == button && SM_PadNumHats(pad) > 0)
			return (SM_PadHat(pad, 0) & hat_dpad[d].hat) != 0;
	}
	return 0;
}

void smsdl_controller_events(int on)
{
	controller_events_enabled = on;
}

int smsdl_controller_events_on(void)
{
	return controller_events_enabled;
}

static void controller_axis_event(int which, int axis, int value)
{
	struct smsdl_event e;

	memset(&e, 0, sizeof(e));
	e.type = SMSDL_CONTROLLER_AXIS;
	e.which = which;
	e.index = axis;
	e.value = value;
	smsdl_front_emit(&e);
}

static void controller_button_event(int which, int button, int down)
{
	struct smsdl_event e;

	memset(&e, 0, sizeof(e));
	e.type = SMSDL_CONTROLLER_BUTTON;
	e.which = which;
	e.index = button;
	e.down = down;
	smsdl_front_emit(&e);
}

/* A change of the pad's, as the controller's */
static void controller_event(SM_Pad *pad, int which, int type, int code,
							 int value)
{
	int b, a, d;

	if (type == EV_ABS && (code == ABS_HAT0X || code == ABS_HAT0Y))
	{
		int now = SM_PadHat(pad, 0), was = pad_hat_dpad[which];

		pad_hat_dpad[which] = now;
		for (d = 0; d < 4; d++)
		{
			if ((now ^ was) & hat_dpad[d].hat)
				controller_button_event(which, hat_dpad[d].button,
										(now & hat_dpad[d].hat) != 0);
		}
		return;
	}
	if (type == EV_ABS)
	{
		for (a = 0; a < SMSDL_CONTROLLER_AXES; a++)
		{
			if (controller_axes[a] == code)
				controller_axis_event(which, a,
									  smsdl_controller_axis(pad, a));
		}
		return;
	}
	if (type != EV_KEY)
		return;
	for (b = 0; b < SMSDL_CONTROLLER_BUTTONS; b++)
	{
		if (controller_buttons[b] == code)
			controller_button_event(which, b, value != 0);
	}
	for (a = 0; a < 2; a++)
	{
		if (trigger_buttons[a] == code &&
			axis_of(pad, controller_axes[SMSDL_CONTROLLER_TRIGGERLEFT + a]) <
				0)
			controller_axis_event(which, SMSDL_CONTROLLER_TRIGGERLEFT + a,
								  value ? 32767 : 0);
	}
}

/* ---------------------------------------------------------- pads' changes */

/* A pad's change, as the joystick's event: the axis's and button's
 * numbers from their codes; SM_HAT_'s directions are SDL's */
static void joystick_event(SM_Pad *pad, int which, int type, int code,
						   int value)
{
	struct smsdl_event e;
	int k;

	memset(&e, 0, sizeof(e));
	e.which = which;
	if (type == EV_ABS && code >= ABS_HAT0X && code <= ABS_HAT3Y)
	{
		int hat = (code - ABS_HAT0X) / 2;

		if (hat >= SM_PadNumHats(pad))
			return;
		e.type = SMSDL_PAD_HAT;
		e.index = hat;
		e.value = SM_PadHat(pad, hat);
		smsdl_front_emit(&e);
	}
	else if (type == EV_ABS)
	{
		k = axis_of(pad, code);
		if (k < 0)
			return;
		e.type = SMSDL_PAD_AXIS;
		e.index = k;
		e.value = value;
		smsdl_front_emit(&e);
	}
	else if (type == EV_KEY)
	{
		for (k = 0; k < SM_PadNumButtons(pad); k++)
		{
			if (SM_PadButtonCode(pad, k) != code)
				continue;
			e.type = SMSDL_PAD_BUTTON;
			e.index = k;
			e.down = value != 0;
			smsdl_front_emit(&e);
		}
	}
}

/* A joystick's events come while their events are on, as SDL's do for
 * an opened controller's joystick too; a controller's, while theirs are */
static int joystick_events(int i)
{
	(void)i;
	return pad_events_enabled;
}

static int controller_events(int i)
{
	return controller_events_enabled && (pad_users[i] & PAD_CONTROLLER);
}

static void pad_event(SM_Pad *pad, int type, int code, int value, void *user)
{
	int which = (int)(intptr_t)user;

	if (joystick_events(which))
		joystick_event(pad, which, type, code, value);
	if (controller_events(which))
		controller_event(pad, which, type, code, value);
}

static void pad_read(int i)
{
	SM_PadPoll(pad_open[i],
			   joystick_events(i) || controller_events(i) ? pad_event : NULL,
			   (void *)(intptr_t)i);
}

void smsdl_pad_update(void)
{
	int i;

	for (i = 0; i < SMSDL_PADS; i++)
	{
		if (pad_open[i])
			pad_read(i);
	}
}

/* ----------------------------------------------------------------- events */

enum
{
	SOURCE_KEYBOARD = -1,
	SOURCE_MOUSE = -2
};

/* The descriptors to wait on, and whose each is */
static int sources(struct pollfd *pfd, int *source)
{
	int n = 0, i;

	if (SM_KeyboardFd() >= 0)
	{
		pfd[n].fd = SM_KeyboardFd();
		pfd[n].events = POLLIN;
		source[n++] = SOURCE_KEYBOARD;
	}
	if (SM_MouseFd() >= 0)
	{
		pfd[n].fd = SM_MouseFd();
		pfd[n].events = POLLIN;
		source[n++] = SOURCE_MOUSE;
	}
	for (i = 0; i < SMSDL_PADS; i++)
	{
		if (!pad_open[i])
			continue;
		pfd[n].fd = SM_PadFd(pad_open[i]);
		pfd[n].events = POLLIN;
		source[n++] = i;
	}
	return n;
}

void smsdl_poll(void)
{
	struct pollfd pfd[2 + SMSDL_PADS];
	int source[2 + SMSDL_PADS];
	int n = sources(pfd, source), i;

	if (n == 0 || poll(pfd, (nfds_t)n, 0) <= 0)
		return;
	for (i = 0; i < n; i++)
	{
		if (!pfd[i].revents)
			continue;
		if (source[i] == SOURCE_KEYBOARD)
			SM_PollKeyboard(key_event);
		else if (source[i] == SOURCE_MOUSE)
			SM_PollMouseEvents(mouse_moved, mouse_button, mouse_wheel);
		else
			pad_read(source[i]);
	}
}

void smsdl_wait(int ms)
{
	struct pollfd pfd[2 + SMSDL_PADS];
	int source[2 + SMSDL_PADS];
	int n = sources(pfd, source);

	if (n == 0)
	{
		SM_Sleep(ms < 0 || ms > 10 ? 10 : ms);
		return;
	}
	poll(pfd, (nfds_t)n, ms);
}
