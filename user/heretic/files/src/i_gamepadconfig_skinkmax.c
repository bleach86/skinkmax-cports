//
// Copyright(C) 2005-2014 Simon Howard
// Copyright(C) 2026 Skink Max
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
//      Skink Max: chocolate-setup's gamepad configuration
//      (setup/joystick.c's) for a SNES pad, on libskinkmax's pads, for
//      the setup and for the game to load when no gamepad has been set
//      up. Its others are for pads with triggers and two sticks, which
//      it tells by the buttons and axes they say they have. The MiSTer
//      doesn't say what a pad has, so all of them say they have
//      everything, and only this one works on every pad. The setup
//      changes it.
//

#include <string.h>

#include <libskinkmax.h>

#include "doomtype.h"
#include "i_gamepadconfig_skinkmax.h"
#include "i_joystick.h"
#include "m_config.h"
#include "m_controls.h"
#include "m_misc.h"

typedef struct
{
    const char *name;  // Config file name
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
    {"joystick_look_axis",         -1},
    {"joystick_look_invert",       0},
    {"joyb_fire",                  -1},
    {"joyb_use",                   -1},
    {"joyb_strafe",                -1},
    {"joyb_speed",                 -1},
    {"joyb_strafeleft",            -1},
    {"joyb_straferight",           -1},
    {"joyb_prevweapon",            -1},
    {"joyb_nextweapon",            -1},
    {"joyb_jump",                  -1},
    {"joyb_menu_activate",         -1},
    {"joyb_toggle_automap",        -1},
    {"joyb_useartifact",           -1},
    {"joyb_invleft",               -1},
    {"joyb_invright",              -1},
    {"joyb_flyup",                 -1},
    {"joyb_flydown",               -1},
    {"joyb_flycenter",             -1},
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
    {"joystick_physical_button10",  10},
    {"joystick_physical_button11",  11},
    {"joystick_physical_button12",  12},
    {"joystick_physical_button13",  13},
    {"joystick_physical_button14",  14},
    {"joystick_physical_button15",  15},
    {"joystick_physical_button16",  16},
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
    {"joyb_toggle_automap", SM_CONTROLLER_BACK},       // SNES Select
    {NULL, 0},
};

// Load a configuration set.
static void LoadConfigurationSet(const joystick_config_t *configs)
{
    const joystick_config_t *config;
    char name[32];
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
        // Skink Max: by its variable, the game's and the setup's own
        if (M_StringStartsWith(config->name, "joyb_") && config->value >= 0)
        {
            M_snprintf(name, sizeof(name), "joystick_physical_button%i",
                       button);
            M_snprintf(buf, sizeof(buf), "%i", config->value);
            M_SetVariable(name, buf);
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

void I_LoadGamepadDefaults(SM_Pad *gamepad)
{
    (void)gamepad;
    LoadConfigurationSet(empty_defaults);
    LoadConfigurationSet(classic_gamepad);
}
