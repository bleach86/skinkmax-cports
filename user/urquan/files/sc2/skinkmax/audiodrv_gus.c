/*
 * The Ur-Quan Masters on Skink Max: the game's audio driver (audiocore's
 * audio_Driver, in place of audiodrv_sdl.c's software mixer, under its
 * entry's name) on the GUS, as the DOS game played its sound effects:
 * each effect's samples loaded into the card's memory, and a voice of
 * the card's playing them. The music is MikMod's player on the same card
 * (its GUS driver, drv_ultra); the music source's gain is its volume.
 * Streamed sound (speech, which the base content hasn't, or Ogg music)
 * the GUS can't play: its buffers go by as if played, in silence.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "libs/sound/sound.h"
#include "libs/sound/sndintrn.h"
#include "libs/sound/stream.h"
#include "libs/sound/decoders/decoder.h"
#include "libs/log.h"
#include "libs/memlib.h"

#include <dosgus.h>
#include <mikmod.h>
#include "ultra.h"

#define MAX_QUEUED 64

typedef struct
{
	unsigned int program;	/* its instrument in the card, 0: none */
	uint32 format;
	uint32 freq;
	uint32 size;
} GusBuffer;

typedef struct
{
	int index;		/* in soundSource */
	GusBuffer *buffer;
	float gain;
	unsigned short pan;	/* 0..16383 */
	bool playing;		/* told to play, and not stopped */
	unsigned int started;	/* gus.t1_ticks when told */
	/* Streamed: queued buffers, all at once played */
	audio_Object queue[MAX_QUEUED];
	uint32 queued;
} GusSource;

static sint32 gus_error;
static unsigned int next_program = ULTRA_SFX_PROGRAM_FIRST;
static int sources_made;
static bool warned_stream;

static void
set_error (sint32 error)
{
	gus_error = error;
}

/* ---------------------------------------------------------------- voices */

static int
voice_of (GusSource *s)
{
	return ULTRA_MUSIC_VOICES + (s->index - FIRST_SFX_SOURCE);
}

static bool
is_sfx (GusSource *s)
{
	return s->index >= FIRST_SFX_SOURCE && s->index <= LAST_SFX_SOURCE &&
			voice_of (s) < ULTRA_VOICES;
}

static unsigned short
volume_of (float gain)
{
	if (gain <= 0.0f)
		return 0;
	if (gain >= 1.0f)
		return 0x3fff;
	return (unsigned short)(gain * 0x3fff);
}

/* --------------------------------------------------------------- sources */

static void
gus_GenSources (uint32 n, audio_Object *psrcobj)
{
	for (; n > 0; --n, ++psrcobj)
	{
		GusSource *s = HCalloc (sizeof (GusSource));
		s->index = sources_made++;
		s->gain = 1.0f;
		s->pan = 16383 >> 1;
		*psrcobj = (audio_Object) s;
	}
}

static void
gus_DeleteSources (uint32 n, audio_Object *psrcobj)
{
	for (; n > 0; --n, ++psrcobj)
	{
		GusSource *s = (GusSource *) *psrcobj;
		if (!s)
			continue;
		if (is_sfx (s))
		{
			__gus_lock ();
			gus_do_voice_stop (voice_of (s), 0);
			gus_do_flush ();
			__gus_unlock ();
		}
		HFree (s);
		*psrcobj = 0;
	}
}

static bool
gus_IsSource (audio_Object srcobj)
{
	return srcobj != 0;
}

static void
gus_Sourcei (audio_Object srcobj, audio_SourceProp pname,
		audio_IntVal value)
{
	GusSource *s = (GusSource *) srcobj;

	switch (pname)
	{
	case audio_BUFFER:
		s->buffer = (GusBuffer *) value;
		break;
	case audio_LOOPING:
		break;
	default:
		set_error (audio_INVALID_ENUM);
	}
}

static void
gus_Sourcef (audio_Object srcobj, audio_SourceProp pname, float value)
{
	GusSource *s = (GusSource *) srcobj;

	if (pname != audio_GAIN)
	{
		set_error (audio_INVALID_ENUM);
		return;
	}
	s->gain = value;
	if (s->index == MUSIC_SOURCE)
	{
		/* MikMod's music volume, 0..128 */
		float v = value * 128.0f;
		md_musicvolume = v <= 0.0f ? 0 : v >= 128.0f ? 128 : (UBYTE) v;
	}
	else if (is_sfx (s) && s->playing)
	{
		__gus_lock ();
		gus_do_voice_volume (voice_of (s), volume_of (s->gain));
		gus_do_flush ();
		__gus_unlock ();
	}
}

/* The listener faces -z: the source's direction from it gives the pan */
static void
gus_Sourcefv (audio_Object srcobj, audio_SourceProp pname, float *value)
{
	GusSource *s = (GusSource *) srcobj;
	float dist;

	if (pname != audio_POSITION)
	{
		set_error (audio_INVALID_ENUM);
		return;
	}
	dist = sqrtf (value[0] * value[0] + value[2] * value[2]);
	if (dist <= 0.0f)
		s->pan = 16383 >> 1;
	else
		s->pan = (unsigned short)((0.5f + 0.5f * value[0] / dist) * 16383);
}

static bool
sfx_playing (GusSource *s)
{
	bool playing;

	if (!s->playing)
		return false;
	__gus_lock ();
	/* Told to play: the card hears of it at timer 1's next tick or two */
	playing = (gus.t1_ticks - s->started) < 3 ||
			gus_get_voice_status (voice_of (s));
	__gus_unlock ();
	if (!playing)
		s->playing = false;
	return playing;
}

static void
gus_GetSourcei (audio_Object srcobj, audio_SourceProp pname,
		audio_IntVal *value)
{
	GusSource *s = (GusSource *) srcobj;

	switch (pname)
	{
	case audio_SOURCE_STATE:
		if (is_sfx (s))
			*value = sfx_playing (s) ? audio_PLAYING : audio_STOPPED;
		else
			*value = audio_STOPPED;
		break;
	case audio_BUFFERS_QUEUED:
	case audio_BUFFERS_PROCESSED:
		*value = s->queued;
		break;
	case audio_BUFFER:
		*value = (audio_IntVal) s->buffer;
		break;
	default:
		set_error (audio_INVALID_ENUM);
	}
}

static void
gus_GetSourcef (audio_Object srcobj, audio_SourceProp pname, float *value)
{
	GusSource *s = (GusSource *) srcobj;

	if (pname == audio_GAIN)
		*value = s->gain;
	else
		set_error (audio_INVALID_ENUM);
}

static void
gus_SourceStop (audio_Object srcobj)
{
	GusSource *s = (GusSource *) srcobj;

	if (is_sfx (s) && s->playing)
	{
		__gus_lock ();
		gus_do_voice_stop (voice_of (s), 0);
		gus_do_flush ();
		__gus_unlock ();
	}
	s->playing = false;
}

static void
gus_SourceRewind (audio_Object srcobj)
{
	gus_SourceStop (srcobj);
}

static void
gus_SourcePause (audio_Object srcobj)
{
	gus_SourceStop (srcobj);
}

static void
gus_SourcePlay (audio_Object srcobj)
{
	GusSource *s = (GusSource *) srcobj;
	GusBuffer *b = s->buffer;

	if (!is_sfx (s) || !b || !b->program)
		return;
	__gus_lock ();
	gus_do_voice_start (voice_of (s), b->program, b->freq,
			volume_of (s->gain), s->pan);
	gus_do_flush ();
	s->started = gus.t1_ticks;
	s->playing = true;
	__gus_unlock ();
}

static void
gus_SourceQueueBuffers (audio_Object srcobj, uint32 n,
		audio_Object* pbufobj)
{
	GusSource *s = (GusSource *) srcobj;

	if (!warned_stream)
	{
		log_add (log_Warning, "GUS: streamed sound can't be played; "
				"it goes by in silence");
		warned_stream = true;
	}
	for (; n > 0 && s->queued < MAX_QUEUED; --n, ++pbufobj)
		s->queue[s->queued++] = *pbufobj;
}

static void
gus_SourceUnqueueBuffers (audio_Object srcobj, uint32 n,
		audio_Object* pbufobj)
{
	GusSource *s = (GusSource *) srcobj;

	if (n > s->queued)
	{
		set_error (audio_INVALID_VALUE);
		return;
	}
	memcpy (pbufobj, s->queue, n * sizeof (audio_Object));
	memmove (s->queue, s->queue + n, (s->queued - n) * sizeof (audio_Object));
	s->queued -= n;
}

/* --------------------------------------------------------------- buffers */

static void
free_program (GusBuffer *b)
{
	gus_instrument_t instrument;

	if (!b->program)
		return;
	memset (&instrument, 0, sizeof (instrument));
	instrument.mode = GUS_INSTR_SIMPLE;
	instrument.number.instrument = b->program;
	__gus_lock ();
	gus_memory_free (&instrument);
	__gus_unlock ();
	b->program = 0;
}

static void
gus_GenBuffers (uint32 n, audio_Object *pbufobj)
{
	for (; n > 0; --n, ++pbufobj)
		*pbufobj = (audio_Object) HCalloc (sizeof (GusBuffer));
}

static void
gus_DeleteBuffers (uint32 n, audio_Object *pbufobj)
{
	for (; n > 0; --n, ++pbufobj)
	{
		GusBuffer *b = (GusBuffer *) *pbufobj;
		if (!b)
			continue;
		free_program (b);
		HFree (b);
		*pbufobj = 0;
	}
}

static bool
gus_IsBuffer (audio_Object bufobj)
{
	return bufobj != 0;
}

static void
gus_GetBufferi (audio_Object bufobj, audio_BufferProp pname,
		audio_IntVal *value)
{
	GusBuffer *b = (GusBuffer *) bufobj;
	int channels, sample_size;

	if (!audio_GetFormatInfo (b->format, &channels, &sample_size))
		channels = sample_size = 1;
	switch (pname)
	{
	case audio_FREQUENCY:
		*value = b->freq;
		break;
	case audio_BITS:
		*value = sample_size * 8;
		break;
	case audio_CHANNELS:
		*value = channels;
		break;
	case audio_SIZE:
		*value = b->size;
		break;
	default:
		set_error (audio_INVALID_ENUM);
	}
}

/* Silence after each sound, in frames: a voice that reaches its end
   stops there still sounding its last sample until its volume comes
   down, so that's silence rather than wherever the sound ended */
#define END_SILENCE 32

/* Into the card's memory, mono: 8-bit samples as WAV has them, unsigned;
   16-bit signed */
static void
gus_BufferData (audio_Object bufobj, uint32 format, void* data,
		uint32 size, uint32 freq)
{
	GusBuffer *b = (GusBuffer *) bufobj;
	gus_instrument_t instrument;
	gus_layer_t layer;
	gus_wave_t wave;
	int channels, sample_size;
	uint32 frames, i;
	uint8 *mono;

	free_program (b);
	b->format = format;
	b->freq = freq;
	b->size = size;

	if (!audio_GetFormatInfo (format, &channels, &sample_size))
	{
		set_error (audio_INVALID_ENUM);
		return;
	}
	frames = size / (channels * sample_size);
	if (frames == 0)
		return;

	mono = HMalloc ((frames + END_SILENCE) * sample_size);
	if (channels == 1)
		memcpy (mono, data, frames * sample_size);
	else if (sample_size == 1)
	{
		const uint8 *src = data;
		for (i = 0; i < frames; ++i)
			mono[i] = (src[2 * i] + src[2 * i + 1]) / 2;
	}
	else
	{
		const sint16 *src = data;
		sint16 *dst = (sint16 *) mono;
		for (i = 0; i < frames; ++i)
			dst[i] = (src[2 * i] + src[2 * i + 1]) / 2;
	}
	memset (mono + frames * sample_size, sample_size == 1 ? 0x80 : 0,
			END_SILENCE * sample_size);

	memset (&wave, 0, sizeof (wave));
	memset (&layer, 0, sizeof (layer));
	memset (&instrument, 0, sizeof (instrument));
	wave.format = sample_size == 1 ? GUS_WAVE_INVERT : GUS_WAVE_16BIT;
	wave.begin.ptr = mono;
	wave.size = (frames + END_SILENCE) * sample_size;
	wave.loop_start = 0;
	wave.loop_end = wave.size << 4;
	layer.wave = &wave;
	instrument.mode = layer.mode = wave.mode = GUS_INSTR_SIMPLE;
	instrument.number.instrument = next_program;
	instrument.info.layer = &layer;

	__gus_lock ();
	if (gus_memory_alloc (&instrument) == 0)
		b->program = next_program++;
	else
		log_add (log_Warning, "GUS: no room for a sound of %u bytes "
				"(%d free)", (unsigned) wave.size, gus_memory_free_size ());
	__gus_unlock ();
	HFree (mono);
}

/* ---------------------------------------------------------------- driver */

static sint32
gus_GetError (void)
{
	sint32 error = gus_error;
	gus_error = audio_NO_ERROR;
	return error;
}

void mixSDL_Uninit (void);

static audio_Driver gus_Driver =
{
	mixSDL_Uninit,
	gus_GetError,
	audio_DRIVER_MIXSDL,
	{ 0 },

	/* Sources */
	gus_GenSources,
	gus_DeleteSources,
	gus_IsSource,
	gus_Sourcei,
	gus_Sourcef,
	gus_Sourcefv,
	gus_GetSourcei,
	gus_GetSourcef,
	gus_SourceRewind,
	gus_SourcePlay,
	gus_SourcePause,
	gus_SourceStop,
	gus_SourceQueueBuffers,
	gus_SourceUnqueueBuffers,

	/* Buffers */
	gus_GenBuffers,
	gus_DeleteBuffers,
	gus_IsBuffer,
	gus_GetBufferi,
	gus_BufferData
};

sint32
mixSDL_Init (audio_Driver *driver, sint32 flags)
{
	int i;
	TFB_DecoderFormats formats =
	{
		0, 0,
		audio_FORMAT_MONO8, audio_FORMAT_STEREO8,
		audio_FORMAT_MONO16, audio_FORMAT_STEREO16
	};

	/* The game's own values: what it reads back, it compares with them */
	for (i = 0; i < audio_ENUM_SIZE; ++i)
		gus_Driver.EnumLookup[i] = i;

	log_add (log_Info, "Initializing sound decoders, and the GUS.");
	/* MikMod's module, with drv_ultra: it opens the card */
	if (SoundDecoder_Init (flags, &formats))
	{
		log_add (log_Error, "Sound decoders initialization failed.");
		return -1;
	}
	if (!gus.open)
	{
		log_add (log_Error, "No GUS: /dev/gus missing, or in use.");
		SoundDecoder_Uninit ();
		return -1;
	}
	log_add (log_Info, "Sound on the GUS: %d voices at %u Hz, %u KB.",
			ULTRA_VOICES, gus.freq, gus.ram);

	*driver = gus_Driver;
	for (i = 0; i < NUM_SOUNDSOURCES; ++i)
	{
		audio_GenSources (1, &soundSource[i].handle);
		soundSource[i].stream_mutex = CreateMutex ("GUS stream mutex",
				SYNC_CLASS_AUDIO);
	}

	if (InitStreamDecoder ())
	{
		log_add (log_Error, "Stream decoder initialization failed.");
		SoundDecoder_Uninit ();
		return -1;
	}

	return 0;
}

void
mixSDL_Uninit (void)
{
	int i;

	UninitStreamDecoder ();

	for (i = 0; i < NUM_SOUNDSOURCES; ++i)
	{
		if (soundSource[i].sample && soundSource[i].sample->decoder)
			StopStream (i);
		if (soundSource[i].sbuffer)
		{
			void *sbuffer = soundSource[i].sbuffer;
			soundSource[i].sbuffer = NULL;
			HFree (sbuffer);
		}
		DestroyMutex (soundSource[i].stream_mutex);
		soundSource[i].stream_mutex = 0;

		gus_DeleteSources (1, &soundSource[i].handle);
	}

	SoundDecoder_Uninit ();
}
