/*
 * libskinkmax-sdl: SDL 2's calls, on Skink Max (libskinkmax), for games
 * ported to it from SDL 2: all but the video. The surfaces, the window
 * and the renderer are each game's own, drawn in its own way for speed:
 * its SDL_video.h, found on its include path before this one's folder,
 * is included at the end. The names, numbers and structures are SDL
 * 2's (2.26.5), as far as the games see them.
 *
 *   keys      : the console's keyboard, raw, as SDL's key events, with
 *               SDL's default (US) keymap's keycodes and the modifiers
 *               held; while text input is on, the characters the keys
 *               type on a US keyboard as SDL's text events too
 *   mouse     : libskinkmax's, as a pointer over the screen
 *               (SM_SDLMouseArea), its movement, five buttons and wheel
 *   joysticks : libskinkmax's pads; axes, hats and buttons numbered as
 *               SDL's Linux driver numbers them, their changes as SDL's
 *               joystick events
 *   sound     : the game's callback, through libskinkmax's sound, at
 *               16 bits, mono or stereo
 *
 * Build and link with pkg-config's skinkmax-sdl2.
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

#ifndef SKINKMAX_SDL_H
#define SKINKMAX_SDL_H

/* What SDL_stdinc.h brings in */
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

typedef enum
{
	SDL_FALSE = 0,
	SDL_TRUE = 1
} SDL_bool;

#define SDLCALL
#define DECLSPEC

#define SDL_MAJOR_VERSION 2
#define SDL_MINOR_VERSION 26
#define SDL_PATCHLEVEL 5

typedef struct SDL_version
{
	Uint8 major, minor, patch;
} SDL_version;

#define SDL_VERSION(x)                  \
	do                                  \
	{                                   \
		(x)->major = SDL_MAJOR_VERSION; \
		(x)->minor = SDL_MINOR_VERSION; \
		(x)->patch = SDL_PATCHLEVEL;    \
	} while (0)
#define SDL_VERSIONNUM(X, Y, Z) ((X) * 1000 + (Y) * 100 + (Z))
#define SDL_COMPILEDVERSION \
	SDL_VERSIONNUM(SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL)
#define SDL_VERSION_ATLEAST(X, Y, Z) \
	(SDL_COMPILEDVERSION >= SDL_VERSIONNUM(X, Y, Z))

void SDL_GetVersion(SDL_version *ver);

#define SDL_LIL_ENDIAN 1234
#define SDL_BIG_ENDIAN 4321
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define SDL_BYTEORDER SDL_BIG_ENDIAN
#define SDL_SwapLE16(x) __builtin_bswap16(x)
#define SDL_SwapLE32(x) __builtin_bswap32(x)
#define SDL_SwapBE16(x) ((Uint16)(x))
#define SDL_SwapBE32(x) ((Uint32)(x))
#else
#define SDL_BYTEORDER SDL_LIL_ENDIAN
#define SDL_SwapLE16(x) ((Uint16)(x))
#define SDL_SwapLE32(x) ((Uint32)(x))
#define SDL_SwapBE16(x) __builtin_bswap16(x)
#define SDL_SwapBE32(x) __builtin_bswap32(x)
#endif

#define SDL_PRINTF_FORMAT_STRING
#define SDL_PRINTF_VARARG_FUNC(fmtargnumber) \
	__attribute__((format(__printf__, fmtargnumber, fmtargnumber + 1)))

#define SDL_malloc malloc
#define SDL_calloc calloc
#define SDL_realloc realloc
#define SDL_free free
#define SDL_memcpy memcpy
#define SDL_memmove memmove
#define SDL_memset memset
#define SDL_strlen strlen
#define SDL_strdup strdup
#define SDL_strcmp strcmp
#define SDL_snprintf snprintf
#define SDL_vsnprintf vsnprintf
#define SDL_zero(x) memset(&(x), 0, sizeof((x)))
#define SDL_arraysize(array) (sizeof(array) / sizeof(array[0]))
#define SDL_min(x, y) (((x) < (y)) ? (x) : (y))
#define SDL_max(x, y) (((x) > (y)) ? (x) : (y))
size_t SDL_strlcpy(char *dst, const char *src, size_t maxlen);

#define SDL_INIT_TIMER 0x00000001u
#define SDL_INIT_AUDIO 0x00000010u
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_JOYSTICK 0x00000200u
#define SDL_INIT_GAMECONTROLLER 0x00002000u
#define SDL_INIT_EVENTS 0x00004000u
#define SDL_INIT_NOPARACHUTE 0x00100000u

/* With the video, the mouse is opened */
int SDL_Init(Uint32 flags);
int SDL_InitSubSystem(Uint32 flags);
void SDL_QuitSubSystem(Uint32 flags);
/* The console put back */
void SDL_Quit(void);

const char *SDL_GetError(void);
int SDL_SetError(const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(1);
void SDL_ClearError(void);

Uint32 SDL_GetTicks(void);
Uint64 SDL_GetTicks64(void);
void SDL_Delay(Uint32 ms);

/* The program's folder, and the user's for its saves:
 * $XDG_DATA_HOME/org/app/ (~/.local/share/org/app/), made if it isn't
 * there; both free()d by the caller */
char *SDL_GetBasePath(void);
char *SDL_GetPrefPath(const char *org, const char *app);

/* None changes anything here */
#define SDL_HINT_RENDER_SCALE_QUALITY "SDL_RENDER_SCALE_QUALITY"
#define SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE "SDL_MOUSE_RELATIVE_SYSTEM_SCALE"
SDL_bool SDL_SetHint(const char *name, const char *value);

/* Skink Max's CPU, RISC-V, has none of these */
static inline SDL_bool SDL_HasMMX(void)
{
	return SDL_FALSE;
}
static inline SDL_bool SDL_Has3DNow(void)
{
	return SDL_FALSE;
}
static inline SDL_bool SDL_HasSSE(void)
{
	return SDL_FALSE;
}
static inline SDL_bool SDL_HasAltiVec(void)
{
	return SDL_FALSE;
}

/* ---------------------------------------------------------------- logging */

enum
{
	SDL_LOG_CATEGORY_APPLICATION
};

typedef enum
{
	SDL_LOG_PRIORITY_VERBOSE = 1,
	SDL_LOG_PRIORITY_DEBUG,
	SDL_LOG_PRIORITY_INFO,
	SDL_LOG_PRIORITY_WARN,
	SDL_LOG_PRIORITY_ERROR,
	SDL_LOG_PRIORITY_CRITICAL
} SDL_LogPriority;

/* To stderr, from SDL's default priority (info) up */
void SDL_LogSetAllPriority(SDL_LogPriority priority);
void SDL_LogSetPriority(int category, SDL_LogPriority priority);
void SDL_LogMessageV(int category, SDL_LogPriority priority, const char *fmt,
					 va_list ap);
void SDL_Log(const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(1);
void SDL_LogDebug(int category, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);
void SDL_LogInfo(int category, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);
void SDL_LogWarn(int category, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);
void SDL_LogError(int category, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);

#define SDL_MESSAGEBOX_ERROR 0x10
#define SDL_MESSAGEBOX_WARNING 0x20
#define SDL_MESSAGEBOX_INFORMATION 0x40

typedef struct SDL_Window SDL_Window;

/* On the console: the program's name, title and message, to stderr */
int SDL_ShowSimpleMessageBox(Uint32 flags, const char *title,
							 const char *message, SDL_Window *window);

/* ------------------------------------------------------------------ files */

/* The structure only: the games that use it make their own */
typedef struct SDL_RWops
{
	Sint64 (*size)(struct SDL_RWops *context);
	Sint64 (*seek)(struct SDL_RWops *context, Sint64 offset, int whence);
	size_t (*read)(struct SDL_RWops *context, void *ptr, size_t size,
				   size_t maxnum);
	size_t (*write)(struct SDL_RWops *context, const void *ptr, size_t size,
					size_t num);
	int (*close)(struct SDL_RWops *context);
	Uint32 type;
	union
	{
		struct
		{
			void *data1;
			void *data2;
		} unknown;
	} hidden;
} SDL_RWops;

#define RW_SEEK_SET 0
#define RW_SEEK_CUR 1
#define RW_SEEK_END 2

#define SDL_RWseek(ctx, offset, whence) (ctx)->seek(ctx, offset, whence)
#define SDL_RWtell(ctx) (ctx)->seek(ctx, 0, RW_SEEK_CUR)
#define SDL_RWread(ctx, ptr, size, n) (ctx)->read(ctx, ptr, size, n)
#define SDL_RWwrite(ctx, ptr, size, n) (ctx)->write(ctx, ptr, size, n)
#define SDL_RWclose(ctx) (ctx)->close(ctx)

/* --------------------------------------------------------------- keyboard */

#include "SDL_scancode.h"
#include "SDL_keycode.h"

#define SDL_RELEASED 0
#define SDL_PRESSED 1

#define SDL_QUERY -1
#define SDL_IGNORE 0
#define SDL_DISABLE 0
#define SDL_ENABLE 1

SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode scancode);
/* A key that types a character by that character as a capital; the
 * rest by their scancode's name */
const char *SDL_GetKeyName(SDL_Keycode key);
const char *SDL_GetScancodeName(SDL_Scancode scancode);
SDL_Scancode SDL_GetScancodeFromName(const char *name);
SDL_Keymod SDL_GetModState(void);
void SDL_SetModState(SDL_Keymod modstate);
/* Each scancode's key, 1 while held */
const Uint8 *SDL_GetKeyboardState(int *numkeys);

/* Off at the start */
void SDL_StartTextInput(void);
void SDL_StopTextInput(void);
SDL_bool SDL_IsTextInputActive(void);

/* ------------------------------------------------------------------ mouse */

#define SDL_BUTTON(X) (1 << ((X) - 1))
#define SDL_BUTTON_LEFT 1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT 3
#define SDL_BUTTON_X1 4
#define SDL_BUTTON_X2 5
#define SDL_BUTTON_LMASK SDL_BUTTON(SDL_BUTTON_LEFT)
#define SDL_BUTTON_MMASK SDL_BUTTON(SDL_BUTTON_MIDDLE)
#define SDL_BUTTON_RMASK SDL_BUTTON(SDL_BUTTON_RIGHT)
#define SDL_BUTTON_X1MASK SDL_BUTTON(SDL_BUTTON_X1)
#define SDL_BUTTON_X2MASK SDL_BUTTON(SDL_BUTTON_X2)

/* Skink Max's own: the pointer moves over w x h of the window, counts of
 * the mouse's to a pixel (640 x 480, 1, unless set) */
void SM_SDLMouseArea(int w, int h, int counts);

/* There's no pointer drawn */
int SDL_ShowCursor(int toggle);
int SDL_SetRelativeMouseMode(SDL_bool enabled);
SDL_bool SDL_GetRelativeMouseMode(void);
Uint32 SDL_GetMouseState(int *x, int *y);
Uint32 SDL_GetRelativeMouseState(int *x, int *y);
void SDL_WarpMouseInWindow(SDL_Window *window, int x, int y);

/* ----------------------------------------------------------------- events */

typedef enum
{
	SDL_FIRSTEVENT = 0,
	SDL_QUIT = 0x100,
	SDL_WINDOWEVENT = 0x200,
	SDL_KEYDOWN = 0x300,
	SDL_KEYUP,
	SDL_TEXTEDITING,
	SDL_TEXTINPUT,
	SDL_MOUSEMOTION = 0x400,
	SDL_MOUSEBUTTONDOWN,
	SDL_MOUSEBUTTONUP,
	SDL_MOUSEWHEEL,
	SDL_JOYAXISMOTION = 0x600,
	SDL_JOYBALLMOTION,
	SDL_JOYHATMOTION,
	SDL_JOYBUTTONDOWN,
	SDL_JOYBUTTONUP,
	SDL_JOYDEVICEADDED,
	SDL_JOYDEVICEREMOVED,
	SDL_CONTROLLERAXISMOTION = 0x650,
	SDL_CONTROLLERBUTTONDOWN,
	SDL_CONTROLLERBUTTONUP,
	SDL_CONTROLLERDEVICEADDED,
	SDL_CONTROLLERDEVICEREMOVED,
	SDL_CONTROLLERDEVICEREMAPPED,
	SDL_USEREVENT = 0x8000,
	SDL_LASTEVENT = 0xFFFF
} SDL_EventType;

typedef enum
{
	SDL_WINDOWEVENT_NONE,
	SDL_WINDOWEVENT_SHOWN,
	SDL_WINDOWEVENT_HIDDEN,
	SDL_WINDOWEVENT_EXPOSED,
	SDL_WINDOWEVENT_MOVED,
	SDL_WINDOWEVENT_RESIZED,
	SDL_WINDOWEVENT_SIZE_CHANGED,
	SDL_WINDOWEVENT_MINIMIZED,
	SDL_WINDOWEVENT_MAXIMIZED,
	SDL_WINDOWEVENT_RESTORED,
	SDL_WINDOWEVENT_ENTER,
	SDL_WINDOWEVENT_LEAVE,
	SDL_WINDOWEVENT_FOCUS_GAINED,
	SDL_WINDOWEVENT_FOCUS_LOST,
	SDL_WINDOWEVENT_CLOSE
} SDL_WindowEventID;

typedef struct SDL_CommonEvent
{
	Uint32 type;
	Uint32 timestamp;
} SDL_CommonEvent;

typedef struct SDL_WindowEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint8 event;
	Uint8 padding1, padding2, padding3;
	Sint32 data1, data2;
} SDL_WindowEvent;

typedef struct SDL_Keysym
{
	SDL_Scancode scancode;
	SDL_Keycode sym;
	Uint16 mod;
	Uint32 unused;
} SDL_Keysym;

typedef struct SDL_KeyboardEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint8 state;
	Uint8 repeat;
	Uint8 padding2, padding3;
	SDL_Keysym keysym;
} SDL_KeyboardEvent;

#define SDL_TEXTINPUTEVENT_TEXT_SIZE 32

typedef struct SDL_TextInputEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	char text[SDL_TEXTINPUTEVENT_TEXT_SIZE];
} SDL_TextInputEvent;

typedef struct SDL_MouseMotionEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint32 which;
	Uint32 state;
	Sint32 x, y;
	Sint32 xrel, yrel;
} SDL_MouseMotionEvent;

typedef struct SDL_MouseButtonEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint32 which;
	Uint8 button;
	Uint8 state;
	Uint8 clicks;
	Uint8 padding1;
	Sint32 x, y;
} SDL_MouseButtonEvent;

typedef struct SDL_MouseWheelEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint32 which;
	Sint32 x, y;
	Uint32 direction;
	float preciseX, preciseY;
	Sint32 mouseX, mouseY;
} SDL_MouseWheelEvent;

typedef Sint32 SDL_JoystickID;

typedef struct SDL_JoyAxisEvent
{
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 axis;
	Uint8 padding1, padding2, padding3;
	Sint16 value;
	Uint16 padding4;
} SDL_JoyAxisEvent;

typedef struct SDL_JoyHatEvent
{
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 hat;
	Uint8 value;
	Uint8 padding1, padding2;
} SDL_JoyHatEvent;

typedef struct SDL_JoyButtonEvent
{
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 button;
	Uint8 state;
	Uint8 padding1, padding2;
} SDL_JoyButtonEvent;

typedef struct SDL_JoyDeviceEvent
{
	Uint32 type;
	Uint32 timestamp;
	Sint32 which;
} SDL_JoyDeviceEvent;

typedef struct SDL_ControllerAxisEvent
{
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 axis;
	Uint8 padding1, padding2, padding3;
	Sint16 value;
	Uint16 padding4;
} SDL_ControllerAxisEvent;

typedef struct SDL_ControllerButtonEvent
{
	Uint32 type;
	Uint32 timestamp;
	SDL_JoystickID which;
	Uint8 button;
	Uint8 state;
	Uint8 padding1, padding2;
} SDL_ControllerButtonEvent;

typedef struct SDL_ControllerDeviceEvent
{
	Uint32 type;
	Uint32 timestamp;
	Sint32 which;
} SDL_ControllerDeviceEvent;

typedef struct SDL_QuitEvent
{
	Uint32 type;
	Uint32 timestamp;
} SDL_QuitEvent;

typedef struct SDL_UserEvent
{
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Sint32 code;
	void *data1;
	void *data2;
} SDL_UserEvent;

typedef union SDL_Event
{
	Uint32 type;
	SDL_CommonEvent common;
	SDL_WindowEvent window;
	SDL_KeyboardEvent key;
	SDL_TextInputEvent text;
	SDL_MouseMotionEvent motion;
	SDL_MouseButtonEvent button;
	SDL_MouseWheelEvent wheel;
	SDL_JoyAxisEvent jaxis;
	SDL_JoyHatEvent jhat;
	SDL_JoyButtonEvent jbutton;
	SDL_JoyDeviceEvent jdevice;
	SDL_ControllerAxisEvent caxis;
	SDL_ControllerButtonEvent cbutton;
	SDL_ControllerDeviceEvent cdevice;
	SDL_QuitEvent quit;
	SDL_UserEvent user;
	Uint8 padding[56];
} SDL_Event;

/* The window has the focus from the start: the first poll gives
 * SDL_WINDOWEVENT_FOCUS_GAINED */
void SDL_PumpEvents(void);
int SDL_PollEvent(SDL_Event *event);
int SDL_WaitEvent(SDL_Event *event);
int SDL_WaitEventTimeout(SDL_Event *event, int timeout);
int SDL_PushEvent(SDL_Event *event);
void SDL_FlushEvent(Uint32 type);
void SDL_FlushEvents(Uint32 minType, Uint32 maxType);

/* -------------------------------------------------------------- joysticks */

typedef struct SDL_Joystick SDL_Joystick;

#define SDL_HAT_CENTERED 0x00
#define SDL_HAT_UP 0x01
#define SDL_HAT_RIGHT 0x02
#define SDL_HAT_DOWN 0x04
#define SDL_HAT_LEFT 0x08
#define SDL_HAT_RIGHTUP (SDL_HAT_RIGHT | SDL_HAT_UP)
#define SDL_HAT_RIGHTDOWN (SDL_HAT_RIGHT | SDL_HAT_DOWN)
#define SDL_HAT_LEFTUP (SDL_HAT_LEFT | SDL_HAT_UP)
#define SDL_HAT_LEFTDOWN (SDL_HAT_LEFT | SDL_HAT_DOWN)

/* Event devices with X and Y axes and a joystick's or pad's buttons, up
 * to four; a joystick's instance ID is its index */
int SDL_NumJoysticks(void);
const char *SDL_JoystickNameForIndex(int device_index);
SDL_Joystick *SDL_JoystickOpen(int device_index);
void SDL_JoystickClose(SDL_Joystick *joystick);
const char *SDL_JoystickName(SDL_Joystick *joystick);
SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick *joystick);
SDL_bool SDL_JoystickGetAttached(SDL_Joystick *joystick);
int SDL_JoystickNumAxes(SDL_Joystick *joystick);
int SDL_JoystickNumBalls(SDL_Joystick *joystick);
int SDL_JoystickNumButtons(SDL_Joystick *joystick);
int SDL_JoystickNumHats(SDL_Joystick *joystick);
Sint16 SDL_JoystickGetAxis(SDL_Joystick *joystick, int axis);
Uint8 SDL_JoystickGetButton(SDL_Joystick *joystick, int button);
Uint8 SDL_JoystickGetHat(SDL_Joystick *joystick, int hat);
void SDL_JoystickUpdate(void);
/* On at the start */
int SDL_JoystickEventState(int state);
/* No pad here rumbles */
int SDL_JoystickRumble(SDL_Joystick *joystick, Uint16 low_frequency_rumble,
					   Uint16 high_frequency_rumble, Uint32 duration_ms);

/* -------------------------------------------------------- game controllers */

typedef struct _SDL_GameController SDL_GameController;

typedef enum
{
	SDL_CONTROLLER_AXIS_INVALID = -1,
	SDL_CONTROLLER_AXIS_LEFTX,
	SDL_CONTROLLER_AXIS_LEFTY,
	SDL_CONTROLLER_AXIS_RIGHTX,
	SDL_CONTROLLER_AXIS_RIGHTY,
	SDL_CONTROLLER_AXIS_TRIGGERLEFT,
	SDL_CONTROLLER_AXIS_TRIGGERRIGHT,
	SDL_CONTROLLER_AXIS_MAX
} SDL_GameControllerAxis;

typedef enum
{
	SDL_CONTROLLER_BUTTON_INVALID = -1,
	SDL_CONTROLLER_BUTTON_A,
	SDL_CONTROLLER_BUTTON_B,
	SDL_CONTROLLER_BUTTON_X,
	SDL_CONTROLLER_BUTTON_Y,
	SDL_CONTROLLER_BUTTON_BACK,
	SDL_CONTROLLER_BUTTON_GUIDE,
	SDL_CONTROLLER_BUTTON_START,
	SDL_CONTROLLER_BUTTON_LEFTSTICK,
	SDL_CONTROLLER_BUTTON_RIGHTSTICK,
	SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
	SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
	SDL_CONTROLLER_BUTTON_DPAD_UP,
	SDL_CONTROLLER_BUTTON_DPAD_DOWN,
	SDL_CONTROLLER_BUTTON_DPAD_LEFT,
	SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
	SDL_CONTROLLER_BUTTON_MISC1,
	SDL_CONTROLLER_BUTTON_PADDLE1,
	SDL_CONTROLLER_BUTTON_PADDLE2,
	SDL_CONTROLLER_BUTTON_PADDLE3,
	SDL_CONTROLLER_BUTTON_PADDLE4,
	SDL_CONTROLLER_BUTTON_TOUCHPAD,
	SDL_CONTROLLER_BUTTON_MAX
} SDL_GameControllerButton;

/* The joysticks with Linux's gamepad buttons, each mapped by them: A
 * south, B east, X west, Y north; the d-pad's buttons, or the first hat,
 * as the d-pad; X and Y, RX and RY as the sticks; Z and RZ, or the
 * digital triggers, as the triggers. SDL's mappings, by its GUIDs, are
 * not used: none are added. */
SDL_bool SDL_IsGameController(int joystick_index);
const char *SDL_GameControllerNameForIndex(int joystick_index);
SDL_GameController *SDL_GameControllerOpen(int joystick_index);
void SDL_GameControllerClose(SDL_GameController *gamecontroller);
const char *SDL_GameControllerName(SDL_GameController *gamecontroller);
SDL_bool SDL_GameControllerGetAttached(SDL_GameController *gamecontroller);
SDL_Joystick *SDL_GameControllerGetJoystick(
	SDL_GameController *gamecontroller);
int SDL_GameControllerAddMappingsFromFile(const char *file);
int SDL_GameControllerAddMapping(const char *mappingString);
/* Its mapping, as SDL's string; SDL_free()d by the caller */
char *SDL_GameControllerMapping(SDL_GameController *gamecontroller);
/* On at the start */
int SDL_GameControllerEventState(int state);
void SDL_GameControllerUpdate(void);
Sint16 SDL_GameControllerGetAxis(SDL_GameController *gamecontroller,
								 SDL_GameControllerAxis axis);
Uint8 SDL_GameControllerGetButton(SDL_GameController *gamecontroller,
								  SDL_GameControllerButton button);
/* No pad here rumbles */
int SDL_GameControllerRumble(SDL_GameController *gamecontroller,
							 Uint16 low_frequency_rumble,
							 Uint16 high_frequency_rumble,
							 Uint32 duration_ms);

/* ------------------------------------------------------------------ audio */

typedef Uint16 SDL_AudioFormat;

/* SDL 2's: a format's bits, and whether it's float, big-endian or signed */
#define SDL_AUDIO_MASK_BITSIZE (0xFF)
#define SDL_AUDIO_MASK_DATATYPE (1 << 8)
#define SDL_AUDIO_MASK_ENDIAN (1 << 12)
#define SDL_AUDIO_MASK_SIGNED (1 << 15)
#define SDL_AUDIO_BITSIZE(x) (x & SDL_AUDIO_MASK_BITSIZE)
#define SDL_AUDIO_ISFLOAT(x) (x & SDL_AUDIO_MASK_DATATYPE)
#define SDL_AUDIO_ISBIGENDIAN(x) (x & SDL_AUDIO_MASK_ENDIAN)
#define SDL_AUDIO_ISSIGNED(x) (x & SDL_AUDIO_MASK_SIGNED)
#define SDL_AUDIO_ISINT(x) (!SDL_AUDIO_ISFLOAT(x))
#define SDL_AUDIO_ISLITTLEENDIAN(x) (!SDL_AUDIO_ISBIGENDIAN(x))
#define SDL_AUDIO_ISUNSIGNED(x) (!SDL_AUDIO_ISSIGNED(x))

#define AUDIO_U8 0x0008
#define AUDIO_S8 0x8008
#define AUDIO_U16LSB 0x0010
#define AUDIO_S16LSB 0x8010
#define AUDIO_U16MSB 0x1010
#define AUDIO_S16MSB 0x9010
#define AUDIO_U16 AUDIO_U16LSB
#define AUDIO_S16 AUDIO_S16LSB
#if SDL_BYTEORDER == SDL_LIL_ENDIAN
#define AUDIO_S16SYS AUDIO_S16LSB
#else
#define AUDIO_S16SYS AUDIO_S16MSB
#endif

#define SDL_AUDIO_ALLOW_FREQUENCY_CHANGE 0x00000001
#define SDL_AUDIO_ALLOW_FORMAT_CHANGE 0x00000002
#define SDL_AUDIO_ALLOW_CHANNELS_CHANGE 0x00000004
#define SDL_AUDIO_ALLOW_SAMPLES_CHANGE 0x00000008
#define SDL_AUDIO_ALLOW_ANY_CHANGE                                       \
	(SDL_AUDIO_ALLOW_FREQUENCY_CHANGE | SDL_AUDIO_ALLOW_FORMAT_CHANGE | \
	 SDL_AUDIO_ALLOW_CHANNELS_CHANGE | SDL_AUDIO_ALLOW_SAMPLES_CHANGE)

typedef void (*SDL_AudioCallback)(void *userdata, Uint8 *stream, int len);

typedef struct SDL_AudioSpec
{
	int freq;
	SDL_AudioFormat format;
	Uint8 channels;
	Uint8 silence;
	Uint16 samples;
	Uint16 padding;
	Uint32 size;
	SDL_AudioCallback callback;
	void *userdata;
} SDL_AudioSpec;

typedef Uint32 SDL_AudioDeviceID;

/* One output, 16-bit signed, mono or stereo: at the rate asked for, or with
 * a change allowed, the nearest the sound card plays; with a change of
 * samples allowed, short periods, under 3 ms, so that a game timed by its
 * callback stays close. Paused until SDL_PauseAudioDevice(dev, 0) */
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture,
									  const SDL_AudioSpec *desired,
									  SDL_AudioSpec *obtained,
									  int allowed_changes);
void SDL_CloseAudioDevice(SDL_AudioDeviceID dev);
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on);
/* The lock the callback runs under */
void SDL_LockAudioDevice(SDL_AudioDeviceID dev);
void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev);

/* The same, as device 1 */
int SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained);
void SDL_CloseAudio(void);
void SDL_PauseAudio(int pause_on);
void SDL_LockAudio(void);
void SDL_UnlockAudio(void);

/* 8- or 16-bit signed, mono or stereo, to 16-bit signed, mono or
 * stereo, at another rate: between the source's samples linearly; mono
 * to stereo by both, stereo to mono by their mean. buf holds len_mult
 * times len: the result, then the source moved past it */
typedef struct SDL_AudioCVT
{
	int needed;
	SDL_AudioFormat src_format;
	SDL_AudioFormat dst_format;
	double rate_incr;
	Uint8 *buf;
	int len;
	int len_cvt;
	int len_mult;
	double len_ratio;
	/* SDL keeps its filters here */
	Uint8 src_channels;
	Uint8 dst_channels;
	int src_rate;
	int dst_rate;
} SDL_AudioCVT;

int SDL_BuildAudioCVT(SDL_AudioCVT *cvt, SDL_AudioFormat src_format,
					  Uint8 src_channels, int src_rate,
					  SDL_AudioFormat dst_format, Uint8 dst_channels,
					  int dst_rate);
int SDL_ConvertAudio(SDL_AudioCVT *cvt);

#define SDL_MIX_MAXVOLUME 128

/* src's len bytes of samples added to dst's, at a volume of 0 to
 * SDL_MIX_MAXVOLUME, clipped, as SDL 2's: 8- or 16-bit signed */
void SDL_MixAudioFormat(Uint8 *dst, const Uint8 *src, SDL_AudioFormat format,
						Uint32 len, int volume);

#ifdef __cplusplus
}
#endif

/* The game's own surfaces, window and renderer */
#if __has_include(<SDL_video.h>)
#include <SDL_video.h>
#endif

#endif
