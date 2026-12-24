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
//      Skink Max: the picture on its framebuffer, in place of i_video.c's
//      SDL window. fbDOOM's (github.com/maximevince/fbDOOM), on Chocolate
//      Doom 3.1.1's interface.
//
//      The screen is the framebuffer's 8-bit mode at the games' own
//      320x200, the palette the hardware's, so a frame is the game's
//      buffer copied as it is, 64,000 bytes. Two pages, one shown while
//      the other is written; the shown one changes with a pan, which the
//      hardware takes at the next vertical blank. The mode the framebuffer
//      had is put back as the game exits, or on a fatal signal
//      (libskinkmax).
//

#include <limits.h>
#include <stdint.h>
#include <string.h>

#include <libskinkmax.h>

#include "config.h"
#include "d_event.h"
#include "deh_str.h"
#include "doomtype.h"
#include "i_input.h"
#include "i_input_tty.h"
#include "i_joystick.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_config.h"
#include "tables.h"
#include "v_diskicon.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"

static boolean initialized = false;

// The palette as the hardware has it, for I_GetPaletteIndex

static struct
{
    byte r, g, b;
} palette[256];

// The mouse on, as Chocolate Doom has it (i_mouse_evdev.c reads it)

int usemouse = 1;

// The screen buffer; this is modified to draw things to the screen

pixel_t *I_VideoBuffer = NULL;

// If true, game is running as a screensaver

boolean screensaver_mode = false;

// Flag indicating whether the screen is currently visible:
// when the screen isnt visible, don't render the screen

boolean screenvisible = true;

// Gamma correction level to use

int usegamma = 0;

// Joystick/gamepad hysteresis

unsigned int joywait = 0;

// Display little dots on the bottom of the screen (-devparm's ticker)

static boolean display_fps_dots;

// If true, we don't draw anything to the screen (-noblit)

static boolean noblit;

void I_InitGraphics(void)
{
    // The terminal first, as I_InitInput takes it (once)

    I_InitInput();

    if (SM_FbSetMode(SCREENWIDTH, SCREENHEIGHT, 8) != 0)
    {
        I_Error("I_InitGraphics: the framebuffer can't do %dx%d, 8 bits",
                SCREENWIDTH, SCREENHEIGHT);
    }

    // The buffer the game draws on

    I_VideoBuffer = Z_Malloc(SCREENWIDTH * SCREENHEIGHT * sizeof(pixel_t),
                             PU_STATIC, NULL);
    V_RestoreBuffer();

    // Clear the screen to black.

    memset(I_VideoBuffer, 0, SCREENWIDTH * SCREENHEIGHT * sizeof(pixel_t));

    // Set the palette: the game sets it only when it changes, so without
    // this the hardware keeps whatever the last program left in it

    I_SetPalette(W_CacheLumpName(DEH_String("PLAYPAL"), PU_CACHE));

    initialized = true;
}

void I_ShutdownGraphics(void)
{
    // The framebuffer's mode comes back with the console's
    initialized = false;
}

void I_StartFrame(void)
{
}

// The keyboard and mouse, read each tic (i_input_tty.c), and the gamepad
// (i_joystick_skinkmax.c)

void I_StartTic(void)
{
    if (!initialized)
    {
        return;
    }

    I_GetEvent();

    if (joywait < I_GetTime())
    {
        I_UpdateJoystick();
    }
}

void I_UpdateNoBlit(void)
{
}

//
// I_FinishUpdate
//
void I_FinishUpdate(void)
{
    static int lasttic;
    int tics;
    int i;

    if (!initialized || noblit)
    {
        return;
    }

    // draws little dots on the bottom of the screen

    if (display_fps_dots)
    {
        i = I_GetTime();
        tics = i - lasttic;
        lasttic = i;
        if (tics > 20) tics = 20;

        for (i=0 ; i<tics*4 ; i+=4)
            I_VideoBuffer[ (SCREENHEIGHT-1)*SCREENWIDTH + i] = 0xff;
        for ( ; i<20*4 ; i+=4)
            I_VideoBuffer[ (SCREENHEIGHT-1)*SCREENWIDTH + i] = 0x0;
    }

    // Draw disk icon before blit, if necessary.
    V_DrawDiskIcon();

    // Into the page not shown, then shown

    SM_FbPresent(I_VideoBuffer, SCREENWIDTH);

    // Restore background and undo the disk indicator, if it was drawn.
    V_RestoreDiskBackground();
}

//
// I_ReadScreen
//
void I_ReadScreen(pixel_t *scr)
{
    memcpy(scr, I_VideoBuffer, SCREENWIDTH*SCREENHEIGHT*sizeof(*scr));
}

//
// I_SetPalette: the hardware's at once, as i_video.c sets SDL's: the
// bottom two bits of each channel zeroed, as the PC VGA controller only
// supports 6 bits of accuracy
//
void I_SetPalette(byte *doompalette)
{
    int i;

    for (i = 0; i < 256; ++i)
    {
        palette[i].r = gammatable[usegamma][*doompalette++] & ~3;
        palette[i].g = gammatable[usegamma][*doompalette++] & ~3;
        palette[i].b = gammatable[usegamma][*doompalette++] & ~3;
    }

    SM_FbSetColors(0, 256, (const byte *) palette);
}

// Given an RGB value, find the closest matching palette index.

int I_GetPaletteIndex(int r, int g, int b)
{
    int best, best_diff, diff;
    int i;

    best = 0; best_diff = INT_MAX;

    for (i = 0; i < 256; ++i)
    {
        diff = (r - palette[i].r) * (r - palette[i].r)
             + (g - palette[i].g) * (g - palette[i].g)
             + (b - palette[i].b) * (b - palette[i].b);

        if (diff < best_diff)
        {
            best = i;
            best_diff = diff;
        }

        if (diff == 0)
        {
            break;
        }
    }

    return best;
}

void I_BeginRead(void)
{
}

// No window: its title, icon and position mean nothing here

void I_SetWindowTitle(const char *title)
{
}

void I_InitWindowTitle(void)
{
}

void I_RegisterWindowIcon(const unsigned int *icon, int width, int height)
{
}

void I_InitWindowIcon(void)
{
}

void I_GetWindowPosition(int *x, int *y, int w, int h)
{
    *x = 0;
    *y = 0;
}

void I_SetGrabMouseCallback(grabmouse_callback_t func)
{
}

void I_DisplayFPSDots(boolean dots_on)
{
    display_fps_dots = dots_on;
}

void I_CheckIsScreensaver(void)
{
}

void I_GraphicsCheckCommandLine(void)
{
    //!
    // @category video
    // @vanilla
    //
    // Disable blitting the screen.
    //

    noblit = M_CheckParm("-noblit");

    // -nomouse is i_mouse_evdev.c's
}

// Chocolate Doom's, those that mean something here; its window's and
// SDL's are left out

void I_BindVideoVariables(void)
{
    M_BindIntVariable("use_mouse",                 &usemouse);
    M_BindIntVariable("usegamma",                  &usegamma);
}
