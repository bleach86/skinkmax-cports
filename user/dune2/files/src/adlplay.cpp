/** @file src/audio/adlplay.cpp AdPlug's Westwood ADL player, for adlib.c. */

/*
 * AdPlug's Westwood ADL player, ScummVM's Kyrandia AdLib driver, which
 * plays Dune II's .ADL files as its AdLib driver did, on AdPlug's real
 * hardware OPL, Skink Max's OPL3 through libopl3 (skinkmax-cports
 * user/adplug, patches/01-opl3.patch). The file read from memory, as
 * OpenDUNE reads it from its .PAK.
 *
 * Copyright 2026 the Skink Max authors. This program is free software; you
 * can redistribute it and/or modify it under the terms of the GNU General
 * Public License version 2, as published by the Free Software Foundation,
 * as OpenDUNE is.
 */

#include <string>

#include <binstr.h>
#include <adplug/adl.h>
#include <adplug/fprovide.h>
#include <adplug/realopl.h>

#include "adlplay.h"

/* The file's bytes, as the player opens a file */
class MemoryProvider : public CFileProvider {
public:
	MemoryProvider(const unsigned char *data, unsigned long size) : _data(data), _size(size) {}

	binistream *open(std::string) const
	{
		binisstream *f = new binisstream((void *)_data, _size);

		f->setFlag(binio::BigEndian, false);
		f->setFlag(binio::FloatIEEE);
		return f;
	}

	void close(binistream *f) const
	{
		delete f;
	}

private:
	const unsigned char *_data;
	unsigned long _size;
};

static CRealopl *s_opl;
static CadlPlayer *s_player;

extern "C" int ADLPlay_Load(const unsigned char *data, unsigned long size)
{
	MemoryProvider fp(data, size);

	ADLPlay_Free();

	if (s_opl == NULL) s_opl = new CRealopl();
	s_player = new CadlPlayer(s_opl);
	/* The name for its extension, as it checks it */
	if (!s_player->load("music.adl", fp)) {
		ADLPlay_Free();
		return 0;
	}
	/* load() starts its default track: in its place, the chip reset and
	 * track 0, the one that stops everything */
	s_player->rewind(0);
	return 1;
}

extern "C" void ADLPlay_Free(void)
{
	delete s_player;
	s_player = NULL;
}

extern "C" void ADLPlay_Start(unsigned int track)
{
	if (s_player != NULL) s_player->rewind(track);
}

extern "C" void ADLPlay_Add(unsigned int track, unsigned int volume)
{
	if (s_player != NULL) s_player->playSoundEffect(track, volume);
}

extern "C" int ADLPlay_Tick(void)
{
	return s_player != NULL && s_player->update();
}
