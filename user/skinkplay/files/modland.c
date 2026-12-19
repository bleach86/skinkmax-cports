/*
 * skinkplay: modland, ftp.modland.com's huge collection of music, the
 * part of it the GUS and the OPL3 play. Its list of every file
 * (allmods.zip, a line a file: size, tab, path) is fetched, cut down to
 * those files and kept in ~/.cache/skinkplay, fetched again when a week
 * old; a file picked is downloaded into ~/Music/modland, under the same
 * path, with the files its folder has that the music needs (Ken's
 * insts.dat, Sierra's patch.003 ...). A thread of its own does it all, on
 * the one connection, which the board takes seconds to set up.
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

#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <curl/curl.h>
#include <zlib.h>

#include "skinkplay.h"

#define LIST_URL "https://modland.com/allmods.zip"
#define FILES_URL "https://modland.com/pub/modules/"
/* The list fetched again after this long */
#define LIST_AGE (7 * 24 * 60 * 60)
/* The folder of AdLib music, where AdPlug plays the files */
#define ADLIB "Ad Lib/"

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static int started, want_list;

/* The list */
static int state = ML_IDLE;
static char state_err[256];
static struct ml_entry *entries;
static int nentries;
static const char **formats;
static int nformats;

/* What's being fetched, and how far it's got */
static long got, total;
static struct ml_entry *job, *fetching;
static unsigned job_gen;

/* The last download's end */
static int result;
static struct ml_entry *result_entry;
static int result_network;
static char result_err[256];

static CURL *curl;

/* ----------------------------------------------------------- folders */

static char *home_path(const char *env, const char *fallback,
                       const char *sub)
{
	const char *base = getenv(env), *home = getenv("HOME");
	char *path;

	if (base && *base) {
		if (asprintf(&path, "%s/%s", base, sub) < 0)
			return NULL;
	} else if (home && *home) {
		if (asprintf(&path, "%s/%s/%s", home, fallback, sub) < 0)
			return NULL;
	} else
		return NULL;
	return path;
}

/* Every folder of path's, made if missing */
static int make_dirs(const char *path)
{
	char *p = strdup(path), *s;

	if (!p)
		return -1;
	for (s = strchr(p + 1, '/'); s; s = strchr(s + 1, '/')) {
		*s = 0;
		if (mkdir(p, 0755) < 0 && errno != EEXIST) {
			free(p);
			return -1;
		}
		*s = '/';
	}
	free(p);
	return 0;
}

char *modland_local(const struct ml_entry *e)
{
	const char *home = getenv("HOME");
	char *path;

	if (!home || !*home ||
	    asprintf(&path, "%s/Music/modland/%s", home, e->path) < 0)
		return NULL;
	return path;
}

/* ----------------------------------------------------------- fetching */

static size_t write_file(char *data, size_t size, size_t n, void *f)
{
	return fwrite(data, size, n, f);
}

static int progress(void *gen, curl_off_t dltotal, curl_off_t dlnow,
                    curl_off_t ultotal, curl_off_t ulnow)
{
	int stop;

	(void)ultotal;
	(void)ulnow;
	pthread_mutex_lock(&lock);
	got = (long)dlnow;
	total = (long)dltotal;
	/* Given up for another */
	stop = job_gen != (unsigned)(uintptr_t)gen;
	pthread_mutex_unlock(&lock);
	return stop;
}

/* url into path (by way of path.part): 0, or -1 with err, and *network
   if it wasn't the file's fault */
static int fetch(const char *url, const char *path, unsigned gen,
                 int *network, char *err, size_t n)
{
	char *part;
	FILE *f;
	CURLcode r;

	*network = 0;
	if (!curl && !(curl = curl_easy_init())) {
		snprintf(err, n, "No connection");
		return -1;
	}
	if (make_dirs(path) < 0 || asprintf(&part, "%s.part", path) < 0) {
		snprintf(err, n, "%s", strerror(errno));
		return -1;
	}
	if (!(f = fopen(part, "wb"))) {
		snprintf(err, n, "%s", strerror(errno));
		free(part);
		return -1;
	}
	curl_easy_reset(curl);
	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "skinkplay/1.0");
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 30L);
	curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 100L);
	curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_file);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, f);
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progress);
	curl_easy_setopt(curl, CURLOPT_XFERINFODATA, (void *)(uintptr_t)gen);
	r = curl_easy_perform(curl);
	if (fclose(f) != 0 && r == CURLE_OK) {
		snprintf(err, n, "%s", strerror(errno));
		unlink(part);
		free(part);
		return -1;
	}
	if (r != CURLE_OK) {
		long code = 0;

		curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
		if (r == CURLE_HTTP_RETURNED_ERROR)
			snprintf(err, n, "Modland has no such file (%ld)", code);
		else if (r == CURLE_ABORTED_BY_CALLBACK)
			snprintf(err, n, "Given up");
		else {
			snprintf(err, n, "%s", curl_easy_strerror(r));
			*network = 1;
		}
		unlink(part);
		free(part);
		return -1;
	}
	if (rename(part, path) < 0) {
		snprintf(err, n, "%s", strerror(errno));
		unlink(part);
		free(part);
		return -1;
	}
	free(part);
	return 0;
}

/* A path under modland's modules, as a URL */
static char *file_url(const char *path)
{
	char *url, *seg;
	const char *s = path;
	size_t len = strlen(FILES_URL) + 1;

	url = malloc(len);
	if (!url)
		return NULL;
	strcpy(url, FILES_URL);
	while (*s) {
		const char *end = strchrnul(s, '/');
		char *more;

		seg = curl_easy_escape(curl, s, (int)(end - s));
		if (!seg) {
			free(url);
			return NULL;
		}
		len += strlen(seg) + 1;
		more = realloc(url, len);
		if (!more) {
			curl_free(seg);
			free(url);
			return NULL;
		}
		url = more;
		strcat(url, seg);
		if (*end)
			strcat(url, "/");
		curl_free(seg);
		s = *end ? end + 1 : end;
	}
	return url;
}

/* ---------------------------------------------------------- the list */

/* allmods.zip's one file, allmods.txt, inflated as it's read; the files
   the chips play, and the AdLib folders' others, written to out as kind,
   size and path */
static int cut_list(const char *zip, const char *out, char *err, size_t n)
{
	/* Off the thread's stack, which musl keeps small */
	static unsigned char in[65536], buf[65536 + 4096];
	unsigned char head[30];
	size_t have = 0;
	z_stream z;
	FILE *f = fopen(zip, "rb"), *o;
	int r = Z_OK, kept = 0;

	if (!f) {
		snprintf(err, n, "%s", strerror(errno));
		return -1;
	}
	if (fread(head, 1, sizeof(head), f) != sizeof(head) ||
	    memcmp(head, "PK\3\4", 4) || (head[8] | head[9] << 8) != 8 ||
	    fseek(f, 30L + (head[26] | head[27] << 8) + (head[28] | head[29] << 8),
	          SEEK_SET)) {
		fclose(f);
		snprintf(err, n, "Modland's list isn't as expected");
		return -1;
	}
	if (!(o = fopen(out, "w"))) {
		snprintf(err, n, "%s", strerror(errno));
		fclose(f);
		return -1;
	}
	memset(&z, 0, sizeof(z));
	inflateInit2(&z, -15);
	while (r == Z_OK) {
		unsigned char *line, *nl;

		if (!z.avail_in) {
			z.avail_in = (unsigned)fread(in, 1, sizeof(in), f);
			z.next_in = in;
			if (!z.avail_in)
				break;
		}
		z.next_out = buf + have;
		z.avail_out = (unsigned)(sizeof(buf) - have);
		r = inflate(&z, Z_NO_FLUSH);
		if (r != Z_OK && r != Z_STREAM_END)
			break;
		have = (size_t)(z.next_out - buf);

		/* Each whole line */
		line = buf;
		while ((nl = memchr(line, '\n', have - (size_t)(line - buf)))) {
			char *tab, *path, *base;
			int adlib, kind;

			*nl = 0;
			if (nl > line && nl[-1] == '\r')
				nl[-1] = 0;
			if ((tab = strchr((char *)line, '\t'))) {
				path = tab + 1;
				base = strrchr(path, '/');
				base = base ? base + 1 : path;
				adlib = !strncmp(path, ADLIB, strlen(ADLIB));
				kind = library_kind_name(base, adlib);
				if (kind || adlib) {
					*tab = 0;
					fprintf(o, "%d\t%s\t%s\n", kind, (char *)line, path);
					kept++;
				}
			}
			line = nl + 1;
		}
		have -= (size_t)(line - buf);
		memmove(buf, line, have);
		if (have == sizeof(buf)) /* a line too long: dropped */
			have = 0;
	}
	inflateEnd(&z);
	fclose(f);
	if (fclose(o) != 0 || r != Z_STREAM_END || !kept) {
		snprintf(err, n, "Modland's list didn't unpack");
		unlink(out);
		return -1;
	}
	return 0;
}

static int format_order(const void *a, const void *b)
{
	return text_compare(*(const char *const *)a, *(const char *const *)b);
}

/* The folder a path is listed under: the format's, or the AdLib
   format's */
static size_t format_len(const char *path)
{
	const char *s = strchr(path, '/');

	if (s && !strncmp(path, ADLIB, strlen(ADLIB)))
		s = strchr(s + 1, '/');
	return s ? (size_t)(s - path) : strlen(path);
}

/* The cut list read: 0, or -1 */
static int load_list(const char *file, char *err, size_t n)
{
	FILE *f = fopen(file, "rb");
	char *text, *lower, *s;
	long size;
	int count = 0, i;

	if (!f) {
		snprintf(err, n, "%s", strerror(errno));
		return -1;
	}
	if (fseek(f, 0, SEEK_END) || (size = ftell(f)) <= 0 ||
	    fseek(f, 0, SEEK_SET) || !(text = malloc((size_t)size + 1))) {
		fclose(f);
		snprintf(err, n, "Modland's list can't be read");
		return -1;
	}
	if (fread(text, 1, (size_t)size, f) != (size_t)size) {
		fclose(f);
		free(text);
		snprintf(err, n, "Modland's list can't be read");
		return -1;
	}
	fclose(f);
	text[size] = 0;
	for (s = text; *s; s++)
		if (*s == '\n')
			count++;
	entries = calloc((size_t)count + 1, sizeof(*entries));
	lower = malloc((size_t)size + 1);
	if (!entries || !lower) {
		free(text);
		free(lower);
		free(entries);
		entries = NULL;
		snprintf(err, n, "Not enough memory for modland's list");
		return -1;
	}
	for (i = 0; i <= size; i++)
		lower[i] = (char)tolower((unsigned char)text[i]);

	for (s = text; *s;) {
		char *nl = strchr(s, '\n'), *t1, *t2;
		struct ml_entry *e = &entries[nentries];

		if (!nl)
			break;
		*nl = 0;
		t1 = strchr(s, '\t');
		t2 = t1 ? strchr(t1 + 1, '\t') : NULL;
		if (t2) {
			e->kind = atoi(s);
			e->size = (unsigned)strtoul(t1 + 1, NULL, 10);
			e->path = t2 + 1;
			e->lower = lower + (e->path - text);
			lower[nl - text] = 0;
			nentries++;
		}
		s = nl + 1;
	}

	/* The formats: the list is in path order, so each one's files come
	   together; numbered as they come, then in name order, those with
	   nothing playable left out */
	{
		const char **seen = calloc((size_t)nentries + 1, sizeof(*seen));
		int *playable = calloc((size_t)nentries + 1, sizeof(*playable));
		int *map = calloc((size_t)nentries + 1, sizeof(*map));
		const char *last = NULL;
		size_t last_len = 0;
		int nseen = 0;

		if (!seen || !playable || !map) {
			free(seen);
			free(playable);
			free(map);
			snprintf(err, n, "Not enough memory for modland's list");
			return -1;
		}
		for (i = 0; i < nentries; i++) {
			struct ml_entry *e = &entries[i];
			size_t len = format_len(e->path);

			if (!last || len != last_len || strncmp(e->path, last, len)) {
				int k;

				/* Seen before, out of order: rare */
				for (k = 0; k < nseen; k++)
					if (strlen(seen[k]) == len &&
					    !strncmp(seen[k], e->path, len))
						break;
				if (k == nseen)
					seen[nseen++] = strndup(e->path, len);
				e->format = k;
				last = e->path;
				last_len = len;
			} else
				e->format = entries[i - 1].format;
			if (e->kind)
				playable[e->format] = 1;
		}
		formats = calloc((size_t)nseen + 1, sizeof(*formats));
		if (!formats) {
			snprintf(err, n, "Not enough memory for modland's list");
			return -1;
		}
		for (i = 0; i < nseen; i++)
			if (playable[i])
				formats[nformats++] = seen[i];
		qsort(formats, (size_t)nformats, sizeof(*formats), format_order);
		for (i = 0; i < nseen; i++) {
			int k;

			map[i] = -1;
			for (k = 0; playable[i] && k < nformats; k++)
				if (formats[k] == seen[i])
					map[i] = k;
		}
		for (i = 0; i < nentries; i++)
			entries[i].format = map[entries[i].format];
		free(seen);
		free(playable);
		free(map);
	}
	return 0;
}

/* The list: the cached one, fetched again first if old or missing */
static void get_list(void)
{
	char *cache = home_path("XDG_CACHE_HOME", ".cache", "skinkplay/modland"),
	     *zip = NULL, *cut = NULL, err[256] = "";
	struct stat st;
	int have, network, ok;

	if (!cache || asprintf(&zip, "%s.zip", cache) < 0 ||
	    asprintf(&cut, "%s.cut", cache) < 0) {
		snprintf(err, sizeof(err), "No home folder");
		goto out;
	}
	have = stat(cache, &st) == 0 && st.st_size > 0;
	if (!have || time(NULL) - st.st_mtime > LIST_AGE) {
		pthread_mutex_lock(&lock);
		unsigned gen = job_gen;
		pthread_mutex_unlock(&lock);
		ok = fetch(LIST_URL, zip, gen, &network, err, sizeof(err)) == 0 &&
		     cut_list(zip, cut, err, sizeof(err)) == 0 &&
		     rename(cut, cache) == 0;
		unlink(zip);
		/* No list to be had: the old one, if there is one */
		if (!ok && !have)
			goto out;
	}
	pthread_mutex_lock(&lock);
	total = 0;
	pthread_mutex_unlock(&lock);
	if (load_list(cache, err, sizeof(err)) == 0)
		*err = 0;
out:
	free(cache);
	free(zip);
	free(cut);
	pthread_mutex_lock(&lock);
	if (*err) {
		state = ML_FAILED;
		snprintf(state_err, sizeof(state_err), "%s", err);
	} else
		state = ML_READY;
	want_list = 0;
	pthread_mutex_unlock(&lock);
}

/* ---------------------------------------------------------- downloads */

/* e, and the files its folder has that the music needs */
static void download(struct ml_entry *e, unsigned gen)
{
	char *path = modland_local(e), *url = NULL, err[256] = "";
	const char *slash = strrchr(e->path, '/');
	size_t dirlen = slash ? (size_t)(slash - e->path + 1) : 0;
	struct stat st;
	int network = 0, ok = -1, i;

	if (!path) {
		snprintf(err, sizeof(err), "No home folder");
		goto out;
	}
	for (i = 0; i < nentries; i++) {
		struct ml_entry *c = &entries[i];
		char *cpath, *curl_;

		if (c->kind || strncmp(c->path, e->path, dirlen) ||
		    strchr(c->path + dirlen, '/') || !(cpath = modland_local(c)))
			continue;
		if (stat(cpath, &st) != 0 && (curl_ = file_url(c->path))) {
			if (fetch(curl_, cpath, gen, &network, err, sizeof(err)) < 0 &&
			    network) {
				free(curl_);
				free(cpath);
				goto out;
			}
			free(curl_);
		}
		free(cpath);
	}
	if (stat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0)
		ok = 0;
	else if ((url = file_url(e->path)))
		ok = fetch(url, path, gen, &network, err, sizeof(err));
	else
		snprintf(err, sizeof(err), "Not enough memory");
out:
	free(path);
	free(url);
	pthread_mutex_lock(&lock);
	if (gen == job_gen) {
		result = ok == 0 ? 1 : -1;
		result_entry = e;
		result_network = network;
		snprintf(result_err, sizeof(result_err), "%s", err);
	}
	fetching = NULL;
	pthread_mutex_unlock(&lock);
}

static void *run(void *arg)
{
	(void)arg;
	curl = curl_easy_init();
	for (;;) {
		struct ml_entry *e;
		unsigned gen;

		pthread_mutex_lock(&lock);
		while (!want_list && !job)
			pthread_cond_wait(&wake, &lock);
		if (want_list) {
			pthread_mutex_unlock(&lock);
			get_list();
			continue;
		}
		e = job;
		gen = job_gen;
		job = NULL;
		fetching = e;
		got = total = 0;
		pthread_mutex_unlock(&lock);
		download(e, gen);
	}
	return NULL;
}

/* ------------------------------------------------------------- calls */

void modland_open(void)
{
	pthread_t thread;

	pthread_mutex_lock(&lock);
	if (state == ML_IDLE || state == ML_FAILED) {
		state = ML_LOADING;
		got = total = 0;
		want_list = 1;
		pthread_cond_signal(&wake);
	}
	pthread_mutex_unlock(&lock);
	if (!started) {
		curl_global_init(CURL_GLOBAL_DEFAULT);
		/* AdPlug's extensions, gathered here before the thread asks */
		oplplay_has_extension(".rad");
		pthread_attr_t attr;

		/* TLS and inflating want more stack than musl's threads get */
		pthread_attr_init(&attr);
		pthread_attr_setstacksize(&attr, THREAD_STACK);
		if (pthread_create(&thread, &attr, run, NULL) == 0) {
			pthread_detach(thread);
			started = 1;
		}
		pthread_attr_destroy(&attr);
	}
}

int modland_state(long *done, long *all, char *err, size_t n)
{
	int s;

	pthread_mutex_lock(&lock);
	s = state;
	*done = got;
	*all = total;
	snprintf(err, n, "%s", state_err);
	pthread_mutex_unlock(&lock);
	return s;
}

struct ml_entry *modland_entries(int *n)
{
	*n = nentries;
	return entries;
}

const char *const *modland_formats(int *n)
{
	*n = nformats;
	return formats;
}

const char *modland_format_name(int format)
{
	const char *f = formats[format];

	/* The AdLib formats by their own names */
	return strncmp(f, ADLIB, strlen(ADLIB)) ? f : f + strlen(ADLIB);
}

void modland_fetch(struct ml_entry *e)
{
	pthread_mutex_lock(&lock);
	job = e;
	job_gen++;
	result = 0;
	pthread_cond_signal(&wake);
	pthread_mutex_unlock(&lock);
}

struct ml_entry *modland_fetching(long *done, long *all)
{
	struct ml_entry *e;

	pthread_mutex_lock(&lock);
	e = job ? job : fetching;
	*done = e == fetching ? got : 0;
	*all = e == fetching ? total : 0;
	pthread_mutex_unlock(&lock);
	return e;
}

int modland_done(struct ml_entry **e, int *network, char *err, size_t n)
{
	int r;

	pthread_mutex_lock(&lock);
	r = result;
	*e = result_entry;
	*network = result_network;
	snprintf(err, n, "%s", result_err);
	result = 0;
	pthread_mutex_unlock(&lock);
	return r;
}
