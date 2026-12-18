/*
 * Cosmo-Engine on Skink Max: the game's sound, as its own code played
 * it. See sound.c.
 */

#ifndef SKINKMAX_SOUND_H
#define SKINKMAX_SOUND_H

#include <stdint.h>

/* The OPL3 and the GUS opened, and the timer's thread started; 0, or -1
   if there's neither (the reasons printed) */
int SM_SoundStart(void);
void SM_SoundStop(void);

/* Music: the game's chunks, 4 bytes each (register, value, then the
   timer's ticks to the next chunk, low byte first), length bytes of
   them, looped. Set stops what's playing and starts the new music from
   its start, still off; On and Off turn it on and off where it is */
void SM_MusicSet(const uint8_t *data, uint32_t length);
void SM_MusicOn(void);
void SM_MusicOff(void);

/* A sound effect: its speaker's timer divisors, 140 a second, 0 for
   silence, ending in 0xffff; it interrupts the one playing, if any, if
   its priority is that one's or more */
void SM_SoundEffect(const uint16_t *samples, uint8_t priority);

#endif
