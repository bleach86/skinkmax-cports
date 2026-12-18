/*
 *  Abuse on Skink Max: the picture, in place of src/sdlport/video.cpp's
 *  SDL window. The game draws its 8-bit 320x200 screen into an image, as
 *  before, and sends its changed parts here (put_part_image); each frame
 *  (update_window_done) is shown in the framebuffer's 8-bit 320x200 mode
 *  (libskinkmax), and the palette is the hardware's.
 *
 *  Copyright (c) 2001 Anthony Kruize <trandor@labyrinth.net.au>
 *  Copyright (c) 2005-2011 Sam Hocevar <sam@hocevar.net>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 */

#if defined HAVE_CONFIG_H
#   include "config.h"
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libskinkmax.h>

#include "common.h"

#include "filter.h"
#include "video.h"
#include "image.h"
#include "setup.h"
#include "errorui.h"

image *main_screen = NULL;
int xres, yres;

extern palette *lastl;
extern flags_struct flags;

static void count_init(void);
static void count_frame(void);

/* The screen as the game last sent it, 8 bits a pixel */
static uint8_t *frame;

static void video_exit(void)
{
    SM_ConsoleRestore();
}

//
// set_mode()
// The framebuffer's 320x200: the screen the game was made for, the only one
//
void set_mode(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (xres != 320 || yres != 200)
    {
        printf("Video : Skink Max runs Abuse at 320x200 only\n");
        xres = 320;
        yres = 200;
    }

    if (SM_FbSetMode(xres, yres, 8) < 0)
    {
        show_startup_error("no 320x200 8-bit mode\n");
        video_exit();
        exit(1);
    }
    atexit(video_exit);

    // Create the screen image
    main_screen = new image(ivec2(xres, yres), NULL, 2);
    main_screen->clear();

    frame = (uint8_t *)calloc(1, (size_t)xres * yres);
    if (frame == NULL)
    {
        show_startup_error("Video : out of memory for the screen\n");
        exit(1);
    }
    count_init();

    printf("Video : %dx%d 8bpp (framebuffer)\n", xres, yres);

    update_dirty(main_screen);
}

void video_change_settings(void)
{
}

//
// close_graphics()
// Shutdown the video mode
//
void close_graphics()
{
    if(lastl)
        delete lastl;
    lastl = NULL;
    free(frame);
    frame = NULL;
    delete main_screen;
    video_exit();
}

// put_part_image()
// Draw only dirty parts of the image
//
void put_part_image(image *im, int x, int y, int x1, int y1, int x2, int y2)
{
    int xe, ye, w, h, ii, srcx, srcy;
    uint8_t *dpixel;

    if(y > yres || x > xres || frame == NULL)
        return;

    CHECK(x1 >= 0 && x2 >= x1 && y1 >= 0 && y2 >= y1);

    // Adjust if we are trying to draw off the screen
    if(x < 0)
    {
        x1 += -x;
        x = 0;
    }
    srcx = x1;
    if(x + (x2 - x1) >= xres)
        xe = xres - x + x1 - 1;
    else
        xe = x2;

    if(y < 0)
    {
        y1 += -y;
        y = 0;
    }
    srcy = y1;
    if(y + (y2 - y1) >= yres)
        ye = yres - y + y1 - 1;
    else
        ye = y2;

    if(srcx >= xe || srcy >= ye)
        return;

    w = xe - srcx;
    h = ye - srcy;
    dpixel = frame + y * xres + x;
    for(ii = 0; ii < h; ii++)
    {
        memcpy(dpixel, im->scan_line(srcy) + srcx, w);
        dpixel += xres;
        srcy++;
    }
}

//
// load()
// Set the palette: the hardware's, at once, as the VGA DAC took it
//
void palette::load()
{
    if(lastl)
        delete lastl;
    lastl = copy();

    // Force to only 256 colours.
    // Shouldn't be needed, but best to be safe.
    if(ncolors > 256)
        ncolors = 256;

    uint8_t rgb[256 * 3];
    for(int ii = 0; ii < ncolors; ii++)
    {
        rgb[ii * 3] = red(ii);
        rgb[ii * 3 + 1] = green(ii);
        rgb[ii * 3 + 2] = blue(ii);
    }
    SM_FbSetColors(0, ncolors, rgb);

    // Now redraw the surface
    update_window_done();
}

//
// load_nice()
//
void palette::load_nice()
{
    load();
}

// ---- support functions ----

// The frame shown
void update_window_done()
{
    if (frame == NULL)
        return;
    count_frame();
    SM_FbPresent(frame, xres);
}

// With ABUSE_FPS=n, the frame rate every n seconds. A benchmark: with
// ABUSE_BENCH=from,to, the frames shown between those seconds after the
// start, and the game quits after them
static uint64_t fps_every, fps_start;
static long fps_frames;
static uint64_t bench_start, bench_from, bench_to;
static long bench_frames;

static void count_init(void)
{
    const char *env;
    int from, to;

    env = getenv("ABUSE_FPS");
    if (env && atoi(env) > 0)
        fps_every = (uint64_t)atoi(env) * 1000000u;
    env = getenv("ABUSE_BENCH");
    if (env && sscanf(env, "%d,%d", &from, &to) == 2 && from >= 0 && to > from)
    {
        bench_start = SM_Micros();
        bench_from = (uint64_t)from * 1000000u;
        bench_to = (uint64_t)to * 1000000u;
    }
}

static void count_frame(void)
{
    uint64_t t;

    if (bench_to)
    {
        t = SM_Micros() - bench_start;
        if (t >= bench_from && t < bench_to)
            bench_frames++;
        if (t >= bench_to)
        {
            fprintf(stderr, "abuse: bench: %ld frames from %.0f to %.0f s, %.2f fps\n",
                    bench_frames, bench_from / 1e6, bench_to / 1e6,
                    bench_frames * 1e6 / (bench_to - bench_from));
            exit(0);
        }
    }
    if (!fps_every)
        return;
    t = SM_Micros();
    if (!fps_start)
        fps_start = t;
    fps_frames++;
    if (t - fps_start >= fps_every)
    {
        fprintf(stderr, "abuse: %ld frames in %.2f s, %.2f fps\n", fps_frames,
                (t - fps_start) / 1e6, fps_frames * 1e6 / (t - fps_start));
        fps_start = t;
        fps_frames = 0;
    }
}
