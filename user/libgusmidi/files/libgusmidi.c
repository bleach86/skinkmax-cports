/*
 * libgusmidi: the library's calls (libgusmidi.h), the patch maps, and the
 * instruments, read as the channels ask for them (sequencer.c) and kept,
 * those played longest ago that no voice is playing dropped to make room;
 * their recordings are read and go into the card's memory as notes play
 * them (recordings.c). gusmidi's, made a library. A game's own ULTRAMID.INI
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
#include <unistd.h>

#include <dosgus.h>
#include <gusvoice.h>

#include "libgusmidi.h"
#include "synth.h"
#include "gmvoices.h"

#define DEFAULT_CFG "/usr/share/midi/timgm6mb/TimGM6mb.cfg"
/* A 16-bit sample must fit one 256 KB bank, as the OSS driver's
   guswave_load_patch has it */
#define BANK (256 * 1024)
/* The instruments kept, each its file open: more than a song's */
#define MAX_LOADED 160

/* Where each instrument's patch is: TimGM6mb's, and the user's */
static char *default_path[MAX_PATCH];
static char *user_path[MAX_PATCH];
static uid_t user_uid;
static gid_t user_gid;
static int defaults_read;

static int synth_open;
/* The 32 bytes of silence the voices rest on */
static long silence = -1;

/* The instruments read */
static char loaded[MAX_PATCH];
static unsigned long last_used[MAX_PATCH];
static unsigned long use_clock;
static int nr_loaded;
static char missing[MAX_PATCH];

/* Each drum kit's place, by its program: 0 the standard one, or those the
   patches have besides, 1 on. Those they don't have are 0 */
static unsigned char kit_place[128];
static int nr_kits = 1;

/* The instrument played longest ago that no voice is playing, dropped; 0,
   or -1 if there's none */
static int evict(int keep)
{
	int i, oldest = -1;

	for (i = 0; i < MAX_PATCH; i++)
		if (loaded[i] && i != keep && !guswave_patch_busy(i) &&
		    (oldest < 0 || last_used[i] < last_used[oldest]))
			oldest = i;
	if (oldest < 0)
		return -1;
	nr_loaded--;
	guswave_unload_patch(oldest);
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

/* An instrument's samples, and its file: their number, or -1 */
static int read_patch(int instr, struct patch_sample **samples,
                      struct patch_file **file)
{
	int fd, as_user, n;

	if ((fd = open_patch(instr, &as_user)) < 0)
		return -1;
	n = patch_read(fd, instr, samples);
	if (n < 0 && as_user && default_path[instr]) {
		/* Not a patch: TimGM6mb's then */
		close(fd);
		if ((fd = open(default_path[instr], O_RDONLY | O_CLOEXEC)) < 0)
			return -1;
		n = patch_read(fd, instr, samples);
	}
	if (n < 0) {
		close(fd);
		return -1;
	}
	if (!(*file = patch_file_new(fd))) {
		close(fd);
		free(*samples);
		return -1;
	}
	return n;
}

int instrument_loaded(int instr)
{
	return instr >= 0 && instr < MAX_PATCH && loaded[instr];
}

/* A drum kit's place, made if it has none yet; 0 if there's no room */
static int add_kit(int pgm)
{
	if (pgm <= 0 || pgm > 127)
		return 0;
	if (!kit_place[pgm] && nr_kits < DRUM_KITS)
		kit_place[pgm] = nr_kits++;
	return kit_place[pgm];
}

/* A drum's instrument in the kit the channel's program asks for. A kit
   that isn't there is played by the one it's a variation of, as the GS has
   them, by eights, and a drum its kit doesn't have by the standard kit's.
   A user's own standard kit comes before the other patches' kits */
int instrument_drum(int pgm, int note)
{
	int place = kit_place[pgm & 127], instr;

	if (!place)
		place = kit_place[pgm & 0x78];
	instr = 128 + 128 * place + note;
	if (place && (user_path[instr] ||
	              (default_path[instr] && !user_path[128 + note])))
		return instr;
	return 128 + note;
}

int instrument_load(int instr)
{
	struct patch_sample *samples;
	struct patch_file *file;
	struct recording *recording;
	int i, n, r = 0;

	if (instr < 0 || instr >= MAX_PATCH || !synth_open)
		return -1;
	if (loaded[instr]) {
		last_used[instr] = ++use_clock;
		return 0;
	}
	if (missing[instr])
		return -1;

	if ((n = read_patch(instr, &samples, &file)) < 0) {
		missing[instr] = 1;
		return -1;
	}

	__gus_lock();
	/* A 16-bit sample too long for a bank can't play: the patch is
	   left out, as the OSS driver refuses it */
	for (i = 0; i < n; i++)
		if ((samples[i].info.mode & WAVE_16_BITS) &&
		    samples[i].info.len > BANK - 2)
			r = -1;
	if (n > 256)
		r = -1;
	while (r == 0 && nr_loaded >= MAX_LOADED && evict(instr) == 0)
		;
	for (i = 0; i < n && r == 0; i++) {
		if (!(recording = recording_get(file, samples[i].offset,
		                                samples[i].info.len,
		                                samples[i].info.mode))) {
			r = -1;
			break;
		}
		/* The sample table's full: an instrument's samples go */
		while ((r = guswave_load_patch(&samples[i].info, recording)) == -1 &&
		       evict(instr) == 0)
			;
		if (r != 0)
			recording_put(recording);
	}
	if (r == 0) {
		loaded[instr] = 1;
		last_used[instr] = ++use_clock;
		nr_loaded++;
	} else {
		guswave_unload_patch(instr);
		missing[instr] = 1;
	}
	patch_file_put(file);
	__gus_unlock();
	free(samples);
	return r == 0 ? 0 : -1;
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

/* TiMidity's config: "bank 0", and "drumset" and each kit's program, their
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
			section = 0;
			if (name && atoi(name) == 0)
				section = tok[0] == 'b' ? 1 : 2;
			else if (name && tok[0] == 'd' && add_kit(atoi(name)))
				section = 2 + add_kit(atoi(name));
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
		if (section >= 2)
			n += 128 * (section - 1);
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
	char *found, want[64];
	struct stat info;
	DIR *d;

	snprintf(want, sizeof(want), "%s.pat", name);
	if ((found = join(dir, want, "")) && stat(found, &info) == 0)
		return found;
	free(found);
	found = NULL;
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
	int section = 0, kit = 0, n, i;
	FILE *f;

	if (!(f = fopen(path, "re")))
		return -1;
	while (fgets(line, sizeof(line), f)) {
		for (end = line + strlen(line); end > line && isspace((unsigned char)end[-1]); )
			*--end = 0;
		if (line[0] == '[') {
			section = kit = 0;
			if (!strcasecmp(line, "[Melodic Bank 0]"))
				section = 1;
			else if (!strcasecmp(line, "[Drum Bank 0]"))
				section = 2;
			else if (!strncasecmp(line, "[Drum Bank ", 11) &&
			         (kit = add_kit(atoi(line + 11))))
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
			n += 128 + 128 * kit;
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
		const char *name = have_ini ? names[i] :
			i < 256 ? gmvoice[i] : NULL;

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
	int i, alone;

	if (synth_open)
		return 0;
	if (voices < 1 || first < 0 || first + voices > 32)
		return -1;
	if (!(mem = gus_voice_map(&size)))
		return -1;
	if ((silence = gus_voice_alloc(32, 0)) < 0) {
		gus_voice_unmap();
		return -1;
	}
	if (!defaults_read) {
		read_cfg(DEFAULT_CFG);
		defaults_read = 1;
	}
	memset(loaded, 0, sizeof(loaded));
	nr_loaded = 0;
	memset(missing, 0, sizeof(missing));
	/* Beside a program's own sounds, some of the memory stays theirs:
	   320 KB of the card's 1 MB */
	alone = voices >= (int)gus.voices;
	recordings_open(alone ? size : size * 11 / 16, voices, alone);
	read_user(user);
	gus_vol_init();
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
			guswave_unload_patch(i);
			loaded[i] = 0;
		}
	recordings_close();
	gus_voice_free(silence);
	silence = -1;
	synth_open = 0;
	__gus_unlock();
	gus_voice_unmap();
}

int gusmidi_load(int instr)
{
	return instr < 256 ? instrument_load(instr) : -1;
}

/* Each channel's programs with each of its notes, the drums' channel's
   programs its kits */
void gusmidi_load_song(const unsigned char programs[16][16],
                       const unsigned char notes[16][16])
{
	int chn, pgm, note, instr, any;

	for (chn = 0; chn < 16 && synth_open; chn++) {
		any = 0;
		for (pgm = 0; pgm < 128; pgm++)
			any |= programs[chn][pgm >> 3] >> (pgm & 7) & 1;
		for (note = 0; note < 128; note++) {
			if (!(notes[chn][note >> 3] >> (note & 7) & 1))
				continue;
			for (pgm = 0; pgm < 128; pgm++) {
				if (any && !(programs[chn][pgm >> 3] >> (pgm & 7) & 1))
					continue;
				instr = ISPERC(chn) ? instrument_drum(pgm, note) : pgm;
				if (instrument_load(instr) == 0)
					guswave_read_sample(instr, note);
				/* A channel left on the piano, or the kit, it
				   starts on */
				if (!any)
					break;
			}
		}
	}
}

/* The games' maps are for playing some instruments as others where the card's
   memory can't have them all at once, which it needn't here: each is played
   as itself */
int gusmidi_ultramid(const char *path)
{
	return synth_open && path ? 0 : -1;
}

int gusmidi_dmxgus(const char *text, size_t len)
{
	return synth_open && text && len ? 0 : -1;
}

void gusmidi_release(void)
{
	if (synth_open)
		recordings_release();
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
