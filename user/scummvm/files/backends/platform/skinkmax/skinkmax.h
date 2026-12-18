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

#ifndef BACKENDS_PLATFORM_SKINKMAX_H
#define BACKENDS_PLATFORM_SKINKMAX_H

#include "backends/modular-backend.h"
#include "common/events.h"
#include "common/queue.h"

#include <pthread.h>

namespace Backends {
namespace Log {
class Log;
}
}

class OSystem_SkinkMax : public ModularMixerBackend, public ModularGraphicsBackend, Common::EventSource {
public:
	OSystem_SkinkMax();
	~OSystem_SkinkMax() override;

	void initBackend() override;
	bool hasFeature(Feature f) override;

	bool pollEvent(Common::Event &event) override;

	Common::MutexInternal *createMutex() override;
	uint32 getMillis(bool skipRecord = false) override;
	void delayMillis(uint msecs) override;
	void getTimeAndDate(TimeDate &td, bool skipRecord = false) const override;

	void quit() override;

	void logMessage(LogMessageType::Type type, const char *message) override;

	void addSysArchivesToSearchSet(Common::SearchSet &s, int priority) override;

protected:
	Common::Path getDefaultConfigFileName() override;
	Common::Path getDefaultLogFileName() override;

private:
	Common::WriteStream *createLogFile();
	void addInstalledGames();

	static void *timerThread(void *self);
	static void keyCallback(int code, int pressed);
	void key(int code, bool pressed);
	void pollInput();

	Backends::Log::Log *_logger;

	pthread_t _timerThread;
	bool _timerRunning;
	volatile bool _timerStop;

	Common::Queue<Common::Event> _events;
	bool _keysDown[128];
	byte _mods;
	unsigned _mouseButtons;
};

#endif
