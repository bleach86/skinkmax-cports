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
//      The mouse, from Linux's event devices (libskinkmax), as Chocolate
//      Doom's i_video.c has it from SDL
//

#include <libskinkmax.h>

#include "d_event.h"
#include "i_input.h"
#include "i_input_tty.h"

extern int novert;
#include "i_video.h"
#include "m_argv.h"
#include "m_misc.h"

// Skink Max: the mouse, from its event device (evdev), as Chocolate Doom
// 2.1.0 has SDL's: a change of buttons posted as it comes, data1 the
// buttons held; the movement of a tic summed into one motion event, sped
// up past mouse_threshold (AccelerateMouse), its vertical movement left
// out with novert. Buttons are numbered as SDL 1.2 numbers them, less one:
// left 0, right 1, middle 2, the wheel up and down 3 and 4 (a press and a
// release each), side and extra 5 and 6. The mouse is the first
// /dev/input/event* with X and Y movement and a left button; with none,
// or -nomouse, or use_mouse 0, Doom plays without. i_input_tty.c calls
// I_InitMouse from I_InitInput and I_ReadMouse from I_GetEvent.

static boolean mouse_on = false;
static int mouse_button_state = 0;
static int mouse_x, mouse_y;

void I_InitMouse(void)
{
    if (!usemouse || M_CheckParm("-nomouse") > 0)
        return;

    mouse_on = SM_MouseOpen() == 0;
}

static int AccelerateMouse(int val)
{
    if (val < 0)
        return -AccelerateMouse(-val);

    if (val > mouse_threshold)
    {
        return (int)((val - mouse_threshold) * mouse_acceleration + mouse_threshold);
    }
    else
    {
        return val;
    }
}

static void UpdateMouseButtonState(unsigned int button, boolean on)
{
    event_t event;

    // Turn bit representing this button on or off.

    if (on)
    {
        mouse_button_state |= (1 << button);
    }
    else
    {
        mouse_button_state &= ~(1 << button);
    }

    // Post an event with the new button state.

    event.type = ev_mouse;
    event.data1 = mouse_button_state;
    event.data2 = event.data3 = 0;
    D_PostEvent(&event);
}

static void MouseMoved(int dx, int dy)
{
    mouse_x += dx;
    mouse_y += dy;
}

static void MouseButton(int n, int pressed)
{
    static const int buttons[] = { 0, 1, 2, 5, 6 };

    UpdateMouseButtonState(buttons[n], pressed != 0);
}

static void MouseWheel(int clicks)
{
    if (clicks != 0)
    {
        UpdateMouseButtonState(clicks > 0 ? 3 : 4, true);
        UpdateMouseButtonState(clicks > 0 ? 3 : 4, false);
    }
}

void I_ReadMouse(void)
{
    event_t ev;
    int x, y;

    if (!mouse_on)
        return;

    mouse_x = mouse_y = 0;
    SM_PollMouseEvents(MouseMoved, MouseButton, MouseWheel);
    x = mouse_x;
    y = mouse_y;

    if (x != 0 || y != 0)
    {
        ev.type = ev_mouse;
        ev.data1 = mouse_button_state;
        ev.data2 = AccelerateMouse(x);

        if (!novert)
        {
            ev.data3 = -AccelerateMouse(y);
        }
        else
        {
            ev.data3 = 0;
        }

        D_PostEvent(&ev);
    }
}
