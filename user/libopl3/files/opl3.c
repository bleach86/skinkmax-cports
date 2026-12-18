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

int opl3_open(void)
{
	void *p;
	int fd;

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

static int64_t now_ns(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static void wait_until(int64_t end)
{
	while (now_ns() < end)
		;
}

void opl3_wait(unsigned accesses)
{
	if (accesses)
		wait_until(now_ns() + (int64_t)accesses * OPL3_ACCESS_NS);
}

unsigned opl3_in(unsigned port)
{
	int64_t start = now_ns();
	unsigned value;

	if (!ports)
		return 0xff;
	value = ports[port & 3];
	wait_until(start + OPL3_ACCESS_NS);
	return value;
}

void opl3_out(unsigned port, unsigned value)
{
	int64_t start = now_ns();

	if (!ports)
		return;
	ports[port & 3] = (uint8_t)value;
	wait_until(start + OPL3_ACCESS_NS);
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
