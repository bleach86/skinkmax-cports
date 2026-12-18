/*
Omnispeak: A Commander Keen Reimplementation
Copyright (C) 2012 David Gow <david@ingeniumdigital.com>

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/

/* Skink Max: the input, from Linux itself (libskinkmax).
 *
 *   keyboard : the console's, its keycodes (K_MEDIUMRAW) turned back into
 *              the XT scancodes id_in_dos.c reads from the keyboard
 *              controller: Linux's keycodes below 89 are those, the
 *              extended keys the same with the 0xE0 prefix (special),
 *              and Pause, as the SDL backends have it, IN_SC_Pause
 *   joysticks: the first two event devices with X and Y and a pad's or
 *              joystick's buttons, as the SDL backends see a game
 *              controller: the first stick, or the d-pad over it, and
 *              the buttons in SDL's controller order (A, B, X, Y, Back,
 *              Guide, Start, the sticks' buttons, the shoulders)
 */

#include <linux/input.h>

#include "id_in.h"
#include "id_us.h"
#include <libskinkmax.h>

#define IN_SM_MAX_JOYSTICKS 2

/* Linux keycode -> XT scancode, bit 8 set for an extended key */
#define EXT(sc) (0x100 | (sc))
static const uint16_t in_sm_extended[KEY_COMPOSE + 1] = {
	[KEY_KPENTER] = EXT(0x1c),
	[KEY_RIGHTCTRL] = EXT(0x1d),
	[KEY_KPSLASH] = EXT(0x35),
	[KEY_SYSRQ] = EXT(0x37),
	[KEY_RIGHTALT] = EXT(0x38),
	[KEY_HOME] = EXT(0x47),
	[KEY_UP] = EXT(0x48),
	[KEY_PAGEUP] = EXT(0x49),
	[KEY_LEFT] = EXT(0x4b),
	[KEY_RIGHT] = EXT(0x4d),
	[KEY_END] = EXT(0x4f),
	[KEY_DOWN] = EXT(0x50),
	[KEY_PAGEDOWN] = EXT(0x51),
	[KEY_INSERT] = EXT(0x52),
	[KEY_DELETE] = EXT(0x53),
	[KEY_PAUSE] = IN_SC_Pause,
	[KEY_LEFTMETA] = EXT(0x5b),
	[KEY_RIGHTMETA] = EXT(0x5c),
	[KEY_COMPOSE] = EXT(0x5d),
};

static void IN_SM_Key(int code, int pressed)
{
	int sc;

	if (code <= KEY_F12)
		sc = code;
	else if (code <= KEY_COMPOSE && in_sm_extended[code])
		sc = in_sm_extended[code];
	else
		return;

	if (pressed)
		IN_HandleKeyDown((IN_ScanCode)(sc & 0xff), (sc & 0x100) != 0);
	else
		IN_HandleKeyUp((IN_ScanCode)(sc & 0xff), (sc & 0x100) != 0);
}

/* The pads */

/* SDL's game controller buttons, in its order */
static const uint16_t in_sm_buttonCodes[] = {
	BTN_SOUTH, BTN_EAST, BTN_WEST, BTN_NORTH, BTN_SELECT, BTN_MODE,
	BTN_START, BTN_THUMBL, BTN_THUMBR, BTN_TL, BTN_TR,
};
#define IN_SM_BUTTONS (int)(sizeof(in_sm_buttonCodes) / sizeof(in_sm_buttonCodes[0]))

static const char *in_sm_buttonNames[IN_SM_BUTTONS] = {
	"A", "B", "X", "Y", "Back", "Menu", "Start", "Left", "Right", "LB", "RB",
};

static SM_Pad *in_sm_joysticks[IN_SM_MAX_JOYSTICKS];
static int in_sm_numJoysticks;

static void IN_SM_FindJoysticks(void)
{
	while (in_sm_numJoysticks < IN_SM_MAX_JOYSTICKS)
	{
		SM_Pad *pad = SM_PadOpen(in_sm_numJoysticks);
		if (!pad)
			break;
		in_sm_joysticks[in_sm_numJoysticks++] = pad;
	}
}

static void IN_SM_PumpEvents()
{
	SM_PollKeyboard(IN_SM_Key);
	SM_PollPads();
}

static void IN_SM_WaitKey()
{
}

static void IN_SM_Startup(bool disableJoysticks)
{
	if (SM_ConsoleOpen() != 0)
		Quit("No console to run on");
	if (!disableJoysticks)
		IN_SM_FindJoysticks();
}

static void IN_SM_Shutdown()
{
	for (int i = 0; i < in_sm_numJoysticks; i++)
		SM_PadClose(in_sm_joysticks[i]);
	in_sm_numJoysticks = 0;
}

static bool IN_SM_StartJoy(int joystick)
{
	return joystick >= 0 && joystick < in_sm_numJoysticks;
}

static void IN_SM_StopJoy(int joystick)
{
	(void)joystick;
}

static bool IN_SM_JoyPresent(int joystick)
{
	return joystick >= 0 && joystick < in_sm_numJoysticks;
}

/* As id_in_sdl.c: the d-pad, if any, over the stick */
static void IN_SM_JoyGetAbs(int joystick, int *x, int *y)
{
	static const int HAT = 32000;
	int value_x = 0, value_y = 0;

	if (IN_SM_JoyPresent(joystick))
	{
		SM_Pad *pad = in_sm_joysticks[joystick];
		int hat = SM_PadHat(pad, 0);
		/* X and Y, every pad's, are its first two axes */
		value_x = SM_PadAxis(pad, 0);
		value_y = SM_PadAxis(pad, 1);
		if (hat & (SM_HAT_LEFT | SM_HAT_RIGHT))
			value_x = hat & SM_HAT_LEFT ? -HAT : HAT;
		if (hat & (SM_HAT_UP | SM_HAT_DOWN))
			value_y = hat & SM_HAT_UP ? -HAT : HAT;
	}
	if (x)
		*x = value_x;
	if (y)
		*y = value_y;
}

static uint16_t IN_SM_JoyGetButtons(int joystick)
{
	uint16_t buttons = 0;

	if (IN_SM_JoyPresent(joystick))
		for (int b = 0; b < IN_SM_BUTTONS; b++)
			if (SM_PadButtonHeld(in_sm_joysticks[joystick], in_sm_buttonCodes[b]))
				buttons |= 1 << b;
	return buttons;
}

static const char *IN_SM_JoyGetName(int joystick)
{
	return IN_SM_JoyPresent(joystick) ? SM_PadName(in_sm_joysticks[joystick]) : NULL;
}

static const char *IN_SM_JoyGetButtonName(int joystick, int index)
{
	(void)joystick;
	return (index >= 0 && index < IN_SM_BUTTONS) ? in_sm_buttonNames[index] : NULL;
}

IN_Backend in_sm_backend = {
	.startup = IN_SM_Startup,
	.shutdown = IN_SM_Shutdown,
	.pumpEvents = IN_SM_PumpEvents,
	.waitKey = IN_SM_WaitKey,
	.joyStart = IN_SM_StartJoy,
	.joyStop = IN_SM_StopJoy,
	.joyPresent = IN_SM_JoyPresent,
	.joyGetAbs = IN_SM_JoyGetAbs,
	.joyGetButtons = IN_SM_JoyGetButtons,
	.joyGetName = IN_SM_JoyGetName,
	.joyGetButtonName = IN_SM_JoyGetButtonName,
	.startTextInput = NULL,
	.stopTextInput = NULL,
	.joyAxisMin = -32768,
	.joyAxisMax = 32767,
	.supportsTextEvents = false,
};

IN_Backend *IN_Impl_GetBackend()
{
	return &in_sm_backend;
}
