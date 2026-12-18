/*
 * OpenTyrian on Skink Max: SDL 2's calls the game makes (SDL.h), on
 * libskinkmax:
 *
 *   keys      : the console's keyboard, raw, as SDL's key events, with
 *               text from a US layout while the game asks for text
 *   mouse     : the first mouse's movement as a pointer on the 320x200
 *               screen, and its three buttons
 *   joysticks : libskinkmax's pads; axes, hats and buttons numbered
 *               as SDL's Linux driver numbers them
 *   sound     : the game's callback on a thread of its own, its mono
 *               samples to ALSA's default device at 48 kHz, as stereo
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

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <strings.h>
#include <unistd.h>
#include <linux/input.h>

#include "SDL.h"
#include <libskinkmax.h>

/* sdl_tables.c: SDL's own */
extern const char *const SM_scancode_names[SDL_NUM_SCANCODES];
extern const SDL_Scancode SM_linux_scancodes[];
extern const int SM_linux_scancodes_count;

/* ----------------------------------------------------------------- basics */

static char error[256];

static void set_error(const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(1);
static void set_error(const char *fmt, ...)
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

SDL_bool SDL_SetHint(const char *name, const char *value)
{
	(void)name;
	(void)value;
	return SDL_TRUE;
}

/* ---------------------------------------------------------------- logging */

static SDL_LogPriority log_priority = SDL_LOG_PRIORITY_INFO;

void SDL_LogSetPriority(int category, SDL_LogPriority priority)
{
	(void)category;
	log_priority = priority;
}

void SDL_LogMessageV(int category, SDL_LogPriority priority, const char *fmt,
					 va_list ap)
{
	static const char *const prefix[] = {
		"", "VERBOSE: ", "DEBUG: ", "INFO: ", "WARN: ", "ERROR: ", "CRITICAL: ",
	};

	(void)category;
	if (priority < log_priority)
		return;
	fputs(prefix[priority], stderr);
	vfprintf(stderr, fmt, ap);
	fputc('\n', stderr);
}

#define LOG_AT(priority)                                                       \
	do                                                                         \
	{                                                                          \
		va_list ap;                                                            \
		va_start(ap, fmt);                                                     \
		SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, priority, fmt, ap);      \
		va_end(ap);                                                            \
	} while (0)

void SDL_Log(const char *fmt, ...)
{
	LOG_AT(SDL_LOG_PRIORITY_INFO);
}

void SDL_LogDebug(int category, const char *fmt, ...)
{
	(void)category;
	LOG_AT(SDL_LOG_PRIORITY_DEBUG);
}

void SDL_LogWarn(int category, const char *fmt, ...)
{
	(void)category;
	LOG_AT(SDL_LOG_PRIORITY_WARN);
}

void SDL_LogError(int category, const char *fmt, ...)
{
	(void)category;
	LOG_AT(SDL_LOG_PRIORITY_ERROR);
}

int SDL_ShowSimpleMessageBox(Uint32 flags, const char *title,
							 const char *message, SDL_Window *window)
{
	(void)flags;
	(void)title;
	(void)message;
	(void)window;
	return 0;
}

/* ---------------------------------------------------------------- surfaces */

static SDL_PixelFormat format_8bit = { 0, 8, 1 };

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height,
								  int depth, Uint32 Rmask, Uint32 Gmask,
								  Uint32 Bmask, Uint32 Amask)
{
	SDL_Surface *s;

	(void)flags;
	(void)Rmask;
	(void)Gmask;
	(void)Bmask;
	(void)Amask;
	if (depth != 8 || width <= 0 || height <= 0)
	{
		set_error("only 8-bit surfaces");
		return NULL;
	}
	s = calloc(1, sizeof(*s));
	if (!s)
		return NULL;
	s->format = &format_8bit;
	s->w = width;
	s->h = height;
	s->pitch = width;
	s->pixels = calloc((size_t)width, (size_t)height);
	if (!s->pixels)
	{
		free(s);
		return NULL;
	}
	return s;
}

void SDL_FreeSurface(SDL_Surface *surface)
{
	if (!surface)
		return;
	free(surface->pixels);
	free(surface);
}

/* The part of r inside the w x h surface; false if none */
static int clip(SDL_Rect *r, int w, int h)
{
	if (r->x < 0)
	{
		r->w += r->x;
		r->x = 0;
	}
	if (r->y < 0)
	{
		r->h += r->y;
		r->y = 0;
	}
	if (r->x + r->w > w)
		r->w = w - r->x;
	if (r->y + r->h > h)
		r->h = h - r->y;
	return r->w > 0 && r->h > 0;
}

int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
	SDL_Rect r = rect ? *rect : (SDL_Rect){ 0, 0, dst->w, dst->h };
	Uint8 *p;
	int y;

	if (!clip(&r, dst->w, dst->h))
		return 0;
	p = (Uint8 *)dst->pixels + (size_t)r.y * dst->pitch + r.x;
	for (y = 0; y < r.h; y++, p += dst->pitch)
		memset(p, (int)(color & 0xff), (size_t)r.w);
	return 0;
}

int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					SDL_Surface *dst, SDL_Rect *dstrect)
{
	SDL_Rect s = srcrect ? *srcrect : (SDL_Rect){ 0, 0, src->w, src->h };
	SDL_Rect d = { dstrect ? dstrect->x : 0, dstrect ? dstrect->y : 0, 0, 0 };
	const Uint8 *from;
	Uint8 *to;
	int y;

	if (!clip(&s, src->w, src->h))
		return 0;
	d.w = s.w;
	d.h = s.h;
	/* What clipping the destination cuts off, cut off the source too */
	if (d.x < 0)
		s.x -= d.x;
	if (d.y < 0)
		s.y -= d.y;
	if (!clip(&d, dst->w, dst->h))
		return 0;
	from = (const Uint8 *)src->pixels + (size_t)s.y * src->pitch + s.x;
	to = (Uint8 *)dst->pixels + (size_t)d.y * dst->pitch + d.x;
	for (y = 0; y < d.h; y++, from += src->pitch, to += dst->pitch)
		memmove(to, from, (size_t)d.w);
	if (dstrect)
		*dstrect = d;
	return 0;
}

Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b)
{
	(void)format;
	return (Uint32)r << 16 | (Uint32)g << 8 | b;
}

int SDL_GetNumVideoDisplays(void)
{
	return 1;
}

/* ----------------------------------------------------------------- events */

static SDL_Event queue[256];
static unsigned queue_head, queue_len;

int SDL_PushEvent(SDL_Event *event)
{
	if (queue_len == sizeof(queue) / sizeof(queue[0]))
		return 0;
	queue[(queue_head + queue_len++) % (sizeof(queue) / sizeof(queue[0]))] =
		*event;
	return 1;
}

/* ------------------------------------------------------------------- keys */

static Uint8 key_down[SDL_NUM_SCANCODES];
static Uint16 mod_state;
static int text_input;

void SDL_StartTextInput(void)
{
	text_input = 1;
}

void SDL_StopTextInput(void)
{
	text_input = 0;
}

const char *SDL_GetScancodeName(SDL_Scancode scancode)
{
	const char *name;

	if ((int)scancode < 0 || scancode >= SDL_NUM_SCANCODES)
		return "";
	name = SM_scancode_names[scancode];
	return name ? name : "";
}

SDL_Scancode SDL_GetScancodeFromName(const char *name)
{
	int i;

	if (!name || !*name)
		return SDL_SCANCODE_UNKNOWN;
	for (i = 0; i < SDL_NUM_SCANCODES; i++)
	{
		if (SM_scancode_names[i] && strcasecmp(name, SM_scancode_names[i]) == 0)
			return (SDL_Scancode)i;
	}
	return SDL_SCANCODE_UNKNOWN;
}

/* What the keys from A to / type on a US keyboard, unshifted and
 * shifted, from SDL_SCANCODE_A (4) on; 0 for none */
static const char us_plain[] = "abcdefghijklmnopqrstuvwxyz1234567890\r\033\b\t "
							   "-=[]\\#;'`,./";
static const char us_shift[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\r\033\b\t "
							   "_+{}|~:\"~<>?";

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

static void key_event(int code, int pressed)
{
	SDL_Event e;
	SDL_Scancode sc;

	if (code < 0 || code >= SM_linux_scancodes_count)
		return;
	sc = SM_linux_scancodes[code];
	if (sc == SDL_SCANCODE_UNKNOWN)
		return;

	memset(&e, 0, sizeof(e));
	e.type = pressed ? SDL_KEYDOWN : SDL_KEYUP;
	e.key.state = pressed ? SDL_PRESSED : SDL_RELEASED;
	/* The console sends a held key's repeats as more presses */
	e.key.repeat = pressed && key_down[sc];
	if (!pressed && !key_down[sc])
		return;
	key_down[sc] = (Uint8)pressed;
	if (pressed)
		mod_state |= mod_of(sc);
	else
		mod_state &= ~mod_of(sc);
	if (pressed && !e.key.repeat && sc == SDL_SCANCODE_CAPSLOCK)
		mod_state ^= KMOD_CAPS;
	e.key.keysym.scancode = sc;
	e.key.keysym.sym = keycode_of(sc);
	e.key.keysym.mod = mod_state;
	SDL_PushEvent(&e);

	/* Text, after its key, as SDL sends it: printing characters only */
	if (pressed && text_input && !(mod_state & (KMOD_CTRL | KMOD_ALT)) &&
		sc >= SDL_SCANCODE_A && sc < SDL_SCANCODE_A + (int)sizeof(us_plain) - 1)
	{
		int shift = (mod_state & KMOD_SHIFT) != 0;
		char ch;

		if (sc <= SDL_SCANCODE_Z && (mod_state & KMOD_CAPS))
			shift = !shift;
		ch = (shift ? us_shift : us_plain)[sc - SDL_SCANCODE_A];
		if ((unsigned char)ch >= ' ')
		{
			memset(&e, 0, sizeof(e));
			e.type = SDL_TEXTINPUT;
			e.text.text[0] = ch;
			SDL_PushEvent(&e);
		}
	}
}

/* ------------------------------------------------------------------ mouse */

#define SCREEN_W 320
#define SCREEN_H 200

/* The pointer, in half pixels: two of the mouse's counts a pixel each
 * way, as DOS's mouse driver's defaults (8 counts to 8 of its 640
 * columns, 16 to 8 of its 200 lines) give on a 320x200 screen */
#define MOUSE_SUB 2

static int mouse_opened;
static int mouse_x = SCREEN_W / 2 * MOUSE_SUB, mouse_y = SCREEN_H / 2 * MOUSE_SUB;
static unsigned mouse_held;

int SDL_ShowCursor(int toggle)
{
	(void)toggle;
	return SDL_DISABLE;
}

int SDL_SetRelativeMouseMode(SDL_bool enabled)
{
	(void)enabled;
	return 0;
}

static void poll_mouse(void)
{
	/* SDL's numbers for libskinkmax's bits: left, right, middle */
	static const Uint8 sdl_button[3] = { SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT,
										 SDL_BUTTON_MIDDLE };
	int dx, dy, wheel, old_x, old_y, b;
	unsigned buttons;
	SDL_Event e;

	if (!mouse_opened)
	{
		mouse_opened = 1;
		SM_MouseOpen();
	}
	SM_PollMouse(&dx, &dy, &buttons, &wheel);

	if (dx || dy)
	{
		old_x = mouse_x / MOUSE_SUB;
		old_y = mouse_y / MOUSE_SUB;
		mouse_x += dx;
		mouse_y += dy;
		if (mouse_x < 0)
			mouse_x = 0;
		if (mouse_x > SCREEN_W * MOUSE_SUB - 1)
			mouse_x = SCREEN_W * MOUSE_SUB - 1;
		if (mouse_y < 0)
			mouse_y = 0;
		if (mouse_y > SCREEN_H * MOUSE_SUB - 1)
			mouse_y = SCREEN_H * MOUSE_SUB - 1;
		memset(&e, 0, sizeof(e));
		e.type = SDL_MOUSEMOTION;
		e.motion.x = mouse_x / MOUSE_SUB;
		e.motion.y = mouse_y / MOUSE_SUB;
		e.motion.xrel = e.motion.x - old_x;
		e.motion.yrel = e.motion.y - old_y;
		if (e.motion.xrel || e.motion.yrel)
			SDL_PushEvent(&e);
	}

	for (b = 0; b < 3; b++)
	{
		unsigned bit = 1u << b;

		if ((buttons ^ mouse_held) & bit)
		{
			memset(&e, 0, sizeof(e));
			e.type = (buttons & bit) ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
			e.button.button = sdl_button[b];
			e.button.state = (buttons & bit) ? SDL_PRESSED : SDL_RELEASED;
			e.button.clicks = 1;
			e.button.x = mouse_x / MOUSE_SUB;
			e.button.y = mouse_y / MOUSE_SUB;
			SDL_PushEvent(&e);
		}
	}
	mouse_held = buttons;
}

int SDL_PollEvent(SDL_Event *event)
{
	static int focused;

	/* The screen is the game's from the start: SDL's window, shown, gets
	 * the focus, which the game waits for, paused, as it plays */
	if (!focused)
	{
		SDL_Event e;

		focused = 1;
		memset(&e, 0, sizeof(e));
		e.type = SDL_WINDOWEVENT;
		e.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
		SDL_PushEvent(&e);
	}
	if (queue_len == 0)
	{
		SM_PollKeyboard(key_event);
		poll_mouse();
	}
	if (queue_len == 0)
		return 0;
	if (event)
		*event = queue[queue_head];
	queue_head = (queue_head + 1) % (sizeof(queue) / sizeof(queue[0]));
	queue_len--;
	return 1;
}

/* -------------------------------------------------------------- joysticks */

/* libskinkmax's pads: an SDL_Joystick is an SM_Pad */

int SDL_NumJoysticks(void)
{
	return SM_PadCount();
}

SDL_Joystick *SDL_JoystickOpen(int device_index)
{
	SM_Pad *pad = SM_PadOpen(device_index);

	if (!pad)
		set_error("no joystick %d", device_index);
	return (SDL_Joystick *)pad;
}

void SDL_JoystickClose(SDL_Joystick *joystick)
{
	SM_PadClose((SM_Pad *)joystick);
}

const char *SDL_JoystickName(SDL_Joystick *joystick)
{
	return SM_PadName((SM_Pad *)joystick);
}

int SDL_JoystickNumAxes(SDL_Joystick *joystick)
{
	return SM_PadNumAxes((SM_Pad *)joystick);
}

int SDL_JoystickNumButtons(SDL_Joystick *joystick)
{
	return SM_PadNumButtons((SM_Pad *)joystick);
}

int SDL_JoystickNumHats(SDL_Joystick *joystick)
{
	return SM_PadNumHats((SM_Pad *)joystick);
}

int SDL_JoystickEventState(int state)
{
	(void)state;
	return SDL_IGNORE;
}

void SDL_JoystickUpdate(void)
{
	SM_PollPads();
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

/* ------------------------------------------------------------------ audio */

/* What Skink Max's sound hardware plays: 48 kHz, stereo, 16 bits. Short
 * periods, as the game's music is timed by the callback: its notes are
 * played at most a period late */
#define PCM_RATE 48000
#define PERIOD_FRAMES 128
#define PERIODS 8

static int audio_open;
static SDL_AudioSpec audio_spec;

/* The game's mono samples, as stereo */
static void audio_fill(void *user, int16_t *stereo, int frames)
{
	static Sint16 mono[PERIOD_FRAMES];
	int i;

	(void)user;
	audio_spec.callback(audio_spec.userdata, (Uint8 *)mono, sizeof(mono));
	for (i = 0; i < frames && i < PERIOD_FRAMES; i++)
		stereo[i * 2] = stereo[i * 2 + 1] = mono[i];
}

SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture,
									  const SDL_AudioSpec *desired,
									  SDL_AudioSpec *obtained,
									  int allowed_changes)
{
	(void)device;
	(void)allowed_changes;
	if (iscapture || audio_open || desired->format != AUDIO_S16SYS ||
		desired->channels != 1)
	{
		set_error("only one mono 16-bit output");
		return 0;
	}
	audio_spec = *desired;
	audio_spec.freq = PCM_RATE;
	audio_spec.samples = PERIOD_FRAMES;
	audio_spec.silence = 0;
	audio_spec.size = PERIOD_FRAMES * sizeof(Sint16);
	if (obtained)
		*obtained = audio_spec;

	/* Paused until the game starts it, as SDL's */
	SM_AudioPause(1);
	if (SM_AudioOpen(PCM_RATE, 2, PERIOD_FRAMES, PERIODS, audio_fill, NULL) != 0)
	{
		set_error("no sound");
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

int SDL_BuildAudioCVT(SDL_AudioCVT *cvt, SDL_AudioFormat src_format,
					  Uint8 src_channels, int src_rate,
					  SDL_AudioFormat dst_format, Uint8 dst_channels,
					  int dst_rate)
{
	memset(cvt, 0, sizeof(*cvt));
	if (src_format != AUDIO_S8 || dst_format != AUDIO_S16SYS ||
		src_channels != 1 || dst_channels != 1 || src_rate <= 0 ||
		dst_rate <= 0)
	{
		set_error("only 8-bit mono to 16-bit mono");
		return -1;
	}
	cvt->needed = 1;
	cvt->src_format = src_format;
	cvt->dst_format = dst_format;
	cvt->src_rate = src_rate;
	cvt->dst_rate = dst_rate;
	/* Room in buf for the converted samples, and the source's after them */
	cvt->len_mult = 2 * ((dst_rate + src_rate - 1) / src_rate) + 1;
	cvt->len_ratio = 2.0 * dst_rate / src_rate;
	return 1;
}

/* Linear interpolation between the source's samples */
int SDL_ConvertAudio(SDL_AudioCVT *cvt)
{
	long in = cvt->len, out, i;
	const Sint8 *src;
	Sint16 *dst = (Sint16 *)cvt->buf;

	if (!cvt->buf || in < 0)
	{
		set_error("nothing to convert");
		return -1;
	}
	out = (long)((long long)in * cvt->dst_rate / cvt->src_rate);
	/* The source, moved past where the result goes */
	src = (const Sint8 *)cvt->buf + (size_t)out * 2;
	memmove((void *)src, cvt->buf, (size_t)in);
	for (i = 0; i < out; i++)
	{
		long long pos = (long long)i * cvt->src_rate; /* in dst_rate units */
		long k = (long)(pos / cvt->dst_rate);
		long frac = (long)(pos % cvt->dst_rate);
		int a = src[k], b = k + 1 < in ? src[k + 1] : a;

		dst[i] = (Sint16)((a * 256 * (cvt->dst_rate - frac) +
						   b * 256 * frac) / cvt->dst_rate);
	}
	cvt->len_cvt = (int)(out * 2);
	return 0;
}
