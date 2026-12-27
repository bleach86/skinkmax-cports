/*
 * libskinkmax: pads and joysticks, from the event devices. See
 * libskinkmax.h. As Wolf4SDL's Skink Max port had it (its SDL stand-in's
 * joysticks), numbered as SDL's Linux driver numbers them: the axes by
 * code with the hats' pairs taken out, the buttons from BTN_JOYSTICK up,
 * then those from BTN_MISC up to it. But for the triggers' buttons
 * (BTN_TL2, BTN_TR2), which come last: Skink Max's pads got them with the
 * core's version 3, and by code they'd sit before Select and Start, whose
 * numbers games and their saved settings already have.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#define _GNU_SOURCE

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/input.h>

#include "libskinkmax.h"

#define MAX_PADS 4
#define MAX_AXES 16
#define MAX_BUTTONS 32
#define MAX_HATS 4

struct SM_Pad
{
	int fd;
	int index;
	char name[64];
	int naxes, nbuttons, nhats;
	unsigned short axis_code[MAX_AXES];
	struct input_absinfo axis_info[MAX_AXES];
	short axis[MAX_AXES];
	unsigned short button_code[MAX_BUTTONS];
	unsigned char button[MAX_BUTTONS];
	int hat_xy[MAX_HATS][2]; /* -1, 0 or 1 */
};

static char pad_path[MAX_PADS][32];
static int pad_count = -1;
static SM_Pad *pad_open[MAX_PADS];

#define BITS(n) ((n) / (8 * sizeof(long)) + 1)

/* A pad or joystick: X and Y axes, and buttons of a joystick's or a
 * pad's */
static int is_pad(int fd)
{
	unsigned long abs[BITS(ABS_MAX)] = { 0 }, key[BITS(KEY_MAX)] = { 0 };
	int code;

	if (ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(abs)), abs) < 0 ||
		ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(key)), key) < 0 ||
		!SM_HasBit(abs, ABS_X) || !SM_HasBit(abs, ABS_Y))
		return 0;
	for (code = BTN_JOYSTICK; code < BTN_DIGI; code++)
	{
		if (SM_HasBit(key, code))
			return 1;
	}
	return 0;
}

int SM_PadCount(void)
{
	char paths[64][32];
	int n, i, fd;

	if (pad_count >= 0)
		return pad_count;
	pad_count = 0;
	n = SM_EventPaths(paths, 64);
	for (i = 0; i < n && pad_count < MAX_PADS; i++)
	{
		fd = open(paths[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0)
			continue;
		if (is_pad(fd))
			strcpy(pad_path[pad_count++], paths[i]);
		close(fd);
	}
	return pad_count;
}

static short axis_value(const struct input_absinfo *a, int v)
{
	long span = (long)a->maximum - a->minimum;
	long centre = ((long)a->maximum + a->minimum) / 2;
	long scaled;

	if (span <= 0)
		return 0;
	if (v > centre - a->flat && v < centre + a->flat)
		return 0;
	scaled = ((long)(v - a->minimum) * 65535) / span - 32768;
	if (scaled < -32768)
		scaled = -32768;
	if (scaled > 32767)
		scaled = 32767;
	return (short)scaled;
}

SM_Pad *SM_PadOpen(int index)
{
	unsigned long abs[BITS(ABS_MAX)] = { 0 }, key[BITS(KEY_MAX)] = { 0 };
	SM_Pad *p;
	int code;

	if (index < 0 || index >= SM_PadCount())
		return NULL;
	if (pad_open[index])
		return pad_open[index];
	p = calloc(1, sizeof(*p));
	if (!p)
		return NULL;
	p->index = index;
	p->fd = open(pad_path[index], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (p->fd < 0)
	{
		free(p);
		return NULL;
	}
	if (ioctl(p->fd, EVIOCGNAME(sizeof(p->name) - 1), p->name) < 0)
		strcpy(p->name, "joystick");
	ioctl(p->fd, EVIOCGBIT(EV_ABS, sizeof(abs)), abs);
	ioctl(p->fd, EVIOCGBIT(EV_KEY, sizeof(key)), key);

	for (code = 0; code < ABS_MISC && p->naxes < MAX_AXES; code++)
	{
		if (code >= ABS_HAT0X && code <= ABS_HAT3Y)
			continue;
		if (!SM_HasBit(abs, code))
			continue;
		p->axis_code[p->naxes] = (unsigned short)code;
		ioctl(p->fd, EVIOCGABS(code), &p->axis_info[p->naxes]);
		p->axis[p->naxes] =
			axis_value(&p->axis_info[p->naxes], p->axis_info[p->naxes].value);
		p->naxes++;
	}
	for (code = ABS_HAT0X; code <= ABS_HAT3Y; code += 2)
	{
		if (SM_HasBit(abs, code) && SM_HasBit(abs, code + 1))
			p->nhats = (code - ABS_HAT0X) / 2 + 1;
	}
	for (code = BTN_JOYSTICK; code < KEY_MAX && p->nbuttons < MAX_BUTTONS;
		 code++)
	{
		if (code == BTN_TL2 || code == BTN_TR2)
			continue;
		if (SM_HasBit(key, code))
			p->button_code[p->nbuttons++] = (unsigned short)code;
	}
	for (code = BTN_MISC; code < BTN_JOYSTICK && p->nbuttons < MAX_BUTTONS;
		 code++)
	{
		if (SM_HasBit(key, code))
			p->button_code[p->nbuttons++] = (unsigned short)code;
	}
	for (code = BTN_TL2; code <= BTN_TR2 && p->nbuttons < MAX_BUTTONS; code++)
	{
		if (SM_HasBit(key, code))
			p->button_code[p->nbuttons++] = (unsigned short)code;
	}
	pad_open[index] = p;
	return p;
}

void SM_PadClose(SM_Pad *pad)
{
	if (!pad)
		return;
	pad_open[pad->index] = NULL;
	close(pad->fd);
	free(pad);
}

const char *SM_PadName(const SM_Pad *pad)
{
	return pad ? pad->name : "";
}

int SM_PadNumAxes(const SM_Pad *pad)
{
	return pad ? pad->naxes : 0;
}

int SM_PadNumHats(const SM_Pad *pad)
{
	return pad ? pad->nhats : 0;
}

int SM_PadNumButtons(const SM_Pad *pad)
{
	return pad ? pad->nbuttons : 0;
}

int SM_PadAxisCode(const SM_Pad *pad, int i)
{
	if (!pad || i < 0 || i >= pad->naxes)
		return -1;
	return pad->axis_code[i];
}

int SM_PadButtonCode(const SM_Pad *pad, int i)
{
	if (!pad || i < 0 || i >= pad->nbuttons)
		return -1;
	return pad->button_code[i];
}

int SM_PadAxis(const SM_Pad *pad, int i)
{
	if (!pad || i < 0 || i >= pad->naxes)
		return 0;
	return pad->axis[i];
}

int SM_PadButton(const SM_Pad *pad, int i)
{
	if (!pad || i < 0 || i >= pad->nbuttons)
		return 0;
	return pad->button[i];
}

int SM_PadHat(const SM_Pad *pad, int i)
{
	int v = SM_HAT_CENTERED;

	if (!pad || i < 0 || i >= pad->nhats)
		return v;
	if (pad->hat_xy[i][0] < 0)
		v |= SM_HAT_LEFT;
	if (pad->hat_xy[i][0] > 0)
		v |= SM_HAT_RIGHT;
	if (pad->hat_xy[i][1] < 0)
		v |= SM_HAT_UP;
	if (pad->hat_xy[i][1] > 0)
		v |= SM_HAT_DOWN;
	return v;
}

int SM_PadHasButton(const SM_Pad *pad, int code)
{
	int k;

	for (k = 0; pad && k < pad->nbuttons; k++)
	{
		if (pad->button_code[k] == code)
			return 1;
	}
	return 0;
}

int SM_PadButtonHeld(const SM_Pad *pad, int code)
{
	int k;

	for (k = 0; pad && k < pad->nbuttons; k++)
	{
		if (pad->button_code[k] == code)
			return pad->button[k];
	}
	return 0;
}

int SM_PadFd(const SM_Pad *pad)
{
	return pad ? pad->fd : -1;
}

void SM_PadPoll(SM_Pad *pad,
				void (*event)(SM_Pad *pad, int type, int code, int value,
							  void *user),
				void *user)
{
	struct input_event ie[32];
	ssize_t got, i;
	int k;

	if (!pad)
		return;
	while ((got = read(pad->fd, ie, sizeof(ie))) >= (ssize_t)sizeof(ie[0]))
	{
		for (i = 0; i < got / (ssize_t)sizeof(ie[0]); i++)
		{
			int code = ie[i].code, v = ie[i].value;

			if (ie[i].type == EV_ABS && code >= ABS_HAT0X && code <= ABS_HAT3Y)
			{
				int hat = (code - ABS_HAT0X) / 2;
				int *xy = &pad->hat_xy[hat][(code - ABS_HAT0X) & 1];

				v = v < 0 ? -1 : v > 0 ? 1 : 0;
				if (*xy != v)
				{
					*xy = v;
					if (event)
						event(pad, EV_ABS, code, v, user);
				}
			}
			else if (ie[i].type == EV_ABS)
			{
				for (k = 0; k < pad->naxes; k++)
				{
					short a;

					if (pad->axis_code[k] != code)
						continue;
					a = axis_value(&pad->axis_info[k], v);
					if (pad->axis[k] != a)
					{
						pad->axis[k] = a;
						if (event)
							event(pad, EV_ABS, code, a, user);
					}
				}
			}
			else if (ie[i].type == EV_KEY && v != 2)
			{
				for (k = 0; k < pad->nbuttons; k++)
				{
					if (pad->button_code[k] != code)
						continue;
					if (pad->button[k] != (v != 0))
					{
						pad->button[k] = v != 0;
						if (event)
							event(pad, EV_KEY, code, v != 0, user);
					}
				}
			}
		}
	}
}

void SM_PollPads(void)
{
	int i;

	for (i = 0; i < MAX_PADS; i++)
	{
		if (pad_open[i])
			SM_PadPoll(pad_open[i], NULL, NULL);
	}
}

/* ------------------------------------------------------------ controllers */

/* The controller's buttons, by Linux's codes, its gamepad documentation's
 * places: BTN_WEST the left face button, BTN_NORTH the top */
static const unsigned short controller_buttons[SM_CONTROLLER_BUTTONS] = {
	[SM_CONTROLLER_A] = BTN_SOUTH,
	[SM_CONTROLLER_B] = BTN_EAST,
	[SM_CONTROLLER_X] = BTN_WEST,
	[SM_CONTROLLER_Y] = BTN_NORTH,
	[SM_CONTROLLER_BACK] = BTN_SELECT,
	[SM_CONTROLLER_GUIDE] = BTN_MODE,
	[SM_CONTROLLER_START] = BTN_START,
	[SM_CONTROLLER_LEFTSTICK] = BTN_THUMBL,
	[SM_CONTROLLER_RIGHTSTICK] = BTN_THUMBR,
	[SM_CONTROLLER_LEFTSHOULDER] = BTN_TL,
	[SM_CONTROLLER_RIGHTSHOULDER] = BTN_TR,
	[SM_CONTROLLER_DPAD_UP] = BTN_DPAD_UP,
	[SM_CONTROLLER_DPAD_DOWN] = BTN_DPAD_DOWN,
	[SM_CONTROLLER_DPAD_LEFT] = BTN_DPAD_LEFT,
	[SM_CONTROLLER_DPAD_RIGHT] = BTN_DPAD_RIGHT,
};

/* Its axes; the triggers' digital buttons, for pads without analogue
 * ones; and the D-pad's buttons as the first hat's directions */
static const unsigned short controller_axes[SM_CONTROLLER_AXES] = {
	[SM_CONTROLLER_LEFTX] = ABS_X,
	[SM_CONTROLLER_LEFTY] = ABS_Y,
	[SM_CONTROLLER_RIGHTX] = ABS_RX,
	[SM_CONTROLLER_RIGHTY] = ABS_RY,
	[SM_CONTROLLER_TRIGGERLEFT] = ABS_Z,
	[SM_CONTROLLER_TRIGGERRIGHT] = ABS_RZ,
};
static const unsigned short trigger_buttons[2] = { BTN_TL2, BTN_TR2 };
static const int dpad_hat[4] = { SM_HAT_UP, SM_HAT_DOWN, SM_HAT_LEFT,
								 SM_HAT_RIGHT };

/* SDL's names for them */
static const char *const button_names[SM_CONTROLLER_BUTTONS] = {
	"a",
	"b",
	"x",
	"y",
	"back",
	"guide",
	"start",
	"leftstick",
	"rightstick",
	"leftshoulder",
	"rightshoulder",
	"dpup",
	"dpdown",
	"dpleft",
	"dpright",
};
static const char *const axis_names[SM_CONTROLLER_AXES] = {
	"leftx", "lefty", "rightx", "righty", "lefttrigger", "righttrigger"
};

int SM_PadIsController(const SM_Pad *pad)
{
	return SM_PadHasButton(pad, BTN_SOUTH);
}

int SM_ControllerButtonCode(int button)
{
	if (button < 0 || button >= SM_CONTROLLER_BUTTONS)
		return -1;
	return controller_buttons[button];
}

int SM_ControllerAxisCode(int axis)
{
	if (axis < 0 || axis >= SM_CONTROLLER_AXES)
		return -1;
	return controller_axes[axis];
}

int SM_ControllerTriggerCode(int axis)
{
	if (axis != SM_CONTROLLER_TRIGGERLEFT && axis != SM_CONTROLLER_TRIGGERRIGHT)
		return -1;
	return trigger_buttons[axis - SM_CONTROLLER_TRIGGERLEFT];
}

int SM_ControllerHat(int button)
{
	if (button < SM_CONTROLLER_DPAD_UP || button > SM_CONTROLLER_DPAD_RIGHT)
		return 0;
	return dpad_hat[button - SM_CONTROLLER_DPAD_UP];
}

const char *SM_ControllerButtonName(int button)
{
	if (button < 0 || button >= SM_CONTROLLER_BUTTONS)
		return NULL;
	return button_names[button];
}

const char *SM_ControllerAxisName(int axis)
{
	if (axis < 0 || axis >= SM_CONTROLLER_AXES)
		return NULL;
	return axis_names[axis];
}

/* The pad's axis whose code that is, or -1 */
static int axis_of(const SM_Pad *pad, int code)
{
	int k;

	for (k = 0; k < pad->naxes; k++)
	{
		if (pad->axis_code[k] == code)
			return k;
	}
	return -1;
}

int SM_PadControllerAxis(const SM_Pad *pad, int axis)
{
	int k, v;

	if (!pad || axis < 0 || axis >= SM_CONTROLLER_AXES)
		return 0;
	k = axis_of(pad, controller_axes[axis]);
	if (axis < SM_CONTROLLER_TRIGGERLEFT)
		return k >= 0 ? pad->axis[k] : 0;
	/* A trigger: 0 released, 32767 pulled */
	if (k < 0)
		return SM_PadButtonHeld(pad, SM_ControllerTriggerCode(axis)) ? 32767
																	 : 0;
	v = (pad->axis[k] + 32768) / 2;
	return v > 32767 ? 32767 : v;
}

int SM_PadControllerButton(const SM_Pad *pad, int button)
{
	if (!pad || button < 0 || button >= SM_CONTROLLER_BUTTONS)
		return 0;
	if (SM_PadButtonHeld(pad, controller_buttons[button]))
		return 1;
	if (SM_ControllerHat(button) && pad->nhats > 0)
		return (SM_PadHat(pad, 0) & SM_ControllerHat(button)) != 0;
	return 0;
}
