/*
 * OpenTyrian on Skink Max: the one scaler, in place of src/video_scale.c's
 * list. The framebuffer shows the game's 320x200 as it is; the scaling
 * to the display is the core's.
 *
 * Copyright (C) The OpenTyrian Development Team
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

#include "video_scale.h"

#include "video.h"

#include <string.h>

uint scaler;

const struct Scalers scalers[] =
{
	{ vga_width, vga_height, NULL, NULL, "None" },
};
const uint scalers_count = COUNTOF(scalers);

/* Any other name, from a configuration written elsewhere: "None" */
void set_scaler_by_name(const char *name)
{
	(void)name;
	scaler = 0;
}
