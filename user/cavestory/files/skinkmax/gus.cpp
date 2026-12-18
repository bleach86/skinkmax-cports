/*
 * NXEngine-evo on Skink Max: the Gravis Ultrasound, through /dev/gus
 * (Skink Max's skinkmax_gus driver): its ports mapped at offset 0, its
 * 1 MB of memory after them. The registers as in Gravis's SDK; a voice's
 * control and ramp control are written twice with a delay between, as
 * Linux's OSS driver (gus_wave.c) writes them, since the GF1 can miss one
 * write. One thread at a time: organya_gus.cpp holds a lock round them.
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

#include "gus.h"

#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

namespace Gus
{
    namespace
    {
        constexpr size_t Ports = 4096;
        constexpr size_t Memory = 1024 * 1024;

        int g_fd = -1;
        volatile uint8_t * g_ports;
        uint8_t * g_memory;

        // Port 0x3Xn
        volatile uint8_t & p3(int n)
        {
            return g_ports[0x10 + n];
        }
        void voice(int v)
        {
            p3(2) = static_cast<uint8_t>(v);
        }
        void w8(int r, uint8_t x)
        {
            p3(3) = static_cast<uint8_t>(r);
            p3(5) = x;
        }
        void w16(int r, uint16_t x)
        {
            p3(3) = static_cast<uint8_t>(r);
            p3(4) = static_cast<uint8_t>(x);
            p3(5) = static_cast<uint8_t>(x >> 8);
        }
        uint8_t r8(int r)
        {
            p3(3) = static_cast<uint8_t>(r);
            return p3(5);
        }
        uint16_t r16(int r)
        {
            p3(3) = static_cast<uint8_t>(r);
            uint16_t lo = p3(4);
            return static_cast<uint16_t>(lo | p3(5) << 8);
        }
        // OSS's gus_delay: seven reads of the DRAM port
        void delay()
        {
            for (int i = 0; i < 7; i++)
            {
                (void)p3(7);
            }
        }
        void w8twice(int r, uint8_t x)
        {
            w8(r, x);
            delay();
            w8(r, x);
        }
        // A sample address: bits 19..7 in the high register, 6..0 in the
        // low one's 15..9
        void address(int r, uint32_t a)
        {
            w16(r, static_cast<uint16_t>((a >> 7) & 0x1FFF));
            w16(r + 1, static_cast<uint16_t>((a & 0x7F) << 9));
        }
        void sleepUs(long us)
        {
            timespec t = { 0, us * 1000 };
            nanosleep(&t, nullptr);
        }
    }

    bool open()
    {
        if (g_fd >= 0)
        {
            return true;
        }
        int fd = ::open("/dev/gus", O_RDWR | O_CLOEXEC);
        if (fd < 0)
        {
            return false;
        }
        void * m = mmap(nullptr, Ports + Memory, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (m == MAP_FAILED)
        {
            close(fd);
            return false;
        }
        g_fd = fd;
        g_ports = static_cast<volatile uint8_t *>(m);
        g_memory = static_cast<uint8_t *>(m) + Ports;
        return true;
    }

    bool active()
    {
        return g_fd >= 0;
    }

    uint8_t * memory()
    {
        return g_memory;
    }

    size_t memorySize()
    {
        return Memory;
    }

    void hold()
    {
        w8(0x4C, 0x00);
    }

    void start()
    {
        // Out of reset first, then the DAC: 0 straight to 3 loses the DAC
        w8(0x4C, 0x01);
        sleepUs(1000);
        w8(0x0E, 0xC0 | (Voices - 1));
        for (int v = 0; v < 32; v++)
        {
            voice(v);
            w8twice(0x00, 0x03);
            w8twice(0x0D, 0x03);
            w16(0x09, 0);
            w16(0x01, 0);
            w8(0x0C, 7);
        }
        w8(0x4C, 0x03);
    }

    uint16_t frequency(uint32_t step16)
    {
        uint32_t fc = (step16 + 32) >> 6;
        return static_cast<uint16_t>(fc > 0xFFFF ? 0xFFFF : fc);
    }

    // As Linux's snd_gf1_lvol_to_gvol_raw: the exponent is the octave, the
    // mantissa linear within it
    uint16_t volume(uint32_t linear)
    {
        if (linear > 65535)
        {
            linear = 65535;
        }
        uint32_t tmp = linear, e = 7;
        if (tmp < 128)
        {
            while (e > 0 && tmp < (1u << e))
            {
                e--;
            }
        }
        else
        {
            while (tmp > 255)
            {
                tmp >>= 1;
                e++;
            }
        }
        uint32_t m = linear - (1u << e);
        if (m > 0)
        {
            if (e > 8)
            {
                m >>= e - 8;
            }
            else if (e < 8)
            {
                m <<= 8 - e;
            }
            m &= 255;
        }
        return static_cast<uint16_t>(((e << 8) | m) << 4);
    }

    bool stopped(int v)
    {
        voice(v);
        return r8(0x80) & 0x01;
    }

    void stop(int v)
    {
        voice(v);
        w8twice(0x00, 0x03);
        w16(0x09, 0);
    }

    // The current address, read at 0x8A and 0x8B, laid out as written
    uint32_t position(int v)
    {
        voice(v);
        uint32_t hi = r16(0x8A), lo = r16(0x8B);
        return (hi & 0x1FFF) << 7 | lo >> 9;
    }

    void go(int v, bool loop)
    {
        voice(v);
        w8twice(0x00, loop ? 0x08 : 0x00);
    }

    void play(int v, uint32_t pos, uint32_t start, uint32_t end, bool loop, uint16_t fc, uint16_t vol, uint8_t pan)
    {
        voice(v);
        w8twice(0x00, 0x03);
        w16(0x01, fc);
        address(0x02, start);
        address(0x04, end);
        address(0x0A, pos);
        w16(0x09, vol);
        w8(0x0C, pan);
        w8twice(0x00, loop ? 0x08 : 0x00);
    }

    void setFrequency(int v, uint16_t fc)
    {
        voice(v);
        w16(0x01, fc);
    }

    void setVolume(int v, uint16_t vol)
    {
        voice(v);
        w16(0x09, vol);
    }

    void setPan(int v, uint8_t pan)
    {
        voice(v);
        w8(0x0C, pan);
    }
}
