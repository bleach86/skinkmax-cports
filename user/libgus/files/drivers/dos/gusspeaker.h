/*
 * libgus on Skink Max: the PC speaker on a voice of the GUS, for DOS
 * games that beep: one cycle of a square wave looped on the voice, at a
 * quarter of full volume (Chocolate Doom's SQUARE_WAVE_AMP, 0x2000 of
 * 0x7fff), retuned to each tone the speaker's timer would have given. On
 * libgus.h's queued calls, at the 140 Hz of timer 1 the card is set to.
 * Each call takes the library's lock.
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Library General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Library General Public License for more details.
 */

#ifndef GUSSPEAKER_H
#define GUSSPEAKER_H

#ifdef __cplusplus
extern "C" {
#endif

/* The card opened for the speaker alone: 14 voices, the fewest, playing
   at 44.1 kHz, the speaker's the first. 0, or -1 with errno set: no card,
   another program has it, or no room in its memory (ENOMEM) */
int gus_speaker_open(void);
/* The speaker silenced and gus_speaker_open's card closed */
void gus_speaker_close(void);

/* On a card the program has opened itself (gus_open, gus_reset,
   gus_do_tempo): the wave into its memory as instrument program, looping
   silently on voice. 0, or -1 with no room (ENOMEM) */
int gus_speaker_start(int voice, unsigned int program);
/* The speaker silenced and forgotten, before the program closes the
   card */
void gus_speaker_stop(void);

/* A tone of frequency Hz; 0, silence */
void gus_speaker_tone(unsigned int frequency);

#ifdef __cplusplus
}
#endif

#endif
