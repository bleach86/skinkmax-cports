/*
 * Second Reality++ on Skink Max: the Gravis Ultrasound, through /dev/gus.
 * st3play's channels play on the card's own voices, its samples in the
 * card's memory, as Scream Tracker 3 played them on a GUS.
 *
 * This file is in the public domain, as Second Reality++ is.
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

namespace Gus
{
    // 14 voices: the card plays at 44100 Hz
    constexpr int Voices = 14;
    constexpr uint32_t Rate = 44100;

    // /dev/gus opened and mapped; false if there is none or it is in use
    bool open();
    bool active();

    // The card's memory, written directly while the chip is held
    uint8_t * memory();
    size_t memorySize();
    void hold();
    // Started again: every voice stopped and silent, the DAC on
    void start();

    // A step of 1.0 sample per output sample is 1024
    uint16_t frequency(uint32_t step16);
    // 0..65535 linear to the card's 4.8 logarithmic volume, << 4
    uint16_t volume(uint32_t linear);

    bool stopped(int voice);
    void stop(int voice);
    void play(int voice, uint32_t pos, uint32_t start, uint32_t end, bool loop, uint16_t fc, uint16_t vol,
              uint8_t pan);
    void setFrequency(int voice, uint16_t fc);
    void setVolume(int voice, uint16_t vol);
    void setPan(int voice, uint8_t pan);
}
