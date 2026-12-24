/*
 * OpenJazz on Skink Max: the music, Epic's MASI modules (PSM), by
 * libmikmod (music_mikmod.cpp), in place of psmplug: on the Gravis Ultrasound,
 * as the DOS game played it on one, the card mixing it; or, with no card
 * free, mixed in software into the sound effects' stream.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

namespace SkinkMaxMusic
{
// libmikmod on the card, or in software at rate (stereo, 16-bit); false
// if neither, and there's no music
bool open(int rate);
void close();
// Whether the card plays it: mix() isn't needed
bool onCard();

// A module from memory, from its start, round again at its end, at its
// own tempo; false if libmikmod can't read it
bool play(const unsigned char *data, int size);
void stop();
void pause(bool paused);
// 0 to 100
void setVolume(int volume);
// psmplug's tempo factor: 128 as written, less faster (80, the game's
// fast feet, is 1.6 times as fast)
void setTempo(unsigned int factor);

// In software: len bytes of the music into stream, in place of what was
// there; called under the audio lock
void mix(unsigned char *stream, int len);
} // namespace SkinkMaxMusic
