/*
 * NXEngine-evo on Skink Max: the parts of SDL 2 the game uses, in its
 * place. The game draws through SDL's renderer, onto a window the size
 * of its 320x240 screen; sdl_skinkmax.c draws that in software and
 * shows it in the framebuffer's 320x240 mode, which the hardware doubles
 * to 640x480. Keys and pads come as SDL 2's events, from the console and
 * /dev/input; the sound is SDL_mixer's channels and music hook
 * (SDL_mixer.h) over ALSA. The names, numbers and structures are SDL
 * 2's, as far as the game sees them.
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

#ifndef SKINKMAX_SDL_H
#define SKINKMAX_SDL_H

/* What SDL_stdinc.h brings in */
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl_scancode.h"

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
#define SDL_memcpy memcpy
#define SDL_memset memset
#define SDL_strdup strdup

#define SDL_INIT_AUDIO 0x00000010u
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_JOYSTICK 0x00000200u

int SDL_Init(Uint32 flags);
int SDL_InitSubSystem(Uint32 flags);
void SDL_Quit(void);
const char *SDL_GetError(void);

Uint32 SDL_GetTicks(void);
void SDL_Delay(Uint32 ms);

/* The program's folder, and the user's for its saves:
 * $XDG_DATA_HOME/app/ (~/.local/share/app/), made if it isn't there;
 * both free()d by the caller */
char *SDL_GetBasePath(void);
char *SDL_GetPrefPath(const char *org, const char *app);

/* ---------------------------------------------------------------- logging */

typedef enum
{
	SDL_LOG_PRIORITY_VERBOSE = 1,
	SDL_LOG_PRIORITY_DEBUG,
	SDL_LOG_PRIORITY_INFO,
	SDL_LOG_PRIORITY_WARN,
	SDL_LOG_PRIORITY_ERROR,
	SDL_LOG_PRIORITY_CRITICAL
} SDL_LogPriority;

void SDL_LogSetAllPriority(SDL_LogPriority priority);

#define SDL_MESSAGEBOX_ERROR 0x10
typedef struct SDL_Window SDL_Window;
/* On the console, where the log already went: nothing more */
int SDL_ShowSimpleMessageBox(Uint32 flags, const char *title,
							 const char *message, SDL_Window *window);

/* ---------------------------------------------------------------- surfaces */

typedef struct SDL_Color
{
	Uint8 r, g, b, a;
} SDL_Color;

typedef struct SDL_Palette
{
	int ncolors;
	SDL_Color *colors;
} SDL_Palette;

/* A surface's own: 8 bits through its palette, or 32 bits in its masks */
typedef struct SDL_PixelFormat
{
	Uint32 format;
	SDL_Palette *palette;
	Uint8 BitsPerPixel;
	Uint8 BytesPerPixel;
	Uint32 Rmask, Gmask, Bmask, Amask;
} SDL_PixelFormat;

typedef struct SDL_Rect
{
	int x, y;
	int w, h;
} SDL_Rect;

typedef struct SDL_Surface
{
	Uint32 flags;
	SDL_PixelFormat *format;
	int w, h;
	int pitch;
	void *pixels;
	/* SDL keeps these behind its own structures */
	int has_key;
	Uint32 key;
} SDL_Surface;

#define SDL_SWSURFACE 0
#define SDL_MUSTLOCK(s) 0

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height,
								  int depth, Uint32 Rmask, Uint32 Gmask,
								  Uint32 Bmask, Uint32 Amask);
SDL_Surface *SDL_CreateRGBSurfaceFrom(void *pixels, int width, int height,
									  int depth, int pitch, Uint32 Rmask,
									  Uint32 Gmask, Uint32 Bmask,
									  Uint32 Amask);
void SDL_FreeSurface(SDL_Surface *surface);
int SDL_LockSurface(SDL_Surface *surface);
void SDL_UnlockSurface(SDL_Surface *surface);
int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color);
int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					SDL_Surface *dst, SDL_Rect *dstrect);
Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b);
int SDL_SetColorKey(SDL_Surface *surface, int flag, Uint32 key);
int SDL_GetColorKey(SDL_Surface *surface, Uint32 *key);

/* Windows BMPs of 1, 4 and 8 bits, as 8-bit surfaces with their palette,
 * and of 24 and 32, as 32-bit ones */
SDL_Surface *SDL_LoadBMP(const char *file);

/* ------------------------------------------------------- window, renderer */

#define SDL_WINDOWPOS_CENTERED 0x2FFF0000u

typedef enum
{
	SDL_WINDOW_FULLSCREEN = 0x00000001,
	SDL_WINDOW_SHOWN = 0x00000004,
	SDL_WINDOW_MINIMIZED = 0x00000040,
	SDL_WINDOW_INPUT_FOCUS = 0x00000200
} SDL_WindowFlags;

typedef struct SDL_DisplayMode
{
	Uint32 format;
	int w, h;
	int refresh_rate;
	void *driverdata;
} SDL_DisplayMode;

/* The one window is the screen: 320 or 640 wide, up to 240 or 480 lines,
 * which the framebuffer is put in as it's made or sized */
SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h,
							 Uint32 flags);
void SDL_DestroyWindow(SDL_Window *window);
Uint32 SDL_GetWindowFlags(SDL_Window *window);
void SDL_SetWindowIcon(SDL_Window *window, SDL_Surface *icon);
void SDL_SetWindowSize(SDL_Window *window, int w, int h);
int SDL_SetWindowFullscreen(SDL_Window *window, Uint32 flags);
int SDL_GetWindowDisplayIndex(SDL_Window *window);
int SDL_GetDesktopDisplayMode(int displayIndex, SDL_DisplayMode *mode);

typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture SDL_Texture;

typedef enum
{
	SDL_RENDERER_ACCELERATED = 0x00000002
} SDL_RendererFlags;

typedef struct SDL_RendererInfo
{
	const char *name;
	Uint32 flags;
	Uint32 num_texture_formats;
	Uint32 texture_formats[16];
	int max_texture_width;
	int max_texture_height;
} SDL_RendererInfo;

typedef enum
{
	SDL_BLENDMODE_NONE = 0x00000000,
	SDL_BLENDMODE_BLEND = 0x00000001
} SDL_BlendMode;

typedef enum
{
	SDL_FLIP_NONE = 0x00000000,
	SDL_FLIP_HORIZONTAL = 0x00000001,
	SDL_FLIP_VERTICAL = 0x00000002
} SDL_RendererFlip;

typedef struct SDL_Point
{
	int x, y;
} SDL_Point;

#define SDL_ALPHA_OPAQUE 255

/* Drawing in software, into the window's RGB565 picture; shown in the
 * framebuffer at SDL_RenderPresent */
SDL_Renderer *SDL_CreateRenderer(SDL_Window *window, int index, Uint32 flags);
int SDL_GetRendererInfo(SDL_Renderer *renderer, SDL_RendererInfo *info);
SDL_Texture *SDL_CreateTextureFromSurface(SDL_Renderer *renderer,
										  SDL_Surface *surface);
void SDL_DestroyTexture(SDL_Texture *texture);
int SDL_SetTextureColorMod(SDL_Texture *texture, Uint8 r, Uint8 g, Uint8 b);
int SDL_SetTextureAlphaMod(SDL_Texture *texture, Uint8 alpha);
int SDL_RenderCopy(SDL_Renderer *renderer, SDL_Texture *texture,
				   const SDL_Rect *srcrect, const SDL_Rect *dstrect);
int SDL_RenderCopyEx(SDL_Renderer *renderer, SDL_Texture *texture,
					 const SDL_Rect *srcrect, const SDL_Rect *dstrect,
					 const double angle, const SDL_Point *center,
					 const SDL_RendererFlip flip);
int SDL_SetRenderDrawColor(SDL_Renderer *renderer, Uint8 r, Uint8 g, Uint8 b,
						   Uint8 a);
int SDL_SetRenderDrawBlendMode(SDL_Renderer *renderer, SDL_BlendMode blendMode);
int SDL_RenderFillRect(SDL_Renderer *renderer, const SDL_Rect *rect);
int SDL_RenderFillRects(SDL_Renderer *renderer, const SDL_Rect *rects,
						int count);
int SDL_RenderDrawLine(SDL_Renderer *renderer, int x1, int y1, int x2, int y2);
void SDL_RenderGetViewport(SDL_Renderer *renderer, SDL_Rect *rect);
/* Into 24-bit RGB, the one format the game reads the screen in */
int SDL_RenderReadPixels(SDL_Renderer *renderer, const SDL_Rect *rect,
						 Uint32 format, void *pixels, int pitch);
void SDL_RenderPresent(SDL_Renderer *renderer);

/* ------------------------------------------------------------------ input */

typedef Sint32 SDL_Keycode;

#define SDLK_SCANCODE_MASK (1 << 30)
#define SDL_SCANCODE_TO_KEYCODE(X) ((X) | SDLK_SCANCODE_MASK)

/* The keys the game names; a key's code is the character it types
 * unshifted on a US keyboard, or its scancode with SDLK_SCANCODE_MASK */
#define SDLK_RETURN '\r'
#define SDLK_ESCAPE '\033'
#define SDLK_SPACE ' '
#define SDLK_a 'a'
#define SDLK_b 'b'
#define SDLK_c 'c'
#define SDLK_q 'q'
#define SDLK_s 's'
#define SDLK_v 'v'
#define SDLK_w 'w'
#define SDLK_x 'x'
#define SDLK_z 'z'
#define SDLK_F1 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F1)
#define SDLK_F2 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F2)
#define SDLK_F3 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F3)
#define SDLK_F4 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F4)
#define SDLK_F5 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F5)
#define SDLK_F6 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F6)
#define SDLK_F7 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F7)
#define SDLK_F8 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F8)
#define SDLK_F9 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F9)
#define SDLK_F10 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F10)
#define SDLK_F11 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F11)
#define SDLK_F12 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F12)
#define SDLK_RIGHT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RIGHT)
#define SDLK_LEFT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LEFT)
#define SDLK_DOWN SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_DOWN)
#define SDLK_UP SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_UP)
#define SDLK_LSHIFT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LSHIFT)
#define SDLK_RSHIFT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RSHIFT)

const char *SDL_GetKeyName(SDL_Keycode key);

#define SDL_RELEASED 0
#define SDL_PRESSED 1

/* There's no pointer to show */
int SDL_ShowCursor(int toggle);

typedef enum
{
	SDL_QUIT = 0x100,
	SDL_KEYDOWN = 0x300,
	SDL_KEYUP,
	SDL_JOYAXISMOTION = 0x600,
	SDL_JOYBALLMOTION,
	SDL_JOYHATMOTION,
	SDL_JOYBUTTONDOWN,
	SDL_JOYBUTTONUP
} SDL_EventType;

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
	SDL_KeyboardEvent key;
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
SDL_Joystick *SDL_JoystickOpen(int device_index);
void SDL_JoystickClose(SDL_Joystick *joystick);
SDL_bool SDL_JoystickGetAttached(SDL_Joystick *joystick);
int SDL_JoystickNumAxes(SDL_Joystick *joystick);
int SDL_JoystickNumBalls(SDL_Joystick *joystick);
int SDL_JoystickNumButtons(SDL_Joystick *joystick);
Sint16 SDL_JoystickGetAxis(SDL_Joystick *joystick, int axis);
/* No pad here rumbles */
int SDL_JoystickRumble(SDL_Joystick *joystick, Uint16 low_frequency_rumble,
					   Uint16 high_frequency_rumble, Uint32 duration_ms);

/* ------------------------------------------------------------------ audio */

typedef Uint16 SDL_AudioFormat;

#define AUDIO_S8 0x8008
#define AUDIO_S16LSB 0x8010
#define AUDIO_S16MSB 0x9010
#if SDL_BYTEORDER == SDL_LIL_ENDIAN
#define AUDIO_S16SYS AUDIO_S16LSB
#else
#define AUDIO_S16SYS AUDIO_S16MSB
#endif
#define AUDIO_S16 AUDIO_S16LSB

/* The conversions the game makes: its 8-bit mono sounds to 16-bit
 * stereo, and 16-bit stereo to other rates, between samples linearly */
typedef struct SDL_AudioCVT
{
	int needed;
	SDL_AudioFormat src_format;
	SDL_AudioFormat dst_format;
	Uint8 src_channels;
	Uint8 dst_channels;
	int src_rate;
	int dst_rate;
	Uint8 *buf;
	int len;
	int len_cvt;
	int len_mult;
	double len_ratio;
} SDL_AudioCVT;

int SDL_BuildAudioCVT(SDL_AudioCVT *cvt, SDL_AudioFormat src_format,
					  Uint8 src_channels, int src_rate,
					  SDL_AudioFormat dst_format, Uint8 dst_channels,
					  int dst_rate);
int SDL_ConvertAudio(SDL_AudioCVT *cvt);

#ifdef __cplusplus
}
#endif

#endif
