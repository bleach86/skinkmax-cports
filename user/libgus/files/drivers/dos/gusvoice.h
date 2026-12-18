/*
 * libgus on Skink Max: the GF1's voices and memory driven directly, for
 * programs that play their own music on the card rather than through
 * libgus.h's queued calls. gus_voice_open has the library open the card
 * with no timer and none of its own players' callbacks, and maps the
 * card's memory. Addresses are 8-bit samples, as a voice's registers
 * take them. Each call takes the library's lock.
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

#ifndef GUSVOICE_H
#define GUSVOICE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The card opened and its memory mapped, with this many voices (14 to
   32); 0, or -1 if there is no card or another program has it */
int gus_voice_open(int voices);
void gus_voice_close(void);

/* The rate the card mixes its voices at: 44100 Hz for 14 */
unsigned gus_voice_rate(void);

/* The card's memory, written directly while the chip is held; NULL if
   the card isn't open */
uint8_t *gus_voice_memory(size_t *size);
/* The chip held in reset, silent */
void gus_voice_hold(void);
/* Out of reset again: every voice stopped and silent, the DAC on */
void gus_voice_start(void);

/* A step, 16.16 samples per output sample, as the frequency register's */
uint16_t gus_voice_fc(uint32_t step16);
/* 0..65535 linear as the volume register's logarithmic 4.8, << 4 */
uint16_t gus_voice_gvol(uint32_t linear);

int gus_voice_stopped(int voice);
/* Stopped and its volume 0: a stopped voice still puts out its sample */
void gus_voice_stop(int voice);
/* Where the voice is, in samples, stopped or not */
uint32_t gus_voice_position(int voice);
/* A stopped voice on again from where it is */
void gus_voice_go(int voice, int loop);
/* From pos, between start and end (where a loop goes back to start) */
void gus_voice_play(int voice, uint32_t pos, uint32_t start, uint32_t end,
                    int loop, uint16_t fc, uint16_t vol, uint8_t pan);
void gus_voice_set_frequency(int voice, uint16_t fc);
void gus_voice_set_volume(int voice, uint16_t vol);
void gus_voice_set_pan(int voice, uint8_t pan);

#ifdef __cplusplus
}
#endif

#endif
