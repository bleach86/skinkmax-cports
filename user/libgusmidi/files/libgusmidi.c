/*
 * libgusmidi: the library's calls (libgusmidi.h), the patch maps, and the
 * instruments in the card's memory: loaded as the channels ask for them
 * (sequencer.c), into blocks from libgus's allocator, those played
 * longest ago that no voice is playing dropped to make room. As gusmidi's
 * were, its program's part made a library. A game's own ULTRAMID.INI
 * plays some instruments as others, as does a DMX game's DMXGUS lump.
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 */

#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/fsuid.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <dosgus.h>
#include <gusvoice.h>

#include "libgusmidi.h"
#include "synth.h"
#include "gmvoices.h"

#define DEFAULT_CFG "/usr/share/midi/timgm6mb/TimGM6mb.cfg"
/* A 16-bit sample must fit one 256 KB bank (gus_wave.c, as the OSS
   driver's guswave_load_patch) */
#define BANK (256 * 1024)

/* Where each instrument's patch is: TimGM6mb's, and the user's */
static char *default_path[MAX_PATCH];
static char *user_path[MAX_PATCH];
static uid_t user_uid;
static gid_t user_gid;
static int defaults_read;

static int synth_open;
/* The 32 bytes of silence the voices rest on */
static long silence = -1;

/* The instruments in the card's memory */
static char loaded[MAX_PATCH];
static unsigned long last_used[MAX_PATCH];
static unsigned long use_clock;
static char missing[MAX_PATCH];
static time_t no_room[MAX_PATCH];

/* The instrument each plays as: itself, or the game's map's (ULTRAMID.INI,
   DMXGUS) */
static unsigned char patch_map[MAX_PATCH];

/* A sample's memory back to libgus's allocator */
static void release(uint32_t addr, int len)
{
	(void)len;
	gus_voice_free(addr);
}

/* The instrument played longest ago that no voice is playing, out of
   the card's memory; 0, or -1 if there's none */
static int evict(int keep)
{
	int i, oldest = -1;

	for (i = 0; i < MAX_PATCH; i++)
		if (loaded[i] && i != keep && !guswave_patch_busy(i) &&
		    (oldest < 0 || last_used[i] < last_used[oldest]))
			oldest = i;
	if (oldest < 0)
		return -1;
	guswave_unload_patch(oldest, release);
	loaded[oldest] = 0;
	return 0;
}

/*
 * The patch files
 */

static int open_patch(int instr, int *as_user)
{
	int fd;

	if (user_path[instr]) {
		setfsgid(user_gid);
		setfsuid(user_uid);
		/* Not waiting on a pipe; patch_read takes only files */
		fd = open(user_path[instr], O_RDONLY | O_CLOEXEC | O_NONBLOCK);
		setfsuid(geteuid());
		setfsgid(getegid());
		if (fd >= 0) {
			*as_user = 1;
			return fd;
		}
	}
	*as_user = 0;
	if (!default_path[instr])
		return -1;
	return open(default_path[instr], O_RDONLY | O_CLOEXEC);
}

static int read_patch(int instr, struct patch_info ***samples)
{
	int fd, as_user, n;

	if ((fd = open_patch(instr, &as_user)) < 0)
		return -1;
	n = patch_read(fd, instr, samples);
	close(fd);
	if (n < 0 && as_user && default_path[instr]) {
		/* Not a patch: TimGM6mb's then */
		if ((fd = open(default_path[instr], O_RDONLY | O_CLOEXEC)) < 0)
			return -1;
		n = patch_read(fd, instr, samples);
		close(fd);
	}
	return n;
}

int instrument_loaded(int instr)
{
	return instr >= 0 && instr < MAX_PATCH && loaded[instr];
}

int instrument_mapped(int instr)
{
	return instr >= 0 && instr < MAX_PATCH ? patch_map[instr] : instr;
}

int instrument_load(int instr)
{
	struct patch_info **samples;
	long addr[256];
	int i, n, ok = 1;

	if (instr < 0 || instr >= MAX_PATCH || !synth_open)
		return -1;
	if (loaded[instr]) {
		last_used[instr] = ++use_clock;
		return 0;
	}
	if (missing[instr])
		return -1;
	/* Another try a second after there was no room for it */
	if (no_room[instr] && time(NULL) - no_room[instr] < 1)
		return -1;

	if ((n = read_patch(instr, &samples)) < 0) {
		missing[instr] = 1;
		return -1;
	}
	if (n > 256) {
		patch_free(samples, n);
		missing[instr] = 1;
		return -1;
	}

	/* A 16-bit sample too long for a bank can't play: the patch is
	   left out, as the OSS driver refuses it */
	for (i = 0; i < n; i++)
		if ((samples[i]->mode & WAVE_16_BITS) && samples[i]->len >= BANK) {
			patch_free(samples, n);
			missing[instr] = 1;
			return -1;
		}

	__gus_lock();
	for (i = 0; i < n; i++) {
		while ((addr[i] = gus_voice_alloc(samples[i]->len,
		                                  samples[i]->mode & WAVE_16_BITS)) < 0 &&
		       evict(instr) == 0)
			;
		if (addr[i] < 0)
			break;
	}
	if (i < n) {
		/* No room: what it took goes back */
		ok = 0;
		while (--i >= 0)
			gus_voice_free(addr[i]);
	} else {
		for (i = 0; i < n; i++)
			if (guswave_load_patch(samples[i], addr[i]) != 0)
				break;
		if (i < n) {
			/* The sample table's full: those linked go back, and
			   the rest of the memory */
			ok = 0;
			guswave_unload_patch(instr, release);
			for (; i < n; i++)
				gus_voice_free(addr[i]);
		}
	}
	if (ok) {
		loaded[instr] = 1;
		last_used[instr] = ++use_clock;
		no_room[instr] = 0;
	} else {
		no_room[instr] = time(NULL);
	}
	__gus_unlock();
	patch_free(samples, n);
	return ok ? 0 : -1;
}

/*
 * The patch maps
 */

static char *join(const char *dir, const char *name, const char *ext)
{
	size_t n = strlen(dir) + 1 + strlen(name) + strlen(ext) + 1;
	char *p = malloc(n);

	if (p)
		snprintf(p, n, "%s/%s%s", dir, name, ext);
	return p;
}

/* TiMidity's config, as unsf writes it: "bank 0" and "drumset 0", their
   lines a number and a patch, relative to the config's folder or its
   "dir" */
static void read_cfg(const char *cfg)
{
	char line[1024], dir[512], *slash, *tok, *name;
	FILE *f;
	int section = 0, n;

	if (!(f = fopen(cfg, "re")))
		return;
	snprintf(dir, sizeof(dir), "%s", cfg);
	if ((slash = strrchr(dir, '/')))
		*slash = 0;
	while (fgets(line, sizeof(line), f)) {
		if ((tok = strchr(line, '#')))
			*tok = 0;
		if (!(tok = strtok(line, " \t\r\n")))
			continue;
		if (!strcmp(tok, "bank") || !strcmp(tok, "drumset")) {
			name = strtok(NULL, " \t\r\n");
			if (!name || atoi(name) != 0)
				section = 0;
			else
				section = tok[0] == 'b' ? 1 : 2;
			continue;
		}
		if (!strcmp(tok, "dir")) {
			if ((name = strtok(NULL, " \t\r\n")))
				snprintf(dir, sizeof(dir), "%s", name);
			continue;
		}
		if (!section || !isdigit((unsigned char)tok[0]))
			continue;
		n = atoi(tok);
		name = strtok(NULL, " \t\r\n");
		if (!name || n > 127)
			continue;
		if (section == 2)
			n += 128;
		free(default_path[n]);
		if (name[0] == '/')
			default_path[n] = join("", name + 1,
			                       strstr(name, ".pat") ? "" : ".pat");
		else
			default_path[n] = join(dir, name,
			                       strstr(name, ".pat") ? "" : ".pat");
	}
	fclose(f);
}

/* A file in a folder, its name's case ignored (DOS names) */
static char *find_file(const char *dir, const char *name)
{
	struct dirent *e;
	char *found = NULL, want[64];
	DIR *d;

	snprintf(want, sizeof(want), "%s.pat", name);
	if (!(d = opendir(dir)))
		return NULL;
	while (!found && (e = readdir(d)))
		if (!strcasecmp(e->d_name, want))
			found = join(dir, e->d_name, "");
	closedir(d);
	return found;
}

/* ULTRASND.INI's GM banks: 0, or -1 without it */
static int read_ini(const char *path, char *names[MAX_PATCH])
{
	char line[256], *eq, *v, *end;
	int section = 0, n, i;
	FILE *f;

	if (!(f = fopen(path, "re")))
		return -1;
	while (fgets(line, sizeof(line), f)) {
		for (end = line + strlen(line); end > line && isspace((unsigned char)end[-1]); )
			*--end = 0;
		if (line[0] == '[') {
			section = 0;
			if (!strcasecmp(line, "[Melodic Bank 0]"))
				section = 1;
			else if (!strcasecmp(line, "[Drum Bank 0]"))
				section = 2;
			else if (!strcasecmp(line, "[Melodic Patches]"))
				section = 3;
			else if (!strcasecmp(line, "[Drum Patches]"))
				section = 4;
			continue;
		}
		if (!section || !isdigit((unsigned char)line[0]) || !(eq = strchr(line, '=')))
			continue;
		n = atoi(line);
		v = eq + 1;
		while (isspace((unsigned char)*v))
			v++;
		if (n > 127 || !*v || strlen(v) > 8)
			continue;
		if (section == 2 || section == 4)
			n += 128;
		/* The banks before the older sections */
		if (section >= 3) {
			if (names[n])
				continue;
		} else if (names[n]) {
			free(names[n]);
		}
		names[n] = strdup(v);
	}
	fclose(f);
	for (i = 0; i < MAX_PATCH; i++)
		if (names[i])
			return 0;
	return -1;
}

/* The user's ~/ultrasnd, read as them */
static void read_user(uid_t uid)
{
	char *names[MAX_PATCH] = { 0 }, *home = NULL, *midi, *ini;
	struct passwd *pw;
	int i, have_ini;

	for (i = 0; i < MAX_PATCH; i++) {
		free(user_path[i]);
		user_path[i] = NULL;
	}
	if (uid == 0 || !(pw = getpwuid(uid)) || !pw->pw_dir)
		return;
	user_uid = pw->pw_uid;
	user_gid = pw->pw_gid;
	home = strdup(pw->pw_dir);
	midi = join(home, "ultrasnd/midi", "");
	ini = join(home, "ultrasnd/ULTRASND.INI", "");
	if (!midi || !ini)
		goto out;

	setfsgid(user_gid);
	setfsuid(user_uid);
	have_ini = read_ini(ini, names) == 0;
	if (!have_ini) {
		/* ULTRASND.INI's name in any case */
		char *dir = join(home, "ultrasnd", ""), *alt = NULL;
		struct dirent *e;
		DIR *d;

		if (dir && (d = opendir(dir))) {
			while (!alt && (e = readdir(d)))
				if (!strcasecmp(e->d_name, "ULTRASND.INI"))
					alt = join(dir, e->d_name, "");
			closedir(d);
		}
		if (alt)
			have_ini = read_ini(alt, names) == 0;
		free(alt);
		free(dir);
	}
	for (i = 0; i < MAX_PATCH; i++) {
		const char *name = have_ini ? names[i] : gmvoice[i];

		if (name)
			user_path[i] = find_file(midi, name);
		free(names[i]);
	}
	setfsuid(geteuid());
	setfsgid(getegid());
out:
	free(midi);
	free(ini);
	free(home);
}

/* Who runs the program behind a client: its process's owner, or 0 */

/*
 * The library's calls
 */

int gusmidi_open(int first, int voices, uid_t user)
{
	size_t size;
	uint8_t *mem;
	int i;

	if (synth_open)
		return 0;
	if (voices < 1 || first < 0 || first + voices > 32)
		return -1;
	if (!(mem = gus_voice_map(&size)))
		return -1;
	for (i = 0; i < MAX_PATCH; i++)
		patch_map[i] = i;
	if ((silence = gus_voice_alloc(32, 0)) < 0) {
		gus_voice_unmap();
		return -1;
	}
	if (!defaults_read) {
		read_cfg(DEFAULT_CFG);
		defaults_read = 1;
	}
	memset(loaded, 0, sizeof(loaded));
	memset(missing, 0, sizeof(missing));
	memset(no_room, 0, sizeof(no_room));
	read_user(user);
	gus_wave_open(mem, gus_voice_rate(), first, voices, silence);
	synth_open = 1;
	seq_reset();
	/* The piano every channel starts on */
	gusmidi_load(0);
	return 0;
}

void gusmidi_close(void)
{
	int i;

	if (!synth_open)
		return;
	__gus_lock();
	gus_wave_close();
	for (i = 0; i < MAX_PATCH; i++)
		if (loaded[i]) {
			guswave_unload_patch(i, release);
			loaded[i] = 0;
		}
	gus_voice_free(silence);
	silence = -1;
	synth_open = 0;
	__gus_unlock();
	gus_voice_unmap();
}

int gusmidi_load(int instr)
{
	return instrument_load(instrument_mapped(instr));
}

/* The maps' column for the card's memory: 256K, 512K, 768K or 1024K */
static int ram_column(void)
{
	return gus.ram <= 256 ? 1 : gus.ram <= 512 ? 2 : gus.ram <= 768 ? 3 : 4;
}

/* Its lines a patch's number and the patches for 256K, 512K, 768K and
   1024K, as its "Explanation of Columns" has them, 128 left blank */
int gusmidi_ultramid(const char *path)
{
	FILE *f;
	char line[256];
	int v[5], col, n = 0;

	if (!synth_open || !(f = fopen(path, "re")))
		return -1;
	col = ram_column();
	__gus_lock();
	while (fgets(line, sizeof(line), f))
		if (line[0] != '#' &&
		    sscanf(line, "%d , %d , %d , %d , %d",
		           &v[0], &v[1], &v[2], &v[3], &v[4]) == 5 &&
		    v[0] >= 0 && v[0] < MAX_PATCH &&
		    v[col] >= 0 && v[col] < MAX_PATCH && v[col] != 128) {
			patch_map[v[0]] = v[col];
			n++;
		}
	__gus_unlock();
	fclose(f);
	return n ? 0 : -1;
}

/* A DMXGUS line's fields at its commas, as Chocolate Doom's gusconf.c
   (Simon Howard, GPL-2.0-or-later) splits them: a '#' ends the line, the
   spaces after a comma and the last field's trailing ones left out */
static int dmx_split(char *line, char **fields, int max)
{
	char *p;
	int n = 1;

	fields[0] = line;
	for (p = line; *p; p++) {
		if (*p == ',') {
			*p = 0;
			do
				p++;
			while (*p && isspace((unsigned char)*p));
			fields[n++] = p;
			p--;
			if (n >= max)
				break;
		} else if (*p == '#') {
			*p = 0;
			break;
		}
	}
	p = fields[n - 1] + strlen(fields[n - 1]);
	while (p > fields[n - 1] && isspace((unsigned char)p[-1]))
		*--p = 0;
	return n;
}

/* Its lines a patch's number, the patches for 256K, 512K, 768K and 1024K
   and a file, as gusconf.c reads them. DMX loads the file of the first
   line that sends an instrument to a patch, and plays every instrument
   sent there with it (gusconf.c's "DMX uses wrong patch name"): here
   that line's instrument. Drums outside General MIDI's 35 to 81 are left
   as gusconf.c leaves them */
int gusmidi_dmxgus(const char *text, size_t len)
{
	char *buf, *p, *next, *fields[6];
	int first[MAX_PATCH], col, instr, to, i, n = 0;

	if (!synth_open || !text || !(buf = malloc(len + 1)))
		return -1;
	memcpy(buf, text, len);
	buf[len] = 0;
	col = ram_column();
	for (i = 0; i < MAX_PATCH; i++)
		first[i] = -1;
	__gus_lock();
	for (p = buf; p; p = next) {
		if ((next = strchr(p, '\n')))
			*next++ = 0;
		if (dmx_split(p, fields, 6) < 6)
			continue;
		instr = atoi(fields[0]);
		to = atoi(fields[col]);
		if (instr < 0 || instr >= MAX_PATCH || to < 0 || to >= MAX_PATCH)
			continue;
		if ((instr >= 128 && instr < 128 + 35) || instr > 128 + 81)
			continue;
		if (first[to] < 0)
			first[to] = instr;
		patch_map[instr] = first[to];
		n++;
	}
	__gus_unlock();
	free(buf);
	return n ? 0 : -1;
}

void gusmidi_release(void)
{
	int i;

	if (!synth_open)
		return;
	__gus_lock();
	for (i = 0; i < MAX_PATCH; i++)
		if (loaded[i] && !guswave_patch_busy(i)) {
			guswave_unload_patch(i, release);
			loaded[i] = 0;
		}
	__gus_unlock();
}

void gusmidi_note_on(int chn, int note, int velocity)
{
	if (synth_open)
		seq_note_on(chn & 15, note & 127, velocity & 127);
}

void gusmidi_note_off(int chn, int note, int velocity)
{
	if (synth_open)
		seq_note_off(chn & 15, note & 127, velocity & 127);
}

void gusmidi_key_pressure(int chn, int note, int pressure)
{
	if (synth_open)
		seq_key_pressure(chn & 15, note & 127, pressure & 127);
}

void gusmidi_control(int chn, int ctrl, int value)
{
	if (synth_open)
		seq_control(chn & 15, ctrl & 127, value & 127);
}

void gusmidi_program(int chn, int pgm)
{
	if (synth_open)
		seq_program(chn & 15, pgm & 127);
}

void gusmidi_pitch_bend(int chn, int value)
{
	if (synth_open)
		seq_pitch_bend(chn & 15, value & 16383);
}

void gusmidi_sysex(const unsigned char *data, int len)
{
	if (synth_open && data && len > 0)
		seq_sysex(data, len);
}

void gusmidi_reset(void)
{
	if (synth_open)
		seq_reset();
}

void gusmidi_master_volume(int level)
{
	if (synth_open)
		seq_master_volume(level);
}
