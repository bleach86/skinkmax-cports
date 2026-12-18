/*
 * NXEngine-evo on Skink Max: SDL 2's surfaces, window and renderer, the
 * game's own, after the rest of SDL 2's calls (libskinkmax-sdl's SDL.h,
 * which includes this). The game draws through SDL's renderer, onto a
 * window the size of its 320x240 screen; video.c draws that in software
 * and shows it in the framebuffer's 320x240 mode, which the hardware
 * doubles to 640x480. The names, numbers and structures are SDL 2's, as
 * far as the game sees them.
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

#ifndef SKINKMAX_SDL_VIDEO_H
#define SKINKMAX_SDL_VIDEO_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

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

#ifdef __cplusplus
}
#endif

#endif
