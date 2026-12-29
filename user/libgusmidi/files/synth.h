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
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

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
   (128 + note), as the OSS sequencer numbers them; then the other drum
   kits' notes, 128 for each kit */
#define DRUM_KITS 16
#define MAX_PATCH (128 + 128 * DRUM_KITS)
/* The drums' channel, 10 */
#define ISPERC(chn) ((chn) == 9)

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
struct recording;
/* A sample into the synth's table, its wave data recording, as
   guswave_load_patch takes a patch_info record; 0, -1 if the table is
   full, or -2 if the record is wrong */
int guswave_load_patch(const struct patch_info *patch,
		       struct recording *recording);
/* An instrument's samples out of the table, their recordings put back */
void guswave_unload_patch(int instr);
/* Whether a voice is playing, or about to play, instrument instr */
int guswave_patch_busy(int instr);
/* A voice stopped at once for its recording's room in the card's memory,
   the oldest of those whose note is over or else of all; the recording's
   bytes, or -1 if none is playing */
int guswave_stop_one(void);

/* The sample a note of instrument instr plays read from its file, if it
   isn't in the card's memory; 0, or -1 if it can't be. Without the lock */
int guswave_read_sample(int instr, int note);

/* recordings.c: the samples' wave data, in its files, and in the card's
   memory as voices play it: limit bytes of that at most, for this many
   voices, alone in it or beside a program's own sounds */
struct patch_file;
void recordings_open(size_t limit, int voices, int alone);
void recordings_close(void);
/* A sample's, len bytes at offset in its file, mode its patch_info
   record's, for the instrument that has it until recording_put; NULL
   without the memory */
struct recording *recording_get(struct patch_file *file, off_t offset,
				int len, int mode);
void recording_put(struct recording *recording);
/* A sample's recording read, to be played, if it isn't in the card's
   memory; one found to be the same as another becomes that. 0, or -1 if
   it can't be read. Without the lock */
int recording_read(struct recording **sample);
int recording_bytes(const struct recording *recording);
/* Into the card's memory, if it isn't there, for a voice to play until
   recording_stop: its address, and whether it's 16-bit there, or -1 if
   there's no room, or it hasn't been read. With the lock held */
long recording_play(struct recording *recording, int *bits16);
void recording_stop(struct recording *recording);
/* Kept in the card's memory, if it's there, for a voice about to play it,
   until recording_stop */
void recording_wait(struct recording *recording);
/* Those that no voice is playing out of the card's memory */
void recordings_release(void);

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
/* GM's master volume, 0 to 16383 */
void seq_master_volume(int level);

/* gus_vol.c: a GF1 volume, 0 to 4095, for a note's velocity and its
   channel's volume and expression, 0 to 127 each, and the master volume,
   0 to 16383; notes start at the last, those playing keep theirs, as with
   OSS's mixer */
void gus_vol_init(void);
void gus_set_master_volume(int level);
unsigned short gus_volume(int velocity, int volume, int expression);

/* libgusmidi.c: the instrument one plays as, by the game's map; an
   instrument read before it's played (0, or -1 if it can't be); whether
   one has been */
int instrument_drum(int pgm, int note);
int instrument_load(int instr);
int instrument_loaded(int instr);

/* patchload.c: a .pat file's samples as patch_info records, as
   instrument instr, their wave data left in the file, at offset; their
   number, or -1. free frees them */
struct patch_sample {
	struct patch_info info;
	off_t offset;
};
int patch_read(int fd, int instr, struct patch_sample **samples);
/* The file, open until each patch_file_get, and patch_file_new, has its
   patch_file_put, with the lock held; NULL without the memory, fd then
   left open */
struct patch_file *patch_file_new(int fd);
struct patch_file *patch_file_get(struct patch_file *file);
void patch_file_put(struct patch_file *file);
int patch_file_fd(const struct patch_file *file);

#endif
