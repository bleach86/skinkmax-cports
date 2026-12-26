/** @file src/audio/adlplay.h AdPlug's Westwood ADL player, for adlib.c. */

/*
 * AdPlug's Westwood ADL player (CadlPlayer) on its real hardware OPL
 * (CRealopl, Skink Max's OPL3 through libopl3), for C: adlib.c calls it
 * a call at a time, from its lock.
 *
 * Copyright 2026 the Skink Max authors. This program is free software; you
 * can redistribute it and/or modify it under the terms of the GNU General
 * Public License version 2, as published by the Free Software Foundation,
 * as OpenDUNE is.
 */

#ifndef AUDIO_ADLPLAY_H
#define AUDIO_ADLPLAY_H

#ifdef __cplusplus
extern "C" {
#endif

/* An .ADL file's bytes, copied, in place of the one before: 1, or 0 if
 * they aren't one */
extern int ADLPlay_Load(const unsigned char *data, unsigned long size);
/* The file let go */
extern void ADLPlay_Free(void);

/* The chip and the player reset and a track started, as a song is */
extern void ADLPlay_Start(unsigned int track);
/* A track started over what's playing, as an effect is */
extern void ADLPlay_Add(unsigned int track, unsigned int volume);

/* The player's 72 Hz tick: 1 while a track plays that hasn't reached
 * where it repeats, 0 after, or with no file */
extern int ADLPlay_Tick(void);

#ifdef __cplusplus
}
#endif

#endif /* AUDIO_ADLPLAY_H */
