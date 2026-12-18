/*
 * OpenTyrian on Skink Max: the picture, in place of src/video.c's SDL
 * window. The game draws its 8-bit 320x200 frame into plain memory, as
 * before; each frame is shown in the framebuffer's 8-bit 320x200 mode
 * (libskinkmax), and the palette is the hardware's, sent
 * when the game has changed it. There is the one screen: no scaling,
 * nothing windowed.
 *
 * Copyright (C) The OpenTyrian Development Team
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

#include "video.h"

#include "logging.h"
#include "palette.h"
#include "video_scale.h"

#include <libskinkmax.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const scaling_mode_names[ScalingMode_MAX] = {
	"Center",
	"Integer",
	"Fit 8:5",
	"Fit 4:3",
};

int fullscreen_display;
ScalingMode scaling_mode = SCALE_INTEGER;

SDL_Surface *VGAScreen, *VGAScreenSeg;
SDL_Surface *VGAScreen2;
SDL_Surface *game_screen;

SDL_Window *main_window = NULL;
/* What palette.c's SDL_MapRGB is given: 0xRRGGBB */
static SDL_PixelFormat rgb888 = { 0, 32, 4 };
SDL_PixelFormat *main_window_tex_format = &rgb888;

static void count_init(void);
static void count_frame(void);

/* ---------------------------------------------------------------- surfaces */

static SDL_PixelFormat format_8bit = { 0, 8, 1 };

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height,
								  int depth, Uint32 Rmask, Uint32 Gmask,
								  Uint32 Bmask, Uint32 Amask)
{
	SDL_Surface *s;

	(void)flags;
	(void)Rmask;
	(void)Gmask;
	(void)Bmask;
	(void)Amask;
	if (depth != 8 || width <= 0 || height <= 0)
	{
		SDL_SetError("only 8-bit surfaces");
		return NULL;
	}
	s = calloc(1, sizeof(*s));
	if (!s)
		return NULL;
	s->format = &format_8bit;
	s->w = width;
	s->h = height;
	s->pitch = width;
	s->pixels = calloc((size_t)width, (size_t)height);
	if (!s->pixels)
	{
		free(s);
		return NULL;
	}
	return s;
}

void SDL_FreeSurface(SDL_Surface *surface)
{
	if (!surface)
		return;
	free(surface->pixels);
	free(surface);
}

/* The part of r inside the w x h surface; false if none */
static int clip(SDL_Rect *r, int w, int h)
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

int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
	SDL_Rect r = rect ? *rect : (SDL_Rect){ 0, 0, dst->w, dst->h };
	Uint8 *p;
	int y;

	if (!clip(&r, dst->w, dst->h))
		return 0;
	p = (Uint8 *)dst->pixels + (size_t)r.y * dst->pitch + r.x;
	for (y = 0; y < r.h; y++, p += dst->pitch)
		memset(p, (int)(color & 0xff), (size_t)r.w);
	return 0;
}

int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					SDL_Surface *dst, SDL_Rect *dstrect)
{
	SDL_Rect s = srcrect ? *srcrect : (SDL_Rect){ 0, 0, src->w, src->h };
	SDL_Rect d = { dstrect ? dstrect->x : 0, dstrect ? dstrect->y : 0, 0, 0 };
	const Uint8 *from;
	Uint8 *to;
	int y;

	if (!clip(&s, src->w, src->h))
		return 0;
	d.w = s.w;
	d.h = s.h;
	/* What clipping the destination cuts off, cut off the source too */
	if (d.x < 0)
		s.x -= d.x;
	if (d.y < 0)
		s.y -= d.y;
	if (!clip(&d, dst->w, dst->h))
		return 0;
	from = (const Uint8 *)src->pixels + (size_t)s.y * src->pitch + s.x;
	to = (Uint8 *)dst->pixels + (size_t)d.y * dst->pitch + d.x;
	for (y = 0; y < d.h; y++, from += src->pitch, to += dst->pitch)
		memmove(to, from, (size_t)d.w);
	if (dstrect)
		*dstrect = d;
	return 0;
}

Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b)
{
	(void)format;
	return (Uint32)r << 16 | (Uint32)g << 8 | b;
}

int SDL_GetNumVideoDisplays(void)
{
	return 1;
}

/* ------------------------------------------------------------ framebuffer */

static Uint32 hw_palette[256]; /* what the hardware has, 0xRRGGBB */
static int hw_palette_set;

/* The game's palette to the hardware, if it has changed */
static void put_palette(void)
{
	uint8_t rgb[256 * 3];
	int i;

	if (hw_palette_set && memcmp(hw_palette, rgb_palette, sizeof(hw_palette)) == 0)
		return;
	memcpy(hw_palette, rgb_palette, sizeof(hw_palette));
	hw_palette_set = 1;
	for (i = 0; i < 256; i++)
	{
		rgb[i * 3 + 0] = (uint8_t)(hw_palette[i] >> 16);
		rgb[i * 3 + 1] = (uint8_t)(hw_palette[i] >> 8);
		rgb[i * 3 + 2] = (uint8_t)hw_palette[i];
	}
	SM_FbSetColors(0, 256, rgb);
}

static void video_exit(void)
{
	SM_ConsoleRestore();
}

/* ------------------------------------------------------------------ video */

void init_video(void)
{
	/* The mouse, over the screen: two of its counts a pixel each way, as
	 * DOS's mouse driver's defaults (8 counts to 8 of its 640 columns, 16
	 * to 8 of its 200 lines) give on a 320x200 screen */
	SM_SDLMouseArea(vga_width, vga_height, 2);
	SDL_InitSubSystem(SDL_INIT_VIDEO);
	if (SM_FbSetMode(vga_width, vga_height, 8) < 0)
	{
		video_exit();
		exit(EXIT_FAILURE);
	}
	atexit(video_exit);

	VGAScreen = VGAScreenSeg = SDL_CreateRGBSurface(0, vga_width, vga_height, 8, 0, 0, 0, 0);
	VGAScreen2 = SDL_CreateRGBSurface(0, vga_width, vga_height, 8, 0, 0, 0, 0);
	game_screen = SDL_CreateRGBSurface(0, vga_width, vga_height, 8, 0, 0, 0, 0);
	if (!VGAScreen || !VGAScreen2 || !game_screen)
	{
		logFatal("Out of memory for the screens");
		exit(EXIT_FAILURE);
	}

	JE_clr256(VGAScreen);
	init_scaler(scaler);
	count_init();
}

void deinit_video(void)
{
	video_exit();

	SDL_FreeSurface(VGAScreenSeg);
	SDL_FreeSurface(VGAScreen2);
	SDL_FreeSurface(game_screen);
}

void reinit_fullscreen(int new_display)
{
	fullscreen_display = new_display;
}

void video_on_win_resize(void)
{
}

void toggle_fullscreen(void)
{
}

bool init_scaler(unsigned int new_scaler)
{
	if (new_scaler >= scalers_count)
		return false;
	scaler = new_scaler;
	return true;
}

bool set_scaling_mode_by_name(const char *name)
{
	for (int i = 0; i < ScalingMode_MAX; ++i)
	{
		if (strcmp(name, scaling_mode_names[i]) == 0)
		{
			scaling_mode = i;
			return true;
		}
	}
	return false;
}

void JE_clr256(SDL_Surface *screen)
{
	SDL_FillRect(screen, NULL, 0);
}

void JE_showVGA(void)
{
	count_frame();
	put_palette();
	SM_FbPresent((const uint8_t *)VGAScreen->pixels, VGAScreen->pitch);
}

/* The screen is the window: points and distances are the same in both */
void mapScreenPointToWindow(Sint32 *const inout_x, Sint32 *const inout_y)
{
	(void)inout_x;
	(void)inout_y;
}

void mapWindowPointToScreen(Sint32 *const inout_x, Sint32 *const inout_y)
{
	(void)inout_x;
	(void)inout_y;
}

void scaleWindowDistanceToScreen(Sint32 *const inout_x, Sint32 *const inout_y)
{
	(void)inout_x;
	(void)inout_y;
}

/* ------------------------------------------------------------- frame rate */

/* With TYRIAN_FPS=n, the frame rate every n seconds. A benchmark: with
 * TYRIAN_BENCH=from,to, the frames shown between those seconds after
 * the start, and the game quits after them */
static uint64_t fps_every, fps_start;
static long fps_frames;
static uint64_t bench_start, bench_from, bench_to;
static long bench_frames;

static void count_init(void)
{
	const char *env;
	int from, to;

	env = getenv("TYRIAN_FPS");
	if (env && atoi(env) > 0)
		fps_every = (uint64_t)atoi(env) * 1000000u;
	env = getenv("TYRIAN_BENCH");
	if (env && sscanf(env, "%d,%d", &from, &to) == 2 && from >= 0 && to > from)
	{
		bench_start = SM_Micros();
		bench_from = (uint64_t)from * 1000000u;
		bench_to = (uint64_t)to * 1000000u;
	}
}

static void count_frame(void)
{
	uint64_t t;

	if (bench_to)
	{
		t = SM_Micros() - bench_start;
		if (t >= bench_from && t < bench_to)
			bench_frames++;
		if (t >= bench_to)
		{
			fprintf(stderr, "opentyrian: bench: %ld frames from %.0f to %.0f s, %.2f fps\n",
					bench_frames, bench_from / 1e6, bench_to / 1e6,
					bench_frames * 1e6 / (bench_to - bench_from));
			exit(EXIT_SUCCESS);
		}
	}
	if (!fps_every)
		return;
	t = SM_Micros();
	if (!fps_start)
		fps_start = t;
	fps_frames++;
	if (t - fps_start >= fps_every)
	{
		fprintf(stderr, "opentyrian: %ld frames in %.2f s, %.2f fps\n", fps_frames,
				(t - fps_start) / 1e6, fps_frames * 1e6 / (t - fps_start));
		fps_start = t;
		fps_frames = 0;
	}
}
