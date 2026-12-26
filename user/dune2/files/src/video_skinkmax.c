/** @file src/video/video_skinkmax.c Skink Max video, keyboard and mouse. */

/*
 * OpenDUNE on Skink Max: video.h's interface, in place of SDL, on
 * libskinkmax, as video_dos.c drives a VGA in mode 13h:
 *
 *   screen   : the framebuffer's 320x200 8-bit mode, the game's 256
 *              colours the hardware palette, its 6-bit components shifted
 *              up as video_sdl2.c scales them; the frame copied to the
 *              screen when the game has drawn (GFX_Screen_IsDirty) or the
 *              palette or the VGA start address has changed
 *   keyboard : the console's, its Linux keycodes made the PC's scancodes
 *              input.c takes from video_dos.c, 0xE0 before the extended
 *              keys', as the keyboard sent them
 *   mouse    : the first event device with X and Y and a left button,
 *              its movement a pointer on the 320x200 screen, at the DOS
 *              mouse driver's default for that mode (2 counts a pixel),
 *              kept in the region the game sets, as the driver kept it
 *
 * Copyright 2026 the Skink Max authors. This program is free software; you
 * can redistribute it and/or modify it under the terms of the GNU General
 * Public License version 2, as published by the Free Software Foundation,
 * as OpenDUNE is.
 */

#include <string.h>
#include <libskinkmax.h>

#include "types.h"
#include "video.h"
#include "../gfx.h"
#include "../input/input.h"
#include "../input/mouse.h"
#include "../os/error.h"

/* The DOS mouse driver's counts a pixel in 320x200, either way */
#define MOUSE_COUNTS 2

/* The VGA's memory as the game sees it: the screen, and the rows past it
 * that the start address can scroll in (video_sdl2.c's 4) */
static uint8 s_framebuffer[SCREEN_WIDTH * (SCREEN_HEIGHT + 4)];
static uint8 s_palette[256 * 3];
static bool s_paletteChanged = false;
static bool s_repaint = true;
static uint16 s_screenOffset = 0;	/* VGA Start Address Register */
static bool s_initialized = false;

/* The pointer, in mouse counts, and the region it's kept in, in pixels */
static int s_mouseX, s_mouseY;
static uint16 s_mouseMinX = 0;
static uint16 s_mouseMaxX = SCREEN_WIDTH - 1;
static uint16 s_mouseMinY = 0;
static uint16 s_mouseMaxY = SCREEN_HEIGHT - 1;
static unsigned s_mouseButtons;

/* Linux's keycodes 1 to 88 are the PC's scancodes. Past them, those the
 * keyboard sent after 0xE0, and the right Ctrl and Alt as the left ones,
 * as video_sdl2.c sends them */
static uint16 Video_Scancode(int code)
{
	if (code >= 1 && code <= 88) return code;

	switch (code) {
		case 96:  return 0xE01C;	/* KEY_KPENTER */
		case 97:  return 0x1D;		/* KEY_RIGHTCTRL */
		case 98:  return 0xE035;	/* KEY_KPSLASH */
		case 99:  return 0xE037;	/* KEY_SYSRQ */
		case 100: return 0x38;		/* KEY_RIGHTALT */
		case 102: return 0xE047;	/* KEY_HOME */
		case 103: return 0xE048;	/* KEY_UP */
		case 104: return 0xE049;	/* KEY_PAGEUP */
		case 105: return 0xE04B;	/* KEY_LEFT */
		case 106: return 0xE04D;	/* KEY_RIGHT */
		case 107: return 0xE04F;	/* KEY_END */
		case 108: return 0xE050;	/* KEY_DOWN */
		case 109: return 0xE051;	/* KEY_PAGEDOWN */
		case 110: return 0xE052;	/* KEY_INSERT */
		case 111: return 0xE053;	/* KEY_DELETE */
		default:  return 0;
	}
}

static void Video_Key(int code, int pressed)
{
	uint16 scancode = Video_Scancode(code);

	if (scancode == 0) return;
	/* a key held: the console's repeats, as the keyboard's own */
	if (pressed == 2) pressed = 1;

	if (scancode > 0xFF) Input_EventHandler(0xE0);
	Input_EventHandler((scancode & 0x7F) | (pressed ? 0 : 0x80));
}

static int Video_Clamp(int value, int min, int max)
{
	if (value < min) return min;
	if (value > max) return max;
	return value;
}

static void Video_Mouse_Report(void)
{
	Mouse_EventHandler(s_mouseX / MOUSE_COUNTS, s_mouseY / MOUSE_COUNTS,
	                   (s_mouseButtons & 1) != 0, (s_mouseButtons & 2) != 0);
}

static void Video_Mouse_Moved(int dx, int dy)
{
	if (dx == 0 && dy == 0) return;

	s_mouseX = Video_Clamp(s_mouseX + dx, s_mouseMinX * MOUSE_COUNTS, s_mouseMaxX * MOUSE_COUNTS);
	s_mouseY = Video_Clamp(s_mouseY + dy, s_mouseMinY * MOUSE_COUNTS, s_mouseMaxY * MOUSE_COUNTS);
	Video_Mouse_Report();
}

/* Each press and release passed on as it came, so that a click between
 * two ticks isn't lost: the left button and the right, 0 and 1 */
static void Video_Mouse_Button(int n, int pressed)
{
	if (n > 1) return;

	if (pressed) {
		s_mouseButtons |= 1u << n;
	} else {
		s_mouseButtons &= ~(1u << n);
	}
	Video_Mouse_Report();
}

bool Video_Init(int screen_magnification, VideoScaleFilter filter)
{
	(void)screen_magnification;
	(void)filter;

	if (SM_FbSetMode(SCREEN_WIDTH, SCREEN_HEIGHT, 8) != 0) {
		Error("No %dx%d 8-bit mode\n", SCREEN_WIDTH, SCREEN_HEIGHT);
		return false;
	}
	SM_MouseOpen();

	memset(s_framebuffer, 0, sizeof(s_framebuffer));
	s_mouseX = SCREEN_WIDTH / 2 * MOUSE_COUNTS;
	s_mouseY = SCREEN_HEIGHT / 2 * MOUSE_COUNTS;
	s_repaint = true;
	s_initialized = true;
	return true;
}

void Video_Uninit(void)
{
	if (!s_initialized) return;

	SM_ConsoleRestore();
	s_initialized = false;
}

void Video_Tick(void)
{
	if (!s_initialized) return;

	SM_PollKeyboard(Video_Key);
	SM_PollMouseEvents(Video_Mouse_Moved, Video_Mouse_Button, NULL);

	if (!s_repaint && !s_paletteChanged && !GFX_Screen_IsDirty(SCREEN_0)) return;

	if (s_paletteChanged) {
		SM_FbSetColors(0, 256, s_palette);
		s_paletteChanged = false;
	}
	SM_FbPresent(s_framebuffer + (s_screenOffset << 2), SCREEN_WIDTH);
	GFX_Screen_SetClean(SCREEN_0);
	s_repaint = false;
}

void Video_SetPalette(void *palette, int from, int length)
{
	const uint8 *p = palette;
	int i;

	for (i = from * 3; i < (from + length) * 3; i++) {
		s_palette[i] = ((*p++ & 0x3F) * 0x41) >> 4;
	}
	s_paletteChanged = true;
}

void Video_Mouse_SetPosition(uint16 x, uint16 y)
{
	s_mouseX = Video_Clamp(x, s_mouseMinX, s_mouseMaxX) * MOUSE_COUNTS;
	s_mouseY = Video_Clamp(y, s_mouseMinY, s_mouseMaxY) * MOUSE_COUNTS;
	Video_Mouse_Report();
}

void Video_Mouse_SetRegion(uint16 minX, uint16 maxX, uint16 minY, uint16 maxY)
{
	s_mouseMinX = minX;
	s_mouseMaxX = maxX < SCREEN_WIDTH ? maxX : SCREEN_WIDTH - 1;
	s_mouseMinY = minY;
	s_mouseMaxY = maxY < SCREEN_HEIGHT ? maxY : SCREEN_HEIGHT - 1;
}

/* The VGA's Start Address Register: the screen from offset * 4 bytes */
void Video_SetOffset(uint16 offset)
{
	s_screenOffset = offset;
	s_repaint = true;
}

void *Video_GetFrameBuffer(uint16 size)
{
	(void)size;
	return s_framebuffer;
}
