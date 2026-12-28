/*
 * libskinkmax: the framebuffer. See libskinkmax.h. As Chocolate
 * Heretic's Skink Max port had it (src/i_video_fbdev.c), then Omnispeak's,
 * ScummVM's and the others', each a copy: a mode two pages high, each
 * frame drawn into the page not shown and then shown. The mode the
 * console had is put back as the game exits, or on a fatal signal.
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

#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>

#include "libskinkmax.h"

#define GAME program_invocation_short_name

static int fd_fb = -1;
static struct fb_var_screeninfo fb, fb_orig;
static int fb_mode_set;
static uint8_t *fb_mem;
static size_t fb_mem_len;
static unsigned int fb_line_length;
static int fb_width, fb_height, fb_bpp, fb_page;

static void restore(void)
{
	if (fb_mode_set)
	{
		ioctl(fd_fb, FBIOPUT_VSCREENINFO, &fb_orig);
		fb_mode_set = 0;
	}
}

int SM_FbSetMode(int width, int height, int bpp)
{
	struct fb_fix_screeninfo fix;

	if (bpp != 8 && bpp != 16 && bpp != 32)
	{
		fprintf(stderr, "%s: no %d-bit modes\n", GAME, bpp);
		return -1;
	}

	/* The console first: in graphics mode, it leaves the screen alone */
	if (SM_ConsoleOpen() != 0)
		return -1;

	if (fd_fb < 0)
	{
		fd_fb = open("/dev/fb0", O_RDWR | O_CLOEXEC);
		if (fd_fb < 0)
		{
			fprintf(stderr, "%s: /dev/fb0: %s\n", GAME, strerror(errno));
			return -1;
		}
		if (ioctl(fd_fb, FBIOGET_VSCREENINFO, &fb_orig) < 0)
		{
			fprintf(stderr, "%s: FBIOGET_VSCREENINFO: %s\n", GAME,
					strerror(errno));
			return -1;
		}
	}
	/* Each time the mode is put back, as the console is (SM_ConsoleRestore
	 * drops its hooks), for the mode set again after it */
	if (!fb_mode_set)
		SM_AtRestore(restore);

	if (fb_mem)
	{
		munmap(fb_mem, fb_mem_len);
		fb_mem = NULL;
	}

	fb = fb_orig;
	fb.xres = fb.xres_virtual = width;
	fb.yres = height;
	fb.yres_virtual = height * 2;
	fb.xoffset = fb.yoffset = 0;
	fb.bits_per_pixel = bpp;
	fb.grayscale = 0;
	fb.activate = FB_ACTIVATE_NOW;

	if (ioctl(fd_fb, FBIOPUT_VSCREENINFO, &fb) < 0)
	{
		fprintf(stderr, "%s: %dx%d, %d bits: %s\n", GAME, width, height, bpp,
				strerror(errno));
		return -1;
	}
	fb_mode_set = 1;

	if (ioctl(fd_fb, FBIOGET_VSCREENINFO, &fb) < 0 ||
		ioctl(fd_fb, FBIOGET_FSCREENINFO, &fix) < 0 ||
		(int)fb.xres != width || (int)fb.yres != height ||
		(int)fb.bits_per_pixel != bpp || (int)fb.yres_virtual < height * 2 ||
		(bpp == 8 && fix.visual != FB_VISUAL_PSEUDOCOLOR) ||
		(bpp == 16 &&
		 (fix.visual != FB_VISUAL_TRUECOLOR || fb.red.offset != 11 ||
		  fb.green.offset != 5 || fb.blue.offset != 0)) ||
		(bpp == 32 &&
		 (fix.visual != FB_VISUAL_TRUECOLOR || fb.red.offset != 16 ||
		  fb.green.offset != 8 || fb.blue.offset != 0)))
	{
		fprintf(stderr, "%s: the framebuffer has no %dx%d %s mode\n", GAME,
				width, height,
				bpp == 8 ? "8-bit" : bpp == 16 ? "RGB565" : "XRGB8888");
		return -1;
	}

	fb_line_length = fix.line_length;
	fb_mem_len = (size_t)fb_line_length * height * 2;
	fb_mem = mmap(NULL, fb_mem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd_fb,
				  0);
	if (fb_mem == MAP_FAILED)
	{
		fb_mem = NULL;
		fprintf(stderr, "%s: mmap /dev/fb0: %s\n", GAME, strerror(errno));
		return -1;
	}
	memset(fb_mem, 0, fb_mem_len);
	fb_width = width;
	fb_height = height;
	fb_bpp = bpp;
	fb_page = 1;
	return 0;
}

void SM_FbSetColors(int first, int n, const uint8_t *rgb)
{
	uint16_t r[256], g[256], b[256];
	struct fb_cmap cmap = { (uint32_t)first, (uint32_t)n, r, g, b, NULL };
	int i;

	if (fd_fb < 0 || first < 0 || n <= 0 || first + n > 256)
		return;
	for (i = 0; i < n; i++)
	{
		r[i] = rgb[i * 3 + 0] * 0x101;
		g[i] = rgb[i * 3 + 1] * 0x101;
		b[i] = rgb[i * 3 + 2] * 0x101;
	}
	ioctl(fd_fb, FBIOPUTCMAP, &cmap);
}

void *SM_FbBackPage(int *pitch)
{
	if (!fb_mem)
		return NULL;
	*pitch = (int)fb_line_length;
	return fb_mem + (size_t)fb_page * fb_height * fb_line_length;
}

void SM_FbFlip(void)
{
	if (!fb_mem)
		return;
	fb.yoffset = fb_page * fb_height;
	ioctl(fd_fb, FBIOPAN_DISPLAY, &fb);
	fb_page ^= 1;
}

void SM_FbFlipSync(void)
{
	fb.activate = FB_ACTIVATE_VBL;
	SM_FbFlip();
	fb.activate = FB_ACTIVATE_NOW;
}

/* n 64-bit words to the screen, 8 at a time: the 8 read before the 8 are
 * written, so the CPU, which runs one instruction after another, doesn't
 * wait for each word it has just asked for */
static void copy_row(volatile uint64_t *to, const uint64_t *from, int n)
{
	for (; n >= 8; n -= 8, to += 8, from += 8)
	{
		uint64_t a = from[0], b = from[1], c = from[2], d = from[3];
		uint64_t e = from[4], f = from[5], g = from[6], h = from[7];

		to[0] = a;
		to[1] = b;
		to[2] = c;
		to[3] = d;
		to[4] = e;
		to[5] = f;
		to[6] = g;
		to[7] = h;
	}
	while (n-- > 0)
		*to++ = *from++;
}

/* The same from shift bits into from[0], each word put together from the
 * two it straddles; from[n] is read */
static void copy_row_shifted(volatile uint64_t *to, const uint64_t *from,
                             int n, unsigned int shift)
{
	unsigned int up = 64 - shift;
	uint64_t last = from[0];

	for (; n >= 4; n -= 4, to += 4, from += 4)
	{
		uint64_t a = from[1], b = from[2], c = from[3], d = from[4];

		to[0] = (last >> shift) | (a << up);
		to[1] = (a >> shift) | (b << up);
		to[2] = (b >> shift) | (c << up);
		to[3] = (c >> shift) | (d << up);
		last = d;
	}
	for (; n > 0; n--, to++, from++)
	{
		uint64_t a = from[1];

		*to = (last >> shift) | (a << up);
		last = a;
	}
}

/* The rows may start anywhere (a game's scroll position), but an unaligned
 * load would trap, so from an unaligned start the last row's is read a word
 * past its end */
void SM_FbCopy(const uint8_t *pixels, int pitch)
{
	uint8_t *page;
	int words, y;

	if (!fb_mem)
		return;
	words = fb_width * (fb_bpp / 8) / 8;
	page = fb_mem + (size_t)fb_page * fb_height * fb_line_length;
	for (y = 0; y < fb_height; y++)
	{
		const uint8_t *row = pixels + (size_t)y * pitch;
		unsigned int off = (uintptr_t)row & 7;
		const uint64_t *from =
			(const uint64_t *)(const void *)(row - off);
		volatile uint64_t *to =
			(volatile uint64_t *)(void *)(page + (size_t)y * fb_line_length);

		if (off == 0)
			copy_row(to, from, words);
		else
			copy_row_shifted(to, from, words, off * 8);
	}
}

void SM_FbPresent(const uint8_t *pixels, int pitch)
{
	SM_FbCopy(pixels, pitch);
	SM_FbFlip();
}
