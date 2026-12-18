/*
 * Chocolate Keen on Skink Max: SDL 2's video types the game names, after
 * the rest of SDL 2's calls (libskinkmax-sdl's SDL.h, which includes
 * this). The game's picture is gfx_skinkmax.c's, in the framebuffer:
 * the window, renderer, textures and surfaces upstream keeps in its
 * screen's state are never made, only named; SDL_Color and SDL_Rect are
 * SDL's.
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

#ifndef SKINKMAX_SDL_VIDEO_H
#define SKINKMAX_SDL_VIDEO_H

#include <SDL.h>

typedef struct SDL_Color
{
	Uint8 r, g, b, a;
} SDL_Color;

typedef struct SDL_Rect
{
	int x, y;
	int w, h;
} SDL_Rect;

typedef struct SDL_Surface SDL_Surface;
typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture SDL_Texture;

typedef struct SDL_RendererInfo
{
	const char *name;
	Uint32 flags;
	Uint32 num_texture_formats;
	Uint32 texture_formats[16];
	int max_texture_width;
	int max_texture_height;
} SDL_RendererInfo;

#endif
