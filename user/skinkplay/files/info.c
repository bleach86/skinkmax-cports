/*
 * skinkplay: the tracks' lengths, titles and authors, found by a thread
 * of its own at a low priority, the track playing first, then the ones on
 * the screen: AdLib music's by AdPlug's players run without a chip,
 * modules' by libopenmpt. See skinkplay.h.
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

#define _GNU_SOURCE

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

#include <libopenmpt/libopenmpt.h>

#include "skinkplay.h"

/* Modules bigger than this aren't looked at */
#define MOD_MAX (64L << 20)
/* The tracks on the screen, at most */
#define WANT_MAX 256

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static struct track *want_now, *want[WANT_MAX];
static int nwant;

void info_lock(void)
{
	pthread_mutex_lock(&lock);
}

void info_unlock(void)
{
	pthread_mutex_unlock(&lock);
}

void info_want(struct track *now, struct track **list, int n)
{
	if (n > WANT_MAX)
		n = WANT_MAX;
	want_now = now;
	nwant = list ? n : 0;
	if (nwant)
		memcpy(want, list, (size_t)nwant * sizeof(*want));
	pthread_cond_signal(&wake);
}

static char *meta(openmpt_module *m, const char *key)
{
	const char *s = openmpt_module_get_metadata(m, key);
	char *clean = NULL;

	if (s && *s)
		clean = text_clean(s, strlen(s));
	openmpt_free_string(s);
	if (clean && !*clean) {
		free(clean);
		clean = NULL;
	}
	return clean;
}

int mod_info(const char *path, int *length_ms, char **title, char **author)
{
	openmpt_module *m;
	FILE *f = fopen(path, "rb");
	char *buf;
	long size;
	double secs;

	if (!f)
		return -1;
	if (fseek(f, 0, SEEK_END) || (size = ftell(f)) <= 0 ||
	    size > MOD_MAX || fseek(f, 0, SEEK_SET) ||
	    !(buf = malloc((size_t)size))) {
		fclose(f);
		return -1;
	}
	if (fread(buf, 1, (size_t)size, f) != (size_t)size) {
		fclose(f);
		free(buf);
		return -1;
	}
	fclose(f);

	m = openmpt_module_create_from_memory2(
		buf, (size_t)size, openmpt_log_func_silent, NULL,
		openmpt_error_func_ignore, NULL, NULL, NULL, NULL);
	free(buf);
	if (!m)
		return -1;
	/* From the first order to the end, as MikMod plays it */
	openmpt_module_select_subsong(m, 0);
	secs = openmpt_module_get_duration_seconds(m);
	*length_ms = secs > 0 ? (int)(secs * 1000.0) : LENGTH_NONE;
	*title = meta(m, "title");
	*author = meta(m, "artist");
	openmpt_module_destroy(m);
	return 0;
}

/* The first wanted track not yet looked at, or NULL */
static struct track *next_wanted(void)
{
	int i;

	if (want_now && want_now->length_ms == LENGTH_UNKNOWN)
		return want_now;
	for (i = 0; i < nwant; i++)
		if (want[i]->length_ms == LENGTH_UNKNOWN)
			return want[i];
	return NULL;
}

static void *run(void *arg)
{
	(void)arg;
	/* Behind the players and the screen */
	setpriority(PRIO_PROCESS, (id_t)gettid(), 15);

	for (;;) {
		struct track *t;
		char *title = NULL, *author = NULL;
		int length = LENGTH_NONE, ok;

		pthread_mutex_lock(&lock);
		while (!(t = next_wanted()))
			pthread_cond_wait(&wake, &lock);
		pthread_mutex_unlock(&lock);

		if (t->kind == KIND_OPL)
			ok = oplplay_info(t->path, &length, &title, &author);
		else
			ok = mod_info(t->path, &length, &title, &author);

		pthread_mutex_lock(&lock);
		t->length_ms = ok < 0 ? LENGTH_NONE : length;
		t->title = title;
		t->author = author;
		pthread_mutex_unlock(&lock);
	}
	return NULL;
}

void info_start(void)
{
	pthread_attr_t attr;
	pthread_t thread;

	/* libopenmpt and AdPlug's loaders want more stack than musl's
	   threads get */
	pthread_attr_init(&attr);
	pthread_attr_setstacksize(&attr, THREAD_STACK);
	if (pthread_create(&thread, &attr, run, NULL) == 0)
		pthread_detach(thread);
	pthread_attr_destroy(&attr);
}
