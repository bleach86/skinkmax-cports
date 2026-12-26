/** @file src/audio/adlib.h Skink Max's AdLib music and effects, on the OPL3. */

/*
 * The AdLib's music and effects, the .ADL files, played on Skink Max's
 * OPL3 by AdPlug's Westwood ADL player, for driver.c and sound.c in place
 * of MIDI. Plain C types, as C++ code (adlib_skinkmax.cpp) has them too:
 * yes or no an int.
 *
 * Copyright 2026 the Skink Max authors. This program is free software; you
 * can redistribute it and/or modify it under the terms of the GNU General
 * Public License version 2, as published by the Free Software Foundation,
 * as OpenDUNE is.
 */

#ifndef AUDIO_ADLIB_H
#define AUDIO_ADLIB_H

#ifdef __cplusplus
extern "C" {
#endif

/* The OPL3 opened and the player's timer started: 1, or 0 without an OPL3 */
extern int AdLib_Init(void);
extern void AdLib_Uninit(void);

/* A track of filename's, the .ADL file read in first if it isn't already;
 * the music started over it, an effect played over the music */
extern void AdLib_PlayMusic(const char *filename, unsigned int track);
extern void AdLib_PlaySound(const char *filename, unsigned int track, unsigned int volume);

/* The music and the effects stopped, or faded out */
extern void AdLib_Stop(void);
extern void AdLib_FadeOut(void);

/* Whether a track is still playing past where it repeats: 1 or 0 */
extern int AdLib_IsPlaying(void);

#ifdef __cplusplus
}
#endif

#endif /* AUDIO_ADLIB_H */
