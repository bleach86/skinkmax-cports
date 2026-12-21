/*
 * The card games on Skink Max: SDL 3's window and surfaces, as far as
 * they use them outside video.cpp, after the rest of SDL 3's calls
 * (libskinkmax-sdl's SDL3/SDL.h, which includes this).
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

#ifndef SKINKMAX_SDL3_SDL_VIDEO_H
#define SKINKMAX_SDL3_SDL_VIDEO_H

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum SDL_PixelFormat
{
    SDL_PIXELFORMAT_XRGB8888 = 0x16161804u
} SDL_PixelFormat;

typedef struct SDL_Surface
{
    int w, h;
    int pitch;
    void *pixels;
} SDL_Surface;

/* On the pixels given, which stay the caller's */
SDL_Surface *SDL_CreateSurfaceFrom(int width, int height,
                                   SDL_PixelFormat format, void *pixels,
                                   int pitch);
void SDL_DestroySurface(SDL_Surface *surface);
/* A Windows BMP, 24 bits a pixel */
bool SDL_SaveBMP(SDL_Surface *surface, const char *file);

/* The screen has no title */
bool SDL_SetWindowTitle(SDL_Window *window, const char *title);

#ifdef __cplusplus
}
#endif

#endif
