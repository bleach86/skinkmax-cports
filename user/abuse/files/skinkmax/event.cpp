/*
 *  Abuse on Skink Max: the keyboard, mouse and pads, in place of
 *  src/sdlport/event.cpp's SDL events:
 *
 *    keys  : the console's keyboard, raw (libskinkmax), as the game's key
 *            codes, a US layout's characters, shifted with shift
 *    mouse : the first mouse's movement as the pointer on the 320x200
 *            screen, two of its counts a pixel, and its three buttons
 *    pads  : libskinkmax's pads, as upstream's SDL game controllers:
 *            the d-pad and left stick
 *            move, the right stick aims (or moves the pointer), and the
 *            right and left shoulder buttons fire and use the special
 *            power, as the mouse's left and right buttons do. A and B
 *            are up (jump) and down, X and Y the weapon before and after,
 *            Start is Enter and Select Esc
 *
 *  Copyright (c) 2001 Anthony Kruize <trandor@labyrinth.net.au>
 *  Copyright (c) 2005-2011 Sam Hocevar <sam@hocevar.net>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 */

#if defined HAVE_CONFIG_H
#   include "config.h"
#endif

#include <string.h>
#include <linux/input.h>

#include <libskinkmax.h>

/* Linux's event type, under a name of its own: the game's event.h has
 * an EV_KEY of its own */
enum { LINUX_EV_KEY = EV_KEY };
#undef EV_KEY

#include "common.h"

#include "image.h"
#include "palette.h"
#include "video.h"
#include "event.h"
#include "timing.h"
#include "sprite.h"
#include "game.h"
#include "setup.h"

extern flags_struct flags;
extern int get_key_binding(char const *dir, int i);

short mouse_buttons[5] = { 0, 0, 0, 0, 0 };

// From setup.cpp:
void video_change_settings(void);

/* ------------------------------------------------------------ the inputs */

/* What happened, in order, for SysEvent to hand out one at a time */
enum
{
    IN_KEY,       /* a: the game's key code, b: pressed */
    IN_MOVE,      /* the pointer moved */
    IN_BUTTONS,   /* the buttons held changed */
    IN_STICK      /* a: 0 for X, 1 for Y, b: the right stick's -32768-32767 */
};

struct input
{
    int kind, a, b;
};

static input queue[256];
static unsigned queue_head, queue_len;

static void push(int kind, int a, int b)
{
    if (queue_len == sizeof(queue) / sizeof(queue[0]))
        return;
    input &in = queue[(queue_head + queue_len++) % (sizeof(queue) / sizeof(queue[0]))];
    in.kind = kind;
    in.a = a;
    in.b = b;
}

/* --------------------------------------------------------------- the keys */

static int shift_held;

/* The game's codes for Linux's keycodes: its own above 255, or the
 * character a US keyboard types (unshifted, then shifted); 0 for none */
static int key_code(int code, int shifted)
{
    static const char plain[] =
        "\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./";
    static const char shift[] =
        "\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?";

    switch (code)
    {
    case KEY_UP:         return JK_UP;
    case KEY_DOWN:       return JK_DOWN;
    case KEY_LEFT:       return JK_LEFT;
    case KEY_RIGHT:      return JK_RIGHT;
    case KEY_LEFTCTRL:   return JK_CTRL_L;
    case KEY_RIGHTCTRL:  return JK_CTRL_R;
    case KEY_LEFTALT:    return JK_ALT_L;
    case KEY_RIGHTALT:   return JK_ALT_R;
    case KEY_LEFTSHIFT:  return JK_SHIFT_L;
    case KEY_RIGHTSHIFT: return JK_SHIFT_R;
    case KEY_LEFTMETA:
    case KEY_RIGHTMETA:  return JK_COMMAND;
    case KEY_NUMLOCK:    return JK_NUM_LOCK;
    case KEY_CAPSLOCK:   return JK_CAPS;
    case KEY_HOME:       return JK_HOME;
    case KEY_END:        return JK_END;
    case KEY_DELETE:     return JK_DEL;
    case KEY_INSERT:
    case KEY_KP0:        return JK_INSERT;
    case KEY_PAGEUP:     return JK_PAGEUP;
    case KEY_PAGEDOWN:   return JK_PAGEDOWN;
    case KEY_KP8:        return JK_UP;
    case KEY_KP2:        return JK_DOWN;
    case KEY_KP4:        return JK_LEFT;
    case KEY_KP6:        return JK_RIGHT;
    case KEY_KPENTER:    return JK_ENTER;
    case KEY_SPACE:      return JK_SPACE;
    case KEY_F1: case KEY_F2: case KEY_F3: case KEY_F4: case KEY_F5:
    case KEY_F6: case KEY_F7: case KEY_F8: case KEY_F9: case KEY_F10:
        return JK_F1 + (code - KEY_F1);
    }
    if (code > 0 && code < (int)sizeof(plain) - 1)
        return (unsigned char)(shifted ? shift : plain)[code];
    return 0;
}

static void key_event(int code, int pressed)
{
    int key;

    if (code == KEY_LEFTSHIFT || code == KEY_RIGHTSHIFT)
        shift_held = pressed;
    key = key_code(code, shift_held);
    if (key)
        push(IN_KEY, key, pressed);
}

/* -------------------------------------------------------------- the mouse */

#define SCREEN_W 320
#define SCREEN_H 200
#define MOUSE_SUB 2

static int mouse_opened;
static int mouse_x = SCREEN_W / 2 * MOUSE_SUB, mouse_y = SCREEN_H / 2 * MOUSE_SUB;
static unsigned mouse_held;   /* the mouse's: bit 0 left, 1 right, 2 middle */
static unsigned pad_held;     /* the pads' fire and special, as the mouse's */

static void clamp_mouse(void)
{
    if (mouse_x < 0)
        mouse_x = 0;
    if (mouse_x > SCREEN_W * MOUSE_SUB - 1)
        mouse_x = SCREEN_W * MOUSE_SUB - 1;
    if (mouse_y < 0)
        mouse_y = 0;
    if (mouse_y > SCREEN_H * MOUSE_SUB - 1)
        mouse_y = SCREEN_H * MOUSE_SUB - 1;
}

static void poll_mouse(void)
{
    int dx, dy, wheel;
    unsigned buttons;

    if (!mouse_opened)
    {
        mouse_opened = 1;
        SM_MouseOpen();
    }
    SM_PollMouse(&dx, &dy, &buttons, &wheel);
    if (dx || dy)
    {
        int old_x = mouse_x / MOUSE_SUB, old_y = mouse_y / MOUSE_SUB;

        mouse_x += dx;
        mouse_y += dy;
        clamp_mouse();
        if (mouse_x / MOUSE_SUB != old_x || mouse_y / MOUSE_SUB != old_y)
            push(IN_MOVE, 0, 0);
    }
    if (buttons != mouse_held)
    {
        mouse_held = buttons;
        push(IN_BUTTONS, 0, 0);
    }
    /* The wheel changes weapons, as upstream's: a press and a release */
    for (; wheel > 0; wheel--)
    {
        push(IN_KEY, get_key_binding("b4", 0), 1);
        push(IN_KEY, get_key_binding("b4", 0), 0);
    }
    for (; wheel < 0; wheel++)
    {
        push(IN_KEY, get_key_binding("b3", 0), 1);
        push(IN_KEY, get_key_binding("b3", 0), 0);
    }
}

/* The game's buttons: the mouse's and the pads', as the game's bits */
static int game_buttons(void)
{
    unsigned b = mouse_held | pad_held;
    int ret = 0;

    if (b & 1)
        ret |= LEFT_BUTTON;
    if (b & 2)
        ret |= RIGHT_BUTTON;
    if (b & 4)
        ret |= LEFT_BUTTON | RIGHT_BUTTON;   /* as upstream's middle button */
    return ret;
}

/* --------------------------------------------------------------- the pads */

#define MAX_PADS 4

struct pad
{
    SM_Pad *sm;
    int stick_x, stick_y, hat_x, hat_y;   /* -1, 0 or 1 */
    int move_x, move_y;                   /* the directions held, both */
};

static pad pads[MAX_PADS];
static int pad_count = -1;

static void open_pads(void)
{
    pad_count = 0;
    for (int i = 0; i < SM_PadCount() && pad_count < MAX_PADS; i++)
    {
        SM_Pad *sm = SM_PadOpen(i);

        if (!sm)
            continue;
        pad &p = pads[pad_count++];
        memset(&p, 0, sizeof(p));
        p.sm = sm;
    }
}

/* A direction, -1, 0 or 1, from a stick's value: past a quarter of the
 * way, upstream's dead zone */
static int direction(int v)
{
    return v < -0x2000 ? -1 : v > 0x2000 ? 1 : 0;
}

/* The pad's movement keys, from its d-pad and left stick together */
static void pad_move(pad &p)
{
    static const char *const x_key[3] = { "left", NULL, "right" };
    static const char *const y_key[3] = { "up", NULL, "down" };
    int x = p.hat_x ? p.hat_x : p.stick_x;
    int y = p.hat_y ? p.hat_y : p.stick_y;

    if (x != p.move_x)
    {
        if (p.move_x)
            push(IN_KEY, get_key_binding(x_key[p.move_x + 1], 0), 0);
        if (x)
            push(IN_KEY, get_key_binding(x_key[x + 1], 0), 1);
        p.move_x = x;
    }
    if (y != p.move_y)
    {
        if (p.move_y)
            push(IN_KEY, get_key_binding(y_key[p.move_y + 1], 0), 0);
        if (y)
            push(IN_KEY, get_key_binding(y_key[y + 1], 0), 1);
        p.move_y = y;
    }
}

static void pad_button(int code, int pressed)
{
    unsigned bit = 0;

    switch (code)
    {
    case BTN_TR:     bit = 1; break;                 /* fire */
    case BTN_TL:     bit = 2; break;                 /* special */
    case BTN_SOUTH:  push(IN_KEY, get_key_binding("up", 0), pressed); return;
    case BTN_EAST:   push(IN_KEY, get_key_binding("down", 0), pressed); return;
    case BTN_NORTH:  push(IN_KEY, get_key_binding("b3", 0), pressed); return;
    case BTN_WEST:   push(IN_KEY, get_key_binding("b4", 0), pressed); return;
    case BTN_START:  push(IN_KEY, JK_ENTER, pressed); return;
    case BTN_SELECT: push(IN_KEY, JK_ESC, pressed); return;
    default:         return;
    }
    unsigned held = pressed ? (pad_held | bit) : (pad_held & ~bit);
    if (held != pad_held)
    {
        pad_held = held;
        push(IN_BUTTONS, 0, 0);
    }
}

static void pad_event(SM_Pad *sm, int type, int code, int value, void *user)
{
    pad &p = *(pad *)user;

    (void)sm;
    if (type == LINUX_EV_KEY)
        pad_button(code, value);
    else if (code == ABS_HAT0X)
        p.hat_x = value;
    else if (code == ABS_HAT0Y)
        p.hat_y = value;
    else if (code == ABS_X)
        p.stick_x = direction(value);
    else if (code == ABS_Y)
        p.stick_y = direction(value);
    else if (code == ABS_RX || code == ABS_RY)
        push(IN_STICK, code == ABS_RY, value);
}

static void poll_pads(void)
{
    if (pad_count < 0)
        open_pads();
    for (int i = 0; i < pad_count; i++)
    {
        SM_PadPoll(pads[i].sm, pad_event, &pads[i]);
        pad_move(pads[i]);
    }
}

/* ------------------------------------------------------- the event handler */

void EventHandler::SysInit()
{
}

void EventHandler::SysWarpMouse(ivec2 pos)
{
    mouse_x = pos.x * MOUSE_SUB + MOUSE_SUB / 2;
    mouse_y = pos.y * MOUSE_SUB + MOUSE_SUB / 2;
    clamp_mouse();
}

//
// IsPending()
// Are there any events in the queue?
//
int EventHandler::IsPending()
{
    if (!m_pending && queue_len == 0)
    {
        SM_PollKeyboard(key_event);
        poll_mouse();
        poll_pads();
    }
    if (!m_pending && queue_len > 0)
        m_pending = 1;
    return m_pending;
}

//
// Get and handle waiting events
//
void EventHandler::SysEvent(Event &ev)
{
    // No more events
    m_pending = 0;

    if (queue_len == 0)
        return; // This should not happen
    input in = queue[queue_head];
    queue_head = (queue_head + 1) % (sizeof(queue) / sizeof(queue[0]));
    queue_len--;

    // NOTE : that the mouse status should be known
    // even if another event has occurred.
    ev.mouse_move = ivec2(Min(mouse_x / MOUSE_SUB, main_screen->Size().x - 1),
                          Min(mouse_y / MOUSE_SUB, main_screen->Size().y - 1));
    ev.mouse_button = game_buttons();
    ev.type = EV_MOUSE_MOVE;

    switch (in.kind)
    {
    case IN_KEY:
        ev.key = in.a;
        ev.type = in.b ? EV_KEY : EV_KEYRELEASE;
        break;
    case IN_MOVE:
        break;
    case IN_BUTTONS:
        if (ev.mouse_button != m_button)
            ev.type = EV_MOUSE_BUTTON;
        break;
    case IN_STICK:
        // The right stick: the pointer, as upstream's
        if (abs(in.b) > m_dead_zone)
        {
            if (m_right_stick_x < 0)
            {
                if (in.a)
                    m_pos.y += in.b / m_right_stick_scale;
                else
                    m_pos.x += in.b / m_right_stick_scale;
            }
            else if (in.a)
                m_pos.y = m_right_stick_y + in.b / m_right_stick_player_scale;
            else
                m_pos.x = m_right_stick_x + in.b / m_right_stick_player_scale;
            SetMousePos(m_pos);
            ev.mouse_move = m_pos;
        }
        break;
    }

    m_pos = ev.mouse_move;
    m_button = ev.mouse_button;
}
