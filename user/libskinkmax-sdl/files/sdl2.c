/*
 * libskinkmax-sdl: SDL 2's calls (include/SDL.h) on the core (core.c)
 * and libskinkmax. Its sound is OpenTyrian's Skink Max layer's, its
 * conversions Cave Story's.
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

#include "include/SDL.h"

#include <linux/input.h>

#include "core.h"

/* ----------------------------------------------------------------- basics */

void SDL_GetVersion(SDL_version *ver)
{
	SDL_VERSION(ver);
}

size_t SDL_strlcpy(char *dst, const char *src, size_t maxlen)
{
	size_t len = strlen(src);

	if (maxlen > 0)
	{
		size_t n = len < maxlen - 1 ? len : maxlen - 1;

		memcpy(dst, src, n);
		dst[n] = '\0';
	}
	return len;
}

int SDL_Init(Uint32 flags)
{
	return SDL_InitSubSystem(flags);
}

int SDL_InitSubSystem(Uint32 flags)
{
	smsdl_init((flags & SDL_INIT_VIDEO) != 0);
	return 0;
}

void SDL_QuitSubSystem(Uint32 flags)
{
	(void)flags;
}

void SDL_Quit(void)
{
	SDL_CloseAudio();
	smsdl_quit();
}

const char *SDL_GetError(void)
{
	return smsdl_error();
}

int SDL_SetError(const char *fmt, ...)
{
	char message[256];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(message, sizeof(message), fmt, ap);
	va_end(ap);
	smsdl_set_error("%s", message);
	return -1;
}

void SDL_ClearError(void)
{
	smsdl_clear_error();
}

Uint32 SDL_GetTicks(void)
{
	return (Uint32)smsdl_ticks_ms();
}

Uint64 SDL_GetTicks64(void)
{
	return smsdl_ticks_ms();
}

void SDL_Delay(Uint32 ms)
{
	SM_Sleep((int)ms);
}

char *SDL_GetBasePath(void)
{
	return smsdl_base_path();
}

char *SDL_GetPrefPath(const char *org, const char *app)
{
	return smsdl_pref_path(org, app);
}

SDL_bool SDL_SetHint(const char *name, const char *value)
{
	(void)name;
	(void)value;
	return SDL_FALSE;
}

/* ---------------------------------------------------------------- logging */

static SDL_LogPriority log_priority = SDL_LOG_PRIORITY_INFO;

void SDL_LogSetAllPriority(SDL_LogPriority priority)
{
	log_priority = priority;
}

void SDL_LogSetPriority(int category, SDL_LogPriority priority)
{
	(void)category;
	log_priority = priority;
}

void SDL_LogMessageV(int category, SDL_LogPriority priority, const char *fmt,
					 va_list ap)
{
	(void)category;
	if (priority < log_priority)
		return;
	vfprintf(stderr, fmt, ap);
	fputc('\n', stderr);
}

void SDL_Log(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, fmt,
					ap);
	va_end(ap);
}

#define LOG_AT(name, priority)                            \
	void name(int category, const char *fmt, ...)         \
	{                                                     \
		va_list ap;                                       \
                                                          \
		va_start(ap, fmt);                                \
		SDL_LogMessageV(category, priority, fmt, ap);     \
		va_end(ap);                                       \
	}

LOG_AT(SDL_LogDebug, SDL_LOG_PRIORITY_DEBUG)
LOG_AT(SDL_LogInfo, SDL_LOG_PRIORITY_INFO)
LOG_AT(SDL_LogWarn, SDL_LOG_PRIORITY_WARN)
LOG_AT(SDL_LogError, SDL_LOG_PRIORITY_ERROR)

int SDL_ShowSimpleMessageBox(Uint32 flags, const char *title,
							 const char *message, SDL_Window *window)
{
	(void)flags;
	(void)window;
	smsdl_message(title, message);
	return 0;
}

/* --------------------------------------------------------------- keyboard */

SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode scancode)
{
	return (SDL_Keycode)smsdl_keycode(scancode);
}

const char *SDL_GetKeyName(SDL_Keycode key)
{
	return smsdl_key_name((uint32_t)key);
}

const char *SDL_GetScancodeName(SDL_Scancode scancode)
{
	return smsdl_scancode_name(scancode);
}

SDL_Scancode SDL_GetScancodeFromName(const char *name)
{
	return smsdl_scancode_from_name(name);
}

SDL_Keymod SDL_GetModState(void)
{
	return (SDL_Keymod)smsdl_mod_state();
}

void SDL_SetModState(SDL_Keymod modstate)
{
	smsdl_set_mod_state((uint16_t)modstate);
}

const Uint8 *SDL_GetKeyboardState(int *numkeys)
{
	if (numkeys)
		*numkeys = SDL_NUM_SCANCODES;
	return smsdl_keyboard_state();
}

void SDL_StartTextInput(void)
{
	smsdl_text_input(1);
}

void SDL_StopTextInput(void)
{
	smsdl_text_input(0);
}

SDL_bool SDL_IsTextInputActive(void)
{
	return smsdl_text_input_active() ? SDL_TRUE : SDL_FALSE;
}

/* ------------------------------------------------------------------ mouse */

void SM_SDLMouseArea(int w, int h, int counts)
{
	smsdl_mouse_area(w, h, counts);
}

int SDL_ShowCursor(int toggle)
{
	(void)toggle;
	return SDL_DISABLE;
}

int SDL_SetRelativeMouseMode(SDL_bool enabled)
{
	smsdl_mouse_relative_mode(enabled);
	return 0;
}

SDL_bool SDL_GetRelativeMouseMode(void)
{
	return smsdl_mouse_relative_mode_on() ? SDL_TRUE : SDL_FALSE;
}

Uint32 SDL_GetMouseState(int *x, int *y)
{
	return smsdl_mouse_state(x, y);
}

Uint32 SDL_GetRelativeMouseState(int *x, int *y)
{
	return smsdl_mouse_relative(x, y);
}

void SDL_WarpMouseInWindow(SDL_Window *window, int x, int y)
{
	(void)window;
	smsdl_mouse_warp(x, y);
}

/* ----------------------------------------------------------------- events */

#define QUEUE 256

static SDL_Event queue[QUEUE];
static unsigned queue_head, queue_len;

int SDL_PushEvent(SDL_Event *event)
{
	if (queue_len == QUEUE)
	{
		smsdl_set_error("the event queue is full");
		return -1;
	}
	if (!event->common.timestamp)
		event->common.timestamp = SDL_GetTicks();
	queue[(queue_head + queue_len++) % QUEUE] = *event;
	return 1;
}

/* The core's, as SDL 2's */
void smsdl_front_emit(const struct smsdl_event *c)
{
	SDL_Event e;

	memset(&e, 0, sizeof(e));
	switch (c->type)
	{
	case SMSDL_KEY:
		e.type = c->down ? SDL_KEYDOWN : SDL_KEYUP;
		e.key.windowID = 1;
		e.key.state = c->down ? SDL_PRESSED : SDL_RELEASED;
		e.key.repeat = (Uint8)c->repeat;
		e.key.keysym.scancode = c->scancode;
		e.key.keysym.sym = (SDL_Keycode)c->keycode;
		e.key.keysym.mod = c->mod;
		break;
	case SMSDL_TEXT:
		e.type = SDL_TEXTINPUT;
		e.text.windowID = 1;
		memcpy(e.text.text, c->text, sizeof(c->text));
		break;
	case SMSDL_MOTION:
		e.type = SDL_MOUSEMOTION;
		e.motion.windowID = 1;
		e.motion.state = smsdl_mouse_state(NULL, NULL);
		e.motion.x = c->x;
		e.motion.y = c->y;
		e.motion.xrel = c->xrel;
		e.motion.yrel = c->yrel;
		break;
	case SMSDL_BUTTON:
		e.type = c->down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
		e.button.windowID = 1;
		e.button.button = (Uint8)c->button;
		e.button.state = c->down ? SDL_PRESSED : SDL_RELEASED;
		e.button.clicks = (Uint8)c->clicks;
		e.button.x = c->x;
		e.button.y = c->y;
		break;
	case SMSDL_WHEEL:
		e.type = SDL_MOUSEWHEEL;
		e.wheel.windowID = 1;
		e.wheel.y = c->wheel;
		e.wheel.preciseY = (float)c->wheel;
		smsdl_mouse_state(&e.wheel.mouseX, &e.wheel.mouseY);
		break;
	case SMSDL_PAD_AXIS:
		e.type = SDL_JOYAXISMOTION;
		e.jaxis.which = c->which;
		e.jaxis.axis = (Uint8)c->index;
		e.jaxis.value = (Sint16)c->value;
		break;
	case SMSDL_PAD_HAT:
		e.type = SDL_JOYHATMOTION;
		e.jhat.which = c->which;
		e.jhat.hat = (Uint8)c->index;
		e.jhat.value = (Uint8)c->value;
		break;
	case SMSDL_PAD_BUTTON:
		e.type = c->down ? SDL_JOYBUTTONDOWN : SDL_JOYBUTTONUP;
		e.jbutton.which = c->which;
		e.jbutton.button = (Uint8)c->index;
		e.jbutton.state = c->down ? SDL_PRESSED : SDL_RELEASED;
		break;
	case SMSDL_CONTROLLER_AXIS:
		e.type = SDL_CONTROLLERAXISMOTION;
		e.caxis.which = c->which;
		e.caxis.axis = (Uint8)c->index;
		e.caxis.value = (Sint16)c->value;
		break;
	case SMSDL_CONTROLLER_BUTTON:
		e.type = c->down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
		e.cbutton.which = c->which;
		e.cbutton.button = (Uint8)c->index;
		e.cbutton.state = c->down ? SDL_PRESSED : SDL_RELEASED;
		break;
	default:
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
		e.type = SDL_WINDOWEVENT;
		e.window.windowID = 1;
		e.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
		SDL_PushEvent(&e);
	}
	smsdl_poll();
}

int SDL_PollEvent(SDL_Event *event)
{
	if (queue_len == 0)
		SDL_PumpEvents();
	if (queue_len == 0)
		return 0;
	if (event)
	{
		*event = queue[queue_head];
		queue_head = (queue_head + 1) % QUEUE;
		queue_len--;
	}
	return 1;
}

int SDL_WaitEventTimeout(SDL_Event *event, int timeout)
{
	uint64_t until = smsdl_ticks_ms() + (uint64_t)(timeout < 0 ? 0 : timeout);

	for (;;)
	{
		int64_t left;

		if (SDL_PollEvent(event))
			return 1;
		left = (int64_t)(until - smsdl_ticks_ms());
		if (timeout >= 0 && left <= 0)
			return 0;
		smsdl_wait(timeout < 0 ? -1 : (int)left);
	}
}

int SDL_WaitEvent(SDL_Event *event)
{
	return SDL_WaitEventTimeout(event, -1);
}

void SDL_FlushEvents(Uint32 minType, Uint32 maxType)
{
	unsigned kept = 0, i;

	SDL_PumpEvents();
	for (i = 0; i < queue_len; i++)
	{
		SDL_Event *e = &queue[(queue_head + i) % QUEUE];

		if (e->type >= minType && e->type <= maxType)
			continue;
		queue[(queue_head + kept++) % QUEUE] = *e;
	}
	queue_len = kept;
}

void SDL_FlushEvent(Uint32 type)
{
	SDL_FlushEvents(type, type);
}

/* -------------------------------------------------------------- joysticks */

/* An SDL_Joystick is an SM_Pad */

int SDL_NumJoysticks(void)
{
	return smsdl_pad_count();
}

const char *SDL_JoystickNameForIndex(int device_index)
{
	return smsdl_pad_name(device_index);
}

SDL_Joystick *SDL_JoystickOpen(int device_index)
{
	return (SDL_Joystick *)smsdl_pad_open(device_index);
}

void SDL_JoystickClose(SDL_Joystick *joystick)
{
	smsdl_pad_close((SM_Pad *)joystick);
}

const char *SDL_JoystickName(SDL_Joystick *joystick)
{
	return SM_PadName((SM_Pad *)joystick);
}

SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick *joystick)
{
	return smsdl_pad_index((SM_Pad *)joystick);
}

SDL_bool SDL_JoystickGetAttached(SDL_Joystick *joystick)
{
	return joystick ? SDL_TRUE : SDL_FALSE;
}

int SDL_JoystickNumAxes(SDL_Joystick *joystick)
{
	return SM_PadNumAxes((SM_Pad *)joystick);
}

int SDL_JoystickNumBalls(SDL_Joystick *joystick)
{
	(void)joystick;
	return 0;
}

int SDL_JoystickNumButtons(SDL_Joystick *joystick)
{
	return SM_PadNumButtons((SM_Pad *)joystick);
}

int SDL_JoystickNumHats(SDL_Joystick *joystick)
{
	return SM_PadNumHats((SM_Pad *)joystick);
}

Sint16 SDL_JoystickGetAxis(SDL_Joystick *joystick, int axis)
{
	return (Sint16)SM_PadAxis((SM_Pad *)joystick, axis);
}

Uint8 SDL_JoystickGetButton(SDL_Joystick *joystick, int button)
{
	return (Uint8)SM_PadButton((SM_Pad *)joystick, button);
}

/* SM_HAT_'s directions are SDL's */
Uint8 SDL_JoystickGetHat(SDL_Joystick *joystick, int hat)
{
	return (Uint8)SM_PadHat((SM_Pad *)joystick, hat);
}

void SDL_JoystickUpdate(void)
{
	smsdl_pad_update();
}

int SDL_JoystickEventState(int state)
{
	if (state == SDL_QUERY)
		return smsdl_pad_events_on() ? SDL_ENABLE : SDL_IGNORE;
	smsdl_pad_events(state == SDL_ENABLE);
	return state == SDL_ENABLE ? SDL_ENABLE : SDL_IGNORE;
}

int SDL_JoystickRumble(SDL_Joystick *joystick, Uint16 low_frequency_rumble,
					   Uint16 high_frequency_rumble, Uint32 duration_ms)
{
	(void)joystick;
	(void)low_frequency_rumble;
	(void)high_frequency_rumble;
	(void)duration_ms;
	smsdl_set_error("no rumble");
	return -1;
}

/* ------------------------------------------------------- game controllers */

/* An SDL_GameController is an SM_Pad, its joystick too (core.c) */

SDL_bool SDL_IsGameController(int joystick_index)
{
	return smsdl_controller_is(joystick_index) ? SDL_TRUE : SDL_FALSE;
}

const char *SDL_GameControllerNameForIndex(int joystick_index)
{
	return smsdl_controller_is(joystick_index)
			   ? smsdl_pad_name(joystick_index)
			   : NULL;
}

SDL_GameController *SDL_GameControllerOpen(int joystick_index)
{
	return (SDL_GameController *)smsdl_controller_open(joystick_index);
}

void SDL_GameControllerClose(SDL_GameController *gamecontroller)
{
	smsdl_controller_close((SM_Pad *)gamecontroller);
}

const char *SDL_GameControllerName(SDL_GameController *gamecontroller)
{
	return gamecontroller ? SM_PadName((SM_Pad *)gamecontroller) : NULL;
}

SDL_bool SDL_GameControllerGetAttached(SDL_GameController *gamecontroller)
{
	return gamecontroller ? SDL_TRUE : SDL_FALSE;
}

SDL_Joystick *SDL_GameControllerGetJoystick(SDL_GameController *gamecontroller)
{
	return (SDL_Joystick *)gamecontroller;
}

int SDL_GameControllerAddMappingsFromFile(const char *file)
{
	(void)file;
	return 0;
}

int SDL_GameControllerAddMapping(const char *mappingString)
{
	(void)mappingString;
	return 0;
}

/* SDL's names for the controller's buttons and axes, in SDL's order */
static const char *const mapping_buttons[] = {
	"a", "b", "x", "y", "back", "guide", "start", "leftstick", "rightstick",
	"leftshoulder", "rightshoulder", "dpup", "dpdown", "dpleft", "dpright"
};
static const char *const mapping_axes[] = { "leftx",  "lefty",
											"rightx", "righty",
											"lefttrigger", "righttrigger" };

/* Linux's codes for them, as core.c maps them */
static const int mapping_button_codes[] = {
	BTN_SOUTH,	 BTN_EAST,	BTN_WEST,	BTN_NORTH,	   BTN_SELECT,
	BTN_MODE,	 BTN_START, BTN_THUMBL, BTN_THUMBR,	   BTN_TL,
	BTN_TR,		 BTN_DPAD_UP, BTN_DPAD_DOWN, BTN_DPAD_LEFT, BTN_DPAD_RIGHT
};
static const int mapping_axis_codes[] = { ABS_X, ABS_Y,	 ABS_RX,
										  ABS_RY, ABS_Z, ABS_RZ };
static const int mapping_trigger_codes[] = { BTN_TL2, BTN_TR2 };
static const int mapping_hat_dirs[] = { SDL_HAT_UP, SDL_HAT_DOWN, SDL_HAT_LEFT,
										SDL_HAT_RIGHT };

static int mapping_button(SM_Pad *pad, int code)
{
	int k;

	for (k = 0; k < SM_PadNumButtons(pad); k++)
	{
		if (SM_PadButtonCode(pad, k) == code)
			return k;
	}
	return -1;
}

char *SDL_GameControllerMapping(SDL_GameController *gamecontroller)
{
	SM_Pad *pad = (SM_Pad *)gamecontroller;
	char *map;
	size_t size = 1024, len;
	int i, k;

	if (!pad || !(map = malloc(size)))
		return NULL;
	len = (size_t)snprintf(map, size, "00000000000000000000000000000000,%s,",
						   SM_PadName(pad));
	for (i = 0; i < (int)(sizeof(mapping_buttons) / sizeof(*mapping_buttons));
		 i++)
	{
		if ((k = mapping_button(pad, mapping_button_codes[i])) >= 0)
			len += (size_t)snprintf(map + len, len < size ? size - len : 0,
									"%s:b%d,", mapping_buttons[i], k);
		else if (i >= SDL_CONTROLLER_BUTTON_DPAD_UP && SM_PadNumHats(pad) > 0)
			len += (size_t)snprintf(
				map + len, len < size ? size - len : 0, "%s:h0.%d,",
				mapping_buttons[i],
				mapping_hat_dirs[i - SDL_CONTROLLER_BUTTON_DPAD_UP]);
	}
	for (i = 0; i < (int)(sizeof(mapping_axes) / sizeof(*mapping_axes)); i++)
	{
		for (k = 0; k < SM_PadNumAxes(pad); k++)
		{
			if (SM_PadAxisCode(pad, k) == mapping_axis_codes[i])
				break;
		}
		if (k < SM_PadNumAxes(pad))
			len += (size_t)snprintf(map + len, len < size ? size - len : 0,
									"%s:a%d,", mapping_axes[i], k);
		else if (i >= SDL_CONTROLLER_AXIS_TRIGGERLEFT &&
				 (k = mapping_button(
					  pad, mapping_trigger_codes
							   [i - SDL_CONTROLLER_AXIS_TRIGGERLEFT])) >= 0)
			len += (size_t)snprintf(map + len, len < size ? size - len : 0,
									"%s:b%d,", mapping_axes[i], k);
	}
	if (len >= size)
		map[size - 1] = '\0';
	return map;
}

int SDL_GameControllerEventState(int state)
{
	if (state == SDL_QUERY)
		return smsdl_controller_events_on() ? SDL_ENABLE : SDL_IGNORE;
	smsdl_controller_events(state == SDL_ENABLE);
	return state == SDL_ENABLE ? SDL_ENABLE : SDL_IGNORE;
}

void SDL_GameControllerUpdate(void)
{
	smsdl_pad_update();
}

Sint16 SDL_GameControllerGetAxis(SDL_GameController *gamecontroller,
								 SDL_GameControllerAxis axis)
{
	return (Sint16)smsdl_controller_axis((SM_Pad *)gamecontroller, axis);
}

Uint8 SDL_GameControllerGetButton(SDL_GameController *gamecontroller,
								  SDL_GameControllerButton button)
{
	return (Uint8)smsdl_controller_button((SM_Pad *)gamecontroller, button);
}

int SDL_GameControllerRumble(SDL_GameController *gamecontroller,
							 Uint16 low_frequency_rumble,
							 Uint16 high_frequency_rumble,
							 Uint32 duration_ms)
{
	(void)gamecontroller;
	(void)low_frequency_rumble;
	(void)high_frequency_rumble;
	(void)duration_ms;
	smsdl_set_error("no rumble");
	return -1;
}

/* ------------------------------------------------------------------ audio */

/* A game that lets the samples change gets short periods: this many frames
   at 24000 Hz and over, and as long in time below it */
#define SHORT_PERIOD 128
/* Periods enough for about 21 ms: this many frames at 48000 Hz */
#define PCM_FRAMES 1024

static int audio_open;
static SDL_AudioSpec audio_spec;
static Sint16 *audio_mono;

/* The game's samples; mono ones as stereo */
static void audio_fill(void *user, int16_t *stereo, int frames)
{
	int i;

	(void)user;
	if (audio_spec.channels == 2)
	{
		audio_spec.callback(audio_spec.userdata, (Uint8 *)stereo,
							frames * 2 * (int)sizeof(Sint16));
		return;
	}
	if (frames > audio_spec.samples)
		frames = audio_spec.samples;
	audio_spec.callback(audio_spec.userdata, (Uint8 *)audio_mono,
						frames * (int)sizeof(Sint16));
	for (i = 0; i < frames; i++)
		stereo[i * 2] = stereo[i * 2 + 1] = audio_mono[i];
}

SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture,
									  const SDL_AudioSpec *desired,
									  SDL_AudioSpec *obtained,
									  int allowed_changes)
{
	int rate, period, frames, periods;

	(void)device;
	if (iscapture)
	{
		smsdl_set_error("no recording");
		return 0;
	}
	if (audio_open)
	{
		smsdl_set_error("the one output is open");
		return 0;
	}
	if (!desired->callback)
	{
		smsdl_set_error("no callback: SDL_QueueAudio isn't here");
		return 0;
	}
	if (desired->format != AUDIO_S16SYS &&
		!(allowed_changes & SDL_AUDIO_ALLOW_FORMAT_CHANGE))
	{
		smsdl_set_error("only 16-bit signed samples");
		return 0;
	}
	if (desired->channels != 1 && desired->channels != 2 &&
		!(allowed_changes & SDL_AUDIO_ALLOW_CHANNELS_CHANGE))
	{
		smsdl_set_error("only mono or stereo");
		return 0;
	}

	/* The sound card's nearest rate; a game that can't have another gets
	   its own, which ALSA resamples if the card doesn't play it */
	rate = desired->freq;
	if (allowed_changes & SDL_AUDIO_ALLOW_FREQUENCY_CHANGE)
		rate = SM_AudioRate(rate);

	audio_spec = *desired;
	audio_spec.freq = rate;
	audio_spec.format = AUDIO_S16SYS;
	if (audio_spec.channels != 1)
		audio_spec.channels = 2;
	period = (allowed_changes & SDL_AUDIO_ALLOW_SAMPLES_CHANGE) ||
					 desired->samples == 0
				 ? SHORT_PERIOD >> (rate <= 24000) >> (rate <= 12000)
				 : desired->samples;
	frames = (int)((long long)PCM_FRAMES * rate / 48000);
	periods = frames / period < 2 ? 2 : frames / period;
	audio_spec.samples = (Uint16)period;
	audio_spec.silence = 0;
	audio_spec.size = (Uint32)period * audio_spec.channels * sizeof(Sint16);
	if (obtained)
		*obtained = audio_spec;

	free(audio_mono);
	audio_mono = calloc((size_t)period, sizeof(*audio_mono));
	if (!audio_mono)
	{
		smsdl_set_error("out of memory");
		return 0;
	}
	/* Paused until the game starts it, as SDL's */
	SM_AudioPause(1);
	if (SM_AudioOpen(rate, 2, period, periods, audio_fill, NULL) != 0)
	{
		smsdl_set_error("no sound");
		return 0;
	}
	audio_open = 1;
	return 1;
}

void SDL_CloseAudioDevice(SDL_AudioDeviceID dev)
{
	(void)dev;
	if (!audio_open)
		return;
	SM_AudioClose();
	audio_open = 0;
}

void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on)
{
	(void)dev;
	SM_AudioPause(pause_on);
}

void SDL_LockAudioDevice(SDL_AudioDeviceID dev)
{
	(void)dev;
	SM_AudioLock();
}

void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev)
{
	(void)dev;
	SM_AudioUnlock();
}

int SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained)
{
	return SDL_OpenAudioDevice(NULL, 0, desired, obtained,
							   obtained ? SDL_AUDIO_ALLOW_ANY_CHANGE : 0)
			   ? 0
			   : -1;
}

void SDL_CloseAudio(void)
{
	SDL_CloseAudioDevice(1);
}

void SDL_PauseAudio(int pause_on)
{
	SDL_PauseAudioDevice(1, pause_on);
}

void SDL_LockAudio(void)
{
	SDL_LockAudioDevice(1);
}

void SDL_UnlockAudio(void)
{
	SDL_UnlockAudioDevice(1);
}

int SDL_BuildAudioCVT(SDL_AudioCVT *cvt, SDL_AudioFormat src_format,
					  Uint8 src_channels, int src_rate,
					  SDL_AudioFormat dst_format, Uint8 dst_channels,
					  int dst_rate)
{
	memset(cvt, 0, sizeof(*cvt));
	if ((src_format != AUDIO_S8 && src_format != AUDIO_S16SYS) ||
		dst_format != AUDIO_S16SYS || src_channels < 1 || src_channels > 2 ||
		dst_channels < 1 || dst_channels > 2 || src_rate <= 0 || dst_rate <= 0)
	{
		smsdl_set_error("only 8- or 16-bit, mono or stereo, to 16 bits");
		return -1;
	}
	cvt->src_format = src_format;
	cvt->dst_format = dst_format;
	cvt->src_channels = src_channels;
	cvt->dst_channels = dst_channels;
	cvt->src_rate = src_rate;
	cvt->dst_rate = dst_rate;
	cvt->rate_incr = (double)dst_rate / src_rate;
	cvt->len_ratio = (double)dst_rate / src_rate * dst_channels /
					 src_channels * 2 / (src_format == AUDIO_S8 ? 1 : 2);
	cvt->len_mult = (int)ceil(cvt->len_ratio) + 2;
	cvt->needed = src_format != dst_format || src_channels != dst_channels ||
				  src_rate != dst_rate;
	return cvt->needed;
}

int SDL_ConvertAudio(SDL_AudioCVT *cvt)
{
	int in_bytes = cvt->src_format == AUDIO_S8 ? 1 : 2;
	long in_frames, out_frames, i;
	Uint8 *src;
	Sint16 *dst = (Sint16 *)cvt->buf;
	int c;

	if (!cvt->buf || cvt->len < 0)
	{
		smsdl_set_error("nothing to convert");
		return -1;
	}
	if (!cvt->needed)
	{
		cvt->len_cvt = cvt->len;
		return 0;
	}
	in_frames = cvt->len / (in_bytes * cvt->src_channels);
	out_frames = (long)((long long)in_frames * cvt->dst_rate / cvt->src_rate);
	/* The source, moved past where the result goes */
	src = cvt->buf + (size_t)out_frames * cvt->dst_channels * 2;
	memmove(src, cvt->buf, (size_t)cvt->len);

	for (i = 0; i < out_frames; i++)
	{
		long long pos = (long long)i * cvt->src_rate; /* in dst_rate units */
		long k = (long)(pos / cvt->dst_rate);
		long frac = (long)(pos % cvt->dst_rate);
		long k1 = k + 1 < in_frames ? k + 1 : k;
		int v[2];

		for (c = 0; c < cvt->src_channels; c++)
		{
			int a, b;

			if (in_bytes == 1)
			{
				a = (Sint8)src[k * cvt->src_channels + c] * 256;
				b = (Sint8)src[k1 * cvt->src_channels + c] * 256;
			}
			else
			{
				a = ((Sint16 *)src)[k * cvt->src_channels + c];
				b = ((Sint16 *)src)[k1 * cvt->src_channels + c];
			}
			v[c] = (int)(((long long)a * (cvt->dst_rate - frac) +
						  (long long)b * frac) /
						 cvt->dst_rate);
		}
		if (cvt->src_channels == 1)
			v[1] = v[0];
		if (cvt->dst_channels == 1)
			dst[i] = (Sint16)(cvt->src_channels == 2 ? (v[0] + v[1]) / 2 : v[0]);
		else
		{
			dst[i * 2] = (Sint16)v[0];
			dst[i * 2 + 1] = (Sint16)v[1];
		}
	}
	cvt->len_cvt = (int)(out_frames * cvt->dst_channels * 2);
	return 0;
}

void SDL_MixAudioFormat(Uint8 *dst, const Uint8 *src, SDL_AudioFormat format,
						Uint32 len, int volume)
{
	Uint32 i;

	if (volume <= 0)
		return;
	if (volume > SDL_MIX_MAXVOLUME)
		volume = SDL_MIX_MAXVOLUME;
	switch (format)
	{
	case AUDIO_S8:
		for (i = 0; i < len; i++)
		{
			int v = (Sint8)dst[i] + (Sint8)src[i] * volume / SDL_MIX_MAXVOLUME;

			dst[i] = (Uint8)(Sint8)(v > 127 ? 127 : v < -128 ? -128 : v);
		}
		break;
	case AUDIO_S16SYS:
		for (i = 0; i + 1 < len; i += 2)
		{
			Sint16 a, b;
			int v;

			memcpy(&a, dst + i, 2);
			memcpy(&b, src + i, 2);
			v = a + b * volume / SDL_MIX_MAXVOLUME;
			a = (Sint16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
			memcpy(dst + i, &a, 2);
		}
		break;
	default:
		smsdl_set_error("can't mix audio format 0x%x", format);
		break;
	}
}
