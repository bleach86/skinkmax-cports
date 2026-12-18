/*
 * NXEngine-evo on Skink Max: Organya's music on the Gravis Ultrasound.
 * The song is stepped a beat at a time on a thread of its own, its events
 * read as Organya.cpp's Song::Synth reads them, with its tables, lengths
 * and levels; but where Synth makes each beat's samples, here each
 * instrument is a voice on the card. Instruments 0-7 play their wave,
 * 256 samples looped, at Synth's rate through it; 8-13 their drum once
 * (14 and 15's drums are never made). A note ends when its length is up,
 * mid-beat if need be, as Synth's cur_length has it. The card mixes the
 * voices at 44100 Hz, interpolating between samples, as Synth does with
 * the music interpolation setting at "linear".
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
 */

#include "organya_gus.h"

#include <gusvoice.h>

#include "src/settings.h"
#include "src/sound/Organya.h"

#include <algorithm>
#include <chrono>
#include <climits>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace OrgGus
{
namespace
{
using NXE::Sound::Instrument;
using NXE::Sound::Song;
using Clock = std::chrono::steady_clock;

// Organya.cpp's tables
const int frequency_table[12] = {262, 277, 294, 311, 330, 349, 370, 392, 415, 440, 466, 494};
const int octave_table[8] = {32, 64, 64, 128, 128, 128, 128, 128};
const int wave_length_table[8] = {256, 256, 128, 128, 64, 32, 16, 8};
const int panning_table[13] = {0, 43, 86, 129, 172, 215, 256, 297, 340, 383, 426, 469, 512};

// A voice an instrument, the drums 8-13 after the waves' 0-7
constexpr int Played = 14;
constexpr int Waves = 8;

// Each wave's 256 samples, then its first again: the card interpolates
// past the loop's end toward the sample after it
constexpr uint32_t WaveSamples = 256;
constexpr uint32_t WaveStride = WaveSamples + 1;

// The GF1's pan law (rtl/gus/gf1.v in the core): pan register P takes 16 *
// pan_cut[P] off the left side's 12-bit volume and 16 * pan_cut[15 - P]
// off the right's; -1 silences the side
const int pan_cut[16] = {0, 2, 4, 6, 8, 9, 12, 14, 16, 21, 25, 30, 38, 46, 64, -1};

// Synth's mix gives a full-scale wave sample at volume 255, centred,
// 127/128 of full scale times the music's volume on each side. The card
// gives a voice full scale only panned hard over: the GF1 has no 0 dB
// centre (5.3 dB off each side at 7). This much quieter leaves the room
// to make that up
constexpr double Headroom = 0.72;

uint32_t g_drumAddr[8], g_drumLen[8];
bool g_open;

std::mutex g_lock; // the card's registers, and all below
std::condition_variable g_wake;
std::thread *g_thread; // never destroyed: one left running at exit would end the program
bool g_run, g_paused;
Song *g_song;
float g_volume;   // Organya's
int g_setting;    // settings->music_volume, as last applied
uint32_t g_beat;  // the last beat played
Clock::time_point g_next, g_pausedAt;

struct Voice
{
  bool sounding;           // a note on, its length not yet up
  bool loop;               // a wave's, not a drum's
  bool going;              // going as the pause came
  Clock::time_point end;   // its length up (a drum: the card ends it)
  int step;                // the playing note's wave_step
};
Voice g_voice[Played];

// 0..1 to the card's 12-bit volume
int vol12(double linear)
{
  long v = lround(linear * 65535.0);
  return gus_voice_gvol(static_cast<uint32_t>(v < 0 ? 0 : v > 65535 ? 65535 : v)) >> 4;
}

// An instrument's level as Synth makes it, each side cur_vol and the far
// one 10^(pan/2000) down, times the music's volume; and the card's pan
// and volume that come nearest both sides, in its own arithmetic
void level(const Instrument &i, uint16_t &vol, uint8_t &pan)
{
  const double master = g_volume * g_setting / 100.0;
  const int p = i.cur_pan < 0 ? 0 : i.cur_pan > 12 ? 12 : i.cur_pan;
  const double cents = (panning_table[p] - 256) * 10.0;
  double left = 1.0, right = 1.0;

  if (cents < 0)
    right = pow(10.0, cents / 2000.0);
  else if (cents > 0)
    left = pow(10.0, -cents / 2000.0);
  const double scale = i.cur_vol * 128.0 * master * Headroom;
  const int tl = vol12(left * scale), tr = vol12(right * scale);

  int best = INT_MAX;
  for (int P = 0; P < 16; P++)
  {
    const int cl = pan_cut[P], cr = pan_cut[15 - P];
    int base = cl < 0 ? tr + 16 * cr : cr < 0 ? tl + 16 * cl : (tl + 16 * cl + tr + 16 * cr + 1) / 2;
    if (base > 4095)
      base = 4095;
    const int ol = cl < 0 ? 0 : std::max(0, base - 16 * cl);
    const int orr = cr < 0 ? 0 : std::max(0, base - 16 * cr);
    const int err = std::abs(ol - tl) + std::abs(orr - tr);
    if (err < best)
    {
      best = err;
      vol = static_cast<uint16_t>(base << 4);
      pan = static_cast<uint8_t>(P);
    }
  }
}

// A sounding voice's level again. Not a stopped one's: a stopped GF1
// voice still puts out its sample at its volume, so stopping one zeroes it
void relevel(int n)
{
  uint16_t vol;
  uint8_t pan;

  if (!g_voice[n].sounding || g_paused)
    return;
  level(g_song->ins[n], vol, pan);
  gus_voice_set_volume(n, vol);
  gus_voice_set_pan(n, pan);
}

// Source samples a second to the card's step
uint16_t fc(double rate)
{
  return gus_voice_fc(static_cast<uint32_t>(rate / gus_voice_rate() * 65536.0 + 0.5));
}

// One beat's events, at the beat's time: Synth's, but voices for samples
void beat(Clock::time_point at)
{
  Song &s = *g_song;
  const int samples_per_beat = s.ms_per_beat * (SAMPLE_RATE * 1e-3);

  if (s.cur_beat == s.loop_end)
    s.cur_beat = s.loop_start;
  for (int n = 0; n < Played; n++)
  {
    Instrument &i = s.ins[n];
    auto j = i.events.find(s.cur_beat);
    if (j == i.events.end())
      continue;
    const Instrument::Event &event = j->second;
    Voice &v = g_voice[n];
    bool play = false;
    uint32_t start = 0, end = 0, pos = 0;
    double rate = 0;

    if (event.note != 255)
    {
      const int octave = event.note / 12;
      const int key = event.note % 12;

      if (n >= Waves)
      {
        // Synth's phaseinc, (note * 800 + 100) / rate: the drum at that many samples a second
        play = g_drumLen[n - Waves] != 0;
        rate = event.note * 800 + 100;
        start = pos = g_drumAddr[n - Waves];
        end = start + g_drumLen[n - Waves];
        v.loop = false;
        v.end = Clock::time_point::max();
      }
      else
      {
        // Synth's phaseinc, freq / rate, through the wave wave_step at a time
        const double freq = frequency_table[key] * octave_table[octave] + (i.tuning - 1000);
        const int step = WaveSamples / wave_length_table[octave];
        int64_t length;

        if (i.pipi && i.last_note == 255)
          length = (octave + 1) * 4 * wave_length_table[octave];
        else
          length = (int64_t)event.length * samples_per_beat;
        start = (i.wave % 100) * WaveStride;
        end = start + WaveSamples;
        // Synth's phaseacc, kept from the last note: fmod'd to this
        // octave's wave length, then this note's step through the wave
        pos = start;
        if (v.step != 0)
        {
          const double phase = ((gus_voice_position(n) - start) % WaveSamples) / (double)v.step;
          pos = start + (uint32_t)(fmod(phase, wave_length_table[octave]) * step) % WaveSamples;
        }
        v.step = step;
        rate = freq * step;
        play = length > 0;
        v.loop = true;
        v.end = at + std::chrono::nanoseconds(length * 1000000000 / SAMPLE_RATE);
      }
      i.last_note = event.note;
    }

    if (i.last_note != 255)
    {
      if (event.volume != 255)
        i.cur_vol = powf(10.0, ((event.volume - 255) * 8) / 2000.0) / 128.0;
      if (event.panning != 255)
        i.cur_pan = event.panning;
    }

    if (event.note != 255)
    {
      if (play)
      {
        uint16_t vol;
        uint8_t pan;

        level(i, vol, pan);
        gus_voice_play(n, pos, start, end, v.loop, fc(rate), vol, pan);
        v.sounding = true;
      }
      else if (v.sounding)
      {
        gus_voice_stop(n);
        v.sounding = false;
      }
    }
    else if (v.sounding)
      relevel(n);
  }
  g_beat = s.cur_beat++;
}

void run()
{
  std::unique_lock<std::mutex> l(g_lock);

  while (g_run)
  {
    if (g_paused)
    {
      g_wake.wait(l);
      continue;
    }
    const Clock::time_point now = Clock::now();
    for (int n = 0; n < Waves; n++)
    {
      Voice &v = g_voice[n];
      if (v.sounding && v.end <= now)
      {
        gus_voice_stop(n);
        v.sounding = false;
      }
    }
    if (now >= g_next)
    {
      // the setting, as Organya.cpp's mixing reads it for every sample
      if (settings->music_volume != g_setting)
      {
        g_setting = settings->music_volume;
        for (int n = 0; n < Played; n++)
          relevel(n);
      }
      beat(g_next);
      g_next += std::chrono::milliseconds(g_song->ms_per_beat);
    }
    Clock::time_point wake = g_next;
    for (int n = 0; n < Waves; n++)
    {
      if (g_voice[n].sounding && g_voice[n].end < wake)
        wake = g_voice[n].end;
    }
    g_wake.wait_until(l, wake);
  }
}

void silence()
{
  for (int n = 0; n < Played; n++)
  {
    gus_voice_stop(n);
    g_voice[n] = Voice{};
  }
}

void atExit()
{
  stop();
  gus_voice_hold();
}
} // namespace

bool open(const int16_t *waves, const std::vector<int16_t> *drums)
{
  if (g_open)
    return true;
  if (gus_voice_open(Played) != 0)
    return false;

  size_t memSize;
  uint8_t *mem = gus_voice_memory(&memSize);
  uint32_t at = 0;

  gus_voice_hold();
  for (uint32_t w = 0; w < 100; w++, at += WaveStride)
  {
    for (uint32_t k = 0; k < WaveSamples; k++)
      mem[at + k] = static_cast<uint8_t>(waves[w * WaveSamples + k]);
    mem[at + WaveSamples] = mem[at];
  }
  for (int d = 0; d < 8; d++)
  {
    const uint32_t len = static_cast<uint32_t>(drums[d].size());
    if (at + len + 1 > memSize)
      break;
    g_drumAddr[d] = at;
    g_drumLen[d] = len;
    for (uint32_t k = 0; k < len; k++)
      mem[at + k] = static_cast<uint8_t>(drums[d][k]);
    mem[at + len] = 0;
    at += len + 1;
  }
  gus_voice_start();
  g_open = true;
  atexit(atExit);
  return true;
}

bool active()
{
  return g_open;
}

void start(Song *song, uint32_t beat, float volume)
{
  stop();
  std::lock_guard<std::mutex> l(g_lock);
  silence();
  g_song = song;
  song->cur_beat = beat;
  g_beat = beat;
  g_volume = volume;
  g_setting = settings->music_volume;
  g_paused = false;
  g_run = true;
  g_next = Clock::now();
  g_thread = new std::thread(run);
}

uint32_t stop()
{
  {
    std::lock_guard<std::mutex> l(g_lock);
    if (!g_thread)
      return g_beat;
    g_run = false;
    g_wake.notify_all();
  }
  g_thread->join();
  delete g_thread;
  g_thread = nullptr;
  std::lock_guard<std::mutex> l(g_lock);
  silence();
  return g_beat;
}

void pause()
{
  std::lock_guard<std::mutex> l(g_lock);
  if (!g_thread || g_paused)
    return;
  g_paused = true;
  g_pausedAt = Clock::now();
  for (int n = 0; n < Played; n++)
  {
    Voice &v = g_voice[n];
    v.going = v.sounding && !gus_voice_stopped(n);
    if (v.going)
      gus_voice_stop(n);
  }
}

void resume()
{
  std::lock_guard<std::mutex> l(g_lock);
  if (!g_thread || !g_paused)
    return;
  const Clock::duration paused = Clock::now() - g_pausedAt;
  g_paused = false;
  g_next += paused;
  for (int n = 0; n < Played; n++)
  {
    Voice &v = g_voice[n];
    if (v.end != Clock::time_point::max())
      v.end += paused;
    if (v.going)
    {
      relevel(n);
      gus_voice_go(n, v.loop);
    }
  }
  g_wake.notify_all();
}

void setVolume(float volume)
{
  std::lock_guard<std::mutex> l(g_lock);
  g_volume = volume;
  if (!g_song)
    return;
  for (int n = 0; n < Played; n++)
    relevel(n);
}
} // namespace OrgGus
