/*
 * Rise of the Triad (Taradino) on Skink Max: the picture, in place of
 * rott/modexlib.c's SDL window. The game draws its 8-bit 320x200 frame
 * into ordinary memory, as before; each frame is copied to the
 * framebuffer's 8-bit 320x200 mode, two pages flipped by panning, and the
 * palette is the hardware's. Built on Taradino's modexlib.c.
 *
 * Copyright (C) 1994-1995 Apogee Software, Ltd.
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libskinkmax.h>

#include "modexlib.h"
#include "rt_util.h"
#include "isr.h" // for VBLCOUNTER
#include "rt_main.h" // for QuitGame

// GLOBAL VARIABLES

boolean StretchScreen = 0; // the screen is 320x200: never stretched
int uiscale = 1;

int linewidth;
int ylookup[600]; // just set to max res
byte *SCREEN_BUFFER;
int screensize;
byte *bufferofs;
byte *displayofs;
boolean graphicsmode = false;

void DrawCenterAim();
static void count_init(void);

#define SRC_W 320
#define SRC_H 200

static byte *frame; /* the game's picture */

static int fb_ready;

static byte hw_palette[768]; /* 8 bits a component */

/* The palette, 8 bits a component, to the hardware at once, as the VGA
 * DAC took it */
void VL_PutHWPalette(const byte *rgb)
{
	memcpy(hw_palette, rgb, sizeof(hw_palette));
	if (fb_ready)
		SM_FbSetColors(0, 256, hw_palette);
}

void VL_GetHWPalette(byte *rgb)
{
	memcpy(rgb, hw_palette, sizeof(hw_palette));
}

/*
====================
=
= GraphicsMode
=
====================
*/

void *VL_GetVideoWindow(void)
{
	return NULL;
}

void SetShowCursor(int show)
{
	(void)show;
}

void GraphicsMode(void)
{
	if (iGLOBAL_SCREENWIDTH != SRC_W || iGLOBAL_SCREENHEIGHT != SRC_H)
		Error("Skink Max runs Rise of the Triad at %dx%d only\n", SRC_W,
			  SRC_H);

	if (!fb_ready)
	{
		if (SM_FbSetMode(SRC_W, SRC_H, 8) < 0)
		{
			SM_ConsoleRestore();
			exit(1);
		}
		fb_ready = 1;
	}

	/* Once: the game keeps pointers into it */
	if (!frame)
	{
		frame = calloc(1, SRC_W * SRC_H);
		if (!frame)
			Error("Out of memory for the screen\n");
		count_init();
	}

	VL_PutHWPalette(hw_palette);
	graphicsmode = true;
}

void ToggleFullScreen(void)
{
	/* there is only the whole screen */
}

/*
====================
=
= SetTextMode
=
====================
*/
void SetTextMode(void)
{
	SM_ConsoleRestore();
	fb_ready = 0;
	graphicsmode = false;
}

/*
====================
=
= TurnOffTextCursor
=
====================
*/
void TurnOffTextCursor(void)
{
}

/*
====================
=
= WaitVBL
=
====================
*/

static uint64_t next_time = 0;

void WaitVBL(void)
{
	uint64_t now = SM_Micros() / 1000;

	if (next_time == 0)
		next_time = now + VBLCOUNTER;

	if (next_time > now)
		SM_Sleep((int)(next_time - now));
	next_time += VBLCOUNTER;
}

/*
=======================
=
= VL_SetVGAPlaneMode
=
=======================
*/

void VL_SetVGAPlaneMode(void)
{
	int i, offset;

	GraphicsMode();

	//
	// set up lookup tables
	//
	linewidth = iGLOBAL_SCREENWIDTH;

	offset = 0;

	for (i = 0; i < iGLOBAL_SCREENHEIGHT; i++)
	{
		ylookup[i] = offset;
		offset += linewidth;
	}

	screensize = iGLOBAL_SCREENHEIGHT * iGLOBAL_SCREENWIDTH;

	SCREEN_BUFFER = displayofs = bufferofs = frame;

	uiscale = GetScreenScale();

	XFlipPage();
}

/*
=======================
=
= VL_CopyPlanarPage
=
=======================
*/
void VL_CopyPlanarPage(byte *src, byte *dest)
{
	memcpy(dest, src, screensize);
}

/*
=======================
=
= VL_CopyPlanarPageToMemory
=
=======================
*/
void VL_CopyPlanarPageToMemory(byte *src, byte *dest)
{
	memcpy(dest, src, screensize);
}

/*
=================
=
= VL_ClearBuffer
=
= Fill the entire video buffer with a given color
=
=================
*/

void VL_ClearBuffer(byte *buf, byte color)
{
	memset((byte *)buf, color, screensize);
}

/*
=================
=
= VL_ClearVideo
=
= Fill the entire video buffer with a given color
=
=================
*/

void VL_ClearVideo(byte color)
{
	memset(frame, color, SRC_W * SRC_H);
}

/* With ROTT_FPS=n, the frame rate every n seconds. A benchmark: with
 * ROTT_BENCH=from,to, the frames shown between those seconds after the
 * start, and the game quits after them. Started with DEMOEXIT and left
 * alone, the game plays its demos, in real time, so every run draws the
 * same scenes */
static uint64_t fps_every, fps_start;
static long fps_frames;
static uint64_t bench_start, bench_from, bench_to;
static long bench_frames;

static void count_init(void)
{
	const char *env;
	int from, to;

	env = getenv("ROTT_FPS");
	if (env && atoi(env) > 0)
		fps_every = (uint64_t)atoi(env) * 1000000u;
	env = getenv("ROTT_BENCH");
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
			fprintf(stderr, "rott: bench: %ld frames from %.0f to %.0f s, %.2f fps\n",
					bench_frames, bench_from / 1e6, bench_to / 1e6,
					bench_frames * 1e6 / (bench_to - bench_from));
			bench_to = 0;
			QuitGame();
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
		fprintf(stderr, "rott: %ld frames in %.2f s, %.2f fps\n", fps_frames,
				(t - fps_start) / 1e6, fps_frames * 1e6 / (t - fps_start));
		fps_start = t;
		fps_frames = 0;
	}
}

/* The frame into the page not shown, then shown */
static void show_frame(void)
{
	if (!frame || !fb_ready)
		return;
	count_frame();
	SM_FbPresent(frame, SRC_W);
}

/* C version of rt_vh_a.asm */

void VH_UpdateScreen(void)
{
	DrawCenterAim();
	show_frame();
}

/*
=================
=
= XFlipPage
=
=================
*/

void XFlipPage(void)
{
	DrawCenterAim();
	show_frame();
}

void EnableScreenStretch(void)
{
}

void DisableScreenStretch(void)
{
}

/* A screenshot: the frame as an 8-bit Windows bitmap */
static void put16(FILE *f, unsigned v)
{
	fputc(v & 0xff, f);
	fputc((v >> 8) & 0xff, f);
}

static void put32(FILE *f, unsigned v)
{
	put16(f, v & 0xffff);
	put16(f, v >> 16);
}

int VL_SaveBMP(const char *file)
{
	const unsigned image = SRC_W * SRC_H, offset = 14 + 40 + 256 * 4;
	FILE *f;
	int i, y;

	if (!frame)
		return -1;
	f = fopen(file, "wb");
	if (!f)
		return -1;
	fputs("BM", f);
	put32(f, offset + image);
	put32(f, 0);
	put32(f, offset);
	put32(f, 40);
	put32(f, SRC_W);
	put32(f, SRC_H); /* bottom row first */
	put16(f, 1);
	put16(f, 8);
	put32(f, 0);
	put32(f, image);
	put32(f, 2835);
	put32(f, 2835);
	put32(f, 256);
	put32(f, 0);
	for (i = 0; i < 256; i++)
	{
		fputc(hw_palette[i * 3 + 2], f);
		fputc(hw_palette[i * 3 + 1], f);
		fputc(hw_palette[i * 3], f);
		fputc(0, f);
	}
	for (y = SRC_H - 1; y >= 0; y--)
		fwrite(frame + (size_t)y * SRC_W, 1, SRC_W, f);
	return fclose(f) == 0 ? 0 : -1;
}

/* The DOS end screen: kept, and put on the console once it's back in
 * text mode, as the game left it in the VGA's text memory */
int vgatext_main(void *window, unsigned short *screen)
{
	(void)window;
	if (screen)
		SM_SetEndScreen(screen);
	return 0;
}
