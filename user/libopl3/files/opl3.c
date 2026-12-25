/*
 * libopl3: Skink Max's OPL3 through /dev/opl3. See libopl3.h.
 *
 * Copyright (C) 2026 Skink Max. MIT licence: see LICENSE.
 */

#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>

#include "libopl3.h"

static volatile uint8_t *ports;

static pthread_mutex_t lock;
static pthread_once_t lock_once = PTHREAD_ONCE_INIT;

static void lock_init(void)
{
	pthread_mutexattr_t attr;

	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&lock, &attr);
	pthread_mutexattr_destroy(&attr);
}

void opl3_lock(void)
{
	pthread_once(&lock_once, lock_init);
	pthread_mutex_lock(&lock);
}

void opl3_unlock(void)
{
	pthread_mutex_unlock(&lock);
}

/* The clock the waits count: on RISC-V the time CSR, read in a few cycles
   where clock_gettime takes microseconds (longer than the waits it times),
   at the device tree's timebase; elsewhere, or without one, CLOCK_MONOTONIC
   in nanoseconds (clock_hz 0) */
static uint64_t clock_hz;
static uint64_t access_counts = OPL3_ACCESS_NS; /* an access in its counts */
static pthread_once_t clock_once = PTHREAD_ONCE_INIT;

static void clock_init(void)
{
#if defined(__riscv)
	unsigned char b[4];
	FILE *f = fopen("/proc/device-tree/cpus/timebase-frequency", "rb");

	if (!f)
		return;
	if (fread(b, 1, 4, f) == 4)
		clock_hz = (uint64_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3];
	fclose(f);
	/* Rounded up: an access takes at least the bus cycle */
	if (clock_hz)
		access_counts =
			(OPL3_ACCESS_NS * clock_hz + 999999999u) / 1000000000u;
#endif
}

static inline uint64_t now(void)
{
	struct timespec t;

#if defined(__riscv)
	if (clock_hz) {
		uint64_t v;

		__asm__ volatile("rdtime %0" : "=r"(v));
		return v;
	}
#endif
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

static void wait_until(uint64_t end)
{
	while (now() < end)
		;
}

int opl3_open(void)
{
	void *p;
	int fd;

	pthread_once(&clock_once, clock_init);
	if (ports)
		return 0;
	fd = open("/dev/opl3", O_RDWR | O_CLOEXEC);
	if (fd < 0)
		return -1;
	p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (p == MAP_FAILED) {
		int e = errno;

		close(fd);
		errno = e;
		return -1;
	}
	/* The mapping keeps the chip until it's unmapped */
	close(fd);
	ports = p;
	return 0;
}

void opl3_close(void)
{
	volatile uint8_t *p = ports;

	if (!p)
		return;
	opl3_lock();
	ports = NULL;
	opl3_unlock();
	munmap((void *)p, 4096);
}

int opl3_is_open(void)
{
	return ports != NULL;
}

void opl3_wait(unsigned accesses)
{
	if (accesses)
		wait_until(now() + accesses * access_counts);
}

unsigned opl3_in(unsigned port)
{
	uint64_t start = now();
	unsigned value;

	if (!ports)
		return 0xff;
	value = ports[port & 3];
	wait_until(start + access_counts);
	return value;
}

void opl3_out(unsigned port, unsigned value)
{
	uint64_t start = now();

	if (!ports)
		return;
	ports[port & 3] = (uint8_t)value;
	wait_until(start + access_counts);
}

void opl3_write(unsigned reg, unsigned value, unsigned addr_wait,
		unsigned data_wait)
{
	unsigned bank = (reg >> 8) & 1;

	if (!ports)
		return;
	opl3_lock();
	opl3_out(bank * 2, reg & 0xff);
	opl3_wait(addr_wait);
	opl3_out(bank * 2 + 1, value);
	opl3_wait(data_wait);
	opl3_unlock();
}
