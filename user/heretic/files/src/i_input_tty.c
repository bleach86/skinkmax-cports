//
// Copyright(C) 1993-1996 Id Software, Inc.
// Copyright(C) 2005-2014 Simon Howard
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//	DOOM keyboard input via linux tty
//
//      Skink Max: fbDOOM's (github.com/maximevince/fbDOOM), on Chocolate Doom
//      3.1.1's interface, in place of i_input.c's SDL keyboard: its
//      events as i_input.c posts them (data2 the key as a US keyboard has
//      it, data3 the character typed, while text input is on), its
//      variables, and the console's keycodes from libskinkmax.
//


#include <stdlib.h>
#include <ctype.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

#include <libskinkmax.h>

#include "config.h"
#include "deh_str.h"
#include "doomtype.h"
#include "doomkeys.h"
#include "i_input.h"
#include "i_input_tty.h"
#include "i_joystick.h"
#include "i_system.h"
#include "i_swap.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_config.h"
#include "m_misc.h"
#include "tables.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"

// i_input.c's: whether text input is being read (I_StartTextInput), the
// keyboard taken as a US one, vertical mouse movement left out (-novert),
// and the mouse's acceleration

static boolean text_input_enabled = true;

int novert = 0;

int vanilla_keyboard_mapping = true;

float mouse_acceleration = 2.0;
int mouse_threshold = 10;

// Is the shift key currently down?

static int shiftdown = 0;

// Lookup table for mapping Linux keycodes (the console's K_MEDIUMRAW) to
// their doom keycode. Skink Max: every key Chocolate Doom 2.1.0 maps, as it
// maps them; Ctrl fires and Space uses, as in DOS Doom
static const char at_to_doom[] =
{
    /* 0x00 */ 0x00,
    /* 0x01 */ KEY_ESCAPE,
    /* 0x02 */ '1',
    /* 0x03 */ '2',
    /* 0x04 */ '3',
    /* 0x05 */ '4',
    /* 0x06 */ '5',
    /* 0x07 */ '6',
    /* 0x08 */ '7',
    /* 0x09 */ '8',
    /* 0x0a */ '9',
    /* 0x0b */ '0',
    /* 0x0c */ '-',
    /* 0x0d */ '=',
    /* 0x0e */ KEY_BACKSPACE,
    /* 0x0f */ KEY_TAB,
    /* 0x10 */ 'q',
    /* 0x11 */ 'w',
    /* 0x12 */ 'e',
    /* 0x13 */ 'r',
    /* 0x14 */ 't',
    /* 0x15 */ 'y',
    /* 0x16 */ 'u',
    /* 0x17 */ 'i',
    /* 0x18 */ 'o',
    /* 0x19 */ 'p',
    /* 0x1a */ '[',
    /* 0x1b */ ']',
    /* 0x1c */ KEY_ENTER,
    /* 0x1d */ KEY_RCTRL,
    /* 0x1e */ 'a',
    /* 0x1f */ 's',
    /* 0x20 */ 'd',
    /* 0x21 */ 'f',
    /* 0x22 */ 'g',
    /* 0x23 */ 'h',
    /* 0x24 */ 'j',
    /* 0x25 */ 'k',
    /* 0x26 */ 'l',
    /* 0x27 */ ';',
    /* 0x28 */ '\'',
    /* 0x29 */ '`',
    /* 0x2a */ KEY_RSHIFT,
    /* 0x2b */ '\\',
    /* 0x2c */ 'z',
    /* 0x2d */ 'x',
    /* 0x2e */ 'c',
    /* 0x2f */ 'v',
    /* 0x30 */ 'b',
    /* 0x31 */ 'n',
    /* 0x32 */ 'm',
    /* 0x33 */ ',',
    /* 0x34 */ '.',
    /* 0x35 */ '/',
    /* 0x36 */ KEY_RSHIFT,
    /* 0x37 */ KEYP_MULTIPLY,
    /* 0x38 */ KEY_LALT,
    /* 0x39 */ ' ',
    /* 0x3a */ KEY_CAPSLOCK,
    /* 0x3b */ KEY_F1,
    /* 0x3c */ KEY_F2,
    /* 0x3d */ KEY_F3,
    /* 0x3e */ KEY_F4,
    /* 0x3f */ KEY_F5,
    /* 0x40 */ KEY_F6,
    /* 0x41 */ KEY_F7,
    /* 0x42 */ KEY_F8,
    /* 0x43 */ KEY_F9,
    /* 0x44 */ KEY_F10,
    /* 0x45 */ KEY_NUMLOCK,
    /* 0x46 */ KEY_SCRLCK,
    /* 0x47 */ KEYP_7,
    /* 0x48 */ KEYP_8,
    /* 0x49 */ KEYP_9,
    /* 0x4a */ KEYP_MINUS,
    /* 0x4b */ KEYP_4,
    /* 0x4c */ KEYP_5,
    /* 0x4d */ KEYP_6,
    /* 0x4e */ KEYP_PLUS,
    /* 0x4f */ KEYP_1,
    /* 0x50 */ KEYP_2,
    /* 0x51 */ KEYP_3,
    /* 0x52 */ KEYP_0,
    /* 0x53 */ KEYP_PERIOD,
    /* 0x54 */ 0x0, /* 54 (Alt-SysRq) on a 84+ key keyboard */
    /* 0x55 */ 0x0,
    /* 0x56 */ KEY_NONUSBACKSLASH,
    /* 0x57 */ KEY_F11,
    /* 0x58 */ KEY_F12,
    /* 0x59 */ 0x0,
    /* 0x5a */ 0x0,
    /* 0x5b */ 0x0,
    /* 0x5c */ 0x0,
    /* 0x5d */ 0x0,
    /* 0x5e */ 0x0,
    /* 0x5f */ 0x0,
    /* 0x60 */ KEYP_ENTER,
    /* 0x61 */ KEY_RCTRL,
    /* 0x62 */ KEYP_DIVIDE,
    /* 0x63 */ KEY_PRTSCR,
    /* 0x64 */ KEY_RALT,
    /* 0x65 */ 0x0,
    /* 0x66 */ KEY_HOME,
    /* 0x67 */ KEY_UPARROW,
    /* 0x68 */ KEY_PGUP,
    /* 0x69 */ KEY_LEFTARROW,
    /* 0x6a */ KEY_RIGHTARROW,
    /* 0x6b */ KEY_END,
    /* 0x6c */ KEY_DOWNARROW,
    /* 0x6d */ KEY_PGDN,
    /* 0x6e */ KEY_INS,
    /* 0x6f */ KEY_DEL,
    /* 0x70 */ 0x0,
    /* 0x71 */ 0x0,
    /* 0x72 */ 0x0,
    /* 0x73 */ 0x0,
    /* 0x74 */ 0x0,
    /* 0x75 */ KEYP_EQUALS,
    /* 0x76 */ 0x0,
    /* 0x77 */ KEY_PAUSE,
    /* 0x78 */ 0x0,
    /* 0x79 */ 0x0,
    /* 0x7a */ 0x0,
    /* 0x7b */ 0x0,
    /* 0x7c */ 0x0,
    /* 0x7d */ 0x0,
    /* 0x7e */ 0x0,
    /* 0x7f */ 0x0,
};

// Lookup table for mapping ASCII characters to their equivalent when
// shift is pressed on an American layout keyboard:
static const char shiftxform[] =
{
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
    11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
    21, 22, 23, 24, 25, 26, 27, 28, 29, 30,
    31, ' ', '!', '"', '#', '$', '%', '&',
    '"', // shift-'
    '(', ')', '*', '+',
    '<', // shift-,
    '_', // shift--
    '>', // shift-.
    '?', // shift-/
    ')', // shift-0
    '!', // shift-1
    '@', // shift-2
    '#', // shift-3
    '$', // shift-4
    '%', // shift-5
    '^', // shift-6
    '&', // shift-7
    '*', // shift-8
    '(', // shift-9
    ':',
    ':', // shift-;
    '<',
    '+', // shift-=
    '>', '?', '@',
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N',
    'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
    '[', // shift-[
    '!', // shift-backslash - OH MY GOD DOES WATCOM SUCK
    ']', // shift-]
    '"', '_',
    '\'', // shift-`
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N',
    'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
    '{', '|', '}', '~', 127
};

// Skink Max: the game runs on the console it's started from, or, started
// from elsewhere, the first free one (libskinkmax): its keyboard read raw
// and its screen left to the framebuffer. Put back as the game exits
// (I_AtExit), or on a fatal signal.

void I_ShutdownConsole(void)
{
    SM_ConsoleRestore();
}

static unsigned char TranslateKey(int key)
{
    if (key >= 0 && key < sizeof(at_to_doom))
        return at_to_doom[key];
    else
        return 0x0;

    //default:
    //  return tolower(key);
}

// Get the equivalent ASCII (Unicode?) character for a keypress.

static unsigned char GetTypedChar(int key)
{
    // We only return typed characters when entering text, after
    // I_StartTextInput() has been called. Otherwise we return nothing.

    if (!text_input_enabled)
    {
        return 0;
    }

    key = TranslateKey(key);

    // Is shift held down?  If so, perform a translation.

    if (shiftdown > 0)
    {
        if (key >= 0 && key < arrlen(shiftxform))
        {
            key = shiftxform[key];
        }
        else
        {
            key = 0;
        }
    }

    return (unsigned char) key;
}

static void UpdateShiftStatus(int pressed, int key)
{
    int change;

    if (pressed) {
        change = 1;
    } else {
        change = -1;
    }

    if (key == 0x2a || key == 0x36) {
        shiftdown += change;
    }
}


// A key from the console's keyboard: its Linux keycode (1 to 88 the AT
// set 1 scancodes), pressed or released

static void KeyEvent(int key, int pressed)
{
    event_t event;

    UpdateShiftStatus(pressed, key);

    // process event
    
    if (pressed)
    {
        // data1 has the key pressed, data2 the key as a US
        // keyboard has it, data3 the character typed
        // (shift-translated, etc)
        event.type = ev_keydown;
        event.data1 = TranslateKey(key);
        event.data2 = TranslateKey(key);
        event.data3 = GetTypedChar(key);

        if (event.data1 != 0)
        {
            D_PostEvent(&event);
        }
    }
    else
    {
        event.type = ev_keyup;
        event.data1 = TranslateKey(key);

        // data2 is just initialized to zero for ev_keyup.
        // For ev_keydown it's the shifted Unicode character
        // that was typed, but if something wants to detect
        // key releases it should do so based on data1
        // (key ID), not the printable char.

        event.data2 = 0;
        event.data3 = 0;

        if (event.data1 != 0)
        {
            D_PostEvent(&event);
        }
    }
}

void I_GetEvent(void)
{
    SM_PollKeyboard(KeyEvent);
    I_ReadMouse();
}

// Once: for Hexen's startup screen, then the game's

void I_InitInput(void)
{
    static boolean done = false;

    if (done)
    {
        return;
    }

    done = true;
    if (SM_ConsoleOpen() != 0)
    {
        I_Error("I_InitInput: no console to run on");
    }
    I_AtExit(I_ShutdownConsole, true);
    I_InitMouse();
}

void I_StartTextInput(int x1, int y1, int x2, int y2)
{
    text_input_enabled = true;
}

void I_StopTextInput(void)
{
    text_input_enabled = false;
}

void I_BindInputVariables(void)
{
    M_BindFloatVariable("mouse_acceleration",      &mouse_acceleration);
    M_BindIntVariable("mouse_threshold",           &mouse_threshold);
    M_BindIntVariable("vanilla_keyboard_mapping",  &vanilla_keyboard_mapping);
    M_BindIntVariable("novert",                    &novert);
}

