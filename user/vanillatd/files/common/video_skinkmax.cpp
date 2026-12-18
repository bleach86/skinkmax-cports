//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection

/*
** Skink Max's video, in place of SDL2's (video_sdl2.cpp, which this
** follows): the game's 640x400 screen in the framebuffer's 8-bit mode, its
** palette the hardware's, two pages high (libskinkmax). Each frame the
** game's visible surface is copied into the page not shown, the mouse
** pointer drawn over it, as SDL2's emulated cursor is, and that page
** shown; only when the surface was drawn on (or is locked, to be drawn
** on), or the pointer moved or changed, since the last, as a copy takes
** the CPU some 4 ms. The mouse
** is relative, as SDL2's raw input: its movement moves the pointer.
*/

#include "gbuffer.h"
#include "palette.h"
#include "video.h"
#include "wwkeyboard.h"
#include "wwmouse.h"
#include "settings.h"
#include <libskinkmax.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern WWKeyboardClass* Keyboard;

static struct
{
    int GameW;
    int GameH;
    bool Clip;
    void* Raw;
    int W;
    int H;
    int HotX;
    int HotY;
    float X;
    float Y;
} hwcursor;

/*
** What the last frame shown had, so that one with nothing new isn't drawn
*/
static struct
{
    bool Dirty;
    bool Visible;
    int X;
    int Y;
} shown;

/*
** A palette the game set, held until the next frame is shown, as SDL2's
** is: the pixels it was set for go out with it, not ones drawn for the
** last (the movie's last frame under the title screen's palette, while
** the game loads).
*/
static struct
{
    bool Pending;
    uint8_t Colors[256 * 3];
} palette;

class SurfaceMonitorClassSkinkMax : public SurfaceMonitorClass
{
public:
    SurfaceMonitorClassSkinkMax()
    {
    }

    virtual void Restore_Surfaces()
    {
    }

    virtual void Set_Surface_Focus(bool in_focus)
    {
    }

    virtual void Release()
    {
    }
};

SurfaceMonitorClassSkinkMax AllSurfacesSkinkMax; // List of all direct draw surfaces
SurfaceMonitorClass& AllSurfaces = AllSurfacesSkinkMax; // List of all direct draw surfaces

bool Set_Video_Mode(int w, int h, int bits_per_pixel)
{
    if (bits_per_pixel != 8 || SM_FbSetMode(w, h, 8) != 0) {
        return false;
    }

    /*
    ** The mouse; without one, the keyboard and pads still work.
    */
    SM_MouseOpen();

    hwcursor.GameW = w;
    hwcursor.GameH = h;
    hwcursor.X = w / 2;
    hwcursor.Y = h / 2;
    shown.Dirty = true;

    Keyboard->Open_Controller();

    return true;
}

bool Is_Video_Fullscreen()
{
    return true;
}

void Toggle_Video_Fullscreen()
{
}

void Get_Video_Scale(float& x, float& y)
{
    x = 1.0f;
    y = 1.0f;
}

void Set_Video_Cursor_Clip(bool clipped)
{
    hwcursor.Clip = clipped;
}

void Move_Video_Mouse(float xrel, float yrel)
{
    hwcursor.X += xrel * (Settings.Mouse.Sensitivity / 100.0f);
    hwcursor.Y += yrel * (Settings.Mouse.Sensitivity / 100.0f);

    if (hwcursor.X >= hwcursor.GameW) {
        hwcursor.X = hwcursor.GameW - 1;
    } else if (hwcursor.X < 0) {
        hwcursor.X = 0;
    }

    if (hwcursor.Y >= hwcursor.GameH) {
        hwcursor.Y = hwcursor.GameH - 1;
    } else if (hwcursor.Y < 0) {
        hwcursor.Y = 0;
    }
}

void Get_Video_Mouse(int& x, int& y)
{
    x = hwcursor.X;
    y = hwcursor.Y;
}

void Reset_Video_Mode(void)
{
    Keyboard->Close_Controller();
    SM_ConsoleRestore();
}

void Set_Video_Cursor(void* cursor, int w, int h, int hotx, int hoty)
{
    hwcursor.Raw = cursor;
    hwcursor.W = w;
    hwcursor.H = h;
    hwcursor.HotX = hotx;
    hwcursor.HotY = hoty;
    shown.Dirty = true;
}

unsigned int Get_Free_Video_Memory(void)
{
    return 1000000000;
}

unsigned Get_Video_Hardware_Capabilities(void)
{
    return VIDEO_BLITTER;
}

void Wait_Vert_Blank(void)
{
}

void Set_DD_Palette(void* rpalette)
{
    unsigned char* rcolors = (unsigned char*)rpalette;

    for (int i = 0; i < 256 * 3; i++) {
        palette.Colors[i] = rcolors[i] << 2;
    }

    palette.Pending = true;
}

void Wait_Blit(void)
{
}

SurfaceMonitorClass::SurfaceMonitorClass()
{
    SurfacesRestored = false;
}

/*
** VideoSurfaceSkinkMax
*/
class VideoSurfaceSkinkMax;
static VideoSurfaceSkinkMax* frontSurface = nullptr;

class VideoSurfaceSkinkMax : public VideoSurface
{
public:
    VideoSurfaceSkinkMax(int w, int h, GBC_Enum flags)
        : flags(flags)
        , width(w)
        , height(h)
    {
        /*
        ** Rows a multiple of 8 bytes, as libskinkmax copies 64-bit words; a word
        ** to spare at the end, as it reads one past an unaligned row.
        */
        pitch = (w + 7) & ~7;
        pixels = (uint8_t*)aligned_alloc(8, (size_t)pitch * h + 8);
        memset(pixels, 0, (size_t)pitch * h + 8);

        if (flags & GBC_VISIBLE) {
            frontSurface = this;
            shown.Dirty = true;
        }
    }

    virtual ~VideoSurfaceSkinkMax()
    {
        if (frontSurface == this) {
            frontSurface = nullptr;
        }

        free(pixels);
    }

    virtual void* GetData() const
    {
        return pixels;
    }

    virtual int GetPitch() const
    {
        return pitch;
    }

    virtual bool IsAllocated() const
    {
        return false;
    }

    virtual void AddAttachedSurface(VideoSurface* surface)
    {
    }

    virtual bool IsReadyToBlit()
    {
        return true;
    }

    virtual bool LockWait()
    {
        locked = true;
        Touched();
        return true;
    }

    virtual bool Unlock()
    {
        locked = false;
        Touched();
        return true;
    }

    /*
    ** As SDL_BlitSurface: the source rectangle clipped to its surface, then
    ** the destination, at the destination's corner, to its own; no mask
    ** (SDL2's surfaces have no colour key either). A surface's rows may
    ** overlap themselves (memmove), and the rectangles each other.
    */
    virtual void Blt(const Rect& destRect, VideoSurface* src, const Rect& srcRect, bool mask)
    {
        VideoSurfaceSkinkMax* from = (VideoSurfaceSkinkMax*)src;
        int sx = srcRect.X, sy = srcRect.Y, w = srcRect.Width, h = srcRect.Height;
        int dx = destRect.X, dy = destRect.Y;

        if (sx < 0) {
            w += sx;
            dx -= sx;
            sx = 0;
        }
        if (sy < 0) {
            h += sy;
            dy -= sy;
            sy = 0;
        }
        if (sx + w > from->width) {
            w = from->width - sx;
        }
        if (sy + h > from->height) {
            h = from->height - sy;
        }
        if (dx < 0) {
            w += dx;
            sx -= dx;
            dx = 0;
        }
        if (dy < 0) {
            h += dy;
            sy -= dy;
            dy = 0;
        }
        if (dx + w > width) {
            w = width - dx;
        }
        if (dy + h > height) {
            h = height - dy;
        }
        if (w <= 0 || h <= 0) {
            return;
        }

        Touched();

        /*
        ** Onto itself, lower down (the map scrolling up), the rows bottom
        ** first, or each would be copied over before it was read; as SDL's
        ** copy blitter does.
        */
        if (from == this && dy > sy) {
            for (int y = h - 1; y >= 0; y--) {
                memmove(pixels + (size_t)(dy + y) * pitch + dx, pixels + (size_t)(sy + y) * pitch + sx, w);
            }
            return;
        }

        for (int y = 0; y < h; y++) {
            memmove(pixels + (size_t)(dy + y) * pitch + dx, from->pixels + (size_t)(sy + y) * from->pitch + sx, w);
        }
    }

    /*
    ** As video_sdl2.cpp's: the rectangle's width and height one more than
    ** given, clipped to the surface.
    */
    virtual void FillRect(const Rect& rect, unsigned char color)
    {
        int x0 = rect.X < 0 ? 0 : rect.X;
        int y0 = rect.Y < 0 ? 0 : rect.Y;
        int x1 = rect.X + rect.Width + 1;
        int y1 = rect.Y + rect.Height + 1;

        if (x1 > width) {
            x1 = width;
        }
        if (y1 > height) {
            y1 = height;
        }
        if (x1 <= x0 || y1 <= y0) {
            return;
        }

        Touched();
        for (int y = y0; y < y1; y++) {
            memset(pixels + (size_t)y * pitch + x0, color, x1 - x0);
        }
    }

    void RenderSurface()
    {
        int x, y;
        bool visible = !Get_Mouse_State() && hwcursor.Raw != nullptr;

        Get_Video_Mouse(x, y);

        /*
        ** A surface still locked may have been drawn on since.
        */
        if (!shown.Dirty && !locked && !palette.Pending && visible == shown.Visible && (!visible || (x == shown.X && y == shown.Y))) {
            return;
        }

        SM_FbCopy(pixels, pitch);

        /*
        ** The pointer, colour 0 its transparent one, as SDL2's emulated
        ** cursor has it.
        */
        if (visible) {
            int fb_pitch;
            uint8_t* page = (uint8_t*)SM_FbBackPage(&fb_pitch);
            const uint8_t* cursor = (const uint8_t*)hwcursor.Raw;
            int cx = x - hwcursor.HotX;
            int cy = y - hwcursor.HotY;

            for (int row = 0; page && row < hwcursor.H; row++) {
                int py = cy + row;

                if (py < 0 || py >= height) {
                    continue;
                }

                for (int col = 0; col < hwcursor.W; col++) {
                    int px = cx + col;
                    uint8_t c = cursor[row * hwcursor.W + col];

                    if (c != 0 && px >= 0 && px < width) {
                        page[(size_t)py * fb_pitch + px] = c;
                    }
                }
            }
        }

        SM_FbFlip();

        if (palette.Pending) {
            SM_FbSetColors(0, 256, palette.Colors);
            palette.Pending = false;
        }

        shown.Dirty = false;
        shown.Visible = visible;
        shown.X = x;
        shown.Y = y;
    }

private:
    void Touched()
    {
        if (frontSurface == this) {
            shown.Dirty = true;
        }
    }

    uint8_t* pixels;
    int pitch;
    bool locked = false;
    GBC_Enum flags;
    int width;
    int height;
};

void Video_Render_Frame()
{
    if (frontSurface) {
        frontSurface->RenderSurface();
    }
}

/*
** Video
*/

Video::Video()
{
}

Video::~Video()
{
}

Video& Video::Shared()
{
    static Video video;
    return video;
}

VideoSurface* Video::CreateSurface(int w, int h, GBC_Enum flags)
{
    return new VideoSurfaceSkinkMax(w, h, flags);
}
