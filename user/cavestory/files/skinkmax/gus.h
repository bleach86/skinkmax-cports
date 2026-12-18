/*
 * NXEngine-evo on Skink Max: the Gravis Ultrasound, through /dev/gus, for
 * the Organya music (organya_gus.cpp): its voices and its memory. Second
 * Reality's Skink Max layer's, with a voice's place read back and a
 * stopped voice let go on.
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
    // Where the voice is, in samples, stopped or not
    uint32_t position(int voice);
    // A stopped voice on again from where it is, looping or not
    void go(int voice, bool loop);
    void play(int voice, uint32_t pos, uint32_t start, uint32_t end, bool loop, uint16_t fc, uint16_t vol,
              uint8_t pan);
    void setFrequency(int voice, uint16_t fc);
    void setVolume(int voice, uint16_t vol);
    void setPan(int voice, uint8_t pan);
}
