/*
 * xu4 on Skink Max: a sound effect of the module as a 16-bit WAV file,
 * made when the package is built, so the game plays only WAV files
 * (src/sound_skinkmax.cpp). An Ogg Vorbis file is decoded (libvorbisfile),
 * an rFX file synthesised as Faun synthesises it (its sfx_gen.c, seeded
 * from the file by its well512.c), a WAV file copied.
 *
 *   sndconv <in.ogg|in.rfx|in.wav> <out.wav>
 *
 * This file is part of XU4.
 *
 * XU4 is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vorbis/vorbisfile.h>

#include "sfx_gen.h"
#include "well512.h"

static Well512 rng;

int sfx_random(int range)
{
	return well512_genU32(&rng) % range;
}

static void put16(FILE *fp, unsigned v)
{
	fputc(v & 0xff, fp);
	fputc((v >> 8) & 0xff, fp);
}

static void put32(FILE *fp, uint32_t v)
{
	put16(fp, v & 0xffff);
	put16(fp, v >> 16);
}

static int write_wav(const char *name, const int16_t *s, uint32_t frames,
					 int channels, uint32_t rate)
{
	uint32_t bytes = frames * channels * 2;
	FILE *fp = fopen(name, "wb");

	if (!fp)
	{
		perror(name);
		return 1;
	}
	fwrite("RIFF", 1, 4, fp);
	put32(fp, 36 + bytes);
	fwrite("WAVEfmt ", 1, 8, fp);
	put32(fp, 16);
	put16(fp, 1);
	put16(fp, channels);
	put32(fp, rate);
	put32(fp, rate * channels * 2);
	put16(fp, channels * 2);
	put16(fp, 16);
	fwrite("data", 1, 4, fp);
	put32(fp, bytes);
	for (uint32_t i = 0; i < frames * channels; i++)
		put16(fp, (uint16_t)s[i]);
	if (fclose(fp) != 0)
	{
		perror(name);
		return 1;
	}
	return 0;
}

static int from_ogg(const char *in, const char *out)
{
	OggVorbis_File vf;
	vorbis_info *vi;
	int16_t *s = NULL;
	size_t used = 0, avail = 0;
	int section;
	long n;

	if (ov_fopen(in, &vf) != 0)
	{
		fprintf(stderr, "%s: not Ogg Vorbis\n", in);
		return 1;
	}
	vi = ov_info(&vf, -1);
	for (;;)
	{
		if (avail - used < 4096)
		{
			avail = avail ? avail * 2 : 65536;
			s = realloc(s, avail * 2);
			if (!s)
				return 1;
		}
		n = ov_read(&vf, (char *)(s + used), (int)((avail - used) * 2), 0, 2,
					1, &section);
		if (n < 0)
		{
			fprintf(stderr, "%s: read error\n", in);
			return 1;
		}
		if (n == 0)
			break;
		used += n / 2;
	}
	n = write_wav(out, s, used / vi->channels, vi->channels, vi->rate);
	ov_clear(&vf);
	free(s);
	return (int)n;
}

static int from_rfx(const char *in, const char *out)
{
	uint8_t head[8];
	SfxParams sp;
	SfxSynth *synth;
	int16_t *s;
	FILE *fp = fopen(in, "rb");
	int frames, r;

	if (!fp || fread(head, 1, 8, fp) != 8 || memcmp(head, "rFX ", 4) ||
		(head[4] | (head[5] << 8)) != 200 ||
		fread(&sp, 1, sizeof(sp), fp) != sizeof(sp))
	{
		fprintf(stderr, "%s: not an rFX 200 file\n", in);
		return 1;
	}
	fclose(fp);

	synth = sfx_allocSynth(SFX_F32, 44100, 6);
	well512_init(&rng, sp.randSeed);
	frames = sfx_generateWave(synth, &sp);
	s = malloc(sizeof(int16_t) * (frames ? frames : 1));
	for (int i = 0; i < frames; i++)
	{
		float v = synth->samples.f[i] * 32767.0f;
		s[i] = v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int16_t)v;
	}
	r = write_wav(out, s, frames, 1, 44100);
	free(s);
	free(synth);
	return r;
}

static int copy(const char *in, const char *out)
{
	FILE *a = fopen(in, "rb"), *b = fopen(out, "wb");
	char buf[8192];
	size_t n;

	if (!a || !b)
	{
		perror(a ? out : in);
		return 1;
	}
	while ((n = fread(buf, 1, sizeof(buf), a)) > 0)
		fwrite(buf, 1, n, b);
	fclose(a);
	return fclose(b) != 0;
}

int main(int argc, char **argv)
{
	const char *ext;

	if (argc != 3 || !(ext = strrchr(argv[1], '.')))
	{
		fprintf(stderr, "usage: sndconv <in.ogg|in.rfx|in.wav> <out.wav>\n");
		return 2;
	}
	if (!strcmp(ext, ".ogg"))
		return from_ogg(argv[1], argv[2]);
	if (!strcmp(ext, ".rfx"))
		return from_rfx(argv[1], argv[2]);
	if (!strcmp(ext, ".wav"))
		return copy(argv[1], argv[2]);
	fprintf(stderr, "%s: unknown kind of file\n", argv[1]);
	return 2;
}
