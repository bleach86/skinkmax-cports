/*
 * NXEngine-evo on Skink Max: the parts of SDL_image the game uses, in
 * its place (sdl_skinkmax.c): PNGs, through libpng.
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

#ifndef SKINKMAX_SDL_IMAGE_H
#define SKINKMAX_SDL_IMAGE_H

#include "SDL.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IMG_INIT_PNG 0x00000002

int IMG_Init(int flags);
#define IMG_GetError SDL_GetError

/* A PNG as a 32-bit surface, its bytes R, G, B, A in memory, as
 * SDL_image gives it */
SDL_Surface *IMG_Load(const char *file);

#ifdef __cplusplus
}
#endif

#endif
