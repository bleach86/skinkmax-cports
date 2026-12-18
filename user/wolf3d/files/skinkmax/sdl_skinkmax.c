/*
 * Intenseflow on Skink Max: SDL 3's calls the game makes (SDL3/SDL.h),
 * on the console and /dev/input (libskinkmax). Cave Story's Skink Max layer
 * (skinkmax-cports user/cavestory, skinkmax/sdl_skinkmax.c), with SDL
 * 3's names, for the parts this game uses:
 *
 *   keys      : the console's keyboard, raw, as SDL's key events, with
 *               SDL's default (US) keymap's keycodes
 *   mouse     : the first event device with X and Y movement and a left
 *               button: its movement and buttons read as SDL's relative
 *               mouse state, its buttons and wheel as SDL's events
 *   joysticks : libskinkmax's pads; axes, hats and buttons numbered
 *               as SDL's Linux driver numbers them, read by the game as
 *               their state
 *   surfaces  : 8 bits a pixel, in memory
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
#include <unistd.h>
#include <sys/stat.h>
#include <linux/input.h>

#include "SDL3/SDL.h"
#include <libskinkmax.h>

extern const SDL_Scancode SM_linux_scancodes[];
extern const int SM_linux_scancodes_count;

/* ------------------------------------------------------------------ basics */

static char error[256];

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

/* The console is opened with the screen, the mouse here */
bool SDL_Init(Uint32 flags)
{
	(void)flags;
	SM_MouseOpen();
	return true;
}

void SDL_Quit(void)
{
	SM_ConsoleRestore();
}

Uint64 SDL_GetTicks(void)
{
	return SM_Micros() / 1000u;
}

void SDL_Delay(Uint32 ms)
{
	SM_Sleep((int)ms);
}

const char *SDL_GetBasePath(void)
{
	static char path[PATH_MAX];
	ssize_t n;
	char *slash;

	if (path[0])
		return path;
	n = readlink("/proc/self/exe", path, sizeof(path) - 1);
	if (n <= 0)
	{
		set_error("/proc/self/exe: %s", strerror(errno));
		path[0] = '\0';
		return NULL;
	}
	path[n] = '\0';
	slash = strrchr(path, '/');
	if (slash)
		slash[1] = '\0';
	return path;
}

/* SDL 3's on Unix: $XDG_DATA_HOME/app/, or ~/.local/share/app/, made
   (0700) if it isn't there; org, if not empty, between them */
char *SDL_GetPrefPath(const char *org, const char *app)
{
	const char *base = getenv("XDG_DATA_HOME");
	const char *append = "/";
	char *path, *p;
	size_t len;

	if (!app)
	{
		set_error("no application name");
		return NULL;
	}
	if (!org)
		org = "";
	if (!base || !*base)
	{
		base = getenv("HOME");
		if (!base)
		{
			set_error("no $HOME");
			return NULL;
		}
		append = "/.local/share/";
	}
	len = strlen(base) + strlen(append) + strlen(org) + strlen(app) + 3;
	path = malloc(len);
	if (!path)
		return NULL;
	if (*org)
		snprintf(path, len, "%s%s%s/%s/", base, append, org, app);
	else
		snprintf(path, len, "%s%s%s/", base, append, app);
	for (p = path + 1; *p; p++)
	{
		if (*p != '/')
			continue;
		*p = '\0';
		if (mkdir(path, 0700) != 0 && errno != EEXIST)
		{
			set_error("%s: %s", path, strerror(errno));
			free(path);
			return NULL;
		}
		*p = '/';
	}
	return path;
}

bool SDL_ShowSimpleMessageBox(Uint32 flags, const char *title,
							  const char *message, SDL_Window *window)
{
	(void)flags;
	(void)window;
	fprintf(stderr, "%s: %s\n", title, message);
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
		return NULL;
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

/* --------------------------------------------------------------- surfaces */

SDL_Surface *SDL_CreateSurface(int width, int height, SDL_PixelFormat format)
{
	SDL_Surface *s;

	if (format != SDL_PIXELFORMAT_INDEX8 || width <= 0 || height <= 0)
	{
		set_error("only 8-bit surfaces");
		return NULL;
	}
	s = calloc(1, sizeof(*s));
	if (!s)
		return NULL;
	s->format = format;
	s->w = width;
	s->h = height;
	s->pitch = (width + 7) & ~7; /* rows of whole 64-bit words */
	s->pixels = calloc((size_t)s->pitch, (size_t)height);
	s->refcount = 1;
	if (!s->pixels)
	{
		free(s);
		set_error("no memory for a %dx%d surface", width, height);
		return NULL;
	}
	return s;
}

void SDL_DestroySurface(SDL_Surface *surface)
{
	if (!surface)
		return;
	free(surface->pixels);
	free(surface);
}

bool SDL_LockSurface(SDL_Surface *surface)
{
	return surface != NULL;
}

void SDL_UnlockSurface(SDL_Surface *surface)
{
	(void)surface;
}

/* r, clipped to a w x h surface; whether anything's left */
static bool clip(SDL_Rect *r, int w, int h)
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

bool SDL_FillSurfaceRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
	SDL_Rect r = { 0, 0, 0, 0 };
	int y;

	if (!dst)
		return false;
	if (rect)
		r = *rect;
	else
	{
		r.w = dst->w;
		r.h = dst->h;
	}
	if (!clip(&r, dst->w, dst->h))
		return true;
	for (y = r.y; y < r.y + r.h; y++)
		memset((Uint8 *)dst->pixels + (size_t)y * dst->pitch + r.x, (int)color,
			   (size_t)r.w);
	return true;
}

bool SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					 SDL_Surface *dst, const SDL_Rect *dstrect)
{
	SDL_Rect s = { 0, 0, 0, 0 }, d;
	int y;

	if (!src || !dst)
		return false;
	if (srcrect)
		s = *srcrect;
	else
	{
		s.w = src->w;
		s.h = src->h;
	}
	if (!clip(&s, src->w, src->h))
		return true;
	d.x = dstrect ? dstrect->x : 0;
	d.y = dstrect ? dstrect->y : 0;
	d.w = s.w;
	d.h = s.h;
	/* What clipping the destination takes off, off the source too */
	if (d.x < 0)
		s.x -= d.x;
	if (d.y < 0)
		s.y -= d.y;
	if (!clip(&d, dst->w, dst->h))
		return true;
	if (src == dst && s.x == d.x && s.y == d.y)
		return true;
	for (y = 0; y < d.h; y++)
		memmove((Uint8 *)dst->pixels + (size_t)(d.y + y) * dst->pitch + d.x,
				(const Uint8 *)src->pixels + (size_t)(s.y + y) * src->pitch +
					s.x,
				(size_t)d.w);
	return true;
}

/* id_vl.cpp's palette, the screen's */
extern SDL_Color curpal[256];

static void put16(FILE *f, unsigned v)
{
	fputc(v & 0xff, f);
	fputc((v >> 8) & 0xff, f);
}

static void put32(FILE *f, unsigned long v)
{
	put16(f, v & 0xffff);
	put16(f, (v >> 16) & 0xffff);
}

bool SDL_SaveBMP(SDL_Surface *surface, const char *file)
{
	unsigned row = ((unsigned)surface->w + 3) & ~3u;
	unsigned long image = (unsigned long)row * surface->h;
	FILE *f;
	int y, i;

	f = fopen(file, "wb");
	if (!f)
	{
		set_error("%s: %s", file, strerror(errno));
		return false;
	}
	/* File header, then BITMAPINFOHEADER, the palette, the rows bottom up */
	fputs("BM", f);
	put32(f, 14 + 40 + 1024 + image);
	put32(f, 0);
	put32(f, 14 + 40 + 1024);
	put32(f, 40);
	put32(f, (unsigned long)surface->w);
	put32(f, (unsigned long)surface->h);
	put16(f, 1);
	put16(f, 8);
	put32(f, 0);
	put32(f, image);
	put32(f, 2835);
	put32(f, 2835);
	put32(f, 256);
	put32(f, 0);
	for (i = 0; i < 256; i++)
	{
		fputc(curpal[i].b, f);
		fputc(curpal[i].g, f);
		fputc(curpal[i].r, f);
		fputc(0, f);
	}
	for (y = surface->h - 1; y >= 0; y--)
	{
		fwrite((Uint8 *)surface->pixels + (size_t)y * surface->pitch, 1,
			   (size_t)surface->w, f);
		for (i = surface->w; i < (int)row; i++)
			fputc(0, f);
	}
	if (fclose(f) != 0)
	{
		set_error("%s: %s", file, strerror(errno));
		return false;
	}
	return true;
}

SDL_Palette *SDL_CreatePalette(int ncolors)
{
	SDL_Palette *p = calloc(1, sizeof(*p));

	if (!p)
		return NULL;
	p->colors = calloc((size_t)ncolors, sizeof(SDL_Color));
	if (!p->colors)
	{
		free(p);
		return NULL;
	}
	p->ncolors = ncolors;
	return p;
}

bool SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors,
						  int firstcolor, int ncolors)
{
	if (!palette || firstcolor < 0 || firstcolor + ncolors > palette->ncolors)
		return false;
	memcpy(palette->colors + firstcolor, colors,
		   (size_t)ncolors * sizeof(SDL_Color));
	return true;
}

bool SDL_SetSurfacePalette(SDL_Surface *surface, SDL_Palette *palette)
{
	(void)palette;
	return surface != NULL;
}

void SDL_DestroyPalette(SDL_Palette *palette)
{
	if (!palette)
		return;
	free(palette->colors);
	free(palette);
}

/* ----------------------------------------------------------------- window */

SDL_WindowID SDL_GetWindowID(SDL_Window *window)
{
	(void)window;
	return 1;
}

/* id_vl.cpp's mode */
extern unsigned screenWidth, screenHeight;

bool SDL_GetWindowSize(SDL_Window *window, int *w, int *h)
{
	(void)window;
	if (w)
		*w = (int)screenWidth;
	if (h)
		*h = (int)screenHeight;
	return true;
}

bool SDL_SetWindowSize(SDL_Window *window, int w, int h)
{
	(void)window;
	(void)w;
	(void)h;
	return true;
}

bool SDL_SetWindowFullscreen(SDL_Window *window, bool fullscreen)
{
	(void)window;
	(void)fullscreen;
	return true;
}

bool SDL_SyncWindow(SDL_Window *window)
{
	(void)window;
	return true;
}

bool SDL_SetWindowRelativeMouseMode(SDL_Window *window, bool enabled)
{
	(void)window;
	(void)enabled;
	return true;
}

void SDL_WarpMouseInWindow(SDL_Window *window, float x, float y)
{
	(void)window;
	(void)x;
	(void)y;
}

/* ----------------------------------------------------------------- events */

static SDL_Event queue[256];
static unsigned queue_head, queue_len;

bool SDL_PushEvent(SDL_Event *event)
{
	if (queue_len == sizeof(queue) / sizeof(queue[0]))
		return false;
	queue[(queue_head + queue_len++) % (sizeof(queue) / sizeof(queue[0]))] =
		*event;
	return true;
}

/* ------------------------------------------------------------------- keys */

static Uint8 key_down[SDL_NUM_SCANCODES];
static SDL_Keymod mod_state;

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
		return SDLK_DELETE;
	return SDL_SCANCODE_TO_KEYCODE(sc);
}

static SDL_Keymod mod_of(SDL_Scancode sc)
{
	switch (sc)
	{
	case SDL_SCANCODE_LSHIFT:
		return SDL_KMOD_LSHIFT;
	case SDL_SCANCODE_RSHIFT:
		return SDL_KMOD_RSHIFT;
	case SDL_SCANCODE_LCTRL:
		return SDL_KMOD_LCTRL;
	case SDL_SCANCODE_RCTRL:
		return SDL_KMOD_RCTRL;
	case SDL_SCANCODE_LALT:
		return SDL_KMOD_LALT;
	case SDL_SCANCODE_RALT:
		return SDL_KMOD_RALT;
	case SDL_SCANCODE_LGUI:
		return SDL_KMOD_LGUI;
	case SDL_SCANCODE_RGUI:
		return SDL_KMOD_RGUI;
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
	if (!pressed && !key_down[sc])
		return;

	/* Held modifiers; Caps Lock and Num Lock toggled by their presses */
	if (pressed && !key_down[sc])
	{
		if (sc == SDL_SCANCODE_CAPSLOCK)
			mod_state ^= SDL_KMOD_CAPS;
		else if (sc == SDL_SCANCODE_NUMLOCKCLEAR)
			mod_state ^= SDL_KMOD_NUM;
	}
	if (pressed)
		mod_state |= mod_of(sc);
	else
		mod_state &= ~mod_of(sc);

	memset(&e, 0, sizeof(e));
	e.type = pressed ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
	e.key.timestamp = SM_Micros() * 1000u;
	e.key.windowID = 1;
	e.key.down = pressed;
	/* The console sends a held key's repeats as more presses */
	e.key.repeat = pressed && key_down[sc];
	key_down[sc] = (Uint8)pressed;
	e.key.scancode = sc;
	e.key.key = keycode_of(sc);
	e.key.mod = mod_state;
	e.key.raw = (Uint16)code;
	SDL_PushEvent(&e);
}

SDL_Keymod SDL_GetModState(void)
{
	return mod_state;
}

/* ------------------------------------------------------------------ mouse */

static int mouse_dx, mouse_dy;
static unsigned mouse_held; /* libskinkmax's: bit 0 left, 1 right, 2 middle */

/* SDL's buttons from libskinkmax's */
static SDL_MouseButtonFlags buttons_of(unsigned held)
{
	return ((held & 1) ? SDL_BUTTON_MASK(SDL_BUTTON_LEFT) : 0) |
		   ((held & 2) ? SDL_BUTTON_MASK(SDL_BUTTON_RIGHT) : 0) |
		   ((held & 4) ? SDL_BUTTON_MASK(SDL_BUTTON_MIDDLE) : 0);
}

/* The mouse's movement kept for SDL_GetRelativeMouseState, its buttons'
   changes and wheel as events */
static void mouse_read(void)
{
	static const Uint8 sdl_button[3] = { SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT,
										 SDL_BUTTON_MIDDLE };
	unsigned held, changed;
	int dx, dy, wheel, i;
	SDL_Event e;

	SM_PollMouse(&dx, &dy, &held, &wheel);
	mouse_dx += dx;
	mouse_dy += dy;
	changed = held ^ mouse_held;
	mouse_held = held;
	for (i = 0; i < 3; i++)
	{
		if (!(changed & (1u << i)))
			continue;
		memset(&e, 0, sizeof(e));
		e.type = (held & (1u << i)) ? SDL_EVENT_MOUSE_BUTTON_DOWN
									: SDL_EVENT_MOUSE_BUTTON_UP;
		e.button.windowID = 1;
		e.button.button = sdl_button[i];
		e.button.down = (held & (1u << i)) != 0;
		e.button.clicks = 1;
		SDL_PushEvent(&e);
	}
	if (wheel)
	{
		memset(&e, 0, sizeof(e));
		e.type = SDL_EVENT_MOUSE_WHEEL;
		e.wheel.windowID = 1;
		e.wheel.y = (float)wheel;
		SDL_PushEvent(&e);
	}
}

SDL_MouseButtonFlags SDL_GetRelativeMouseState(float *x, float *y)
{
	mouse_read();
	if (x)
		*x = (float)mouse_dx;
	if (y)
		*y = (float)mouse_dy;
	mouse_dx = mouse_dy = 0;
	return buttons_of(mouse_held);
}

/* -------------------------------------------------------------- joysticks */

/* libskinkmax's pads: an SDL_Joystick is an SM_Pad */

/* Instance IDs are the pads' numbers, from 1 */
SDL_JoystickID *SDL_GetJoysticks(int *count)
{
	int n = SM_PadCount(), i;
	SDL_JoystickID *ids = calloc((size_t)n + 1, sizeof(*ids));

	if (count)
		*count = ids ? n : 0;
	if (!ids)
		return NULL;
	for (i = 0; i < n; i++)
		ids[i] = (SDL_JoystickID)(i + 1);
	return ids;
}

SDL_Joystick *SDL_OpenJoystick(SDL_JoystickID instance_id)
{
	SM_Pad *pad = SM_PadOpen((int)instance_id - 1);

	if (!pad)
		set_error("no joystick %u", (unsigned)instance_id);
	return (SDL_Joystick *)pad;
}

void SDL_CloseJoystick(SDL_Joystick *joystick)
{
	SM_PadClose((SM_Pad *)joystick);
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
	SM_PollPads();
}

void SDL_SetJoystickEventsEnabled(bool enabled)
{
	(void)enabled;
}

/* ----------------------------------------------------------------- events */

bool SDL_PollEvent(SDL_Event *event)
{
	if (queue_len == 0)
	{
		SM_PollKeyboard(key_event);
		mouse_read();
	}
	if (queue_len == 0)
		return false;
	if (event)
		*event = queue[queue_head];
	queue_head = (queue_head + 1) % (sizeof(queue) / sizeof(queue[0]));
	queue_len--;
	return true;
}

bool SDL_WaitEvent(SDL_Event *event)
{
	while (!SDL_PollEvent(event))
		SM_Sleep(5);
	return true;
}
