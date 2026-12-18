/*
 * Second Reality++ on Skink Max: the picture, in place of
 * Graphics/Graphics.cpp's window and OpenGL. The parts draw into
 * Shim::vram, 8-bit pixels with a VGA palette, as they did on DOS, so the
 * framebuffer runs in its 8-bit indexed mode with the palette in
 * hardware, and each frame is only copied:
 *
 *   320x200 : the framebuffer's 320-wide mode, each pixel and line shown
 *             twice by the hardware
 *   320x400 : the 320-wide mode, each pixel shown twice, each line once
 *   640x350 : 640x350, as it is
 *
 * all three in the screen's 400-line frame at 70 Hz, as on VGA.
 *
 * Three pages: one on the screen, one waiting for the vblank to be
 * flipped to, one taking the next frame. A thread of its own does each
 * flip (FB_ACTIVATE_VBL returns once it has happened) and loads that
 * frame's palette just after, so a frame and its colours change together,
 * while the demo goes on with the next frame; the demo waits only when it
 * is a whole frame ahead of the screen. Esc quits, as upstream's.
 *
 * This file is in the public domain, as Second Reality++ is.
 */

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <thread>

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

#include "Graphics/Graphics.h"

#include <libskinkmax.h>


namespace
{
    int g_fd = -1;
    fb_var_screeninfo g_orig, g_var;
    bool g_modeSet;
    unsigned char * g_mem;
    size_t g_memLen;
    unsigned g_line;
    int g_fbW, g_fbH;
    size_t g_base; // where the pages start

    int g_demoW = SCREEN_WIDTH, g_demoH = SCREEN_HEIGHT;
    // The framebuffer mode the demo's mode needs, set at its first frame
    int g_wantW, g_wantH;
    bool g_wantsToQuit;

    unsigned int g_shownPalette[PaletteColorCount];
    bool g_paletteShown;

    // The flips: g_shown is the page on the screen, g_pending the one the
    // flip thread has been given, -1 once it is on the screen, with the
    // palette it is to show
    constexpr int Pages = 3;
    std::mutex g_flipLock;
    std::condition_variable g_flipDone, g_flipAsked;
    std::thread g_flipThread;
    bool g_flipStop;
    int g_shown, g_pending = -1;
    unsigned int g_pendingPalette[PaletteColorCount];
    fb_var_screeninfo g_pendingVar;

    void loadPalette(const unsigned int * palette);
    void copyFrame(unsigned char * page);

    void flipThread()
    {
        std::unique_lock<std::mutex> lock(g_flipLock);
        for (;;)
        {
            g_flipAsked.wait(lock, [] { return g_pending >= 0 || g_flipStop; });
            if (g_pending < 0)
            {
                return;
            }
            fb_var_screeninfo var = g_pendingVar;
            unsigned int palette[PaletteColorCount];
            memcpy(palette, g_pendingPalette, sizeof(palette));
            lock.unlock();

            ioctl(g_fd, FBIOPAN_DISPLAY, &var);
            loadPalette(palette);

            lock.lock();
            g_shown = g_pending;
            g_pending = -1;
            g_flipDone.notify_all();
        }
    }

    // Back once the flip thread has nothing left to do
    void flipsDone()
    {
        std::unique_lock<std::mutex> lock(g_flipLock);
        g_flipDone.wait(lock, [] { return g_pending < 0; });
    }

    void flipStop()
    {
        if (!g_flipThread.joinable())
        {
            return;
        }
        {
            std::lock_guard<std::mutex> lock(g_flipLock);
            g_flipStop = true;
        }
        g_flipAsked.notify_all();
        g_flipThread.join();
    }

    void fbClose()
    {
        flipsDone();
        flipStop();
        if (g_mem)
        {
            munmap(g_mem, g_memLen);
            g_mem = nullptr;
        }
        if (g_modeSet)
        {
            ioctl(g_fd, FBIOPUT_VSCREENINFO, &g_orig);
            g_modeSet = false;
        }
        if (g_fd >= 0)
        {
            close(g_fd);
            g_fd = -1;
        }
    }

    // The framebuffer in the demo's mode, showing the frame in Shim::vram.
    // The driver changes MODE, BASE, PITCH and LINES together at a vblank,
    // so the frame is drawn first, into pages placed clear of the page on
    // the screen, and the switch lands on it whole: no black page between
    // parts, none half drawn. Its palette is loaded just after, as each
    // flip's is
    bool fbMode(int w, int h)
    {
        fb_fix_screeninfo fix;

        flipsDone();
        if (!g_mem)
        {
            if (ioctl(g_fd, FBIOGET_FSCREENINFO, &fix) < 0)
            {
                fprintf(stderr, "secondreality: FBIOGET_FSCREENINFO: %s\n", strerror(errno));
                return false;
            }
            // two sets of the largest mode's pages (640x350), one each
            // side of a switch
            g_memLen = std::min<size_t>(fix.smem_len, 2 * 640 * 350 * Pages);
            void * mem = mmap(nullptr, g_memLen, PROT_READ | PROT_WRITE, MAP_SHARED, g_fd, 0);
            if (mem == MAP_FAILED)
            {
                fprintf(stderr, "secondreality: mmap /dev/fb0: %s\n", strerror(errno));
                return false;
            }
            g_mem = static_cast<unsigned char *>(mem);
        }

        // 8 bits: a line is xres bytes
        const size_t line = static_cast<size_t>(w);
        const size_t pages = line * static_cast<size_t>(h) * Pages;
        size_t base = 0;
        if (g_modeSet)
        {
            const size_t shown = g_base + static_cast<size_t>(g_shown) * g_fbH * g_line;
            if (shown < pages)
            {
                base = (shown + static_cast<size_t>(g_fbH) * g_line + line - 1) / line * line;
            }
        }
        if (base + pages > g_memLen)
        {
            fprintf(stderr, "secondreality: the framebuffer is too small for %dx%d\n", w, h);
            return false;
        }
        g_line = static_cast<unsigned>(line);
        g_fbW = w;
        g_fbH = h;
        g_base = base;
        copyFrame(g_mem + base);

        g_var = g_orig;
        g_var.xres = g_var.xres_virtual = static_cast<unsigned>(w);
        g_var.yres = static_cast<unsigned>(h);
        g_var.yres_virtual = static_cast<unsigned>(base / line) + static_cast<unsigned>(h) * Pages;
        g_var.xoffset = 0;
        g_var.yoffset = static_cast<unsigned>(base / line);
        g_var.bits_per_pixel = 8;
        g_var.grayscale = 0;
        g_var.activate = FB_ACTIVATE_NOW;
        if (ioctl(g_fd, FBIOPUT_VSCREENINFO, &g_var) < 0)
        {
            fprintf(stderr, "secondreality: can't set %dx%d, 8 bits: %s\n", w, h, strerror(errno));
            return false;
        }
        g_modeSet = true;
        if (ioctl(g_fd, FBIOGET_VSCREENINFO, &g_var) < 0 || ioctl(g_fd, FBIOGET_FSCREENINFO, &fix) < 0)
        {
            fprintf(stderr, "secondreality: can't read the framebuffer's mode: %s\n", strerror(errno));
            return false;
        }
        if (g_var.xres != static_cast<unsigned>(w) || g_var.yres != static_cast<unsigned>(h) || g_var.bits_per_pixel != 8 ||
            fix.line_length != line)
        {
            fprintf(stderr, "secondreality: the framebuffer gave %ux%u, %u bits, %u a line, not %dx%d, 8 bits\n", g_var.xres,
                    g_var.yres, g_var.bits_per_pixel, fix.line_length, w, h);
            return false;
        }
        __u32 crtc = 0;
        ioctl(g_fd, FBIO_WAITFORVSYNC, &crtc);
        g_paletteShown = false;
        loadPalette(Shim::palette);
        g_shown = 0;
        if (!g_flipThread.joinable())
        {
            // with every signal blocked, so none lands on it: a signal
            // in the pan restarts it, setting the page again, and signals
            // coming faster than the vblanks (a profiler's) stop the flips
            sigset_t all, old;
            sigfillset(&all);
            pthread_sigmask(SIG_SETMASK, &all, &old);
            g_flipThread = std::thread(flipThread);
            pthread_sigmask(SIG_SETMASK, &old, nullptr);
        }
        return true;
    }

    void exitVideo()
    {
        fbClose();
        SM_ConsoleRestore();
    }

    void key(int code, int pressed)
    {
        if (code == KEY_ESC && !pressed)
        {
            g_wantsToQuit = true;
        }
    }

    // The palette, if it changed, as 16-bit fbdev colours
    void loadPalette(const unsigned int * palette)
    {
        if (g_paletteShown && memcmp(g_shownPalette, palette, sizeof(g_shownPalette)) == 0)
        {
            return;
        }
        memcpy(g_shownPalette, palette, sizeof(g_shownPalette));
        unsigned short r[PaletteColorCount], g[PaletteColorCount], b[PaletteColorCount];
        for (int i = 0; i < PaletteColorCount; i++)
        {
            unsigned int c = g_shownPalette[i];
            r[i] = static_cast<unsigned short>(((c >> 16) & 0xFF) * 0x101);
            g[i] = static_cast<unsigned short>(((c >> 8) & 0xFF) * 0x101);
            b[i] = static_cast<unsigned short>((c & 0xFF) * 0x101);
        }
        fb_cmap cmap = {};
        cmap.start = 0;
        cmap.len = PaletteColorCount;
        cmap.red = r;
        cmap.green = g;
        cmap.blue = b;
        ioctl(g_fd, FBIOPUTCMAP, &cmap);
        g_paletteShown = true;
    }

    // The frame into the page not showing, a 64-bit store at a time: the
    // framebuffer is uncached, so wide stores are what's quick. The frame
    // is read 8 bytes at a time when it starts 8-byte aligned (vram is,
    // and startpixel mostly is): of a pointer it can't see is aligned,
    // the compiler reads a word a byte at a time, 8 loads and 14 shifts
    // and ORs, as RISC-V traps misaligned loads
    void copyFrame(unsigned char * page)
    {
        const unsigned char * src = Shim::vram + Shim::startpixel;
        const bool aligned = (reinterpret_cast<uintptr_t>(src) & 7) == 0;

        for (int y = 0; y < g_demoH; y++, src += g_demoW)
        {
            unsigned char * row = page + static_cast<size_t>(y) * g_line;
            if (!aligned)
            {
                memcpy(row, src, g_demoW); // libc's, at any alignment
                continue;
            }
            volatile uint64_t * to = reinterpret_cast<volatile uint64_t *>(row);
            const uint64_t * from = static_cast<const uint64_t *>(__builtin_assume_aligned(src, 8));
            for (int x = 0; x < g_demoW; x += 8)
            {
                *to++ = *from++;
            }
        }
    }
}

bool Graphics::Init(WindowType)
{
    if (SM_ConsoleOpen() < 0)
    {
        return false;
    }
    g_fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (g_fd < 0)
    {
        fprintf(stderr, "secondreality: /dev/fb0: %s\n", strerror(errno));
        return false;
    }
    if (ioctl(g_fd, FBIOGET_VSCREENINFO, &g_orig) < 0)
    {
        fprintf(stderr, "secondreality: FBIOGET_VSCREENINFO: %s\n", strerror(errno));
        return false;
    }
    atexit(exitVideo);
    return true;
}

void Graphics::Update()
{
    SM_PollKeyboard(key);
    if (g_wantW == 0)
    {
        return;
    }
    if (!g_mem || g_wantW != g_fbW || g_wantH != g_fbH)
    {
        if (!fbMode(g_wantW, g_wantH))
        {
            exit(1);
        }
        return;
    }

    // The page neither on the screen nor waiting to be
    int page;
    {
        std::lock_guard<std::mutex> lock(g_flipLock);
        for (page = 0; page == g_shown || page == g_pending; page++)
        {
        }
    }
    copyFrame(g_mem + g_base + static_cast<size_t>(page) * g_fbH * g_line);

    // A flip still waiting for the vblank means the demo is a frame ahead
    std::unique_lock<std::mutex> lock(g_flipLock);
    g_flipDone.wait(lock, [] { return g_pending < 0; });

    g_pendingVar = g_var;
    g_pendingVar.yoffset = static_cast<unsigned>(g_base / g_line) + static_cast<unsigned>(page * g_fbH);
    g_pendingVar.activate = FB_ACTIVATE_VBL;
    memcpy(g_pendingPalette, Shim::palette, sizeof(g_pendingPalette));
    g_pending = page;
    lock.unlock();
    g_flipAsked.notify_one();
}

void Graphics::Close()
{
    exitVideo();
}

bool Graphics::WantsToQuit()
{
    return g_wantsToQuit;
}

void Graphics::ChangeMode(int x, int y, float)
{
    g_demoW = x;
    g_demoH = y;

    Common::reset();

    // Set at the part's first frame, not here: parts wait for the music
    // before drawing (U2A, OUTTA), and the last part's frame stays on the
    // screen meanwhile, as it does in upstream's window
    g_wantW = x;
    g_wantH = y;
}

void Graphics::HandleMessages() {}

void Graphics::PrepareTextureForGPU() {}
