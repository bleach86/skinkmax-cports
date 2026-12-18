/*
 * NXEngine-evo on Skink Max: SDL 2's calls the game makes (SDL.h), but
 * for its pictures (video.c) and sound channels (mixer.c), on
 * libskinkmax. OpenTyrian's Skink Max layer
 * (skinkmax-cports user/opentyrian), with pads as SDL's events:
 *
 *   keys      : the console's keyboard, raw, as SDL's key events
 *   joysticks : libskinkmax's pads; axes, hats and buttons numbered
 *               as SDL's Linux driver numbers them, their changes as
 *               SDL's joystick events
 *   sound     : mixer.c's mixing, through libskinkmax's sound
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#define _GNU_SOURCE

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/stat.h>
#include <linux/input.h>

#include <libskinkmax.h>

#include "SDL.h"
#include "skinkmax.h"

/* sdl_tables.c: SDL's own */
extern const char *const SM_scancode_names[SDL_NUM_SCANCODES];
extern const SDL_Scancode SM_linux_scancodes[];
extern const int SM_linux_scancodes_count;

/* ----------------------------------------------------------------- basics */

static char error[256];

void SM_SetError(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(error, sizeof(error), fmt, ap);
	va_end(ap);
}

const char *SDL_GetError(void)
{
	return error;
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

char *SDL_GetBasePath(void)
{
	char path[PATH_MAX];
	ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - 1);
	char *slash;

	if (n <= 0)
		return NULL;
	path[n] = '\0';
	slash = strrchr(path, '/');
	if (!slash)
		return NULL;
	slash[1] = '\0';
	return strdup(path);
}

/* SDL's, on Unix: $XDG_DATA_HOME, or ~/.local/share, then org/app/,
 * each folder made if it isn't there */
char *SDL_GetPrefPath(const char *org, const char *app)
{
	const char *base = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
	char path[PATH_MAX], *p;
	int n;

	if (!app)
	{
		SM_SetError("no app name");
		return NULL;
	}
	if (base && *base)
		n = snprintf(path, sizeof(path), "%s/%s%s%s/", base, org ? org : "",
					 org ? "/" : "", app);
	else if (home && *home)
		n = snprintf(path, sizeof(path), "%s/.local/share/%s%s%s/", home,
					 org ? org : "", org ? "/" : "", app);
	else
	{
		SM_SetError("neither $XDG_DATA_HOME nor $HOME is set");
		return NULL;
	}
	if (n < 0 || n >= (int)sizeof(path))
	{
		SM_SetError("the path's too long");
		return NULL;
	}
	for (p = path + 1; *p; p++)
	{
		if (*p != '/')
			continue;
		*p = '\0';
		if (mkdir(path, 0700) < 0 && errno != EEXIST)
		{
			SM_SetError("%s: %s", path, strerror(errno));
			return NULL;
		}
		*p = '/';
	}
	return strdup(path);
}

void SDL_LogSetAllPriority(SDL_LogPriority priority)
{
	(void)priority;
}

int SDL_ShowSimpleMessageBox(Uint32 flags, const char *title,
							 const char *message, SDL_Window *window)
{
	(void)flags;
	(void)window;
	fprintf(stderr, "cavestory: %s: %s\n", title, message);
	return 0;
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

/* What the keys from A to / type on a US keyboard, unshifted, from
 * SDL_SCANCODE_A (4) on */
static const char us_plain[] = "abcdefghijklmnopqrstuvwxyz1234567890\r\033\b\t "
							   "-=[]\\#;'`,./";

/* SDL's default keymap: the character a key types unshifted, otherwise
 * its scancode, marked */
static SDL_Keycode keycode_of(SDL_Scancode sc)
{
	if (sc >= SDL_SCANCODE_A && sc < SDL_SCANCODE_A + (int)sizeof(us_plain) - 1)
		return (unsigned char)us_plain[sc - SDL_SCANCODE_A];
	if (sc == SDL_SCANCODE_DELETE)
		return 0x7f;
	return SDL_SCANCODE_TO_KEYCODE(sc);
}

/* SDL's names: a key that types a character, by that character as a
 * capital; the rest by their scancode's */
const char *SDL_GetKeyName(SDL_Keycode key)
{
	static char name[8];

	if (key & SDLK_SCANCODE_MASK)
	{
		int sc = key & ~SDLK_SCANCODE_MASK;
		const char *n;

		if (sc < 0 || sc >= SDL_NUM_SCANCODES)
			return "";
		n = SM_scancode_names[sc];
		return n ? n : "";
	}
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
		name[0] = (char)toupper(key);
		name[1] = '\0';
		return name;
	}
	return "";
}

static void key_event(int code, int pressed)
{
	SDL_Event e;
	SDL_Scancode sc;

	if (code < 0 || code >= SM_linux_scancodes_count)
		return;
	sc = SM_linux_scancodes[code];
	if (sc == SDL_SCANCODE_UNKNOWN)
		return;
	if (!pressed && !key_down[sc])
		return;

	memset(&e, 0, sizeof(e));
	e.type = pressed ? SDL_KEYDOWN : SDL_KEYUP;
	e.key.state = pressed ? SDL_PRESSED : SDL_RELEASED;
	/* The console sends a held key's repeats as more presses */
	e.key.repeat = pressed && key_down[sc];
	key_down[sc] = (Uint8)pressed;
	e.key.keysym.scancode = sc;
	e.key.keysym.sym = keycode_of(sc);
	push_event(&e);
}

/* -------------------------------------------------------------- joysticks */

/* libskinkmax's pads: an SDL_Joystick is an SM_Pad */

static SM_Pad *joystick_open[4];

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

SDL_Joystick *SDL_JoystickOpen(int device_index)
{
	SM_Pad *pad;

	if (device_index < 0 || device_index >= 4)
	{
		SM_SetError("no joystick %d", device_index);
		return NULL;
	}
	pad = SM_PadOpen(device_index);
	if (!pad)
	{
		SM_SetError("no joystick %d", device_index);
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
	for (i = 0; i < 4; i++)
	{
		if (joystick_open[i] == (SM_Pad *)joystick)
			joystick_open[i] = NULL;
	}
	SM_PadClose((SM_Pad *)joystick);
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

Sint16 SDL_JoystickGetAxis(SDL_Joystick *joystick, int axis)
{
	return (Sint16)SM_PadAxis((SM_Pad *)joystick, axis);
}

int SDL_JoystickRumble(SDL_Joystick *joystick, Uint16 low_frequency_rumble,
					   Uint16 high_frequency_rumble, Uint32 duration_ms)
{
	(void)joystick;
	(void)low_frequency_rumble;
	(void)high_frequency_rumble;
	(void)duration_ms;
	SM_SetError("no rumble");
	return -1;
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

int SDL_PollEvent(SDL_Event *event)
{
	int i;

	if (queue_len == 0)
	{
		SM_PollKeyboard(key_event);
		for (i = 0; i < 4; i++)
		{
			if (joystick_open[i])
				SM_PadPoll(joystick_open[i], joystick_event,
						   (void *)(intptr_t)i);
		}
	}
	if (queue_len == 0)
		return 0;
	if (event)
		*event = queue[queue_head];
	queue_head = (queue_head + 1) % (sizeof(queue) / sizeof(queue[0]));
	queue_len--;
	return 1;
}

/* ------------------------------------------------------------------ audio */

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
		SM_SetError("only 8- or 16-bit, mono or stereo, to 16 bits");
		return -1;
	}
	cvt->needed = 1;
	cvt->src_format = src_format;
	cvt->dst_format = dst_format;
	cvt->src_channels = src_channels;
	cvt->dst_channels = dst_channels;
	cvt->src_rate = src_rate;
	cvt->dst_rate = dst_rate;
	/* buf holds the result, and the source moved past it */
	cvt->len_ratio = (double)dst_rate / src_rate * dst_channels / src_channels *
					 2 / (src_format == AUDIO_S8 ? 1 : 2);
	cvt->len_mult = (int)ceil(cvt->len_ratio) + 2;
	return 1;
}

/* Between the source's samples linearly, each channel; mono to stereo by
 * both, stereo to mono by their mean */
int SDL_ConvertAudio(SDL_AudioCVT *cvt)
{
	int in_bytes = cvt->src_format == AUDIO_S8 ? 1 : 2;
	long in_frames, out_frames, i;
	Uint8 *src;
	Sint16 *dst = (Sint16 *)cvt->buf;
	int c;

	if (!cvt->buf || cvt->len < 0)
	{
		SM_SetError("nothing to convert");
		return -1;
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
			v[c] = (int)(((long long)a * (cvt->dst_rate - frac) + (long long)b * frac) /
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
