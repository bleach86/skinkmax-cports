/*
 * libgusmidi: General MIDI on Skink Max's Gravis Ultrasound. The card's
 * voices play GUS patches (.pat), the card mixing them: Linux's OSS GUS
 * synth and its sequencer's channels, with playmidi's patch loading, as a
 * library, for gusmidi's ALSA sequencer port and for games that play
 * their music on the card beside their sound effects, as their DOS sound
 * systems did.
 *
 * The card is libgus's, opened by the program: by gus_voice_open
 * (gusvoice.h), the synth then having all of it, or by gus_open
 * (libgus.h), its queue playing the program's own sounds on other voices.
 * The synth takes the voices it's given, and the card's memory from
 * libgus's allocator, sharing it with the program's sounds.
 *
 * The patches: TimGM6mb's (/usr/share/midi/timgm6mb, its TiMidity config's
 * bank 0 and drum sets). A user's own patches, laid out as Gravis's
 * installer leaves C:\ULTRASND, go in ~/ultrasnd: the patches in
 * ~/ultrasnd/midi, named by ULTRASND.INI's GM banks ([Melodic Bank 0],
 * [Drum Bank 0] and other kits', or the older [Melodic Patches] and [Drum
 * Patches]), or without it by the GM names playmidi has. Whatever is there
 * is played in place of TimGM6mb's, an instrument at a time, and a standard
 * drum kit there in place of all of its kits. Instruments are read as a
 * program change asks for them (a drum at its first note), or before, by
 * gusmidi_load; their recordings as a note first plays them, or before, by
 * gusmidi_load_song. A program that has the whole song uses it, so nothing
 * is read from the disk while the song plays. The recordings go into the
 * card's memory as notes play them, making room by dropping those played
 * longest ago that no voice is playing. Beside a program's own voices the
 * synth sets aside 704 KB of the memory for them as it opens, or what
 * there is of it, so that neither's sounds take the other's.
 *
 * Each call takes libgus's lock.
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 */

#ifndef LIBGUSMIDI_H
#define LIBGUSMIDI_H

#include <stddef.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The synth on the card's voices first to first + voices - 1 (of those
   gus_reset gave it), the user's patches those of user (read as them if
   the program runs as root), or TimGM6mb's alone if user is 0; 0, or
   -1 if the card isn't open or has no room */
int gusmidi_open(int first, int voices, uid_t user);
/* Its voices stopped, its instruments dropped and the card's memory freed */
void gusmidi_close(void);

/* An instrument read before it's played: 0 to 127 the melodic programs,
   128 + note channel 10's drums; 0, or -1 if it can't be. gusmidi_release
   frees the card's memory of all that no voice is playing */
int gusmidi_load(int instr);
void gusmidi_release(void);
/* A song's instruments and their recordings read before it's played: the
   programs each channel sets and the notes it plays, a bit for each, bit
   n & 7 of byte n >> 3. A channel that sets none has the piano, 0 */
void gusmidi_load_song(const unsigned char programs[16][16],
                       const unsigned char notes[16][16]);

/* A game's own patch map, Gravis's ULTRAMID.INI, or a DMX game's, its WAD's
   DMXGUS lump, the text and its length. They play some instruments as others
   for a card that can't have them all in its memory at once, which this synth
   doesn't need, so every instrument is still played as itself; 0, or -1 if
   the synth isn't open */
int gusmidi_ultramid(const char *path);
int gusmidi_dmxgus(const char *text, size_t len);

/* MIDI channel messages: channel 0 to 15, the rest 7 bits but the pitch
   bend's 14 (8192 the middle) */
void gusmidi_note_on(int chn, int note, int velocity);
void gusmidi_note_off(int chn, int note, int velocity);
void gusmidi_key_pressure(int chn, int note, int pressure);
void gusmidi_control(int chn, int ctrl, int value);
void gusmidi_program(int chn, int pgm);
void gusmidi_pitch_bend(int chn, int value);
/* A system exclusive message, with or without its 0xf0: the GM System On
   and GS resets, and GM's master volume */
void gusmidi_sysex(const unsigned char *data, int len);
/* Every channel as at the start */
void gusmidi_reset(void);
/* The master volume, as GM's message sets it: 0 to 16383, full scale the
   synth's default level; notes after it start at it */
void gusmidi_master_volume(int level);

#ifdef __cplusplus
}
#endif

#endif
