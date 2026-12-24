/*
 * libskinkmax-txt: textscreen's txt_sdl.c on libskinkmax (see
 * skinkmax-txt.h). Chocolate Doom 3.1.1's txt_sdl.c, its drawing, keys,
 * mouse and string functions, with libskinkmax's framebuffer, console
 * keyboard, mouse and pads in place of SDL's window, renderer and events; its
 * fonts, code page and key names are textscreen's own (fonts/normal.h,
 * fonts/codepage.h, doomkeys.h).
 *
 * Copyright (C) 2005-2014 Simon Howard
 * Copyright (C) 2026 Skink Max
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

#include <ctype.h>
#include <poll.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libskinkmax.h>

#include "doomkeys.h"
#include "skinkmax-txt.h"

typedef struct
{
	const char *name;
	const uint8_t *data;
	unsigned int w;
	unsigned int h;
} txt_font_t;

#include "fonts/normal.h"
#include "fonts/codepage.h"

#define arrlen(array) (sizeof(array) / sizeof(*array))

/* textscreen's (txt_main.h), the same in every copy */
#define TXT_SCREEN_W 80
#define TXT_SCREEN_H 25
#define TXT_MOUSE_BASE 256
#define TXT_MOUSE_LEFT (TXT_MOUSE_BASE + 0)
#define TXT_MOUSE_RIGHT (TXT_MOUSE_BASE + 1)
#define TXT_MOUSE_MIDDLE (TXT_MOUSE_BASE + 2)
#define TXT_MOUSE_SCROLLUP (TXT_MOUSE_BASE + 3)
#define TXT_MOUSE_SCROLLDOWN (TXT_MOUSE_BASE + 4)
#define TXT_MOUSE_X1 (TXT_MOUSE_BASE + 5)
#define TXT_MOUSE_X2 (TXT_MOUSE_BASE + 6)
#define TXT_UNICODE_BASE 512
#define TXT_UNICODE_TO_KEY(u) ((u) < 128 ? (u) : ((u) - 128 + TXT_UNICODE_BASE))

enum
{
	TXT_INPUT_NORMAL,
	TXT_INPUT_RAW,
	TXT_INPUT_TEXT,
};

enum
{
	TXT_MOD_SHIFT,
	TXT_MOD_CTRL,
	TXT_MOD_ALT,
};

/* Time between character blinks in ms */
#define BLINK_PERIOD 250

static const txt_font_t *font = &normal_font;
#define SCREEN_PIXELS_W (TXT_SCREEN_W * 8)
#define SCREEN_PIXELS_H (TXT_SCREEN_H * 16)

static unsigned char *screendata;
/* The picture, drawn here, then copied to the framebuffer */
static uint8_t *screenbuffer;
static int input_mode = TXT_INPUT_NORMAL;
/* The 16 colours, for the screen set up again (SMT_Resume) */
static uint8_t palette[16][3];
static int have_mouse;
/* The mouse in pixels, its cell drawn in inverse */
static int mouse_x = SCREEN_PIXELS_W / 2, mouse_y = SCREEN_PIXELS_H / 2;
static int shift, ctrl, alt, caps;

/* Unicode key mapping; see codepage.h. */
static const short code_page_to_unicode[] = CODE_PAGE_TO_UNICODE;

/* String names of keys */
static const struct
{
	int key;
	const char *name;
} key_names[] = KEY_NAMES_ARRAY;

static const unsigned char default_colors[16][3] = {
	{0x00, 0x00, 0x00}, /* 0: Black */
	{0x00, 0x00, 0xaa}, /* 1: Blue */
	{0x00, 0xaa, 0x00}, /* 2: Green */
	{0x00, 0xaa, 0xaa}, /* 3: Cyan */
	{0xaa, 0x00, 0x00}, /* 4: Red */
	{0xaa, 0x00, 0xaa}, /* 5: Magenta */
	{0xaa, 0x55, 0x00}, /* 6: Brown */
	{0xaa, 0xaa, 0xaa}, /* 7: Grey */
	{0x55, 0x55, 0x55}, /* 8: Dark grey */
	{0x55, 0x55, 0xff}, /* 9: Bright blue */
	{0x55, 0xff, 0x55}, /* 10: Bright green */
	{0x55, 0xff, 0xff}, /* 11: Bright cyan */
	{0xff, 0x55, 0x55}, /* 12: Bright red */
	{0xff, 0x55, 0xff}, /* 13: Bright magenta */
	{0xff, 0xff, 0x55}, /* 14: Yellow */
	{0xff, 0xff, 0xff}, /* 15: Bright white */
};

/*
 * Linux's keycodes (linux/input-event-codes.h, whose names doomkeys.h's
 * share) as textscreen's keys, as txt_sdl.c's TranslateScancode gives
 * them for SDL's: a US keyboard's
 */
static const int keycode_to_key[] = {
	0, KEY_ESCAPE, '1', '2', '3', '4', '5', '6',         /* 0-7 */
	'7', '8', '9', '0', KEY_MINUS, KEY_EQUALS, KEY_BACKSPACE, KEY_TAB,
	'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',              /* 16-23 */
	'o', 'p', '[', ']', KEY_ENTER, KEY_RCTRL, 'a', 's',
	'd', 'f', 'g', 'h', 'j', 'k', 'l', ';',              /* 32-39 */
	'\'', '`', KEY_RSHIFT, '\\', 'z', 'x', 'c', 'v',
	'b', 'n', 'm', ',', '.', '/', KEY_RSHIFT, KEYP_MULTIPLY, /* 48-55 */
	KEY_LALT, ' ', KEY_CAPSLOCK, KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5,
	KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_NUMLOCK, KEY_SCRLCK,
	KEYP_7,                                              /* 64-71 */
	KEYP_8, KEYP_9, KEYP_MINUS, KEYP_4, KEYP_5, KEYP_6, KEYP_PLUS, KEYP_1,
	KEYP_2, KEYP_3, KEYP_0, KEYP_PERIOD, 0, 0, KEY_NONUSBACKSLASH,
	KEY_F11,                                             /* 80-87 */
	KEY_F12, 0, 0, 0, 0, 0, 0, 0,
	KEYP_ENTER, KEY_RCTRL, KEYP_DIVIDE, KEY_PRTSCR, KEY_RALT, 0, KEY_HOME,
	KEY_UPARROW,                                         /* 96-103 */
	KEY_PGUP, KEY_LEFTARROW, KEY_RIGHTARROW, KEY_END, KEY_DOWNARROW,
	KEY_PGDN, KEY_INS, KEY_DEL,
	0, 0, 0, 0, 0, KEYP_EQUALS, 0, KEY_PAUSE,            /* 112-119 */
};

/* The same keys' text, as SDL's text input gives a US keyboard's: without
   shift, then with it; the keypad's with Num Lock on */
static const char keycode_text[][2] = {
	[2] = {'1', '!'},   [3] = {'2', '@'},   [4] = {'3', '#'},
	[5] = {'4', '$'},   [6] = {'5', '%'},   [7] = {'6', '^'},
	[8] = {'7', '&'},   [9] = {'8', '*'},   [10] = {'9', '('},
	[11] = {'0', ')'},  [12] = {'-', '_'},  [13] = {'=', '+'},
	[16] = {'q', 'Q'},  [17] = {'w', 'W'},  [18] = {'e', 'E'},
	[19] = {'r', 'R'},  [20] = {'t', 'T'},  [21] = {'y', 'Y'},
	[22] = {'u', 'U'},  [23] = {'i', 'I'},  [24] = {'o', 'O'},
	[25] = {'p', 'P'},  [26] = {'[', '{'},  [27] = {']', '}'},
	[30] = {'a', 'A'},  [31] = {'s', 'S'},  [32] = {'d', 'D'},
	[33] = {'f', 'F'},  [34] = {'g', 'G'},  [35] = {'h', 'H'},
	[36] = {'j', 'J'},  [37] = {'k', 'K'},  [38] = {'l', 'L'},
	[39] = {';', ':'},  [40] = {'\'', '"'}, [41] = {'`', '~'},
	[43] = {'\\', '|'}, [44] = {'z', 'Z'},  [45] = {'x', 'X'},
	[46] = {'c', 'C'},  [47] = {'v', 'V'},  [48] = {'b', 'B'},
	[49] = {'n', 'N'},  [50] = {'m', 'M'},  [51] = {',', '<'},
	[52] = {'.', '>'},  [53] = {'/', '?'},  [55] = {'*', '*'},
	[57] = {' ', ' '},  [71] = {'7', '7'},  [72] = {'8', '8'},
	[73] = {'9', '9'},  [74] = {'-', '-'},  [75] = {'4', '4'},
	[76] = {'5', '5'},  [77] = {'6', '6'},  [78] = {'+', '+'},
	[79] = {'1', '1'},  [80] = {'2', '2'},  [81] = {'3', '3'},
	[82] = {'0', '0'},  [83] = {'.', '.'},  [86] = {'\\', '|'},
	[98] = {'/', '/'},
};

/* Linux's keycodes for the keys txt_sdl.c treats apart */
enum
{
	CODE_BACKSPACE = 14,
	CODE_ENTER = 28,
	CODE_LEFTCTRL = 29,
	CODE_LEFTSHIFT = 42,
	CODE_RIGHTSHIFT = 54,
	CODE_LEFTALT = 56,
	CODE_CAPSLOCK = 58,
	CODE_KPENTER = 96,
	CODE_RIGHTCTRL = 97,
	CODE_RIGHTALT = 100,
	CODE_ESC = 1,
};

/* The keys and mouse buttons waiting, as TXT_GetChar returns them */
static int queue[64];
static unsigned queue_head, queue_tail;

static void Queue(int key)
{
	if (queue_tail - queue_head < arrlen(queue))
		queue[queue_tail++ % arrlen(queue)] = key;
}

static int Now(void)
{
	return (int)(SM_Micros() / 1000);
}

int SMT_Init(const unsigned char (*colors)[3])
{
	if (SM_FbSetMode(SCREEN_PIXELS_W, SCREEN_PIXELS_H, 8) != 0)
		return 0;
	have_mouse = SM_MouseOpen() == 0;

	// SM_FbPresent reads a word past the last row
	screenbuffer = calloc(SCREEN_PIXELS_W * SCREEN_PIXELS_H + 8, 1);
	screendata = calloc(TXT_SCREEN_W * TXT_SCREEN_H, 2);
	if (!screenbuffer || !screendata)
	{
		fprintf(stderr, "libskinkmax-txt: no memory for the screen\n");
		SMT_Shutdown();
		return 0;
	}
	memcpy(palette, colors ? colors : default_colors, sizeof(palette));
	SM_FbSetColors(0, 16, &palette[0][0]);
	queue_head = queue_tail = 0;
	input_mode = TXT_INPUT_NORMAL;
	return 1;
}

void SMT_Shutdown(void)
{
	free(screendata);
	screendata = NULL;
	if (screenbuffer)
	{
		memset(screenbuffer, 0, SCREEN_PIXELS_W * SCREEN_PIXELS_H);
		SM_FbPresent(screenbuffer, SCREEN_PIXELS_W);
	}
	free(screenbuffer);
	screenbuffer = NULL;
}

void TXT_SetColor(int color, int r, int g, int b)
{
	if (color < 0 || color >= 16)
		return;
	palette[color][0] = (uint8_t)r;
	palette[color][1] = (uint8_t)g;
	palette[color][2] = (uint8_t)b;
	SM_FbSetColors(color, 1, palette[color]);
}


unsigned char *TXT_GetScreenData(void)
{
	return screendata;
}

static void UpdateCharacter(int x, int y, int inverse)
{
	unsigned char character;
	const uint8_t *p;
	uint8_t *s, *s1;
	unsigned int bit;
	int bg, fg;
	unsigned int x1, y1;

	p = &screendata[(y * TXT_SCREEN_W + x) * 2];
	character = p[0];

	fg = p[1] & 0xf;
	bg = (p[1] >> 4) & 0xf;

	if (bg & 0x8)
	{
		// blinking

		bg &= ~0x8;

		if (((Now() / BLINK_PERIOD) % 2) == 0)
		{
			fg = bg;
		}
	}

	if (inverse)
	{
		fg ^= 0x7;
		bg ^= 0x7;
	}

	// How many bytes per line?
	p = &font->data[(character * font->w * font->h) / 8];
	bit = 0;

	s = screenbuffer + (y * font->h * SCREEN_PIXELS_W) + (x * font->w);

	for (y1 = 0; y1 < font->h; ++y1)
	{
		s1 = s;

		for (x1 = 0; x1 < font->w; ++x1)
		{
			if (*p & (1 << bit))
			{
				*s1++ = fg;
			}
			else
			{
				*s1++ = bg;
			}

			++bit;
			if (bit == 8)
			{
				++p;
				bit = 0;
			}
		}

		s += SCREEN_PIXELS_W;
	}
}

static int LimitToRange(int val, int min, int max)
{
	if (val < min)
	{
		return min;
	}
	else if (val > max)
	{
		return max;
	}
	else
	{
		return val;
	}
}

void TXT_GetMousePosition(int *x, int *y)
{
	*x = mouse_x / (int)font->w;
	*y = mouse_y / (int)font->h;
}

void TXT_UpdateScreenArea(int x, int y, int w, int h)
{
	int x1, y1;
	int x_end;
	int y_end;
	int mx, my;

	if (!screenbuffer)
		return;

	x_end = LimitToRange(x + w, 0, TXT_SCREEN_W);
	y_end = LimitToRange(y + h, 0, TXT_SCREEN_H);
	x = LimitToRange(x, 0, TXT_SCREEN_W);
	y = LimitToRange(y, 0, TXT_SCREEN_H);

	for (y1 = y; y1 < y_end; ++y1)
	{
		for (x1 = x; x1 < x_end; ++x1)
		{
			UpdateCharacter(x1, y1, 0);
		}
	}

	// The mouse pointer, as DOS's in text mode: its cell in inverse.
	// The cell it left is drawn again with the screen, as textscreen
	// redraws the whole screen once the mouse has moved.
	if (have_mouse)
	{
		TXT_GetMousePosition(&mx, &my);
		UpdateCharacter(mx, my, 1);
	}

	SM_FbPresent(screenbuffer, SCREEN_PIXELS_W);
}

void TXT_UpdateScreen(void)
{
	TXT_UpdateScreenArea(0, 0, TXT_SCREEN_W, TXT_SCREEN_H);
}

void SMT_Suspend(void)
{
	SM_ConsoleRestore();
}

int SMT_Resume(void)
{
	if (!screendata)
		return 0;
	if (SM_FbSetMode(SCREEN_PIXELS_W, SCREEN_PIXELS_H, 8) != 0)
		return 0;
	SM_FbSetColors(0, 16, &palette[0][0]);
	TXT_UpdateScreen();
	return 1;
}

/* A key down, as txt_sdl.c's TXT_GetChar takes SDL_KEYDOWN for each
   input mode */
static void KeyDown(int code)
{
	int key = 0;

	if (code >= 0 && code < (int)arrlen(keycode_to_key))
		key = keycode_to_key[code];

	switch (input_mode)
	{
	case TXT_INPUT_RAW:
	case TXT_INPUT_NORMAL:
		if (key)
			Queue(key);
		break;
	case TXT_INPUT_TEXT:
		// We ignore key inputs in this mode, except for a
		// few special cases needed during text input:
		if (code == CODE_ESC || code == CODE_BACKSPACE ||
			code == CODE_ENTER || code == CODE_KPENTER)
		{
			Queue(key);
		}
		else if (code < (int)arrlen(keycode_text) && keycode_text[code][0] &&
				 !ctrl && !alt)
		{
			int c = keycode_text[code][shift];

			if (caps && isalpha(c))
				c = keycode_text[code][!shift];
			Queue(TXT_UNICODE_TO_KEY(c));
		}
		break;
	}
}

static void Key(int code, int pressed)
{
	switch (code)
	{
	case CODE_LEFTSHIFT:
	case CODE_RIGHTSHIFT:
		shift = pressed;
		break;
	case CODE_LEFTCTRL:
	case CODE_RIGHTCTRL:
		ctrl = pressed;
		break;
	case CODE_LEFTALT:
	case CODE_RIGHTALT:
		alt = pressed;
		break;
	case CODE_CAPSLOCK:
		if (pressed)
			caps = !caps;
		break;
	}
	if (pressed)
		KeyDown(code);
}

static void MouseMoved(int dx, int dy)
{
	int x, y, nx, ny;

	TXT_GetMousePosition(&x, &y);
	mouse_x = LimitToRange(mouse_x + dx, 0, SCREEN_PIXELS_W - 1);
	mouse_y = LimitToRange(mouse_y + dy, 0, SCREEN_PIXELS_H - 1);
	TXT_GetMousePosition(&nx, &ny);
	// The mouse in another cell: 0, as txt_sdl.c's TXT_GetChar returns
	// for SDL_MOUSEMOTION, so that the screen is drawn again
	if (nx != x || ny != y)
		Queue(0);
}

/* libskinkmax's buttons (0 left, 1 right, 2 middle, 3 side, 4 extra) as
   txt_sdl.c's SDLButtonToTXTButton has SDL's */
static void MouseButton(int n, int pressed)
{
	static const int buttons[] = {TXT_MOUSE_LEFT, TXT_MOUSE_RIGHT,
								  TXT_MOUSE_MIDDLE, TXT_MOUSE_X1,
								  TXT_MOUSE_X2};

	if (pressed && n >= 0 && n < (int)arrlen(buttons))
		Queue(buttons[n]);
}

static void MouseWheel(int clicks)
{
	Queue(clicks > 0 ? TXT_MOUSE_SCROLLUP : TXT_MOUSE_SCROLLDOWN);
}

int SMT_GetChar(void)
{
	SM_PollKeyboard(Key);
	if (have_mouse)
		SM_PollMouseEvents(MouseMoved, MouseButton, MouseWheel);

	if (queue_head == queue_tail)
		return -1;
	return queue[queue_head++ % arrlen(queue)];
}

/* The gamepads, by their index: their buttons and axes at the last look,
 * and whether they've had one */
#define MAX_PADS 8

static struct
{
	int seen;
	int button[SM_CONTROLLER_BUTTONS];
	int axis[SM_CONTROLLER_AXES];
} pads[MAX_PADS];

/* The pad, if it's a gamepad. Opened again each time (libskinkmax gives
 * the one already open), as a game may close its own */
static SM_Pad *Gamepad(int index)
{
	SM_Pad *pad = SM_PadOpen(index);

	return pad != NULL && SM_PadIsController(pad) ? pad : NULL;
}

void SMT_PollPads(void (*event)(int pad, int type, int which, int value,
								void *user),
				  void *user)
{
	int i, j, now;

	for (i = 0; i < SM_PadCount() && i < MAX_PADS; i++)
	{
		SM_Pad *pad = Gamepad(i);

		if (pad == NULL)
			continue;
		SM_PadPoll(pad, NULL, NULL);
		for (j = 0; j < SM_CONTROLLER_BUTTONS; j++)
		{
			now = SM_PadControllerButton(pad, j);
			if (pads[i].seen && now != pads[i].button[j] && event)
				event(i, SMT_PAD_BUTTON, j, now, user);
			pads[i].button[j] = now;
		}
		for (j = 0; j < SM_CONTROLLER_AXES; j++)
		{
			now = SM_PadControllerAxis(pad, j);
			if (pads[i].seen && now != pads[i].axis[j] && event)
				event(i, SMT_PAD_AXIS, j, now, user);
			pads[i].axis[j] = now;
		}
		pads[i].seen = 1;
	}
}

int SMT_PadFds(int *fds, int max)
{
	int i, n = 0;

	for (i = 0; i < SM_PadCount() && i < MAX_PADS && n < max; i++)
	{
		SM_Pad *pad = Gamepad(i);

		if (pad != NULL)
			fds[n++] = SM_PadFd(pad);
	}
	return n;
}

int TXT_GetModifierState(int mod)
{
	switch (mod)
	{
	case TXT_MOD_SHIFT:
		return shift;
	case TXT_MOD_CTRL:
		return ctrl;
	case TXT_MOD_ALT:
		return alt;
	default:
		return 0;
	}
}

int TXT_UnicodeCharacter(unsigned int c)
{
	unsigned int i;

	// Check the code page mapping to see if this character maps
	// to anything.

	for (i = 0; i < arrlen(code_page_to_unicode); ++i)
	{
		if ((unsigned)code_page_to_unicode[i] == c)
		{
			return i;
		}
	}

	return -1;
}

/* txt_sdl.c's NameForKey: its overrides, then its US English names (SDL's
   names for a US keyboard's keys, as short as these, are the same) */
static const char *NameForKey(int key)
{
	unsigned int i;

	// Overrides purely for aesthetical reasons, so that default
	// window accelerator keys match those of setup.exe.
	switch (key)
	{
	case KEY_ESCAPE:
		return "ESC";
	case KEY_ENTER:
		return "ENTER";
	default:
		break;
	}

	for (i = 0; i < arrlen(key_names); ++i)
	{
		if (key_names[i].key == key)
		{
			return key_names[i].name;
		}
	}

	return NULL;
}

void TXT_StringCopy(char *dest, const char *src, size_t dest_len);
int TXT_snprintf(char *buf, size_t buf_len, const char *s, ...);

void TXT_GetKeyDescription(int key, char *buf, size_t buf_len)
{
	const char *keyname;
	int i;

	keyname = NameForKey(key);

	if (keyname != NULL)
	{
		TXT_StringCopy(buf, keyname, buf_len);

		// Key description should be all-uppercase to match setup.exe.
		for (i = 0; buf[i] != '\0'; ++i)
		{
			buf[i] = toupper(buf[i]);
		}
	}
	else
	{
		TXT_snprintf(buf, buf_len, "??%i", key);
	}
}

// Searches the desktop screen buffer to determine whether there are any
// blinking characters.

int TXT_ScreenHasBlinkingChars(void)
{
	int x, y;
	unsigned char *p;

	if (!screendata)
		return 0;

	// Check all characters in screen buffer

	for (y = 0; y < TXT_SCREEN_H; ++y)
	{
		for (x = 0; x < TXT_SCREEN_W; ++x)
		{
			p = &screendata[(y * TXT_SCREEN_W + x) * 2];

			if (p[1] & 0x80)
			{
				// This character is blinking

				return 1;
			}
		}
	}

	// None found

	return 0;
}

// Sleeps until an event is received, the screen needs to be redrawn,
// or until timeout expires (if timeout != 0)

void SMT_Sleep(int timeout, const int *fds, int nfds)
{
	struct pollfd pfd[16];
	int n = 0, i;

	if (queue_head != queue_tail)
		return;

	if (TXT_ScreenHasBlinkingChars())
	{
		int time_to_next_blink;

		time_to_next_blink = BLINK_PERIOD - (Now() % BLINK_PERIOD);

		// There are blinking characters on the screen, so we
		// must time out after a while

		if (timeout == 0 || timeout > time_to_next_blink)
		{
			// Add one so it is always positive

			timeout = time_to_next_blink + 1;
		}
	}

	if (SM_KeyboardFd() >= 0)
		pfd[n++].fd = SM_KeyboardFd();
	if (have_mouse && SM_MouseFd() >= 0)
		pfd[n++].fd = SM_MouseFd();
	for (i = 0; i < nfds && n < (int)arrlen(pfd); i++)
	{
		if (fds[i] >= 0)
			pfd[n++].fd = fds[i];
	}
	for (i = 0; i < n; i++)
		pfd[i].events = POLLIN;

	poll(pfd, n, timeout == 0 ? -1 : timeout);
}

void TXT_SetInputMode(int mode)
{
	input_mode = mode;
}

int SMT_GetInputMode(void)
{
	return input_mode;
}

/* No window: the console it runs on has no title */
void TXT_SetWindowTitle(const char *title)
{
	(void)title;
}

// Safe string functions.

void TXT_StringCopy(char *dest, const char *src, size_t dest_len)
{
	if (dest_len < 1)
	{
		return;
	}

	dest[dest_len - 1] = '\0';
	strncpy(dest, src, dest_len - 1);
}

void TXT_StringConcat(char *dest, const char *src, size_t dest_len)
{
	size_t offset;

	offset = strlen(dest);
	if (offset > dest_len)
	{
		offset = dest_len;
	}

	TXT_StringCopy(dest + offset, src, dest_len - offset);
}

// Safe, portable vsnprintf().
int TXT_vsnprintf(char *buf, size_t buf_len, const char *s, va_list args)
{
	int result;

	if (buf_len < 1)
	{
		return 0;
	}

	// Windows (and other OSes?) has a vsnprintf() that doesn't always
	// append a trailing \0. So we must do it, and write into a buffer
	// that is one byte shorter; otherwise this function is unsafe.
	result = vsnprintf(buf, buf_len, s, args);

	// If truncated, change the final char in the buffer to a \0.
	// A negative result indicates a truncated buffer on Windows.
	if (result < 0 || (size_t)result >= buf_len)
	{
		buf[buf_len - 1] = '\0';
		result = buf_len - 1;
	}

	return result;
}

// Safe, portable snprintf().
int TXT_snprintf(char *buf, size_t buf_len, const char *s, ...)
{
	va_list args;
	int result;
	va_start(args, s);
	result = TXT_vsnprintf(buf, buf_len, s, args);
	va_end(args);
	return result;
}
