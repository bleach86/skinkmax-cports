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
//       Gamepad code.
//
//      Skink Max: Chocolate Doom 3.1.1's i_joystick.c, its gamepad half,
//      on libskinkmax's pads as SDL's game controllers (SM_CONTROLLER_*
//      numbers them as SDL does), in place of SDL's. With no setup
//      program here, a configuration file that hasn't picked a pad
//      (joystick_index -1, the default) gets the first gamepad, set up
//      as chocolate-setup's gamepad configuration sets it up
//      (setup/joystick.c). use_joystick 0 then turns it off.
//


#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <libskinkmax.h>

#include "doomtype.h"
#include "d_event.h"
#include "i_gamepadconfig_skinkmax.h"
#include "i_joystick.h"
#include "i_system.h"

#include "m_config.h"
#include "m_controls.h"
#include "m_fixed.h"
#include "m_misc.h"

static SM_Pad *gamepad = NULL;

// Configuration variables:

// Standard default.cfg Joystick enable/disable

static int usejoystick = 0;

// Use SDL_gamecontroller interface for the selected device
static int use_gamepad = 0;

// SDL_GameControllerType of gamepad
static int gamepad_type = 0;

// SDL GUID and index of the joystick to use.
static char *joystick_guid = "";
static int joystick_index = -1;

// Which joystick axis to use for horizontal movement, and whether to
// invert the direction:

static int joystick_x_axis = 0;
static int joystick_x_invert = 0;

// Which joystick axis to use for vertical movement, and whether to
// invert the direction:

static int joystick_y_axis = 1;
static int joystick_y_invert = 0;

// Which joystick axis to use for strafing?

static int joystick_strafe_axis = -1;
static int joystick_strafe_invert = 0;

// Which joystick axis to use for looking?

static int joystick_look_axis = -1;
static int joystick_look_invert = 0;

// Configurable dead zone for each axis, specified as a percentage of the axis
// max value.
static int joystick_x_dead_zone = 33;
static int joystick_y_dead_zone = 33;
static int joystick_strafe_dead_zone = 33;
static int joystick_look_dead_zone = 33;

int use_analog = 0;

int joystick_turn_sensitivity = 10;
int joystick_move_sensitivity = 10;
int joystick_look_sensitivity = 10;

// Virtual to physical button joystick button mapping. By default this
// is a straight mapping.
static int joystick_physical_buttons[NUM_VIRTUAL_BUTTONS] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
};

void I_ShutdownGamepad(void)
{
    if (gamepad != NULL)
    {
        SM_PadClose(gamepad);
        gamepad = NULL;
    }
}

// Pad index, if it's a gamepad, or NULL

static SM_Pad *OpenGamepad(int index)
{
    SM_Pad *pad = SM_PadOpen(index);

    if (pad != NULL && !SM_PadIsController(pad))
    {
        SM_PadClose(pad);
        pad = NULL;
    }

    return pad;
}

static int FindFirstGamepad(void)
{
    int i;

    for (i = 0; i < SM_PadCount(); ++i)
    {
        if ((gamepad = OpenGamepad(i)) != NULL)
        {
            return i;
        }
    }

    return -1;
}

// The one at the previously-used index, or a different one

static int DeviceIndexGamepad(void)
{
    if (joystick_index >= 0 && joystick_index < SM_PadCount()
     && (gamepad = OpenGamepad(joystick_index)) != NULL)
    {
        return joystick_index;
    }

    return FindFirstGamepad();
}

void I_InitGamepad(void)
{
    int index;

    index = DeviceIndexGamepad();

    if (index < 0)
    {
        printf("I_InitGamepad: No gamepad found.\n");
        return;
    }

    joystick_index = index;

    printf("I_InitGamepad: %s\n", SM_PadName(gamepad));
    I_AtExit(I_ShutdownGamepad, true);
}

static int GetTriggerStateGamepad(int trigger)
{
    return (SM_PadControllerAxis(gamepad, trigger) > TRIGGER_THRESHOLD);
}

// Get the state of the given virtual button.

static int ReadButtonStateGamepad(int vbutton)
{
    int physbutton, state;

    // Map from virtual button to physical (SDL) button.
    if (vbutton < NUM_VIRTUAL_BUTTONS)
    {
        physbutton = joystick_physical_buttons[vbutton];
    }
    else
    {
        physbutton = vbutton;
    }

    switch (physbutton)
    {
        case GAMEPAD_BUTTON_TRIGGERLEFT:
            state = GetTriggerStateGamepad(SM_CONTROLLER_TRIGGERLEFT);
            break;

        case GAMEPAD_BUTTON_TRIGGERRIGHT:
            state = GetTriggerStateGamepad(SM_CONTROLLER_TRIGGERRIGHT);
            break;

        default:
            state = SM_PadControllerButton(gamepad, physbutton);
            break;
    }

    return state;
}

// Get a bitmask of all currently-pressed buttons

static int GetButtonsStateGamepad(void)
{
    int i;
    int result = 0;

    for (i = 0; i < MAX_VIRTUAL_BUTTONS; ++i)
    {
        if (ReadButtonStateGamepad(i))
        {
            result |= 1u << i;
        }
    }

    return result;
}

// Read the state of an axis, inverting if necessary.

static int GetAxisStateGamepad(const int *axis_values, int axis, int invert,
                               int dead_zone)
{
    int result;

    // Axis -1 means disabled.

    if (axis < 0)
    {
        return 0;
    }

    // Dead zone is expressed as percentage of axis max value
    dead_zone = 32768 * dead_zone / 100;

    result = axis_values[axis];

    if (result < dead_zone && result > -dead_zone)
    {
        return 0;
    }

    if (invert)
    {
        result = -result;
    }

    result *= FRACUNIT / 32768; // Want FXP number between -1 and 1

    return result;
}

#define DIRECTION_DEADZONE (50 * 32768 / 100)

static int GetDirectionalInputGamepad(const int *axis_values)
{
    int value;
    int dpad = JOY_DIR_NONE;
    int leftstick = JOY_DIR_NONE;
    int rightstick = JOY_DIR_NONE;

    // Dpad.
    if (SM_PadControllerButton(gamepad, SM_CONTROLLER_DPAD_UP))
    {
        dpad |=  JOY_DIR_UP;
    }

    if (SM_PadControllerButton(gamepad, SM_CONTROLLER_DPAD_DOWN))
    {
        dpad |=  JOY_DIR_DOWN;
    }

    if (SM_PadControllerButton(gamepad, SM_CONTROLLER_DPAD_LEFT))
    {
        dpad |=  JOY_DIR_LEFT;
    }

    if (SM_PadControllerButton(gamepad, SM_CONTROLLER_DPAD_RIGHT))
    {
        dpad |= JOY_DIR_RIGHT;
    }

    // Left stick.
    value = axis_values[SM_CONTROLLER_LEFTY];

    if (value > DIRECTION_DEADZONE || value < -DIRECTION_DEADZONE)
    {
        if (value > 0)
        {
            leftstick |= JOY_DIR_DOWN;
        }
        else
        {
            leftstick |= JOY_DIR_UP;
        }
    }

    value = axis_values[SM_CONTROLLER_LEFTX];

    if (value > DIRECTION_DEADZONE || value < -DIRECTION_DEADZONE)
    {
        if (value > 0)
        {
            leftstick |= JOY_DIR_RIGHT;
        }
        else
        {
            leftstick |= JOY_DIR_LEFT;
        }
    }

    // Right stick.
    value = axis_values[SM_CONTROLLER_RIGHTX];

    if (value > DIRECTION_DEADZONE || value < -DIRECTION_DEADZONE)
    {
        if (value > 0)
        {
            rightstick |= JOY_DIR_RIGHT;
        }
        else
        {
            rightstick |= JOY_DIR_LEFT;
        }
    }

    value = axis_values[SM_CONTROLLER_RIGHTY];

    if (value > DIRECTION_DEADZONE || value < -DIRECTION_DEADZONE)
    {
        if (value > 0)
        {
            rightstick |= JOY_DIR_DOWN;
        }
        else
        {
            rightstick |= JOY_DIR_UP;
        }
    }

    return ((dpad << DPAD_SHIFT) | (leftstick << LSTICK_SHIFT) |
            (rightstick << RSTICK_SHIFT));
}

void I_UpdateGamepad(void)
{
    if (gamepad != NULL)
    {
        event_t ev;
        int axis_values[SM_CONTROLLER_AXES];

        SM_PadPoll(gamepad, NULL, NULL);

        axis_values[SM_CONTROLLER_LEFTX] =
            SM_PadControllerAxis(gamepad, SM_CONTROLLER_LEFTX);

        axis_values[SM_CONTROLLER_LEFTY] =
            SM_PadControllerAxis(gamepad, SM_CONTROLLER_LEFTY);

        axis_values[SM_CONTROLLER_RIGHTX] =
            SM_PadControllerAxis(gamepad, SM_CONTROLLER_RIGHTX);

        axis_values[SM_CONTROLLER_RIGHTY] =
            SM_PadControllerAxis(gamepad, SM_CONTROLLER_RIGHTY);

        ev.type = ev_joystick;
        ev.data1 = GetButtonsStateGamepad();
        ev.data2 = GetAxisStateGamepad(axis_values, joystick_x_axis,
                                       joystick_x_invert, joystick_x_dead_zone);
        ev.data3 = GetAxisStateGamepad(axis_values, joystick_y_axis,
                                       joystick_y_invert, joystick_y_dead_zone);
        ev.data4 = GetAxisStateGamepad(axis_values, joystick_strafe_axis,
                                       joystick_strafe_invert,
                                       joystick_strafe_dead_zone);
        ev.data5 = GetAxisStateGamepad(axis_values, joystick_look_axis,
                                       joystick_look_invert,
                                       joystick_look_dead_zone);
        ev.data6 = GetDirectionalInputGamepad(axis_values);

        D_PostEvent(&ev);
    }
}

void I_ShutdownJoystick(void)
{
}

// Skink Max: a pad that isn't a gamepad (SDL's plain joystick, set up
// by its axes and buttons in chocolate-setup) isn't read; a
// configuration file that hasn't picked one gets the first gamepad, set
// up as chocolate-setup's CalibrationEventCallback sets one up

void I_InitJoystick(void)
{
    if (joystick_index < 0)
    {
        if (FindFirstGamepad() < 0)
        {
            return;
        }

        usejoystick = 1;
        use_gamepad = 1;
        I_LoadGamepadDefaults(gamepad);
        I_ShutdownGamepad();
    }

    if (!usejoystick || !use_gamepad)
    {
        return;
    }

    I_InitGamepad();
}

void I_UpdateJoystick(void)
{
    if (use_gamepad)
    {
        I_UpdateGamepad();
        return;
    }
}

void I_BindJoystickVariables(void)
{
    int i;

    M_BindIntVariable("use_joystick",          &usejoystick);
    M_BindIntVariable("use_gamepad",           &use_gamepad);
    M_BindIntVariable("gamepad_type",          &gamepad_type);
    M_BindStringVariable("joystick_guid",      &joystick_guid);
    M_BindIntVariable("joystick_index",        &joystick_index);
    M_BindIntVariable("joystick_x_axis",       &joystick_x_axis);
    M_BindIntVariable("joystick_y_axis",       &joystick_y_axis);
    M_BindIntVariable("joystick_strafe_axis",  &joystick_strafe_axis);
    M_BindIntVariable("joystick_x_invert",     &joystick_x_invert);
    M_BindIntVariable("joystick_y_invert",     &joystick_y_invert);
    M_BindIntVariable("joystick_strafe_invert",&joystick_strafe_invert);
    M_BindIntVariable("joystick_look_axis",    &joystick_look_axis);
    M_BindIntVariable("joystick_look_invert",  &joystick_look_invert);
    M_BindIntVariable("joystick_x_dead_zone", &joystick_x_dead_zone);
    M_BindIntVariable("joystick_y_dead_zone", &joystick_y_dead_zone);
    M_BindIntVariable("joystick_strafe_dead_zone", &joystick_strafe_dead_zone);
    M_BindIntVariable("joystick_look_dead_zone", &joystick_look_dead_zone);
    M_BindIntVariable("use_analog", &use_analog);
    M_BindIntVariable("joystick_turn_sensitivity", &joystick_turn_sensitivity);
    M_BindIntVariable("joystick_move_sensitivity", &joystick_move_sensitivity);
    M_BindIntVariable("joystick_look_sensitivity", &joystick_look_sensitivity);

    for (i = 0; i < NUM_VIRTUAL_BUTTONS; ++i)
    {
        char name[32];
        M_snprintf(name, sizeof(name), "joystick_physical_button%i", i);
        M_BindIntVariable(name, &joystick_physical_buttons[i]);
    }
}
