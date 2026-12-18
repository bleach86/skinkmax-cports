//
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
//     SDL emulation of VGA 640x480x4 planar video mode,
//     for Hexen startup loading screen.
//
// Skink Max: i_videohr.c on the framebuffer (libskinkmax's), in its
// 640x480 8-bit mode, the 16 colours its first 16, drawn on the page
// shown; Escape read from the console's keyboard.
//

#include <string.h>

#include <libskinkmax.h>

#include "doomtype.h"
#include "i_input_tty.h"
#include "i_timer.h"
#include "i_video.h"
#include "i_videohr.h"

// Palette fade-in takes two seconds

#define FADE_TIME 2000

#define HR_SCREENWIDTH 640
#define HR_SCREENHEIGHT 480

static byte *hr_screen = NULL;
static int hr_line_length;

boolean I_SetVideoModeHR(void)
{
    // The terminal first, as I_InitInput takes it (once)

    I_InitInput();

    if (SM_FbSetMode(HR_SCREENWIDTH, HR_SCREENHEIGHT, 8) != 0)
    {
        return false;
    }

    // The page not shown, shown, so what's drawn on it is seen at once

    hr_screen = SM_FbBackPage(&hr_line_length);
    SM_FbFlip();

    return hr_screen != NULL;
}

void I_SetWindowTitleHR(const char *title)
{
}

// The game's mode, set by I_InitGraphics, replaces it

void I_UnsetVideoModeHR(void)
{
    hr_screen = NULL;
}

void I_ClearScreenHR(void)
{
    int y;

    if (hr_screen == NULL)
    {
        return;
    }

    for (y = 0; y < HR_SCREENHEIGHT; ++y)
    {
        memset(hr_screen + y * hr_line_length, 0, HR_SCREENWIDTH);
    }
}

void I_SlamBlockHR(int x, int y, int w, int h, const byte *src)
{
    const byte *srcptrs[4];
    byte srcbits[4];
    byte *dest;
    int x1, y1;
    int i;
    int bit;

    if (hr_screen == NULL)
    {
        return;
    }

    // Set up source pointers to read from source buffer - each 4-bit 
    // pixel has its bits split into four sub-buffers

    for (i=0; i<4; ++i)
    {
        srcptrs[i] = src + (i * w * h / 8);
    }

    // Draw each pixel

    bit = 0;

    for (y1=y; y1<y+h; ++y1)
    {
        dest = hr_screen + y1 * hr_line_length + x;

        for (x1=x; x1<x+w; ++x1)
        {
            // Get the bits for this pixel
            // For each bit, find the byte containing it, shift down
            // and mask out the specific bit wanted.

            for (i=0; i<4; ++i)
            {
                srcbits[i] = (srcptrs[i][bit / 8] >> (7 - (bit % 8))) & 0x1;
            }

            // Reassemble the pixel value

            *dest = (srcbits[0] << 0) 
                  | (srcbits[1] << 1)
                  | (srcbits[2] << 2)
                  | (srcbits[3] << 3);

            // Next pixel!

            ++dest;
            ++bit;
        }
    }
}

void I_SlamHR(const byte *buffer)
{
    I_SlamBlockHR(0, 0, HR_SCREENWIDTH, HR_SCREENHEIGHT, buffer);
}

void I_InitPaletteHR(void)
{
    // ...
}

// VGA's 6-bit components, as 8

void I_SetPaletteHR(const byte *palette)
{
    byte rgb[16 * 3];
    int i;

    for (i = 0; i < 16 * 3; ++i)
    {
        rgb[i] = palette[i] * 4;
    }

    SM_FbSetColors(0, 16, rgb);
}

void I_FadeToPaletteHR(const byte *palette)
{
    byte tmppal[16 * 3];
    int starttime;
    int elapsed;
    int i;

    starttime = I_GetTimeMS();

    for (;;)
    {
        elapsed = I_GetTimeMS() - starttime;

        if (elapsed >= FADE_TIME)
        {
            break;
        }

        // Generate the fake palette

        for (i=0; i<16 * 3; ++i) 
        {
            tmppal[i] = (palette[i] * elapsed) / FADE_TIME;
        }

        I_SetPaletteHR(tmppal);

        // Sleep a bit

        I_Sleep(10);
    }

    // Set the final palette

    I_SetPaletteHR(palette);
}

void I_BlackPaletteHR(void)
{
    byte blackpal[16 * 3];

    memset(blackpal, 0, sizeof(blackpal));

    I_SetPaletteHR(blackpal);
}

static boolean escape_pressed;

static void AbortKey(int key, int pressed)
{
    // Escape's keycode, pressed

    if (pressed && key == 1)
    {
        escape_pressed = true;
    }
}

// Check if the user has hit the escape key to abort startup.
boolean I_CheckAbortHR(void)
{
    boolean result;

    // Not initialized?
    if (hr_screen == NULL)
    {
        return false;
    }

    escape_pressed = false;
    SM_PollKeyboard(AbortKey);
    result = escape_pressed;

    return result;
}
