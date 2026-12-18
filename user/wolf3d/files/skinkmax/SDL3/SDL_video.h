/*
 * Intenseflow on Skink Max: SDL 3's surfaces, palettes and window, the
 * game's own (video.c), after the rest of SDL 3's calls
 * (libskinkmax-sdl's SDL3/SDL.h, which includes this). The game draws
 * into 8-bit surfaces, which id_vl.cpp shows in the framebuffer's 8-bit
 * mode with the hardware's palette (libskinkmax). The names, numbers and
 * structures are SDL 3's, as far as the game sees them.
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

#ifndef SKINKMAX_SDL3_SDL_VIDEO_H
#define SKINKMAX_SDL3_SDL_VIDEO_H

#include <SDL3/SDL.h>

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
} SDL_Palette;

typedef struct SDL_Rect
{
    int x, y, w, h;
} SDL_Rect;

/* 8 bits a pixel, a palette's index, is the only format */
typedef enum SDL_PixelFormat
{
    SDL_PIXELFORMAT_UNKNOWN = 0,
    SDL_PIXELFORMAT_INDEX8 = 0x13000801u
} SDL_PixelFormat;

#define SDL_BITSPERPIXEL(format) (((format) >> 8) & 0xFF)
#define SDL_BYTESPERPIXEL(format) (((format) >> 0) & 0xFF)

typedef struct SDL_Surface
{
    Uint32 flags;
    SDL_PixelFormat format;
    int w, h;
    int pitch;
    void *pixels;
    int refcount;
    void *reserved;
} SDL_Surface;

#define SDL_MUSTLOCK(S) false

SDL_Surface *SDL_CreateSurface(int width, int height, SDL_PixelFormat format);
void SDL_DestroySurface(SDL_Surface *surface);
bool SDL_LockSurface(SDL_Surface *surface);
void SDL_UnlockSurface(SDL_Surface *surface);
bool SDL_FillSurfaceRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color);
/* Clipped to both surfaces, the pixels copied as they are */
bool SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
                     SDL_Surface *dst, const SDL_Rect *dstrect);
/* A Windows BMP, 8 bits a pixel, with id_vl.cpp's palette */
bool SDL_SaveBMP(SDL_Surface *surface, const char *file);

/* A surface's colours are the screen's: these only keep a palette */
SDL_Palette *SDL_CreatePalette(int ncolors);
bool SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors,
                          int firstcolor, int ncolors);
bool SDL_SetSurfacePalette(SDL_Surface *surface, SDL_Palette *palette);
void SDL_DestroyPalette(SDL_Palette *palette);

/* ----------------------------------------------------------------- window */

/* The screen is the console's, a window of its own size, always focused */
SDL_WindowID SDL_GetWindowID(SDL_Window *window);
bool SDL_GetWindowSize(SDL_Window *window, int *w, int *h);
bool SDL_SetWindowSize(SDL_Window *window, int w, int h);
bool SDL_SetWindowFullscreen(SDL_Window *window, bool fullscreen);
bool SDL_SyncWindow(SDL_Window *window);

#ifdef __cplusplus
}
#endif

#endif
