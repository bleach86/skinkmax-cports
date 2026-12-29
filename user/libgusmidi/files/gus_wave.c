/*
 * gus_wave.c: the GF1's wave table synth, Linux 2.4's OSS driver for it
 * (linux-2.4.37.11, drivers/sound/gus_wave.c), in user space on Skink
 * Max's GUS through libgus (dosgus.h).
 *
 * Copyright (C) by Hannu Savolainen 1993-1997
 *
 * OSS/Free for Linux is distributed under the GNU GENERAL PUBLIC LICENSE (GPL)
 * Version 2 (June 1991). See the "COPYING" file distributed with this software
 * for more info.
 *
 * Thomas Sailer    : ioctl code reworked (vmalloc/vfree removed)
 * Frank van de Pol : Fixed GUS MAX interrupt handling. Enabled simultanious
 *                    usage of CS4231A codec, GUS wave and MIDI for GUS MAX.
 * Bartlomiej Zolnierkiewicz : added some __init/__exit
 *
 * Skink Max: the synth's part alone (no PCM, mixer, MIDI port, timer or
 * InterWave), its voices, envelopes, volumes, pitch and voice allocation
 * as they were. The registers are libgus's, and cli() its lock (which
 * the GF1 interrupt, read at /dev/gus by libgus's thread, holds while
 * do_loop_irq and do_volume_irq run). A sample's wave data is a recording
 * (recordings.c), which goes into the card's memory as a note starts on
 * it, not as its instrument is loaded. The sample table takes back an
 * instrument's samples when libgusmidi.c makes room
 * (guswave_unload_patch), its slots reused. The output rate is the
 * card's (libgus), as freq_div_table has it. Pan on a playing note takes
 * the controller's 7 bits, as guswave_setup_voice does for a new one.
 * gus_reset is gus_wave_reset, libgus having its own. The synth has a
 * block of the card's voices, not all of it, its voice n the card's
 * first + n, so that a game's sound effects can play on the others
 * (libgus's queue), as the DOS games' sound systems shared the card
 * between their music and effects: the interrupts of the others go on to
 * the handlers libgus had, and the voices rest on a silent sample of the
 * synth's own in the card's memory, not at address 0, which libgus's
 * allocator gives out.
 */

#include <stdlib.h>
#include <string.h>

#include <dosgus.h>

#include "synth.h"

#define MAX_SAMPLE	1023

#define NOT_SAMPLE	0xffff

struct voice_info
{
	unsigned long   orig_freq;
	unsigned long   current_freq;
	unsigned long   mode;
	int             fixed_pitch;
	int             bender;
	int             bender_range;
	int             panning;
	int             midi_volume;
	unsigned int    initial_volume;
	unsigned int    current_volume;
	int             loop_irq_mode, loop_irq_parm;
#define LMODE_FINISH		1
	int             volume_irq_mode, volume_irq_parm;
#define VMODE_HALT		1
#define VMODE_ENVELOPE		2
#define VMODE_START_NOTE	3

	int             env_phase;
	unsigned char   env_rate[6];
	unsigned char   env_offset[6];

	/*
	 * Volume computation parameters for gus_volume()
	 */
	int		main_vol, expression_vol;

	/* Variables for "Ultraclick" removal */
	int             note_pending, volume_pending,
	                sample_pending;
	char            kill_pending;
	long            offset_pending;

};

struct voice_alloc_info voice_alloc;
struct channel_info chn_info[16];

static int      nr_voices = 0;
static int      first_voice;	/* the card's voice of the synth's 0 */
static uint32_t silent_addr;	/* where the voices rest */
static void     (*other_wave_irq)(unsigned int, unsigned int, unsigned int);
static void     (*other_volume_irq)(unsigned int, unsigned int, unsigned int);
static unsigned gus_rate;
static uint8_t *gus_memory;

static struct voice_info voices[32];

static struct patch_info samples[MAX_SAMPLE + 1];
static struct recording *sample_recordings[MAX_SAMPLE + 1];
static int      sample_map[32];
/* What each voice is playing, in the card's memory until it stops */
static struct recording *playing[32];
/* What it plays once it's quiet (VMODE_START_NOTE), kept there until then */
static struct recording *waiting[32];
static unsigned short free_samples[MAX_SAMPLE];
static int      nr_free_samples;

static int      patch_table[MAX_PATCH];
static int      patch_map[32];

int note_to_freq(int note_num);
unsigned long compute_finetune(unsigned long base_freq, int bend, int range,
		 int vibrato_cents);
static void     compute_and_set_volume(int voice, int volume, int ramp_time);
static void     compute_volume(int voice, int volume);
static void     do_volume_irq(int voice);
static int      guswave_start_note2(int voice, int note_num, int volume);

#define	INSTANT_RAMP		-1	/* Instant change. No ramping */
#define FAST_RAMP		0	/* Fastest possible ramp */

#define save_flags(flags)	((void)(flags))
#define cli()			__gus_lock()
#define restore_flags(flags)	__gus_unlock()

static void reset_sample_memory(void)
{
	int i;

	for (i = 0; i <= MAX_SAMPLE; i++)
		sample_recordings[i] = NULL;
	for (i = 0; i < 32; i++)
		sample_map[i] = -1;
	for (i = 0; i < 32; i++)
		patch_map[i] = -1;

	/* Slot 0 is never used: the sample lists end at it */
	nr_free_samples = 0;
	for (i = MAX_SAMPLE; i >= 1; i--)
		free_samples[nr_free_samples++] = i;

	for (i = 0; i < MAX_PATCH; i++)
		patch_table[i] = NOT_SAMPLE;
}

static void gus_write8(int reg, unsigned int data)
{
	__gus_outregb(reg, data);
}

static unsigned char gus_read8(int reg)
{
	return __gus_inregb(reg);
}

static void gus_write16(int reg, unsigned int data)
{
	__gus_outregw(reg, data);
}

static unsigned short gus_read16(int reg)
{
	return __gus_inregw(reg);
}

static void gus_write_addr(int reg, unsigned long address, int frac, int is16bit)
{
	/* Writes an 24 bit memory address */
	unsigned long   hold_address;
	unsigned long   flags;

	save_flags(flags);
	cli();
	if (is16bit)
	{
		/*
		 * Special processing required for 16 bit patches
		 */

		hold_address = address;
		address = address >> 1;
		address &= 0x0001ffffL;
		address |= (hold_address & 0x000c0000L);
	}
	gus_write16(reg, (unsigned short) ((address >> 7) & 0xffff));
	gus_write16(reg + 1, (unsigned short) ((address << 9) & 0xffff)
		    + (frac << 5));
	/* Could writing twice fix problems with GUS_VOICE_POS()? Let's try. */
	__gus_delay();
	gus_write16(reg, (unsigned short) ((address >> 7) & 0xffff));
	gus_write16(reg + 1, (unsigned short) ((address << 9) & 0xffff)
		    + (frac << 5));
	restore_flags(flags);
}

static void gus_select_voice(int voice)
{
	if (voice < 0 || voice >= nr_voices)
		return;
	__gus_select_voice(first_voice + voice);
}

/* The synth's voices: the card's count, 14 at least, is libgus's
   (gus_reset), the synth having a block of them */
static void gus_select_max_voices(int nvoices)
{
	if (nvoices < 1)
		nvoices = 1;
	if (nvoices > 32)
		nvoices = 32;

	voice_alloc.max_voice = nr_voices = nvoices;
}

static void gus_voice_on(unsigned int mode)
{
	gus_write8(0x00, (unsigned char) (mode & 0xfc));
	__gus_delay();
	gus_write8(0x00, (unsigned char) (mode & 0xfc));
}

static void gus_voice_off(void)
{
	gus_write8(0x00, gus_read8(0x00) | 0x03);
}

static void gus_voice_freq(unsigned long freq)
{
	unsigned long   divisor = gus_rate;
	unsigned short  fc;

	fc = (unsigned short) (((freq << 9) + (divisor >> 1)) / divisor);
	fc = fc << 1;

	gus_write16(0x01, fc);
}

static void gus_voice_volume(unsigned int vol)
{
	gus_write8(0x0d, 0x03);	/* Stop ramp before setting volume */
	gus_write16(0x09, (unsigned short) (vol << 4));
}

static void gus_voice_balance(unsigned int balance)
{
	gus_write8(0x0c, (unsigned char) (balance & 0xff));
}

static void gus_ramp_range(unsigned int low, unsigned int high)
{
	gus_write8(0x07, (unsigned char) ((low >> 4) & 0xff));
	gus_write8(0x08, (unsigned char) ((high >> 4) & 0xff));
}

static void gus_ramp_rate(unsigned int scale, unsigned int rate)
{
	gus_write8(0x06, (unsigned char) (((scale & 0x03) << 6) | (rate & 0x3f)));
}

static void gus_rampon(unsigned int m)
{
	unsigned char   mode = (unsigned char) (m & 0xff);

	gus_write8(0x0d, mode & 0xfc);
	__gus_delay();
	gus_write8(0x0d, mode & 0xfc);
}

static void gus_rampoff(void)
{
	gus_write8(0x0d, 0x03);
}

static void stop_playing(int voice)
{
	if (playing[voice])
		recording_stop(playing[voice]);
	playing[voice] = NULL;
}

static void stop_waiting(int voice)
{
	if (waiting[voice])
		recording_stop(waiting[voice]);
	waiting[voice] = NULL;
}

static void gus_voice_init(int voice)
{
	unsigned long   flags;

	save_flags(flags);
	cli();
	gus_select_voice(voice);
	gus_voice_volume(0);
	gus_voice_off();
	gus_write_addr(0x0a, silent_addr, 0, 0);	/* On the silent sample */
	gus_write8(0x00, 0x03);	/* Voice off */
	gus_write8(0x0d, 0x03);	/* Ramping off */
	voice_alloc.map[voice] = 0;
	voice_alloc.alloc_times[voice] = 0;
	stop_playing(voice);
	stop_waiting(voice);
	restore_flags(flags);

}

static void gus_voice_init2(int voice)
{
	voices[voice].panning = 0;
	voices[voice].mode = 0;
	voices[voice].orig_freq = 20000;
	voices[voice].current_freq = 20000;
	voices[voice].bender = 0;
	voices[voice].bender_range = 200;
	voices[voice].initial_volume = 0;
	voices[voice].current_volume = 0;
	voices[voice].loop_irq_mode = 0;
	voices[voice].loop_irq_parm = 0;
	voices[voice].volume_irq_mode = 0;
	voices[voice].volume_irq_parm = 0;
	voices[voice].env_phase = 0;
	voices[voice].main_vol = 127;
	voices[voice].expression_vol = 127;
	voices[voice].sample_pending = -1;
	voices[voice].fixed_pitch = 0;
}

/* The volume its envelope has it at: an offset is a volume's top 8 bits,
   as the DOS drivers take it, so what it's short of full comes off the
   note's */
static unsigned int envelope_volume(int voice)
{
	int phase = voices[voice].env_phase, vol = voices[voice].initial_volume;

	if ((voices[voice].mode & WAVE_ENVELOPES) && phase >= 0 && phase < 6)
		vol -= (255 - voices[voice].env_offset[phase]) * 16;
	return vol > 0 ? vol : 0;
}

/* Its volume ramped on to vol, with an interrupt there; the voice selected
   and the lock held */
static void ramp_to(int voice, unsigned int prev_vol, unsigned int vol)
{
	if (vol > prev_vol)
	{
		if (vol >= (4096 - 64))
			vol = 4096 - 65;
		gus_ramp_range(0, vol);
		gus_rampon(0x20);	/* Increasing volume, with IRQ */
	}
	else
	{
		if (vol <= 64)
			vol = 65;
		gus_ramp_range(vol, 4030);
		gus_rampon(0x60);	/* Decreasing volume, with IRQ */
	}
	voices[voice].current_volume = vol;
}

static void step_envelope(int voice)
{
	unsigned        vol, prev_vol, phase;
	unsigned char   rate;
	long int        flags;

	if (voices[voice].mode & WAVE_SUSTAIN_ON && voices[voice].env_phase == 2)
	{
		save_flags(flags);
		cli();
		gus_select_voice(voice);
		gus_rampoff();
		restore_flags(flags);
		return;
		/*
		 * Sustain phase begins. Continue envelope after receiving note off.
		 */
	}
	if (voices[voice].env_phase >= 5)
	{
		/* Envelope finished. Shoot the voice down */
		gus_voice_init(voice);
		return;
	}
	prev_vol = voices[voice].current_volume;
	phase = ++voices[voice].env_phase;
	compute_volume(voice, voices[voice].midi_volume);
	vol = envelope_volume(voice);
	rate = voices[voice].env_rate[phase];

	save_flags(flags);
	cli();
	gus_select_voice(voice);

	gus_voice_volume(prev_vol);


	gus_write8(0x06, rate);	/* Ramping rate */

	voices[voice].volume_irq_mode = VMODE_ENVELOPE;

	if (((vol - prev_vol) / 64) == 0)	/* No significant volume change */
	{
		restore_flags(flags);
		step_envelope(voice);		/* Continue the envelope on the next step */
		return;
	}
	ramp_to(voice, prev_vol, vol);
	restore_flags(flags);
}

static void init_envelope(int voice)
{
	voices[voice].env_phase = -1;
	voices[voice].current_volume = 64;

	step_envelope(voice);
}

/* With the lock held, which the caller lets go */
static void start_release(int voice)
{
	if (gus_read8(0x00) & 0x03)
		return;		/* Voice already stopped */

	voices[voice].env_phase = 2;	/* Will be incremented by step_envelope */

	voices[voice].current_volume = voices[voice].initial_volume =
						gus_read16(0x09) >> 4;	/* Get current volume */

	voices[voice].mode &= ~WAVE_SUSTAIN_ON;
	gus_rampoff();
	step_envelope(voice);
}

static void gus_voice_fade(int voice)
{
	int instr_no = sample_map[voice];
	long int flags;

	save_flags(flags);
	cli();
	gus_select_voice(voice);

	if (instr_no < 0 || instr_no > MAX_SAMPLE)
	{
		gus_write8(0x00, 0x03);	/* Hard stop */
		voice_alloc.map[voice] = 0;
		restore_flags(flags);
		return;
	}

	if (voices[voice].mode & WAVE_ENVELOPES)
	{
		start_release(voice);
		restore_flags(flags);
		return;
	}
	/*
	 * Ramp the volume down but not too quickly.
	 */
	if ((int) (gus_read16(0x09) >> 4) < 100)	/* Get current volume */
	{
		gus_voice_off();
		gus_rampoff();
		gus_voice_init(voice);
		restore_flags(flags);
		return;
	}
	gus_ramp_range(65, 4030);
	gus_ramp_rate(2, 4);
	gus_rampon(0x40 | 0x20);	/* Down, once, with IRQ */
	voices[voice].volume_irq_mode = VMODE_HALT;
	restore_flags(flags);
}

static void gus_wave_reset(void)
{
	int i;

	gus_select_max_voices(nr_voices);

	for (i = 0; i < nr_voices; i++)
	{
		gus_voice_init(i);	/* Turn voice off */
		gus_voice_init2(i);
	}
}

int guswave_set_instr(int voice, int instr_no)
{
	int sample_no;

	if (instr_no < 0 || instr_no >= MAX_PATCH)
		instr_no = 0;	/* Default to acoustic piano */

	if (voice < 0 || voice > 31)
		return -1;

	if (voices[voice].volume_irq_mode == VMODE_START_NOTE)
	{
		voices[voice].sample_pending = instr_no;
		return 0;
	}
	sample_no = patch_table[instr_no];
	patch_map[voice] = -1;

	if (sample_no == NOT_SAMPLE)
	{
		return -1;	/* Patch not defined */
	}
	if (!sample_recordings[sample_no])	/* Sample not loaded */
	{
		return -1;
	}
	sample_map[voice] = sample_no;
	patch_map[voice] = instr_no;
	return 0;
}

int guswave_kill_note(int voice, int note, int velocity)
{
	unsigned long flags;

	save_flags(flags);
	cli();
	/* voice_alloc.map[voice] = 0xffff; */
	if (voices[voice].volume_irq_mode == VMODE_START_NOTE)
	{
		voices[voice].kill_pending = 1;
		restore_flags(flags);
	}
	else
	{
		restore_flags(flags);
		gus_voice_fade(voice);
	}

	return 0;
}

static void compute_volume(int voice, int volume)
{
	if (volume < 128)
		voices[voice].midi_volume = volume;

	voices[voice].initial_volume =
		gus_volume(voices[voice].midi_volume, voices[voice].main_vol,
			voices[voice].expression_vol);

	if (voices[voice].initial_volume > 4030)
		voices[voice].initial_volume = 4030;
}

static void compute_and_set_volume(int voice, int volume, int ramp_time)
{
	int curr, target, rate;
	unsigned long flags;

	compute_volume(voice, volume);
	voices[voice].current_volume = target = envelope_volume(voice);

	save_flags(flags);
	cli();
	/*
	 * CAUTION! Interrupts disabled. Enable them before returning
	 */

	gus_select_voice(voice);

	curr = gus_read16(0x09) >> 4;

	if (ramp_time == INSTANT_RAMP)
	{
		gus_rampoff();
		gus_voice_volume(target);
		restore_flags(flags);
		return;
	}
	if (ramp_time == FAST_RAMP)
		rate = 63;
	else
		rate = 16;
	gus_ramp_rate(0, rate);

	if ((target - curr) / 64 == 0)	/* Close enough to target. */
	{
		gus_rampoff();
		gus_voice_volume(target);
		restore_flags(flags);
		return;
	}
	if (target > curr)
	{
		if (target > (4095 - 65))
			target = 4095 - 65;
		gus_ramp_range(curr, target);
		gus_rampon(0x00);	/* Ramp up, once, no IRQ */
	}
	else
	{
		if (target < 65)
			target = 65;

		gus_ramp_range(target, curr);
		gus_rampon(0x40);	/* Ramp down, once, no irq */
	}
	restore_flags(flags);
}

static void dynamic_volume_change(int voice)
{
	unsigned char status;
	int vol, prev_vol;
	unsigned long flags;

	save_flags(flags);
	cli();
	gus_select_voice(voice);
	status = gus_read8(0x00);	/* Get voice status */
	restore_flags(flags);

	if (status & 0x03)
		return;		/* Voice was not running */

	if (!(voices[voice].mode & WAVE_ENVELOPES))
	{
		compute_and_set_volume(voice, voices[voice].midi_volume, 1);
		return;
	}

	/*
	 * Voice is running and has envelopes.
	 */

	save_flags(flags);
	cli();
	gus_select_voice(voice);
	status = gus_read8(0x0d);	/* Ramping status */
	restore_flags(flags);

	if (status & 0x03)	/* Sustain phase? */
	{
		compute_and_set_volume(voice, voices[voice].midi_volume, 1);
		return;
	}
	if (voices[voice].env_phase < 0)
		return;

	/* On its way to the next phase: from here, and to there, louder or
	   quieter by the change */
	prev_vol = voices[voice].initial_volume;
	compute_volume(voice, voices[voice].midi_volume);
	if (voices[voice].volume_irq_mode != VMODE_ENVELOPE)
		return;
	save_flags(flags);
	cli();
	gus_select_voice(voice);
	gus_rampoff();
	vol = (gus_read16(0x09) >> 4) + (int) voices[voice].initial_volume - prev_vol;
	vol = vol < 0 ? 0 : vol > 4030 ? 4030 : vol;
	gus_voice_volume(vol);
	ramp_to(voice, vol, envelope_volume(voice));
	restore_flags(flags);

}

void guswave_controller(int voice, int ctrl_num, int value)
{
	unsigned long   flags;
	unsigned long   freq;

	if (voice < 0 || voice > 31)
		return;

	switch (ctrl_num)
	{
		case CTRL_PITCH_BENDER:
			voices[voice].bender = value;

			if (voices[voice].volume_irq_mode != VMODE_START_NOTE)
			{
				freq = compute_finetune(voices[voice].orig_freq, value, voices[voice].bender_range, 0);
				voices[voice].current_freq = freq;

				save_flags(flags);
				cli();
				gus_select_voice(voice);
				gus_voice_freq(freq);
				restore_flags(flags);
			}
			break;

		case CTRL_PITCH_BENDER_RANGE:
			voices[voice].bender_range = value;
			break;
		case CTL_EXPRESSION:
			value /= 128;
		case CTRL_EXPRESSION:
			voices[voice].expression_vol = value;
			if (voices[voice].volume_irq_mode != VMODE_START_NOTE)
				dynamic_volume_change(voice);
			break;

		case CTL_PAN:
			/* The controller's 7 bits, as guswave_setup_voice
			   takes them */
			voices[voice].panning = ((value >> 7) * 2) - 128;
			break;

		case CTL_MAIN_VOLUME:
			value /= 128;

		case CTRL_MAIN_VOLUME:
			voices[voice].main_vol = value;
			if (voices[voice].volume_irq_mode != VMODE_START_NOTE)
				dynamic_volume_change(voice);
			break;

		default:
			break;
	}
}

/*
 * Find a sample within a patch so that the note_freq is between low_note
 * and high_note.
 */
static int find_sample(int patch, unsigned long note_freq)
{
	int sample, best_sample, best_delta, delta_freq, samplep;

	if ((samplep = patch_table[patch]) == NOT_SAMPLE)
	{
		return -1;
	}
	sample = -1;

	best_sample = samplep;
	best_delta = 1000000;
	while (samplep != 0 && samplep != NOT_SAMPLE && sample == -1)
	{
		delta_freq = note_freq - samples[samplep].base_note;
		if (delta_freq < 0)
			delta_freq = -delta_freq;
		if (delta_freq < best_delta)
		{
			best_sample = samplep;
			best_delta = delta_freq;
		}
		if (samples[samplep].low_note <= note_freq &&
			note_freq <= samples[samplep].high_note)
		{
			sample = samplep;
		}
		else
			samplep = samples[samplep].key;	/* Link to next sample */
	  }
	if (sample == -1)
		sample = best_sample;
	return sample;
}

int guswave_read_sample(int instr, int note)
{
	int sample;

	__gus_lock();
	sample = find_sample(instr, note_to_freq(note));
	__gus_unlock();
	return sample < 0 ? -1 : recording_read(&sample_recordings[sample]);
}

static int guswave_start_note2(int voice, int note_num, int volume)
{
	int sample;
	int is16bits, halved, len, loop_start, loop_end, patch, pan;
	unsigned long   note_freq, base_note, freq, flags;
	unsigned char   mode = 0;
	long            addr;

	if (voice < 0 || voice > 31)
	{
		return -1;
	}
	if (note_num == 255)
	{
		if (voices[voice].mode & WAVE_ENVELOPES)
		{
			voices[voice].midi_volume = volume;
			dynamic_volume_change(voice);
			return 0;
		}
		compute_and_set_volume(voice, volume, 1);
		return 0;
	}
	if ((patch = patch_map[voice]) == -1)
		return -1;
	note_freq = note_to_freq(note_num);
	if ((sample = find_sample(patch, note_freq)) == -1)
	{
		return -1;
	}
	voices[voice].mode = samples[sample].mode;

	if (voices[voice].mode & WAVE_ENVELOPES)
	{
		int i;

		for (i = 0; i < 6; i++)
		{
			voices[voice].env_rate[i] = samples[sample].env_rate[i];
			voices[voice].env_offset[i] = samples[sample].env_offset[i];
		}
	}
	sample_map[voice] = sample;

	if (voices[voice].fixed_pitch)	/* Fixed pitch */
	{
		  freq = samples[sample].base_freq;
	}
	else
	{
		base_note = samples[sample].base_note / 100;
		note_freq /= 100;

		freq = samples[sample].base_freq * note_freq / base_note;
	}

	voices[voice].orig_freq = freq;

	/*
	 * Since the pitch bender may have been set before playing the note, we
	 * have to calculate the bending now.
	 */

	freq = compute_finetune(voices[voice].orig_freq, voices[voice].bender,
				voices[voice].bender_range, 0);
	voices[voice].current_freq = freq;

	pan = (samples[sample].panning + voices[voice].panning) / 32;
	pan += 7;
	if (pan < 0)
		pan = 0;
	if (pan > 15)
		pan = 15;

	/*************************************************************************
	 *    CAUTION!        Interrupts disabled. Don't return before enabling
	 *************************************************************************/

	save_flags(flags);
	cli();
	gus_select_voice(voice);
	gus_voice_off();
	gus_rampoff();

	/* The recording into the card's memory, if it isn't there. A stopped
	   voice still puts out the sample it's on, so this one is silent
	   before what it played can go */
	gus_voice_volume(0);
	stop_playing(voice);
	addr = recording_play(sample_recordings[sample], &is16bits);
	if (addr < 0)
	{
		gus_voice_init(voice);
		restore_flags(flags);
		return -1;
	}
	playing[voice] = sample_recordings[sample];
	stop_waiting(voice);

	/* It can be there as 8-bit though it's 16-bit: half the bytes */
	halved = (samples[sample].mode & WAVE_16_BITS) && !is16bits;
	len = samples[sample].len >> halved;
	loop_start = samples[sample].loop_start >> halved;
	loop_end = samples[sample].loop_end >> halved;
	if (is16bits)
		mode |= 0x04;	/* 16 bits */

	restore_flags(flags);

	if (voices[voice].mode & WAVE_ENVELOPES)
	{
		compute_volume(voice, volume);
		init_envelope(voice);
	}
	else
	{
		compute_and_set_volume(voice, volume, 0);
	}

	save_flags(flags);
	cli();
	gus_select_voice(voice);

	if (samples[sample].mode & WAVE_LOOP_BACK)
		gus_write_addr(0x0a, addr + len -
			voices[voice].offset_pending, 0, is16bits);	/* start=end */
	else
		gus_write_addr(0x0a, addr + voices[voice].offset_pending, 0, is16bits);	/* Sample start=begin */

	if (samples[sample].mode & WAVE_LOOPING)
	{
		mode |= 0x08;

		if (samples[sample].mode & WAVE_BIDIR_LOOP)
			mode |= 0x10;

		if (samples[sample].mode & WAVE_LOOP_BACK)
		{
			gus_write_addr(0x0a, addr + loop_end -
					   voices[voice].offset_pending,
					   (samples[sample].fractions >> 4) & 0x0f, is16bits);
			mode |= 0x40;
		}
		gus_write_addr(0x02, addr + loop_start,
			samples[sample].fractions & 0x0f, is16bits);	/* Loop start location */
		gus_write_addr(0x04, addr + loop_end,
			(samples[sample].fractions >> 4) & 0x0f, is16bits);	/* Loop end location */
	}
	else
	{
		mode |= 0x20;	/* Loop IRQ at the end */
		voices[voice].loop_irq_mode = LMODE_FINISH;	/* Ramp down at the end */
		voices[voice].loop_irq_parm = 1;
		gus_write_addr(0x02, addr, 0, is16bits);	/* Loop start location */
		gus_write_addr(0x04, addr + len - 1,
			(samples[sample].fractions >> 4) & 0x0f, is16bits);	/* Loop end location */
	}
	gus_voice_freq(freq);
	gus_voice_balance(pan);
	gus_voice_on(mode);
	restore_flags(flags);

	return 0;
}

/*
 * New guswave_start_note by Andrew J. Robinson attempts to minimize clicking
 * when the note playing on the voice is changed.  It uses volume
 * ramping.
 */

int guswave_start_note(int voice, int note_num, int volume)
{
	long int flags;
	int mode, sample;
	int ret_val = 0;

	save_flags(flags);
	cli();
	if (note_num == 255)
	{
		if (voices[voice].volume_irq_mode == VMODE_START_NOTE)
		{
			voices[voice].volume_pending = volume;
		}
		else
		{
			ret_val = guswave_start_note2(voice, note_num, volume);
		}
	}
	else
	{
		gus_select_voice(voice);
		mode = gus_read8(0x00);
		if (mode & 0x20)
			gus_write8(0x00, mode & 0xdf);	/* No interrupt! */

		voices[voice].offset_pending = 0;
		voices[voice].kill_pending = 0;
		voices[voice].volume_irq_mode = 0;
		voices[voice].loop_irq_mode = 0;

		if (voices[voice].sample_pending >= 0)
		{
			restore_flags(flags);	/* Run temporarily with interrupts enabled */
			guswave_set_instr(voice, voices[voice].sample_pending);
			voices[voice].sample_pending = -1;
			save_flags(flags);
			cli();
			gus_select_voice(voice);	/* Reselect the voice (just to be sure) */
		}
		if ((mode & 0x01) || (int) ((gus_read16(0x09) >> 4) < (unsigned) 2065))
		{
			ret_val = guswave_start_note2(voice, note_num, volume);
		}
		else
		{
			voices[voice].note_pending = note_num;
			voices[voice].volume_pending = volume;
			voices[voice].volume_irq_mode = VMODE_START_NOTE;
			stop_waiting(voice);
			if (patch_map[voice] != -1 &&
			    (sample = find_sample(patch_map[voice],
						  note_to_freq(note_num))) != -1)
			{
				waiting[voice] = sample_recordings[sample];
				recording_wait(waiting[voice]);
			}

			gus_rampoff();
			gus_ramp_range(2000, 4065);
			gus_ramp_rate(0, 63);	/* Fastest possible rate */
			gus_rampon(0x20 | 0x40);	/* Ramp down, once, irq */
		}
	}
	restore_flags(flags);
	return ret_val;
}

void guswave_reset(void)
{
	int i;

	__gus_lock();
	for (i = 0; i < 32; i++)
	{
		gus_voice_init(i);
		gus_voice_init2(i);
	}
	__gus_unlock();
}

void guswave_stop_voice(int voice)
{
	gus_voice_init(voice);
}

/* A voice's order to be stopped for another's room: 0 its note is over
   and dying away, 1 it isn't, 2 its next note is about to start */
static int stop_order(int voice)
{
	if (voices[voice].volume_irq_mode == VMODE_START_NOTE)
		return 2;
	if ((voices[voice].mode & WAVE_ENVELOPES) ?
	    voices[voice].env_phase > 2 :
	    voices[voice].volume_irq_mode == VMODE_HALT)
		return 0;
	return 1;
}

int guswave_stop_one(void)
{
	int v, best = -1, order, best_order = 0, bytes;

	for (v = 0; v < nr_voices; v++)
	{
		if (!playing[v])
			continue;
		order = stop_order(v);
		if (best < 0 || order < best_order || (order == best_order &&
		    voice_alloc.alloc_times[v] < voice_alloc.alloc_times[best]))
		{
			best = v;
			best_order = order;
		}
	}
	if (best < 0)
		return -1;
	bytes = recording_bytes(playing[best]);
	gus_voice_init(best);
	return bytes;
}

int guswave_load_patch(const struct patch_info *patch_in,
		       struct recording *recording)
{
	struct patch_info patch;
	int instr, slot;

	memcpy(&patch, patch_in, sizeof(patch));

	if (nr_free_samples == 0)
	{
		  return -1;
	}

	if (patch.mode & WAVE_ROM)
		return -2;

	instr = patch.instr_no;

	if (instr < 0 || instr >= MAX_PATCH)
	{
		return -2;
	}
	if (patch.len <= 0)
	{
		return -2;
	}
	if (patch.mode & WAVE_LOOPING)
	{
		if (patch.loop_start < 0 || patch.loop_start >= patch.len)
		{
			return -2;
		}
		if (patch.loop_end < patch.loop_start || patch.loop_end > patch.len)
		{
			return -2;
		}
	}

	slot = free_samples[--nr_free_samples];
	sample_recordings[slot] = recording;

	/*
	 * Tremolo is not possible with envelopes
	 */

	if (patch.mode & WAVE_ENVELOPES)
		patch.mode &= ~WAVE_TREMOLO;

	if (!(patch.mode & WAVE_FRACTIONS))
	{
		  patch.fractions = 0;
	}
	memcpy((char *) &samples[slot], &patch, sizeof(patch));

	/*
	 * Link this_one sample to the list of samples for patch 'instr'.
	 */

	samples[slot].key = patch_table[instr];
	patch_table[instr] = slot;

	return 0;
}

void guswave_unload_patch(int instr)
{
	int s, next, v;

	for (s = patch_table[instr]; s != 0 && s != NOT_SAMPLE; s = next)
	{
		next = samples[s].key;
		recording_put(sample_recordings[s]);
		sample_recordings[s] = NULL;
		free_samples[nr_free_samples++] = s;
		for (v = 0; v < 32; v++)
			if (sample_map[v] == s)
				sample_map[v] = -1;
	}
	patch_table[instr] = NOT_SAMPLE;
	for (v = 0; v < 32; v++)
		if (patch_map[v] == instr)
			patch_map[v] = -1;
}

int guswave_patch_busy(int instr)
{
	int v, busy = 0;

	__gus_lock();
	for (v = 0; v < nr_voices && !busy; v++)
	{
		if (voices[v].volume_irq_mode == VMODE_START_NOTE &&
		    voices[v].sample_pending == instr)
			busy = 1;
		if (patch_map[v] != instr)
			continue;
		gus_select_voice(v);
		if (voice_alloc.map[v] != 0 || !(gus_read8(0x00) & 0x03))
			busy = 1;
	}
	__gus_unlock();
	return busy;
}

void guswave_setup_voice(int voice, int chn)
{
	struct channel_info *info = &chn_info[chn];

	guswave_set_instr(voice, info->pgm_num);
	voices[voice].expression_vol = info->controllers[CTL_EXPRESSION];	/* Just MSB */
	voices[voice].main_vol = info->controllers[CTL_MAIN_VOLUME];
	voices[voice].panning = (info->controllers[CTL_PAN] * 2) - 128;
	voices[voice].bender = 0;
	voices[voice].bender_range = info->bender_range;

	/* As OSS: set once a voice plays channel 10, as the voices'
	   state is only reset with the synth */
	voices[voice].fixed_pitch = chn == 9;
}

void guswave_bender(int voice, int value)
{
	int freq;
	unsigned long   flags;

	voices[voice].bender = value - 8192;
	freq = compute_finetune(voices[voice].orig_freq, value - 8192, voices[voice].bender_range, 0);
	voices[voice].current_freq = freq;

	save_flags(flags);
	cli();
	gus_select_voice(voice);
	gus_voice_freq(freq);
	restore_flags(flags);
}

int guswave_alloc(int chn, int note, struct voice_alloc_info *alloc)
{
	int i, p, best = -1, best_time = 0x7fffffff;

	p = alloc->ptr;
	/*
	 * First look for a completely stopped voice
	 */

	for (i = 0; i < alloc->max_voice; i++)
	{
		if (alloc->map[p] == 0)
		{
			alloc->ptr = p;
			return p;
		}
		if (alloc->alloc_times[p] < best_time)
		{
			best = p;
			best_time = alloc->alloc_times[p];
		}
		p = (p + 1) % alloc->max_voice;
	}

	/*
	 * Then look for a releasing voice
	 */

	for (i = 0; i < alloc->max_voice; i++)
	{
		if (alloc->map[p] == 0xffff)
		{
			alloc->ptr = p;
			return p;
		}
		p = (p + 1) % alloc->max_voice;
	}
	if (best >= 0)
		p = best;

	alloc->ptr = p;
	return p;
}

static void do_loop_irq(int voice)
{
	unsigned char   tmp;
	int             mode;
	unsigned long   flags;

	save_flags(flags);
	cli();
	gus_select_voice(voice);

	tmp = gus_read8(0x00);
	tmp &= ~0x20;		/*
				 * Disable wave IRQ for this_one voice
				 */
	gus_write8(0x00, tmp);

	if (tmp & 0x03)		/* Voice stopped */
		voice_alloc.map[voice] = 0;

	mode = voices[voice].loop_irq_mode;
	voices[voice].loop_irq_mode = 0;

	switch (mode)
	{
		case LMODE_FINISH:	/*
					 * Final loop finished, shoot volume down
					 */

			if ((int) (gus_read16(0x09) >> 4) < 100)	/*
									 * Get current volume
									 */
			{
				gus_voice_off();
				gus_rampoff();
				gus_voice_init(voice);
				break;
			}
			gus_ramp_range(65, 4065);
			gus_ramp_rate(0, 63);		/*
							 * Fastest possible rate
							 */
			gus_rampon(0x20 | 0x40);	/*
							 * Ramp down, once, irq
							 */
			voices[voice].volume_irq_mode = VMODE_HALT;
			break;

		default:
			break;
	}
	restore_flags(flags);
}

static void do_volume_irq(int voice)
{
	unsigned char tmp;
	int mode;
	unsigned long flags;

	save_flags(flags);
	cli();

	gus_select_voice(voice);
	tmp = gus_read8(0x0d);
	tmp &= ~0x20;		/*
				 * Disable volume ramp IRQ
				 */
	gus_write8(0x0d, tmp);

	mode = voices[voice].volume_irq_mode;
	voices[voice].volume_irq_mode = 0;

	switch (mode)
	{
		case VMODE_HALT:	/* Decay phase finished */
			gus_voice_init(voice);
			break;

		case VMODE_ENVELOPE:
			gus_rampoff();
			step_envelope(voice);
			break;

		case VMODE_START_NOTE:
			guswave_start_note2(voice,
				      voices[voice].note_pending, voices[voice].volume_pending);
			if (voices[voice].kill_pending)
				guswave_kill_note(voice,
					  voices[voice].note_pending, 0);

			if (voices[voice].sample_pending >= 0)
			{
				guswave_set_instr(voice,
					voices[voice].sample_pending);
				voices[voice].sample_pending = -1;
			}
			break;

		default:
			break;
	}
	restore_flags(flags);
}

/* libgus's GF1 interrupt, a voice's wave or volume ramp: as gus_voice_irq
   hands them on (libgus takes one of each per voice per interrupt) */
static void wave_irq(unsigned int voice, unsigned int voice_ctl,
		     unsigned int volume_ctl)
{
	int v = (int) voice - first_voice;

	if (v >= 0 && v < nr_voices)
		do_loop_irq(v);
	else if (other_wave_irq)
		other_wave_irq(voice, voice_ctl, volume_ctl);
}

static void volume_irq(unsigned int voice, unsigned int voice_ctl,
		       unsigned int volume_ctl)
{
	int v = (int) voice - first_voice;

	if (v >= 0 && v < nr_voices)
		do_volume_irq(v);
	else if (other_volume_irq)
		other_volume_irq(voice, voice_ctl, volume_ctl);
}

void gus_wave_open(uint8_t *memory, unsigned rate, int first, int nvoices,
		   uint32_t silence)
{
	int i;

	__gus_lock();
	gus_memory = memory;
	/* A silent sample for the voices to rest on, poked for the core's
	   cache to see it with the chip running */
	silent_addr = silence;
	for (i = 0; i < 32; i++)
	{
		gus_memory[silence + i] = 0;
		__gus_poke(silence + i, 0);
	}
	gus_rate = rate;
	first_voice = first;
	nr_voices = nvoices;
	memset(&voice_alloc, 0, sizeof(voice_alloc));
	reset_sample_memory();
	gus_wave_reset();
	other_wave_irq = gus.wt_callback;
	other_volume_irq = gus.vl_callback;
	gus.wt_callback = wave_irq;
	gus.vl_callback = volume_irq;
	__gus_unlock();
}

void gus_wave_close(void)
{
	__gus_lock();
	gus.wt_callback = other_wave_irq;
	gus.vl_callback = other_volume_irq;
	gus_wave_reset();
	gus_memory = NULL;
	nr_voices = 0;
	__gus_unlock();
}

/* As Linux 2.4's drivers/sound/sequencer.c, with its tuning.h */

static unsigned short semitone_tuning[24] =
{
/*   0 */ 10000, 10595, 11225, 11892, 12599, 13348, 14142, 14983,
/*   8 */ 15874, 16818, 17818, 18877, 20000, 21189, 22449, 23784,
/*  16 */ 25198, 26697, 28284, 29966, 31748, 33636, 35636, 37755
};

static unsigned short cent_tuning[100] =
{
/*   0 */ 10000, 10006, 10012, 10017, 10023, 10029, 10035, 10041,
/*   8 */ 10046, 10052, 10058, 10064, 10070, 10075, 10081, 10087,
/*  16 */ 10093, 10099, 10105, 10110, 10116, 10122, 10128, 10134,
/*  24 */ 10140, 10145, 10151, 10157, 10163, 10169, 10175, 10181,
/*  32 */ 10187, 10192, 10198, 10204, 10210, 10216, 10222, 10228,
/*  40 */ 10234, 10240, 10246, 10251, 10257, 10263, 10269, 10275,
/*  48 */ 10281, 10287, 10293, 10299, 10305, 10311, 10317, 10323,
/*  56 */ 10329, 10335, 10341, 10347, 10353, 10359, 10365, 10371,
/*  64 */ 10377, 10383, 10389, 10395, 10401, 10407, 10413, 10419,
/*  72 */ 10425, 10431, 10437, 10443, 10449, 10455, 10461, 10467,
/*  80 */ 10473, 10479, 10485, 10491, 10497, 10503, 10509, 10515,
/*  88 */ 10521, 10528, 10534, 10540, 10546, 10552, 10558, 10564,
/*  96 */ 10570, 10576, 10582, 10589
};

int note_to_freq(int note_num)
{

	/*
	 * This routine converts a midi note to a frequency (multiplied by 1000)
	 */

	int note, octave, note_freq;
	static int notes[] =
	{
		261632, 277189, 293671, 311132, 329632, 349232,
		369998, 391998, 415306, 440000, 466162, 493880
	};

#define BASE_OCTAVE	5

	octave = note_num / 12;
	note = note_num % 12;

	note_freq = notes[note];

	if (octave < BASE_OCTAVE)
		note_freq >>= (BASE_OCTAVE - octave);
	else if (octave > BASE_OCTAVE)
		note_freq <<= (octave - BASE_OCTAVE);

	/*
	 * note_freq >>= 1;
	 */

	return note_freq;
}

unsigned long compute_finetune(unsigned long base_freq, int bend, int range,
		 int vibrato_cents)
{
	unsigned long amount;
	int negative, semitones, cents, multiplier = 1;

	if (!bend)
		return base_freq;
	if (!range)
		return base_freq;

	if (!base_freq)
		return base_freq;

	if (range >= 8192)
		range = 8192;

	bend = bend * range / 8192;	/* Convert to cents */
	bend += vibrato_cents;

	if (!bend)
		return base_freq;

	negative = bend < 0 ? 1 : 0;

	if (bend < 0)
		bend *= -1;
	if (bend > range)
		bend = range;

	/*
	   if (bend > 2399)
	   bend = 2399;
	 */
	while (bend > 2399)
	{
		multiplier *= 4;
		bend -= 2400;
	}

	semitones = bend / 100;
	if (semitones > 99)
		semitones = 99;
	cents = bend % 100;

	amount = (int) (semitone_tuning[semitones] * multiplier * cent_tuning[cents]) / 10000;

	if (negative)
		return (base_freq * 10000) / amount;	/* Bend down */
	else
		return (base_freq * amount) / 10000;	/* Bend up */
}
