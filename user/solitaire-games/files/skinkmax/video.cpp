/*
 * The card games' screen (sdl/video.h) on Skink Max, in place of SDL's
 * window: the framebuffer's 640x480 mode, 32 bits a pixel, two pages
 * (libskinkmax). The table goes into the page not shown where it changed
 * since that page was drawn; the moving cards and the pointer are drawn on
 * the page itself, and it's shown from the next vblank.
 *
 * Copyright (C) 2026 Skink Max
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "../sdl/video.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include <libskinkmax.h>

namespace video {

static const int WIDTH = 640, HEIGHT = 480;

static bool opened, sizeTold;
// Each page's parts that aren't the table as it is now: what changed on it
// since the page was drawn, and the sprites drawn there
static std::vector<Rect> stale[2];
static int back;
static Surface screen;   // the page not shown

bool open(const char *, const std::string &) {
  if (SM_FbSetMode(WIDTH, HEIGHT, 32) != 0) {
    SDL_SetError("no 640x480 framebuffer mode");
    return false;
  }
  int pitch;
  SM_FbBackPage(&pitch);
  if (pitch != WIDTH * 4) {
    SDL_SetError("the framebuffer's lines are %d bytes apart", pitch);
    return false;
  }
  SM_SDLMouseArea(WIDTH, HEIGHT, 1);
  opened = true;
  return true;
}

// The console and its mode come back in SDL_Quit
void close() { opened = false; }

SDL_Window *window() { return nullptr; }
int width() { return opened ? WIDTH : 0; }
int height() { return opened ? HEIGHT : 0; }

bool sizeChanged() {
  bool first = opened && !sizeTold;
  sizeTold = opened;
  return first;
}

// hole taken out of each rectangle: up to four are left of one
static void cut(std::vector<Rect> &v, const Rect &hole) {
  size_t n = v.size(), kept = 0;
  for (size_t i = 0; i < n; ++i) {
    const Rect r = v[i], h = r.intersect(hole);
    if (h.empty()) { v[kept++] = r; continue; }
    const Rect parts[4] = {Rect(r.x, r.y, r.w, h.y - r.y),
                           Rect(r.x, h.y + h.h, r.w, r.y + r.h - h.y - h.h),
                           Rect(r.x, h.y, h.x - r.x, h.h),
                           Rect(h.x + h.w, h.y, r.x + r.w - h.x - h.w, h.h)};
    for (const Rect &p : parts)
      if (!p.empty()) v.push_back(p);
  }
  v.erase(v.begin() + kept, v.begin() + n);
}

// What rects cover, in rectangles that don't overlap: exactly, or, of many
// small ones, in 16-pixel squares
static std::vector<Rect> covered(const std::vector<Rect> &rects) {
  const Rect bounds(0, 0, WIDTH, HEIGHT);
  std::vector<Rect> out;
  if (rects.size() <= 48) {
    for (const Rect &r : rects) {
      std::vector<Rect> parts(1, r.intersect(bounds));
      if (parts[0].empty()) continue;
      for (const Rect &o : out) cut(parts, o);
      out.insert(out.end(), parts.begin(), parts.end());
    }
    return out;
  }
  static bool used[HEIGHT / 16][WIDTH / 16 + 1];   // the last column stays empty
  memset(used, 0, sizeof used);
  for (Rect r : rects) {
    r = r.intersect(bounds);
    if (r.empty()) continue;
    for (int y = r.y / 16; y <= (r.y + r.h - 1) / 16; ++y)
      for (int x = r.x / 16; x <= (r.x + r.w - 1) / 16; ++x) used[y][x] = true;
  }
  for (int y = 0; y < HEIGHT / 16; ++y)
    for (int x = 0, from = -1; x <= WIDTH / 16; ++x) {
      if (used[y][x] && from < 0) from = x;
      if (!used[y][x] && from >= 0) {
        out.push_back(Rect(from * 16, y * 16, (x - from) * 16, 16));
        from = -1;
      }
    }
  return out;
}

Surface &page(const Surface &table, const std::vector<Rect> &changed,
              const std::vector<Rect> &sprites, const std::vector<Rect> &solid) {
  int pitch;
  screen.w = WIDTH;
  screen.h = HEIGHT;
  screen.mem = (uint32_t *)SM_FbBackPage(&pitch);
  screen.resetClip();
  std::vector<Rect> &old = stale[back];
  old.insert(old.end(), changed.begin(), changed.end());
  old.insert(old.end(), sprites.begin(), sprites.end());
  std::vector<Rect> need = covered(old);
  for (const Rect &r : solid) cut(need, r);
  for (const Rect &r : need)
    for (int y = r.y; y < r.y + r.h; ++y)
      memcpy(screen.row(y) + r.x, table.row(y) + r.x, (size_t)r.w * 4);
  old = sprites;
  std::vector<Rect> &other = stale[!back];
  other.insert(other.end(), changed.begin(), changed.end());
  return screen;
}

void show() {
  SM_FbFlipSync();
  back = !back;
}

void present(const Surface &fb, const std::vector<Rect> &rects) {
  if (!opened || rects.empty()) return;
  page(fb, rects, {}, {});
  show();
}

std::vector<Mode> modes() { return {{WIDTH, HEIGHT, 32, "640x480"}}; }
int currentMode() { return 0; }
bool setMode(int index) { return index == 0; }
std::string modeId() { return "640x480x32"; }

bool canFullscreen() { return false; }
void toggleFullscreen() {}
bool drawsOwnCursor() { return true; }

}  // namespace video

// ---------------------------------------------------------------- SDL's
bool SDL_SetWindowTitle(SDL_Window *, const char *) { return true; }

SDL_Surface *SDL_CreateSurfaceFrom(int width, int height, SDL_PixelFormat, void *pixels, int pitch) {
  return new SDL_Surface{width, height, pitch, pixels};
}

void SDL_DestroySurface(SDL_Surface *surface) { delete surface; }

bool SDL_SaveBMP(SDL_Surface *s, const char *file) {
  FILE *f = fopen(file, "wb");
  if (!f) return SDL_SetError("%s: can't be written", file);
  size_t row = ((size_t)s->w * 3 + 3) & ~(size_t)3;
  std::vector<uint8_t> line(row);
  uint8_t head[54] = {'B', 'M'};
  auto put = [&](int at, uint32_t v) {
    for (int i = 0; i < 4; ++i) head[at + i] = (uint8_t)(v >> (8 * i));
  };
  put(2, (uint32_t)(sizeof head + row * s->h));
  put(10, sizeof head);
  put(14, 40);
  put(18, (uint32_t)s->w);
  put(22, (uint32_t)s->h);
  put(26, 1 | 24 << 16);   // planes, bits a pixel
  put(34, (uint32_t)(row * s->h));
  bool ok = fwrite(head, sizeof head, 1, f) == 1;
  for (int y = s->h - 1; ok && y >= 0; --y) {
    const uint32_t *p = (const uint32_t *)((const uint8_t *)s->pixels + (size_t)y * s->pitch);
    for (int x = 0; x < s->w; ++x) {
      line[x * 3] = (uint8_t)p[x];
      line[x * 3 + 1] = (uint8_t)(p[x] >> 8);
      line[x * 3 + 2] = (uint8_t)(p[x] >> 16);
    }
    ok = fwrite(line.data(), row, 1, f) == 1;
  }
  if (fclose(f) != 0) ok = false;
  return ok ? true : SDL_SetError("%s: can't be written", file);
}
