/*
 * sequencer.c: MIDI channels on the GUS's voices. The channel events of
 * Linux 2.4's OSS sequencer (linux-2.4.37.11, drivers/sound/sequencer.c:
 * find_voice, alloc_voice, seq_chn_voice_event, seq_chn_common_event and
 * setup_mode2, its mode 2, in which the synth picks a voice for each
 * note), with what playmidi did for the GUS on top of the sequencer
 * (playmidi 2.4, emumidi.c: the sustain pedal, the pitch bend range by
 * registered parameter, the GS reset, a channel's bend set on a voice
 * before its note, drums left to ring out after their note off, and a
 * missing program played by one that is there).
 *
 * Copyright (C) by Hannu Savolainen 1993-1997
 *
 * OSS/Free for Linux is distributed under the GNU GENERAL PUBLIC LICENSE (GPL)
 * Version 2 (June 1991). See the "COPYING" file distributed with this software
 * for more info.
 *
 * emumidi.c -- emulation of midi device for FM/OPL3/GUS
 * Copyright (C) 1994-1996 Nathan I. Laredo
 *
 * This program is modifiable/redistributable under the terms
 * of the GNU General Public Licence.
 *
 * Skink Max: the events come from the library's calls (libgusmidi.c), one
 * synth, so the device checks are gone; each event holds libgus's lock,
 * as the OSS sequencer ran them with the synth's interrupts kept out. The
 * channel mode messages, which neither had (an ALSA client sends them to
 * stop its music): all sound off, reset all controllers and all notes off,
 * as the MIDI 1.0 specification has them (and RP-015 for which
 * controllers a reset leaves). The pedal lets go below 64, as
 * the specification has it, and the GM System On message resets as the GS
 * one does. GM's master volume (the MIDI 1.0 specification's universal
 * real time message, as jfaudiolib's ALSA driver sends its games' music
 * volume) sets the mixer's synth level, its full scale the driver's
 * default, for the notes after it, as the mixer did; it's the default
 * again for each program.
 */

#include <string.h>

#include <dosgus.h>

#include "synth.h"

/* As Linux 2.4's drivers/sound/midi_ctrl.h */
static unsigned char ctrl_def_values[128] =
{
	0x40,0x00,0x40,0x40,  0x40,0x40,0x40,0x7f,	/*   0 to   7 */
	0x40,0x40,0x40,0x7f,  0x40,0x40,0x40,0x40,	/*   8 to  15 */
	0x40,0x40,0x40,0x40,  0x40,0x40,0x40,0x40,	/*  16 to  23 */
	0x40,0x40,0x40,0x40,  0x40,0x40,0x40,0x40,	/*  24 to  31 */

	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/*  32 to  39 */
	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/*  40 to  47 */
	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/*  48 to  55 */
	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/*  56 to  63 */

	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/*  64 to  71 */
	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/*  72 to  79 */
	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/*  80 to  87 */
	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/*  88 to  95 */

	0x00,0x00,0x7f,0x7f,  0x7f,0x7f,0x00,0x00,	/*  96 to 103 */
	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/* 104 to 111 */
	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/* 112 to 119 */
	0x00,0x00,0x00,0x00,  0x00,0x00,0x00,0x00,	/* 120 to 127 */
};

/* playmidi's: the registered parameter being set, and voices whose note
   is off but held by the pedal (its voicestate's "dead") */
static int rpn1[16], rpn2[16];
static char sustained[SYNTH_MAX_VOICES];

#define ISPERC(chn)	((chn) == 9)

static int find_voice(int chn, int note)
{
	unsigned short key;
	int i;

	key = (chn << 8) | (note + 1);
	for (i = 0; i < voice_alloc.max_voice; i++)
		if (voice_alloc.map[i] == key)
			return i;
	return -1;
}

static int alloc_voice(int chn, int note)
{
	unsigned short  key;
	int voice;

	key = (chn << 8) | (note + 1);

	voice = guswave_alloc(chn, note, &voice_alloc);
	voice_alloc.map[voice] = key;
	voice_alloc.alloc_times[voice] =
			voice_alloc.timestamp++;
	return voice;
}

static void reset_controllers(unsigned char *controller)
{
	int i;
	for (i = 0; i < 128; i++)
		controller[i] = ctrl_def_values[i];
}

static void reset_channel(int chn)
{
	reset_controllers(chn_info[chn].controllers);
	chn_info[chn].bender_value = 8192;	/* Neutral */
	chn_info[chn].bender_range = 200;
	rpn1[chn] = rpn2[chn] = 127;
}

/* setup_mode2's channels, and playmidi's seq_reset */
void seq_reset(void)
{
	int chn;

	__gus_lock();
	for (chn = 0; chn < 16; chn++)
	{
		chn_info[chn].pgm_num = 0;
		reset_channel(chn);
	}
	memset(sustained, 0, sizeof(sustained));
	gus_set_synth_level(GUS_SYNTH_LEVEL);
	__gus_unlock();
}

void seq_note_on(int chn, int note, int velocity)
{
	int voice, instr;

	if (velocity == 0)
	{
		seq_note_off(chn, note, 64);
		return;
	}
	if (note > 127)
		return;

	/* The instrument into the card's memory first, without the lock, as
	   the game's map has it; a missing program played by the first one
	   there, as playmidi's seq_set_patch does */
	instr = instrument_mapped(ISPERC(chn) ? 128 + note : chn_info[chn].pgm_num);
	if (instrument_load(instr) != 0)
	{
		if (ISPERC(chn))
			return;
		for (instr = 0; instr < 128; instr++)
			if (instrument_loaded(instr))
				break;
		if (instr == 128)
			return;
	}

	__gus_lock();
	voice = find_voice(chn, note);
	if (voice == -1)
	{
		/* Internal synthesizer (FM, GUS, etc) */
		voice = alloc_voice(chn, note);
	}
	sustained[voice] = 0;

	/*
	 * The MIDI channel 10 is a percussive channel. Use the note
	 * number to select the proper patch (128 to 255) to play.
	 */

	guswave_setup_voice(voice, chn);
	guswave_set_instr(voice, instr);
	/* playmidi's SEQ_BENDER before SEQ_START_NOTE */
	guswave_bender(voice, chn_info[chn].bender_value);
	guswave_start_note(voice, note, velocity);
	__gus_unlock();
}

void seq_note_off(int chn, int note, int velocity)
{
	int voice;

	/* playmidi's: drums ring out */
	if (ISPERC(chn))
		return;

	__gus_lock();
	voice = find_voice(chn, note);
	if (voice != -1)
	{
		if (chn_info[chn].controllers[CTL_SUSTAIN] >= 64)
			sustained[voice] = 1;
		else
			guswave_kill_note(voice, note, velocity);
	}
	__gus_unlock();
}

void seq_key_pressure(int chn, int note, int pressure)
{
	/* guswave_aftertouch does nothing */
	(void)chn;
	(void)note;
	(void)pressure;
}

void seq_program(int chn, int pgm)
{
	__gus_lock();
	chn_info[chn].pgm_num = pgm;
	__gus_unlock();

	/* Loaded now, before its notes come */
	if (!ISPERC(chn))
		instrument_load(instrument_mapped(pgm));
}

/* A channel's voices stopped at once */
static void channel_voices_off(int chn)
{
	int i, key = chn << 8;

	for (i = 0; i < voice_alloc.max_voice; i++)
		if (voice_alloc.map[i] && (voice_alloc.map[i] & 0xff00) == key)
		{
			sustained[i] = 0;
			guswave_stop_voice(i);
		}
}

void seq_control(int chn, int p1, int value)
{
	int val, i, key;

	if (chn > 15 || p1 > 127)
		return;

	__gus_lock();

	/* The channel mode messages */
	switch (p1)
	{
		case 120:	/* All sound off */
			channel_voices_off(chn);
			__gus_unlock();
			return;
		case 121:	/* Reset all controllers, but for the bank, the
				   volume and the pan (RP-015) */
		{
			unsigned char *c = chn_info[chn].controllers;
			unsigned char keep[] = { c[0], c[32], c[7], c[39], c[10], c[42] };

			reset_channel(chn);
			c[0] = keep[0];
			c[32] = keep[1];
			c[7] = keep[2];
			c[39] = keep[3];
			c[10] = keep[4];
			c[42] = keep[5];
			for (i = 0; i < voice_alloc.max_voice; i++)
				if (voice_alloc.map[i] &&
				    (voice_alloc.map[i] & 0xff00) == (chn << 8))
					guswave_bender(i, 8192);
			value = 0;
			p1 = CTL_SUSTAIN;
			break;
		}
		case 123:	/* All notes off */
			for (i = 0; i < voice_alloc.max_voice; i++)
				if (voice_alloc.map[i] &&
				    (voice_alloc.map[i] & 0xff00) == (chn << 8) &&
				    !ISPERC(chn))
				{
					if (chn_info[chn].controllers[CTL_SUSTAIN] >= 64)
						sustained[i] = 1;
					else
						guswave_kill_note(i, (voice_alloc.map[i] & 0xff) - 1, 64);
				}
			__gus_unlock();
			return;
	}

	chn_info[chn].controllers[p1] = value & 0x7f;

	if (p1 < 32)	/* Setting MSB should clear LSB to 0 */
		chn_info[chn].controllers[p1 + 32] = 0;

	val = value & 0x7f;

	if (p1 < 64)	/* Combine MSB and LSB */
	{
		val = ((chn_info[chn].controllers[p1 & ~32] & 0x7f) << 7)
			| (chn_info[chn].controllers[p1 | 32] & 0x7f);
		p1 &= ~32;
	}
	/* Handle all playing notes on this channel */

	key = ((int) chn << 8);

	for (i = 0; i < voice_alloc.max_voice; i++)
		if ((voice_alloc.map[i] & 0xff00) == key)
			guswave_controller(i, p1, val);

	/* playmidi's seq_control */
	switch (p1)
	{
		case CTL_SUSTAIN:
			if (chn_info[chn].controllers[CTL_SUSTAIN] < 64)
			{
				for (i = 0; i < voice_alloc.max_voice; i++)
					if ((voice_alloc.map[i] & 0xff00) == key && sustained[i])
					{
						guswave_kill_note(i, (voice_alloc.map[i] & 0xff) - 1, 64);
						sustained[i] = 0;
					}
			}
			break;
		case CTL_REGIST_PARM_NUM_MSB:
			rpn1[chn] = value;
			break;
		case CTL_REGIST_PARM_NUM_LSB:
			rpn2[chn] = value;
			break;
		case CTL_DATA_ENTRY:
			if (rpn1[chn] == 0 && rpn2[chn] == 0)
			{
				chn_info[chn].bender_range = value * 100;
				rpn1[chn] = rpn2[chn] = 127;
				for (i = 0; i < voice_alloc.max_voice; i++)
					if ((voice_alloc.map[i] & 0xff00) == key)
						guswave_controller(i, CTRL_PITCH_BENDER_RANGE, value * 100);
			}
			break;
	}
	__gus_unlock();
}

void seq_pitch_bend(int chn, int w14)
{
	int i, key;

	__gus_lock();
	chn_info[chn].bender_value = w14;

	/* Handle all playing notes on this channel */
	key = (chn << 8);

	for (i = 0; i < voice_alloc.max_voice; i++)
		if ((voice_alloc.map[i] & 0xff00) == key)
			guswave_bender(i, w14);
	__gus_unlock();
}

/* playmidi's load_sysex: the GS reset; and GM System On */
void seq_master_volume(int level)
{
	if (level < 0)
		level = 0;
	if (level > 16383)
		level = 16383;
	__gus_lock();
	gus_set_synth_level((GUS_SYNTH_LEVEL * level + 8191) / 16383);
	__gus_unlock();
}

void seq_sysex(const unsigned char *data, int len)
{
	static const unsigned char gm_on[] = { 0xf0, 0x7e, 0x7f, 0x09, 0x01, 0xf7 };
	int chn;

	/* ALSA's sysex events start with their 0xf0 */
	if (len > 0 && data[0] == 0xf0)
	{
		data++;
		len--;
	}
	/* Master volume: 7f, any device, 04 01, the level's 14 bits LSB first */
	if (len >= 6 && data[0] == 0x7f && data[2] == 0x04 && data[3] == 0x01)
	{
		seq_master_volume((data[4] & 0x7f) | (data[5] & 0x7f) << 7);
		return;
	}
	if (!(len == (int) sizeof(gm_on) - 1 &&
	      memcmp(data, gm_on + 1, len) == 0) &&
	    !(len > 7 && data[0] == 0x41 && data[2] == 0x42 && data[3] == 0x12 &&
	      (data[4] == 0x40 || data[4] == 0) &&
	      data[5] == 0x00 && data[6] == 0x7f))
		return;

	__gus_lock();
	for (chn = 0; chn < 16; chn++)
	{
		channel_voices_off(chn);
		chn_info[chn].pgm_num = 0;
		reset_channel(chn);
	}
	memset(sustained, 0, sizeof(sustained));
	__gus_unlock();
}
