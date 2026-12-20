/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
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
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "common/scummsys.h"

#include "backends/platform/skinkmax/skinkmax-mixer.h"
#include "audio/mixer_intern.h"
#include "common/textconsole.h"

#include <libskinkmax.h>
#include <string.h>

enum {
	kRate = 44100,
	kChannels = 2,
	kPeriod = 512,
	kPeriods = 4
};

SkinkMaxMixerManager::SkinkMaxMixerManager() : _open(false) {
}

SkinkMaxMixerManager::~SkinkMaxMixerManager() {
	if (_open)
		SM_AudioClose();
}

void SkinkMaxMixerManager::init() {
	// Without sound, a mixer all the same, its sounds never played
	const int rate = SM_AudioRate(kRate);
	_mixer = new Audio::MixerImpl(rate, true, kPeriod);
	_open = SM_AudioOpen(rate, kChannels, kPeriod, kPeriods, fill, this) == 0;
	if (_open)
		_mixer->setReady(true);
}

void SkinkMaxMixerManager::suspendAudio() {
	_audioSuspended = true;
}

int SkinkMaxMixerManager::resumeAudio() {
	if (!_audioSuspended)
		return -2;
	_audioSuspended = false;
	return 0;
}

// libskinkmax's sound thread's: a period at a time, mixed (silence while
// suspended)
void SkinkMaxMixerManager::fill(void *self, int16_t *buf, int frames) {
	SkinkMaxMixerManager *m = (SkinkMaxMixerManager *)self;

	if (m->_audioSuspended)
		memset(buf, 0, frames * kChannels * sizeof(*buf));
	else
		m->_mixer->mixCallback((byte *)buf, frames * kChannels * sizeof(*buf));
}
