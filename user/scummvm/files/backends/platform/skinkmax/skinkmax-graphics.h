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

#ifndef BACKENDS_PLATFORM_SKINKMAX_GRAPHICS_H
#define BACKENDS_PLATFORM_SKINKMAX_GRAPHICS_H

#include "backends/graphics/graphics.h"
#include "common/rect.h"
#include "graphics/surface.h"

/*
 * The screen, drawn by the CPU into Skink Max's framebuffer. Whatever is
 * shown, the game's screen or the overlay (the launcher, the menus), is
 * shown at its own size, unscaled, in the framebuffer mode that fits it:
 * up to 320x240 in a 320-wide mode the hardware doubles, up to 640x480 in
 * a 640-wide one, centred. Each frame only what changed is drawn: the
 * framebuffer has two pages, each frame drawn into the one not shown,
 * so the parts changed in this frame and the one before.
 *
 * The overlay is 640x400, or 640x480 under a game taller than 400. The
 * mouse is kept in the coordinates of what it points at: the overlay's
 * when the GUI is up, else the game's.
 */
class SkinkMaxGraphicsManager : public GraphicsManager {
public:
	SkinkMaxGraphicsManager();
	~SkinkMaxGraphicsManager() override;

	bool hasFeature(OSystem::Feature f) const override;
	void setFeatureState(OSystem::Feature f, bool enable) override;
	bool getFeatureState(OSystem::Feature f) const override;

#ifdef USE_RGB_COLOR
	Graphics::PixelFormat getScreenFormat() const override { return _gameScreen.format; }
	Common::List<Graphics::PixelFormat> getSupportedFormats() const override;
#endif
	void initSize(uint width, uint height, const Graphics::PixelFormat *format = nullptr) override;
	int getScreenChangeID() const override { return _screenChangeID; }

	void beginGFXTransaction() override;
	OSystem::TransactionError endGFXTransaction() override;

	int16 getHeight() const override { return _gameScreen.h; }
	int16 getWidth() const override { return _gameScreen.w; }
	void setPalette(const byte *colors, uint start, uint num) override;
	void grabPalette(byte *colors, uint start, uint num) const override;
	void copyRectToScreen(const void *buf, int pitch, int x, int y, int w, int h) override;
	Graphics::Surface *lockScreen() override;
	void unlockScreen() override;
	void fillScreen(uint32 col) override;
	void fillScreen(const Common::Rect &r, uint32 col) override;
	void updateScreen() override;
	void setShakePos(int shakeXOffset, int shakeYOffset) override;
	void setFocusRectangle(const Common::Rect &rect) override {}
	void clearFocusRectangle() override {}

	void showOverlay(bool inGUI) override;
	void hideOverlay() override;
	bool isOverlayVisible() const override { return _overlayVisible; }
	Graphics::PixelFormat getOverlayFormat() const override { return _overlay.format; }
	void clearOverlay() override;
	void grabOverlay(Graphics::Surface &surface) const override;
	void copyRectToOverlay(const void *buf, int pitch, int x, int y, int w, int h) override;
	int16 getOverlayHeight() const override { return _overlay.h; }
	int16 getOverlayWidth() const override { return _overlay.w; }

	bool showMouse(bool visible) override;
	void warpMouse(int x, int y) override;
	void setMouseCursor(const void *buf, uint w, uint h, int hotspotX, int hotspotY, uint32 keycolor,
	                    const Graphics::PixelFormat *format, const byte *mask, frac_t scaleX, frac_t scaleY) override;
	void setCursorPalette(const byte *colors, uint start, uint num) override;

	// For the system's events: the mouse moved by the mouse's own counts,
	// and where it is now, in the coordinates of what it points at
	void moveMouse(int dx, int dy);
	Common::Point getMousePosition() const;

private:
	struct Mode {
		int w, h;
	};

	// The surface it points at, and its size
	const Graphics::Surface &activeSurface() const;
	void setMouseArea(int w, int h);
	void resizeOverlay();

	static Mode modeFor(int w, int h);
	static uint32 toXRGB(const Graphics::PixelFormat &format, uint32 color);
	void buildTables();
	void dirtyGame(const Common::Rect &r);
	void dirtyOverlay(const Common::Rect &r);
	Common::Rect cursorRect() const;
	void drawSurface(uint32 *page, int pitch, const Common::Rect &r, const Graphics::Surface &s, int ox, int oy);
	void drawCursor(uint32 *page, int pitch, const Common::Rect &r);

	Graphics::Surface _gameScreen;
	Graphics::Surface _overlay;
	uint32 _palette[256];
	byte _paletteRGB[256 * 3];
	uint32 _cursorPalette[256];
	bool _cursorPaletteEnabled;

	// RGB565 and RGB555 to XRGB8888, the low byte's part and the high's
	uint32 _rgb565Lo[256], _rgb565Hi[256];
	uint32 _rgb555Lo[256], _rgb555Hi[256];

	bool _inTransaction;
	uint _newWidth, _newHeight;
	Graphics::PixelFormat _newFormat;
	int _screenChangeID;

	bool _overlayVisible;
	bool _overlayInGUI;
	int _shakeX, _shakeY;

	// Changed since the last frame, in the surface's coordinates
	Common::Rect _gameDirty, _overlayDirty;
	bool _redrawAll;

	// The framebuffer: its mode, what it last showed, the parts redrawn
	// in the last frame and the cursor's place in it
	Mode _mode;
	const Graphics::Surface *_shown;
	Common::Rect _lastDirty;
	Common::Rect _lastCursor;
	int _fullFrames;

	// The cursor
	Graphics::Surface _cursor;
	byte *_cursorMask;
	int _hotX, _hotY;
	uint32 _keyColor;
	bool _cursorVisible;
	bool _cursorChanged;

	// The mouse: 1/256ths of a pixel, in an area mouseW x mouseH
	int _mouseX, _mouseY;
	int _mouseW, _mouseH;
};

#endif
