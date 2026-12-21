/*
 * The card games' sounds (sdl/sound.h) on Skink Max, in place of an SDL
 * audio stream: the WAVs in sound.zip, on libskinkmax's mixer.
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

#include "../sdl/sound.h"

#include <cstdint>
#include <cstring>

#include <libskinkmax.h>

#include "../sdl/zipfile.h"

namespace sound {

static const char *const FILES[SND_COUNT] = {"flip.wav", "place.wav", "deal.wav",
                                             "refill.wav", "win.wav", "firework.wav"};
// Half the sounds' own 48000 Hz: they're brought down as they're loaded
static const int RATE = 24000;
static const int SOUNDS_AT_ONCE = 6;
static const int VOLUME = 192;   // three quarters, as upstream: several can play at once

// Each side's, the same one twice for a mono sound; two voices each
static SM_Sound *samples[SND_COUNT][2];
static unsigned started[SOUNDS_AT_ONCE], order;
static bool on = true, ready = false;

static unsigned le(const uint8_t *p, int n) {
  unsigned v = 0;
  while (n-- > 0) v = v << 8 | p[n];
  return v;
}

// 16-bit PCM, mono or stereo
static bool loadWav(const std::vector<uint8_t> &b, SM_Sound *out[2]) {
  if (b.size() < 12 || memcmp(&b[0], "RIFF", 4) || memcmp(&b[8], "WAVE", 4)) return false;
  int channels = 0, rate = 0;
  for (size_t at = 12; at + 8 <= b.size();) {
    const uint8_t *chunk = &b[at];
    size_t size = le(chunk + 4, 4);
    at += 8;
    if (size > b.size() - at) size = b.size() - at;
    if (!memcmp(chunk, "fmt ", 4) && size >= 16) {
      if (le(chunk + 8, 2) != 1 || le(chunk + 22, 2) != 16) return false;
      channels = (int)le(chunk + 10, 2);
      rate = (int)le(chunk + 12, 4);
    } else if (!memcmp(chunk, "data", 4)) {
      if ((channels != 1 && channels != 2) || rate <= 0) return false;
      int step = rate > RATE * 3 / 2 ? 2 : 1;   // pairs of samples averaged
      size_t frames = size / 2 / channels / step;
      for (int c = 0; c < channels; ++c) {
        std::vector<int16_t> pcm(frames);
        for (size_t i = 0; i < frames; ++i) {
          int sum = 0;
          for (int k = 0; k < step; ++k)
            sum += (int16_t)le(&b[at + ((i * step + k) * channels + c) * 2], 2);
          pcm[i] = (int16_t)(sum / step);
        }
        out[c] = SM_SoundNew(pcm.data(), (int)frames, 16, rate / step);
      }
      if (channels == 1) out[1] = out[0];
      return out[0] && out[1];
    }
    at += size + (size & 1);
  }
  return false;
}

bool init(const std::string &zipPath, const std::string &) {
  if (ready) return true;
  ZipFile zip;
  if (zipPath.empty() || !zip.open(zipPath)) return false;
  int loaded = 0;
  for (int i = 0; i < SND_COUNT; ++i) {
    std::vector<uint8_t> bytes;
    if (zip.read(FILES[i], bytes) && loadWav(bytes, samples[i])) ++loaded;
  }
  ready = loaded && SM_MixOpen(RATE, SOUNDS_AT_ONCE * 2) == 0;
  return ready;
}

void shutdown() {
  if (ready) SM_MixClose();
  ready = false;
}

bool available() { return ready; }
void setEnabled(bool e) { on = e; }
bool enabled() { return on; }

void play(SoundId id) {
  if (!ready || !on || id < 0 || id >= SND_COUNT || !samples[id][0] || !samples[id][1]) return;
  int v = 0;
  for (int i = 0; i < SOUNDS_AT_ONCE; ++i) {
    if (!SM_MixPlaying(i * 2) && !SM_MixPlaying(i * 2 + 1)) { v = i; break; }
    if (started[i] < started[v]) v = i;   // all busy: the oldest makes way
  }
  started[v] = ++order;
  SM_MixPlay(v * 2, samples[id][0], 0x10000, VOLUME, 0);
  SM_MixPlay(v * 2 + 1, samples[id][1], 0x10000, 0, VOLUME);
}

}  // namespace sound
