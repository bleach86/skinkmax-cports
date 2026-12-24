/*
 * libskinkmax-txt: textscreen's text screen on Skink Max: what
 * textscreen's txt_sdl.c does with SDL (Chocolate Doom's textscreen, and
 * the copies of it games carry), on libskinkmax, for each game's own
 * textscreen to stand on.
 *
 *   screen   : 80x25 cells of a character (code page 437) and its
 *              attribute, drawn with textscreen's 8x16 DOS font in the
 *              framebuffer's 640x400 8-bit mode, the core showing it at
 *              70 Hz as a VGA showed its text mode; the mouse's cell
 *              shown in inverse, as DOS's text-mode mouse pointer was
 *   keyboard : the console's, as textscreen's keys (doomkeys.h's), a US
 *              keyboard's
 *   mouse    : libskinkmax's, its buttons and wheel as textscreen's
 *              mouse keys (TXT_MOUSE_*)
 *   pads     : libskinkmax's gamepads, their buttons and axes as SDL's
 *              game controller events, for a game's setup to bind them
 *
 * The functions of textscreen's txt_main.h that every copy of txt_sdl.c
 * has the same are this library's, under their own names (TXT_SetColor,
 * TXT_UpdateScreen ...). The ones a copy changes, TXT_Init, TXT_Shutdown,
 * TXT_GetChar and TXT_Sleep, stay the game's, each on the SMT_ call
 * below that does its work. Link with -lskinkmax-txt -lskinkmax.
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

#ifndef SKINKMAX_TXT_H
#define SKINKMAX_TXT_H

#ifdef __cplusplus
extern "C" {
#endif

/* The screen in the framebuffer, its 16 colours (R, G, B), or with NULL
   Chocolate Doom's textscreen's; the screen's cells cleared. 1, or 0 with
   the reason printed (as TXT_Init) */
int SMT_Init(const unsigned char (*colors)[3]);
/* The cells freed and the screen cleared, for the game's own mode */
void SMT_Shutdown(void);
/* The console given back, as it was, for another program to run on (a
   game its setup starts), as SDL's window closed would leave the screen;
   the cells kept */
void SMT_Suspend(void);
/* The screen again after SMT_Suspend: its mode, colours and cells. 1, or
   0 with the reason printed (or with SMT_Shutdown's cells gone) */
int SMT_Resume(void);
/* The next key, as txt_sdl.c's TXT_GetChar has it for its input mode:
   doomkeys.h's keys, TXT_MOUSE_BASE (256) up for the mouse's buttons and
   wheel, TXT_UNICODE_BASE (512) up for text past ASCII; 0 for the mouse
   moved to another cell, -1 for none */
int SMT_GetChar(void);
/* Until a key, the mouse, one of the nfds descriptors (a game's pads)
   is readable, blinking cells need drawing, or timeout ms (0: no
   timeout), as txt_sdl.c's TXT_Sleep */
void SMT_Sleep(int timeout, const int *fds, int nfds);
/* The mode TXT_SetInputMode set (TXT_INPUT_NORMAL, _RAW or _TEXT) */
int SMT_GetInputMode(void);

/* A gamepad's button pressed (value 1) or released (0), which one of
   libskinkmax's SM_CONTROLLER_A ...; or its axis moved, which one of
   SM_CONTROLLER_LEFTX ..., value -32768 to 32767 (a trigger 0 up), as
   SDL's SDL_CONTROLLERBUTTONDOWN, _BUTTONUP and _AXISMOTION */
#define SMT_PAD_BUTTON 0
#define SMT_PAD_AXIS 1
/* The gamepads attached (pads that are game controllers, by libskinkmax's
   index), each change since the last call to event, if not NULL: a pad's
   first call only takes its state */
void SMT_PollPads(void (*event)(int pad, int type, int which, int value,
								void *user),
				  void *user);
/* The gamepads' descriptors, up to max of them, for SMT_Sleep; how many */
int SMT_PadFds(int *fds, int max);

#ifdef __cplusplus
}
#endif

#endif
