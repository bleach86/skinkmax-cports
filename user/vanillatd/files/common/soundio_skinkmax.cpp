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
** Skink Max's sound, in place of OpenAL's (soundio_openal.cpp, which this
** follows): on the Gravis Ultrasound (/dev/gus, through libgus), each
** sample a voice of the card's, so that the card mixes them and brings
** each to its rate, not the CPU. A sample's two buffers, as OpenAL's, are
** two slots side by side in
** the card's memory, 16-bit (8-bit samples widened), each as long as its
** first buffer (a stream's buffers are all one length but its last). A
** stereo sample's right side is a second voice's, at the far right, with
** slots of its own, told all its left's is; the left tells where both
** are. The voice loops round the two while both
** are filled; with only the one it's in, it stops at that one's end. So
** the end the voice runs to is never behind it, and it can't run on
** through the card's memory, whenever it's looked at: where it is, read
** each time the game asks after the sample, tells which slot has played.
** A buffer is written into the card's memory directly, then a byte in
** each of its 16-byte lines poked through the card's DRAM port: the chip
** reads its memory through a cache of those lines, which only a poke
** empties. Unlike OpenAL's, a source that has played all it had stays
** playing, so that one fed late carries on; it stops only when stopped.
*/

#include "soundio_skinkmax.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

extern "C" {
#include <dosgus.h>
#include <gusvoice.h>
}

enum
{
    BUFFER_COUNT = 2,
    // 14 voices, the fewest the GF1 has, play at 44.1 kHz
    VOICES = 14,
    MIX_RATE = 44100,
    // A source's room in the card's memory: two slots of the longest
    // buffer given (8192 bytes of 8-bit samples, widened)
    SLOT_SAMPLES = 8192,
    REGION_BYTES = 65536,
    // A stereo sample's right side: its slots, half a region after its
    // left's (a buffer has half the samples a side), and its voice. So
    // sources are the first 7 voices' (the game has 5, and a movie 1)
    SIDE_BYTES = REGION_BYTES / 2,
    SOURCES = VOICES / 2,
    MEMORY_BYTES = 1024 * 1024,
    // How near its end the voice may be when that end is set
    END_MARGIN = 32,
};

struct SampleTrackerTypeImp
{
    // The GUS voice, and where its slots are in the card's memory.
    int Voice;
    unsigned Region;
    // How many voices it plays on, set as it starts: 2 in stereo
    int Sides;

    // The format of the audio stream.
    int Bits;
    int Channels;
    int Rate;

    // The slots' length, in samples, and what's in each.
    unsigned SlotSamples;
    unsigned Samples[BUFFER_COUNT];
    int Rates[BUFFER_COUNT];

    // The buffers, Queued of them from Head on waiting or playing.
    int Head;
    int Queued;
    int UnusedBufferCount;
    int ProcessedBufferCount;

    // What the voice's END and control registers were last set to.
    unsigned End;
    unsigned char Control;

    unsigned short Volume;
    // Its side: 0 left, 7 the middle, 15 right
    unsigned char Balance;
    bool Playing;
    bool Running;
    bool Paused;
    // No buffer since it was made or stopped: the next sets SlotSamples
    bool Fresh;
};

static volatile uint8_t* gus_memory;
static bool sound_paused;
static SampleTrackerTypeImp* voices[SOURCES];
alignas(8) static int16_t widened[SLOT_SAMPLES + 4];

/*
** A sample in the card's memory as a 16-bit voice addresses it: within
** its 256 KB bank, in samples; in the registers, with 4 bits of fraction.
*/
static unsigned Voice_Address(unsigned byte)
{
    return ((byte & 0x3ffff) >> 1) | (byte & 0xc0000);
}

static void Set_Address(unsigned char high, unsigned char low, unsigned address)
{
    __gus_outregw_slow(high, address >> 11);
    __gus_outregw_slow(low, address << 5);
}

static unsigned Slot_Address(SampleTrackerTypeImp* st, int slot)
{
    return Voice_Address(st->Region) + slot * st->SlotSamples;
}

static void Select_Side(SampleTrackerTypeImp* st, int side)
{
    __gus_select_voice(st->Voice + side * SOURCES);
}

static unsigned short Frequency(int rate)
{
    return (unsigned short)(((((unsigned)rate << 9) + (MIX_RATE >> 1)) / MIX_RATE) << 1);
}

static void Set_Voice_Volume(SampleTrackerTypeImp* st)
{
    for (int side = 0; st->Running && side < st->Sides; side++) {
        Select_Side(st, side);
        __gus_outregw(GF1R_VOLUME, st->Paused || sound_paused ? 0 : st->Volume);
        __gus_outregw(GF1R_FREQUENCY, st->Paused || sound_paused ? 0 : Frequency(st->Rates[st->Head]));
    }
}

static void Stop_Voice(SampleTrackerTypeImp* st)
{
    for (int side = 0; side < st->Sides; side++) {
        Select_Side(st, side);
        __gus_outregb_slow(GF1R_VOICE_CONTROL, GF1VC_STOPPED | GF1VC_STOP);
        // Stopped, it holds its last sample: silence it
        __gus_outregw(GF1R_VOLUME, 0);
    }
    st->Running = false;
}

/*
** Where the voice is (the left side's), in samples from its first slot's
** start.
*/
static unsigned Voice_Position(SampleTrackerTypeImp* st)
{
    Select_Side(st, 0);

    unsigned high = __gus_inregw(GF1R_ACC_HIGH) & 0x1fff;
    unsigned low = __gus_inregw(GF1R_ACC_LOW);

    return ((high << 7) | (low >> 9)) - Slot_Address(st, 0);
}

/*
** The voice's END, moved without passing the voice: its two
** halves are written one at a time, and in between it holds the one's new
** half and the other's old; the high half first when it moves up, the low
** first when down, keeps that between the old and the new, both ahead of
** the voice.
*/
static void Set_End_Address(SampleTrackerTypeImp* st, unsigned end)
{
    if (end == st->End) {
        return;
    }
    for (int side = 0; side < st->Sides; side++) {
        unsigned to = end + ((side * SIDE_BYTES / 2) << 4);

        Select_Side(st, side);
        if (end > st->End) {
            __gus_outregw_slow(GF1R_END_HIGH, to >> 11);
            __gus_outregw_slow(GF1R_END_LOW, to << 5);
        } else {
            __gus_outregw_slow(GF1R_END_LOW, to << 5);
            __gus_outregw_slow(GF1R_END_HIGH, to >> 11);
        }
    }
    st->End = end;
}

static void Set_Control(SampleTrackerTypeImp* st, unsigned char control)
{
    if (control != st->Control) {
        for (int side = 0; side < st->Sides; side++) {
            Select_Side(st, side);
            __gus_outregb_slow(GF1R_VOICE_CONTROL, control);
        }
        st->Control = control;
    }
}

/*
** The voice, in its head slot, set to run on into the other if
** that's filled, round the two; or else to stop at the head's end, unless
** it's too near that to be sure it hasn't passed it, when it's stopped.
** END moves before the loop goes on, and after it goes off, so that the
** voice never meets an END it shouldn't.
*/
static void Set_End(SampleTrackerTypeImp* st)
{
    if (st->Queued > 1) {
        Set_End_Address(st, (Slot_Address(st, BUFFER_COUNT) << 4) - 1);
        Set_Control(st, GF1VC_DATA16 | GF1VC_LOOP_ENABLE);
    } else {
        unsigned end = st->Head * st->SlotSamples + st->Samples[st->Head];

        if (Voice_Position(st) + END_MARGIN >= end) {
            // As good as there: stopped, which Update takes as its end.
            Set_Control(st, GF1VC_STOPPED | GF1VC_STOP);
            return;
        }
        Set_Control(st, GF1VC_DATA16);
        Set_End_Address(st, ((Slot_Address(st, 0) + end) << 4) - 1);
    }
}

static void Start_Voice(SampleTrackerTypeImp* st)
{
    st->Sides = st->Channels;
    for (int side = 0; side < st->Sides; side++) {
        unsigned from = side * SIDE_BYTES / 2;

        Select_Side(st, side);
        __gus_outregb_slow(GF1R_VOICE_CONTROL, GF1VC_STOPPED | GF1VC_STOP);
        __gus_outregb(GF1R_BALANCE, st->Sides > 1 ? side * 15 : st->Balance);
        Set_Address(GF1R_START_HIGH, GF1R_START_LOW, (Slot_Address(st, 0) + from) << 4);
        Set_Address(GF1R_ACC_HIGH, GF1R_ACC_LOW, (Slot_Address(st, st->Head) + from) << 4);
    }
    st->Control = GF1VC_STOPPED | GF1VC_STOP;
    // Stopped, its END can be written in either order.
    st->End = 0;
    st->Running = true;
    Set_Voice_Volume(st);
    Set_End(st);
}

/*
** What the voice has played since it was last looked at.
*/
static void Update(SampleTrackerTypeImp* st)
{
    if (!st->Running) {
        return;
    }

    __gus_select_voice(st->Voice);

    if (__gus_inregb(GF1R_VOICE_CONTROL) & GF1VC_STOPPED) {
        // At the end of the last it had.
        Stop_Voice(st);
        if (st->Queued > 0) {
            st->Head = (st->Head + 1) % BUFFER_COUNT;
            st->Queued--;
            st->ProcessedBufferCount++;
        }
        if (st->Queued > 0 && st->Playing) {
            Start_Voice(st);
        }
        return;
    }

    int slot = Voice_Position(st) >= st->SlotSamples ? 1 : 0;

    if (slot != st->Head && st->Queued > 1) {
        // On into the next: the head has played.
        st->Head = slot;
        st->Queued--;
        st->ProcessedBufferCount++;
        if (st->Rates[slot] != st->Rates[slot ^ 1]) {
            Set_Voice_Volume(st);
        }
        Set_End(st);
    }
}

/*
** One side of a buffer into its slot: 16-bit, the slot's rest silence.
*/
static void Write_Side(SampleTrackerTypeImp* st, int slot, int side, const void* data, unsigned samples)
{
    if (st->Bits == 16) {
        const int16_t* in = (const int16_t*)data + side;

        for (unsigned i = 0; i < samples; i++) {
            widened[i] = in[i * st->Channels];
        }
    } else {
        const uint8_t* in = (const uint8_t*)data + side;

        for (unsigned i = 0; i < samples; i++) {
            widened[i] = (in[i * st->Channels] - 128) << 8;
        }
    }
    for (unsigned i = samples; i < st->SlotSamples; i++) {
        widened[i] = 0;
    }

    unsigned region = st->Region + side * SIDE_BYTES;
    unsigned byte = region + slot * st->SlotSamples * 2;
    unsigned bytes = st->SlotSamples * 2;
    volatile uint64_t* to = (volatile uint64_t*)(gus_memory + byte);
    volatile uint16_t* to16 = (volatile uint16_t*)(gus_memory + byte);
    const uint64_t* from = (const uint64_t*)widened;

    if ((byte & 7) == 0) {
        for (unsigned i = 0; i < bytes / 8; i++) {
            to[i] = from[i];
        }
        for (unsigned i = bytes / 8 * 4; i < bytes / 2; i++) {
            to16[i] = widened[i];
        }
    } else {
        for (unsigned i = 0; i < bytes / 2; i++) {
            to16[i] = widened[i];
        }
    }
    /*
    ** Slot 0's first sample again past the ring's end: the voice, at its
    ** last sample, interpolates toward the next, which is where it loops
    ** to.
    */
    unsigned guard = region + BUFFER_COUNT * st->SlotSamples * 2;

    if (slot == 0) {
        *(volatile uint16_t*)(gus_memory + guard) = widened[0];
    }
    __asm__ volatile("fence iorw, iorw" ::: "memory");

    for (unsigned line = byte & ~15u; line < byte + bytes; line += 16) {
        __gus_poke(line, gus_memory[line]);
    }
    if (slot == 0) {
        __gus_poke(guard & ~15u, gus_memory[guard & ~15u]);
    }
}

/*
** A buffer into a slot, each side into its own.
*/
static unsigned Write_Slot(SampleTrackerTypeImp* st, int slot, const void* data, size_t datalen)
{
    unsigned samples = datalen / (st->Bits / 8 * st->Channels);

    if (samples > (unsigned)(SLOT_SAMPLES / st->Channels)) {
        samples = SLOT_SAMPLES / st->Channels;
    }

    // The first buffer after a stop sets the slots' length.
    if (st->Fresh) {
        st->SlotSamples = samples ? samples : 1;
        st->Fresh = false;
    }
    if (samples > st->SlotSamples) {
        samples = st->SlotSamples;
    }
    for (int side = 0; side < st->Channels; side++) {
        Write_Side(st, slot, side, data, samples);
    }

    return samples;
}

void SoundImp_Buffer_Sample_Data(SampleTrackerTypeImp* st, const void* data, size_t datalen)
{
    __gus_lock();
    Update(st);

    if (st->UnusedBufferCount) {
        st->UnusedBufferCount--;
    } else if (st->ProcessedBufferCount) {
        st->ProcessedBufferCount--;
    } else {
        // No buffer free, which OpenAL's would have failed on as well.
        __gus_unlock();
        return;
    }

    int slot = (st->Head + st->Queued) % BUFFER_COUNT;
    st->Samples[slot] = Write_Slot(st, slot, data, datalen);
    st->Rates[slot] = st->Rate;
    st->Queued++;

    if (st->Running) {
        // Playing its last: on round to this one after it.
        Set_End(st);
    } else if (st->Playing) {
        Start_Voice(st);
    }

    __gus_unlock();
}

int SoundImp_Get_Sample_Free_Buffer_Count(SampleTrackerTypeImp* st)
{
    __gus_lock();
    Update(st);
    int count = st->UnusedBufferCount + st->ProcessedBufferCount;
    __gus_unlock();

    return count;
}

bool SoundImp_Init(int bits_per_sample, bool stereo, int rate, bool reverse_channels)
{
    if (gus_open(0, 64, 0) != 0) {
        return false;
    }

    void* memory = mmap(nullptr, MEMORY_BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, gus.fd, 4096);
    if (memory == MAP_FAILED) {
        gus_close(0);
        return false;
    }
    gus_memory = (volatile uint8_t*)memory;

    __gus_lock();
    // No timer, nor callbacks (the library's own players'): the voices
    // are looked at, not waited on.
    gus_timer_stop();
    gus.t1_callback = nullptr;
    gus.wt_callback = nullptr;
    gus.vl_callback = nullptr;
    gus_reset(VOICES, 0);
    sound_paused = false;
    __gus_unlock();

    return true;
}

void SoundImp_PauseSound()
{
    if (gus_memory == nullptr) {
        return;
    }

    __gus_lock();
    sound_paused = true;
    for (int v = 0; v < SOURCES; v++) {
        if (voices[v]) {
            Set_Voice_Volume(voices[v]);
        }
    }
    __gus_unlock();
}

bool SoundImp_ResumeSound()
{
    if (gus_memory == nullptr) {
        return false;
    }

    __gus_lock();
    sound_paused = false;
    for (int v = 0; v < SOURCES; v++) {
        if (voices[v]) {
            Set_Voice_Volume(voices[v]);
        }
    }
    __gus_unlock();

    return true;
}

SampleTrackerTypeImp* SoundImp_Init_Sample(int bits_per_sample, bool stereo, int rate)
{
    if (gus_memory == nullptr) {
        return nullptr;
    }

    __gus_lock();
    for (int v = 0; v < SOURCES; v++) {
        if (voices[v] == nullptr) {
            SampleTrackerTypeImp* st = (SampleTrackerTypeImp*)calloc(1, sizeof(*st));

            if (st != nullptr) {
                st->Voice = v;
                st->Region = v * REGION_BYTES;
                st->Sides = 1;
                st->Bits = bits_per_sample;
                st->Channels = stereo ? 2 : 1;
                st->Rate = rate;
                st->SlotSamples = SLOT_SAMPLES;
                st->UnusedBufferCount = BUFFER_COUNT;
                st->Volume = gus_voice_gvol(65535);
                st->Balance = 7;
                st->Fresh = true;
                voices[v] = st;
            }

            __gus_unlock();
            return st;
        }
    }
    __gus_unlock();

    return nullptr;
}

void SoundImp_Set_Sample_Attributes(SampleTrackerTypeImp* st, int bits_per_sample, bool stereo, int rate)
{
    __gus_lock();
    st->Bits = bits_per_sample;
    st->Channels = stereo ? 2 : 1;
    st->Rate = rate;
    __gus_unlock();
}

void SoundImp_Set_Sample_Volume(SampleTrackerTypeImp* st, unsigned int volume)
{
    __gus_lock();
    st->Volume = gus_voice_gvol(volume);
    Set_Voice_Volume(st);
    __gus_unlock();
}

/*
** pan is the game's: -0x7FFF left, 0 the middle, 0x7FFF right.
*/
void SoundImp_Set_Sample_Pan(SampleTrackerTypeImp* st, int pan)
{
    __gus_lock();
    st->Balance = 7 + pan * (pan < 0 ? 7 : 8) / 0x7FFF;
    if (st->Running && st->Sides == 1) {
        Select_Side(st, 0);
        __gus_outregb(GF1R_BALANCE, st->Balance);
    }
    __gus_unlock();
}

void SoundImp_Shutdown()
{
    if (gus_memory == nullptr) {
        return;
    }

    munmap((void*)gus_memory, MEMORY_BYTES);
    gus_memory = nullptr;
    gus_close(0);
}

void SoundImp_Shutdown_Sample(SampleTrackerTypeImp* st)
{
    __gus_lock();
    Stop_Voice(st);
    voices[st->Voice] = nullptr;
    __gus_unlock();

    free(st);
}

void SoundImp_Start_Sample(SampleTrackerTypeImp* st)
{
    __gus_lock();
    st->Playing = true;
    st->Paused = false;
    if (!st->Running && st->Queued > 0) {
        Start_Voice(st);
    }
    __gus_unlock();
}

void SoundImp_Stop_Sample(SampleTrackerTypeImp* st)
{
    __gus_lock();
    Stop_Voice(st);
    st->Playing = false;
    st->Paused = false;
    st->Fresh = true;
    st->Head = 0;
    st->Queued = 0;
    st->UnusedBufferCount = BUFFER_COUNT;
    st->ProcessedBufferCount = 0;
    __gus_unlock();
}

bool SoundImp_Sample_Status(SampleTrackerTypeImp* st)
{
    __gus_lock();
    Update(st);
    bool playing = st->Playing && st->Queued > 0;
    __gus_unlock();

    return playing;
}

void SoundImp_Pause_Sample(SampleTrackerTypeImp* st, bool paused)
{
    __gus_lock();
    st->Paused = paused;
    Set_Voice_Volume(st);
    __gus_unlock();
}
