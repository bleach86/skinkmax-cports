//
// Copyright(C) 1993-1996 Id Software, Inc.
// Copyright(C) 2005-2014 Simon Howard
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//  Raptor on Skink Max: i_video.cpp's interface, in place of SDL, on
//  libskinkmax:
//
//    screen   : the framebuffer's 320x200 8-bit mode, the game's 256
//               colours the hardware palette, at the core's 70 Hz; the
//               VGA's 6-bit components shifted up as i_video.cpp shifts
//               them
//    keyboard : the console's, its Linux keycodes to kbdapi.cpp
//    mouse    : the first event device with X and Y and a left button,
//               its movement a pointer on the 320x200 screen, at the DOS
//               mouse driver's default for that mode (2 counts a pixel)
//    pads     : joyapi.cpp's, from their event devices
//    time     : CLOCK_MONOTONIC, in place of SDL_GetTicks
//
//  The music and sound effects keep time on a thread of fx.cpp's, so
//  I_GetEvent has no MUS_Poll.
//

#include <stdint.h>
#include <string.h>

#include "common.h"
#include "i_video.h"
#include "prefapi.h"
#include "ptrapi.h"
#include "joyapi.h"
#include "input.h"
#include "kbdapi.h"
#include <libskinkmax.h>

// The DOS mouse driver's counts a pixel in 320x200, either way
#define MOUSE_COUNTS 2

int window_width = SCREENWIDTH;
int window_height = SCREENHEIGHT;
int fullscreen;
int txt_fullscreen;
int aspect_ratio_correct;

pixel_t *I_VideoBuffer = NULL;

static pixel_t screenbuffer[SCREENWIDTH * SCREENHEIGHT];
static uint8_t palette[256 * 3];
static bool palette_to_set;
static bool initialized = false;

// The pointer, in mouse counts
static int mouse_x, mouse_y;
static unsigned mouse_buttons;

extern void I_HandleKeyboardEvent(int code, int pressed);
extern void I_HandleMouseEvent(int button, int pressed);
extern void I_HandleJoystickEvent(void);

unsigned int I_GetTicks(void)
{
    return (unsigned int)(SM_Micros() / 1000);
}

void VIDEO_LoadPrefs(void)
{
    fullscreen = INI_GetPreferenceLong("Video", "fullscreen", 0);
    aspect_ratio_correct = INI_GetPreferenceLong("Video", "aspect_ratio_correct", 1);
    txt_fullscreen = INI_GetPreferenceLong("Video", "txt_fullscreen", 0);
}

// The whole screen is the game's: nothing to grab
void I_SetGrabMouseCallback(grabmouse_callback_t func)
{
}

void I_ShutdownGraphics(void)
{
    if (initialized)
    {
        SM_ConsoleRestore();
        initialized = false;
    }
}

void I_GetEvent(void)
{
    int dx, dy, wheel;
    unsigned buttons, changed;

    SM_PollKeyboard(I_HandleKeyboardEvent);

    SM_PollMouse(&dx, &dy, &buttons, &wheel);
    mouse_x += dx;
    mouse_y += dy;
    if (mouse_x < 0)
        mouse_x = 0;
    else if (mouse_x > (SCREENWIDTH - 1) * MOUSE_COUNTS)
        mouse_x = (SCREENWIDTH - 1) * MOUSE_COUNTS;
    if (mouse_y < 0)
        mouse_y = 0;
    else if (mouse_y > (SCREENHEIGHT - 1) * MOUSE_COUNTS)
        mouse_y = (SCREENHEIGHT - 1) * MOUSE_COUNTS;
    // Left, right, middle: SM_PollMouse's bits 0, 1, 2
    changed = buttons ^ mouse_buttons;
    for (int b = 0; b < 3; b++)
    {
        if (changed & (1u << b))
            I_HandleMouseEvent(b, (buttons >> b) & 1);
    }
    mouse_buttons = buttons;

    I_HandleJoystickEvent();

    if ((control == 2) && (!joy_ipt_MenuNew))
        PTR_JoyHandler();

    if ((control != 2) || (control == 2 && joy_ipt_MenuNew))
        PTR_MouseHandler();

    PTR_UpdateCursor();
    IPT_GetButtons();
}

void I_FinishUpdate (void)
{
    if (!initialized)
        return;

    if (palette_to_set)
    {
        SM_FbSetColors(0, 256, palette);
        palette_to_set = false;
    }

    SM_FbPresent(I_VideoBuffer, SCREENWIDTH);
}

void I_ReadScreen (pixel_t* scr)
{
    memcpy(scr, I_VideoBuffer, SCREENWIDTH*SCREENHEIGHT*sizeof(*scr));
}

//
// I_SetPalette
//
void I_SetPalette (uint8_t *doompalette, int start /* = 0 */)
{
    int i;

    doompalette += start * 3;

    for (i=start; i<256; ++i)
    {
        palette[i * 3 + 0] = *doompalette++ << 2;
        palette[i * 3 + 1] = *doompalette++ << 2;
        palette[i * 3 + 2] = *doompalette++ << 2;
    }

    palette_to_set = true;
}

void I_GetPalette(uint8_t* pal)
{
    int i;

    for (i=0; i<256 * 3; ++i)
    {
        *pal++ = palette[i] >> 2;
    }
}

void I_InitGraphics(uint8_t *pal)
{
    if (SM_FbSetMode(SCREENWIDTH, SCREENHEIGHT, 8) != 0)
    {
        EXIT_Error("Failed to initialize video: no %dx%d 8-bit mode",
            SCREENWIDTH, SCREENHEIGHT);
    }
    SM_MouseOpen();

    I_VideoBuffer = screenbuffer;
    memset(I_VideoBuffer, 0, SCREENWIDTH * SCREENHEIGHT * sizeof(*I_VideoBuffer));

    I_SetPalette(pal);

    initialized = true;

    I_FinishUpdate();
}

void I_GetMousePos(int *x, int *y)
{
    *x = mouse_x / MOUSE_COUNTS;
    *y = mouse_y / MOUSE_COUNTS;
}

void I_SetMousePos(int x, int y)
{
    mouse_x = x * MOUSE_COUNTS;
    mouse_y = y * MOUSE_COUNTS;
}

// The game's screen closed, the console as it was, for the last screen
void closewindow(void)
{
    I_ShutdownGraphics();
}

// The screen is never resized
bool I_GetNeedResize(bool setonlypos)
{
    return false;
}
