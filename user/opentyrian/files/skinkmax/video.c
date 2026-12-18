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
