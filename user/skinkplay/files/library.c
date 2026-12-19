/*
 * skinkplay: the library, the folders under its top with something
 * playable in them, and the text it shows. See skinkplay.h.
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
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "skinkplay.h"

/* Folders this deep under the top are left out */
#define MAX_DEPTH 16

/* ---------------------------------------------------------------- text */

/* Code page 437's upper half */
static const uint16_t cp437[128] = {
	0x00c7, 0x00fc, 0x00e9, 0x00e2, 0x00e4, 0x00e0, 0x00e5, 0x00e7,
	0x00ea, 0x00eb, 0x00e8, 0x00ef, 0x00ee, 0x00ec, 0x00c4, 0x00c5,
	0x00c9, 0x00e6, 0x00c6, 0x00f4, 0x00f6, 0x00f2, 0x00fb, 0x00f9,
	0x00ff, 0x00d6, 0x00dc, 0x00a2, 0x00a3, 0x00a5, 0x20a7, 0x0192,
	0x00e1, 0x00ed, 0x00f3, 0x00fa, 0x00f1, 0x00d1, 0x00aa, 0x00ba,
	0x00bf, 0x2310, 0x00ac, 0x00bd, 0x00bc, 0x00a1, 0x00ab, 0x00bb,
	0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,
	0x2555, 0x2563, 0x2551, 0x2557, 0x255d, 0x255c, 0x255b, 0x2510,
	0x2514, 0x2534, 0x252c, 0x251c, 0x2500, 0x253c, 0x255e, 0x255f,
	0x255a, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256c, 0x2567,
	0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256b,
	0x256a, 0x2518, 0x250c, 0x2588, 0x2584, 0x258c, 0x2590, 0x2580,
	0x03b1, 0x00df, 0x0393, 0x03c0, 0x03a3, 0x03c3, 0x00b5, 0x03c4,
	0x03a6, 0x0398, 0x03a9, 0x03b4, 0x221e, 0x03c6, 0x03b5, 0x2229,
	0x2261, 0x00b1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00f7, 0x2248,
	0x00b0, 0x2219, 0x00b7, 0x221a, 0x207f, 0x00b2, 0x25a0, 0x00a0,
};

/* The length of the UTF-8 sequence at s (at most n bytes), or 0 if it
   isn't one */
static size_t utf8_len(const unsigned char *s, size_t n)
{
	size_t len, i;

	if (s[0] < 0x80)
		return 1;
	if (s[0] >= 0xc2 && s[0] <= 0xdf)
		len = 2;
	else if (s[0] >= 0xe0 && s[0] <= 0xef)
		len = 3;
	else if (s[0] >= 0xf0 && s[0] <= 0xf4)
		len = 4;
	else
		return 0;
	if (len > n)
		return 0;
	for (i = 1; i < len; i++)
		if ((s[i] & 0xc0) != 0x80)
			return 0;
	return len;
}

static size_t put_utf8(char *out, unsigned c)
{
	if (c < 0x80) {
		out[0] = (char)c;
		return 1;
	}
	if (c < 0x800) {
		out[0] = (char)(0xc0 | c >> 6);
		out[1] = (char)(0x80 | (c & 0x3f));
		return 2;
	}
	out[0] = (char)(0xe0 | c >> 12);
	out[1] = (char)(0x80 | (c >> 6 & 0x3f));
	out[2] = (char)(0x80 | (c & 0x3f));
	return 3;
}

char *text_clean(const char *in, size_t n)
{
	const unsigned char *s = (const unsigned char *)in;
	size_t i, len, o = 0;
	int utf8 = 1;
	char *out;

	for (i = 0; i < n && s[i]; i += len)
		if (!(len = utf8_len(s + i, n - i))) {
			utf8 = 0;
			break;
		}
	n = strnlen(in, n);
	out = malloc(n * 3 + 1);
	if (!out)
		return NULL;
	for (i = 0; i < n; i += len) {
		len = utf8 ? utf8_len(s + i, n - i) : 1;
		if (s[i] < 0x20 || s[i] == 0x7f) {
			out[o++] = ' ';
		} else if (utf8 || s[i] < 0x80) {
			memcpy(out + o, s + i, len);
			o += len;
		} else {
			o += put_utf8(out + o, cp437[s[i] - 0x80]);
		}
	}
	while (o && out[o - 1] == ' ')
		o--;
	out[o] = 0;
	for (i = 0; out[i] == ' '; i++) {
	}
	memmove(out, out + i, o - i + 1);
	return out;
}

int text_compare(const char *a, const char *b)
{
	while (*a && *b) {
		if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
			const char *ea, *eb;
			size_t la, lb;
			int c;

			while (*a == '0' && isdigit((unsigned char)a[1]))
				a++;
			while (*b == '0' && isdigit((unsigned char)b[1]))
				b++;
			for (ea = a; isdigit((unsigned char)*ea); ea++) {
			}
			for (eb = b; isdigit((unsigned char)*eb); eb++) {
			}
			la = (size_t)(ea - a);
			lb = (size_t)(eb - b);
			if (la != lb)
				return la < lb ? -1 : 1;
			if ((c = strncmp(a, b, la)))
				return c;
			a = ea;
			b = eb;
			continue;
		}
		int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
		if (ca != cb)
			return ca < cb ? -1 : 1;
		a++;
		b++;
	}
	return *a ? 1 : *b ? -1 : 0;
}

int text_contains(const char *s, const char *what)
{
	return s && strcasestr(s, what) != NULL;
}

/* %20 and the like, as a downloaded file's name has them, made the
   characters again */
static void percent_decode(char *s)
{
	char *o = s;

	for (; *s; s++) {
		if (s[0] == '%' && isxdigit((unsigned char)s[1]) &&
		    isxdigit((unsigned char)s[2])) {
			char hex[3] = {s[1], s[2], 0};
			int c = (int)strtol(hex, NULL, 16);

			if (c) {
				*o++ = (char)c;
				s += 2;
				continue;
			}
		}
		*o++ = *s;
	}
	*o = 0;
}

/* -------------------------------------------------------------- kinds */

/* MikMod's loaders' names */
static const char *const mod_ext[] = {
	"mod", "m15", "mtm", "s3m", "stm", "stx", "xm",  "it",  "ult", "669",
	"far", "dsm", "med", "okt", "okta", "amf", "gdm", "imf", "umx", "uni",
	"gt2", NULL,
};

static int is_mod_ext(const char *ext)
{
	int i;

	for (i = 0; mod_ext[i]; i++)
		if (!strcasecmp(ext, mod_ext[i]))
			return 1;
	return 0;
}

static unsigned get16(const unsigned char *p)
{
	return p[0] | p[1] << 8;
}

/* A Scream Tracker 3 module with only AdLib instruments, which the OPL3
   plays and the GUS can't */
static int s3m_adlib_only(const char *path)
{
	unsigned char head[0x60], ins[0x14], pp[2];
	unsigned ordnum, insnum, i;
	int adlib = 0, sampled = 0;
	FILE *f = fopen(path, "rb");

	if (!f)
		return 0;
	if (fread(head, 1, sizeof(head), f) != sizeof(head) ||
	    memcmp(head + 0x2c, "SCRM", 4)) {
		fclose(f);
		return 0;
	}
	ordnum = get16(head + 0x20);
	insnum = get16(head + 0x22);
	for (i = 0; i < insnum && i < 256; i++) {
		if (fseek(f, 0x60 + ordnum + i * 2, SEEK_SET) ||
		    fread(pp, 1, 2, f) != 2 ||
		    fseek(f, (long)get16(pp) * 16, SEEK_SET) ||
		    fread(ins, 1, sizeof(ins), f) != sizeof(ins))
			break;
		if (ins[0] == 1 &&
		    (ins[0x10] | ins[0x11] << 8 | ins[0x12] << 16) != 0)
			sampled = 1;
		else if (ins[0] >= 2 && ins[0] <= 7)
			adlib = 1;
	}
	fclose(f);
	return adlib && !sampled;
}

/* Imago Orpheus's .imf, a module, has "IM10" where id Software's, AdLib
   music, has none */
static int imf_is_module(const char *path)
{
	unsigned char head[0x40];
	FILE *f = fopen(path, "rb");
	int is;

	if (!f)
		return 0;
	is = fread(head, 1, sizeof(head), f) == sizeof(head) &&
	     !memcmp(head + 0x3c, "IM10", 4);
	fclose(f);
	return is;
}

static int kind_of_ext(const char *path, const char *ext)
{
	char dot[16];

	if (!strcasecmp(ext, "s3m"))
		return s3m_adlib_only(path) ? KIND_OPL : KIND_GUS;
	if (!strcasecmp(ext, "imf"))
		return imf_is_module(path) ? KIND_GUS : KIND_OPL;
	if (is_mod_ext(ext))
		return KIND_GUS;
	if (strlen(ext) + 2 > sizeof(dot))
		return 0;
	snprintf(dot, sizeof(dot), ".%s", ext);
	return oplplay_has_extension(dot) ? KIND_OPL : 0;
}

int library_kind_name(const char *name, int adlib)
{
	const char *dot = strrchr(name, '.');
	char ext[16];

	if (!dot || dot == name || strlen(dot) >= sizeof(ext))
		return 0;
	if (adlib) {
		/* An AdLib folder's .s3m and .imf are AdLib music */
		if (!strcasecmp(dot + 1, "s3m") || !strcasecmp(dot + 1, "imf"))
			return KIND_OPL;
		snprintf(ext, sizeof(ext), "%s", dot);
		return oplplay_has_extension(ext) ? KIND_OPL : 0;
	}
	return is_mod_ext(dot + 1) ? KIND_GUS : 0;
}

int library_kind(const char *path)
{
	const char *base = strrchr(path, '/'), *dot;
	char prefix[16];
	size_t len;
	int kind;

	base = base ? base + 1 : path;
	if ((dot = strrchr(base, '.')) && dot != base &&
	    (kind = kind_of_ext(path, dot + 1)))
		return kind;
	/* The Amiga's way round: mod.name */
	if ((dot = strchr(base, '.')) && (len = (size_t)(dot - base)) &&
	    len < sizeof(prefix)) {
		memcpy(prefix, base, len);
		prefix[len] = 0;
		if (is_mod_ext(prefix))
			return KIND_GUS;
	}
	return 0;
}

/* -------------------------------------------------------------- scan */

static char *track_name(const char *file)
{
	char *s = strdup(file), *dot, *clean;

	if (!s)
		return NULL;
	dot = strrchr(s, '.');
	if (dot && dot != s && kind_of_ext("", dot + 1) != 0)
		*dot = 0;
	else if ((dot = strchr(s, '.')) && dot != s) {
		*dot = 0;
		if (is_mod_ext(s))
			memmove(s, dot + 1, strlen(dot + 1) + 1);
		else
			*dot = '.';
	}
	percent_decode(s);
	clean = text_clean(s, strlen(s));
	free(s);
	return clean;
}

static int track_order(const void *a, const void *b)
{
	const struct track *ta = *(struct track *const *)a;
	const struct track *tb = *(struct track *const *)b;

	return text_compare(ta->name, tb->name);
}

static int folder_order(const void *a, const void *b)
{
	return text_compare(((const struct folder *)a)->name,
	                    ((const struct folder *)b)->name);
}

static void add_track(struct folder *f, char *path, int kind,
                      const char *file)
{
	struct track *t = calloc(1, sizeof(*t)), **more;

	if (!t)
		return;
	more = realloc(f->tracks, (size_t)(f->n + 1) * sizeof(*more));
	if (!more) {
		free(t);
		return;
	}
	f->tracks = more;
	t->path = path;
	t->name = track_name(file);
	t->kind = kind;
	t->length_ms = LENGTH_UNKNOWN;
	if (!t->name)
		t->name = strdup(file);
	f->tracks[f->n++] = t;
}

static char *folder_name(const char *dir, const char *rel);

static void walk(struct library *lib, const char *dir, const char *rel,
                 int depth)
{
	struct folder f = {0};
	struct dirent *e;
	char **subs = NULL;
	int nsubs = 0, i;
	DIR *d;

	if (depth > MAX_DEPTH || !(d = opendir(dir)))
		return;
	while ((e = readdir(d))) {
		struct stat st;
		char *path;
		int kind;

		if (e->d_name[0] == '.')
			continue;
		if (asprintf(&path, "%s/%s", dir, e->d_name) < 0)
			continue;
		/* Linked folders left out: a link back up would never end */
		if (lstat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
			char **more = realloc(subs, (size_t)(nsubs + 1) * sizeof(*more));

			if (more) {
				subs = more;
				subs[nsubs++] = path;
			} else
				free(path);
			continue;
		}
		if (stat(path, &st) == 0 && S_ISREG(st.st_mode) &&
		    (kind = library_kind(path)))
			add_track(&f, path, kind, e->d_name);
		else
			free(path);
	}
	closedir(d);

	if (f.n) {
		struct folder *more;

		qsort(f.tracks, (size_t)f.n, sizeof(*f.tracks), track_order);
		f.name = folder_name(dir, rel);
		more = realloc(lib->folders, (size_t)(lib->n + 1) * sizeof(*more));
		if (more && f.name) {
			lib->folders = more;
			lib->folders[lib->n++] = f;
			if (!*rel)
				lib->top = 1;
		}
	}

	for (i = 0; i < nsubs; i++) {
		const char *b = strrchr(subs[i], '/') + 1;
		char *sub;

		if (asprintf(&sub, *rel ? "%s/%s" : "%s%s", rel, b) >= 0) {
			walk(lib, subs[i], sub, depth + 1);
			free(sub);
		}
		free(subs[i]);
	}
	free(subs);
}

/* The folders in order, the top's own tracks first; each track's folder,
   and the list of them all, again */
static void library_index(struct library *lib)
{
	struct track **all;
	int i, j, k;

	if (lib->n > lib->top)
		qsort(lib->folders + lib->top, (size_t)(lib->n - lib->top),
		      sizeof(*lib->folders), folder_order);
	for (i = k = 0; i < lib->n; i++)
		k += lib->folders[i].n;
	all = realloc(lib->all, ((size_t)k + 1) * sizeof(*all));
	if (!all)
		return;
	lib->all = all;
	lib->nall = k;
	for (i = k = 0; i < lib->n; i++)
		for (j = 0; j < lib->folders[i].n; j++) {
			lib->folders[i].tracks[j]->folder = i;
			lib->all[k++] = lib->folders[i].tracks[j];
		}
}

void library_scan(struct library *lib, const char *root)
{
	memset(lib, 0, sizeof(*lib));
	lib->root = strdup(root);
	walk(lib, root, "", 0);
	library_index(lib);
}

/* A folder's name to show: its path under the top, or the top's name */
static char *folder_name(const char *dir, const char *rel)
{
	char *name, *clean;

	if (*rel)
		name = strdup(rel);
	else {
		const char *b = strrchr(dir, '/');

		name = strdup(b && b[1] ? b + 1 : dir);
	}
	if (!name)
		return NULL;
	percent_decode(name);
	clean = text_clean(name, strlen(name));
	free(name);
	return clean;
}

struct track *library_track(const char *path)
{
	struct folder f = {0};
	char *copy;
	int kind = library_kind(path);
	struct track *t;

	if (!kind || !(copy = strdup(path)))
		return NULL;
	add_track(&f, copy, kind, strrchr(path, '/') ? strrchr(path, '/') + 1 : path);
	t = f.n ? f.tracks[0] : NULL;
	free(f.tracks);
	return t;
}

struct track *library_add(struct library *lib, const char *path)
{
	size_t rl = strlen(lib->root);
	const char *rel = path + rl + 1, *slash;
	char *dir, *name, *copy;
	struct folder *f = NULL;
	int i, kind, top;

	if (strncmp(path, lib->root, rl) || path[rl] != '/' ||
	    !(kind = library_kind(path)))
		return NULL;
	for (i = 0; i < lib->nall; i++)
		if (!strcmp(lib->all[i]->path, path))
			return lib->all[i];

	slash = strrchr(rel, '/');
	top = !slash;
	dir = slash ? strndup(rel, (size_t)(slash - rel)) : strdup("");
	name = dir ? folder_name(lib->root, dir) : NULL;
	free(dir);
	if (!name)
		return NULL;

	if (top && lib->top)
		f = &lib->folders[0];
	for (i = lib->top; !f && !top && i < lib->n; i++)
		if (!strcmp(lib->folders[i].name, name))
			f = &lib->folders[i];
	if (f)
		free(name);
	else {
		struct folder *more =
			realloc(lib->folders, (size_t)(lib->n + 1) * sizeof(*more));

		if (!more) {
			free(name);
			return NULL;
		}
		lib->folders = more;
		if (top) {
			/* The top's own, first */
			memmove(lib->folders + 1, lib->folders,
			        (size_t)lib->n * sizeof(*lib->folders));
			f = &lib->folders[0];
			lib->top = 1;
		} else
			f = &lib->folders[lib->n];
		memset(f, 0, sizeof(*f));
		f->name = name;
		lib->n++;
	}

	if (!(copy = strdup(path)))
		return NULL;
	add_track(f, copy, kind, strrchr(path, '/') + 1);
	qsort(f->tracks, (size_t)f->n, sizeof(*f->tracks), track_order);
	library_index(lib);
	for (i = 0; i < lib->nall; i++)
		if (lib->all[i]->path == copy)
			return lib->all[i];
	return NULL;
}
