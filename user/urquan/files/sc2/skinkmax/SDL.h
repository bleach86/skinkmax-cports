/*
 * The Ur-Quan Masters on Skink Max: the parts of SDL 2 the game uses, in
 * its place. The game draws into SDL surfaces of its own, which video.c
 * composes and shows in the framebuffer's 320x240 mode, which the
 * hardware doubles to 640x480; surface.c is SDL's surfaces and blits in
 * software. Keys and pads come as SDL 2's events, from the console and
 * /dev/input; the sound is the GUS's (audiodrv_gus.c), not SDL's. The
 * names, numbers and structures are SDL 2's, as far as the game sees
 * them.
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

#ifndef SKINKMAX_SDL_H
#define SKINKMAX_SDL_H

/* What SDL_stdinc.h brings in */
#include <ctype.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ----------------------------------------------------------------- basics */

typedef int8_t Sint8;
typedef uint8_t Uint8;
typedef int16_t Sint16;
typedef uint16_t Uint16;
typedef int32_t Sint32;
typedef uint32_t Uint32;
typedef int64_t Sint64;
typedef uint64_t Uint64;

typedef enum
{
	SDL_FALSE = 0,
	SDL_TRUE = 1
} SDL_bool;

#define SDL_LIL_ENDIAN 1234
#define SDL_BIG_ENDIAN 4321
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define SDL_BYTEORDER SDL_BIG_ENDIAN
#else
#define SDL_BYTEORDER SDL_LIL_ENDIAN
#endif

#define SDL_PRINTF_VARARG_FUNC(fmtargnumber) \
	__attribute__((format(__printf__, fmtargnumber, fmtargnumber + 1)))

#define SDL_malloc malloc
#define SDL_free free

/* The version the game is built for: SDL 2's calls, not SDL 1.2's */
#define SDL_MAJOR_VERSION 2
#define SDL_MINOR_VERSION 26
#define SDL_PATCHLEVEL 5

typedef struct SDL_version
{
	Uint8 major, minor, patch;
} SDL_version;

#define SDL_VERSION(x)                  \
	do                                  \
	{                                   \
		(x)->major = SDL_MAJOR_VERSION; \
		(x)->minor = SDL_MINOR_VERSION; \
		(x)->patch = SDL_PATCHLEVEL;    \
	} while (0)

void SDL_GetVersion(SDL_version *ver);

#define SDL_INIT_AUDIO 0x00000010u
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_JOYSTICK 0x00000200u
#define SDL_INIT_NOPARACHUTE 0x00100000u

int SDL_Init(Uint32 flags);
int SDL_InitSubSystem(Uint32 flags);
void SDL_QuitSubSystem(Uint32 flags);
void SDL_Quit(void);

const char *SDL_GetError(void);
int SDL_SetError(const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(1);
void SDL_ClearError(void);

Uint32 SDL_GetTicks(void);
void SDL_Delay(Uint32 ms);

/* The game's hints are for SDL's renderer, which isn't here */
SDL_bool SDL_SetHint(const char *name, const char *value);
#define SDL_HINT_RENDER_SCALE_QUALITY "SDL_RENDER_SCALE_QUALITY"

/* No x86 here, for the game's x86 scalers */
static inline SDL_bool SDL_HasMMX(void) { return SDL_FALSE; }
static inline SDL_bool SDL_Has3DNow(void) { return SDL_FALSE; }
static inline SDL_bool SDL_HasSSE(void) { return SDL_FALSE; }
static inline SDL_bool SDL_HasAltiVec(void) { return SDL_FALSE; }

#define SDL_QUERY -1
#define SDL_DISABLE 0
#define SDL_ENABLE 1

/* There's no pointer to show */
int SDL_ShowCursor(int toggle);

/* --------------------------------------------------------------- surfaces */

typedef struct SDL_Color
{
	Uint8 r, g, b, a;
} SDL_Color;

typedef struct SDL_Palette
{
	int ncolors;
	SDL_Color *colors;
	Uint32 version;
	int refcount;
} SDL_Palette;

/* A surface's own: 8 bits through its palette, or 32 bits in its masks */
typedef struct SDL_PixelFormat
{
	Uint32 format;
	SDL_Palette *palette;
	Uint8 BitsPerPixel;
	Uint8 BytesPerPixel;
	Uint8 padding[2];
	Uint32 Rmask, Gmask, Bmask, Amask;
	Uint8 Rloss, Gloss, Bloss, Aloss;
	Uint8 Rshift, Gshift, Bshift, Ashift;
} SDL_PixelFormat;

typedef struct SDL_Rect
{
	int x, y;
	int w, h;
} SDL_Rect;

typedef enum
{
	SDL_BLENDMODE_NONE = 0x00000000,
	SDL_BLENDMODE_BLEND = 0x00000001
} SDL_BlendMode;

typedef struct SDL_Surface
{
	Uint32 flags;
	SDL_PixelFormat *format;
	int w, h;
	int pitch;
	void *pixels;
	void *userdata;
	SDL_Rect clip_rect;
	/* SDL keeps these behind its own structures */
	SDL_BlendMode blend;
	Uint8 alpha_mod;
	int has_key;
	Uint32 key;
} SDL_Surface;

#define SDL_SWSURFACE 0
#define SDL_MUSTLOCK(s) 0
#define SDL_ALPHA_OPAQUE 255
#define SDL_ALPHA_TRANSPARENT 0

/* 8-bit surfaces, through a palette, and 32-bit ones, in masks; a new
 * surface with an alpha mask blends, as SDL's do */
SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height,
								  int depth, Uint32 Rmask, Uint32 Gmask,
								  Uint32 Bmask, Uint32 Amask);
void SDL_FreeSurface(SDL_Surface *surface);
int SDL_LockSurface(SDL_Surface *surface);
void SDL_UnlockSurface(SDL_Surface *surface);
SDL_Surface *SDL_ConvertSurface(SDL_Surface *src, const SDL_PixelFormat *fmt,
								Uint32 flags);

SDL_bool SDL_SetClipRect(SDL_Surface *surface, const SDL_Rect *rect);
void SDL_GetClipRect(SDL_Surface *surface, SDL_Rect *rect);

int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color);
int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					SDL_Surface *dst, SDL_Rect *dstrect);

Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b);
Uint32 SDL_MapRGBA(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b,
				   Uint8 a);
void SDL_GetRGB(Uint32 pixel, const SDL_PixelFormat *format, Uint8 *r,
				Uint8 *g, Uint8 *b);
void SDL_GetRGBA(Uint32 pixel, const SDL_PixelFormat *format, Uint8 *r,
				 Uint8 *g, Uint8 *b, Uint8 *a);
int SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors,
						 int firstcolor, int ncolors);

int SDL_SetColorKey(SDL_Surface *surface, int flag, Uint32 key);
int SDL_GetColorKey(SDL_Surface *surface, Uint32 *key);
int SDL_SetSurfaceAlphaMod(SDL_Surface *surface, Uint8 alpha);
int SDL_GetSurfaceAlphaMod(SDL_Surface *surface, Uint8 *alpha);
int SDL_SetSurfaceBlendMode(SDL_Surface *surface, SDL_BlendMode blendMode);
int SDL_GetSurfaceBlendMode(SDL_Surface *surface, SDL_BlendMode *blendMode);
/* Run-length encoding only speeds SDL's blits up; nothing here */
int SDL_SetSurfaceRLE(SDL_Surface *surface, int flag);

/* ------------------------------------------------------------------ files */

/* SDL 2's: the game makes its own, over its own files */
typedef struct SDL_RWops
{
	Sint64 (*size)(struct SDL_RWops *context);
	Sint64 (*seek)(struct SDL_RWops *context, Sint64 offset, int whence);
	size_t (*read)(struct SDL_RWops *context, void *ptr, size_t size,
				   size_t maxnum);
	size_t (*write)(struct SDL_RWops *context, const void *ptr, size_t size,
					size_t num);
	int (*close)(struct SDL_RWops *context);
	Uint32 type;
	union
	{
		struct
		{
			void *data1;
			void *data2;
		} unknown;
	} hidden;
} SDL_RWops;

#define RW_SEEK_SET 0
#define RW_SEEK_CUR 1
#define RW_SEEK_END 2

#define SDL_RWseek(ctx, offset, whence) (ctx)->seek(ctx, offset, whence)
#define SDL_RWtell(ctx) (ctx)->seek(ctx, 0, RW_SEEK_CUR)
#define SDL_RWread(ctx, ptr, size, n) (ctx)->read(ctx, ptr, size, n)
#define SDL_RWwrite(ctx, ptr, size, n) (ctx)->write(ctx, ptr, size, n)
#define SDL_RWclose(ctx) (ctx)->close(ctx)

/* ------------------------------------------------------------------- keys */

#include "sdl_scancode.h"
#include "sdl_keycode.h"

#define SDL_RELEASED 0
#define SDL_PRESSED 1

/* Typing, as SDL_TEXTINPUT's events: the keys' characters on a US
 * keyboard, shifted with either Shift */
void SDL_StartTextInput(void);
void SDL_StopTextInput(void);

/* ----------------------------------------------------------------- events */

typedef enum
{
	SDL_QUIT = 0x100,
	SDL_WINDOWEVENT = 0x200,
	SDL_KEYDOWN = 0x300,
	SDL_KEYUP,
	SDL_TEXTEDITING,
	SDL_TEXTINPUT,
	SDL_MOUSEMOTION = 0x400,
	SDL_MOUSEBUTTONDOWN,
	SDL_MOUSEBUTTONUP,
	SDL_JOYAXISMOTION = 0x600,
	SDL_JOYBALLMOTION,
	SDL_JOYHATMOTION,
	SDL_JOYBUTTONDOWN,
	SDL_JOYBUTTONUP
} SDL_EventType;

typedef enum
{
	SDL_WINDOWEVENT_NONE,
	SDL_WINDOWEVENT_SHOWN,
	SDL_WINDOWEVENT_HIDDEN,
	SDL_WINDOWEVENT_EXPOSED
} SDL_WindowEventID;

typedef struct SDL_WindowEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint8 event;
	Uint8 padding1, padding2, padding3;
	Sint32 data1, data2;
} SDL_WindowEvent;

typedef struct SDL_Keysym
{
	SDL_Scancode scancode;
	SDL_Keycode sym;
	Uint16 mod;
	Uint32 unused;
} SDL_Keysym;

typedef struct SDL_KeyboardEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint8 state;
	Uint8 repeat;
	SDL_Keysym keysym;
} SDL_KeyboardEvent;

#define SDL_TEXTINPUTEVENT_TEXT_SIZE 32

typedef struct SDL_TextInputEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	char text[SDL_TEXTINPUTEVENT_TEXT_SIZE];
} SDL_TextInputEvent;

typedef Sint32 SDL_JoystickID;

typedef struct SDL_JoyAxisEvent
{
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 axis;
	Sint16 value;
} SDL_JoyAxisEvent;

typedef struct SDL_JoyHatEvent
{
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 hat;
	Uint8 value;
} SDL_JoyHatEvent;

typedef struct SDL_JoyButtonEvent
{
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 button;
	Uint8 state;
} SDL_JoyButtonEvent;

typedef union SDL_Event
{
	Uint32 type;
	SDL_WindowEvent window;
	SDL_KeyboardEvent key;
	SDL_TextInputEvent text;
	SDL_JoyAxisEvent jaxis;
	SDL_JoyHatEvent jhat;
	SDL_JoyButtonEvent jbutton;
	Uint8 padding[56];
} SDL_Event;

int SDL_PollEvent(SDL_Event *event);

/* -------------------------------------------------------------- joysticks */

typedef struct SDL_Joystick SDL_Joystick;

#define SDL_HAT_CENTERED 0x00
#define SDL_HAT_UP 0x01
#define SDL_HAT_RIGHT 0x02
#define SDL_HAT_DOWN 0x04
#define SDL_HAT_LEFT 0x08

/* Event devices with X and Y axes and a joystick's or pad's buttons; their
 * axes, hats and buttons numbered as SDL's Linux driver numbers them */
int SDL_NumJoysticks(void);
const char *SDL_JoystickNameForIndex(int device_index);
const char *SDL_JoystickName(SDL_Joystick *joystick);
SDL_Joystick *SDL_JoystickOpen(int device_index);
void SDL_JoystickClose(SDL_Joystick *joystick);
int SDL_JoystickNumAxes(SDL_Joystick *joystick);
int SDL_JoystickNumButtons(SDL_Joystick *joystick);
int SDL_JoystickNumHats(SDL_Joystick *joystick);
/* The open pads' changes always come as events */
int SDL_JoystickEventState(int state);

#ifdef __cplusplus
}
#endif

#endif
