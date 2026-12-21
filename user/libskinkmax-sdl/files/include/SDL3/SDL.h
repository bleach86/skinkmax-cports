/*
 * libskinkmax-sdl: SDL 3's calls, on Skink Max (libskinkmax), for games
 * ported to it from SDL 3: all but the video, as libskinkmax-sdl's SDL
 * 2 (../SDL.h), on the same core. The surfaces and the window are each
 * game's own: its SDL3/SDL_video.h, found on its include path before
 * this one's folder, is included at the end. The names, numbers and
 * structures are SDL 3's, as far as the games see them.
 *
 * Build and link with pkg-config's skinkmax-sdl3.
 *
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

#ifndef SKINKMAX_SDL3_SDL_H
#define SKINKMAX_SDL3_SDL_H

/* What SDL_stdinc.h brings in */
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "SDL_scancode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ----------------------------------------------------------------- basics */

typedef int8_t Sint8;
typedef uint8_t Uint8;
typedef int16_t Sint16;
typedef uint16_t Uint16;
typedef int32_t Sint32;
typedef uint32_t Uint32;
typedef int64_t Sint64;
typedef uint64_t Uint64;

#define SDLCALL
#define SDL_MAX_SINT16 ((Sint16)0x7FFF)
#define SDL_MIN_SINT16 ((Sint16)(~0x7FFF))
#define SDL_min(x, y) (((x) < (y)) ? (x) : (y))
#define SDL_max(x, y) (((x) > (y)) ? (x) : (y))
#define SDL_clamp(x, a, b) (((x) < (a)) ? (a) : (((x) > (b)) ? (b) : (x)))
#define SDL_zero(x) memset(&(x), 0, sizeof((x)))
#define SDL_free free
#define SDL_strdup strdup

#define SDL_INIT_TIMER 0x00000001u
#define SDL_INIT_AUDIO 0x00000010u
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_JOYSTICK 0x00000200u
#define SDL_INIT_EVENTS 0x00004000u

/* With the video, the mouse is opened */
bool SDL_Init(Uint32 flags);
/* The console put back */
void SDL_Quit(void);
const char *SDL_GetError(void);
bool SDL_SetError(const char *fmt, ...)
    __attribute__((format(__printf__, 1, 2)));

/* Milliseconds since the first call */
Uint64 SDL_GetTicks(void);
void SDL_Delay(Uint32 ms);

/* The program's directory, with a slash; the player's own,
   $XDG_DATA_HOME/org/app/ (~/.local/share/org/app/), made if it isn't
   there */
const char *SDL_GetBasePath(void);
char *SDL_GetPrefPath(const char *org, const char *app);

#define SDL_MESSAGEBOX_ERROR 0x00000010u
typedef struct SDL_Window SDL_Window;
/* On the console: the program's name, title and message, to stderr */
bool SDL_ShowSimpleMessageBox(Uint32 flags, const char *title,
                              const char *message, SDL_Window *window);

/* Recursive, as SDL's are */
typedef struct SDL_Mutex SDL_Mutex;
SDL_Mutex *SDL_CreateMutex(void);
void SDL_LockMutex(SDL_Mutex *mutex);
void SDL_UnlockMutex(SDL_Mutex *mutex);
void SDL_DestroyMutex(SDL_Mutex *mutex);

/* ----------------------------------------------------------------- window */

/* The screen is the console's, a window of its own size, always focused */
typedef Uint32 SDL_WindowID;
/* The pointer moves over the window, a count of the mouse's to a pixel:
   640 x 480, unless SM_SDLMouseArea, Skink Max's own, sets otherwise */
void SM_SDLMouseArea(int w, int h, int counts);
bool SDL_SetWindowRelativeMouseMode(SDL_Window *window, bool enabled);
void SDL_WarpMouseInWindow(SDL_Window *window, float x, float y);

/* ------------------------------------------------------------------- keys */

typedef Uint32 SDL_Keycode;
typedef Uint16 SDL_Keymod;

#define SDLK_SCANCODE_MASK (1u << 30)
#define SDL_SCANCODE_TO_KEYCODE(X) ((SDL_Keycode)(X) | SDLK_SCANCODE_MASK)

#define SDLK_UNKNOWN 0x00000000u
#define SDLK_RETURN 0x0000000du
#define SDLK_ESCAPE 0x0000001bu
#define SDLK_BACKSPACE 0x00000008u
#define SDLK_TAB 0x00000009u
#define SDLK_SPACE 0x00000020u
#define SDLK_EXCLAIM 0x00000021u
#define SDLK_DBLAPOSTROPHE 0x00000022u
#define SDLK_HASH 0x00000023u
#define SDLK_DOLLAR 0x00000024u
#define SDLK_PERCENT 0x00000025u
#define SDLK_AMPERSAND 0x00000026u
#define SDLK_APOSTROPHE 0x00000027u
#define SDLK_LEFTPAREN 0x00000028u
#define SDLK_RIGHTPAREN 0x00000029u
#define SDLK_ASTERISK 0x0000002au
#define SDLK_PLUS 0x0000002bu
#define SDLK_COMMA 0x0000002cu
#define SDLK_MINUS 0x0000002du
#define SDLK_PERIOD 0x0000002eu
#define SDLK_SLASH 0x0000002fu
#define SDLK_0 0x00000030u
#define SDLK_1 0x00000031u
#define SDLK_2 0x00000032u
#define SDLK_3 0x00000033u
#define SDLK_4 0x00000034u
#define SDLK_5 0x00000035u
#define SDLK_6 0x00000036u
#define SDLK_7 0x00000037u
#define SDLK_8 0x00000038u
#define SDLK_9 0x00000039u
#define SDLK_COLON 0x0000003au
#define SDLK_SEMICOLON 0x0000003bu
#define SDLK_LESS 0x0000003cu
#define SDLK_EQUALS 0x0000003du
#define SDLK_GREATER 0x0000003eu
#define SDLK_QUESTION 0x0000003fu
#define SDLK_AT 0x00000040u
#define SDLK_LEFTBRACKET 0x0000005bu
#define SDLK_BACKSLASH 0x0000005cu
#define SDLK_RIGHTBRACKET 0x0000005du
#define SDLK_CARET 0x0000005eu
#define SDLK_UNDERSCORE 0x0000005fu
#define SDLK_GRAVE 0x00000060u
#define SDLK_A 0x00000061u
#define SDLK_B 0x00000062u
#define SDLK_C 0x00000063u
#define SDLK_D 0x00000064u
#define SDLK_E 0x00000065u
#define SDLK_F 0x00000066u
#define SDLK_G 0x00000067u
#define SDLK_H 0x00000068u
#define SDLK_I 0x00000069u
#define SDLK_J 0x0000006au
#define SDLK_K 0x0000006bu
#define SDLK_L 0x0000006cu
#define SDLK_M 0x0000006du
#define SDLK_N 0x0000006eu
#define SDLK_O 0x0000006fu
#define SDLK_P 0x00000070u
#define SDLK_Q 0x00000071u
#define SDLK_R 0x00000072u
#define SDLK_S 0x00000073u
#define SDLK_T 0x00000074u
#define SDLK_U 0x00000075u
#define SDLK_V 0x00000076u
#define SDLK_W 0x00000077u
#define SDLK_X 0x00000078u
#define SDLK_Y 0x00000079u
#define SDLK_Z 0x0000007au
#define SDLK_DELETE 0x0000007fu
#define SDLK_CAPSLOCK SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_CAPSLOCK)
#define SDLK_F1 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F1)
#define SDLK_F2 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F2)
#define SDLK_F3 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F3)
#define SDLK_F4 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F4)
#define SDLK_F5 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F5)
#define SDLK_F6 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F6)
#define SDLK_F7 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F7)
#define SDLK_F8 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F8)
#define SDLK_F9 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F9)
#define SDLK_F10 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F10)
#define SDLK_F11 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F11)
#define SDLK_F12 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F12)
#define SDLK_PRINTSCREEN SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PRINTSCREEN)
#define SDLK_SCROLLLOCK SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_SCROLLLOCK)
#define SDLK_PAUSE SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PAUSE)
#define SDLK_INSERT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_INSERT)
#define SDLK_HOME SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_HOME)
#define SDLK_PAGEUP SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PAGEUP)
#define SDLK_END SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_END)
#define SDLK_PAGEDOWN SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PAGEDOWN)
#define SDLK_RIGHT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RIGHT)
#define SDLK_LEFT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LEFT)
#define SDLK_DOWN SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_DOWN)
#define SDLK_UP SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_UP)
#define SDLK_NUMLOCKCLEAR SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_NUMLOCKCLEAR)
#define SDLK_KP_ENTER SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_ENTER)
#define SDLK_KP_1 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_1)
#define SDLK_KP_2 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_2)
#define SDLK_KP_3 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_3)
#define SDLK_KP_4 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_4)
#define SDLK_KP_5 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_5)
#define SDLK_KP_6 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_6)
#define SDLK_KP_7 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_7)
#define SDLK_KP_8 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_8)
#define SDLK_KP_9 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_9)
#define SDLK_KP_0 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_0)
#define SDLK_F13 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F13)
#define SDLK_F14 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F14)
#define SDLK_F15 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F15)
#define SDLK_F16 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F16)
#define SDLK_F17 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F17)
#define SDLK_F18 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F18)
#define SDLK_F19 SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F19)
#define SDLK_LCTRL SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LCTRL)
#define SDLK_LSHIFT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LSHIFT)
#define SDLK_LALT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LALT)
#define SDLK_LGUI SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LGUI)
#define SDLK_RCTRL SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RCTRL)
#define SDLK_RSHIFT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RSHIFT)
#define SDLK_RALT SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RALT)
#define SDLK_RGUI SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RGUI)

#define SDL_KMOD_NONE 0x0000u
#define SDL_KMOD_LSHIFT 0x0001u
#define SDL_KMOD_RSHIFT 0x0002u
#define SDL_KMOD_LCTRL 0x0040u
#define SDL_KMOD_RCTRL 0x0080u
#define SDL_KMOD_LALT 0x0100u
#define SDL_KMOD_RALT 0x0200u
#define SDL_KMOD_LGUI 0x0400u
#define SDL_KMOD_RGUI 0x0800u
#define SDL_KMOD_NUM 0x1000u
#define SDL_KMOD_CAPS 0x2000u
#define SDL_KMOD_SHIFT (SDL_KMOD_LSHIFT | SDL_KMOD_RSHIFT)
#define SDL_KMOD_CTRL (SDL_KMOD_LCTRL | SDL_KMOD_RCTRL)
#define SDL_KMOD_ALT (SDL_KMOD_LALT | SDL_KMOD_RALT)

/* The modifiers held, and Caps Lock's and Num Lock's states, from the
   keys' events */
SDL_Keymod SDL_GetModState(void);
/* A key by the name on it, or SDLK_UNKNOWN */
SDL_Keycode SDL_GetKeyFromName(const char *name);

/* ------------------------------------------------------------------ mouse */

typedef Uint32 SDL_MouseButtonFlags;

#define SDL_BUTTON_LEFT 1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT 3
#define SDL_BUTTON_X1 4
#define SDL_BUTTON_X2 5
#define SDL_BUTTON_MASK(X) (1u << ((X) - 1))

/* The pointer, and the buttons held */
SDL_MouseButtonFlags SDL_GetMouseState(float *x, float *y);
/* Movement since the last call, and the buttons held */
SDL_MouseButtonFlags SDL_GetRelativeMouseState(float *x, float *y);

/* -------------------------------------------------------------- joysticks */

typedef Uint32 SDL_JoystickID;
typedef struct SDL_Joystick SDL_Joystick;

#define SDL_HAT_CENTERED 0x00u
#define SDL_HAT_UP 0x01u
#define SDL_HAT_RIGHT 0x02u
#define SDL_HAT_DOWN 0x04u
#define SDL_HAT_LEFT 0x08u

/* Event devices with X and Y axes and a joystick's or pad's buttons */
SDL_JoystickID *SDL_GetJoysticks(int *count);
SDL_Joystick *SDL_OpenJoystick(SDL_JoystickID instance_id);
void SDL_CloseJoystick(SDL_Joystick *joystick);
int SDL_GetNumJoystickButtons(SDL_Joystick *joystick);
int SDL_GetNumJoystickHats(SDL_Joystick *joystick);
/* Axes, hats and buttons in SDL's Linux driver's order */
Sint16 SDL_GetJoystickAxis(SDL_Joystick *joystick, int axis);
Uint8 SDL_GetJoystickHat(SDL_Joystick *joystick, int hat);
bool SDL_GetJoystickButton(SDL_Joystick *joystick, int button);
/* Read the open pads' changes */
void SDL_UpdateJoysticks(void);
/* Their changes as events too, unless turned off */
void SDL_SetJoystickEventsEnabled(bool enabled);
bool SDL_JoystickEventsEnabled(void);

/* ----------------------------------------------------------------- events */

typedef enum SDL_EventType
{
    SDL_EVENT_FIRST = 0,
    SDL_EVENT_QUIT = 0x100,
    SDL_EVENT_WINDOW_SHOWN = 0x202,
    SDL_EVENT_WINDOW_EXPOSED = 0x204,
    SDL_EVENT_WINDOW_RESIZED = 0x206,
    SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED = 0x207,
    SDL_EVENT_WINDOW_MINIMIZED = 0x209,
    SDL_EVENT_WINDOW_MAXIMIZED = 0x20A,
    SDL_EVENT_WINDOW_RESTORED = 0x20B,
    SDL_EVENT_WINDOW_FOCUS_GAINED = 0x20E,
    SDL_EVENT_WINDOW_FOCUS_LOST = 0x20F,
    SDL_EVENT_WINDOW_FIRST = SDL_EVENT_WINDOW_SHOWN,
    SDL_EVENT_WINDOW_LAST = 0x21A,
    SDL_EVENT_KEY_DOWN = 0x300,
    SDL_EVENT_KEY_UP = 0x301,
    SDL_EVENT_MOUSE_MOTION = 0x400,
    SDL_EVENT_MOUSE_BUTTON_DOWN = 0x401,
    SDL_EVENT_MOUSE_BUTTON_UP = 0x402,
    SDL_EVENT_MOUSE_WHEEL = 0x403,
    SDL_EVENT_JOYSTICK_AXIS_MOTION = 0x600,
    SDL_EVENT_JOYSTICK_HAT_MOTION = 0x602,
    SDL_EVENT_JOYSTICK_BUTTON_DOWN = 0x603,
    SDL_EVENT_JOYSTICK_BUTTON_UP = 0x604
} SDL_EventType;

typedef struct SDL_CommonEvent
{
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
} SDL_CommonEvent;

typedef struct SDL_WindowEvent
{
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
    SDL_WindowID windowID;
    Sint32 data1, data2;
} SDL_WindowEvent;

typedef struct SDL_KeyboardEvent
{
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
    SDL_WindowID windowID;
    Uint32 which;
    SDL_Scancode scancode;
    SDL_Keycode key;
    SDL_Keymod mod;
    Uint16 raw;
    bool down;
    bool repeat;
} SDL_KeyboardEvent;

typedef struct SDL_MouseMotionEvent
{
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
    SDL_WindowID windowID;
    Uint32 which;
    SDL_MouseButtonFlags state;
    float x, y;
    float xrel, yrel;
} SDL_MouseMotionEvent;

typedef struct SDL_MouseButtonEvent
{
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
    SDL_WindowID windowID;
    Uint32 which;
    Uint8 button;
    bool down;
    Uint8 clicks;
    Uint8 padding;
    float x, y;
} SDL_MouseButtonEvent;

typedef struct SDL_MouseWheelEvent
{
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
    SDL_WindowID windowID;
    Uint32 which;
    float x, y;
} SDL_MouseWheelEvent;

typedef struct SDL_JoyAxisEvent
{
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
    SDL_JoystickID which;
    Uint8 axis;
    Uint8 padding1, padding2, padding3;
    Sint16 value;
    Uint16 padding4;
} SDL_JoyAxisEvent;

typedef struct SDL_JoyHatEvent
{
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
    SDL_JoystickID which;
    Uint8 hat;
    Uint8 value;
    Uint8 padding1, padding2;
} SDL_JoyHatEvent;

typedef struct SDL_JoyButtonEvent
{
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
    SDL_JoystickID which;
    Uint8 button;
    bool down;
    Uint8 padding1, padding2;
} SDL_JoyButtonEvent;

typedef union SDL_Event
{
    Uint32 type;
    SDL_CommonEvent common;
    SDL_WindowEvent window;
    SDL_KeyboardEvent key;
    SDL_MouseButtonEvent button;
    SDL_MouseMotionEvent motion;
    SDL_MouseWheelEvent wheel;
    SDL_JoyAxisEvent jaxis;
    SDL_JoyHatEvent jhat;
    SDL_JoyButtonEvent jbutton;
    Uint8 padding[128];
} SDL_Event;

bool SDL_PollEvent(SDL_Event *event);
void SDL_PumpEvents(void);
bool SDL_WaitEvent(SDL_Event *event);
bool SDL_WaitEventTimeout(SDL_Event *event, Sint32 timeoutMS);
bool SDL_PushEvent(SDL_Event *event);

#ifdef __cplusplus
}
#endif

/* The game's own surfaces and window */
#if __has_include(<SDL3/SDL_video.h>)
#include <SDL3/SDL_video.h>
#endif

#endif
