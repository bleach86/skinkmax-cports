/** @file src/audio/gus_skinkmax.c Skink Max sound and music, on the GUS. */

/*
 * OpenDUNE on Skink Max: dsp.h's and midi.h's interfaces, in place of ALSA,
 * on the core's Gravis Ultrasound (/dev/gus), the card mixing what plays,
 * not the CPU:
 *
 *   sound : the digitized speech and effects, one at a time as the Sound
 *           Blaster played them (DSP_Play stops the one before), each its
 *           Creative Voice File's 8-bit unsigned samples at their own rate
 *           in the card's memory, END_SILENCE after them, a voice of the
 *           card's playing it. Only the one playing is in the card, out
 *           again once it's done: the music's instruments need the rest of
 *           the card's 1 MB, and a program that doesn't fit plays as
 *           another instrument
 *   music : the General MIDI music (the .C55 files), with opendune.ini's
 *           adlib = 0 or no OPL3 (adlib.c plays the AdLib's otherwise),
 *           and mt32midi off, as it is by default: mt32mpu.c's MIDI made
 *           libgusmidi's calls, its synth on the card's voices past the
 *           sound's. Its instruments load as programs change, into the
 *           card's memory beside the sound
 *
 * Everything here runs on the game's one thread: mt32mpu.c's
 * MPU_Interrupt is a timer of timer.c's, as the sound's status is asked
 * from the game's loop.
 *
 * Copyright 2026 the Skink Max authors. This program is free software; you
 * can redistribute it and/or modify it under the terms of the GNU General
 * Public License version 2, as published by the Free Software Foundation,
 * as OpenDUNE is.
 */

#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dosgus.h>
#include <libgusmidi.h>

#include "types.h"
#include "../os/endian.h"
#include "../os/error.h"
#include "dsp.h"
#include "midi.h"

/* The sound's voice, and the music's after it: the card at 17 voices
 * mixes at 36 kHz */
#define DSP_VOICE      0
#define MUSIC_FIRST    1
#define MUSIC_VOICES   16
#define CARD_VOICES    (MUSIC_FIRST + MUSIC_VOICES)
/* The library's command queue, and timer 1's rate: commands go to the
 * card at its ticks */
#define GUS_QUEUE_SIZE        4096
#define GUS_TICKS_PER_SECOND  140
/* Silence after each sound, in samples: a voice that reaches its end
 * stops there still sounding its last sample until its volume comes down */
#define END_SILENCE    32
/* The sound's instrument in the card */
#define DSP_PROGRAM    1
/* The card's 16 pan positions in libgus's 0 to 16384: the middle one */
#define PAN_MIDDLE     (7 << 10)

static int s_cardUsers;         /* the sound and the music */
static bool s_dsp, s_midi;

static bool s_loaded;           /* the sound in the card */
static unsigned int s_started;  /* gus.t1_ticks when told to play it */

/* The card opened, the first time, and reset to CARD_VOICES. Its
 * interrupt's thread is started with SIGALRM blocked, so that timer.c's
 * signal always comes to the game's thread, the one waiting for it */
static bool GUS_Open(void)
{
	sigset_t alarm, old;
	int r;

	if (s_cardUsers > 0) {
		s_cardUsers++;
		return true;
	}

	sigemptyset(&alarm);
	sigaddset(&alarm, SIGALRM);
	pthread_sigmask(SIG_BLOCK, &alarm, &old);
	r = gus_open(0, GUS_QUEUE_SIZE, 0);
	pthread_sigmask(SIG_SETMASK, &old, NULL);
	if (r < 0) {
		Warning("No GUS: no sound or music\n");
		return false;
	}

	__gus_lock();
	gus_reset(CARD_VOICES, 0);
	gus_do_tempo(GUS_TICKS_PER_SECOND);
	__gus_unlock();

	s_cardUsers = 1;
	return true;
}

static void GUS_Close(void)
{
	if (s_cardUsers == 0 || --s_cardUsers > 0) return;

	gus_close(0);
}

/* ------------------------------------------------------------------ sound */

/* The sound out of the card. With the library's lock held */
static void DSP_Free(void)
{
	gus_instrument_t instrument;

	if (!s_loaded) return;

	memset(&instrument, 0, sizeof(instrument));
	instrument.mode = GUS_INSTR_SIMPLE;
	instrument.number.instrument = DSP_PROGRAM;
	gus_memory_free(&instrument);
	s_loaded = false;
}

/* Told to play, the card hears of it at timer 1's next tick or two; done,
 * the sound out of the card. With the library's lock held */
static bool DSP_VoicePlaying(void)
{
	if (!s_loaded) return false;

	if ((gus.t1_ticks - s_started) < 3 || gus_get_voice_status(DSP_VOICE) > 0) return true;

	DSP_Free();
	return false;
}

/* A sound's samples into the card, END_SILENCE after them, the music's
 * instruments that aren't playing out of the card if it doesn't fit. With
 * the library's lock held */
static bool DSP_Load(const uint8 *data, uint32_t length)
{
	gus_instrument_t instrument;
	gus_layer_t layer;
	gus_wave_t wave;
	uint8 *samples;
	int r;

	samples = malloc(length + END_SILENCE);
	if (samples == NULL) return false;
	memcpy(samples, data, length);
	memset(samples + length, 0x80, END_SILENCE);

	memset(&wave, 0, sizeof(wave));
	memset(&layer, 0, sizeof(layer));
	memset(&instrument, 0, sizeof(instrument));
	wave.format = GUS_WAVE_INVERT;	/* 8-bit unsigned */
	wave.begin.ptr = samples;
	wave.size = length + END_SILENCE;
	wave.loop_start = 0;
	wave.loop_end = wave.size << 4;
	layer.wave = &wave;
	instrument.mode = layer.mode = wave.mode = GUS_INSTR_SIMPLE;
	instrument.number.instrument = DSP_PROGRAM;
	instrument.info.layer = &layer;

	r = gus_memory_alloc(&instrument);
	if (r != 0 && s_midi) {
		gusmidi_release();
		r = gus_memory_alloc(&instrument);
	}
	free(samples);

	s_loaded = (r == 0);
	return s_loaded;
}

bool DSP_Init(void)
{
	s_dsp = GUS_Open();
	return true;
}

void DSP_Uninit(void)
{
	if (!s_dsp) return;

	DSP_Stop();
	GUS_Close();
	s_dsp = false;
}

void DSP_Stop(void)
{
	if (!s_dsp) return;

	__gus_lock();
	if (DSP_VoicePlaying()) {
		gus_do_voice_stop(DSP_VOICE, 0);
		gus_do_flush();
	}
	DSP_Free();
	__gus_unlock();
}

/* A Creative Voice File: its first block's samples, as dsp_alsa.c plays
 * them */
void DSP_Play(const uint8 *data)
{
	uint32 len, freq;

	DSP_Stop();
	if (!s_dsp) return;

	data += READ_LE_UINT16(data + 20);	/* skip Create Voice File header */

	/* Block type 1, sound data: its size in 3 bytes (with the 2 bytes of
	 * rate and codec), the rate's divisor, the codec, the samples */
	if (*data != 1) return;
	len = (READ_LE_UINT32(data) >> 8) - 2;
	data += 4;
	if (data[1] != 0) {
		Warning("Unsupported VOC codec 0x%02x\n", (int)data[1]);
		return;
	}
	freq = 1000000 / (256 - data[0]);
	if (len == 0) return;

	__gus_lock();
	if (DSP_Load(data + 2, len)) {
		gus_do_voice_start(DSP_VOICE, DSP_PROGRAM, freq, 16383, PAN_MIDDLE);
		gus_do_flush();
		s_started = gus.t1_ticks;
	}
	__gus_unlock();
}

uint8 DSP_GetStatus(void)
{
	bool playing;

	if (!s_dsp) return 0;

	__gus_lock();
	playing = DSP_VoicePlaying();
	__gus_unlock();
	return playing ? 2 : 0;
}

/* ------------------------------------------------------------------ music */

bool midi_init(void)
{
	if (!GUS_Open()) return false;

	if (gusmidi_open(MUSIC_FIRST, MUSIC_VOICES, getuid()) != 0) {
		Warning("No room on the GUS for the music\n");
		GUS_Close();
		return false;
	}
	s_midi = true;
	return true;
}

void midi_uninit(void)
{
	if (!s_midi) return;

	gusmidi_close();
	GUS_Close();
	s_midi = false;
}

/* A channel message: its status byte, then its data bytes, from the
 * lowest byte up, as midi_alsa.c reads them */
void midi_send(uint32 data)
{
	int status = data & 0xFF;
	int chn = status & 0x0F;
	int d1 = (data >> 8) & 0x7F;
	int d2 = (data >> 16) & 0x7F;

	if (!s_midi) return;

	switch (status & 0xF0) {
		case 0x80: gusmidi_note_off(chn, d1, d2); break;
		case 0x90:
			if (d2 == 0) {
				gusmidi_note_off(chn, d1, 64);
			} else {
				gusmidi_note_on(chn, d1, d2);
			}
			break;
		case 0xA0: gusmidi_key_pressure(chn, d1, d2); break;
		case 0xB0: gusmidi_control(chn, d1, d2); break;
		case 0xC0: gusmidi_program(chn, d1); break;
		case 0xE0: gusmidi_pitch_bend(chn, d1 | (d2 << 7)); break;
		default: break;	/* channel pressure: the synth has none */
	}
}

/* A system exclusive message */
uint16 midi_send_string(const uint8 *data, uint16 len)
{
	if (s_midi && len > 0 && data[0] == 0xF0) gusmidi_sysex(data, len);
	return len;
}

void midi_reset(void)
{
	if (!s_midi) return;

	gusmidi_reset();
}
