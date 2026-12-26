/*
 * libskinkmax: the console, keyboard, event devices, mouse and time. See
 * libskinkmax.h. Duke Nukem 3D's Skink Max layer, which began from
 * czduke's czlayer.c, as Rise of the Triad's, Cave Story's and
 * Omnispeak's ports had it, each a copy.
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

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <linux/input.h>
#include <linux/kd.h>
#include <linux/vt.h>

#include <libinput.h>

#include "libskinkmax.h"

#define GAME program_invocation_short_name

/* ------------------------------------------------------------------ time */

uint64_t SM_Micros(void)
{
	static uint64_t base;
	struct timespec ts;
	uint64_t t;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	t = (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
	if (!base)
		base = t;
	return t - base;
}

void SM_Sleep(int ms)
{
	struct timespec ts;

	if (ms <= 0)
		return;
	ts.tv_sec = ms / 1000;
	ts.tv_nsec = (long)(ms % 1000) * 1000000L;
	while (nanosleep(&ts, &ts) != 0 && errno == EINTR)
	{
	}
}

/* --------------------------------------------------------------- console */

static int con = -1;		/* the console's descriptor */
static int con_old_kbmode;
static int con_old_vt = -1; /* the console that was showing, if switched */
static struct termios con_old_term;

/* The virtual terminal vt_detach opened, its number and why it couldn't */
static int vt_fd = -1, vt_num = -1, vt_errno;

static void (*restore_hooks[8])(void);
static int restore_hook_count;

void SM_AtRestore(void (*fn)(void))
{
	if (restore_hook_count < 8)
		restore_hooks[restore_hook_count++] = fn;
}

static uint16_t end_screen[80 * 25];
static int end_screen_set;

void SM_SetEndScreen(const uint16_t *cells)
{
	memcpy(end_screen, cells, sizeof(end_screen));
	end_screen_set = 1;
}

/* The VGA text screen in the console's colours and characters: code
 * page 437 to UTF-8, the attribute's foreground and background to SGR
 * (VGA's colour order is blue first, ANSI's red) */
static void print_end_screen(void)
{
	static const unsigned short cp437_high[128] = {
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
	static const unsigned char ansi_of_vga[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };
	int row, col, last = -1;

	if (!end_screen_set)
		return;
	end_screen_set = 0;
	fputs("\033[H\033[2J", stdout);
	for (row = 0; row < 25; row++)
	{
		for (col = 0; col < 80; col++)
		{
			uint16_t cell = end_screen[row * 80 + col];
			unsigned ch = cell & 0xff, attr = cell >> 8;
			unsigned u;

			if (attr != (unsigned)last)
			{
				printf("\033[0;%s3%d;4%dm", (attr & 8) ? "1;" : "",
					   ansi_of_vga[attr & 7], ansi_of_vga[(attr >> 4) & 7]);
				last = (int)attr;
			}
			u = ch < 32 ? ' ' : ch < 128 ? ch : cp437_high[ch - 128];
			if (u < 0x80)
				putchar((int)u);
			else if (u < 0x800)
				printf("%c%c", 0xc0 | (u >> 6), 0x80 | (u & 0x3f));
			else
				printf("%c%c%c", 0xe0 | (u >> 12), 0x80 | ((u >> 6) & 0x3f),
					   0x80 | (u & 0x3f));
		}
		/* 80 columns fill the line; the cursor wraps on the next */
		if (row < 24)
			fputs("\033[0m\n", stdout);
		last = -1;
	}
	fputs("\033[0m\n", stdout);
	fflush(stdout);
}

void SM_ConsoleRestore(void)
{
	int i;

	for (i = 0; i < restore_hook_count; i++)
		restore_hooks[i]();
	restore_hook_count = 0;
	if (con < 0)
		return;
	ioctl(con, KDSKBMODE, con_old_kbmode);
	ioctl(con, KDSETMODE, KD_TEXT);
	tcsetattr(con, TCSANOW, &con_old_term);
	if (con_old_vt > 0)
	{
		ioctl(con, VT_ACTIVATE, con_old_vt);
		ioctl(con, VT_WAITACTIVE, con_old_vt);
	}
	/* vt_detach's virtual terminal is kept, the game's own still: it
	 * can't open another, and may show a screen again (an exit screen) */
	if (con_old_vt > 0 && vt_num > 0)
		vt_fd = con;
	else
		close(con);
	con = -1;
	con_old_vt = -1;
	print_end_screen();
}

static void fatal_signal(int sig)
{
	SM_ConsoleRestore();
	signal(sig, SIG_DFL);
	raise(sig);
}

/* Started from elsewhere, the game needs a virtual terminal as its
 * controlling terminal: the kernel lets only that process, or root,
 * switch to it and set its modes. So, before main, the game moves to a
 * child in a session of its own, which opens the first free one; the
 * process started waits for it, passes on the signals meant for it (the
 * terminal's Ctrl-C, hangup) and exits as it does. Free virtual terminals
 * are found through /dev/tty0 as root, or else through the first one the
 * user may open: their own console, or 7 to 63, which base-skinkmax gives
 * the video group.
 *
 * A program that stays on the terminal it was started from, and is here
 * for something else of the library's, such as the timer, has
 * SM_KeepTerminal defined, by itself or by a library of its own */
static pid_t vt_child;

static void vt_pass_signal(int sig)
{
	if (vt_child > 0)
		kill(vt_child, sig);
}

/* On a console in text mode. One in graphics mode is another
   program's screen, such as X's for a game started from its menu */
static int on_console(int *kbmode)
{
	int mode;

	return ioctl(0, KDGKBMODE, kbmode) == 0 &&
	       ioctl(0, KDGETMODE, &mode) == 0 && mode == KD_TEXT;
}

static int vt_free(void)
{
	char name[16];
	int fd, n, vt = -1;

	fd = open("/dev/tty0", O_WRONLY | O_NOCTTY | O_CLOEXEC);
	for (n = 1; fd < 0 && n < 64; n++)
	{
		snprintf(name, sizeof(name), "/dev/tty%d", n);
		fd = open(name, O_RDONLY | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
	}
	if (fd < 0)
		return -1;
	if (ioctl(fd, VT_OPENQRY, &vt) < 0 || vt < 1)
		vt = -1;
	close(fd);
	return vt;
}

__attribute__((constructor)) static void vt_detach(void)
{
	static const int passed[] = { SIGINT, SIGTERM, SIGHUP, SIGQUIT };
	char name[16];
	int kbmode, status;
	size_t i;
	pid_t pid;

	if (&SM_KeepTerminal || on_console(&kbmode))
		return; /* stays where it is, or on a console */
	vt_num = vt_free();
	if (vt_num < 1)
	{
		vt_errno = errno;
		return;
	}
	pid = fork();
	if (pid < 0)
	{
		vt_errno = errno;
		return;
	}
	if (pid > 0)
	{
		vt_child = pid;
		for (i = 0; i < sizeof(passed) / sizeof(passed[0]); i++)
			signal(passed[i], vt_pass_signal);
		while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		{
		}
		if (WIFSIGNALED(status))
		{
			signal(WTERMSIG(status), SIG_DFL);
			raise(WTERMSIG(status));
		}
		_exit(WIFEXITED(status) ? WEXITSTATUS(status) : 1);
	}
	setsid();
	snprintf(name, sizeof(name), "/dev/tty%d", vt_num);
	vt_fd = open(name, O_RDWR | O_CLOEXEC); /* the controlling terminal */
	if (vt_fd < 0)
		vt_errno = errno;
}

int SM_ConsoleOpen(void)
{
	static const int fatal[] = { SIGSEGV, SIGBUS,  SIGFPE,	SIGILL,
								 SIGABRT, SIGINT,  SIGTERM, SIGHUP };
	struct termios t;
	struct vt_stat vts;
	struct stat st;
	char name[16];
	int vt = -1;
	size_t i;

	if (con >= 0)
		return 0;

	if (on_console(&con_old_kbmode) && fstat(0, &st) == 0)
	{
		/* Started from a console: that one, already showing */
		con = fcntl(0, F_DUPFD_CLOEXEC, 3);
		snprintf(name, sizeof(name), "/dev/tty%u", minor(st.st_rdev));
	}
	else
	{
		/* Started from elsewhere: the virtual terminal vt_detach opened */
		if (vt_fd < 0)
		{
			fprintf(stderr,
					"%s: not on a console, and no virtual terminal to "
					"use: %s\n",
					GAME, vt_errno ? strerror(vt_errno) : "none free");
			return -1;
		}
		vt = vt_num;
		snprintf(name, sizeof(name), "/dev/tty%d", vt);
		con = vt_fd;
		vt_fd = -1;
		if (ioctl(con, KDGKBMODE, &con_old_kbmode) != 0 ||
			ioctl(con, VT_GETSTATE, &vts) != 0)
		{
			fprintf(stderr, "%s: %s isn't a virtual terminal\n", GAME,
					name);
			close(con);
			con = -1;
			return -1;
		}
		con_old_vt = vts.v_active;
	}
	if (con < 0 || tcgetattr(con, &con_old_term) != 0)
	{
		fprintf(stderr, "%s: %s: %s\n", GAME, name, strerror(errno));
		if (con >= 0)
			close(con);
		con = -1;
		return -1;
	}
	if (vt > 0 &&
		(ioctl(con, VT_ACTIVATE, vt) != 0 || ioctl(con, VT_WAITACTIVE, vt) != 0))
	{
		fprintf(stderr, "%s: can't switch to %s: %s\n", GAME, name,
				strerror(errno));
		SM_ConsoleRestore();
		return -1;
	}
	if (ioctl(con, KDSETMODE, KD_GRAPHICS) != 0)
	{
		fprintf(stderr, "%s: can't put %s in graphics mode: %s\n", GAME, name,
				strerror(errno));
		SM_ConsoleRestore();
		return -1;
	}

	/* No echo, signals or line buffering; reads that return at once
	 * (VMIN and VTIME 0, not O_NONBLOCK, which the shell's descriptor
	 * shares); and the keyboard's keycodes, with presses and releases */
	t = con_old_term;
	cfmakeraw(&t);
	t.c_cc[VMIN] = 0;
	t.c_cc[VTIME] = 0;
	tcsetattr(con, TCSAFLUSH, &t);
	if (ioctl(con, KDSKBMODE, K_MEDIUMRAW) != 0)
	{
		fprintf(stderr, "%s: can't read %s's keyboard raw: %s\n", GAME, name,
				strerror(errno));
		SM_ConsoleRestore();
		return -1;
	}

	atexit(SM_ConsoleRestore);
	for (i = 0; i < sizeof(fatal) / sizeof(fatal[0]); i++)
		signal(fatal[i], fatal_signal);
	return 0;
}

int SM_KeyboardFd(void)
{
	return con;
}

/* K_MEDIUMRAW: a keycode below 128 is one byte, bit 7 set on release;
 * one above is three, the first 0 (or 0x80 on release), then the
 * keycode's high and low seven bits, each with bit 7 set */
void SM_PollKeyboard(void (*key)(int code, int pressed))
{
	static unsigned char seq[3];
	static int seq_len;
	unsigned char buf[64];
	ssize_t n, i;

	if (con < 0)
		return;
	while ((n = read(con, buf, sizeof(buf))) > 0)
	{
		for (i = 0; i < n; i++)
		{
			if (seq_len > 0)
			{
				seq[seq_len++] = buf[i];
				if (seq_len == 3)
				{
					key(((seq[1] & 0x7f) << 7) | (seq[2] & 0x7f),
						!(seq[0] & 0x80));
					seq_len = 0;
				}
			}
			else if ((buf[i] & 0x7f) == 0)
			{
				seq[0] = buf[i];
				seq_len = 1;
			}
			else
			{
				key(buf[i] & 0x7f, !(buf[i] & 0x80));
			}
		}
	}
}

/* ---------------------------------------------------------- event devices */

int SM_HasBit(const unsigned long *bits, int bit)
{
	return (bits[bit / (8 * sizeof(long))] >> (bit % (8 * sizeof(long)))) & 1;
}

/* The event devices in /dev/input order (event0, event1, ... event10) */
int SM_EventPaths(char paths[][32], int max)
{
	int found = 0, i;

	for (i = 0; i < 64 && found < max; i++)
	{
		snprintf(paths[found], sizeof(paths[0]), "/dev/input/event%d", i);
		if (access(paths[found], F_OK) == 0)
			found++;
	}
	return found;
}

/* The mouse goes through libinput, as on the desktop, so that its speed
 * and acceleration are the same in a game as there */
static struct libinput *mouse_li;
static struct libinput_device *mouse_dev;
static unsigned mouse_buttons;
static double mouse_left_x, mouse_left_y;
static int mouse_wheel_v120;

/* skinkmax-config's settings, libinput's own: ACCEL_SPEED= (-1 to 1) and
 * ACCEL_PROFILE= (adaptive or flat) in /etc/default/mouse, libinput's
 * defaults without them; read again as the file changes */
#define MOUSE_DIR "/etc/default"
#define MOUSE_FILE "mouse"
static int mouse_watch = -1;

static int mouse_open_restricted(const char *path, int flags, void *data)
{
	int fd = open(path, flags | O_CLOEXEC);

	(void)data;
	return fd < 0 ? -errno : fd;
}

static void mouse_close_restricted(int fd, void *data)
{
	(void)data;
	close(fd);
}

static const struct libinput_interface mouse_interface = {
	mouse_open_restricted,
	mouse_close_restricted,
};

static void mouse_settings(void)
{
	enum libinput_config_accel_profile profile =
		libinput_device_config_accel_get_default_profile(mouse_dev);
	double speed = libinput_device_config_accel_get_default_speed(mouse_dev);
	char line[64], name[16];
	double value;
	FILE *f = fopen(MOUSE_DIR "/" MOUSE_FILE, "r");

	if (f)
	{
		while (fgets(line, sizeof(line), f))
		{
			if (sscanf(line, "ACCEL_SPEED=%lf", &value) == 1 &&
				value >= -1 && value <= 1)
				speed = value;
			else if (sscanf(line, "ACCEL_PROFILE=%15[a-z]", name) == 1)
			{
				if (!strcmp(name, "flat"))
					profile = LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT;
				else if (!strcmp(name, "adaptive"))
					profile = LIBINPUT_CONFIG_ACCEL_PROFILE_ADAPTIVE;
			}
		}
		fclose(f);
	}
	libinput_device_config_accel_set_profile(mouse_dev, profile);
	libinput_device_config_accel_set_speed(mouse_dev, speed);
	printf("%s: mouse %s, speed %.2f, %s\n", GAME,
		   libinput_device_get_name(mouse_dev),
		   libinput_device_config_accel_get_speed(mouse_dev),
		   libinput_device_config_accel_get_profile(mouse_dev) ==
				   LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT
			   ? "flat"
			   : "adaptive");
}

/* The settings again if skinkmax-config has written them */
static void mouse_settings_changed(void)
{
	char buf[sizeof(struct inotify_event) + NAME_MAX + 1]
		__attribute__((aligned(__alignof__(struct inotify_event))));
	ssize_t n, i;
	int changed = 0;

	if (mouse_watch < 0)
		return;
	while ((n = read(mouse_watch, buf, sizeof(buf))) > 0)
	{
		for (i = 0; i < n;)
		{
			struct inotify_event *ev = (struct inotify_event *)(buf + i);

			if (ev->len && !strcmp(ev->name, MOUSE_FILE))
				changed = 1;
			i += sizeof(*ev) + ev->len;
		}
	}
	if (changed)
		mouse_settings();
}

int SM_MouseOpen(void)
{
	unsigned long rel[REL_MAX / (8 * sizeof(long)) + 1];
	unsigned long key[KEY_MAX / (8 * sizeof(long)) + 1];
	char paths[64][32];
	struct libinput_event *ev;
	int n, i, fd, is_mouse;

	if (mouse_dev)
		return 0;
	n = SM_EventPaths(paths, 64);
	for (i = 0; i < n && !mouse_dev; i++)
	{
		fd = open(paths[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0)
			continue;
		memset(rel, 0, sizeof(rel));
		memset(key, 0, sizeof(key));
		is_mouse = ioctl(fd, EVIOCGBIT(EV_REL, sizeof(rel)), rel) >= 0 &&
				   ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(key)), key) >= 0 &&
				   SM_HasBit(rel, REL_X) && SM_HasBit(rel, REL_Y) &&
				   SM_HasBit(key, BTN_LEFT);
		close(fd);
		if (!is_mouse)
			continue;
		if (!mouse_li)
			mouse_li = libinput_path_create_context(&mouse_interface, NULL);
		if (mouse_li)
			mouse_dev = libinput_path_add_device(mouse_li, paths[i]);
	}
	if (!mouse_dev)
	{
		if (mouse_li)
			libinput_unref(mouse_li);
		mouse_li = NULL;
		printf("%s: no mouse (none, or no access to /dev/input)\n", GAME);
		return -1;
	}
	libinput_device_ref(mouse_dev);
	/* its DEVICE_ADDED */
	libinput_dispatch(mouse_li);
	while ((ev = libinput_get_event(mouse_li)))
		libinput_event_destroy(ev);
	mouse_settings();
	mouse_watch = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
	if (mouse_watch >= 0 &&
		inotify_add_watch(mouse_watch, MOUSE_DIR,
						  IN_CLOSE_WRITE | IN_MOVED_TO | IN_DELETE) < 0)
	{
		close(mouse_watch);
		mouse_watch = -1;
	}
	return 0;
}

int SM_MouseFd(void)
{
	return mouse_li ? libinput_get_fd(mouse_li) : -1;
}

/* libinput's movement, in whole counts, the parts left over kept for the
 * next */
static void mouse_motion(struct libinput_event_pointer *p, int *dx, int *dy)
{
	int x, y;

	mouse_left_x += libinput_event_pointer_get_dx(p);
	mouse_left_y += libinput_event_pointer_get_dy(p);
	x = (int)mouse_left_x;
	y = (int)mouse_left_y;
	mouse_left_x -= x;
	mouse_left_y -= y;
	*dx += x;
	*dy += y;
}

/* The wheel's clicks, up positive as in evdev */
static int mouse_clicks(struct libinput_event_pointer *p)
{
	int clicks;

	if (!libinput_event_pointer_has_axis(p,
										 LIBINPUT_POINTER_AXIS_SCROLL_VERTICAL))
		return 0;
	mouse_wheel_v120 -= (int)libinput_event_pointer_get_scroll_value_v120(
		p, LIBINPUT_POINTER_AXIS_SCROLL_VERTICAL);
	clicks = mouse_wheel_v120 / 120;
	mouse_wheel_v120 -= clicks * 120;
	return clicks;
}

/* Button n of libinput's BTN_ code: 0 left, 1 right, 2 middle, 3 side,
   4 extra, or -1 */
static int mouse_button(struct libinput_event_pointer *p, int *pressed)
{
	uint32_t code = libinput_event_pointer_get_button(p);

	*pressed = libinput_event_pointer_get_button_state(p) ==
			   LIBINPUT_BUTTON_STATE_PRESSED;
	if (code < BTN_LEFT || code > BTN_EXTRA)
		return -1;
	if (code <= BTN_MIDDLE)
	{
		unsigned bit = 1u << (code - BTN_LEFT);

		if (*pressed)
			mouse_buttons |= bit;
		else
			mouse_buttons &= ~bit;
	}
	return code - BTN_LEFT;
}

void SM_PollMouse(int *dx, int *dy, unsigned *buttons, int *wheel)
{
	struct libinput_event *ev;
	int pressed;

	*dx = *dy = *wheel = 0;
	if (mouse_li)
	{
		mouse_settings_changed();
		libinput_dispatch(mouse_li);
		while ((ev = libinput_get_event(mouse_li)))
		{
			struct libinput_event_pointer *p =
				libinput_event_get_pointer_event(ev);

			switch (libinput_event_get_type(ev))
			{
			case LIBINPUT_EVENT_POINTER_MOTION:
				mouse_motion(p, dx, dy);
				break;
			case LIBINPUT_EVENT_POINTER_SCROLL_WHEEL:
				*wheel += mouse_clicks(p);
				break;
			case LIBINPUT_EVENT_POINTER_BUTTON:
				mouse_button(p, &pressed);
				break;
			default:
				break;
			}
			libinput_event_destroy(ev);
		}
	}
	*buttons = mouse_buttons;
}

/* Movement is gathered up and passed on before each button or wheel
 * event, and at the end, so they keep their order */
void SM_PollMouseEvents(void (*moved)(int dx, int dy),
						void (*button)(int n, int pressed),
						void (*wheel)(int clicks))
{
	struct libinput_event *ev;
	int dx = 0, dy = 0, n, pressed, clicks;

	if (!mouse_li)
		return;
	mouse_settings_changed();
	libinput_dispatch(mouse_li);
	while ((ev = libinput_get_event(mouse_li)))
	{
		struct libinput_event_pointer *p = libinput_event_get_pointer_event(ev);

		switch (libinput_event_get_type(ev))
		{
		case LIBINPUT_EVENT_POINTER_MOTION:
			mouse_motion(p, &dx, &dy);
			break;
		case LIBINPUT_EVENT_POINTER_SCROLL_WHEEL:
			clicks = mouse_clicks(p);
			if (!clicks)
				break;
			if ((dx || dy) && moved)
				moved(dx, dy);
			dx = dy = 0;
			if (wheel)
				wheel(clicks);
			break;
		case LIBINPUT_EVENT_POINTER_BUTTON:
			if ((dx || dy) && moved)
				moved(dx, dy);
			dx = dy = 0;
			n = mouse_button(p, &pressed);
			if (n >= 0 && button)
				button(n, pressed);
			break;
		default:
			break;
		}
		libinput_event_destroy(ev);
	}
	if ((dx || dy) && moved)
		moved(dx, dy);
}
