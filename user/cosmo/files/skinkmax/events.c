/*
 * Cosmo-Engine on Skink Max: the keyboard and the pad, as SDL's events,
 * for input.c to take as it takes SDL's own (SDL's headers are used for
 * its types alone):
 *
 *   keyboard : the console's the game runs on (libskinkmax), its keycodes as
 *              SDL's keys on a US keyboard; a key pressed again before
 *              it's released (the console's repeat) is a repeat
 *   pad      : the first pad libskinkmax finds, as an SDL game
 *              controller: its buttons by Linux's gamepad names (A south,
 *              B east, X west, Y north), its d-pad's buttons or hat as
 *              the d-pad, its sticks as the sticks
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

#include <string.h>
#include <linux/input.h>

#include <libskinkmax.h>

#include "events.h"

#define QUEUE 256
static SDL_Event queue[QUEUE];
static int queue_head, queue_count;

static void push(const SDL_Event *event)
{
	if (queue_count == QUEUE)
		return;
	queue[(queue_head + queue_count) % QUEUE] = *event;
	queue_count++;
}

/* -------------------------------------------------------------- keyboard */

/* Linux's keycodes as SDL's keys on a US keyboard */
static const SDL_Keycode keys[KEY_COMPOSE + 1] = {
	[KEY_ESC] = SDLK_ESCAPE,
	[KEY_1] = SDLK_1,
	[KEY_2] = SDLK_2,
	[KEY_3] = SDLK_3,
	[KEY_4] = SDLK_4,
	[KEY_5] = SDLK_5,
	[KEY_6] = SDLK_6,
	[KEY_7] = SDLK_7,
	[KEY_8] = SDLK_8,
	[KEY_9] = SDLK_9,
	[KEY_0] = SDLK_0,
	[KEY_MINUS] = SDLK_MINUS,
	[KEY_EQUAL] = SDLK_EQUALS,
	[KEY_BACKSPACE] = SDLK_BACKSPACE,
	[KEY_TAB] = SDLK_TAB,
	[KEY_Q] = SDLK_q,
	[KEY_W] = SDLK_w,
	[KEY_E] = SDLK_e,
	[KEY_R] = SDLK_r,
	[KEY_T] = SDLK_t,
	[KEY_Y] = SDLK_y,
	[KEY_U] = SDLK_u,
	[KEY_I] = SDLK_i,
	[KEY_O] = SDLK_o,
	[KEY_P] = SDLK_p,
	[KEY_LEFTBRACE] = SDLK_LEFTBRACKET,
	[KEY_RIGHTBRACE] = SDLK_RIGHTBRACKET,
	[KEY_ENTER] = SDLK_RETURN,
	[KEY_LEFTCTRL] = SDLK_LCTRL,
	[KEY_A] = SDLK_a,
	[KEY_S] = SDLK_s,
	[KEY_D] = SDLK_d,
	[KEY_F] = SDLK_f,
	[KEY_G] = SDLK_g,
	[KEY_H] = SDLK_h,
	[KEY_J] = SDLK_j,
	[KEY_K] = SDLK_k,
	[KEY_L] = SDLK_l,
	[KEY_SEMICOLON] = SDLK_SEMICOLON,
	[KEY_APOSTROPHE] = SDLK_QUOTE,
	[KEY_GRAVE] = SDLK_BACKQUOTE,
	[KEY_LEFTSHIFT] = SDLK_LSHIFT,
	[KEY_BACKSLASH] = SDLK_BACKSLASH,
	[KEY_Z] = SDLK_z,
	[KEY_X] = SDLK_x,
	[KEY_C] = SDLK_c,
	[KEY_V] = SDLK_v,
	[KEY_B] = SDLK_b,
	[KEY_N] = SDLK_n,
	[KEY_M] = SDLK_m,
	[KEY_COMMA] = SDLK_COMMA,
	[KEY_DOT] = SDLK_PERIOD,
	[KEY_SLASH] = SDLK_SLASH,
	[KEY_RIGHTSHIFT] = SDLK_RSHIFT,
	[KEY_KPASTERISK] = SDLK_KP_MULTIPLY,
	[KEY_LEFTALT] = SDLK_LALT,
	[KEY_SPACE] = SDLK_SPACE,
	[KEY_CAPSLOCK] = SDLK_CAPSLOCK,
	[KEY_F1] = SDLK_F1,
	[KEY_F2] = SDLK_F2,
	[KEY_F3] = SDLK_F3,
	[KEY_F4] = SDLK_F4,
	[KEY_F5] = SDLK_F5,
	[KEY_F6] = SDLK_F6,
	[KEY_F7] = SDLK_F7,
	[KEY_F8] = SDLK_F8,
	[KEY_F9] = SDLK_F9,
	[KEY_F10] = SDLK_F10,
	[KEY_NUMLOCK] = SDLK_NUMLOCKCLEAR,
	[KEY_SCROLLLOCK] = SDLK_SCROLLLOCK,
	[KEY_KP7] = SDLK_KP_7,
	[KEY_KP8] = SDLK_KP_8,
	[KEY_KP9] = SDLK_KP_9,
	[KEY_KPMINUS] = SDLK_KP_MINUS,
	[KEY_KP4] = SDLK_KP_4,
	[KEY_KP5] = SDLK_KP_5,
	[KEY_KP6] = SDLK_KP_6,
	[KEY_KPPLUS] = SDLK_KP_PLUS,
	[KEY_KP1] = SDLK_KP_1,
	[KEY_KP2] = SDLK_KP_2,
	[KEY_KP3] = SDLK_KP_3,
	[KEY_KP0] = SDLK_KP_0,
	[KEY_KPDOT] = SDLK_KP_PERIOD,
	[KEY_102ND] = SDLK_BACKSLASH,
	[KEY_F11] = SDLK_F11,
	[KEY_F12] = SDLK_F12,
	[KEY_KPENTER] = SDLK_KP_ENTER,
	[KEY_RIGHTCTRL] = SDLK_RCTRL,
	[KEY_KPSLASH] = SDLK_KP_DIVIDE,
	[KEY_SYSRQ] = SDLK_PRINTSCREEN,
	[KEY_RIGHTALT] = SDLK_RALT,
	[KEY_HOME] = SDLK_HOME,
	[KEY_UP] = SDLK_UP,
	[KEY_PAGEUP] = SDLK_PAGEUP,
	[KEY_LEFT] = SDLK_LEFT,
	[KEY_RIGHT] = SDLK_RIGHT,
	[KEY_END] = SDLK_END,
	[KEY_DOWN] = SDLK_DOWN,
	[KEY_PAGEDOWN] = SDLK_PAGEDOWN,
	[KEY_INSERT] = SDLK_INSERT,
	[KEY_DELETE] = SDLK_DELETE,
	[KEY_PAUSE] = SDLK_PAUSE,
	[KEY_LEFTMETA] = SDLK_LGUI,
	[KEY_RIGHTMETA] = SDLK_RGUI,
	[KEY_COMPOSE] = SDLK_APPLICATION,
};

static unsigned char key_down[KEY_COMPOSE + 1];

static void key(int code, int pressed)
{
	SDL_Event event;

	if (code < 0 || code > KEY_COMPOSE || !keys[code])
		return;
	memset(&event, 0, sizeof(event));
	event.type = pressed ? SDL_KEYDOWN : SDL_KEYUP;
	event.key.state = pressed ? SDL_PRESSED : SDL_RELEASED;
	event.key.repeat = pressed && key_down[code];
	event.key.keysym.sym = keys[code];
	key_down[code] = (unsigned char)pressed;
	push(&event);
}

/* ------------------------------------------------------------------- pad */

static SM_Pad *pad;
static int pad_hat_x, pad_hat_y; /* -1, 0 or 1 */

static const struct
{
	uint16_t code;
	uint8_t button;
} pad_buttons[] = {
	{ BTN_SOUTH, SDL_CONTROLLER_BUTTON_A },
	{ BTN_EAST, SDL_CONTROLLER_BUTTON_B },
	{ BTN_WEST, SDL_CONTROLLER_BUTTON_X },
	{ BTN_NORTH, SDL_CONTROLLER_BUTTON_Y },
	{ BTN_SELECT, SDL_CONTROLLER_BUTTON_BACK },
	{ BTN_MODE, SDL_CONTROLLER_BUTTON_GUIDE },
	{ BTN_START, SDL_CONTROLLER_BUTTON_START },
	{ BTN_THUMBL, SDL_CONTROLLER_BUTTON_LEFTSTICK },
	{ BTN_THUMBR, SDL_CONTROLLER_BUTTON_RIGHTSTICK },
	{ BTN_TL, SDL_CONTROLLER_BUTTON_LEFTSHOULDER },
	{ BTN_TR, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
	{ BTN_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_UP },
	{ BTN_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN },
	{ BTN_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT },
	{ BTN_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
};

int SM_EventsStart(void)
{
	pad = SM_PadOpen(0);
	return pad != NULL;
}

void SM_EventsStop(void)
{
	SM_PadClose(pad);
	pad = NULL;
}

static void pad_button(uint8_t button, int pressed)
{
	SDL_Event event;

	memset(&event, 0, sizeof(event));
	event.type = pressed ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
	event.cbutton.button = button;
	event.cbutton.state = pressed ? SDL_PRESSED : SDL_RELEASED;
	push(&event);
}

/* The hat's new position, as the d-pad's buttons */
static void pad_hat(int x, int y)
{
	if (x != pad_hat_x)
	{
		if (pad_hat_x)
			pad_button(pad_hat_x < 0 ? SDL_CONTROLLER_BUTTON_DPAD_LEFT
									 : SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
					   0);
		if (x)
			pad_button(x < 0 ? SDL_CONTROLLER_BUTTON_DPAD_LEFT
							 : SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
					   1);
		pad_hat_x = x;
	}
	if (y != pad_hat_y)
	{
		if (pad_hat_y)
			pad_button(pad_hat_y < 0 ? SDL_CONTROLLER_BUTTON_DPAD_UP
									 : SDL_CONTROLLER_BUTTON_DPAD_DOWN,
					   0);
		if (y)
			pad_button(y < 0 ? SDL_CONTROLLER_BUTTON_DPAD_UP
							 : SDL_CONTROLLER_BUTTON_DPAD_DOWN,
					   1);
		pad_hat_y = y;
	}
}

static void pad_event(SM_Pad *p, int type, int code, int v, void *user)
{
	SDL_Event event;
	size_t b;

	(void)p;
	(void)user;
	if (type == EV_ABS)
	{
		switch (code)
		{
		case ABS_X:
		case ABS_Y:
		case ABS_RX:
		case ABS_RY:
			memset(&event, 0, sizeof(event));
			event.type = SDL_CONTROLLERAXISMOTION;
			event.caxis.axis = code == ABS_X	? SDL_CONTROLLER_AXIS_LEFTX
							   : code == ABS_Y	? SDL_CONTROLLER_AXIS_LEFTY
							   : code == ABS_RX ? SDL_CONTROLLER_AXIS_RIGHTX
												: SDL_CONTROLLER_AXIS_RIGHTY;
			event.caxis.value = (int16_t)v;
			push(&event);
			break;
		case ABS_HAT0X:
			pad_hat(v, pad_hat_y);
			break;
		case ABS_HAT0Y:
			pad_hat(pad_hat_x, v);
			break;
		}
	}
	else if (type == EV_KEY)
	{
		for (b = 0; b < sizeof(pad_buttons) / sizeof(pad_buttons[0]); b++)
			if (pad_buttons[b].code == code)
				pad_button(pad_buttons[b].button, v);
	}
}

static void read_pad(void)
{
	SM_PadPoll(pad, pad_event, NULL);
}

/* ---------------------------------------------------------------- events */

int SM_PollEvent(SDL_Event *event)
{
	if (!queue_count)
	{
		SM_PollKeyboard(key);
		read_pad();
	}
	if (!queue_count)
		return 0;
	*event = queue[queue_head];
	queue_head = (queue_head + 1) % QUEUE;
	queue_count--;
	return 1;
}

void SM_FlushKeyEvents(void)
{
	SDL_Event kept[QUEUE];
	int n = 0, i;

	SM_PollKeyboard(key);
	read_pad();
	for (i = 0; i < queue_count; i++)
	{
		const SDL_Event *e = &queue[(queue_head + i) % QUEUE];

		if (e->type != SDL_KEYDOWN && e->type != SDL_KEYUP)
			kept[n++] = *e;
	}
	for (i = 0; i < n; i++)
		queue[i] = kept[i];
	queue_head = 0;
	queue_count = n;
}
