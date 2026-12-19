/*
 * libchipplay: each chip's player, chip.c choosing between them. See
 * chipplay.h.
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

#ifndef CHIPPLAY_INT_H
#define CHIPPLAY_INT_H

#include "chipplay.h"

#ifdef __cplusplus
extern "C" {
#endif

int gusplay_knows(const char *path);
int gusplay_is_open(void);
int gusplay_start(const char *path, struct chip_song *s, char *err, size_t n);
void gusplay_stop(void);
void gusplay_close(void);
int gusplay_ended(void);
void gusplay_pause(int paused);
void gusplay_volume(int percent);
int gusplay_info(const char *path, int *length_ms, char **title,
                 char **author);

int oplplay_knows(const char *path);
int oplplay_is_open(void);
int oplplay_start(const char *path, struct chip_song *s, char *err, size_t n);
void oplplay_stop(void);
void oplplay_close(void);
int oplplay_ended(void);
void oplplay_pause(int paused);
void oplplay_volume(int percent);
int oplplay_info(const char *path, int *length_ms, char **title,
                 char **author);

#ifdef __cplusplus
}
#endif

#endif
