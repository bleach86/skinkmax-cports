/*
 * libchipplay: the calls, each going to the player for the chip asked
 * for. See chipplay.h.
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

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "chipplay_int.h"

/* An AdLib song that never ends is let play this long */
#define ENDLESS_MS (10 * 60 * 1000)
/* A song is let play on past its length this long, its end missed */
#define OVERRUN_MS (30 * 1000)

int chip_start(int kind, const char *path, struct chip_song *s, char *err,
               size_t n)
{
	if (kind == CHIP_GUS)
		return gusplay_start(path, s, err, n);
	if (kind == CHIP_OPL)
		return oplplay_start(path, s, err, n);
	snprintf(err, n, "Neither chip plays this file");
	return -1;
}

/* Whether the chip's device opens: another program may have it */
static int device_free(const char *dev, const char *name, char *err, size_t n)
{
	int fd = open(dev, O_RDWR | O_CLOEXEC);

	if (fd < 0) {
		snprintf(err, n, "%s: %s", name,
		         errno == EBUSY ? "another program is playing on it"
		                        : strerror(errno));
		return 0;
	}
	close(fd);
	return 1;
}

int chip_free(int kind, char *err, size_t n)
{
	if (kind == CHIP_GUS)
		return gusplay_is_open() ||
		       device_free("/dev/gus", "The GUS", err, n);
	if (kind == CHIP_OPL)
		return oplplay_is_open() ||
		       device_free("/dev/opl3", "The OPL3", err, n);
	snprintf(err, n, "Neither chip plays this file");
	return 0;
}

void chip_stop(int kind)
{
	if (kind == CHIP_GUS)
		gusplay_stop();
	else if (kind == CHIP_OPL)
		oplplay_stop();
}

void chip_close(int kind)
{
	if (kind == CHIP_GUS)
		gusplay_close();
	else if (kind == CHIP_OPL)
		oplplay_close();
}

int chip_ended(int kind)
{
	if (kind == CHIP_GUS)
		return gusplay_ended();
	if (kind == CHIP_OPL)
		return oplplay_ended();
	return 1;
}

int chip_done(int kind, int length_ms, int elapsed_ms)
{
	if (chip_ended(kind))
		return 1;
	if (length_ms == CHIP_LENGTH_NONE && kind == CHIP_OPL)
		return elapsed_ms >= ENDLESS_MS;
	return length_ms > 0 && elapsed_ms >= length_ms + OVERRUN_MS;
}

void chip_pause(int kind, int paused)
{
	if (kind == CHIP_GUS)
		gusplay_pause(paused);
	else if (kind == CHIP_OPL)
		oplplay_pause(paused);
}

void chip_volume(int kind, int percent)
{
	if (kind == CHIP_GUS)
		gusplay_volume(percent);
	else if (kind == CHIP_OPL)
		oplplay_volume(percent);
}

int chip_info(int kind, const char *path, int *length_ms, char **title,
              char **author)
{
	if (kind == CHIP_GUS)
		return gusplay_info(path, length_ms, title, author);
	if (kind == CHIP_OPL)
		return oplplay_info(path, length_ms, title, author);
	return -1;
}
