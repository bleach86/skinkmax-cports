/*
 * gusmidi: General MIDI on Skink Max's Gravis Ultrasound, as an ALSA
 * sequencer port, "GUS" (aplaymidi -p GUS), beside the kernel's OPL3.
 * A program sends its MIDI to the port and the card's voices play it from
 * GUS patches, the card mixing them: Linux's OSS GUS synth (gus_wave.c)
 * and its sequencer's channels (sequencer.c), with playmidi's patch
 * loading (patchload.c).
 *
 * The card is taken only while something is connected to the port (or
 * sending to it), and let go a few seconds after the last goes, for the
 * games that drive the card themselves. While another program has it,
 * the port's events are dropped.
 *
 * The patches: TimGM6mb's (/usr/share/midi/timgm6mb, its TiMidity
 * config's bank 0 and drum set 0). A user's own patches, laid out as
 * Gravis's installer leaves C:\ULTRASND, go in ~/ultrasnd: the patches
 * in ~/ultrasnd/midi, named by ULTRASND.INI's GM banks ([Melodic Bank 0],
 * [Drum Bank 0], or the older [Melodic Patches] and [Drum Patches]), or
 * without it by the GM names playmidi has (gmvoices.h). Whatever is
 * there is played in place of TimGM6mb's, an instrument at a time. The
 * user is the one running the program that connected first, as the
 * kernel has its process; their files are read as them (setfsuid).
 *
 * The card's 1 MB holds the instruments played; one that doesn't fit
 * makes room by dropping those played longest ago that no voice is
 * playing. They load as a program change asks for them (a drum at its
 * first note), in the card's memory in blocks of 32 bytes, as the OSS
 * driver aligned its samples.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 */

#include <alsa/asoundlib.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/fsuid.h>
#include <sys/stat.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include <dosgus.h>
#include <gusvoice.h>

#include "gusmidi.h"
#include "gmvoices.h"

#define NAME "GUS"
#define DEFAULT_CFG "/usr/share/midi/timgm6mb/TimGM6mb.cfg"
/* The OSS driver's voices (gus_reset): 24, at 24.7 kHz */
#define VOICES 24
/* The card let go this long after the last program goes */
#define IDLE_SECONDS 3

static snd_seq_t *seq;
static int my_client, my_port;
static volatile sig_atomic_t quit;

/* Where each instrument's patch is: TimGM6mb's, and the user's */
static char *default_path[MAX_PATCH];
static char *user_path[MAX_PATCH];
static uid_t user_uid;
static gid_t user_gid;

/* The card */
static int card_open;
static int subscribers;	/* programs connected to the port */
static time_t last_event, last_try;

/* The instruments in the card's memory */
static char loaded[MAX_PATCH];
static unsigned long last_used[MAX_PATCH];
static unsigned long use_clock;
static char missing[MAX_PATCH];
static time_t no_room[MAX_PATCH];

/*
 * The card's memory: its free blocks, in address order
 */

#define MAX_BLOCKS 2048
#define ALIGN(n) (((n) + 31) & ~31)

static struct block {
	uint32_t addr, len;
} free_blocks[MAX_BLOCKS];
static int nr_blocks;

static void mem_init(size_t size)
{
	/* The first 32 bytes are the silent sample the voices rest on */
	free_blocks[0].addr = 32;
	free_blocks[0].len = size - 32;
	nr_blocks = 1;
}

/* The GF1's 16-bit samples address words within a 256 KB bank: one
   mustn't cross into the next (gus_wave.c checks it, as the OSS driver's
   guswave_load_patch does) */
#define BANK (256 * 1024)

/* len bytes, 32-byte aligned; a 16-bit sample's (in_bank) within a bank,
   the free memory before it in the bank left free */
static long mem_alloc(int len, int in_bank)
{
	uint32_t n = ALIGN(len), addr, end;
	int i;

	if (in_bank && len >= BANK)
		return -1;
	for (i = 0; i < nr_blocks; i++) {
		addr = free_blocks[i].addr;
		end = addr + free_blocks[i].len;
		if (in_bank && addr / BANK != (addr + len) / BANK)
			addr = (addr / BANK + 1) * BANK;
		if (addr + n > end)
			continue;
		if (addr == free_blocks[i].addr) {
			free_blocks[i].addr += n;
			free_blocks[i].len -= n;
			if (free_blocks[i].len == 0) {
				memmove(&free_blocks[i], &free_blocks[i + 1],
				        (nr_blocks - i - 1) * sizeof(*free_blocks));
				nr_blocks--;
			}
			return addr;
		}
		/* Out of the middle: the block before it, and one after */
		if (addr + n < end) {
			if (nr_blocks == MAX_BLOCKS)
				return -1;
			memmove(&free_blocks[i + 2], &free_blocks[i + 1],
			        (nr_blocks - i - 1) * sizeof(*free_blocks));
			free_blocks[i + 1].addr = addr + n;
			free_blocks[i + 1].len = end - addr - n;
			nr_blocks++;
		}
		free_blocks[i].len = addr - free_blocks[i].addr;
		return addr;
	}
	return -1;
}

static void mem_free(uint32_t addr, int len)
{
	uint32_t n = ALIGN(len);
	int i;

	for (i = 0; i < nr_blocks && free_blocks[i].addr < addr; i++)
		;
	/* Joined to the block before, the one after, or both */
	if (i > 0 && free_blocks[i - 1].addr + free_blocks[i - 1].len == addr) {
		free_blocks[i - 1].len += n;
		if (i < nr_blocks && addr + n == free_blocks[i].addr) {
			free_blocks[i - 1].len += free_blocks[i].len;
			memmove(&free_blocks[i], &free_blocks[i + 1],
			        (nr_blocks - i - 1) * sizeof(*free_blocks));
			nr_blocks--;
		}
		return;
	}
	if (i < nr_blocks && addr + n == free_blocks[i].addr) {
		free_blocks[i].addr = addr;
		free_blocks[i].len += n;
		return;
	}
	if (nr_blocks == MAX_BLOCKS)
		return;	/* lost until the card is opened again */
	memmove(&free_blocks[i + 1], &free_blocks[i],
	        (nr_blocks - i) * sizeof(*free_blocks));
	free_blocks[i].addr = addr;
	free_blocks[i].len = n;
	nr_blocks++;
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
	guswave_unload_patch(oldest, mem_free);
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
		setfsuid(0);
		setfsgid(0);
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

int gusmidi_loaded(int instr)
{
	return instr >= 0 && instr < MAX_PATCH && loaded[instr];
}

int gusmidi_load(int instr)
{
	struct patch_info **samples;
	long addr[256];
	int i, n, ok = 1;

	if (instr < 0 || instr >= MAX_PATCH || !card_open)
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
		while ((addr[i] = mem_alloc(samples[i]->len,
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
			mem_free(addr[i], samples[i]->len);
	} else {
		for (i = 0; i < n; i++)
			if (guswave_load_patch(samples[i], addr[i]) != 0)
				break;
		if (i < n) {
			/* The sample table's full: those linked go back, and
			   the rest of the memory */
			ok = 0;
			guswave_unload_patch(instr, mem_free);
			for (; i < n; i++)
				mem_free(addr[i], samples[i]->len);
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

	if (!(f = fopen(cfg, "re"))) {
		syslog(LOG_WARNING, "%s: %m", cfg);
		return;
	}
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
	setfsuid(0);
	setfsgid(0);
out:
	free(midi);
	free(ini);
	free(home);
}

/* Who runs the program behind a client: its process's owner, or 0 */
static uid_t client_uid(int client)
{
	snd_seq_client_info_t *info;
	char proc[32];
	struct stat st;
	int pid;

	snd_seq_client_info_alloca(&info);
	if (snd_seq_get_any_client_info(seq, client, info) < 0)
		return 0;
	if ((pid = snd_seq_client_info_get_pid(info)) <= 0)
		return 0;
	snprintf(proc, sizeof(proc), "/proc/%d", pid);
	if (stat(proc, &st) < 0)
		return 0;
	return st.st_uid;
}

/*
 * The card
 */

static void close_card(void)
{
	if (!card_open)
		return;
	gus_wave_close();
	gus_voice_close();
	card_open = 0;
	syslog(LOG_INFO, "card let go");
}

static int open_card(int client)
{
	size_t size;
	uint8_t *mem;
	time_t now = time(NULL);

	if (card_open)
		return 0;
	/* Another program has it: tried again a second later */
	if (now == last_try)
		return -1;
	last_try = now;
	if (gus_voice_open(VOICES) != 0)
		return -1;
	if (!(mem = gus_voice_memory(&size))) {
		gus_voice_close();
		return -1;
	}
	gus_voice_start();
	gus_wave_open(mem, gus_voice_rate(), VOICES);
	mem_init(size);
	memset(loaded, 0, sizeof(loaded));
	memset(missing, 0, sizeof(missing));
	memset(no_room, 0, sizeof(no_room));
	read_user(client_uid(client));
	seq_reset();
	card_open = 1;
	syslog(LOG_INFO, "card taken, %d voices at %u Hz", VOICES, gus_voice_rate());
	/* The piano every channel starts on */
	gusmidi_load(0);
	return 0;
}

/*
 * The port
 */

static int is_ours(const snd_seq_addr_t *a)
{
	return a->client == my_client && a->port == my_port;
}

/* The programs connected to the port, as the sequencer has them: a
   client that quits takes its connections with it unannounced */
static int count_subscribers(void)
{
	snd_seq_query_subscribe_t *q;
	snd_seq_addr_t root;
	int n = 0;

	root.client = my_client;
	root.port = my_port;
	snd_seq_query_subscribe_alloca(&q);
	snd_seq_query_subscribe_set_root(q, &root);
	snd_seq_query_subscribe_set_type(q, SND_SEQ_QUERY_SUBS_WRITE);
	snd_seq_query_subscribe_set_index(q, 0);
	while (snd_seq_query_port_subscribers(seq, q) >= 0) {
		n++;
		snd_seq_query_subscribe_set_index(q,
		    snd_seq_query_subscribe_get_index(q) + 1);
	}
	return n;
}

static void event(snd_seq_event_t *ev)
{
	const snd_seq_ev_ctrl_t *c = &ev->data.control;
	const snd_seq_ev_note_t *n = &ev->data.note;

	switch (ev->type) {
	case SND_SEQ_EVENT_PORT_SUBSCRIBED:
		if (is_ours(&ev->data.connect.dest)) {
			subscribers = count_subscribers();
			open_card(ev->data.connect.sender.client);
		}
		return;
	case SND_SEQ_EVENT_PORT_UNSUBSCRIBED:
	case SND_SEQ_EVENT_PORT_EXIT:
	case SND_SEQ_EVENT_CLIENT_EXIT:
		subscribers = count_subscribers();
		last_event = time(NULL);
		return;
	case SND_SEQ_EVENT_NOTEON:
	case SND_SEQ_EVENT_NOTEOFF:
	case SND_SEQ_EVENT_KEYPRESS:
	case SND_SEQ_EVENT_CONTROLLER:
	case SND_SEQ_EVENT_CONTROL14:
	case SND_SEQ_EVENT_REGPARAM:
	case SND_SEQ_EVENT_PGMCHANGE:
	case SND_SEQ_EVENT_PITCHBEND:
	case SND_SEQ_EVENT_CHANPRESS:
	case SND_SEQ_EVENT_SYSEX:
		break;
	default:
		return;
	}
	last_event = time(NULL);
	if (!card_open && open_card(ev->source.client) != 0)
		return;

	switch (ev->type) {
	case SND_SEQ_EVENT_NOTEON:
		seq_note_on(n->channel & 15, n->note & 127, n->velocity & 127);
		break;
	case SND_SEQ_EVENT_NOTEOFF:
		seq_note_off(n->channel & 15, n->note & 127, n->velocity & 127);
		break;
	case SND_SEQ_EVENT_KEYPRESS:
		seq_key_pressure(n->channel & 15, n->note & 127, n->velocity & 127);
		break;
	case SND_SEQ_EVENT_CONTROLLER:
		seq_control(c->channel & 15, c->param & 127, c->value & 127);
		break;
	case SND_SEQ_EVENT_CONTROL14:
		/* As the two controller messages */
		if (c->param < 32) {
			seq_control(c->channel & 15, c->param, (c->value >> 7) & 127);
			seq_control(c->channel & 15, c->param + 32, c->value & 127);
		} else {
			seq_control(c->channel & 15, c->param & 127, c->value & 127);
		}
		break;
	case SND_SEQ_EVENT_REGPARAM:
		seq_control(c->channel & 15, CTL_REGIST_PARM_NUM_MSB, (c->param >> 7) & 127);
		seq_control(c->channel & 15, CTL_REGIST_PARM_NUM_LSB, c->param & 127);
		seq_control(c->channel & 15, CTL_DATA_ENTRY, (c->value >> 7) & 127);
		break;
	case SND_SEQ_EVENT_PGMCHANGE:
		seq_program(c->channel & 15, c->value & 127);
		break;
	case SND_SEQ_EVENT_PITCHBEND:
		seq_pitch_bend(c->channel & 15, c->value + 8192);
		break;
	case SND_SEQ_EVENT_CHANPRESS:
		break;
	case SND_SEQ_EVENT_SYSEX:
		seq_sysex(ev->data.ext.ptr, ev->data.ext.len);
		break;
	}
}

static void on_signal(int sig)
{
	(void)sig;
	quit = 1;
}

int main(void)
{
	struct sigaction sa;
	struct pollfd *fds;
	snd_seq_event_t *ev;
	int nfds, announce, timeout;

	openlog("gusmidi", LOG_PID, LOG_DAEMON);
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_signal;
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);

	read_cfg(DEFAULT_CFG);

	if (snd_seq_open(&seq, "default", SND_SEQ_OPEN_DUPLEX, 0) < 0) {
		syslog(LOG_ERR, "no ALSA sequencer");
		return 1;
	}
	snd_seq_set_client_name(seq, NAME);
	my_client = snd_seq_client_id(seq);
	my_port = snd_seq_create_simple_port(seq, NAME,
	    SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE,
	    SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_MIDI_GM |
	    SND_SEQ_PORT_TYPE_SYNTHESIZER | SND_SEQ_PORT_TYPE_HARDWARE);
	/* The system's announcements (who connects to the port) on a port of
	   our own, not shown */
	announce = snd_seq_create_simple_port(seq, "announce",
	    SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_NO_EXPORT,
	    SND_SEQ_PORT_TYPE_APPLICATION);
	if (my_port < 0 || announce < 0 ||
	    snd_seq_connect_from(seq, announce, SND_SEQ_CLIENT_SYSTEM,
	                         SND_SEQ_PORT_SYSTEM_ANNOUNCE) < 0) {
		syslog(LOG_ERR, "no sequencer port");
		return 1;
	}
	syslog(LOG_INFO, "port %d:%d", my_client, my_port);

	snd_seq_nonblock(seq, 1);
	nfds = snd_seq_poll_descriptors_count(seq, POLLIN);
	fds = calloc(nfds, sizeof(*fds));
	snd_seq_poll_descriptors(seq, fds, nfds, POLLIN);

	while (!quit) {
		/* Waits for the next event; while the card's open, a second at
		   a time, to let it go once it's been idle */
		timeout = card_open ? 1000 : -1;
		if (poll(fds, nfds, timeout) < 0 && errno != EINTR)
			break;
		for (;;) {
			int r = snd_seq_event_input(seq, &ev);

			if (r == -ENOSPC)	/* overrun: events lost */
				continue;
			if (r < 0)
				break;
			if (ev)
				event(ev);
		}
		if (card_open && subscribers == 0 &&
		    time(NULL) - last_event >= IDLE_SECONDS)
			close_card();
	}
	close_card();
	snd_seq_close(seq);
	return 0;
}
