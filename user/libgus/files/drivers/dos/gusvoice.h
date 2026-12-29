/*
 * libgus on Skink Max: the GF1's voices and memory driven directly, for
 * programs that play their own music on the card rather than through
 * libgus.h's queued calls. gus_voice_open has the library open the card
 * with no timer and none of its own players' callbacks, and maps the
 * card's memory. Addresses are 8-bit samples, as a voice's registers
 * take them. Each call takes the library's lock. A program that opened
 * the card with libgus.h's gus_open, its queue playing some voices, can
 * drive others itself: gus_voice_map maps the memory for it, and
 * gus_voice_alloc shares out the memory as gus_memory_alloc does.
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

/* The card's memory mapped, for a program that opened the card with
   gus_open rather than gus_voice_open; NULL if the card isn't open.
   gus_voice_unmap before gus_close */
uint8_t *gus_voice_map(size_t *size);
void gus_voice_unmap(void);

/* From now on gus_memory_alloc writes its samples straight into the
   card's memory, for a program that opened the card with gus_open: many
   times faster than through the DRAM port, a byte at a time. 0, or -1 if
   the memory can't be mapped. Until gus_voice_unmap */
int gus_voice_transfer(void);

/* A block of the card's memory from the library's allocator, the one
   gus_memory_alloc takes its samples' from: a 16-bit sample's (bits16)
   within one 256 KB bank and 32-byte aligned, an 8-bit one's 16-byte
   aligned. Its address, or -1 if there's no room */
long gus_voice_alloc(unsigned size, int bits16);
void gus_voice_free(long addr);
/* A signed sample into a block of it, the card's memory mapped
   (gus_voice_open or gus_voice_map), its voices running or not; 0, or -1
   outside the memory */
int gus_voice_write(long addr, const void *data, size_t size);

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
