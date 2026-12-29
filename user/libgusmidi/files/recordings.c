/*
 * recordings.c: the instruments' recordings. An instrument has one for
 * each part of the keyboard, and a song plays few of them, so each is
 * read from its patch file before the song starts, if the program knows
 * its notes (gusmidi_load_song), or as a note first needs it. It's kept
 * in the program's memory, up to DATA_KEPT of them, the one used longest
 * ago let go of first, and goes into the card's memory as a note starts,
 * into a block from libgus's allocator. There it stays until its room is
 * needed, those no voice is playing dropped first, the one played
 * longest ago before the others. Beside a program's own sounds, the
 * recordings have an area of the card's memory to themselves, set aside
 * as the synth opens: sharing the allocator, the program's sounds would
 * take each block the music lets go of, until its notes were cut short.
 * The copy is quick enough for a note to wait for it (240 KB in 5 ms). A
 * recording that more than one instrument has, or one instrument twice,
 * is in the card's memory once. For any music's notes to fit, a 16-bit
 * recording bigger than a voice's share of the memory goes in as 8-bit
 * once those sounding fill half of it.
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

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <dosgus.h>
#include <gusvoice.h>

#include "synth.h"

/* The program's memory they have: several songs' */
#define DATA_KEPT (16 << 20)

struct recording {
	struct recording *next;
	struct patch_file *file;
	off_t offset;
	int len, mode;
	unsigned char *data;	/* read, signed, or NULL */
	uint64_t hash;		/* once it's been read, or 0 */
	int samples;		/* the instruments' samples that are it */
	int voices;		/* the voices playing it */
	long addr;		/* in the card's memory, or -1 */
	struct recording *above;	/* the area's next, by address */
	int halved;		/* there as 8-bit, though it's 16-bit */
	unsigned long last_played;
};

static struct recording *recordings;
static unsigned long play_clock;
static size_t card_used, card_limit, card_share;
static size_t data_kept;
static int card_alone;
/* Their own area of it, or -1, and what's there, by address */
static long area = -1;
static struct recording *lowest;

/* The least worth setting aside, and the step down to what there is */
#define AREA_LEAST (256 << 10)
#define AREA_STEP (32 << 10)
/* A 16-bit sample is within one bank */
#define BANK (256 << 10)

void recordings_open(size_t limit, int voices, int alone)
{
	size_t size;

	/* The program's sounds may have some of it already */
	for (size = limit; !alone && area < 0 && size >= AREA_LEAST;
	     size -= AREA_STEP)
		if ((area = gus_voice_alloc(size, 0)) >= 0)
			limit = size;
	card_limit = limit;
	card_share = limit / voices;
	card_alone = alone;
}

/* Once nothing's in it */
void recordings_close(void)
{
	if (area >= 0)
		gus_voice_free(area);
	area = -1;
}

/* A frame past the end, the last one again: a voice reads one sample
   past where it is */
static int full_size(const struct recording *r)
{
	return r->len + (r->mode & WAVE_16_BITS ? 2 : 1);
}

/* What it has of the card's memory, or is to have */
static int card_size(const struct recording *r)
{
	return r->halved ? full_size(r) / 2 : full_size(r);
}

/* A block for one in the area, the smallest gap it fits; 0, or -1 */
static int area_place(struct recording *r, int size, int bits16)
{
	struct recording **p, **best = NULL;
	long from = area, to, at, best_at = 0, left, best_left = 0;

	for (p = &lowest; ; p = &(*p)->above) {
		to = *p ? (*p)->addr : area + (long)card_limit;
		at = (from + 31) & ~31L;
		if (bits16 && at / BANK != (at + size - 1) / BANK)
			at = (at / BANK + 1) * BANK;
		left = to - at - size;
		if (left >= 0 && (!best || left < best_left)) {
			best = p;
			best_at = at;
			best_left = left;
		}
		if (!*p)
			break;
		from = (*p)->addr + card_size(*p);
	}
	if (!best)
		return -1;
	r->addr = best_at;
	r->above = *best;
	*best = r;
	return 0;
}

/* A block of the card's memory for one: 0, or -1 */
static int on_card(struct recording *r, int size, int bits16)
{
	if (area >= 0)
		return area_place(r, size, bits16);
	r->addr = gus_voice_alloc(size, bits16);
	return r->addr < 0 ? -1 : 0;
}

static void off_card(struct recording *r)
{
	struct recording **p;

	if (r->addr < 0)
		return;
	if (area >= 0) {
		for (p = &lowest; *p != r; p = &(*p)->above)
			;
		*p = r->above;
	} else {
		gus_voice_free(r->addr);
	}
	r->addr = -1;
	card_used -= card_size(r);
}

static void drop_data(struct recording *r)
{
	if (!r->data)
		return;
	free(r->data);
	r->data = NULL;
	data_kept -= full_size(r);
}

/* With nothing left that has it, gone */
static void let_go(struct recording *r)
{
	struct recording **p;

	if (r->samples || r->voices)
		return;
	off_card(r);
	for (p = &recordings; *p; p = &(*p)->next)
		if (*p == r) {
			*p = r->next;
			break;
		}
	drop_data(r);
	patch_file_put(r->file);
	free(r);
}

struct recording *recording_get(struct patch_file *file, off_t offset,
				int len, int mode)
{
	struct recording *r;

	__gus_lock();
	if ((r = calloc(1, sizeof(*r)))) {
		r->file = patch_file_get(file);
		r->offset = offset;
		r->len = len;
		r->mode = mode & (WAVE_16_BITS | WAVE_UNSIGNED);
		r->addr = -1;
		r->samples = 1;
		r->next = recordings;
		recordings = r;
	}
	__gus_unlock();
	return r;
}

void recording_put(struct recording *r)
{
	__gus_lock();
	r->samples--;
	let_go(r);
	__gus_unlock();
}

/* From its file, made signed; NULL if it can't be */
static unsigned char *read_data(const struct recording *r, uint64_t *hash)
{
	int width = r->mode & WAVE_16_BITS ? 2 : 1, size = full_size(r), i;
	unsigned char *data = malloc(size);
	uint64_t h = 14695981039346656037ull, eight;
	ssize_t n;

	if (!data)
		return NULL;
	for (i = 0; i < r->len; i += n)
		if ((n = pread(patch_file_fd(r->file), data + i, r->len - i,
		               r->offset + i)) <= 0) {
			if (n < 0 && errno == EINTR) {
				n = 0;
				continue;
			}
			free(data);
			return NULL;
		}
	if (r->mode & WAVE_UNSIGNED)
		for (i = width - 1; i < r->len; i += width)
			data[i] ^= 0x80;
	for (i = r->len; i < size; i++)
		data[i] = i >= width ? data[i - width] : 0;
	for (i = 0; i + 8 <= r->len; i += 8) {
		memcpy(&eight, data + i, 8);
		h = (h ^ eight) * 1099511628211ull;
		h ^= h >> 32;
	}
	*hash = h ? h : 1;
	return data;
}

/* One's data kept, those used longest ago making room for it */
static void keep_data(struct recording *keep, unsigned char *data)
{
	struct recording *r, *oldest;

	keep->data = data;
	data_kept += full_size(keep);
	while (data_kept > DATA_KEPT) {
		oldest = NULL;
		for (r = recordings; r; r = r->next)
			if (r->data && r != keep &&
			    (!oldest || r->last_played < oldest->last_played))
				oldest = r;
		if (!oldest)
			break;
		drop_data(oldest);
	}
}

int recording_read(struct recording **sample)
{
	struct recording *r, *o;
	unsigned char *data;
	uint64_t hash;

	__gus_lock();
	r = *sample;
	r->last_played = ++play_clock;
	if (r->data) {
		__gus_unlock();
		return 0;
	}
	/* Kept while the lock isn't held for the reading */
	r->samples++;
	__gus_unlock();
	data = read_data(r, &hash);
	__gus_lock();
	if (data) {
		r->hash = hash;
		for (o = recordings; o; o = o->next)
			if (o != r && o->hash == hash && o->len == r->len &&
			    !((o->mode ^ r->mode) & WAVE_16_BITS))
				break;
		if (o && *sample == r) {
			/* Another is the same: the sample is that one */
			o->samples++;
			*sample = o;
			r->samples--;
		} else {
			o = r;
		}
		o->last_played = ++play_clock;
		if (o->data)
			free(data);
		else
			keep_data(o, data);
	}
	recording_put(r);
	__gus_unlock();
	return data ? 0 : -1;
}

/* The one played longest ago that no voice is playing, off the card; 0,
   or -1 if there's none */
static int drop_idle(void)
{
	struct recording *r, *oldest = NULL;

	for (r = recordings; r; r = r->next)
		if (r->addr >= 0 && !r->voices &&
		    (!oldest || r->last_played < oldest->last_played))
			oldest = r;
	if (!oldest)
		return -1;
	off_card(oldest);
	return 0;
}

void recording_wait(struct recording *r)
{
	r->voices++;
}

void recording_stop(struct recording *r)
{
	r->voices--;
	let_go(r);
}

/* The card's memory that voices are playing */
static size_t sounding(void)
{
	struct recording *r;
	size_t n = 0;

	for (r = recordings; r; r = r->next)
		if (r->addr >= 0 && r->voices)
			n += card_size(r);
	return n;
}

/* Its data as 8-bit */
static unsigned char *halve(const struct recording *r)
{
	int i, s, n = full_size(r) / 2;
	unsigned char *data = malloc(n);

	for (i = 0; data && i < n; i++) {
		s = ((signed char)r->data[2 * i + 1] * 256 + r->data[2 * i] + 128) >> 8;
		data[i] = s > 127 ? 127 : s;
	}
	return data;
}

long recording_play(struct recording *r, int *bits16)
{
	unsigned char *halved = NULL;
	size_t stopped = 0;
	int size;

	r->last_played = ++play_clock;
	*bits16 = (r->mode & WAVE_16_BITS) && !r->halved;
	if (r->addr >= 0) {
		r->voices++;
		return r->addr;
	}
	size = full_size(r);
	r->halved = (r->mode & WAVE_16_BITS) && (size_t)size > card_share &&
	            sounding() + size > card_limit / 2;
	*bits16 = (r->mode & WAVE_16_BITS) && !r->halved;
	size = card_size(r);
	if (!r->data || (size_t)size > card_limit ||
	    (r->halved && !(halved = halve(r))))
		return -1;
	r->voices++;
	while (card_used + size > card_limit ||
	       on_card(r, size, *bits16) < 0) {
		int bytes;

		if (drop_idle() == 0)
			continue;
		/* The voices have it all: some stop, unless it wouldn't help,
		   the rest of the memory being the program's own sounds' */
		if ((!card_alone && stopped >= 2 * (size_t)size) || (bytes = guswave_stop_one()) < 0) {
			recording_stop(r);
			free(halved);
			return -1;
		}
		stopped += bytes;
	}
	card_used += size;
	gus_voice_write(r->addr, halved ? halved : r->data, size);
	free(halved);
	return r->addr;
}

int recording_bytes(const struct recording *r)
{
	return card_size(r);
}

void recordings_release(void)
{
	__gus_lock();
	while (drop_idle() == 0)
		;
	__gus_unlock();
}
