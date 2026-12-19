/*
 * skinkplay: the screen, the keys and the playing. The music folders on
 * the left, the tracks of the one picked on the right, what's playing at
 * the bottom with the keys under it. Enter plays the tracks from the one
 * picked on, through to the end of the list.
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
#define NCURSES_WIDECHAR 1

#include <ctype.h>
#include <errno.h>
#include <langinfo.h>
#include <locale.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

#include <curses.h>

#include "skinkplay.h"

/* The smallest screen it draws on */
#define MIN_W 40
#define MIN_H 10
/* How long a message stays, in ms */
#define MESSAGE_MS 5000
/* A song with no end of its own (AdPlug's that loop) moves on after
   this; one that plays on past the length found, after that and this */
#define ENDLESS_MS (10 * 60 * 1000)
#define OVERRUN_MS (30 * 1000)

enum { PAIR_BAR = 1, PAIR_ACCENT, PAIR_SEL, PAIR_SEL_IDLE, PAIR_PLAYING,
       PAIR_DIM, PAIR_ERROR };

enum { REPEAT_OFF, REPEAT_ALL, REPEAT_ONE };
static const char *const repeat_names[] = {"off", "all", "one"};

static struct library lib;
static int utf8;
static volatile sig_atomic_t quit;

/* The panes */
static int focus; /* 0 the folders, 1 the tracks */
static int fsel, ftop, tsel, ttop;
static struct track **view; /* the tracks pane's */
static int nview;

/* Searching: the query, whether it's being typed */
static wchar_t query[64];
static int nquery, searching, editing;

/* The list playing, in the order it plays: tracks, or modland's files,
   each downloaded as it's come to (pending, its place, meanwhile) */
struct item {
	struct track *t;
	struct ml_entry *e;
};
static struct item *queue;
static int *order;
static int nqueue, qpos = -1, pending = -1;

/* The screen's two halves: the library's, or modland's */
static int mode;
/* Modland's: the formats (0, all of them), the files found */
static int ml_ready, ml_fsel, ml_ftop, ml_tsel, ml_ttop;
static int *ml_res, ml_nres, ml_all, *ml_count;
/* A search to run when the typing stops; the last run */
static long long ml_due;
static char ml_lastq[160];
static int ml_lastf = -1;
#define ML_SEARCH_MS 300

/* What's playing */
static struct track *now;
static struct playing playing;
static int paused;
static long long started_ms, paused_ms, pause_from_ms;

/* The settings */
static int volume = 80, shuffle, repeat;

static char message[256];
static long long message_until;

/* The screen wants drawing; when it last was */
static int dirty = 1;
static long long drawn_ms;

/* ------------------------------------------------------------- helpers */

static long long now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(message, sizeof(message), fmt, ap);
	va_end(ap);
	message_until = now_ms() + MESSAGE_MS;
}

static int elapsed_ms(void)
{
	long long t;

	if (!now)
		return 0;
	t = (paused ? pause_from_ms : now_ms()) - started_ms - paused_ms;
	return t < 0 ? 0 : (int)t;
}

static void format_time(char *buf, size_t n, int ms)
{
	int s = ms / 1000;

	if (s >= 3600)
		snprintf(buf, n, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
	else
		snprintf(buf, n, "%d:%02d", s / 60, s % 60);
}

/* One character of s: its width on the screen, its length in bytes */
static size_t next_char(const char *s, wchar_t *wc, int *width)
{
	mbstate_t st;
	size_t len;

	memset(&st, 0, sizeof(st));
	len = mbrtowc(wc, s, MB_CUR_MAX, &st);
	if (len == (size_t)-1 || len == (size_t)-2) {
		*wc = L'?';
		len = 1;
	}
	if ((*width = wcwidth(*wc)) < 0) {
		*wc = L'?';
		*width = 1;
	}
	return len ? len : 1;
}

static int text_width(const char *s)
{
	int w = 0, cw;
	wchar_t wc;

	while (*s) {
		s += next_char(s, &wc, &cw);
		w += cw;
	}
	return w;
}

/* s at y, x, cut to width: the width drawn */
static int put(int y, int x, int width, const char *s)
{
	int used = 0, cw;
	wchar_t wc;

	move(y, x);
	while (*s) {
		size_t len = next_char(s, &wc, &cw);

		if (used + cw > width)
			break;
		addnwstr(&wc, 1);
		used += cw;
		s += len;
	}
	return used;
}

/* A glyph, or its stand-in where the screen isn't UTF-8 */
static void glyph(const wchar_t *w, const char *ascii)
{
	if (utf8)
		addwstr(w);
	else
		addstr(ascii);
}

static void fill(int y, int x, int width)
{
	if (width > 0)
		mvhline(y, x, ' ', width);
}

/* --------------------------------------------------------- settings */

static char *settings_path(int make_dir)
{
	const char *xdg = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
	char *dir, *path;

	if (xdg && *xdg) {
		if (asprintf(&dir, "%s/skinkplay", xdg) < 0)
			return NULL;
	} else if (home && *home) {
		if (asprintf(&dir, "%s/.config/skinkplay", home) < 0)
			return NULL;
		if (make_dir) {
			char *config;

			if (asprintf(&config, "%s/.config", home) >= 0) {
				mkdir(config, 0755);
				free(config);
			}
		}
	} else
		return NULL;
	if (make_dir)
		mkdir(dir, 0755);
	if (asprintf(&path, "%s/settings", dir) < 0)
		path = NULL;
	free(dir);
	return path;
}

static void settings_load(void)
{
	char *path = settings_path(0), line[64];
	FILE *f = path ? fopen(path, "r") : NULL;
	int v;

	free(path);
	if (!f)
		return;
	while (fgets(line, sizeof(line), f)) {
		if (sscanf(line, "volume=%d", &v) == 1 && v >= 0 && v <= 100)
			volume = v;
		else if (sscanf(line, "shuffle=%d", &v) == 1)
			shuffle = !!v;
		else if (sscanf(line, "repeat=%d", &v) == 1 && v >= 0 && v <= 2)
			repeat = v;
	}
	fclose(f);
}

static void settings_save(void)
{
	char *path = settings_path(1);
	FILE *f = path ? fopen(path, "w") : NULL;

	free(path);
	if (!f)
		return;
	fprintf(f, "volume=%d\nshuffle=%d\nrepeat=%d\n", volume, shuffle, repeat);
	fclose(f);
}

/* ---------------------------------------------------------- the view */

static void ml_search(void);

static void search_update(void)
{
	char q[sizeof(query) * 2];
	int i;

	if (mode) {
		ml_due = now_ms() + ML_SEARCH_MS;
		return;
	}

	wcstombs(q, query, sizeof(q));
	q[sizeof(q) - 1] = 0;
	nview = 0;
	for (i = 0; i < lib.nall; i++) {
		struct track *t = lib.all[i];

		if (!*q || text_contains(t->name, q) ||
		    text_contains(lib.folders[t->folder].name, q) ||
		    text_contains(t->title, q) || text_contains(t->author, q))
			view[nview++] = t;
	}
	tsel = ttop = 0;
}

static void folder_view(void)
{
	struct folder *f = &lib.folders[fsel];

	memcpy(view, f->tracks, (size_t)f->n * sizeof(*view));
	nview = f->n;
}

static void search_end(void)
{
	searching = editing = 0;
	nquery = 0;
	query[0] = 0;
	if (mode) {
		ml_due = 0;
		if (ml_ready)
			ml_search();
		return;
	}
	if (lib.n)
		folder_view();
	tsel = ttop = 0;
}

/* ------------------------------------------------------------ modland */

/* The files of the format picked with every word of the query in their
   path; only those of the last search looked at when the query just
   grew */
static void ml_search(void)
{
	char q[sizeof(query) * 2], *words[16], *w;
	int nwords = 0, i, n, narrow;
	struct ml_entry *all = modland_entries(&n);

	ml_due = 0;
	if (!ml_ready)
		return;
	wcstombs(q, query, sizeof(q));
	q[sizeof(q) - 1] = 0;
	for (i = 0; q[i]; i++)
		q[i] = (char)tolower((unsigned char)q[i]);
	narrow = ml_lastf == ml_fsel && *ml_lastq &&
	         !strncmp(q, ml_lastq, strlen(ml_lastq));
	snprintf(ml_lastq, sizeof(ml_lastq), "%s", q);
	ml_lastf = ml_fsel;
	for (w = strtok(q, " "); w && nwords < 16; w = strtok(NULL, " "))
		words[nwords++] = w;

	if (narrow) {
		int k = 0;

		for (i = 0; i < ml_nres; i++) {
			struct ml_entry *e = &all[ml_res[i]];
			int j;

			for (j = 0; j < nwords && strstr(e->lower, words[j]); j++) {
			}
			if (j == nwords)
				ml_res[k++] = ml_res[i];
		}
		ml_nres = k;
	} else {
		ml_nres = 0;
		for (i = 0; i < n; i++) {
			struct ml_entry *e = &all[i];
			int j;

			if (!e->kind || (ml_fsel && e->format != ml_fsel - 1))
				continue;
			for (j = 0; j < nwords && strstr(e->lower, words[j]); j++) {
			}
			if (j == nwords)
				ml_res[ml_nres++] = i;
		}
	}
	ml_tsel = ml_ttop = 0;
}

/* Modland's list, once it's come */
static void ml_start(void)
{
	struct ml_entry *all;
	int n, nf, i;

	all = modland_entries(&n);
	modland_formats(&nf);
	ml_res = malloc(((size_t)n + 1) * sizeof(*ml_res));
	ml_count = calloc((size_t)nf + 1, sizeof(*ml_count));
	if (!ml_res || !ml_count)
		return;
	for (i = 0; i < n; i++)
		if (all[i].kind && all[i].format >= 0) {
			ml_count[all[i].format]++;
			ml_all++;
		}
	ml_ready = 1;
	ml_lastf = -1;
	ml_search();
}

/* A file's name to show: its own, without its extension */
static void ml_name(const struct ml_entry *e, char *buf, size_t n)
{
	const char *base = strrchr(e->path, '/'), *dot;

	base = base ? base + 1 : e->path;
	dot = strrchr(base, '.');
	snprintf(buf, n, "%.*s", (int)(dot && dot != base ? dot - base : (long)strlen(base)),
	         base);
}

/* Its folder under its format's: the artist's, mostly */
static void ml_artist(const struct ml_entry *e, char *buf, size_t n)
{
	const char *const *formats;
	const char *s = e->path, *end = strrchr(e->path, '/');
	int nf;

	formats = modland_formats(&nf);
	if (e->format >= 0)
		s += strlen(formats[e->format]) + 1;
	if (!end || end < s)
		*buf = 0;
	else
		snprintf(buf, n, "%.*s", (int)(end - s), s);
}

static void format_size(char *buf, size_t n, unsigned size)
{
	if (size < 1024 * 1024)
		snprintf(buf, n, "%uK", (size + 1023) / 1024);
	else
		snprintf(buf, n, "%.1fM", size / (1024.0 * 1024.0));
}

/* ------------------------------------------------------------ playing */

static void shuffle_order(int keep)
{
	int i;

	for (i = 0; i < nqueue; i++)
		order[i] = i;
	if (!shuffle)
		return;
	for (i = nqueue - 1; i > 0; i--) {
		int j = rand() % (i + 1), t = order[i];

		order[i] = order[j];
		order[j] = t;
	}
	/* The track playing, or the one picked, first */
	for (i = 0; i < nqueue; i++)
		if (order[i] == keep) {
			order[i] = order[0];
			order[0] = keep;
			break;
		}
}

static void stop_all(void)
{
	gusplay_close();
	oplplay_close();
	now = NULL;
	paused = 0;
	qpos = -1;
	pending = -1;
}

/* order[pos] playing, or downloading to play (pending): 0, or -1 with
   the reason said */
static int play_at(int pos)
{
	struct item *it = &queue[order[pos]];
	struct track *t;
	char err[200];
	int ok;

	if (!it->t && it->e)
		it->t = it->e->local;
	if (!(t = it->t)) {
		if (it->e->failed)
			return -1;
		gusplay_stop();
		oplplay_stop();
		now = NULL;
		paused = 0;
		qpos = pending = pos;
		modland_fetch(it->e);
		return 0;
	}
	pending = -1;

	if (t->kind == KIND_GUS) {
		oplplay_close();
		ok = gusplay_start(t->path, &playing, err, sizeof(err));
	} else {
		gusplay_close();
		ok = oplplay_start(t->path, &playing, err, sizeof(err));
	}
	if (ok < 0) {
		t->failed = 1;
		if (it->e)
			it->e->failed = 1;
		say("%s: %s", t->name, err);
		return -1;
	}
	t->failed = 0;
	now = t;
	qpos = pos;
	paused = 0;
	started_ms = now_ms();
	paused_ms = 0;
	return 0;
}

/* The next (dir 1) or previous (-1) track that plays; at the list's
   end, round again or stop, as repeat says */
static void step(int dir)
{
	int pos = qpos, tries;

	for (tries = 0; tries < nqueue; tries++) {
		pos += dir;
		if (pos >= nqueue || pos < 0) {
			if (repeat == REPEAT_OFF && dir > 0) {
				stop_all();
				return;
			}
			pos = pos < 0 ? nqueue - 1 : 0;
		}
		if (play_at(pos) == 0)
			return;
	}
	stop_all();
}

/* A list of n playing from index i: the view's, or modland's files
   found */
static void play_list(int n, int i)
{
	struct item *q;
	int *o, k;

	if (!n)
		return;
	q = realloc(queue, (size_t)n * sizeof(*q));
	if (!q)
		return;
	queue = q;
	o = realloc(order, (size_t)n * sizeof(*o));
	if (!o)
		return;
	order = o;
	if (mode) {
		struct ml_entry *all = modland_entries(&k);

		for (k = 0; k < n; k++) {
			queue[k].e = &all[ml_res[k]];
			queue[k].t = queue[k].e->local;
		}
	} else
		for (k = 0; k < n; k++) {
			queue[k].t = view[k];
			queue[k].e = NULL;
		}
	nqueue = n;
	shuffle_order(i);
	if (play_at(shuffle ? 0 : i) < 0) {
		qpos = shuffle ? 0 : i;
		step(1);
	}
}

static void play_picked(void)
{
	if (mode)
		play_list(ml_nres, ml_tsel);
	else
		play_list(nview, tsel);
}

/* A file downloaded: its track, in the library if it's under its top */
static struct track *ml_attach(struct ml_entry *e)
{
	const char *selected = lib.n ? lib.folders[fsel].name : NULL;
	char *path = modland_local(e);
	struct track *t;
	int i;

	if (!path)
		return NULL;
	if ((t = library_add(&lib, path))) {
		struct track **more = realloc(view, ((size_t)lib.nall + 1) * sizeof(*more));

		if (more)
			view = more;
		for (i = 0; i < lib.n; i++)
			if (lib.folders[i].name == selected)
				fsel = i;
		if (!searching || mode)
			folder_view();
		else
			search_update();
	} else
		t = library_track(path);
	free(path);
	e->local = t;
	return t;
}

/* A download's end: the file played if it's the one waited for. Whether
   there was one */
static int ml_downloaded(void)
{
	struct ml_entry *e;
	char err[256];
	int network, r = modland_done(&e, &network, err, sizeof(err)), pos;
	char name[160];

	if (!r)
		return 0;
	if (r > 0 && !e->local && !ml_attach(e)) {
		e->failed = 1;
		r = -1;
		network = 0;
		snprintf(err, sizeof(err), "not music the chips play");
	}
	if (pending < 0 || queue[order[pending]].e != e)
		return 1;
	pos = pending;
	pending = -1;
	if (r > 0) {
		if (play_at(pos) < 0) {
			qpos = pos;
			step(1);
		}
		return 1;
	}
	ml_name(e, name, sizeof(name));
	say("%s: %s", name, err);
	if (network) {
		qpos = -1;
		return 1;
	}
	e->failed = 1;
	qpos = pos;
	step(1);
	return 1;
}

static void pause_toggle(void)
{
	if (!now)
		return;
	paused = !paused;
	if (paused)
		pause_from_ms = now_ms();
	else
		paused_ms += now_ms() - pause_from_ms;
	if (now->kind == KIND_GUS)
		gusplay_pause(paused);
	else
		oplplay_pause(paused);
}

static void set_volume(int v)
{
	volume = v < 0 ? 0 : v > 100 ? 100 : v;
	gusplay_volume(volume);
	oplplay_volume(volume);
	settings_save();
}

/* Whether the track playing is done: its player says so, or it has
   played on far past its length */
static int track_done(void)
{
	int length, e;

	if (!now || paused)
		return 0;
	if (now->kind == KIND_GUS ? gusplay_ended() : oplplay_ended())
		return 1;
	info_lock();
	length = now->length_ms;
	info_unlock();
	e = elapsed_ms();
	if (length == LENGTH_NONE && now->kind == KIND_OPL)
		return e >= ENDLESS_MS;
	return length > 0 && e >= length + OVERRUN_MS;
}

/* ------------------------------------------------------------- drawing */

static int left_width(int w)
{
	int i, nf, lw = 12;

	if (mode) {
		modland_formats(&nf);
		for (i = 0; ml_ready && i < nf; i++)
			if (text_width(modland_format_name(i)) + 9 > lw)
				lw = text_width(modland_format_name(i)) + 9;
		if (lw < 22)
			lw = 22;
	}
	for (i = 0; !mode && i < lib.n; i++) {
		int n = text_width(lib.folders[i].name) + 8;

		if (n > lw)
			lw = n;
	}
	if (lw > w / 3)
		lw = w / 3;
	return lw;
}

static void draw_top(int w)
{
	char right[96], where[512];
	const char *home = getenv("HOME");
	size_t hl = home ? strlen(home) : 0;
	int x, rw;

	/* The library's folder, the home folder as ~ */
	if (mode)
		snprintf(where, sizeof(where), "modland.com");
	else if (hl > 1 && !strncmp(lib.root, home, hl) &&
	    (lib.root[hl] == '/' || !lib.root[hl]))
		snprintf(where, sizeof(where), "~%s", lib.root + hl);
	else
		snprintf(where, sizeof(where), "%s", lib.root);
	snprintf(right, sizeof(right), "Shuffle %s   Repeat %s   Volume %d%% ",
	         shuffle ? "on" : "off", repeat_names[repeat], volume);
	rw = text_width(right);

	attrset(COLOR_PAIR(PAIR_BAR));
	fill(0, 0, w);
	x = 1 + put(0, 1, w - 2, "skinkplay") + 3;
	if (rw + x + 12 > w)
		rw = 0;
	put(0, x, w - x - rw - 2, where);
	if (rw)
		put(0, w - rw, rw, right);
	attrset(A_NORMAL);
}

static void keep_in_view(int *sel, int *top, int n, int rows)
{
	if (*sel >= n)
		*sel = n - 1;
	if (*sel < 0)
		*sel = 0;
	if (*sel < *top)
		*top = *sel;
	if (*sel >= *top + rows)
		*top = *sel - rows + 1;
	if (*top > n - rows)
		*top = n - rows;
	if (*top < 0)
		*top = 0;
}

static void row_attr(int selected, int pane)
{
	if (selected)
		attrset(COLOR_PAIR(focus == pane ? PAIR_SEL : PAIR_SEL_IDLE));
	else
		attrset(A_NORMAL);
}

static void draw_folders(int y0, int rows, int lw)
{
	char count[16];
	int i;

	attrset(COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
	put(1, 1, lw - 2, "Folders");
	keep_in_view(&fsel, &ftop, lib.n, rows);
	for (i = 0; i < rows && ftop + i < lib.n; i++) {
		struct folder *f = &lib.folders[ftop + i];
		int sel = ftop + i == fsel && !searching, cw;

		row_attr(sel, 0);
		fill(y0 + i, 0, lw);
		snprintf(count, sizeof(count), "%d", f->n);
		cw = (int)strlen(count);
		put(y0 + i, 1, lw - cw - 3, f->name);
		if (!sel)
			attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		put(y0 + i, lw - cw - 1, cw, count);
	}
	attrset(A_NORMAL);
}

static void draw_tracks(int y0, int rows, int x0, int w)
{
	char head[160], len[16], q[sizeof(query) * 2];
	int i;

	attrset(COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
	if (searching) {
		wcstombs(q, query, sizeof(q));
		q[sizeof(q) - 1] = 0;
		snprintf(head, sizeof(head), "Search: %s", q);
		i = put(1, x0 + 1, w - 2, head);
		if (editing) {
			attrset(COLOR_PAIR(PAIR_SEL));
			put(1, x0 + 1 + i, 1, " ");
		}
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		snprintf(head, sizeof(head), "  %d found", nview);
		put(1, x0 + 2 + i, w - i - 3, head);
	} else if (lib.n) {
		i = put(1, x0 + 1, w - 2, lib.folders[fsel].name);
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		snprintf(head, sizeof(head), "  %d track%s", nview,
		         nview == 1 ? "" : "s");
		put(1, x0 + 1 + i, w - i - 2, head);
	}

	keep_in_view(&tsel, &ttop, nview, rows);
	for (i = 0; i < rows && ttop + i < nview; i++) {
		struct track *t = view[ttop + i];
		int sel = ttop + i == tsel, lw = 0, nw, y = y0 + i;

		row_attr(sel, 1);
		fill(y, x0, w);
		if (t == now) {
			if (!sel)
				attrset(COLOR_PAIR(PAIR_PLAYING) | A_BOLD);
			move(y, x0 + 1);
			glyph(paused ? L"║" : L"►", paused ? "=" : ">");
		} else if (t->failed) {
			if (!sel)
				attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
			move(y, x0 + 1);
			addstr("x");
		}
		len[0] = 0;
		if (t->length_ms >= 0)
			format_time(len, sizeof(len), t->length_ms);
		lw = (int)strlen(len);
		nw = put(y, x0 + 3, w - 4 - lw - 2, t->name);
		if (searching && w - 4 - lw - 2 - nw > 6) {
			if (!sel)
				attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
			put(y, x0 + 3 + nw + 2, w - 4 - lw - 4 - nw,
			    lib.folders[t->folder].name);
		}
		if (!sel && t != now)
			attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		put(y, x0 + w - lw - 1, lw, len);
		attrset(A_NORMAL);
	}
	if (!nview && searching) {
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		put(y0, x0 + 3, w - 4, "Nothing matches");
	}
	attrset(A_NORMAL);
}

static void draw_formats(int y0, int rows, int lw)
{
	char count[16];
	int i, nf;

	attrset(COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
	put(1, 1, lw - 2, "Formats");
	if (!ml_ready)
		return;
	modland_formats(&nf);
	keep_in_view(&ml_fsel, &ml_ftop, nf + 1, rows);
	for (i = 0; i < rows && ml_ftop + i <= nf; i++) {
		int f = ml_ftop + i, sel = f == ml_fsel, cw;

		row_attr(sel, 0);
		fill(y0 + i, 0, lw);
		snprintf(count, sizeof(count), "%d", f ? ml_count[f - 1] : ml_all);
		cw = (int)strlen(count);
		put(y0 + i, 1, lw - cw - 3,
		    f ? modland_format_name(f - 1) : "All of them");
		if (!sel)
			attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		put(y0 + i, lw - cw - 1, cw, count);
	}
	attrset(A_NORMAL);
}

static void draw_files(int y0, int rows, int x0, int w)
{
	char head[200], q[sizeof(query) * 2], err[256], a[32], b[32];
	struct ml_entry *all, *loading;
	long done, total;
	int i, n, nf, st;

	st = modland_state(&done, &total, err, sizeof(err));
	if (!ml_ready) {
		attrset(A_NORMAL);
		if (st == ML_FAILED)
			snprintf(head, sizeof(head),
			         "Modland's list didn't come: %s. m twice to try again.",
			         err);
		else if (total > 0) {
			format_size(a, sizeof(a), (unsigned)done);
			format_size(b, sizeof(b), (unsigned)total);
			snprintf(head, sizeof(head),
			         "Fetching modland's list of files: %s of %s", a, b);
		} else
			snprintf(head, sizeof(head), "Reading modland's list of files");
		put(y0, x0 + 3, w - 4, head);
		return;
	}

	all = modland_entries(&n);
	modland_formats(&nf);
	loading = modland_fetching(&done, &total);
	attrset(COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
	if (searching) {
		wcstombs(q, query, sizeof(q));
		q[sizeof(q) - 1] = 0;
		snprintf(head, sizeof(head), "Search: %s", q);
		i = put(1, x0 + 1, w - 2, head);
		if (editing) {
			attrset(COLOR_PAIR(PAIR_SEL));
			put(1, x0 + 1 + i, 1, " ");
		}
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		if (ml_due)
			snprintf(head, sizeof(head), "  searching");
		else
			snprintf(head, sizeof(head), "  %d found%s%s", ml_nres,
			         ml_fsel ? " in " : "",
			         ml_fsel ? modland_format_name(ml_fsel - 1) : "");
		put(1, x0 + 2 + i, w - i - 3, head);
	} else {
		i = put(1, x0 + 1, w - 2,
		        ml_fsel ? modland_format_name(ml_fsel - 1)
		                : "All of modland");
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		snprintf(head, sizeof(head), "  %d files", ml_nres);
		put(1, x0 + 1 + i, w - i - 2, head);
	}

	keep_in_view(&ml_tsel, &ml_ttop, ml_nres, rows);
	for (i = 0; i < rows && ml_ttop + i < ml_nres; i++) {
		struct ml_entry *e = &all[ml_res[ml_ttop + i]];
		int sel = ml_ttop + i == ml_tsel, nw, rw, y = y0 + i;
		char name[160], artist[200], right[32];

		row_attr(sel, 1);
		fill(y, x0, w);
		move(y, x0 + 1);
		if (now && e->local == now) {
			if (!sel)
				attrset(COLOR_PAIR(PAIR_PLAYING) | A_BOLD);
			glyph(paused ? L"\u2551" : L"\u25ba", paused ? "=" : ">");
		} else if (e == loading) {
			if (!sel)
				attrset(COLOR_PAIR(PAIR_PLAYING) | A_BOLD);
			glyph(L"\u2193", "v");
		} else if (e->failed) {
			if (!sel)
				attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
			addstr("x");
		}
		row_attr(sel, 1);
		if (e->local && e->local->length_ms >= 0)
			format_time(right, sizeof(right), e->local->length_ms);
		else
			format_size(right, sizeof(right), e->size);
		rw = (int)strlen(right);
		ml_name(e, name, sizeof(name));
		nw = put(y, x0 + 3, w - 4 - rw - 2, name);
		ml_artist(e, artist, sizeof(artist));
		if (!ml_fsel && e->format >= 0) {
			size_t l = strlen(artist);

			snprintf(artist + l, sizeof(artist) - l, "%s%s",
			         l ? "  " : "", modland_format_name(e->format));
		}
		if (!sel)
			attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		if (w - 4 - rw - 4 - nw > 4)
			put(y, x0 + 3 + nw + 2, w - 4 - rw - 4 - nw, artist);
		put(y, x0 + w - rw - 1, rw, right);
		attrset(A_NORMAL);
	}
	if (!ml_nres && !ml_due) {
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		put(y0, x0 + 3, w - 4, "Nothing matches");
	}
	attrset(A_NORMAL);
}

/* The file downloading to play, in place of what's playing */
static void draw_pending(int y, int w)
{
	struct ml_entry *e = queue[order[pending]].e;
	char name[160], a[32], b[32], line[96];
	long done, total;
	int x, bar, i;

	modland_fetching(&done, &total);
	ml_name(e, name, sizeof(name));
	attrset(COLOR_PAIR(PAIR_PLAYING) | A_BOLD);
	move(y, 1);
	glyph(L"\u2193", "v");
	put(y, 3, w - 4, name);
	attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
	format_size(a, sizeof(a), (unsigned)done);
	format_size(b, sizeof(b), (unsigned)(total > 0 ? total : e->size));
	snprintf(line, sizeof(line), "Downloading from modland  %s of %s", a, b);
	x = 3 + put(y + 1, 3, w - 4, line) + 2;
	bar = w - x - 2;
	if (bar >= 8 && total > 0) {
		int fill_ = (int)((long long)done * bar / total);

		move(y + 1, x);
		attrset(COLOR_PAIR(PAIR_ACCENT));
		for (i = 0; i < fill_; i++)
			glyph(L"\u2588", "#");
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		for (; i < bar; i++)
			glyph(L"\u2591", "-");
	}
	attrset(A_NORMAL);
}

static void draw_playing(int y, int w)
{
	char left[256], t1[16], t2[16];
	const char *title, *author;
	int x, e, length;

	if (!now && pending >= 0) {
		draw_pending(y, w);
		return;
	}
	if (!now) {
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		put(y, 1, w - 2, "Nothing playing");
		attrset(A_NORMAL);
		return;
	}

	title = *playing.title ? playing.title : now->title ? now->title : now->name;
	author = *playing.author ? playing.author : now->author;
	attrset(COLOR_PAIR(PAIR_PLAYING) | A_BOLD);
	move(y, 1);
	glyph(paused ? L"║" : L"►", paused ? "=" : ">");
	x = 3 + put(y, 3, w - 4, title);
	attrset(A_NORMAL);
	if (author && *author && x + 4 < w) {
		x += put(y, x, w - x - 1, "  by ");
		put(y, x, w - x - 1, author);
	}

	/* The format, the chip, the time */
	snprintf(left, sizeof(left), "%s%s", paused ? "Paused  " : "",
	         *playing.type ? playing.type : "");
	if (playing.channels) {
		size_t l = strlen(left);
		snprintf(left + l, sizeof(left) - l, "  %d ch", playing.channels);
	}
	{
		size_t l = strlen(left);
		snprintf(left + l, sizeof(left) - l, "  %s",
		         now->kind == KIND_GUS ? "GUS" : "OPL3");
	}
	attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
	x = 3 + put(y + 1, 3, w / 2, left) + 2;
	attrset(A_NORMAL);

	/* Under info_lock, draw()'s */
	length = now->length_ms;
	e = elapsed_ms();
	format_time(t1, sizeof(t1), e);
	if (length > 0)
		format_time(t2, sizeof(t2), length);
	else
		t2[0] = 0;
	{
		int tw1 = (int)strlen(t1), tw2 = (int)strlen(t2);
		int bar = w - x - tw1 - tw2 - 4, i, done;

		x += put(y + 1, x, tw1, t1) + 1;
		if (bar >= 8 && length > 0) {
			done = e >= length ? bar : (int)((long long)e * bar / length);
			attrset(COLOR_PAIR(PAIR_ACCENT));
			move(y + 1, x);
			for (i = 0; i < done; i++)
				glyph(L"█", "#");
			attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
			for (; i < bar; i++)
				glyph(L"░", "-");
			attrset(A_NORMAL);
			put(y + 1, x + bar + 1, tw2, t2);
		} else if (tw2) {
			x += put(y + 1, x, 2, "/ ");
			put(y + 1, x, tw2, t2);
		}
	}
}

struct key_help {
	const char *key, *what;
};

static struct key_help keys[] = {
	{"Enter", "play"}, {"Space", "pause"},   {"n", "next"},
	{"p", "previous"}, {"/", "search"},      {"s", "shuffle"},
	{"r", "repeat"},   {"+ -", "volume"},    {"Tab", "switch pane"},
	{"m", "modland"},  {"q", "quit"},
};
static const struct key_help search_keys[] = {
	{"Type", "to search"}, {"Up Down", "choose"},
	{"Enter", "play"},     {"Esc", "cancel"},
};

/* The keys, on as many lines as they take (draw at y, or count only
   if y < 0): the lines */
static int help(int y, int w)
{
	const struct key_help *k = editing ? search_keys : keys;
	int n = editing ? 4 : 11, i, x = 1, line = 0;

	keys[9].what = mode ? "my music" : "modland";

	for (i = 0; i < n; i++) {
		int need = (int)(strlen(k[i].key) + strlen(k[i].what)) + 1;

		if (x > 1 && x + need > w) {
			line++;
			x = 1;
		}
		if (y >= 0) {
			attrset(COLOR_PAIR(PAIR_ACCENT) | A_BOLD);
			x += put(y + line, x, w - x, k[i].key) + 1;
			attrset(A_NORMAL);
			x += put(y + line, x, w - x, k[i].what) + 2;
		} else
			x += need + 2;
	}
	return line + 1;
}

/* The rows the lists have */
static int list_rows(void)
{
	int h, w, rows;

	getmaxyx(stdscr, h, w);
	rows = h - 5 - help(-1, w);
	return rows > 1 ? rows : 1;
}

static void draw(void)
{
	int h, w, lw, rows, i;

	getmaxyx(stdscr, h, w);
	erase();
	if (w < MIN_W || h < MIN_H) {
		put(0, 0, w, "Make the window bigger");
		refresh();
		return;
	}

	info_lock();
	draw_top(w);
	if (mode) {
		struct track *want[256];
		struct ml_entry *all;
		int n, k = 0;

		lw = left_width(w);
		rows = list_rows();
		draw_formats(2, rows, lw);
		draw_files(2, rows, lw + 1, w - lw - 1);
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		mvvline(1, lw, ACS_VLINE, rows + 1);
		mvhline(rows + 2, 0, ACS_HLINE, w);
		mvaddch(rows + 2, lw, ACS_BTEE);
		attrset(A_NORMAL);

		all = modland_entries(&n);
		for (i = 0; ml_ready && i < rows && ml_ttop + i < ml_nres && k < 256; i++)
			if (all[ml_res[ml_ttop + i]].local)
				want[k++] = all[ml_res[ml_ttop + i]].local;
		info_want(now, want, k);
	} else if (!lib.n) {
		char msg[512];

		snprintf(msg, sizeof(msg),
		         "No music in %s yet. m gets some from modland; or put "
		         "modules or AdLib music in it, in folders or not, and "
		         "start skinkplay again.",
		         lib.root);
		attrset(A_NORMAL);
		for (i = 0; i * (w - 4) < (int)strlen(msg) && 2 + i < h - 2; i++)
			put(2 + i, 2, w - 4, msg + i * (w - 4));
	} else {
		lw = left_width(w);
		rows = list_rows();
		draw_folders(2, rows, lw);
		draw_tracks(2, rows, lw + 1, w - lw - 1);
		attrset(COLOR_PAIR(PAIR_DIM) | A_BOLD);
		mvvline(1, lw, ACS_VLINE, rows + 1);
		mvhline(rows + 2, 0, ACS_HLINE, w);
		mvaddch(rows + 2, lw, ACS_BTEE);
		attrset(A_NORMAL);

		/* The track playing, and those on the screen, looked at
		   first */
		info_want(now, view + ttop, nview - ttop < rows ? nview - ttop : rows);
	}
	rows = list_rows();
	draw_playing(rows + 3, w);
	info_unlock();

	if (*message && now_ms() < message_until) {
		int mw = text_width(message) + 2;

		if (mw > w - 4)
			mw = w - 4;
		attrset(COLOR_PAIR(PAIR_ERROR) | A_BOLD);
		fill(rows + 2, (w - mw) / 2, mw);
		put(rows + 2, (w - mw) / 2 + 1, mw - 2, message);
		attrset(A_NORMAL);
	}
	help(rows + 5, w);
	refresh();
}

/* ---------------------------------------------------------------- keys */


static void move_sel(int delta)
{
	if (mode) {
		int nf;

		if (!ml_ready)
			return;
		modland_formats(&nf);
		if (focus == 0 && !searching) {
			int old = ml_fsel;

			ml_fsel += delta;
			if (ml_fsel > nf)
				ml_fsel = nf;
			if (ml_fsel < 0)
				ml_fsel = 0;
			if (ml_fsel != old)
				ml_search();
		} else {
			ml_tsel += delta;
			if (ml_tsel >= ml_nres)
				ml_tsel = ml_nres - 1;
			if (ml_tsel < 0)
				ml_tsel = 0;
		}
		return;
	}
	if (focus == 0 && !searching) {
		int old = fsel;

		fsel += delta;
		if (fsel >= lib.n)
			fsel = lib.n - 1;
		if (fsel < 0)
			fsel = 0;
		if (fsel != old) {
			folder_view();
			tsel = ttop = 0;
		}
	} else {
		tsel += delta;
		if (tsel >= nview)
			tsel = nview - 1;
		if (tsel < 0)
			tsel = 0;
	}
}

static void key_edit(wint_t c, int is_key)
{
	if (is_key) {
		switch (c) {
		case KEY_BACKSPACE:
			if (nquery)
				query[--nquery] = 0;
			search_update();
			return;
		case KEY_ENTER:
			key_edit('\n', 0);
			return;
		case KEY_UP:
			move_sel(-1);
			return;
		case KEY_DOWN:
			move_sel(1);
			return;
		case KEY_PPAGE:
			move_sel(-list_rows());
			return;
		case KEY_NPAGE:
			move_sel(list_rows());
			return;
		}
		return;
	}
	switch (c) {
	case 27: /* Esc */
		search_end();
		return;
	case '\n':
	case '\r':
		editing = 0;
		if (ml_due)
			ml_search();
		play_picked();
		return;
	case 127:
	case 8:
		if (nquery)
			query[--nquery] = 0;
		search_update();
		return;
	}
	if (c >= 32 && nquery < (int)(sizeof(query) / sizeof(*query)) - 1) {
		query[nquery++] = (wchar_t)c;
		query[nquery] = 0;
		search_update();
	}
}

static void key(wint_t c, int is_key)
{
	if (editing) {
		key_edit(c, is_key);
		return;
	}
	if (is_key) {
		switch (c) {
		case KEY_UP:
			move_sel(-1);
			break;
		case KEY_DOWN:
			move_sel(1);
			break;
		case KEY_PPAGE:
			move_sel(-list_rows());
			break;
		case KEY_NPAGE:
			move_sel(list_rows());
			break;
		case KEY_HOME:
			move_sel(-1000000);
			break;
		case KEY_END:
			move_sel(1000000);
			break;
		case KEY_LEFT:
			if (searching)
				search_end();
			focus = 0;
			break;
		case KEY_RIGHT:
			focus = 1;
			break;
		case KEY_ENTER:
			key('\n', 0);
			break;
		}
		return;
	}
	switch (c) {
	case '\t':
		if (searching)
			search_end();
		focus = !focus;
		break;
	case '\n':
	case '\r':
		if (focus == 0 && !searching) {
			focus = 1;
			if (mode)
				ml_tsel = ml_ttop = 0;
			else
				tsel = ttop = 0;
		} else
			play_picked();
		break;
	case ' ':
		if (now)
			pause_toggle();
		else if (focus == 1 || searching)
			play_picked();
		break;
	case 'n':
		if (now || pending >= 0)
			step(1);
		break;
	case 'p':
		if (now && elapsed_ms() > 3000)
			play_at(qpos);
		else if (now || pending >= 0)
			step(-1);
		break;
	case 's':
		shuffle = !shuffle;
		if (qpos >= 0) {
			int cur = order[qpos];

			shuffle_order(cur);
			for (qpos = 0; order[qpos] != cur; qpos++) {
			}
		}
		settings_save();
		break;
	case 'r':
		repeat = (repeat + 1) % 3;
		settings_save();
		break;
	case '+':
	case '=':
		set_volume(volume + 5);
		break;
	case '-':
	case '_':
		set_volume(volume - 5);
		break;
	case '/':
		if (mode && !ml_ready)
			break;
		searching = editing = 1;
		focus = 1;
		search_update();
		break;
	case 'm':
	case 'M':
		if (searching)
			search_end();
		mode = !mode;
		if (mode)
			modland_open();
		break;
	case 27: /* Esc */
		if (searching)
			search_end();
		break;
	case 'q':
	case 'Q':
		quit = 1;
		break;
	}
}

/* ---------------------------------------------------------------- main */

static void on_signal(int sig)
{
	(void)sig;
	quit = 1;
}

int main(int argc, char **argv)
{
	struct sigaction sa;
	const char *home = getenv("HOME");
	char *root;
	size_t rl;

	setlocale(LC_ALL, "");
	utf8 = !strcmp(nl_langinfo(CODESET), "UTF-8");

	if (argc > 2 || (argc == 2 && argv[1][0] == '-')) {
		fprintf(stderr, "Usage: skinkplay [music folder]\n"
		                "The music folder is ~/Music if not given.\n");
		return 2;
	}
	if (argc == 2)
		root = strdup(argv[1]);
	else if (home && *home) {
		if (asprintf(&root, "%s/Music", home) < 0)
			root = NULL;
	} else
		root = strdup("Music");
	if (!root)
		return 1;
	rl = strlen(root);
	while (rl > 1 && root[rl - 1] == '/')
		root[--rl] = 0;
	if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
		fprintf(stderr, "skinkplay: needs a terminal\n");
		return 1;
	}

	settings_load();
	srand((unsigned)time(NULL) ^ (unsigned)getpid());
	library_scan(&lib, root);
	view = calloc((size_t)lib.nall + 1, sizeof(*view));
	if (!view)
		return 1;
	if (lib.n)
		folder_view();
	gusplay_volume(volume);
	oplplay_volume(volume);
	info_start();

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_signal;
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGHUP, &sa, NULL);

	ESCDELAY = 25;
	initscr();
	cbreak();
	noecho();
	nonl();
	keypad(stdscr, TRUE);
	curs_set(0);
	timeout(200);
	if (has_colors()) {
		start_color();
		use_default_colors();
		init_pair(PAIR_BAR, COLOR_BLACK, COLOR_YELLOW);
		init_pair(PAIR_ACCENT, COLOR_YELLOW, -1);
		init_pair(PAIR_SEL, COLOR_BLACK, COLOR_YELLOW);
		init_pair(PAIR_SEL_IDLE, COLOR_BLACK, COLOR_WHITE);
		init_pair(PAIR_PLAYING, COLOR_CYAN, -1);
		init_pair(PAIR_DIM, COLOR_BLACK, -1);
		init_pair(PAIR_ERROR, COLOR_WHITE, COLOR_RED);
	}

	/* Drawn after a key or an event, and otherwise once a second, for
	   the time: the screen is most of the program's work */
	while (!quit) {
		long ml_got, ml_total;
		char ml_err[256];
		wint_t c;
		int r;

		if (mode && !ml_ready && modland_state(&ml_got, &ml_total, ml_err,
		                                       sizeof(ml_err)) == ML_READY) {
			ml_start();
			dirty = 1;
		}
		if (ml_due && now_ms() >= ml_due) {
			ml_search();
			dirty = 1;
		}
		if (ml_downloaded())
			dirty = 1;
		if (track_done()) {
			if (repeat == REPEAT_ONE)
				play_at(qpos);
			else
				step(1);
			dirty = 1;
		}
		if (dirty || now_ms() - drawn_ms >= 1000) {
			draw();
			drawn_ms = now_ms();
			dirty = 0;
		}
		r = get_wch(&c);
		if (r == KEY_CODE_YES)
			key(c, 1);
		else if (r == OK)
			key(c, 0);
		if (r != ERR)
			dirty = 1;
	}

	endwin();
	gusplay_close();
	oplplay_close();
	settings_save();
	return 0;
}
