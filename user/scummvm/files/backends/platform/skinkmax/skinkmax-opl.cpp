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

/*
 * Skink Max's OPL3: the chip itself, through libopl3. Each write waits as
 * ScummVM's driver for a real chip on the parallel port does
 * (audio/opl2lpt.cpp): 4 us after the index, 23 us after the data, 17
 * and 96 ISA accesses' time, the port's write and 16 or 95 more, spun on
 * the clock by libopl3 (a sleep would take the timer slack's 50 us more),
 * under its lock, as the callback thread and the engine's both write.
 * One instance has the chip at a time, as one program has /dev/opl3; the
 * kernel resets it as it's closed.
 *
 * The callbacks run on a thread of their own at the rate asked for,
 * not through the timer manager, which RealChip limits to 100 a second
 * (several calls bunched into each).
 */

#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "common/scummsys.h"

#include "common/textconsole.h"
#include "audio/fmopl.h"

#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <time.h>

#include <libopl3.h>

namespace OPL {
namespace SkinkMax {

class OPL : public ::OPL::OPL {
public:
	explicit OPL(Config::OplType type);
	~OPL() override;

	bool init() override;
	void reset() override;

	void write(int a, int v) override;
	void writeReg(int r, int v) override;

	void setCallbackFrequency(int timerFrequency) override;

protected:
	void startCallbacks(int timerFrequency) override;
	void stopCallbacks() override;

private:
	static void *callbackThread(void *self);
	void out(int r, int v);

	Config::OplType _type;
	bool _open;
	int _index;

	pthread_t _thread;
	bool _threadRunning;
	volatile bool _threadStop;
	int _freq;
};

OPL::OPL(Config::OplType type) :
	_type(type), _open(false), _index(0), _threadRunning(false),
	_threadStop(false), _freq(0) {
}

OPL::~OPL() {
	stop();
	if (_open)
		opl3_close();
}

bool OPL::init() {
	if (opl3_is_open()) {
		warning("/dev/opl3: %s", strerror(EBUSY));
		return false;
	}
	if (opl3_open() < 0) {
		warning("/dev/opl3: %s", strerror(errno));
		return false;
	}
	_open = true;
	reset();
	return true;
}

// The chip as at power on, whatever the last program left: OPL3 mode to
// reach the second bank, every register of both banks zeroed, OPL2 mode
// again. Then, for two OPL2s, OPL3 mode and their panning.
void OPL::reset() {
	out(0x105, 1);
	out(0x104, 0);
	for (int r = 0x1b0; r <= 0x1b8; r++)
		out(r, 0);
	for (int r = 0x120; r <= 0x1f5; r++)
		out(r, 0);
	out(0x105, 0);
	for (int r = 0xb0; r <= 0xb8; r++)
		out(r, 0);
	for (int r = 0x01; r <= 0xf5; r++)
		out(r, 0);
	_index = 0;
	_rhythmMode = false;
	initDualOpl2OnOpl3(_type);
}

void OPL::write(int port, int val) {
	if (port & 1) {
		writeReg(_index, val);
	} else if (_type == Config::kOpl2) {
		_index = val & 0xff;
	} else {
		_index = (val & 0xff) | ((port << 7) & 0x100);
	}
}

void OPL::writeReg(int r, int v) {
	r &= _type == Config::kOpl2 ? 0xff : 0x1ff;
	v &= 0xff;

	if (!emulateDualOpl2OnOpl3(r, v, _type))
		return;
	out(r, v);
}

void OPL::out(int r, int v) {
	if (_open)
		opl3_write(r & 0x1ff, v, 16, 95);
}

void OPL::setCallbackFrequency(int timerFrequency) {
	stopCallbacks();
	startCallbacks(timerFrequency);
}

void OPL::startCallbacks(int timerFrequency) {
	_freq = timerFrequency;
	_threadStop = false;
	_threadRunning = pthread_create(&_thread, nullptr, callbackThread, this) == 0;
	if (!_threadRunning)
		warning("OPL: no callback thread: %s", strerror(errno));
}

void OPL::stopCallbacks() {
	if (!_threadRunning)
		return;
	_threadStop = true;
	// Called from a callback (a driver stopping itself), it can't wait
	// on its own thread
	if (pthread_equal(pthread_self(), _thread))
		pthread_detach(_thread);
	else
		pthread_join(_thread, nullptr);
	_threadRunning = false;
}

// The callback _freq times a second, against CLOCK_MONOTONIC so the rate
// doesn't drift; after a stall of more than a tenth of a second the
// time is caught up rather than the missed calls made at once
void *OPL::callbackThread(void *self) {
	OPL *opl = (OPL *)self;
	const long long period = 1000000000LL / opl->_freq;
	struct timespec next;

	clock_gettime(CLOCK_MONOTONIC, &next);
	while (!opl->_threadStop) {
		long long ns = next.tv_nsec + period;
		next.tv_sec += ns / 1000000000LL;
		next.tv_nsec = ns % 1000000000LL;
		while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, nullptr) == EINTR) {
		}
		if (opl->_threadStop)
			break;
		if (opl->_callback && opl->_callback->isValid())
			(*opl->_callback)();

		struct timespec now;
		clock_gettime(CLOCK_MONOTONIC, &now);
		long long behind = (now.tv_sec - next.tv_sec) * 1000000000LL + (now.tv_nsec - next.tv_nsec);
		if (behind > 100000000LL)
			next = now;
	}
	return nullptr;
}

::OPL::OPL *create(Config::OplType type) {
	return new OPL(type);
}

} // End of namespace SkinkMax
} // End of namespace OPL
