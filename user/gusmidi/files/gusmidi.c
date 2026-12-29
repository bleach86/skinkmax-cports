/*
 * gusmidi: General MIDI on Skink Max's Gravis Ultrasound, as an ALSA
 * sequencer port, "GUS" (aplaymidi -p GUS), beside the kernel's OPL3.
 * A program sends its MIDI to the port and the card's voices play it from
 * GUS patches, the card mixing them, through libgusmidi (Linux's OSS GUS
 * synth and its sequencer's channels, with playmidi's patch loading): its
 * patches TimGM6mb's, or the user's own in ~/ultrasnd (libgusmidi.h).
 *
 * The card is taken only while something is connected to the port (or
 * sending to it), and let go a few seconds after the last goes, for the
 * games that drive the card themselves. While another program has it,
 * the port's events are dropped. The user is the one running the program
 * that connected first, as the kernel has its process; their files are
 * read as them.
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
#include <errno.h>
#include <linux/soundcard.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include <gusvoice.h>
#include <libgusmidi.h>

#define NAME "GUS"
/* The OSS driver's voices (gus_reset): 24, at 25.7 kHz */
#define VOICES 24
/* The card let go this long after the last program goes */
#define IDLE_SECONDS 3
/* Events the port holds, the most the sequencer allows */
#define POOL_EVENTS 2000

static snd_seq_t *seq;
static int my_client, my_port;
static volatile sig_atomic_t quit;

/* The card */
static int card_open;
static int subscribers;	/* programs connected to the port */
static time_t last_event, last_try;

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
	gusmidi_close();
	gus_voice_close();
	card_open = 0;
	syslog(LOG_INFO, "card let go");
}

static int open_card(int client)
{
	time_t now = time(NULL);

	if (card_open)
		return 0;
	/* Another program has it: tried again a second later */
	if (now == last_try)
		return -1;
	last_try = now;
	if (gus_voice_open(VOICES) != 0)
		return -1;
	gus_voice_start();
	if (gusmidi_open(0, VOICES, client_uid(client)) != 0) {
		gus_voice_close();
		return -1;
	}
	card_open = 1;
	syslog(LOG_INFO, "card taken, %d voices at %u Hz", VOICES, gus_voice_rate());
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
		/* The next program starts at the default level */
		if (card_open && subscribers == 0)
			gusmidi_master_volume(16383);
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
		gusmidi_note_on(n->channel & 15, n->note & 127, n->velocity & 127);
		break;
	case SND_SEQ_EVENT_NOTEOFF:
		gusmidi_note_off(n->channel & 15, n->note & 127, n->velocity & 127);
		break;
	case SND_SEQ_EVENT_KEYPRESS:
		gusmidi_key_pressure(n->channel & 15, n->note & 127, n->velocity & 127);
		break;
	case SND_SEQ_EVENT_CONTROLLER:
		gusmidi_control(c->channel & 15, c->param & 127, c->value & 127);
		break;
	case SND_SEQ_EVENT_CONTROL14:
		/* As the two controller messages */
		if (c->param < 32) {
			gusmidi_control(c->channel & 15, c->param, (c->value >> 7) & 127);
			gusmidi_control(c->channel & 15, c->param + 32, c->value & 127);
		} else {
			gusmidi_control(c->channel & 15, c->param & 127, c->value & 127);
		}
		break;
	case SND_SEQ_EVENT_REGPARAM:
		gusmidi_control(c->channel & 15, CTL_REGIST_PARM_NUM_MSB, (c->param >> 7) & 127);
		gusmidi_control(c->channel & 15, CTL_REGIST_PARM_NUM_LSB, c->param & 127);
		gusmidi_control(c->channel & 15, CTL_DATA_ENTRY, (c->value >> 7) & 127);
		break;
	case SND_SEQ_EVENT_PGMCHANGE:
		gusmidi_program(c->channel & 15, c->value & 127);
		break;
	case SND_SEQ_EVENT_PITCHBEND:
		gusmidi_pitch_bend(c->channel & 15, c->value + 8192);
		break;
	case SND_SEQ_EVENT_CHANPRESS:
		break;
	case SND_SEQ_EVENT_SYSEX:
		gusmidi_sysex(ev->data.ext.ptr, ev->data.ext.len);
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

	if (snd_seq_open(&seq, "default", SND_SEQ_OPEN_DUPLEX, 0) < 0) {
		syslog(LOG_ERR, "no ALSA sequencer");
		return 1;
	}
	snd_seq_set_client_name(seq, NAME);
	/* A song sets up all its channels at once, several hundred events, and
	   they wait here while the first instruments load: the sequencer's
	   own 200 lost some, their channels left on the piano */
	snd_seq_set_client_pool_input(seq, POOL_EVENTS);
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
