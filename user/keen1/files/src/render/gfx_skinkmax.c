// gfx_skinkmax.c: Skink Max's display, in place of gfx.c's SDL window.
//
// The emulated EGA's memory is shown as it is: gfx.c's indexed host
// format (8 bits a pixel, the EGA's 16 colours as themselves) is the
// framebuffer's 8-bit mode (libskinkmax), the 16 colours its
// palette's first. Graphics mode is the framebuffer's 320x200 mode, at
// the core's 70 Hz, VGA's rate for it; text mode its 640x400 (640x350
// with an EGA emulated), the VGA's characters, 9 pixels wide, drawn in
// 8, their ninth columns left out. No overscan border, and no launcher.

#include <string.h>

#include "SDL.h"

#include "core/globals.h"
#include <libskinkmax.h>

// gfx.c's drawing for the indexed host format, and its client state
void CVort_engine_updateEgaGfxNonPalRect_doNothing(uint32_t offset, uint16_t width, uint16_t height);
void CVort_engine_updateEgaNonBlinkingTxtNonPalRect_indexed8bpp(uint16_t x, uint16_t y, uint16_t width, uint16_t height);
void CVort_engine_updateEgaBlinkingTxtNonPalChar_indexed8bpp(uint16_t x, uint16_t y, bool isShown);
void CVort_engine_doDrawEgaTxtCursor_indexed8bpp(void);
void CVort_engine_gui_drawFontChar_indexed8bpp(int x, int y, int w, int h, const uint8_t *fontCharPtr, int colorNum, int ratio);
void CVort_engine_gui_drawRoundedRectBorder_indexed8bpp(int x, int y, int w, int h, int borderColorNum, int innerColorNum, int ratio);
void privSetVideoModeLow(int16_t vidMode);
void privUpdateClientWindowDims(void);
void privResetBorderColor(void);
void privResetPalette(void);

#define SKINKMAX_FB_TEXT_WIDTH 640

// The EGA's colours, as themselves
static uint8_t skinkmax_colorTable[16];
// The mode set, 0 by 0 before the first
static int skinkmax_fbWidth, skinkmax_fbHeight;
// A text screen with its characters made 8 pixels wide (64-bit words,
// so its rows are aligned for libskinkmax)
static uint64_t skinkmax_textFrame[SKINKMAX_FB_TEXT_WIDTH * ENGINE_VGA_TXT_PIXEL_HEIGHT / 8];

bool CVort_engine_prepareScreen() {
	for (int i = 0; i < 16; i++) {
		skinkmax_colorTable[i] = i;
	}
	engine_screen.host.bytesPerPixel = 1;
	engine_screen.host.isIndexedColorFormatted = true;
	engine_screen.host.bilinearInterpolation = false;
	engine_screen.host.colorTable = skinkmax_colorTable;
	engine_screen.host.mappedEgaColorTable = skinkmax_colorTable;
	engine_screen.host.egaMemoryPtr = engine_screen.client.byteEgaMemory;

	CVort_engine_updateEgaGfxNonPalRect_ptr = &CVort_engine_updateEgaGfxNonPalRect_doNothing;
	CVort_engine_updateEgaNonBlinkingTxtNonPalRect_ptr = &CVort_engine_updateEgaNonBlinkingTxtNonPalRect_indexed8bpp;
	CVort_engine_updateEgaBlinkingTxtNonPalChar_ptr = &CVort_engine_updateEgaBlinkingTxtNonPalChar_indexed8bpp;
	CVort_engine_doDrawEgaTxtCursor_ptr = &CVort_engine_doDrawEgaTxtCursor_indexed8bpp;
	CVort_engine_updateBorderedZoomedRectBuffer_ptr = 0;
	CVort_engine_updateBorderedZoomedRectBufferBorder_ptr = 0;
	CVort_engine_gui_drawFontChar_ptr = &CVort_engine_gui_drawFontChar_indexed8bpp;
	CVort_engine_gui_drawRoundedRectBorder_ptr = &CVort_engine_gui_drawRoundedRectBorder_indexed8bpp;

	engine_currPage = pel_panning = 0;
	engine_currPageStart = engine_dstPage = engine_egaStart = 0;
	return true;
}

// The framebuffer's mode for the client's
static bool skinkmax_setFbMode(void) {
	int width = engine_screen.dims.clientRect.w, height = engine_screen.dims.clientRect.h;

	if (width > SKINKMAX_FB_TEXT_WIDTH) {
		width = SKINKMAX_FB_TEXT_WIDTH;
	}
	if ((width != skinkmax_fbWidth) || (height != skinkmax_fbHeight)) {
		if (SM_FbSetMode(width, height, 8) != 0) {
			return false;
		}
		skinkmax_fbWidth = width;
		skinkmax_fbHeight = height;
	}
	privResetBorderColor();
	privResetPalette();
	return true;
}

bool CVort_engine_resetWindow(void) {
	return skinkmax_setFbMode();
}

bool CVort_engine_setVideoMode(int16_t vidMode) {
	if (vidMode == CVORT_VIDEO_MODE_LAUNCHER) {
		return false;
	}
	privSetVideoModeLow(vidMode);
	privUpdateClientWindowDims();
	if (!skinkmax_setFbMode()) {
		return false;
	}
	// The mouse is the game's, as in a full screen with the cursor locked
	CVort_engine_toggleCursorLock(true);
	return true;
}

void CVort_engine_skinkmaxPresent(void) {
	const uint8_t *pixels = engine_screen.client.byteEgaMemory + engine_screen.client.currEgaStartAddr + engine_screen.client.currPanning;

	if (engine_screen.dims.clientRect.w > SKINKMAX_FB_TEXT_WIDTH) {
		// 9-pixel characters: their first 8 pixels
		const int charWidth = engine_screen.dims.clientRect.w / ENGINE_EGAVGA_TXT_COLS_NUM;
		uint8_t *to = (uint8_t *)skinkmax_textFrame;
		for (int y = 0; y < skinkmax_fbHeight; y++) {
			const uint8_t *from = pixels + y * engine_screen.dims.clientScanLineLength;
			for (int col = 0; col < ENGINE_EGAVGA_TXT_COLS_NUM; col++, to += 8, from += charWidth) {
				memcpy(to, from, 8);
			}
		}
		SM_FbPresent((const uint8_t *)skinkmax_textFrame, SKINKMAX_FB_TEXT_WIDTH);
	} else {
		SM_FbPresent(pixels, engine_screen.dims.clientScanLineLength);
	}
}

// The palette, as the EGA's colours, into the framebuffer's
void privResetPalette(void) {
	uint8_t rgb[16 * 3];
	for (int i = 0; i < 16; i++) {
		uint32_t color = engine_egaRGBColorTable[engine_screen.client.currParsedPalette[i]];
		rgb[3 * i] = color >> 16;
		rgb[3 * i + 1] = (color >> 8) & 0xFF;
		rgb[3 * i + 2] = color & 0xFF;
	}
	SM_FbSetColors(0, 16, rgb);
	engine_isFrameReadyToDisplay = true;
}

// No overscan border
void privResetBorderColor(void) {
}

// No window
void CVort_engine_reactToWindowResize(int width, int height) {
	(void)width;
	(void)height;
}

void CVort_engine_handleWindowSideChange(void) {
}
