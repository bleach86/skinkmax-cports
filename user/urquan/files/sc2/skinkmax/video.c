/*
 * The Ur-Quan Masters on Skink Max: the game's graphics backend (the
 * TFB_GRAPHICS_BACKEND of libs/graphics/sdl), in place of sdl2_pure.c's
 * SDL renderer. The game draws its 320x240 screens into surfaces; each
 * frame they're shown in the framebuffer's 320x240 mode (libskinkmax's),
 * which the hardware doubles to 640x480, 32 bits a pixel as the screens
 * are, in one of two pages, flipped by panning:
 *
 *   a frame with the main screen alone: the rows that differ in the page
 *   from the main screen (those changed since the page was drawn),
 *   copied into it
 *
 *   a frame with more (a transition's screen, a fade's colour, the
 *   system box): the layers composed as sdl2_pure.c's renderer composes
 *   them, in memory, then all of it copied into the page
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

#define _GNU_SOURCE

#include <libskinkmax.h>

#include "libs/graphics/sdl/pure.h"
#include "libs/graphics/bbox.h"
#include "libs/log.h"

#define WIDTH 320
#define HEIGHT 240

/* The screens' format, the framebuffer's: 0x00RRGGBB */
#define R_MASK 0x00ff0000
#define G_MASK 0x0000ff00
#define B_MASK 0x000000ff
#define A_MASK 0xff000000

/* ------------------------------------------------------------ framebuffer */

static int fb_open;
static int fb_page; /* the page not shown: 1 at first, as libskinkmax's */

/* A rectangle of the 320-wide picture into the page not shown, in 64-bit
 * words: x0 and x1 are even */
static void fb_rect(const Uint32 *pic, int pic_pitch, const SDL_Rect *r)
{
	int fb_line;
	Uint8 *page = SM_FbBackPage(&fb_line);
	int y, x;

	for (y = r->y; y < r->y + r->h; y++)
	{
		const Uint64 *from =
			(const Uint64 *)((const Uint8 *)pic + (size_t)y * pic_pitch);
		volatile Uint64 *to = (volatile Uint64 *)(page + (size_t)y * fb_line);

		for (x = r->x / 2; x < (r->x + r->w) / 2; x++)
			to[x] = from[x];
	}
}

static void fb_flip(void)
{
	SM_FbFlip();
	fb_page ^= 1;
}

/* ---------------------------------------------------------------- layers */

/* This frame's: the main screen's changed rectangle (empty if w is 0),
 * and whether there's more than the main screen to show */
static SDL_Rect changed;
static int composed;
/* Each page's rectangle that differs from the main screen: what changed
 * since it was drawn, or all of it after a composed frame */
static SDL_Rect stale[2] = { { 0, 0, WIDTH, HEIGHT }, { 0, 0, WIDTH, HEIGHT } };

static int clip(SDL_Rect *r, const SDL_Rect *rect)
{
	*r = rect ? *rect : (SDL_Rect){ 0, 0, WIDTH, HEIGHT };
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
	if (r->x + r->w > WIDTH)
		r->w = WIDTH - r->x;
	if (r->y + r->h > HEIGHT)
		r->h = HEIGHT - r->y;
	return r->w > 0 && r->h > 0;
}

/* r grown to cover a too */
static void rect_union(SDL_Rect *r, const SDL_Rect *a)
{
	int x1, y1;

	if (a->w <= 0 || a->h <= 0)
		return;
	if (r->w <= 0 || r->h <= 0)
	{
		*r = *a;
		return;
	}
	x1 = r->x + r->w > a->x + a->w ? r->x + r->w : a->x + a->w;
	y1 = r->y + r->h > a->y + a->h ? r->y + r->h : a->y + a->h;
	r->x = r->x < a->x ? r->x : a->x;
	r->y = r->y < a->y ? r->y : a->y;
	r->w = x1 - r->x;
	r->h = y1 - r->y;
}

/* Where layers are composed: the main screen, then the rest over it */
static Uint32 pic[WIDTH * HEIGHT];

static void Skinkmax_Preprocess(int force_full_redraw, int transition_amount,
								int fade_amount)
{
	SDL_Rect r = { 0, 0, 0, 0 };

	(void)transition_amount;
	(void)fade_amount;

	if (force_full_redraw != TFB_REDRAW_NO)
		r = (SDL_Rect){ 0, 0, WIDTH, HEIGHT };
	else if (TFB_BBox.valid)
	{
		r.x = TFB_BBox.region.corner.x;
		r.y = TFB_BBox.region.corner.y;
		r.w = TFB_BBox.region.extent.width;
		r.h = TFB_BBox.region.extent.height;
	}
	if (clip(&changed, &r))
	{
		/* Whole 64-bit words */
		changed.w += changed.x & 1;
		changed.x &= ~1;
		changed.w += changed.w & 1;
	}
	else
		changed.w = 0;
	composed = 0;
}

/* The main screen into pic, the first time a frame needs it composed */
static void compose_start(void)
{
	if (composed)
		return;
	memcpy(pic, SDL_Screens[TFB_SCREEN_MAIN]->pixels, sizeof(pic));
	composed = 1;
}

/* v / 255 for v up to 255 * 255, without the slow divide */
static inline unsigned div255(unsigned v)
{
	return (v + 1 + (v >> 8)) >> 8;
}

/* What SDL's renderer does with a texture's alpha mod: each channel
 * src * a + dst * (255 - a), over 255 */
static inline Uint32 mix(Uint32 s, Uint32 d, unsigned a)
{
	unsigned left = 255 - a;
	unsigned r = div255((s >> 16 & 0xff) * a + (d >> 16 & 0xff) * left);
	unsigned g = div255((s >> 8 & 0xff) * a + (d >> 8 & 0xff) * left);
	unsigned b = div255((s & 0xff) * a + (d & 0xff) * left);

	return r << 16 | g << 8 | b;
}

static void Skinkmax_ScreenLayer(SCREEN screen, Uint8 a, SDL_Rect *rect)
{
	const SDL_Surface *s = SDL_Screens[screen];
	SDL_Rect r;
	int x, y;

	/* The main screen alone needs no composing */
	if (screen == TFB_SCREEN_MAIN && a == 255 && !rect)
		return;
	compose_start();
	if (!clip(&r, rect))
		return;
	for (y = r.y; y < r.y + r.h; y++)
	{
		const Uint32 *from =
			(const Uint32 *)((const Uint8 *)s->pixels + (size_t)y * s->pitch);
		Uint32 *to = pic + (size_t)y * WIDTH;

		if (a == 255)
			memcpy(to + r.x, from + r.x, (size_t)r.w * 4);
		else
		{
			for (x = r.x; x < r.x + r.w; x++)
				to[x] = mix(from[x], to[x], a);
		}
	}
}

static void Skinkmax_ColorLayer(Uint8 r, Uint8 g, Uint8 b, Uint8 a,
								SDL_Rect *rect)
{
	Uint32 c = (Uint32)r << 16 | (Uint32)g << 8 | b;
	SDL_Rect cr;
	int x, y;

	compose_start();
	if (!clip(&cr, rect))
		return;
	for (y = cr.y; y < cr.y + cr.h; y++)
	{
		Uint32 *to = pic + (size_t)y * WIDTH;

		for (x = cr.x; x < cr.x + cr.w; x++)
			to[x] = a == 255 ? c : mix(c, to[x], a);
	}
}

static void Skinkmax_UploadTransitionScreen(void)
{
	/* The transition screen is read from its surface as it's shown */
}

static void Skinkmax_Postprocess(void)
{
	const SDL_Surface *main_screen = SDL_Screens[TFB_SCREEN_MAIN];
	int p;

	if (!fb_open)
		return;
	for (p = 0; p < 2; p++)
		rect_union(&stale[p], &changed);
	p = fb_page;
	if (composed)
	{
		stale[p] = (SDL_Rect){ 0, 0, WIDTH, HEIGHT };
		fb_rect(pic, WIDTH * 4, &stale[p]);
	}
	else
	{
		if (stale[p].w > 0 && stale[p].h > 0)
			fb_rect(main_screen->pixels, main_screen->pitch, &stale[p]);
		stale[p].w = stale[p].h = 0;
	}
	fb_flip();
}

static TFB_GRAPHICS_BACKEND skinkmax_backend = {
	Skinkmax_Preprocess,  Skinkmax_Postprocess, Skinkmax_UploadTransitionScreen,
	Skinkmax_ScreenLayer, Skinkmax_ColorLayer
};

/* --------------------------------------------------------------- the API */

static int make_screens(void)
{
	int i;

	for (i = 0; i < TFB_GFX_NUMSCREENS; i++)
	{
		if (SDL_Screens[i])
			continue;
		SDL_Screens[i] = SDL_CreateRGBSurface(SDL_SWSURFACE, WIDTH, HEIGHT, 32,
											  R_MASK, G_MASK, B_MASK, 0);
		if (!SDL_Screens[i])
			return -1;
	}
	SDL_Screen = SDL_Screens[0];
	TransitionScreen = SDL_Screens[2];
	if (!format_conv_surf)
	{
		format_conv_surf = SDL_CreateRGBSurface(SDL_SWSURFACE, 0, 0, 32, R_MASK,
												G_MASK, B_MASK, A_MASK);
		if (!format_conv_surf)
			return -1;
	}
	return 0;
}

/* Always the framebuffer's 320x240, whatever size is asked for: the
 * hardware doubles it to fill the screen */
int TFB_Pure_ConfigureVideo(int driver, int flags, int width, int height,
							int togglefullscreen)
{
	(void)driver;
	(void)flags;
	(void)width;
	(void)height;
	(void)togglefullscreen;
	if (!fb_open)
	{
		if (SM_FbSetMode(WIDTH, HEIGHT, 32) < 0)
			return SDL_SetError("no %dx%d XRGB framebuffer", WIDTH, HEIGHT);
		fb_open = 1;
		fb_page = 1;
	}
	if (make_screens() < 0)
		return -1;
	graphics_backend = &skinkmax_backend;
	ScreenWidthActual = WIDTH;
	ScreenHeightActual = HEIGHT;
	return 0;
}

int TFB_Pure_InitGraphics(int driver, int flags, const char *renderer,
						  int width, int height)
{
	(void)renderer;
	ScreenWidth = WIDTH;
	ScreenHeight = HEIGHT;
	if (TFB_Pure_ConfigureVideo(driver, flags, width, height, 0) < 0)
	{
		log_add(log_Fatal, "Could not initialize video: %s", SDL_GetError());
		exit(EXIT_FAILURE);
	}
	log_add(log_Info, "Video: the framebuffer, %dx%d, 32 bits", WIDTH, HEIGHT);
	return 0;
}

void TFB_Pure_UninitGraphics(void)
{
	SM_ConsoleRestore(); /* the framebuffer's mode with it */
	fb_open = 0;
}

/* There's no scaling to test */
void Scale_PerfTest(void)
{
}
