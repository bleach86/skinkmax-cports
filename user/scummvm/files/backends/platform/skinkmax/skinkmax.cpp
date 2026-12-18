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
 * ScummVM on Skink Max, without SDL: the framebuffer (skinkmax-graphics),
 * ALSA (skinkmax-mixer), the OPL3 (skinkmax-opl), and the console's
 * keyboard and the first mouse, read as the other Skink Max ports read
 * them (sys.c). Files, saves, settings and plugins as on any POSIX
 * system, where SDL's POSIX backend keeps them.
 */

#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "common/scummsys.h"

#include "backends/platform/skinkmax/skinkmax.h"
#include "backends/platform/skinkmax/skinkmax-graphics.h"
#include "backends/platform/skinkmax/skinkmax-mixer.h"
#include <libskinkmax.h>

#include "backends/events/default/default-events.h"
#include "backends/fs/posix/posix-fs.h"
#include "backends/fs/posix/posix-fs-factory.h"
#include "backends/log/log.h"
#include "backends/mutex/pthread/pthread-mutex.h"
#include "backends/saves/posix/posix-saves.h"
#include "backends/timer/default/default-timer.h"
#ifdef DYNAMIC_MODULES
#include "backends/plugins/posix/posix-provider.h"
#endif
#include "base/main.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "engines/metaengine.h"
#include "common/fs.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>

OSystem_SkinkMax::OSystem_SkinkMax() :
	_logger(nullptr), _timerRunning(false), _timerStop(false), _mods(Common::KBD_NUM) {
	memset(_keysDown, 0, sizeof(_keysDown));
	_mouseButtons = 0;
	_fsFactory = new POSIXFilesystemFactory();
}

OSystem_SkinkMax::~OSystem_SkinkMax() {
	// The threads stopped before what they call is gone
	delete _mixerManager;
	_mixerManager = nullptr;
	_timerStop = true;
	if (_timerRunning)
		pthread_join(_timerThread, nullptr);
	delete _logger;
	_logger = nullptr;
}

void OSystem_SkinkMax::initBackend() {
	SM_Micros();

	_logger = new Backends::Log::Log(this);
	Common::WriteStream *logFile = createLogFile();
	if (logFile)
		_logger->open(logFile);

	if (SM_ConsoleOpen() != 0)
		exit(1);
	SM_MouseOpen();

	_savefileManager = new POSIXSaveFileManager();
	_timerManager = new DefaultTimerManager();
	_eventManager = new DefaultEventManager(this);
	_graphicsManager = new SkinkMaxGraphicsManager();
	_mixerManager = new SkinkMaxMixerManager();
	_mixerManager->init();

	_timerRunning = pthread_create(&_timerThread, nullptr, timerThread, this) == 0;
	if (!_timerRunning)
		error("No timer thread: %s", strerror(errno));

	BaseBackend::initBackend();

	addInstalledGames();
}

// The games installed as packages, each a link in /usr/share/games/scummvm
// to its directory: those not in the settings yet detected and added, as
// the launcher's Add Game does, and those whose package is gone taken out.
// Run as the backend starts, the engines' detection loaded by then
void OSystem_SkinkMax::addInstalledGames() {
	static const char kGames[] = "/usr/share/games/scummvm";
	const Common::String prefix = Common::String(kGames) + "/";
	bool changed = false;

	// The games' directories already in the settings; those gone, removed
	Common::StringArray known, gone;
	for (const auto &d : ConfMan.getGameDomains()) {
		const Common::String path = ConfMan.getPath("path", d._key).toString('/');
		if (!path.hasPrefix(prefix))
			continue;
		if (Common::FSNode(Common::Path(path, '/')).isDirectory())
			known.push_back(path);
		else
			gone.push_back(d._key);
	}
	for (const auto &target : gone) {
		ConfMan.removeGameDomain(target);
		changed = true;
	}

	Common::FSNode root(Common::Path(kGames, '/'));
	Common::FSList dirs;
	if (root.isDirectory() && root.getChildren(dirs, Common::FSNode::kListDirectoriesOnly)) {
		for (const auto &dir : dirs) {
			const Common::String path = dir.getPath().toString('/');
			bool isKnown = false;
			for (const auto &k : known)
				isKnown = isKnown || k == path;
			if (isKnown)
				continue;

			Common::FSList files;
			if (!dir.getChildren(files, Common::FSNode::kListAll))
				continue;
			DetectedGames games = EngineMan.detectGames(files).listRecognizedGames();
			for (const auto &game : games) {
				Common::String target = EngineMan.createTargetForGame(game);
				// The link's path, not its target's, to see it go
				ConfMan.setPath("path", dir.getPath(), target);
				debug("Added %s from %s", target.c_str(), path.c_str());
				changed = true;
			}
		}
	}

	if (changed)
		ConfMan.flushToDisk();
}

bool OSystem_SkinkMax::hasFeature(Feature f) {
	if (f == kFeatureDisplayLogFile)
		return true;
	return ModularGraphicsBackend::hasFeature(f);
}

// The timer manager's callbacks, checked every 5 ms (SDL's backend: 10);
// every millisecond took a tenth of the CPU
void *OSystem_SkinkMax::timerThread(void *self) {
	OSystem_SkinkMax *sys = (OSystem_SkinkMax *)self;
	struct timespec ts = {0, 5000000};

	while (!sys->_timerStop) {
		nanosleep(&ts, nullptr);
		((DefaultTimerManager *)sys->_timerManager)->handler();
	}
	return nullptr;
}

Common::MutexInternal *OSystem_SkinkMax::createMutex() {
	return createPthreadMutexInternal();
}

uint32 OSystem_SkinkMax::getMillis(bool skipRecord) {
	return (uint32)(SM_Micros() / 1000);
}

void OSystem_SkinkMax::delayMillis(uint msecs) {
	SM_Sleep(msecs);
}

void OSystem_SkinkMax::getTimeAndDate(TimeDate &td, bool skipRecord) const {
	time_t curTime = time(nullptr);
	struct tm t;
	localtime_r(&curTime, &t);
	td.tm_sec = t.tm_sec;
	td.tm_min = t.tm_min;
	td.tm_hour = t.tm_hour;
	td.tm_mday = t.tm_mday;
	td.tm_mon = t.tm_mon;
	td.tm_year = t.tm_year;
	td.tm_wday = t.tm_wday;
}

void OSystem_SkinkMax::quit() {
	destroy();
	exit(0);
}

void OSystem_SkinkMax::logMessage(LogMessageType::Type type, const char *message) {
	FILE *output = type == LogMessageType::kInfo || type == LogMessageType::kDebug ? stdout : stderr;
	fputs(message, output);
	fflush(output);
	if (_logger)
		_logger->print(message);
}

// --------------------------------------------------------------- the files

void OSystem_SkinkMax::addSysArchivesToSearchSet(Common::SearchSet &s, int priority) {
#ifdef DATA_PATH
	Common::FSNode dataNode(DATA_PATH);
	if (dataNode.exists() && dataNode.isDirectory())
		s.add(DATA_PATH, new Common::FSDirectory(dataNode, 4), priority);
#endif
	s.addDirectory(".", ".", priority - 1);
}

// ~/.scummvmrc if there is one, else scummvm.ini in XDG_CONFIG_HOME's
// scummvm, ~/.config/scummvm without it
Common::Path OSystem_SkinkMax::getDefaultConfigFileName() {
	const char *home = getenv("HOME");
	if (home && *home) {
		Common::String old = Common::String(home) + "/.scummvmrc";
		struct stat sb;
		if (stat(old.c_str(), &sb) == 0)
			return Common::Path(old, '/');
	}

	Common::String prefix;
	const char *xdg = getenv("XDG_CONFIG_HOME");
	if (xdg && *xdg) {
		prefix = xdg;
	} else if (home && *home && Posix::assureDirectoryExists(".config", home)) {
		prefix = Common::String(home) + "/.config";
	}
	if (!prefix.empty() && Posix::assureDirectoryExists("scummvm", prefix.c_str()))
		return Common::Path(prefix + "/scummvm/scummvm.ini", '/');
	return Common::Path("scummvm.ini");
}

// scummvm.log in XDG_CACHE_HOME's scummvm/logs, ~/.cache's without it
Common::Path OSystem_SkinkMax::getDefaultLogFileName() {
	Common::String logDir;
	const char *prefix = getenv("XDG_CACHE_HOME");
	if (!prefix || !*prefix) {
		prefix = getenv("HOME");
		if (!prefix)
			return Common::Path();
		logDir = ".cache/";
	}
	logDir += "scummvm/logs";
	if (!Posix::assureDirectoryExists(logDir, prefix))
		return Common::Path();

	Common::Path logPath(prefix);
	logPath.joinInPlace(logDir);
	logPath.joinInPlace("scummvm.log");
	return logPath;
}

Common::WriteStream *OSystem_SkinkMax::createLogFile() {
	Common::Path logFile = ConfMan.hasKey("logfile") ? ConfMan.getPath("logfile") : getDefaultLogFileName();
	if (logFile.empty())
		return nullptr;
	Common::FSNode file(logFile);
	return file.createWriteStream(false);
}

// -------------------------------------------------------------- the events

namespace {

struct KeyMap {
	Common::KeyCode code;
	char plain, shifted;
};

// Linux keycodes (linux/input-event-codes.h) to ScummVM's, and the
// characters of a US keyboard
const KeyMap kKeys[128] = {
	/* 0 */ {Common::KEYCODE_INVALID, 0, 0},
	/* 1 */ {Common::KEYCODE_ESCAPE, 27, 27},
	/* 2 */ {Common::KEYCODE_1, '1', '!'},
	/* 3 */ {Common::KEYCODE_2, '2', '@'},
	/* 4 */ {Common::KEYCODE_3, '3', '#'},
	/* 5 */ {Common::KEYCODE_4, '4', '$'},
	/* 6 */ {Common::KEYCODE_5, '5', '%'},
	/* 7 */ {Common::KEYCODE_6, '6', '^'},
	/* 8 */ {Common::KEYCODE_7, '7', '&'},
	/* 9 */ {Common::KEYCODE_8, '8', '*'},
	/* 10 */ {Common::KEYCODE_9, '9', '('},
	/* 11 */ {Common::KEYCODE_0, '0', ')'},
	/* 12 */ {Common::KEYCODE_MINUS, '-', '_'},
	/* 13 */ {Common::KEYCODE_EQUALS, '=', '+'},
	/* 14 */ {Common::KEYCODE_BACKSPACE, 8, 8},
	/* 15 */ {Common::KEYCODE_TAB, 9, 9},
	/* 16 */ {Common::KEYCODE_q, 'q', 'Q'},
	/* 17 */ {Common::KEYCODE_w, 'w', 'W'},
	/* 18 */ {Common::KEYCODE_e, 'e', 'E'},
	/* 19 */ {Common::KEYCODE_r, 'r', 'R'},
	/* 20 */ {Common::KEYCODE_t, 't', 'T'},
	/* 21 */ {Common::KEYCODE_y, 'y', 'Y'},
	/* 22 */ {Common::KEYCODE_u, 'u', 'U'},
	/* 23 */ {Common::KEYCODE_i, 'i', 'I'},
	/* 24 */ {Common::KEYCODE_o, 'o', 'O'},
	/* 25 */ {Common::KEYCODE_p, 'p', 'P'},
	/* 26 */ {Common::KEYCODE_LEFTBRACKET, '[', '{'},
	/* 27 */ {Common::KEYCODE_RIGHTBRACKET, ']', '}'},
	/* 28 */ {Common::KEYCODE_RETURN, 13, 13},
	/* 29 */ {Common::KEYCODE_LCTRL, 0, 0},
	/* 30 */ {Common::KEYCODE_a, 'a', 'A'},
	/* 31 */ {Common::KEYCODE_s, 's', 'S'},
	/* 32 */ {Common::KEYCODE_d, 'd', 'D'},
	/* 33 */ {Common::KEYCODE_f, 'f', 'F'},
	/* 34 */ {Common::KEYCODE_g, 'g', 'G'},
	/* 35 */ {Common::KEYCODE_h, 'h', 'H'},
	/* 36 */ {Common::KEYCODE_j, 'j', 'J'},
	/* 37 */ {Common::KEYCODE_k, 'k', 'K'},
	/* 38 */ {Common::KEYCODE_l, 'l', 'L'},
	/* 39 */ {Common::KEYCODE_SEMICOLON, ';', ':'},
	/* 40 */ {Common::KEYCODE_QUOTE, '\'', '"'},
	/* 41 */ {Common::KEYCODE_BACKQUOTE, '`', '~'},
	/* 42 */ {Common::KEYCODE_LSHIFT, 0, 0},
	/* 43 */ {Common::KEYCODE_BACKSLASH, '\\', '|'},
	/* 44 */ {Common::KEYCODE_z, 'z', 'Z'},
	/* 45 */ {Common::KEYCODE_x, 'x', 'X'},
	/* 46 */ {Common::KEYCODE_c, 'c', 'C'},
	/* 47 */ {Common::KEYCODE_v, 'v', 'V'},
	/* 48 */ {Common::KEYCODE_b, 'b', 'B'},
	/* 49 */ {Common::KEYCODE_n, 'n', 'N'},
	/* 50 */ {Common::KEYCODE_m, 'm', 'M'},
	/* 51 */ {Common::KEYCODE_COMMA, ',', '<'},
	/* 52 */ {Common::KEYCODE_PERIOD, '.', '>'},
	/* 53 */ {Common::KEYCODE_SLASH, '/', '?'},
	/* 54 */ {Common::KEYCODE_RSHIFT, 0, 0},
	/* 55 */ {Common::KEYCODE_KP_MULTIPLY, '*', '*'},
	/* 56 */ {Common::KEYCODE_LALT, 0, 0},
	/* 57 */ {Common::KEYCODE_SPACE, ' ', ' '},
	/* 58 */ {Common::KEYCODE_CAPSLOCK, 0, 0},
	/* 59 */ {Common::KEYCODE_F1, 0, 0},
	/* 60 */ {Common::KEYCODE_F2, 0, 0},
	/* 61 */ {Common::KEYCODE_F3, 0, 0},
	/* 62 */ {Common::KEYCODE_F4, 0, 0},
	/* 63 */ {Common::KEYCODE_F5, 0, 0},
	/* 64 */ {Common::KEYCODE_F6, 0, 0},
	/* 65 */ {Common::KEYCODE_F7, 0, 0},
	/* 66 */ {Common::KEYCODE_F8, 0, 0},
	/* 67 */ {Common::KEYCODE_F9, 0, 0},
	/* 68 */ {Common::KEYCODE_F10, 0, 0},
	/* 69 */ {Common::KEYCODE_NUMLOCK, 0, 0},
	/* 70 */ {Common::KEYCODE_SCROLLOCK, 0, 0},
	/* 71 */ {Common::KEYCODE_KP7, '7', 0},
	/* 72 */ {Common::KEYCODE_KP8, '8', 0},
	/* 73 */ {Common::KEYCODE_KP9, '9', 0},
	/* 74 */ {Common::KEYCODE_KP_MINUS, '-', '-'},
	/* 75 */ {Common::KEYCODE_KP4, '4', 0},
	/* 76 */ {Common::KEYCODE_KP5, '5', 0},
	/* 77 */ {Common::KEYCODE_KP6, '6', 0},
	/* 78 */ {Common::KEYCODE_KP_PLUS, '+', '+'},
	/* 79 */ {Common::KEYCODE_KP1, '1', 0},
	/* 80 */ {Common::KEYCODE_KP2, '2', 0},
	/* 81 */ {Common::KEYCODE_KP3, '3', 0},
	/* 82 */ {Common::KEYCODE_KP0, '0', 0},
	/* 83 */ {Common::KEYCODE_KP_PERIOD, '.', 0},
	/* 84 */ {Common::KEYCODE_INVALID, 0, 0},
	/* 85 */ {Common::KEYCODE_INVALID, 0, 0},
	/* 86 */ {Common::KEYCODE_LESS, '<', '>'},
	/* 87 */ {Common::KEYCODE_F11, 0, 0},
	/* 88 */ {Common::KEYCODE_F12, 0, 0},
	/* 89-95 */ {Common::KEYCODE_INVALID, 0, 0}, {Common::KEYCODE_INVALID, 0, 0},
	{Common::KEYCODE_INVALID, 0, 0}, {Common::KEYCODE_INVALID, 0, 0},
	{Common::KEYCODE_INVALID, 0, 0}, {Common::KEYCODE_INVALID, 0, 0},
	{Common::KEYCODE_INVALID, 0, 0},
	/* 96 */ {Common::KEYCODE_KP_ENTER, 13, 13},
	/* 97 */ {Common::KEYCODE_RCTRL, 0, 0},
	/* 98 */ {Common::KEYCODE_KP_DIVIDE, '/', '/'},
	/* 99 */ {Common::KEYCODE_SYSREQ, 0, 0},
	/* 100 */ {Common::KEYCODE_RALT, 0, 0},
	/* 101 */ {Common::KEYCODE_INVALID, 0, 0},
	/* 102 */ {Common::KEYCODE_HOME, 0, 0},
	/* 103 */ {Common::KEYCODE_UP, 0, 0},
	/* 104 */ {Common::KEYCODE_PAGEUP, 0, 0},
	/* 105 */ {Common::KEYCODE_LEFT, 0, 0},
	/* 106 */ {Common::KEYCODE_RIGHT, 0, 0},
	/* 107 */ {Common::KEYCODE_END, 0, 0},
	/* 108 */ {Common::KEYCODE_DOWN, 0, 0},
	/* 109 */ {Common::KEYCODE_PAGEDOWN, 0, 0},
	/* 110 */ {Common::KEYCODE_INSERT, 0, 0},
	/* 111 */ {Common::KEYCODE_DELETE, 127, 127},
	/* 112-116 */ {Common::KEYCODE_INVALID, 0, 0}, {Common::KEYCODE_INVALID, 0, 0},
	{Common::KEYCODE_INVALID, 0, 0}, {Common::KEYCODE_INVALID, 0, 0},
	{Common::KEYCODE_INVALID, 0, 0},
	/* 117 */ {Common::KEYCODE_KP_EQUALS, '=', '='},
	/* 118 */ {Common::KEYCODE_INVALID, 0, 0},
	/* 119 */ {Common::KEYCODE_PAUSE, 0, 0},
	/* 120-124 */ {Common::KEYCODE_INVALID, 0, 0}, {Common::KEYCODE_INVALID, 0, 0},
	{Common::KEYCODE_INVALID, 0, 0}, {Common::KEYCODE_INVALID, 0, 0},
	{Common::KEYCODE_INVALID, 0, 0},
	/* 125 */ {Common::KEYCODE_LSUPER, 0, 0},
	/* 126 */ {Common::KEYCODE_RSUPER, 0, 0},
	/* 127 */ {Common::KEYCODE_MENU, 0, 0},
};

OSystem_SkinkMax *g_skinkmax;

} // End of anonymous namespace

void OSystem_SkinkMax::keyCallback(int code, int pressed) {
	g_skinkmax->key(code, pressed != 0);
}

// The ascii as SDL's backend gives it: F1 to F9 their codes, the keypad's
// digits only with Num Lock on, the arrows and the like their keycodes,
// Ctrl and Alt the unshifted letter, else the US keyboard's character
void OSystem_SkinkMax::key(int code, bool pressed) {
	if (code <= 0 || code >= 128 || kKeys[code].code == Common::KEYCODE_INVALID)
		return;
	const KeyMap &k = kKeys[code];

	const bool repeat = pressed && _keysDown[code];
	_keysDown[code] = pressed;

	// The modifiers: held (either of a pair), or toggled by a press
	byte held = 0;
	if (_keysDown[42] || _keysDown[54])
		held |= Common::KBD_SHIFT;
	if (_keysDown[29] || _keysDown[97])
		held |= Common::KBD_CTRL;
	if (_keysDown[56] || _keysDown[100])
		held |= Common::KBD_ALT;
	if (_keysDown[125] || _keysDown[126])
		held |= Common::KBD_META;
	_mods = (_mods & Common::KBD_STICKY) | held;
	if (pressed && !repeat) {
		if (k.code == Common::KEYCODE_CAPSLOCK)
			_mods ^= Common::KBD_CAPS;
		else if (k.code == Common::KEYCODE_NUMLOCK)
			_mods ^= Common::KBD_NUM;
		else if (k.code == Common::KEYCODE_SCROLLOCK)
			_mods ^= Common::KBD_SCRL;
	}

	const bool shift = (_mods & Common::KBD_SHIFT) != 0;
	uint16 ascii;
	if (k.code >= Common::KEYCODE_F1 && k.code <= Common::KEYCODE_F9) {
		ascii = k.code - Common::KEYCODE_F1 + Common::ASCII_F1;
	} else if (k.code >= Common::KEYCODE_KP0 && k.code <= Common::KEYCODE_KP_PERIOD) {
		ascii = (_mods & Common::KBD_NUM) ? k.plain : 0;
	} else if (k.code >= Common::KEYCODE_UP && k.code <= Common::KEYCODE_PAGEDOWN) {
		ascii = k.code;
	} else if (_mods & (Common::KBD_CTRL | Common::KBD_ALT)) {
		ascii = k.plain >= 'a' && k.plain <= 'z' && shift ? k.shifted : (k.plain ? k.plain : 0);
	} else if (k.plain) {
		bool upper = shift;
		if (k.plain >= 'a' && k.plain <= 'z' && (_mods & Common::KBD_CAPS))
			upper = !upper;
		ascii = upper ? k.shifted : k.plain;
	} else if (k.code >= Common::KEYCODE_NUMLOCK && k.code < Common::KEYCODE_LAST) {
		ascii = 0;
	} else {
		ascii = k.code;
	}

	Common::Event e;
	e.type = pressed ? Common::EVENT_KEYDOWN : Common::EVENT_KEYUP;
	e.kbdRepeat = repeat;
	e.kbd = Common::KeyState(k.code, ascii, _mods);
	_events.push(e);
}

void OSystem_SkinkMax::pollInput() {
	g_skinkmax = this;
	SM_PollKeyboard(keyCallback);

	SkinkMaxGraphicsManager *gfx = (SkinkMaxGraphicsManager *)_graphicsManager;
	int dx, dy, wheel;
	unsigned buttons;
	SM_PollMouse(&dx, &dy, &buttons, &wheel);

	Common::Event e;
	if (dx || dy) {
		Common::Point before = gfx->getMousePosition();
		gfx->moveMouse(dx, dy);
		e.mouse = gfx->getMousePosition();
		if (e.mouse != before) {
			e.type = Common::EVENT_MOUSEMOVE;
			e.relMouse = Common::Point(dx, dy);
			_events.push(e);
		}
	}
	e.mouse = gfx->getMousePosition();
	e.relMouse = Common::Point();

	static const Common::EventType down[3] = {Common::EVENT_LBUTTONDOWN, Common::EVENT_RBUTTONDOWN, Common::EVENT_MBUTTONDOWN};
	static const Common::EventType up[3] = {Common::EVENT_LBUTTONUP, Common::EVENT_RBUTTONUP, Common::EVENT_MBUTTONUP};
	for (int i = 0; i < 3; i++) {
		const unsigned bit = 1u << i;
		if ((buttons ^ _mouseButtons) & bit) {
			e.type = (buttons & bit) ? down[i] : up[i];
			_events.push(e);
		}
	}
	_mouseButtons = buttons;

	for (; wheel > 0; wheel--) {
		e.type = Common::EVENT_WHEELUP;
		_events.push(e);
	}
	for (; wheel < 0; wheel++) {
		e.type = Common::EVENT_WHEELDOWN;
		_events.push(e);
	}
}

bool OSystem_SkinkMax::pollEvent(Common::Event &event) {
	if (_events.empty())
		pollInput();
	if (_events.empty())
		return false;
	event = _events.pop();
	return true;
}

// ----------------------------------------------------------------- main

int main(int argc, char *argv[]) {
	g_system = new OSystem_SkinkMax();

#ifdef DYNAMIC_MODULES
	PluginManager::instance().addPluginProvider(new POSIXPluginProvider());
#endif

	int res = scummvm_main(argc, argv);
	g_system->destroy();
	return res;
}
