/*
  xu4 on Skink Max: the CPU renderer's state. See gpu_skinkmax.cpp.
*/

#ifndef GPU_SKINKMAX_H
#define GPU_SKINKMAX_H

#include <stdint.h>
#include "support/image32.h"

#define SOFT_DLIST_COUNT    4
#define SOFT_DLIST_FLOATS   (7 * 6 * 2048)
#define SOFT_CMD_MAX        32

struct SoftDrawList {
    float*   attr;
    int      count;     // Number of floats.
    int      avail;
    uint32_t gen;       // Changed whenever attr's contents change.
};

// A texture the GUI draws from, RGBA as the module's PNG has it.
struct SoftTexture {
    uint32_t* pixels;
    int       w, h;
};

// One draw of a list's triangles, kept until the frame is shown.
struct SoftCmd {
    int      list;
    int      start, count;  // In floats.
    float    origin[2];
    float    widgetFx;      // The pressed widget's shader id, -999 if none.
    int      mode;
    int      scissor;
    int      box[4];
};

struct SoftGpu {
    Image32   screen;       // The screen texture, RGBA.
    int       width, height;
    int       screenDirty;
    SoftDrawList dl[SOFT_DLIST_COUNT];
    SoftTexture font;       // cfont.png, the MSDF glyphs.
    SoftTexture gui;        // gui.png: the color table row, widget images.
    uint32_t* overlay;      // The draws, as blendPixel keeps them.
    int       overlayUsed;
    // The state the next draw takes.
    float     origin[2];
    float     widgetFx;
    int       mode;
    int       scissor;
    int       box[4];
    // This frame's draws, and the signature of the frame last shown.
    SoftCmd   cmd[SOFT_CMD_MAX];
    int       cmdCount;
    uint32_t  shownSig;
};

void gpu_present(void* res);

#endif
