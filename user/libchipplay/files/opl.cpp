/*
 * libchipplay: AdLib music and VGM recordings on the OPL3. AdPlug's
 * players write the chip's registers through SkOpl, here, at each
 * song's own refresh rate (libskinkmax's timer); SkOpl keeps what the
 * song wrote, so that the volume and a pause can be put on top of it and
 * taken off again. Their lengths, titles and authors by the same players
 * run without a chip. See chipplay.h.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <set>
#include <string>

#include <adplug/adplug.h>
#include <adplug/silentopl.h>
#include <binstr.h>
#include <libopl3.h>
#include <libskinkmax.h>
#include <strings.h>
#include <zlib.h>

#include "chipplay_int.h"

/* libskinkmax is here for its timer: the player stays on its terminal */
extern "C" const int SM_KeepTerminal = 1;

/* A .vgz's music, gunzipped, at most this big */
#define GZ_MAX (64u << 20)

/* ------------------------------------------------------------ the chip */

/* The OPL3's registers as the song wrote them, and as the chip has them:
   the carriers' levels lowered for the volume, the channels' outputs off
   for a pause */
class SkOpl : public Copl
{
public:
	SkOpl()
	{
		currType = TYPE_OPL3;
		memset(song, 0, sizeof(song));
		memset(chip, 0, sizeof(chip));
	}

	void write(int reg, int val)
	{
		int idx = currChip << 8 | (reg & 0xff);

		song[idx] = (unsigned char)val;
		if (is_level(reg & 0xff))
			put_level(idx);
		else if ((reg & 0xff) >= 0xc0 && (reg & 0xff) <= 0xc8) {
			put(idx, muted ? val & 0x0f : val);
			levels();
		} else if (idx == 0x104 || idx == 0x0bd) {
			put(idx, val);
			levels();
		} else if (idx == 0x105) {
			if (!muted)
				put(idx, val);
			levels();
		} else
			put(idx, val);
	}

	/* Every note off, every register 0, as CRealopl's init */
	void init()
	{
		static const int op[9] = {0, 1, 2, 8, 9, 10, 16, 17, 18};
		int bank, i;

		/* What the chip has isn't known: every register written */
		muted = false;
		force = true;
		for (bank = 0; bank < 2; bank++) {
			setchip(bank);
			for (i = 0; i < 9; i++) {
				write(0x80 + op[i], 0xff); /* fastest release */
				write(0x83 + op[i], 0xff);
				write(0xb0 + i, 0); /* key off */
			}
			for (i = 0; i < 256; i++)
				if (!(i >= 0x80 && i <= 0x95))
					write(i, 0);
		}
		setchip(0);
		force = false;
	}

	/* 0 to 100, as amplitude: the carriers' attenuation, in the
	   chip's steps of 0.75 dB */
	void volume(int percent)
	{
		if (percent <= 0)
			atten = 63;
		else if (percent >= 100)
			atten = 0;
		else
			atten = (int)lround(-20.0 * log10(percent / 100.0) / 0.75);
		if (atten > 63)
			atten = 63;
		levels();
	}

	/* The channels' outputs off: OPL3 mode, where the outputs obey C0's
	   bits, and the bits cleared. Back on, the mode first, so that an
	   OPL2 song's channels go to both sides again as C0 is written */
	void mute(bool on)
	{
		int bank, ch;

		if (on == muted)
			return;
		muted = on;
		if (on)
			put(0x105, song[0x105] | 1);
		else
			put(0x105, song[0x105]);
		for (bank = 0; bank < 2; bank++)
			for (ch = 0; ch < 9; ch++) {
				int idx = bank << 8 | (0xc0 + ch);

				put(idx, on ? song[idx] & 0x0f : song[idx]);
			}
		levels();
	}

private:
	unsigned char song[512], chip[512];
	int atten = 0;
	bool muted = false, force = false;

	void put(int idx, int val)
	{
		chip[idx] = (unsigned char)val;
		opl3_write((unsigned)idx, (unsigned)val & 0xff, 6, 35);
	}

	/* 0x40 to 0x55: an operator's level, where there's an operator */
	static bool is_level(int reg)
	{
		return reg >= 0x40 && reg <= 0x55 && (reg & 7) < 6;
	}

	/* Whether the operator at offset off (of 0x40's) in bank is heard:
	   a carrier, not a modulator */
	bool carrier(int bank, int off)
	{
		int ch = (off >> 3) * 3 + (off & 7) % 3;
		bool second = (off & 7) >= 3;
		int b = bank << 8;

		/* Rhythm mode: the hi-hat, snare, tom and cymbal, an operator
		   each */
		if (!bank && (song[0xbd] & 0x20) && (ch == 7 || ch == 8))
			return true;

		/* Four operators, channels 0+3, 1+4 and 2+5 of a bank */
		if ((song[0x105] & 1) && ch < 6) {
			int pair = ch % 3;

			if (song[0x104] & 1 << (bank * 3 + pair)) {
				int cnt1 = song[b | (0xc0 + pair)] & 1;
				int cnt2 = song[b | (0xc0 + pair + 3)] & 1;
				int n = (ch >= 3 ? 2 : 0) + (second ? 1 : 0);

				/* Operators 0 to 3: FM-FM hears the last; AM-FM the
				   first and last; FM-AM the second and last; AM-AM
				   the first, third and last */
				if (n == 3)
					return true;
				if (!cnt1 && !cnt2)
					return false;
				if (cnt1 && !cnt2)
					return n == 0;
				if (!cnt1 && cnt2)
					return n == 1;
				return n == 0 || n == 2;
			}
		}

		return second || (song[b | (0xc0 + ch)] & 1);
	}

	void put_level(int idx)
	{
		int val = song[idx];

		if (atten && carrier(idx >> 8, (idx & 0xff) - 0x40)) {
			int tl = (val & 63) + atten;

			val = (val & 0xc0) | (tl > 63 ? 63 : tl);
		}
		if (force || chip[idx] != val)
			put(idx, val);
	}

	/* Each operator's level again, as the volume or which operators are
	   carriers changed */
	void levels()
	{
		int bank, reg;

		for (bank = 0; bank < 2; bank++)
			for (reg = 0x40; reg <= 0x55; reg++)
				if (is_level(reg))
					put_level(bank << 8 | reg);
	}
};

/* ------------------------------------------------------ the files */

/* A gunzipped file, its buffer its own */
class GzStream : public binisstream
{
public:
	GzStream(unsigned char *buf, unsigned long len)
		: binsbase(buf, len), binisstream(buf, len), mem(buf)
	{
	}
	~GzStream()
	{
		free(mem);
	}

private:
	unsigned char *mem;
};

/* Files as AdPlug's own provider gives them, gzipped ones (.vgz)
   gunzipped, which AdPlug's VGM player can't do */
class SkProvider : public CFileProvider
{
public:
	binistream *open(std::string name) const
	{
		unsigned char magic[2] = {0, 0};
		FILE *f = fopen(name.c_str(), "rb");

		if (!f)
			return 0;
		size_t got = fread(magic, 1, 2, f);
		fclose(f);
		if (got == 2 && magic[0] == 0x1f && magic[1] == 0x8b)
			return gunzip(name);
		return files.open(name);
	}

	void close(binistream *f) const
	{
		if (dynamic_cast<GzStream *>(f))
			delete f;
		else
			files.close(f);
	}

private:
	CProvider_Filesystem files;

	static binistream *gunzip(const std::string &name)
	{
		gzFile gz = gzopen(name.c_str(), "rb");
		unsigned char *buf = 0, *more;
		unsigned long len = 0, size = 0;
		int got;

		if (!gz)
			return 0;
		do {
			if (len == size) {
				size = size ? size * 2 : 1u << 20;
				if (size > GZ_MAX ||
				    !(more = (unsigned char *)realloc(buf, size))) {
					free(buf);
					gzclose(gz);
					return 0;
				}
				buf = more;
			}
			got = gzread(gz, buf + len, (unsigned)(size - len));
			if (got > 0)
				len += (unsigned long)got;
		} while (got > 0);
		gzclose(gz);
		if (got < 0) {
			free(buf);
			return 0;
		}

		binistream *s = new GzStream(buf, len);
		s->setFlag(binio::BigEndian, false);
		s->setFlag(binio::FloatIEEE);
		return s;
	}
};

static const SkProvider provider;

/* ------------------------------------------------------- the player */

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
/* AdPlug's loaders, one at a time: some keep their tables in statics */
static pthread_mutex_t load_lock = PTHREAD_MUTEX_INITIALIZER;
static SkOpl opl;
static CPlayer *player;
static volatile int ended;
static int paused;
static int vol = 100;

/* The song's timer interrupt: a tick of the song, then the time to the
   next, which the song may have changed */
static void tick(void)
{
	float refresh = 70;

	pthread_mutex_lock(&lock);
	if (player && !ended) {
		if (!player->update())
			ended = 1;
		refresh = player->getrefresh();
	}
	pthread_mutex_unlock(&lock);
	if (!(refresh > 0))
		refresh = 70;
	SM_TimerSetPeriod((uint64_t)(1e9 / refresh));
}

static void copy_text(char *to, size_t n, const std::string &s)
{
	char *clean = chip_text(s.c_str(), s.size());

	snprintf(to, n, "%s", clean ? clean : "");
	free(clean);
}

int chip_opl_has_extension(const char *ext)
{
	static std::set<std::string> exts;

	if (exts.empty()) {
		for (CPlayers::const_iterator i = CAdPlug::players.begin();
		     i != CAdPlug::players.end(); i++)
			for (unsigned j = 0; (*i)->get_extension(j); j++) {
				std::string e = (*i)->get_extension(j);

				for (size_t k = 0; k < e.size(); k++)
					e[k] = (char)tolower((unsigned char)e[k]);
				exts.insert(e);
			}
	}
	std::string e = ext;
	for (size_t k = 0; k < e.size(); k++)
		e[k] = (char)tolower((unsigned char)e[k]);
	return exts.count(e) != 0;
}

int oplplay_start(const char *path, struct chip_song *p, char *err, size_t n)
{
	CPlayer *next;

	oplplay_stop();
	if (opl3_open() < 0) {
		snprintf(err, n, "The OPL3: %s",
		         errno == EBUSY ? "another program is playing on it"
		                        : strerror(errno));
		return -1;
	}

	pthread_mutex_lock(&lock);
	opl.volume(vol);
	opl.init();
	pthread_mutex_lock(&load_lock);
	next = CAdPlug::factory(path, &opl, CAdPlug::players, provider);
	pthread_mutex_unlock(&load_lock);
	if (next)
		next->rewind(0);
	player = next;
	ended = 0;
	paused = 0;
	pthread_mutex_unlock(&lock);
	if (!next) {
		snprintf(err, n, "AdPlug can't play this file");
		return -1;
	}

	memset(p, 0, sizeof(*p));
	copy_text(p->title, sizeof(p->title), next->gettitle());
	copy_text(p->author, sizeof(p->author), next->getauthor());
	copy_text(p->type, sizeof(p->type), next->gettype());

	float refresh = next->getrefresh();
	if (!(refresh > 0))
		refresh = 70;
	if (SM_TimerStart(tick, (uint64_t)(1e9 / refresh)) < 0) {
		snprintf(err, n, "No timer for the song");
		oplplay_stop();
		return -1;
	}
	return 0;
}

void oplplay_stop(void)
{
	SM_TimerStop();
	pthread_mutex_lock(&lock);
	delete player;
	player = 0;
	ended = 0;
	paused = 0;
	if (opl3_is_open())
		opl.init();
	pthread_mutex_unlock(&lock);
}

int oplplay_is_open(void)
{
	return opl3_is_open();
}

void oplplay_close(void)
{
	oplplay_stop();
	opl3_close();
}

int oplplay_ended(void)
{
	return ended;
}

void oplplay_pause(int on)
{
	if (!player || on == paused)
		return;
	paused = on;
	if (on) {
		SM_TimerStop();
		pthread_mutex_lock(&lock);
		opl.mute(true);
		pthread_mutex_unlock(&lock);
	} else {
		pthread_mutex_lock(&lock);
		opl.mute(false);
		float refresh = player->getrefresh();
		pthread_mutex_unlock(&lock);
		if (!(refresh > 0))
			refresh = 70;
		SM_TimerStart(tick, (uint64_t)(1e9 / refresh));
	}
}

void oplplay_volume(int percent)
{
	pthread_mutex_lock(&lock);
	vol = percent;
	if (opl3_is_open())
		opl.volume(percent);
	pthread_mutex_unlock(&lock);
}

/* Whether one of AdPlug's players loads the file: the OPL3 can play it
   (a .mus without its instrument bank, for one, it can't) */
int oplplay_knows(const char *path)
{
	CSilentopl silent;
	CPlayer *p;
	int knows;

	pthread_mutex_lock(&load_lock);
	p = CAdPlug::factory(path, &silent, CAdPlug::players, provider);
	pthread_mutex_unlock(&load_lock);
	knows = p != NULL;
	delete p;
	return knows;
}

int oplplay_info(const char *path, int *length_ms, char **title, char **author)
{
	CSilentopl silent;
	CPlayer *p;
	std::string s;

	pthread_mutex_lock(&load_lock);
	p = CAdPlug::factory(path, &silent, CAdPlug::players, provider);
	pthread_mutex_unlock(&load_lock);
	if (!p)
		return -1;
	unsigned long ms = p->songlength(0);
	/* AdPlug stops counting at ten minutes: a song that never ends */
	*length_ms = ms >= 600000 ? CHIP_LENGTH_NONE : (int)ms;
	s = p->gettitle();
	*title = s.empty() ? NULL : chip_text(s.c_str(), s.size());
	s = p->getauthor();
	*author = s.empty() ? NULL : chip_text(s.c_str(), s.size());
	delete p;
	return 0;
}
