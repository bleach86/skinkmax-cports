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
//      Skink Max: fbDOOM's i_joystick.c (Chocolate Doom's SDL joystick
//      code, which fbDOOM leaves out), on libskinkmax's first gamepad as
//      SDL's game controller, in place of SDL's joystick: its buttons and
//      axes numbered as SDL's game controller numbers them
//      (SM_CONTROLLER_*), as Chocolate Doom 3.1.1's gamepad code has
//      them, the triggers too. With no setup program here, a
//      configuration file that hasn't picked a pad (joystick_index -1,
//      the default) gets the first gamepad, set up as Chocolate Doom
//      3.1.1's chocolate-setup sets one up (setup/joystick.c), less what
//      fbDOOM's Doom lacks. use_joystick 0 then turns it off.
//

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <libskinkmax.h>

#include "doomtype.h"
#include "d_event.h"
#include "i_joystick.h"
#include "i_system.h"

#include "m_config.h"
#include "m_controls.h"
#include "m_misc.h"

// When an axis is within the dead zone, it is set to zero.
// This is 5% of the full range:

#define DEAD_ZONE (32768 / 3)

// Chocolate Doom 3.1.1's (i_joystick.h): the triggers as buttons, after
// SDL 2's SDL_CONTROLLER_BUTTON_MAX (21), and when they count as pressed

enum
{
    GAMEPAD_BUTTON_TRIGGERLEFT = 21,
    GAMEPAD_BUTTON_TRIGGERRIGHT,
};

#define TRIGGER_THRESHOLD (30 * 32767 / 255)

// Max allowed number of virtual mappings. Chosen to be less than joybspeed
// autorun value.
#define MAX_VIRTUAL_BUTTONS 20

static SM_Pad *gamepad = NULL;

// Configuration variables:

// Standard default.cfg Joystick enable/disable

static int usejoystick = 0;

// Joystick to use, as an SDL joystick index:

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

// Virtual to physical button joystick button mapping. By default this
// is a straight mapping.
static int joystick_physical_buttons[NUM_VIRTUAL_BUTTONS] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9
};

// Chocolate Doom 3.1.1's setup/joystick.c, Doom's settings

typedef struct
{
    char *name;  // Config file name
    int value;
} joystick_config_t;

static const joystick_config_t empty_defaults[] =
{
    {"joystick_x_axis",            -1},
    {"joystick_x_invert",          0},
    {"joystick_y_axis",            -1},
    {"joystick_y_invert",          0},
    {"joystick_strafe_axis",       -1},
    {"joystick_strafe_invert",     0},
    {"joyb_fire",                  -1},
    {"joyb_use",                   -1},
    {"joyb_strafe",                -1},
    {"joyb_speed",                 -1},
    {"joyb_strafeleft",            -1},
    {"joyb_straferight",           -1},
    {"joyb_prevweapon",            -1},
    {"joyb_nextweapon",            -1},
    {"joyb_menu_activate",         -1},
    {"joystick_physical_button0",  0},
    {"joystick_physical_button1",  1},
    {"joystick_physical_button2",  2},
    {"joystick_physical_button3",  3},
    {"joystick_physical_button4",  4},
    {"joystick_physical_button5",  5},
    {"joystick_physical_button6",  6},
    {"joystick_physical_button7",  7},
    {"joystick_physical_button8",  8},
    {"joystick_physical_button9",  9},
    {NULL, 0},
};

// Based on Unity Doom mapping
static const joystick_config_t modern_gamepad[] =
{
    {"joystick_x_axis", SM_CONTROLLER_RIGHTX},
    {"joystick_y_axis", SM_CONTROLLER_LEFTY},
    {"joystick_strafe_axis", SM_CONTROLLER_LEFTX},
    {"joyb_fire", GAMEPAD_BUTTON_TRIGGERRIGHT},
    {"joyb_speed", GAMEPAD_BUTTON_TRIGGERLEFT},
    {"joyb_use", SM_CONTROLLER_B},
    {"joyb_prevweapon", SM_CONTROLLER_LEFTSHOULDER},
    {"joyb_nextweapon", SM_CONTROLLER_RIGHTSHOULDER},
    {"joyb_menu_activate", SM_CONTROLLER_START},
    {NULL, 0},
};

// Based on the SNES Doom mapping
static const joystick_config_t classic_gamepad[] =
{
    {"joystick_x_axis", SM_CONTROLLER_LEFTX},
    {"joystick_y_axis", SM_CONTROLLER_LEFTY},
    {"joyb_fire", SM_CONTROLLER_X},                    // SNES Y
    {"joyb_speed", SM_CONTROLLER_A},                   // SNES B
    {"joyb_use", SM_CONTROLLER_B},                     // SNES A
    {"joyb_strafeleft", SM_CONTROLLER_LEFTSHOULDER},   // SNES L
    {"joyb_straferight", SM_CONTROLLER_RIGHTSHOULDER}, // SNES R
    {"joyb_nextweapon", SM_CONTROLLER_Y},              // SNES X
    {"joyb_menu_activate", SM_CONTROLLER_START},       // SNES Start
    {NULL, 0},
};

// SNES Doom mapping with extra shoulder buttons
static const joystick_config_t classic_gamepad_plus[] =
{
    {"joystick_x_axis", SM_CONTROLLER_LEFTX},
    {"joystick_y_axis", SM_CONTROLLER_LEFTY},
    {"joyb_fire", SM_CONTROLLER_X},                    // SNES Y
    {"joyb_speed", SM_CONTROLLER_A},                   // SNES B
    {"joyb_use", SM_CONTROLLER_B},                     // SNES A
    {"joyb_strafeleft", SM_CONTROLLER_LEFTSHOULDER},   // L1
    {"joyb_straferight", SM_CONTROLLER_RIGHTSHOULDER}, // R1
    {"joyb_prevweapon", GAMEPAD_BUTTON_TRIGGERLEFT},   // L2
    {"joyb_nextweapon", GAMEPAD_BUTTON_TRIGGERRIGHT},  // R2
    {"joyb_menu_activate", SM_CONTROLLER_START},       // SNES Start
    {NULL, 0},
};

// Load a configuration set.
static void LoadConfigurationSet(const joystick_config_t *configs)
{
    const joystick_config_t *config;
    char buf[10];
    int button;
    int i;

    button = 0;

    for (i = 0; configs[i].name != NULL; ++i)
    {
        config = &configs[i];

        // Don't overwrite autorun if it is set.
        if (!strcmp(config->name, "joyb_speed") &&
            joybspeed >= MAX_VIRTUAL_BUTTONS)
        {
            continue;
        }

        // For buttons, set the virtual button mapping as well.
        if (M_StringStartsWith(config->name, "joyb_") && config->value >= 0)
        {
            joystick_physical_buttons[button] = config->value;
            M_snprintf(buf, sizeof(buf), "%i", button);
            M_SetVariable(config->name, buf);
            ++button;
        }
        else
        {
            M_snprintf(buf, sizeof(buf), "%i", config->value);
            M_SetVariable(config->name, buf);
        }
    }
}

// What SDL's mapping string for the pad names (sdl2.c's
// SDL_GameControllerMapping, libskinkmax-sdl): a button, an axis, or a
// trigger as either

static boolean HasAxis(int code)
{
    int i;

    for (i = 0; i < SM_PadNumAxes(gamepad); ++i)
    {
        if (SM_PadAxisCode(gamepad, i) == code)
        {
            return true;
        }
    }

    return false;
}

static boolean HasButton(int button)
{
    return SM_PadHasButton(gamepad, SM_ControllerButtonCode(button));
}

static boolean HasTrigger(int axis)
{
    return HasAxis(SM_ControllerAxisCode(axis))
        || SM_PadHasButton(gamepad, SM_ControllerTriggerCode(axis));
}

static void GetGamepadDefaultConfig(void)
{
    boolean have_four_shoulder, have_dual_sticks;

    have_four_shoulder =
        HasButton(SM_CONTROLLER_LEFTSHOULDER) &&
        HasButton(SM_CONTROLLER_RIGHTSHOULDER) &&
        HasTrigger(SM_CONTROLLER_TRIGGERLEFT) &&
        HasTrigger(SM_CONTROLLER_TRIGGERRIGHT);
    have_dual_sticks = HasAxis(SM_ControllerAxisCode(SM_CONTROLLER_LEFTX))
                    && HasAxis(SM_ControllerAxisCode(SM_CONTROLLER_RIGHTX));

    LoadConfigurationSet(empty_defaults);

    if (have_four_shoulder && have_dual_sticks)
    {
        LoadConfigurationSet(modern_gamepad);
    }
    else if (have_four_shoulder)
    {
        LoadConfigurationSet(classic_gamepad_plus);
    }
    else
    {
        LoadConfigurationSet(classic_gamepad);
    }
}

void I_ShutdownJoystick(void)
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

void I_InitJoystick(void)
{
    if (joystick_index < 0)
    {
        int index = FindFirstGamepad();

        if (index < 0)
        {
            return;
        }

        joystick_index = index;
        usejoystick = 1;
        GetGamepadDefaultConfig();
        I_ShutdownJoystick();
    }

    if (!usejoystick)
    {
        return;
    }

    // The one at the previously-used index, or a different one

    if (joystick_index >= SM_PadCount()
     || (gamepad = OpenGamepad(joystick_index)) == NULL)
    {
        joystick_index = FindFirstGamepad();
    }

    if (gamepad == NULL)
    {
        printf("I_InitJoystick: No gamepad found.\n");
        return;
    }

    // Initialized okay!

    printf("I_InitJoystick: %s\n", SM_PadName(gamepad));

    I_AtExit(I_ShutdownJoystick, true);
}

// Get the state of the given virtual button.

static int ReadButtonState(int vbutton)
{
    int physbutton;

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
            return SM_PadControllerAxis(gamepad, SM_CONTROLLER_TRIGGERLEFT)
                 > TRIGGER_THRESHOLD;

        case GAMEPAD_BUTTON_TRIGGERRIGHT:
            return SM_PadControllerAxis(gamepad, SM_CONTROLLER_TRIGGERRIGHT)
                 > TRIGGER_THRESHOLD;

        default:
            return SM_PadControllerButton(gamepad, physbutton);
    }
}

// Get a bitmask of all currently-pressed buttons

static int GetButtonsState(void)
{
    int i;
    int result;

    result = 0;

    for (i = 0; i < MAX_VIRTUAL_BUTTONS; ++i)
    {
        if (ReadButtonState(i))
        {
            result |= 1 << i;
        }
    }

    return result;
}

// Read the state of an axis, inverting if necessary.

static int GetAxisState(int axis, int invert)
{
    int result;

    // Axis -1 means disabled.

    if (axis < 0 || axis >= SM_CONTROLLER_AXES)
    {
        return 0;
    }

    result = SM_PadControllerAxis(gamepad, axis);

    if (result < DEAD_ZONE && result > -DEAD_ZONE)
    {
        result = 0;
    }

    if (invert)
    {
        result = -result;
    }

    return result;
}

void I_UpdateJoystick(void)
{
    if (gamepad != NULL)
    {
        event_t ev;

        SM_PadPoll(gamepad, NULL, NULL);

        ev.type = ev_joystick;
        ev.data1 = GetButtonsState();
        ev.data2 = GetAxisState(joystick_x_axis, joystick_x_invert);
        ev.data3 = GetAxisState(joystick_y_axis, joystick_y_invert);
        ev.data4 = GetAxisState(joystick_strafe_axis, joystick_strafe_invert);

        D_PostEvent(&ev);
    }
}

void I_BindJoystickVariables(void)
{
    int i;

    M_BindVariable("use_joystick",          &usejoystick);
    M_BindVariable("joystick_index",        &joystick_index);
    M_BindVariable("joystick_x_axis",       &joystick_x_axis);
    M_BindVariable("joystick_y_axis",       &joystick_y_axis);
    M_BindVariable("joystick_strafe_axis",  &joystick_strafe_axis);
    M_BindVariable("joystick_x_invert",     &joystick_x_invert);
    M_BindVariable("joystick_y_invert",     &joystick_y_invert);
    M_BindVariable("joystick_strafe_invert",&joystick_strafe_invert);

    for (i = 0; i < NUM_VIRTUAL_BUTTONS; ++i)
    {
        char name[32];
        M_snprintf(name, sizeof(name), "joystick_physical_button%i", i);
        M_BindVariable(name, &joystick_physical_buttons[i]);
    }
}
