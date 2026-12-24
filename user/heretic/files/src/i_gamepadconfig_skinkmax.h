//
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
//      Skink Max: chocolate-setup's gamepad configurations
//      (i_gamepadconfig_skinkmax.c).
//

#ifndef __I_GAMEPADCONFIG_SKINKMAX__
#define __I_GAMEPADCONFIG_SKINKMAX__

#include <libskinkmax.h>

// The configuration for the gamepad, the modern one, the classic one or
// the classic one with four shoulder buttons, by what it has, as
// chocolate-setup's CalibrationEventCallback loads it

void I_LoadGamepadDefaults(SM_Pad *gamepad);

#endif
