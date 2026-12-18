/*
 * Xargon on Skink Max: the keyboard, as the game's KEYBOARD.C had it
 * (the original source, released by Allen Pilgrim in 2008), and the pad
 * as keys on it:
 *
 *   keydown  : its interrupt 9 handler's table, keydown[0][scancode] 1
 *              while the key is down, the extended keys (E0) at their
 *              plain codes, as its handler stored them
 *   k_pressed, k_read, k_status : the BIOS's (interrupt 16h's), a key
 *              typed as its ASCII code, or 128 + its scancode where it
 *              has none; the shift keys' states
 *   keys     : the console's the game runs on (libskinkmax), Linux's keycodes
 *              being the PC's scancodes, the extended keys' put at their
 *              plain codes; the console's repeat typed as the BIOS's
 *   pad      : the first pad libskinkmax finds; its d-pad,
 *              hat and left stick as the arrow keys, A as Ctrl (jump), B
 *              and X as Shift (fire), Y and Select as Enter (the
 *              inventory), Start as Escape (the menu)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or (at
 * your option) any later version.
 */

#include <string.h>
#include <linux/input.h>

#include <libskinkmax.h>

#include "../src/port.h"
#include "../src/include/keyboard.h"

char k_rshift, k_lshift, k_shift, k_ctrl, k_alt, k_numlock;
unsigned char keydown[2][256];

/* ------------------------------------------------------------ the keys */

/* Linux's keycodes above the PC's first 88 scancodes, at the plain
   scancodes the game's handler stored them at (it dropped E0) */
static int scancode(int code)
{
	if (code < 0x59) return code;
	switch (code) {
	case KEY_KPENTER: return 0x1c;
	case KEY_RIGHTCTRL: return 0x1d;
	case KEY_KPSLASH: return 0x35;
	case KEY_RIGHTALT: return 0x38;
	case KEY_HOME: return 0x47;
	case KEY_UP: return 0x48;
	case KEY_PAGEUP: return 0x49;
	case KEY_LEFT: return 0x4b;
	case KEY_RIGHT: return 0x4d;
	case KEY_END: return 0x4f;
	case KEY_DOWN: return 0x50;
	case KEY_PAGEDOWN: return 0x51;
	case KEY_INSERT: return 0x52;
	case KEY_DELETE: return 0x53;
	}
	return 0;
}

/* The BIOS's ASCII codes for scancodes 0x00 to 0x39 on a US keyboard,
   unshifted and shifted */
static const char ascii[2][0x3a] = {
	{ 0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', 8, 9,
	  'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', 13, 0, 'a', 's',
	  'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0, '\\', 'z', 'x', 'c', 'v',
	  'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' ' },
	{ 0, 27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', 8, 0,
	  'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', 13, 0, 'A', 'S',
	  'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~', 0, '|', 'Z', 'X', 'C', 'V',
	  'B', 'N', 'M', '<', '>', '?', 0, '*', 0, ' ' },
};

/* The BIOS's buffer: what k_read returns for each key typed */
#define BUFFER 32
static int buffer[BUFFER];
static int buffer_head, buffer_count;

static int is_modifier(int scan)
{
	return scan == 0x1d || scan == 0x2a || scan == 0x36 || scan == 0x38 ||
		scan == 0x3a || scan == 0x45 || scan == 0x46;
}

/* A key typed, as interrupt 16h's AL (its ASCII code) or else AH (its
   scancode), as k_read gave them */
static void type_key(int scan)
{
	int shift = keydown[0][0x2a] || keydown[0][0x36];
	int c = 0;

	if (is_modifier(scan)) return;
	if (keydown[0][0x38]) {
		c = 0;	/* Alt and a key: the scancode alone */
	} else if (scan < 0x3a) {
		c = (unsigned char)ascii[shift][scan];
		if (keydown[0][0x1d] && c >= 'a' && c <= 'z') c -= 'a' - 1;
		else if (keydown[0][0x1d] && c >= 'A' && c <= 'Z') c -= 'A' - 1;
	} else if (scan == 0x4a) {
		c = '-';
	} else if (scan == 0x4e) {
		c = '+';
	}
	if (c == 0) c = 128 | scan;
	if (buffer_count == BUFFER) return;
	buffer[(buffer_head + buffer_count) % BUFFER] = c;
	buffer_count++;
}

static void key_event(int scan, int pressed)
{
	if (!scan) return;
	keydown[0][scan] = pressed;
	if (pressed) type_key(scan);
}

static void keyboard_key(int code, int pressed)
{
	key_event(scancode(code), pressed);
}

/* ------------------------------------------------------------- the pad */

static SM_Pad *pad;
static int pad_held[4][3];	/* left, right, up, down: from the d-pad, hat, stick */

static const struct {
	unsigned short code;
	unsigned char scan;
} pad_buttons[] = {
	{ BTN_SOUTH, 0x1d },	/* A: Ctrl, jump */
	{ BTN_EAST, 0x2a },	/* B: Shift, fire */
	{ BTN_WEST, 0x2a },	/* X: Shift, fire */
	{ BTN_NORTH, 0x1c },	/* Y: Enter, the inventory */
	{ BTN_SELECT, 0x1c },	/* Select: Enter */
	{ BTN_START, 0x01 },	/* Start: Escape, the menu */
};

/* Several buttons on one key: down while any is */
static unsigned char pad_count[256];

static void pad_key(int scan, int pressed)
{
	if (pressed) {
		if (pad_count[scan]++ == 0 && !keydown[0][scan]) key_event(scan, 1);
	} else if (pad_count[scan] > 0) {
		if (--pad_count[scan] == 0) key_event(scan, 0);
	}
}

static const unsigned char dir_scan[4] = { 0x4b, 0x4d, 0x48, 0x50 };

/* One of the d-pad's, hat's and stick's directions held or let go */
static void pad_direction(int dir, int source, int held)
{
	if (pad_held[dir][source] == held) return;
	pad_held[dir][source] = held;
	pad_key(dir_scan[dir], held);
}

/* The stick past half way */
static void pad_stick(int code, int v)
{
	pad_direction(code == ABS_X ? 0 : 2, 2, v < -16384);
	pad_direction(code == ABS_X ? 1 : 3, 2, v > 16384);
}

static void pad_event(SM_Pad *p, int type, int code, int v, void *user)
{
	size_t b;

	(void)p;
	(void)user;
	if (type == EV_ABS) {
		switch (code) {
		case ABS_X:
		case ABS_Y:
			pad_stick(code, v);
			break;
		case ABS_HAT0X:
			pad_direction(0, 1, v < 0);
			pad_direction(1, 1, v > 0);
			break;
		case ABS_HAT0Y:
			pad_direction(2, 1, v < 0);
			pad_direction(3, 1, v > 0);
			break;
		}
	} else if (type == EV_KEY) {
		switch (code) {
		case BTN_DPAD_LEFT: pad_direction(0, 0, v); break;
		case BTN_DPAD_RIGHT: pad_direction(1, 0, v); break;
		case BTN_DPAD_UP: pad_direction(2, 0, v); break;
		case BTN_DPAD_DOWN: pad_direction(3, 0, v); break;
		}
		for (b = 0; b < sizeof(pad_buttons) / sizeof(pad_buttons[0]); b++)
			if (pad_buttons[b].code == code)
				pad_key(pad_buttons[b].scan, v);
	}
}

/* ----------------------------------------------------------- the calls */

static void poll(void)
{
	SM_PollKeyboard(keyboard_key);
	SM_PadPoll(pad, pad_event, NULL);
}

int k_pressed(void)
{
	poll();
	vga_show();
	return buffer_count ? buffer[buffer_head] : 0;
}

int k_read(void)
{
	int c;

	while (!k_pressed()) SM_Sleep(5);
	c = buffer[buffer_head];
	buffer_head = (buffer_head + 1) % BUFFER;
	buffer_count--;
	return c;
}

void k_status(void)
{
	poll();
	k_rshift = keydown[0][0x36];
	k_lshift = keydown[0][0x2a];
	k_ctrl = keydown[0][0x1d];
	k_alt = keydown[0][0x38];
	k_numlock = 0;
	k_shift = k_rshift | k_lshift;
}

/* The game's handler on interrupt 9: the pad opened with it */
void installhandler(unsigned char status)
{
	if (!pad) pad = SM_PadOpen(0);
}

void removehandler(void)
{
	SM_PadClose(pad);
	pad = NULL;
}
