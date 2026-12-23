/*
 * libgusmidi's parts: General MIDI on Skink Max's Gravis Ultrasound, its
 * voices playing GUS patches (.pat). What they share: Linux's OSS
 * sequencer's voice and channel state (sound_config.h's voice_alloc_info
 * and channel_info), and the calls between the synth (gus_wave.c), the
 * channels (sequencer.c), the patch files (patchload.c) and the library's
 * calls (libgusmidi.c, libgusmidi.h).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 */

#ifndef SYNTH_H
#define SYNTH_H

#include <linux/soundcard.h>
#include <stdint.h>

/* As Linux 2.4's drivers/sound/sound_config.h */
#define SYNTH_MAX_VOICES 32

struct voice_alloc_info {
	int max_voice;
	int used_voices;
	int ptr;		/* For device specific use */
	unsigned short map[SYNTH_MAX_VOICES]; /* (ch << 8) | (note+1) */
	int timestamp;
	int alloc_times[SYNTH_MAX_VOICES];
};

struct channel_info {
	int pgm_num;
	int bender_value;
	int bender_range;
	unsigned char controllers[128];
};

/* Instruments: 0-127 the melodic programs, 128-255 channel 10's drums
   (128 + note), as the OSS sequencer numbers them */
#define MAX_PATCH 256

/* gus_wave.c: the synth, as OSS's synth_operations for the GUS */
extern struct voice_alloc_info voice_alloc;
extern struct channel_info chn_info[16];

/* On the card's voices first to first + voices - 1, its memory mapped at
   memory, resting on 32 bytes of silence at silence */
void gus_wave_open(uint8_t *memory, unsigned rate, int first, int voices,
		   uint32_t silence);
void gus_wave_close(void);
int guswave_set_instr(int voice, int instr_no);
int guswave_kill_note(int voice, int note, int velocity);
int guswave_start_note(int voice, int note_num, int volume);
void guswave_controller(int voice, int ctrl_num, int value);
void guswave_bender(int voice, int value);
int guswave_alloc(int chn, int note, struct voice_alloc_info *alloc);
void guswave_setup_voice(int voice, int chn);
void guswave_reset(void);
/* A voice off at once, as gus_voice_init */
void guswave_stop_voice(int voice);
/* A sample into the card's memory at addr, as guswave_load_patch takes a
   patch_info record; 0, or -1 if the sample table is full */
int guswave_load_patch(const struct patch_info *patch, uint32_t addr);
/* An instrument's samples out of the table: where each was, for the
   memory to be given back */
void guswave_unload_patch(int instr, void (*release)(uint32_t addr, int len));
/* Whether a voice is playing, or about to play, instrument instr */
int guswave_patch_busy(int instr);

/* sequencer.c: MIDI channel events, as the OSS sequencer's mode 2 hands
   them to its synths, and playmidi's sustain, registered parameters and
   GS reset */
void seq_reset(void);
void seq_note_on(int chn, int note, int velocity);
void seq_note_off(int chn, int note, int velocity);
void seq_key_pressure(int chn, int note, int pressure);
void seq_control(int chn, int ctrl, int value);
void seq_program(int chn, int pgm);
void seq_pitch_bend(int chn, int value);
void seq_sysex(const unsigned char *data, int len);
/* GM's master volume, 0 to 16383, full scale the synth level's default */
void seq_master_volume(int level);

/* gus_vol.c: the mixer's synth level, the master volume, 0 to 100 (the
   driver's default, GUS_SYNTH_LEVEL); notes start at it, those playing
   keep theirs, as with OSS's mixer */
#define GUS_SYNTH_LEVEL 60
void gus_set_synth_level(int level);

/* libgusmidi.c: the instrument one plays as, by the game's map; an
   instrument in the card's memory before it's played (0, or -1 if it
   can't be); whether one is there */
int instrument_mapped(int instr);
int instrument_load(int instr);
int instrument_loaded(int instr);

/* patchload.c: a .pat file's samples as patch_info records, as
   instrument instr; their number, or -1. patch_free frees them */
int patch_read(int fd, int instr, struct patch_info ***samples);
void patch_free(struct patch_info **samples, int n);

#endif
