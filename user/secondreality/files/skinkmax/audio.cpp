/*
 * Second Reality++ on Skink Max: the music, in place of
 * Music/audioPlayer.cpp's SDL and WinMM. On the Gravis Ultrasound
 * (skinkmax/gus.cpp) the card plays it: a thread of its own runs the
 * replayer's ticks at their times, each sending the card its changes, and
 * the parts follow the music by the time since it started. Without one,
 * st3play mixes it a period at a time on libskinkmax's sound thread, as
 * on Windows, to ALSA's default device at 48 kHz, the sound card's own
 * rate, so nothing resamples it; the parts follow the frame playing now:
 * the frames written less those ALSA still holds (SM_AudioPlayed).
 *
 * This file is in the public domain, as Second Reality++ is.
 */

#include <gusvoice.h>
#include <libskinkmax.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>

#include "Music/audioPlayer.h"

namespace AudioPlayer
{
    namespace
    {
        // About 21 ms a period, four of them queued
        constexpr int PeriodFrames = 1024;
        constexpr int Periods = 4;

        bool g_alsa;
        pthread_t g_thread;
        volatile bool g_stopping;

        bool g_gus;
        timespec g_start;

        uint64_t nanoseconds(const timespec & t)
        {
            return static_cast<uint64_t>(t.tv_sec) * 1000000000u + static_cast<uint64_t>(t.tv_nsec);
        }

        // Each tick at its time, counted from the start in samples so the
        // ticks never drift
        void * runGus(void *)
        {
            const uint64_t start = nanoseconds(g_start);
            uint64_t samples = 0;
            while (!g_stopping)
            {
                uint64_t at = start + samples * 1000000000u / gus_voice_rate();
                timespec t = { static_cast<time_t>(at / 1000000000u), static_cast<long>(at % 1000000000u) };
                clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, nullptr);
                if (!g_stopping)
                {
                    samples += st3play::Tick();
                }
            }
            return nullptr;
        }

        // libskinkmax's sound thread's
        void fill(void *, int16_t * buffer, int frames)
        {
            st3play::FillAudioBuffer(buffer, frames);
        }
    }

    uint32_t getSamplePosition()
    {
        if (g_gus)
        {
            timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            return static_cast<uint32_t>((nanoseconds(now) - nanoseconds(g_start)) * gus_voice_rate() / 1000000000u);
        }
        return g_alsa ? static_cast<uint32_t>(SM_AudioPlayed()) : 0;
    }

    bool openMixer(uint32_t audioFreq, int32_t & samplesLeft, uint32_t & totalSampleCount)
    {
        closeMixer();

        samplesLeft = 0;
        totalSampleCount = 0;

        if (gus_voice_memory(nullptr))
        {
            g_stopping = false;
            clock_gettime(CLOCK_MONOTONIC, &g_start);
            if (pthread_create(&g_thread, nullptr, runGus, nullptr) != 0)
            {
                fprintf(stderr, "secondreality: can't start the music's thread\n");
                return false;
            }
            g_gus = true;
            return true;
        }

        g_alsa = SM_AudioOpen(static_cast<int>(audioFreq), 2, PeriodFrames, Periods, fill, nullptr) == 0;
        return g_alsa;
    }

    void closeMixer()
    {
        if (g_gus)
        {
            g_stopping = true;
            pthread_join(g_thread, nullptr);
            g_gus = false;
            return;
        }
        if (g_alsa)
        {
            SM_AudioClose();
            g_alsa = false;
        }
    }

    void Update(bool) {}
}
