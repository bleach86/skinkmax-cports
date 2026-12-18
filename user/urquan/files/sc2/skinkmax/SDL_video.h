/*
 * The Ur-Quan Masters on Skink Max: SDL 2's surfaces, the game's own,
 * after the rest of SDL 2's calls (libskinkmax-sdl's SDL.h, which
 * includes this). The game draws into SDL surfaces of its own, which
 * video.c composes and shows in the framebuffer's 320x240 mode, which
 * the hardware doubles to 640x480; surface.c is SDL's surfaces and blits
 * in software. The names, numbers and structures are SDL 2's, as far as
 * the game sees them.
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

#ifndef SKINKMAX_SDL_VIDEO_H
#define SKINKMAX_SDL_VIDEO_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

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

#ifdef __cplusplus
}
#endif

#endif
