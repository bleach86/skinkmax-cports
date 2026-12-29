/*
 * libgus on Skink Max: the GF1's voices and memory driven directly
 * (gusvoice.h), on the library's open, reset, lock and registers. A
 * voice's control is written twice with a delay between, as Linux's OSS
 * driver (gus_wave.c) writes it, since the GF1 can miss one write.
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Library General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Library General Public License for more details.
 */

#include "gusvoice.h"

#include <string.h>
#include <sys/mman.h>
#include <time.h>

#include "dosgus.h"

/* /dev/gus: the ports' page, then the memory */
#define GUS_PORTS_SIZE 4096
/* The core's cache of the card's memory: 512 lines of 16 bytes, one place
   for each address */
#define CACHE_SIZE 8192

static uint8_t *memory;
static size_t memory_size;
static int voices;
/* The memory mapped by gus_voice_map, the card not ours */
static int mapped_only;
/* The library's own transfer, through the DRAM port */
static void (*port_transfer)(unsigned long, unsigned char *, unsigned long,
                             int);

/* dosgus.c's memory manager (patches/03) */
unsigned int __gus_mem_alloc(unsigned int size, int bits16);
void __gus_mem_free(unsigned int addr);

/* A sample address: bits 19..7 in the high register, 6..0 in the low
   one's 15..9 */
static void address(unsigned char reg, uint32_t a)
{
	__gus_outregw(reg, (a >> 7) & 0x1fff);
	__gus_outregw(reg + 1, (a & 0x7f) << 9);
}

int gus_voice_open(int n)
{
	void *m;

	if (memory)
		return 0;
	if (gus_open(0, 64, 0) != 0)
		return -1;
	m = mmap(NULL, gus.ram * 1024, PROT_READ | PROT_WRITE, MAP_SHARED,
	         gus.fd, GUS_PORTS_SIZE);
	if (m == MAP_FAILED) {
		gus_close(0);
		return -1;
	}
	memory = m;
	memory_size = gus.ram * 1024;
	voices = n;

	__gus_lock();
	/* No timer, nor the library's own players' callbacks: the voices
	   are looked at, not waited on */
	gus_timer_stop();
	gus.t1_callback = NULL;
	gus.wt_callback = NULL;
	gus.vl_callback = NULL;
	gus_reset(voices, 0);
	__gus_unlock();
	return 0;
}

void gus_voice_close(void)
{
	if (!memory || mapped_only)
		return;
	munmap(memory, memory_size);
	memory = NULL;
	gus_close(0);
}

uint8_t *gus_voice_map(size_t *size)
{
	void *m;

	if (!memory) {
		if (!gus.open)
			return NULL;
		m = mmap(NULL, gus.ram * 1024, PROT_READ | PROT_WRITE,
		         MAP_SHARED, gus.fd, GUS_PORTS_SIZE);
		if (m == MAP_FAILED)
			return NULL;
		memory = m;
		memory_size = gus.ram * 1024;
		mapped_only = 1;
	}
	if (size)
		*size = memory_size;
	return memory;
}

/* As the library's own through the DRAM port, but into the mapped memory:
   eight bytes at a time, from an address of the allocator's, which is
   aligned. The chip reads the memory through the core's cache of 16-byte
   lines, which only a poke empties: each line is poked with a byte it
   holds, once the writes are out. A poke empties the line at its place
   whatever that holds, so a cache's worth of pokes empties it all, and a
   longer sample needs no more */
static void transfer(unsigned long address, unsigned char *source,
                     unsigned long size, int flags)
{
	volatile uint8_t *to = memory + address;
	uint64_t flip = 0;
	unsigned long i = 0, end;

	if (flags & GUS_WAVE_INVERT)
		flip = flags & GUS_WAVE_16BIT ? 0x8000800080008000ULL
		                              : 0x8080808080808080ULL;
	if ((address & 7) == 0)
		for (; i + 8 <= size; i += 8) {
			uint64_t eight;

			memcpy(&eight, source + i, 8);
			*(volatile uint64_t *)(volatile void *)(to + i) = eight ^ flip;
		}
	for (; i < size; i++)
		to[i] = source[i] ^ (uint8_t)(flip >> (i & 7) * 8);
	__asm__ volatile("fence iorw, iorw" ::: "memory");
	i = address & ~15UL;
	end = address + size;
	if (end > i + CACHE_SIZE)
		end = i + CACHE_SIZE;
	for (; i < end; i += 16)
		__gus_poke(i, memory[i]);
}

int gus_voice_transfer(void)
{
	if (!gus_voice_map(NULL))
		return -1;
	__gus_lock();
	if (gus.transfer != transfer) {
		port_transfer = gus.transfer;
		gus.transfer = transfer;
	}
	__gus_unlock();
	return 0;
}

int gus_voice_write(long addr, const void *data, size_t size)
{
	if (!memory || addr < 0 || size > memory_size ||
	    (size_t)addr > memory_size - size)
		return -1;
	__gus_lock();
	transfer(addr, (unsigned char *)data, size, 0);
	__gus_unlock();
	return 0;
}

void gus_voice_unmap(void)
{
	if (!memory || !mapped_only)
		return;
	__gus_lock();
	if (gus.transfer == transfer)
		gus.transfer = port_transfer;
	__gus_unlock();
	munmap(memory, memory_size);
	memory = NULL;
	mapped_only = 0;
}

long gus_voice_alloc(unsigned size, int bits16)
{
	unsigned int addr;

	__gus_lock();
	addr = __gus_mem_alloc(size, bits16);
	__gus_unlock();
	return addr == (unsigned int)-1 ? -1 : (long)addr;
}

void gus_voice_free(long addr)
{
	__gus_lock();
	__gus_mem_free(addr);
	__gus_unlock();
}

unsigned gus_voice_rate(void)
{
	return gus.freq;
}

uint8_t *gus_voice_memory(size_t *size)
{
	if (size)
		*size = memory_size;
	return memory;
}

void gus_voice_hold(void)
{
	__gus_lock();
	__gus_outregb(GF1R_RESET, 0);
	__gus_unlock();
}

void gus_voice_start(void)
{
	struct timespec ms = { 0, 1000000 };
	int v;

	__gus_lock();
	/* Out of reset a while before the DAC goes on: straight on, Skink
	   Max's GF1 loses the DAC */
	__gus_outregb(GF1R_RESET, GF1M_MASTER_RESET);
	nanosleep(&ms, NULL);
	gus_reset(voices, 0);
	/* The volume ramps too: out of reset one can be running, and it
	   overwrites the volume */
	for (v = 0; v < 32; v++) {
		__gus_select_voice(v);
		__gus_outregb_slow(GF1R_VOLUME_CONTROL,
		                   GF1VL_STOPPED | GF1VL_STOP);
		__gus_outregw(GF1R_VOLUME, 0);
	}
	__gus_outregb(GF1R_RESET, GF1M_MASTER_RESET | GF1M_OUTPUT_ENABLE |
	              GF1M_MASTER_IRQ);
	__gus_unlock();
}

uint16_t gus_voice_fc(uint32_t step16)
{
	uint32_t fc = (step16 + 32) >> 6;

	return fc > 0xffff ? 0xffff : fc;
}

/* As Linux's snd_gf1_lvol_to_gvol_raw: the exponent is the octave, the
   mantissa linear within it */
uint16_t gus_voice_gvol(uint32_t linear)
{
	uint32_t tmp, e = 7, m;

	if (linear > 65535)
		linear = 65535;
	tmp = linear;
	if (tmp < 128) {
		while (e > 0 && tmp < (1u << e))
			e--;
	} else {
		while (tmp > 255) {
			tmp >>= 1;
			e++;
		}
	}
	m = linear - (1u << e);
	if (m > 0) {
		if (e > 8)
			m >>= e - 8;
		else if (e < 8)
			m <<= 8 - e;
		m &= 255;
	}
	return ((e << 8) | m) << 4;
}

int gus_voice_stopped(int voice)
{
	int stopped;

	__gus_lock();
	__gus_select_voice(voice);
	stopped = __gus_inregb(GF1R_VOICE_CONTROL) & GF1VC_STOPPED;
	__gus_unlock();
	return stopped;
}

void gus_voice_stop(int voice)
{
	__gus_lock();
	__gus_select_voice(voice);
	__gus_outregb_slow(GF1R_VOICE_CONTROL, GF1VC_STOPPED | GF1VC_STOP);
	__gus_outregw(GF1R_VOLUME, 0);
	__gus_unlock();
}

uint32_t gus_voice_position(int voice)
{
	uint32_t high, low;

	__gus_lock();
	__gus_select_voice(voice);
	high = __gus_inregw(GF1R_ACC_HIGH);
	low = __gus_inregw(GF1R_ACC_LOW);
	__gus_unlock();
	return (high & 0x1fff) << 7 | low >> 9;
}

void gus_voice_go(int voice, int loop)
{
	__gus_lock();
	__gus_select_voice(voice);
	__gus_outregb_slow(GF1R_VOICE_CONTROL, loop ? GF1VC_LOOP_ENABLE : 0);
	__gus_unlock();
}

void gus_voice_play(int voice, uint32_t pos, uint32_t start, uint32_t end,
                    int loop, uint16_t fc, uint16_t vol, uint8_t pan)
{
	__gus_lock();
	__gus_select_voice(voice);
	__gus_outregb_slow(GF1R_VOICE_CONTROL, GF1VC_STOPPED | GF1VC_STOP);
	__gus_outregw(GF1R_FREQUENCY, fc);
	address(GF1R_START_HIGH, start);
	address(GF1R_END_HIGH, end);
	address(GF1R_ACC_HIGH, pos);
	__gus_outregw(GF1R_VOLUME, vol);
	__gus_outregb(GF1R_BALANCE, pan);
	__gus_outregb_slow(GF1R_VOICE_CONTROL, loop ? GF1VC_LOOP_ENABLE : 0);
	__gus_unlock();
}

void gus_voice_set_frequency(int voice, uint16_t fc)
{
	__gus_lock();
	__gus_select_voice(voice);
	__gus_outregw(GF1R_FREQUENCY, fc);
	__gus_unlock();
}

void gus_voice_set_volume(int voice, uint16_t vol)
{
	__gus_lock();
	__gus_select_voice(voice);
	__gus_outregw(GF1R_VOLUME, vol);
	__gus_unlock();
}

void gus_voice_set_pan(int voice, uint8_t pan)
{
	__gus_lock();
	__gus_select_voice(voice);
	__gus_outregb(GF1R_BALANCE, pan);
	__gus_unlock();
}
