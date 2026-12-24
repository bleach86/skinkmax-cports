//
// Copyright(C) 2005-2014 Simon Howard
// Copyright(C) 2026 Skink Max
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
//      Skink Max: textscreen's txt_sdl.c, the text screen, keys and
//      mouse, on libskinkmax-txt, in Chocolate Doom's colours. Its
//      TXT_Init, TXT_Shutdown, TXT_GetChar and TXT_Sleep, and its event
//      callback, given the gamepads' events (the setup's gamepad
//      prompts); the rest is the library's.
//

#include <stddef.h>

#include <skinkmax-txt.h>

#include "txt_main.h"
#include "txt_sdl.h"

static TxtSDLEventCallbackFunc event_callback;
static void *event_callback_data;

int TXT_Init(void)
{
    return SMT_Init(NULL);
}

void TXT_Shutdown(void)
{
    SMT_Shutdown();
}

static void PadEvent(int pad, int type, int which, int value, void *user)
{
    txt_pad_event_t event;

    (void)user;

    if (event_callback == NULL)
    {
        return;
    }

    event.type = type == SMT_PAD_BUTTON ? TXT_PAD_BUTTON : TXT_PAD_AXIS;
    event.pad = pad;
    event.which = which;
    event.value = value;
    event_callback(&event, event_callback_data);
}

int TXT_GetChar(void)
{
    // The gamepads' events, as txt_sdl.c gives SDL's to the callback,
    // while there is one

    if (event_callback != NULL)
    {
        SMT_PollPads(PadEvent, NULL);
    }

    return SMT_GetChar();
}

void TXT_Sleep(int timeout)
{
    int fds[8];
    int n = 0;

    if (event_callback != NULL)
    {
        n = SMT_PadFds(fds, 8);
    }

    SMT_Sleep(timeout, fds, n);
}

void TXT_SDL_SetEventCallback(TxtSDLEventCallbackFunc callback, void *user_data)
{
    event_callback = callback;
    event_callback_data = user_data;

    // The buttons held now aren't presses

    if (callback != NULL)
    {
        SMT_PollPads(NULL, NULL);
    }
}
