/*
 * The Ur-Quan Masters on Skink Max: SDL 2's calls the game makes (SDL.h),
 * but for its surfaces (surface.c), screen (video.c) and sound (the GUS,
 * audiodrv_gus.c), on libskinkmax. Cave Story's Skink Max layer
 * (skinkmax-cports user/cavestory), which is OpenTyrian's:
 *
 *   keys      : the console's keyboard, raw, as SDL's key events, with
 *               the modifiers held; while text input is on, the
 *               characters the keys type on a US keyboard as SDL's text
 *               events too
 *   joysticks : libskinkmax's pads; axes, hats and buttons numbered
 *               as SDL's Linux driver numbers them, their changes as
 *               SDL's joystick events
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#define _GNU_SOURCE

#include <poll.h>
#include <stdint.h>
#include <linux/input.h>

#include <libskinkmax.h>

#include "SDL.h"

/* sdl_tables.c: SDL's own */
extern const SDL_Scancode SM_linux_scancodes[];
extern const int SM_linux_scancodes_count;

/* ----------------------------------------------------------------- basics */

static char error[256];

int SDL_SetError(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(error, sizeof(error), fmt, ap);
	va_end(ap);
	return -1;
}

const char *SDL_GetError(void)
{
	return error;
}

void SDL_ClearError(void)
{
	error[0] = '\0';
}

void SDL_GetVersion(SDL_version *ver)
{
	SDL_VERSION(ver);
}

int SDL_Init(Uint32 flags)
{
	return SDL_InitSubSystem(flags);
}

int SDL_InitSubSystem(Uint32 flags)
{
	(void)flags;
	SM_Micros(); /* the ticks count from here */
	return 0;
}

void SDL_QuitSubSystem(Uint32 flags)
{
	(void)flags;
}

void SDL_Quit(void)
{
}

Uint32 SDL_GetTicks(void)
{
	return (Uint32)(SM_Micros() / 1000);
}

void SDL_Delay(Uint32 ms)
{
	SM_Sleep((int)ms);
}

SDL_bool SDL_SetHint(const char *name, const char *value)
{
	(void)name;
	(void)value;
	return SDL_FALSE;
}

int SDL_ShowCursor(int toggle)
{
	(void)toggle;
	return SDL_DISABLE;
}

/* ----------------------------------------------------------------- events */

static SDL_Event queue[256];
static unsigned queue_head, queue_len;

static void push_event(const SDL_Event *event)
{
	if (queue_len == sizeof(queue) / sizeof(queue[0]))
		return;
	queue[(queue_head + queue_len++) % (sizeof(queue) / sizeof(queue[0]))] =
		*event;
}

/* ------------------------------------------------------------------- keys */

static Uint8 key_down[SDL_NUM_SCANCODES];
static Uint16 mods;
static int text_input;

/* What the keys from A to / type on a US keyboard, from SDL_SCANCODE_A
 * (4) on, unshifted and shifted; SDL's default keymap is the unshifted */
static const char us_plain[] = "abcdefghijklmnopqrstuvwxyz1234567890\r\033\b\t "
							   "-=[]\\#;'`,./";
static const char us_shift[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\r\033\b\t "
							   "_+{}|~:\"~<>?";

static SDL_Keycode keycode_of(SDL_Scancode sc)
{
	if (sc >= SDL_SCANCODE_A && sc < SDL_SCANCODE_A + (int)sizeof(us_plain) - 1)
		return (unsigned char)us_plain[sc - SDL_SCANCODE_A];
	if (sc == SDL_SCANCODE_DELETE)
		return SDLK_DELETE;
	return SDL_SCANCODE_TO_KEYCODE(sc);
}

static Uint16 mod_of(SDL_Scancode sc)
{
	switch (sc)
	{
	case SDL_SCANCODE_LSHIFT:
		return KMOD_LSHIFT;
	case SDL_SCANCODE_RSHIFT:
		return KMOD_RSHIFT;
	case SDL_SCANCODE_LCTRL:
		return KMOD_LCTRL;
	case SDL_SCANCODE_RCTRL:
		return KMOD_RCTRL;
	case SDL_SCANCODE_LALT:
		return KMOD_LALT;
	case SDL_SCANCODE_RALT:
		return KMOD_RALT;
	case SDL_SCANCODE_LGUI:
		return KMOD_LGUI;
	case SDL_SCANCODE_RGUI:
		return KMOD_RGUI;
	default:
		return 0;
	}
}

void SDL_StartTextInput(void)
{
	text_input = 1;
}

void SDL_StopTextInput(void)
{
	text_input = 0;
}

/* The character a key types, shifted or not: printable ones only */
static char typed(SDL_Scancode sc)
{
	char c;

	if (sc < SDL_SCANCODE_A || sc >= SDL_SCANCODE_A + (int)sizeof(us_plain) - 1)
		return 0;
	c = (mods & KMOD_SHIFT) ? us_shift[sc - SDL_SCANCODE_A]
							: us_plain[sc - SDL_SCANCODE_A];
	if ((mods & KMOD_CAPS) && c >= 'a' && c <= 'z')
		c = (char)(c - 'a' + 'A');
	else if ((mods & KMOD_CAPS) && c >= 'A' && c <= 'Z')
		c = (char)(c - 'A' + 'a');
	return c >= ' ' && c < 0x7f ? c : 0;
}

static void key_event(int code, int pressed)
{
	SDL_Event e;
	SDL_Scancode sc;
	char c;

	if (code < 0 || code >= SM_linux_scancodes_count)
		return;
	sc = SM_linux_scancodes[code];
	if (sc == SDL_SCANCODE_UNKNOWN)
		return;
	if (!pressed && !key_down[sc])
		return;

	if (pressed)
		mods |= mod_of(sc);
	else
		mods &= (Uint16)~mod_of(sc);
	if (pressed && !key_down[sc])
	{
		/* The locks turn over as they're pressed */
		if (sc == SDL_SCANCODE_CAPSLOCK)
			mods ^= KMOD_CAPS;
		if (sc == SDL_SCANCODE_NUMLOCKCLEAR)
			mods ^= KMOD_NUM;
	}

	memset(&e, 0, sizeof(e));
	e.type = pressed ? SDL_KEYDOWN : SDL_KEYUP;
	e.key.state = pressed ? SDL_PRESSED : SDL_RELEASED;
	/* The console sends a held key's repeats as more presses */
	e.key.repeat = pressed && key_down[sc];
	key_down[sc] = (Uint8)pressed;
	e.key.keysym.scancode = sc;
	e.key.keysym.sym = keycode_of(sc);
	e.key.keysym.mod = mods;
	push_event(&e);

	if (pressed && text_input && !(mods & (KMOD_CTRL | KMOD_ALT)) &&
		(c = typed(sc)) != 0)
	{
		memset(&e, 0, sizeof(e));
		e.type = SDL_TEXTINPUT;
		e.text.text[0] = c;
		push_event(&e);
	}
}

/* -------------------------------------------------------------- joysticks */

/* libskinkmax's pads: an SDL_Joystick is an SM_Pad */

#define MAX_JOYSTICKS 4

static SM_Pad *joystick_open[MAX_JOYSTICKS];

int SDL_NumJoysticks(void)
{
	return SM_PadCount();
}

/* The pad opened for it: opening it again gives the same one */
const char *SDL_JoystickNameForIndex(int device_index)
{
	SM_Pad *pad = SM_PadOpen(device_index);

	return pad ? SM_PadName(pad) : NULL;
}

const char *SDL_JoystickName(SDL_Joystick *joystick)
{
	return joystick ? SM_PadName((SM_Pad *)joystick) : NULL;
}

SDL_Joystick *SDL_JoystickOpen(int device_index)
{
	SM_Pad *pad;

	if (device_index < 0 || device_index >= MAX_JOYSTICKS ||
		!(pad = SM_PadOpen(device_index)))
	{
		SDL_SetError("no joystick %d", device_index);
		return NULL;
	}
	joystick_open[device_index] = pad;
	return (SDL_Joystick *)pad;
}

void SDL_JoystickClose(SDL_Joystick *joystick)
{
	int i;

	if (!joystick)
		return;
	for (i = 0; i < MAX_JOYSTICKS; i++)
	{
		if (joystick_open[i] == (SM_Pad *)joystick)
			joystick_open[i] = NULL;
	}
	SM_PadClose((SM_Pad *)joystick);
}

int SDL_JoystickNumAxes(SDL_Joystick *joystick)
{
	return joystick ? SM_PadNumAxes((SM_Pad *)joystick) : 0;
}

int SDL_JoystickNumButtons(SDL_Joystick *joystick)
{
	return joystick ? SM_PadNumButtons((SM_Pad *)joystick) : 0;
}

int SDL_JoystickNumHats(SDL_Joystick *joystick)
{
	return joystick ? SM_PadNumHats((SM_Pad *)joystick) : 0;
}

int SDL_JoystickEventState(int state)
{
	(void)state;
	return SDL_ENABLE;
}

/* A pad's changes, as SDL's events: the axis's and button's numbers
 * from their codes; SM_HAT_'s directions are SDL's */
static void joystick_event(SM_Pad *pad, int type, int code, int value,
						   void *user)
{
	int which = (int)(intptr_t)user, k;
	SDL_Event e;

	memset(&e, 0, sizeof(e));
	if (type == EV_ABS && code >= ABS_HAT0X && code <= ABS_HAT3Y)
	{
		int hat = (code - ABS_HAT0X) / 2;

		if (hat >= SM_PadNumHats(pad))
			return;
		e.type = SDL_JOYHATMOTION;
		e.jhat.which = which;
		e.jhat.hat = (Uint8)hat;
		e.jhat.value = (Uint8)SM_PadHat(pad, hat);
		push_event(&e);
	}
	else if (type == EV_ABS)
	{
		for (k = 0; k < SM_PadNumAxes(pad); k++)
		{
			if (SM_PadAxisCode(pad, k) != code)
				continue;
			e.type = SDL_JOYAXISMOTION;
			e.jaxis.which = which;
			e.jaxis.axis = (Uint8)k;
			e.jaxis.value = (Sint16)value;
			push_event(&e);
		}
	}
	else if (type == EV_KEY)
	{
		for (k = 0; k < SM_PadNumButtons(pad); k++)
		{
			if (SM_PadButtonCode(pad, k) != code)
				continue;
			e.type = value ? SDL_JOYBUTTONDOWN : SDL_JOYBUTTONUP;
			e.jbutton.which = which;
			e.jbutton.button = (Uint8)k;
			e.jbutton.state = value ? SDL_PRESSED : SDL_RELEASED;
			push_event(&e);
		}
	}
}

/* One poll() over the keyboard and the pads, then reads of just those
 * with something to read: the game polls several hundred times a second */
static void poll_input(void)
{
	struct pollfd pfd[1 + MAX_JOYSTICKS];
	int pad[1 + MAX_JOYSTICKS];
	int n = 0, i;

	if (SM_KeyboardFd() >= 0)
	{
		pfd[n].fd = SM_KeyboardFd();
		pfd[n].events = POLLIN;
		pad[n++] = -1;
	}
	for (i = 0; i < MAX_JOYSTICKS; i++)
	{
		if (!joystick_open[i])
			continue;
		pfd[n].fd = SM_PadFd(joystick_open[i]);
		pfd[n].events = POLLIN;
		pad[n++] = i;
	}
	if (n == 0 || poll(pfd, (nfds_t)n, 0) <= 0)
		return;
	for (i = 0; i < n; i++)
	{
		if (!pfd[i].revents)
			continue;
		if (pad[i] >= 0)
			SM_PadPoll(joystick_open[pad[i]], joystick_event,
					   (void *)(intptr_t)pad[i]);
		else
			SM_PollKeyboard(key_event);
	}
}

int SDL_PollEvent(SDL_Event *event)
{
	if (queue_len == 0)
		poll_input();
	if (queue_len == 0)
		return 0;
	if (event)
		*event = queue[queue_head];
	queue_head = (queue_head + 1) % (sizeof(queue) / sizeof(queue[0]));
	queue_len--;
	return 1;
}
