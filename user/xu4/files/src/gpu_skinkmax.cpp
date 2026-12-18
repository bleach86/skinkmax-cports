/*
  xu4 on Skink Max: gpu.h's renderer drawn by the CPU into the
  framebuffer (libskinkmax), in place of gpu_opengl.cpp. Skink Max has
  no GPU: the 320x200 screen image is shown as it is, one pixel for one,
  and the GUI's triangle lists (the game browser, a module's borders) are
  drawn as gpu_opengl.cpp's shaders draw them (msdf.glsl): solid colors
  and gui.png's images blended, text from cfont.png's signed distance
  field. A frame is drawn and shown only when it differs from the last
  one. The work buffers and quads are gpu_opengl.cpp's code.

  This file is part of XU4.

  XU4 is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 2 of the License, or
  (at your option) any later version.

  XU4 is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with XU4.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "support/image32.h"
#include "config.h"
#include "gpu.h"
#include "gpu_skinkmax.h"
#include "image.h"
#include "u4file.h"
#include "xu4.h"

#include <libskinkmax.h>

/*
 * \param regionSizes   Number of float values in each region.
 */
WorkBuffer* gpu_allocWorkBuffer(const int* regionSizes, int regionCount)
{
    WorkBuffer* work;
    size_t stSize = sizeof(WorkBuffer) +
                    sizeof(WorkRegion) * (regionCount - 2);
    size_t totalAttr;
    int i;

    assert(regionCount >= 2);
    for (totalAttr = 0, i = 0; i < regionCount; ++i)
        totalAttr += regionSizes[i];

    work = (WorkBuffer*) malloc(stSize + sizeof(float) * totalAttr);
    if (work) {
        WorkRegion* reg = work->region;

        work->attr = (float*) ((uint8_t*) work + stSize);
        work->dirty = 0;
        work->regionCount = regionCount;
        for (totalAttr = 0, i = 0; i < regionCount; ++i) {
            reg->start = totalAttr;
            reg->avail = regionSizes[i];
            totalAttr += regionSizes[i];
            reg->used = 0;
            ++reg;
        }
    }
    return work;
}

void gpu_freeWorkBuffer(WorkBuffer* work)
{
    free(work);
}

float* gpu_beginRegion(WorkBuffer* work, int regionN)
{
    WorkRegion* reg = work->region + regionN;
    reg->used = 0;
    return work->attr + reg->start;
}

void gpu_endRegion(WorkBuffer* work, int regionN, float* attr)
{
    WorkRegion* reg = work->region + regionN;
    reg->used = (attr - work->attr) - reg->start;
    if (reg->used)
        work->dirty |= 1 << regionN;
}

//----------------------------------------------------------------------------

/*
 * \param drawRect  Four values of (x, y, width, height).
 */
float* gpu_emitQuadPq(float* attr, const float* drawRect, const float* uvRect,
                      float texP, float texQ)
{
    float w = drawRect[2];
    float h = drawRect[3];
    int i;

#define EMIT_POS(x,y) \
    *attr++ = x; \
    *attr++ = y; \
    *attr++ = 0.0f

#define EMIT_UV(u,v) \
    *attr++ = u; \
    *attr++ = v; \
    *attr++ = texP; \
    *attr++ = texQ

    // First vertex, lower-left corner
    EMIT_POS(drawRect[0], drawRect[1]);
    EMIT_UV(uvRect[0], uvRect[3]);

    // Lower-right corner
    EMIT_POS(drawRect[0] + w, drawRect[1]);
    EMIT_UV(uvRect[2], uvRect[3]);

    // Top-right corner
    for (i = 0; i < 2; ++i) {
        EMIT_POS(drawRect[0] + w, drawRect[1] + h);
        EMIT_UV(uvRect[2], uvRect[1]);
    }

    // Top-left corner
    EMIT_POS(drawRect[0], drawRect[1] + h);
    EMIT_UV(uvRect[0], uvRect[1]);

    // Repeat first vertex
    EMIT_POS(drawRect[0], drawRect[1]);
    EMIT_UV(uvRect[0], uvRect[3]);

    return attr;
}

float* gpu_emitQuad(float* attr, const float* drawRect, const float* uvRect)
{
    return gpu_emitQuadPq(attr, drawRect, uvRect, 0.0f, 0.0f);
}


#define SG  ((SoftGpu*) res)
#define TEX_SCREEN  1
#define WIDGET_NONE -999.0f

static SoftGpu* softGpu;

extern Image* loadImage_png(U4FILE *file);

/*
 * Load a texture from the module files, as gpu_opengl.cpp's loadTexture.
 */
static int loadTexture(SoftTexture* tex, const char* file)
{
    const CDIEntry* ent = xu4.config->fileEntry(file);
    if (ent) {
        U4FILE* uf = u4fopen_stdio(xu4.config->modulePath(ent));
        if (uf) {
            u4fseek(uf, ent->offset, SEEK_SET);
            Image* img = loadImage_png(uf);
            u4fclose(uf);
            if (img) {
                size_t size = sizeof(uint32_t) * img->w * img->h;
                tex->pixels = (uint32_t*) malloc(size);
                if (tex->pixels) {
                    memcpy(tex->pixels, img->pixels, size);
                    tex->w = img->w;
                    tex->h = img->h;
                }
                delete img;
                return tex->pixels != NULL;
            }
        }
    }
    return 0;
}

const char* gpu_init(void* res, int w, int h, int scale, int filter)
{
    SoftGpu* sg = SG;
    (void) scale;
    (void) filter;

    memset(sg, 0, sizeof(SoftGpu));
    softGpu = sg;
    sg->width  = w;
    sg->height = h;
    image32_allocPixels(&sg->screen, w, h);
    memset(sg->screen.pixels, 0, sizeof(uint32_t) * w * h);
    sg->overlay = (uint32_t*) malloc(sizeof(uint32_t) * w * h);
    if (! sg->overlay)
        return "overlay";
    sg->screenDirty = 1;
    sg->widgetFx = WIDGET_NONE;

    if (! loadTexture(&sg->font, "cfont.png"))
        return "cfont.png";
    if (! loadTexture(&sg->gui, "gui.png"))
        return "gui.png";
    return NULL;
}

void gpu_free(void* res)
{
    SoftGpu* sg = SG;
    int i;

    image32_freePixels(&sg->screen);
    for (i = 0; i < SOFT_DLIST_COUNT; ++i)
        free(sg->dl[i].attr);
    free(sg->overlay);
    free(sg->font.pixels);
    free(sg->gui.pixels);
    memset(sg, 0, sizeof(SoftGpu));
    softGpu = NULL;
}

void gpu_viewport(int x, int y, int w, int h)
{
    (void) x;
    (void) y;
    (void) w;
    (void) h;
}

/*
 * Only the screen texture is made; the GUI's are loaded by gpu_init.
 */
uint32_t gpu_makeTexture(const Image32* img)
{
    (void) img;
    return 0;
}

void gpu_blitTexture(uint32_t tex, int x, int y, const Image32* img)
{
    SoftGpu* sg = softGpu;
    if (tex == TEX_SCREEN && sg) {
        image32_blit(&sg->screen, x, y, img, 0);
        sg->screenDirty = 1;
    }
}

void gpu_freeTexture(uint32_t tex)
{
    (void) tex;
}

uint32_t gpu_screenTexture(void* res)
{
    (void) res;
    return TEX_SCREEN;
}

/*
 * The screen is drawn by gpu_present, under the frame's draw lists.
 */
void gpu_drawTextureScaled(void* res, uint32_t tex)
{
    (void) res;
    (void) tex;
}

void gpu_clear(void* res, const float* color)
{
    (void) color;
    SG->screenDirty = 1;
}

void gpu_invertColors(void* res)
{
    (void) res;
}

void gpu_setScissor(int* box)
{
    SoftGpu* sg = softGpu;
    if (! sg)
        return;
    sg->scissor = box ? 1 : 0;
    if (box)
        memcpy(sg->box, box, sizeof(sg->box));
}

void gpu_setTilesTexture(void* res, uint32_t tex, uint32_t mat, float vDim)
{
    (void) res;
    (void) tex;
    (void) mat;
    (void) vDim;
}

//----------------------------------------------------------------------------
// Draw lists.

static SoftDrawList* drawList(SoftGpu* sg, int list, int floats)
{
    SoftDrawList* dl = sg->dl + list;
    if (floats < SOFT_DLIST_FLOATS)
        floats = SOFT_DLIST_FLOATS;
    if (dl->avail < floats) {
        float* attr = (float*) realloc(dl->attr, sizeof(float) * floats);
        if (! attr)
            return NULL;
        dl->attr  = attr;
        dl->avail = floats;
    }
    return dl;
}

/*
 * Copy the used regions of a work buffer to the list, as gpu_opengl.cpp
 * transfers them to its vertex buffer: at the same offsets.
 */
void gpu_updateWorkBuffer(void* res, int list, WorkBuffer* work)
{
    SoftGpu* sg = SG;
    SoftDrawList* dl;
    WorkRegion* reg;
    uint32_t mod;
    int end = 0;

    for (reg = work->region, mod = work->dirty; mod; ++reg, mod >>= 1) {
        if ((mod & 1) && (int) (reg->start + reg->used) > end)
            end = reg->start + reg->used;
    }
    dl = drawList(sg, list, end);
    if (dl) {
        for (reg = work->region, mod = work->dirty; mod; ++reg, mod >>= 1) {
            if (mod & 1)
                memcpy(dl->attr + reg->start, work->attr + reg->start,
                       sizeof(float) * reg->used);
        }
        ++dl->gen;
    }
    work->dirty = 0;
}

float* gpu_beginTris(void* res, int list)
{
    SoftDrawList* dl = drawList(SG, list, 0);
    return dl ? dl->attr : NULL;
}

void gpu_endTris(void* res, int list, float* attr)
{
    SoftDrawList* dl = SG->dl + list;
    dl->count = attr - dl->attr;
    ++dl->gen;
    assert(dl->count <= dl->avail);
}

void gpu_clearTris(void* res, int list)
{
    SoftDrawList* dl = SG->dl + list;
    dl->count = 0;
    ++dl->gen;
}

static void addCmd(SoftGpu* sg, int list, int start, int count)
{
    SoftCmd* cmd;

    if (count <= 0 || sg->cmdCount == SOFT_CMD_MAX)
        return;
    cmd = sg->cmd + sg->cmdCount++;
    memset(cmd, 0, sizeof(SoftCmd));
    cmd->list      = list;
    cmd->start     = start;
    cmd->count     = count;
    cmd->origin[0] = sg->origin[0];
    cmd->origin[1] = sg->origin[1];
    cmd->widgetFx  = sg->widgetFx;
    cmd->mode      = sg->mode;
    cmd->scissor   = sg->scissor;
    if (sg->scissor)
        memcpy(cmd->box, sg->box, sizeof(cmd->box));
}

void gpu_drawTris(void* res, int list)
{
    SoftGpu* sg = SG;
    addCmd(sg, list, 0, sg->dl[list].count);
}

void gpu_drawTrisRegion(void* res, int list, const WorkRegion* reg)
{
    addCmd(SG, list, reg->start, reg->used);
}

void gpu_enableGui(void* res, int wid, int mode)
{
    SoftGpu* sg = SG;
    sg->widgetFx = (wid < 0) ? WIDGET_NONE : -1.0f - wid;
    sg->mode = mode;
}

void gpu_drawGui(void* res, int list, int wid, int mode)
{
    gpu_enableGui(res, wid, mode);
    gpu_drawTris(res, list);
}

void gpu_guiClutUV(void* res, float* uv, float colorIndex)
{
    SoftGpu* sg = SG;
    uv[0] = uv[2] = (colorIndex + 0.5f) / (float) sg->gui.w;
    uv[1] = uv[3] = 0.5f / (float) sg->gui.h;
}

void gpu_guiSetOrigin(void* res, float x, float y)
{
    SoftGpu* sg = SG;
    sg->origin[0] = x;
    sg->origin[1] = y;
}

//----------------------------------------------------------------------------
// The rasteriser.

struct Rgba {
    float r, g, b, a;
};

static inline int wrapCoord(int i, int n)
{
    i %= n;
    return (i < 0) ? i + n : i;
}

static inline Rgba texel(const SoftTexture* tex, int x, int y)
{
    uint32_t p = tex->pixels[y * tex->w + x];
    Rgba c;
    c.r = (float) (p & 0xff);
    c.g = (float) ((p >> 8) & 0xff);
    c.b = (float) ((p >> 16) & 0xff);
    c.a = (float) (p >> 24);
    return c;
}

/*
 * GL_LINEAR sampling with GL_REPEAT, as the GL textures are defined.
 * Channels are 0 to 255.
 */
static Rgba sampleLinear(const SoftTexture* tex, float s, float t)
{
    float fx = s * tex->w - 0.5f;
    float fy = t * tex->h - 0.5f;
    float x0f = floorf(fx);
    float y0f = floorf(fy);
    float ax = fx - x0f;
    float ay = fy - y0f;
    int x0 = wrapCoord((int) x0f, tex->w);
    int y0 = wrapCoord((int) y0f, tex->h);
    int x1 = (x0 + 1 == tex->w) ? 0 : x0 + 1;
    int y1 = (y0 + 1 == tex->h) ? 0 : y0 + 1;
    Rgba c00 = texel(tex, x0, y0);
    Rgba c10 = texel(tex, x1, y0);
    Rgba c01 = texel(tex, x0, y1);
    Rgba c11 = texel(tex, x1, y1);
    Rgba c;

#define LERP2(ch) \
    c.ch = (c00.ch + (c10.ch - c00.ch) * ax) * (1.0f - ay) + \
           (c01.ch + (c11.ch - c01.ch) * ax) * ay
    LERP2(r);
    LERP2(g);
    LERP2(b);
    LERP2(a);
#undef LERP2
    return c;
}

/*
 * Blend a color into an overlay pixel, as glBlendFunc(GL_SRC_ALPHA,
 * GL_ONE_MINUS_SRC_ALPHA) blends it into the pixel under it. The blends
 * of a frame's draws make each pixel C + K * screen: the overlay keeps C
 * in its RGB bytes and K in its top byte, so the screen under it can
 * change without the draws being made again. Channels and alpha are 0 to
 * 255.
 */
static inline void blendPixel(uint32_t* dst, float r, float g, float b,
                              float a)
{
    uint32_t d = *dst;
    if (a <= 0.0f)
        return;
    if (a >= 255.0f) {
        *dst = ((uint32_t) (r + 0.5f) << 16) | ((uint32_t) (g + 0.5f) << 8) |
               (uint32_t) (b + 0.5f);
        return;
    }
    float k = a * (1.0f / 255.0f);
    float dr = (float) ((d >> 16) & 0xff);
    float dg = (float) ((d >> 8) & 0xff);
    float db = (float) (d & 0xff);
    float dk = (float) (d >> 24);
    dr += (r - dr) * k;
    dg += (g - dg) * k;
    db += (b - db) * k;
    dk -= dk * k;
    *dst = ((uint32_t) (dk + 0.5f) << 24) |
           ((uint32_t) (dr + 0.5f) << 16) | ((uint32_t) (dg + 0.5f) << 8) |
           (uint32_t) (db + 0.5f);
}

static inline float median3(float r, float g, float b)
{
    return fmaxf(fminf(r, g), fminf(fmaxf(r, g), b));
}

/*
 * Draw a quad of gpu_emitQuadPq's or txf_genText's six vertices: two
 * triangles making an axis-aligned rectangle, vertex 0 and vertex 2 its
 * opposite corners, s following x and t following y.
 */
static void drawQuad(SoftGpu* sg, const SoftCmd* cmd, const float* v,
                     uint32_t* frame, int clip[4])
{
    const float* v2 = v + 2 * 7;
    float x0 = v[0] + cmd->origin[0];
    float y0 = v[1] + cmd->origin[1];
    float x2 = v2[0] + cmd->origin[0];
    float y2 = v2[1] + cmd->origin[1];
    float s0 = v[3], t0 = v[4];
    float s2 = v2[3], t2 = v2[4];
    float p = v[5];
    float q = v[6];
    float xmin = fminf(x0, x2), xmax = fmaxf(x0, x2);
    float ymin = fminf(y0, y2), ymax = fmaxf(y0, y2);
    int px0, px1, py0, py1, x, y;
    float ds, dt;

    if (xmax <= xmin || ymax <= ymin)
        return;

    // Pixels whose centers are inside, in GL's window coordinates (y up).
    px0 = (int) ceilf(xmin - 0.5f);
    px1 = (int) ceilf(xmax - 0.5f);
    py0 = (int) ceilf(ymin - 0.5f);
    py1 = (int) ceilf(ymax - 0.5f);
    if (px0 < clip[0]) px0 = clip[0];
    if (py0 < clip[1]) py0 = clip[1];
    if (px1 > clip[2]) px1 = clip[2];
    if (py1 > clip[3]) py1 = clip[3];
    if (px0 >= px1 || py0 >= py1)
        return;

    ds = (s2 - s0) / (x2 - x0);
    dt = (t2 - t0) / (y2 - y0);

    if (p < 0.001f) {
        // Solid color, or an image of gui.png's.
        int pressed = (p == cmd->widgetFx && cmd->mode > 0);
        int flat = (s0 == s2 && t0 == t2);
        Rgba c;
        if (flat)
            c = sampleLinear(&sg->gui, s0, t0);
        for (y = py0; y < py1; ++y) {
            uint32_t* row = frame + (sg->height - 1 - y) * sg->width;
            float t = t0 + ((float) y + 0.5f - y0) * dt;
            for (x = px0; x < px1; ++x) {
                if (! flat)
                    c = sampleLinear(&sg->gui, s0 + ((float) x + 0.5f - x0) * ds,
                                     t);
                if (pressed)
                    blendPixel(row + x, c.r * 0.8f, c.g * 0.8f, c.b * 0.8f,
                               c.a);
                else
                    blendPixel(row + x, c.r, c.g, c.b, c.a);
            }
        }
    } else {
        // A glyph: p is its screen pixel range, q its color index.
        Rgba fg;
        if (q > 0.0f)
            fg = texel(&sg->gui, (int) q, 0);
        else
            fg.r = fg.g = fg.b = fg.a = 255.0f;
        for (y = py0; y < py1; ++y) {
            uint32_t* row = frame + (sg->height - 1 - y) * sg->width;
            float t = t0 + ((float) y + 0.5f - y0) * dt;
            for (x = px0; x < px1; ++x) {
                Rgba msd = sampleLinear(&sg->font,
                                    s0 + ((float) x + 0.5f - x0) * ds, t);
                float sd = median3(msd.r, msd.g, msd.b) * (1.0f / 255.0f);
                float opacity = p * (sd - 0.5f) + 0.5f;
                if (opacity <= 0.0f)
                    continue;
                if (opacity > 1.0f)
                    opacity = 1.0f;
                blendPixel(row + x, fg.r, fg.g, fg.b, opacity * 255.0f);
            }
        }
    }
}

static void drawCmd(SoftGpu* sg, const SoftCmd* cmd, uint32_t* frame)
{
    const SoftDrawList* dl = sg->dl + cmd->list;
    const float* v;
    const float* end;
    int clip[4];

    clip[0] = 0;
    clip[1] = 0;
    clip[2] = sg->width;
    clip[3] = sg->height;
    if (cmd->scissor) {
        if (cmd->box[0] > clip[0]) clip[0] = cmd->box[0];
        if (cmd->box[1] > clip[1]) clip[1] = cmd->box[1];
        if (cmd->box[0] + cmd->box[2] < clip[2])
            clip[2] = cmd->box[0] + cmd->box[2];
        if (cmd->box[1] + cmd->box[3] < clip[3])
            clip[3] = cmd->box[1] + cmd->box[3];
    }
    if (! dl->attr || cmd->start + cmd->count > dl->avail)
        return;
    v = dl->attr + cmd->start;
    end = v + cmd->count;
    for (; v + 6 * 7 <= end; v += 6 * 7)
        drawQuad(sg, cmd, v, frame, clip);
}

/*
 * A signature of the frame's draws: the same draws of the same lists
 * draw the same pixels.
 */
static uint32_t frameSignature(const SoftGpu* sg)
{
    uint32_t h = 2166136261u;
    const uint8_t* it;
    const uint8_t* end;
    int i;

#define HASH(ptr, len) \
    for (it = (const uint8_t*) (ptr), end = it + (len); it != end; ++it) \
        h = (h ^ *it) * 16777619u

    HASH(&sg->cmdCount, sizeof(int));
    for (i = 0; i < sg->cmdCount; ++i) {
        const SoftCmd* cmd = sg->cmd + i;
        HASH(cmd, sizeof(SoftCmd));
        HASH(&sg->dl[cmd->list].gen, sizeof(uint32_t));
    }
#undef HASH
    return h;
}

/*
 * Show the frame: the screen with the frame's draws over it, drawn into
 * the page not shown, if anything differs from the frame last shown. The
 * draws are made into the overlay only when they differ from the last.
 */
void gpu_present(void* res)
{
    SoftGpu* sg = SG;
    uint32_t sig = frameSignature(sg);
    uint32_t* frame;
    const uint32_t* src;
    const uint32_t* ov;
    int pitch, x, y, i;
    int newDraws = (sig != sg->shownSig);

    if (! sg->screenDirty && ! newDraws) {
        sg->cmdCount = 0;
        return;
    }
    frame = (uint32_t*) SM_FbBackPage(&pitch);
    pitch /= 4;     // in pixels
    if (! frame) {
        sg->cmdCount = 0;
        return;
    }

    if (newDraws) {
        size_t n = (size_t) sg->width * sg->height;
        uint32_t* it = sg->overlay;
        for (size_t j = 0; j < n; ++j)
            it[j] = 0xff000000;     // C 0, K 1: the screen as it is.
        for (i = 0; i < sg->cmdCount; ++i)
            drawCmd(sg, sg->cmd + i, sg->overlay);
        sg->overlayUsed = (sg->cmdCount > 0);
    }

    // The screen image is RGBA in memory (R the low byte of a 32-bit
    // word); the framebuffer's XRGB8888 has R in bits 23-16.
    src = sg->screen.pixels;
    ov = sg->overlay;
    for (y = 0; y < sg->height; ++y) {
        uint32_t* row = frame + (size_t) y * pitch;
        if (! sg->overlayUsed) {
            for (x = 0; x < sg->width; ++x) {
                uint32_t p = src[x];
                row[x] = ((p & 0xff) << 16) | (p & 0xff00) |
                         ((p >> 16) & 0xff);
            }
        } else {
            for (x = 0; x < sg->width; ++x) {
                uint32_t o = ov[x];
                uint32_t k = o >> 24;
                if (k == 0) {
                    row[x] = o;
                    continue;
                }
                uint32_t p = src[x];
                uint32_t r = (p & 0xff) * k / 255 + ((o >> 16) & 0xff);
                uint32_t g = ((p >> 8) & 0xff) * k / 255 + ((o >> 8) & 0xff);
                uint32_t b = ((p >> 16) & 0xff) * k / 255 + (o & 0xff);
                if (r > 255) r = 255;
                if (g > 255) g = 255;
                if (b > 255) b = 255;
                row[x] = (r << 16) | (g << 8) | b;
            }
            ov += sg->width;
        }
        src += sg->width;
    }

    SM_FbFlip();
    sg->screenDirty = 0;
    sg->shownSig = sig;
    sg->cmdCount = 0;
}
