/*
 * libskinkmax-sdl: SDL 3's calls (include/SDL3/SDL.h) on the core
 * (core.c) and libskinkmax.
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

#include "include/SDL3/SDL.h"

#include <pthread.h>

#include "core.h"

/* ----------------------------------------------------------------- basics */

bool SDL_Init(Uint32 flags)
{
	smsdl_init((flags & SDL_INIT_VIDEO) != 0);
	return true;
}

void SDL_Quit(void)
{
	smsdl_quit();
}

const char *SDL_GetError(void)
{
	return smsdl_error();
}

bool SDL_SetError(const char *fmt, ...)
{
	char message[256];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(message, sizeof(message), fmt, ap);
	va_end(ap);
	smsdl_set_error("%s", message);
	return false;
}

Uint64 SDL_GetTicks(void)
{
	return smsdl_ticks_ms();
}

void SDL_Delay(Uint32 ms)
{
	SM_Sleep((int)ms);
}

/* SDL 3's is its own, kept */
const char *SDL_GetBasePath(void)
{
	static char *path;

	if (!path)
		path = smsdl_base_path();
	return path;
}

char *SDL_GetPrefPath(const char *org, const char *app)
{
	return smsdl_pref_path(org, app);
}

bool SDL_ShowSimpleMessageBox(Uint32 flags, const char *title,
							  const char *message, SDL_Window *window)
{
	(void)flags;
	(void)window;
	smsdl_message(title, message);
	return true;
}

struct SDL_Mutex
{
	pthread_mutex_t m;
};

SDL_Mutex *SDL_CreateMutex(void)
{
	SDL_Mutex *mutex = malloc(sizeof(*mutex));
	pthread_mutexattr_t attr;

	if (!mutex)
	{
		smsdl_set_error("out of memory");
		return NULL;
	}
	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&mutex->m, &attr);
	pthread_mutexattr_destroy(&attr);
	return mutex;
}

void SDL_LockMutex(SDL_Mutex *mutex)
{
	if (mutex)
		pthread_mutex_lock(&mutex->m);
}

void SDL_UnlockMutex(SDL_Mutex *mutex)
{
	if (mutex)
		pthread_mutex_unlock(&mutex->m);
}

void SDL_DestroyMutex(SDL_Mutex *mutex)
{
	if (!mutex)
		return;
	pthread_mutex_destroy(&mutex->m);
	free(mutex);
}

/* ----------------------------------------------------------- keys, mouse */

SDL_Keymod SDL_GetModState(void)
{
	return smsdl_mod_state();
}

SDL_Keycode SDL_GetKeyFromName(const char *name)
{
	SDL_Scancode sc = smsdl_scancode_from_name(name);

	return sc == SDL_SCANCODE_UNKNOWN ? SDLK_UNKNOWN : smsdl_keycode(sc);
}

void SM_SDLMouseArea(int w, int h, int counts)
{
	smsdl_mouse_area(w, h, counts);
}

bool SDL_SetWindowRelativeMouseMode(SDL_Window *window, bool enabled)
{
	(void)window;
	smsdl_mouse_relative_mode(enabled);
	return true;
}

void SDL_WarpMouseInWindow(SDL_Window *window, float x, float y)
{
	(void)window;
	smsdl_mouse_warp((int)x, (int)y);
}

SDL_MouseButtonFlags SDL_GetMouseState(float *x, float *y)
{
	int ix, iy;
	Uint32 held;

	smsdl_poll();
	held = smsdl_mouse_state(&ix, &iy);
	if (x)
		*x = (float)ix;
	if (y)
		*y = (float)iy;
	return held;
}

/* The mouse read first: the game asks for its movement each frame */
SDL_MouseButtonFlags SDL_GetRelativeMouseState(float *x, float *y)
{
	int dx, dy;
	Uint32 held;

	smsdl_poll();
	held = smsdl_mouse_relative(&dx, &dy);
	if (x)
		*x = (float)dx;
	if (y)
		*y = (float)dy;
	return held;
}

/* -------------------------------------------------------------- joysticks */

/* An SDL_Joystick is an SM_Pad; instance IDs are the pads' numbers, from
 * 1 */

SDL_JoystickID *SDL_GetJoysticks(int *count)
{
	int n = smsdl_pad_count(), i;
	SDL_JoystickID *ids;

	if (n > SMSDL_PADS)
		n = SMSDL_PADS;
	ids = calloc((size_t)n + 1, sizeof(*ids));
	if (count)
		*count = ids ? n : 0;
	if (!ids)
	{
		smsdl_set_error("out of memory");
		return NULL;
	}
	for (i = 0; i < n; i++)
		ids[i] = (SDL_JoystickID)(i + 1);
	return ids;
}

SDL_Joystick *SDL_OpenJoystick(SDL_JoystickID instance_id)
{
	return (SDL_Joystick *)smsdl_pad_open((int)instance_id - 1);
}

void SDL_CloseJoystick(SDL_Joystick *joystick)
{
	smsdl_pad_close((SM_Pad *)joystick);
}

int SDL_GetNumJoystickButtons(SDL_Joystick *joystick)
{
	return SM_PadNumButtons((SM_Pad *)joystick);
}

int SDL_GetNumJoystickHats(SDL_Joystick *joystick)
{
	return SM_PadNumHats((SM_Pad *)joystick);
}

Sint16 SDL_GetJoystickAxis(SDL_Joystick *joystick, int axis)
{
	return (Sint16)SM_PadAxis((SM_Pad *)joystick, axis);
}

/* SM_HAT_'s directions are SDL's */
Uint8 SDL_GetJoystickHat(SDL_Joystick *joystick, int hat)
{
	return (Uint8)SM_PadHat((SM_Pad *)joystick, hat);
}

bool SDL_GetJoystickButton(SDL_Joystick *joystick, int button)
{
	return SM_PadButton((SM_Pad *)joystick, button) != 0;
}

void SDL_UpdateJoysticks(void)
{
	smsdl_pad_update();
}

void SDL_SetJoystickEventsEnabled(bool enabled)
{
	smsdl_pad_events(enabled);
}

bool SDL_JoystickEventsEnabled(void)
{
	return smsdl_pad_events_on() != 0;
}

/* ----------------------------------------------------------------- events */

#define QUEUE 256

static SDL_Event queue[QUEUE];
static unsigned queue_head, queue_len;

bool SDL_PushEvent(SDL_Event *event)
{
	if (queue_len == QUEUE)
	{
		smsdl_set_error("the event queue is full");
		return false;
	}
	if (!event->common.timestamp)
		event->common.timestamp = SM_Micros() * 1000u;
	queue[(queue_head + queue_len++) % QUEUE] = *event;
	return true;
}

/* The core's, as SDL 3's */
void smsdl_front_emit(const struct smsdl_event *c)
{
	SDL_Event e;

	memset(&e, 0, sizeof(e));
	switch (c->type)
	{
	case SMSDL_KEY:
		e.type = c->down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
		e.key.windowID = 1;
		e.key.down = c->down != 0;
		e.key.repeat = c->repeat != 0;
		e.key.scancode = c->scancode;
		e.key.key = c->keycode;
		e.key.mod = c->mod;
		e.key.raw = (Uint16)c->raw;
		break;
	case SMSDL_MOTION:
		e.type = SDL_EVENT_MOUSE_MOTION;
		e.motion.windowID = 1;
		e.motion.state = smsdl_mouse_state(NULL, NULL);
		e.motion.x = (float)c->x;
		e.motion.y = (float)c->y;
		e.motion.xrel = (float)c->xrel;
		e.motion.yrel = (float)c->yrel;
		break;
	case SMSDL_BUTTON:
		e.type = c->down ? SDL_EVENT_MOUSE_BUTTON_DOWN
						 : SDL_EVENT_MOUSE_BUTTON_UP;
		e.button.windowID = 1;
		e.button.button = (Uint8)c->button;
		e.button.down = c->down != 0;
		e.button.clicks = (Uint8)c->clicks;
		e.button.x = (float)c->x;
		e.button.y = (float)c->y;
		break;
	case SMSDL_WHEEL:
		e.type = SDL_EVENT_MOUSE_WHEEL;
		e.wheel.windowID = 1;
		e.wheel.y = (float)c->wheel;
		break;
	case SMSDL_PAD_AXIS:
		e.type = SDL_EVENT_JOYSTICK_AXIS_MOTION;
		e.jaxis.which = (SDL_JoystickID)(c->which + 1);
		e.jaxis.axis = (Uint8)c->index;
		e.jaxis.value = (Sint16)c->value;
		break;
	case SMSDL_PAD_HAT:
		e.type = SDL_EVENT_JOYSTICK_HAT_MOTION;
		e.jhat.which = (SDL_JoystickID)(c->which + 1);
		e.jhat.hat = (Uint8)c->index;
		e.jhat.value = (Uint8)c->value;
		break;
	case SMSDL_PAD_BUTTON:
		e.type = c->down ? SDL_EVENT_JOYSTICK_BUTTON_DOWN
						 : SDL_EVENT_JOYSTICK_BUTTON_UP;
		e.jbutton.which = (SDL_JoystickID)(c->which + 1);
		e.jbutton.button = (Uint8)c->index;
		e.jbutton.down = c->down != 0;
		break;
	default:
		/* SDL 3's text comes with SDL_StartTextInput, which isn't here */
		return;
	}
	SDL_PushEvent(&e);
}

void SDL_PumpEvents(void)
{
	static int focused;

	/* The screen is the game's from the start: SDL's window, shown,
	   gets the focus */
	if (!focused)
	{
		SDL_Event e;

		focused = 1;
		memset(&e, 0, sizeof(e));
		e.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
		e.window.windowID = 1;
		SDL_PushEvent(&e);
	}
	smsdl_poll();
}

bool SDL_PollEvent(SDL_Event *event)
{
	if (queue_len == 0)
		SDL_PumpEvents();
	if (queue_len == 0)
		return false;
	if (event)
	{
		*event = queue[queue_head];
		queue_head = (queue_head + 1) % QUEUE;
		queue_len--;
	}
	return true;
}

bool SDL_WaitEventTimeout(SDL_Event *event, Sint32 timeoutMS)
{
	uint64_t until =
		smsdl_ticks_ms() + (uint64_t)(timeoutMS < 0 ? 0 : timeoutMS);

	for (;;)
	{
		int64_t left;

		if (SDL_PollEvent(event))
			return true;
		left = (int64_t)(until - smsdl_ticks_ms());
		if (timeoutMS >= 0 && left <= 0)
			return false;
		smsdl_wait(timeoutMS < 0 ? -1 : (int)left);
	}
}

bool SDL_WaitEvent(SDL_Event *event)
{
	return SDL_WaitEventTimeout(event, -1);
}
