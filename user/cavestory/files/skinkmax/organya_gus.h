/*
 * NXEngine-evo on Skink Max: Organya's music on the Gravis Ultrasound
 * (organya_gus.cpp), in place of Organya.cpp's synthesis when /dev/gus
 * opens.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

#include <stdint.h>
#include <vector>

namespace NXE
{
namespace Sound
{
struct Song;
}
}

namespace OrgGus
{
// The card opened and the 100 waves (256 samples each) and the drums put
// in its memory; false if there's no card free, and nothing is played here
bool open(const int16_t *waves, const std::vector<int16_t> *drums);
bool active();

// The song from a beat, at Organya's volume (0..1); the music-volume
// setting is applied on top, as Organya.cpp's mixing applies it
void start(NXE::Sound::Song *song, uint32_t beat, float volume);
// Stopped: the beat it had got to, to start from again
uint32_t stop();
void pause();
void resume();
void setVolume(float volume);
} // namespace OrgGus
