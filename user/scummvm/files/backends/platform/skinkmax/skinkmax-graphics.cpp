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

#include "backends/platform/skinkmax/skinkmax-graphics.h"
#include <libskinkmax.h>
#include "common/textconsole.h"

#include <string.h>

namespace {

const Graphics::PixelFormat kRGB565(2, 5, 6, 5, 0, 11, 5, 0, 0);
const Graphics::PixelFormat kRGB555(2, 5, 5, 5, 0, 10, 5, 0, 0);
const Graphics::PixelFormat kARGB8888(4, 8, 8, 8, 8, 16, 8, 0, 24);
const Graphics::PixelFormat kXRGB8888(4, 8, 8, 8, 0, 16, 8, 0, 0);
const Graphics::PixelFormat kRGBA8888(4, 8, 8, 8, 8, 24, 16, 8, 0);

// The smallest rectangle holding both, either maybe empty
Common::Rect unite(const Common::Rect &a, const Common::Rect &b) {
	if (a.isEmpty())
		return b;
	if (b.isEmpty())
		return a;
	Common::Rect r(a);
	r.extend(b);
	return r;
}

bool is32(const Graphics::PixelFormat &f) {
	return f == kARGB8888 || f == kXRGB8888;
}

} // End of anonymous namespace

SkinkMaxGraphicsManager::SkinkMaxGraphicsManager() :
	_cursorPaletteEnabled(false), _inTransaction(false), _newWidth(0), _newHeight(0),
	_screenChangeID(0), _overlayVisible(false), _overlayInGUI(false), _shakeX(0), _shakeY(0),
	_redrawAll(true), _shown(nullptr), _fullFrames(2), _cursorMask(nullptr), _hotX(0),
	_hotY(0), _keyColor(0), _cursorVisible(false), _cursorChanged(false), _mouseX(0),
	_mouseY(0), _mouseW(1), _mouseH(1) {
	_mode.w = _mode.h = 0;
	memset(_palette, 0, sizeof(_palette));
	memset(_paletteRGB, 0, sizeof(_paletteRGB));
	memset(_cursorPalette, 0, sizeof(_cursorPalette));
	buildTables();
	_newFormat = Graphics::PixelFormat::createFormatCLUT8();
	_gameScreen.create(320, 200, _newFormat);
	_overlay.create(640, 400, kRGB565);
	setMouseArea(_gameScreen.w, _gameScreen.h);
}

SkinkMaxGraphicsManager::~SkinkMaxGraphicsManager() {
	_gameScreen.free();
	_overlay.free();
	_cursor.free();
	delete[] _cursorMask;
}

void SkinkMaxGraphicsManager::buildTables() {
	for (int i = 0; i < 256; i++) {
		// RGB565: the low byte holds blue and green's low three bits, the
		// high byte green's high three bits and red; each widened to 8
		// bits by repeating its top bits below
		int b = i & 31, gLo = i >> 5;
		int gHi = i & 7, r = i >> 3;
		_rgb565Lo[i] = (uint32)((b << 3) | (b >> 2)) | (uint32)(gLo << 2) << 8;
		_rgb565Hi[i] = (uint32)((gHi << 5) | (gHi >> 1)) << 8 | (uint32)((r << 3) | (r >> 2)) << 16;

		// RGB555: the low byte blue and green's low three bits, the high
		// byte green's high two bits and red
		int g2 = (i & 3), r5 = (i >> 2) & 31;
		_rgb555Lo[i] = (uint32)((b << 3) | (b >> 2)) | (uint32)(gLo << 3) << 8;
		_rgb555Hi[i] = (uint32)((g2 << 6) | (g2 << 1)) << 8 | (uint32)((r5 << 3) | (r5 >> 2)) << 16;
	}
}

// ---------------------------------------------------------------- features

bool SkinkMaxGraphicsManager::hasFeature(OSystem::Feature f) const {
	return f == OSystem::kFeatureCursorPalette;
}

void SkinkMaxGraphicsManager::setFeatureState(OSystem::Feature f, bool enable) {
	if (f == OSystem::kFeatureCursorPalette) {
		_cursorPaletteEnabled = enable;
		_cursorChanged = true;
	}
}

bool SkinkMaxGraphicsManager::getFeatureState(OSystem::Feature f) const {
	return f == OSystem::kFeatureCursorPalette && _cursorPaletteEnabled;
}

#ifdef USE_RGB_COLOR
Common::List<Graphics::PixelFormat> SkinkMaxGraphicsManager::getSupportedFormats() const {
	Common::List<Graphics::PixelFormat> list;
	list.push_back(kRGB565);
	list.push_back(kXRGB8888);
	list.push_back(kARGB8888);
	list.push_back(kRGBA8888);
	list.push_back(kRGB555);
	list.push_back(Graphics::PixelFormat::createFormatCLUT8());
	return list;
}
#endif

// ------------------------------------------------------------ the game's screen

SkinkMaxGraphicsManager::Mode SkinkMaxGraphicsManager::modeFor(int w, int h) {
	Mode m;
	if (w <= 320 && h <= 240) {
		m.w = 320;
		m.h = h <= 200 ? 200 : 240;
	} else {
		m.w = 640;
		m.h = h <= 400 ? 400 : 480;
	}
	return m;
}

void SkinkMaxGraphicsManager::beginGFXTransaction() {
	_inTransaction = true;
	_newWidth = _gameScreen.w;
	_newHeight = _gameScreen.h;
	_newFormat = _gameScreen.format;
}

void SkinkMaxGraphicsManager::initSize(uint width, uint height, const Graphics::PixelFormat *format) {
	bool inTransaction = _inTransaction;
	if (!inTransaction)
		beginGFXTransaction();
	_newWidth = width;
	_newHeight = height;
	_newFormat = format ? *format : Graphics::PixelFormat::createFormatCLUT8();
	if (!inTransaction)
		endGFXTransaction();
}

OSystem::TransactionError SkinkMaxGraphicsManager::endGFXTransaction() {
	_inTransaction = false;
	int errors = OSystem::kTransactionSuccess;

	if (_newWidth > 640 || _newHeight > 480 || _newWidth == 0 || _newHeight == 0) {
		warning("%ux%u is larger than the screen, 640x480", _newWidth, _newHeight);
		errors |= OSystem::kTransactionSizeChangeFailed;
		_newWidth = _gameScreen.w;
		_newHeight = _gameScreen.h;
	}
	// Any 16 or 32-bit format: those not listed drawn the slow way
	bool formatOK = _newFormat.isCLUT8();
#ifdef USE_RGB_COLOR
	formatOK = formatOK || _newFormat.bytesPerPixel == 2 || _newFormat.bytesPerPixel == 4;
#endif
	if (!formatOK) {
		errors |= OSystem::kTransactionFormatNotSupported;
		_newFormat = _gameScreen.format;
	}

	if (_newWidth != (uint)_gameScreen.w || _newHeight != (uint)_gameScreen.h ||
	    _newFormat != _gameScreen.format) {
		_gameScreen.create(_newWidth, _newHeight, _newFormat);
		memset(_gameScreen.getPixels(), 0, _gameScreen.pitch * _gameScreen.h);
		_redrawAll = true;
		_screenChangeID++;
		resizeOverlay();
		if (!_overlayInGUI)
			setMouseArea(_gameScreen.w, _gameScreen.h);
	}
	return (OSystem::TransactionError)errors;
}

void SkinkMaxGraphicsManager::setPalette(const byte *colors, uint start, uint num) {
	for (uint i = 0; i < num; i++, colors += 3) {
		memcpy(&_paletteRGB[(start + i) * 3], colors, 3);
		_palette[start + i] = (uint32)colors[0] << 16 | (uint32)colors[1] << 8 | colors[2];
	}
	if (_gameScreen.format.isCLUT8())
		_redrawAll = true;
	if (!_cursorPaletteEnabled)
		_cursorChanged = true;
}

void SkinkMaxGraphicsManager::grabPalette(byte *colors, uint start, uint num) const {
	memcpy(colors, &_paletteRGB[start * 3], num * 3);
}

void SkinkMaxGraphicsManager::dirtyGame(const Common::Rect &r) {
	_gameDirty = unite(_gameDirty, r);
}

void SkinkMaxGraphicsManager::dirtyOverlay(const Common::Rect &r) {
	_overlayDirty = unite(_overlayDirty, r);
}

void SkinkMaxGraphicsManager::copyRectToScreen(const void *buf, int pitch, int x, int y, int w, int h) {
	_gameScreen.copyRectToSurface(buf, pitch, x, y, w, h);
	dirtyGame(Common::Rect(x, y, x + w, y + h));
}

Graphics::Surface *SkinkMaxGraphicsManager::lockScreen() {
	return &_gameScreen;
}

void SkinkMaxGraphicsManager::unlockScreen() {
	dirtyGame(Common::Rect(_gameScreen.w, _gameScreen.h));
}

void SkinkMaxGraphicsManager::fillScreen(uint32 col) {
	fillScreen(Common::Rect(_gameScreen.w, _gameScreen.h), col);
}

void SkinkMaxGraphicsManager::fillScreen(const Common::Rect &r, uint32 col) {
	Common::Rect c = r.findIntersectingRect(Common::Rect(_gameScreen.w, _gameScreen.h));
	if (c.isEmpty())
		return;
	_gameScreen.fillRect(c, col);
	dirtyGame(c);
}

void SkinkMaxGraphicsManager::setShakePos(int shakeXOffset, int shakeYOffset) {
	if (shakeXOffset != _shakeX || shakeYOffset != _shakeY) {
		_shakeX = shakeXOffset;
		_shakeY = shakeYOffset;
		if (!_overlayVisible)
			_redrawAll = true;
	}
}

// ------------------------------------------------------------- the overlay

// 640x400, or 640x480 under a game taller than 400
void SkinkMaxGraphicsManager::resizeOverlay() {
	int h = _gameScreen.h > 400 ? 480 : 400;
	if (_overlay.h == h)
		return;
	_overlay.create(640, h, kRGB565);
	memset(_overlay.getPixels(), 0, _overlay.pitch * _overlay.h);
	if (_overlayInGUI)
		setMouseArea(_overlay.w, _overlay.h);
	if (_overlayVisible)
		_redrawAll = true;
}

void SkinkMaxGraphicsManager::showOverlay(bool inGUI) {
	if (inGUI != _overlayInGUI) {
		_overlayInGUI = inGUI;
		const Graphics::Surface &s = activeSurface();
		setMouseArea(s.w, s.h);
	}
	if (!_overlayVisible) {
		_overlayVisible = true;
		_redrawAll = true;
	}
}

void SkinkMaxGraphicsManager::hideOverlay() {
	if (!_overlayVisible)
		return;
	_overlayVisible = false;
	if (_overlayInGUI) {
		_overlayInGUI = false;
		setMouseArea(_gameScreen.w, _gameScreen.h);
	}
	_redrawAll = true;
}

// The game's screen behind the GUI, scaled to the overlay, as SDL's
// backend has it
void SkinkMaxGraphicsManager::clearOverlay() {
	const int ow = _overlay.w, oh = _overlay.h;
	const int gw = _gameScreen.w, gh = _gameScreen.h;
	const Graphics::PixelFormat &gf = _gameScreen.format;

	for (int y = 0; y < oh; y++) {
		uint16 *dst = (uint16 *)_overlay.getBasePtr(0, y);
		const int sy = y * gh / oh;
		const byte *src = (const byte *)_gameScreen.getBasePtr(0, sy);
		for (int x = 0; x < ow; x++) {
			const int sx = x * gw / ow;
			uint32 c;
			if (gf.bytesPerPixel == 1)
				c = _palette[src[sx]];
			else if (gf.bytesPerPixel == 2)
				c = toXRGB(gf, ((const uint16 *)src)[sx]);
			else
				c = toXRGB(gf, ((const uint32 *)src)[sx]);
			dst[x] = (uint16)(((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 0x001f));
		}
	}
	dirtyOverlay(Common::Rect(ow, oh));
}

void SkinkMaxGraphicsManager::grabOverlay(Graphics::Surface &surface) const {
	assert(surface.w >= _overlay.w && surface.h >= _overlay.h);
	assert(surface.format == _overlay.format);
	surface.copyRectToSurface(_overlay, 0, 0, Common::Rect(_overlay.w, _overlay.h));
}

void SkinkMaxGraphicsManager::copyRectToOverlay(const void *buf, int pitch, int x, int y, int w, int h) {
	// Clipped, as the GUI asks for parts off the overlay
	Common::Rect r = Common::Rect(x, y, x + w, y + h).findIntersectingRect(Common::Rect(_overlay.w, _overlay.h));
	if (r.isEmpty())
		return;
	const byte *src = (const byte *)buf + (r.top - y) * pitch + (r.left - x) * 2;
	_overlay.copyRectToSurface(src, pitch, r.left, r.top, r.width(), r.height());
	dirtyOverlay(r);
}

// --------------------------------------------------------------- the mouse

const Graphics::Surface &SkinkMaxGraphicsManager::activeSurface() const {
	return _overlayInGUI ? _overlay : _gameScreen;
}

// Its place kept as the same fraction of the new area
void SkinkMaxGraphicsManager::setMouseArea(int w, int h) {
	if (w < 1 || h < 1)
		return;
	_mouseX = (int)((long long)_mouseX * w / _mouseW);
	_mouseY = (int)((long long)_mouseY * h / _mouseH);
	_mouseW = w;
	_mouseH = h;
}

// A count a pixel across 640, so the same speed in a 320-wide area
void SkinkMaxGraphicsManager::moveMouse(int dx, int dy) {
	_mouseX = CLIP(_mouseX + dx * 256 * _mouseW / 640, 0, _mouseW * 256 - 1);
	_mouseY = CLIP(_mouseY + dy * 256 * _mouseW / 640, 0, _mouseH * 256 - 1);
}

Common::Point SkinkMaxGraphicsManager::getMousePosition() const {
	return Common::Point(_mouseX >> 8, _mouseY >> 8);
}

void SkinkMaxGraphicsManager::warpMouse(int x, int y) {
	_mouseX = CLIP(x, 0, _mouseW - 1) * 256 + 128;
	_mouseY = CLIP(y, 0, _mouseH - 1) * 256 + 128;
}

bool SkinkMaxGraphicsManager::showMouse(bool visible) {
	bool last = _cursorVisible;
	_cursorVisible = visible;
	return last;
}

void SkinkMaxGraphicsManager::setMouseCursor(const void *buf, uint w, uint h, int hotspotX, int hotspotY,
                                             uint32 keycolor, const Graphics::PixelFormat *format,
                                             const byte *mask, frac_t scaleX, frac_t scaleY) {
	const Graphics::PixelFormat f = format ? *format : Graphics::PixelFormat::createFormatCLUT8();

	delete[] _cursorMask;
	_cursorMask = nullptr;
	_cursor.free();
	if (!buf || !w || !h) {
		_cursorChanged = true;
		return;
	}
	_cursor.create(w, h, f);
	_cursor.copyRectToSurface(buf, w * f.bytesPerPixel, 0, 0, w, h);
	if (mask) {
		_cursorMask = new byte[w * h];
		memcpy(_cursorMask, mask, w * h);
	}
	_hotX = hotspotX;
	_hotY = hotspotY;
	_keyColor = keycolor;
	_cursorChanged = true;
}

void SkinkMaxGraphicsManager::setCursorPalette(const byte *colors, uint start, uint num) {
	for (uint i = 0; i < num; i++, colors += 3)
		_cursorPalette[start + i] = (uint32)colors[0] << 16 | (uint32)colors[1] << 8 | colors[2];
	_cursorPaletteEnabled = true;
	_cursorChanged = true;
}

// ----------------------------------------------------------------- drawing

uint32 SkinkMaxGraphicsManager::toXRGB(const Graphics::PixelFormat &format, uint32 color) {
	byte r, g, b;
	format.colorToRGB(color, r, g, b);
	return (uint32)r << 16 | (uint32)g << 8 | b;
}

// The cursor's place in the framebuffer, empty if not shown
Common::Rect SkinkMaxGraphicsManager::cursorRect() const {
	if (!_cursorVisible || !_cursor.w || !_shown)
		return Common::Rect();
	const Graphics::Surface &s = *_shown;
	Common::Point p = getMousePosition();
	// Shown over the overlay but pointing at the game: the game's place
	// scaled to the overlay
	if (&s != &activeSurface()) {
		p.x = p.x * s.w / _mouseW;
		p.y = p.y * s.h / _mouseH;
	}
	const int x = (_mode.w - s.w) / 2 + p.x - _hotX;
	const int y = (_mode.h - s.h) / 2 + p.y - _hotY;
	Common::Rect r(x, y, x + _cursor.w, y + _cursor.h);
	return r.findIntersectingRect(Common::Rect(_mode.w, _mode.h));
}

// The part r of the framebuffer, from s placed at (ox, oy); black off it
void SkinkMaxGraphicsManager::drawSurface(uint32 *page, int pitch, const Common::Rect &r,
                                          const Graphics::Surface &s, int ox, int oy) {
	const Graphics::PixelFormat &f = s.format;
	const int x0 = MAX<int>(r.left, ox), x1 = MIN<int>(r.right, ox + s.w);

	for (int y = r.top; y < r.bottom; y++) {
		uint32 *dst = page + y * pitch;
		const int sy = y - oy;
		if (sy < 0 || sy >= s.h || x0 >= x1) {
			memset(dst + r.left, 0, (r.right - r.left) * 4);
			continue;
		}
		if (x0 > r.left)
			memset(dst + r.left, 0, (x0 - r.left) * 4);
		if (x1 < r.right)
			memset(dst + x1, 0, (r.right - x1) * 4);

		const byte *src = (const byte *)s.getBasePtr(x0 - ox, sy);
		uint32 *d = dst + x0;
		const int n = x1 - x0;
		if (f.bytesPerPixel == 1) {
			for (int i = 0; i < n; i++)
				d[i] = _palette[src[i]];
		} else if (f == kRGB565) {
			for (int i = 0; i < n; i++)
				d[i] = _rgb565Lo[src[2 * i]] | _rgb565Hi[src[2 * i + 1]];
		} else if (f == kRGB555) {
			for (int i = 0; i < n; i++)
				d[i] = _rgb555Lo[src[2 * i]] | _rgb555Hi[src[2 * i + 1]];
		} else if (is32(f)) {
			memcpy(d, src, n * 4);
		} else if (f == kRGBA8888) {
			for (int i = 0; i < n; i++)
				d[i] = ((const uint32 *)src)[i] >> 8;
		} else if (f.bytesPerPixel == 2) {
			for (int i = 0; i < n; i++)
				d[i] = toXRGB(f, ((const uint16 *)src)[i]);
		} else {
			for (int i = 0; i < n; i++)
				d[i] = toXRGB(f, ((const uint32 *)src)[i]);
		}
	}
}

// The cursor, the part of it in r
void SkinkMaxGraphicsManager::drawCursor(uint32 *page, int pitch, const Common::Rect &r) {
	Common::Rect c = cursorRect().findIntersectingRect(r);
	if (c.isEmpty())
		return;

	// The cursor's top left in the framebuffer
	const Graphics::Surface &s = *_shown;
	Common::Point p = getMousePosition();
	if (&s != &activeSurface()) {
		p.x = p.x * s.w / _mouseW;
		p.y = p.y * s.h / _mouseH;
	}
	const int cx = (_mode.w - s.w) / 2 + p.x - _hotX;
	const int cy = (_mode.h - s.h) / 2 + p.y - _hotY;

	const Graphics::PixelFormat &f = _cursor.format;
	const uint32 *pal = _cursorPaletteEnabled ? _cursorPalette : _palette;
	for (int y = c.top; y < c.bottom; y++) {
		const int sy = y - cy;
		const byte *src = (const byte *)_cursor.getBasePtr(0, sy);
		const byte *mask = _cursorMask ? _cursorMask + sy * _cursor.w : nullptr;
		uint32 *dst = page + y * pitch;
		for (int x = c.left; x < c.right; x++) {
			const int sx = x - cx;
			uint32 v;
			if (f.bytesPerPixel == 1)
				v = src[sx];
			else if (f.bytesPerPixel == 2)
				v = ((const uint16 *)src)[sx];
			else
				v = ((const uint32 *)src)[sx];
			if (mask ? mask[sx] != kCursorMaskOpaque : v == _keyColor)
				continue;
			dst[x] = f.bytesPerPixel == 1 ? pal[v] : toXRGB(f, v);
		}
	}
}

void SkinkMaxGraphicsManager::updateScreen() {
	const Graphics::Surface *s = _overlayVisible ? &_overlay : &_gameScreen;
	const Mode m = modeFor(s->w, s->h);

	if (m.w != _mode.w || m.h != _mode.h) {
		if (SM_FbSetMode(m.w, m.h, 32) != 0)
			error("Can't set the framebuffer to %dx%d", m.w, m.h);
		_mode = m;
		_fullFrames = 2;
	}
	if (s != _shown) {
		_shown = s;
		_fullFrames = 2;
	}

	// What changed in this frame, in the framebuffer's coordinates
	const int ox = (_mode.w - s->w) / 2 + (_overlayVisible ? 0 : _shakeX);
	const int oy = (_mode.h - s->h) / 2 + (_overlayVisible ? 0 : _shakeY);
	Common::Rect dirty;
	if (_redrawAll) {
		_fullFrames = 2;
	} else {
		Common::Rect d = _overlayVisible ? _overlayDirty : _gameDirty;
		if (!d.isEmpty()) {
			d.translate(ox, oy);
			dirty = d.findIntersectingRect(Common::Rect(_mode.w, _mode.h));
		}
	}
	_redrawAll = false;
	_gameDirty = Common::Rect();
	_overlayDirty = Common::Rect();

	const Common::Rect cursor = cursorRect();
	if (_cursorChanged || cursor != _lastCursor) {
		dirty = unite(dirty, cursor);
		dirty = unite(dirty, _lastCursor);
	}
	_cursorChanged = false;

	// The page drawn into last showed the frame before the last: it needs
	// this frame's changes and the last frame's
	Common::Rect r = unite(dirty, _lastDirty);
	_lastDirty = dirty;
	if (_fullFrames > 0) {
		_fullFrames--;
		r = Common::Rect(_mode.w, _mode.h);
		_lastDirty = r;
	}
	// _lastCursor is where the cursor was drawn in the last frame; with
	// the redraw above taking it out of both pages in turn
	_lastCursor = cursor;
	if (r.isEmpty())
		return;

	int pitch;
	uint32 *page = (uint32 *)SM_FbBackPage(&pitch);
	if (!page)
		return;
	pitch /= 4; // in pixels
	drawSurface(page, pitch, r, *s, ox, oy);
	drawCursor(page, pitch, r);
	SM_FbFlip();
}
