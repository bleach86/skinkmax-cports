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
// Raptor's textscreen on Skink Max, in place of its txt_sdl.c: the
// screen, keys and mouse from libskinkmax-txt, and here the rest of
// Raptor's txt_sdl.c, its pads working the menus (CalJoy, MapJoyKey,
// MapJoyText ...), on libskinkmax's pads as game controllers, and its
// event callback, given each pad button pressed (the setup's joystick
// button prompt)
//

#include <stdarg.h>
#include <stddef.h>

#include <libskinkmax.h>
#include <skinkmax-txt.h>

#include "doomkeys.h"
#include "txt_main.h"
#include "txt_sdl.h"

// The setup's colours: Raptor's txt_sdl.c's, the VGA's
static const unsigned char ega_colors[16][3] =
{
    {0x00, 0x00, 0x00},          // 0: Black
    {0x00, 0x00, 0xa8},          // 1: Blue
    {0x00, 0xa8, 0x00},          // 2: Green
    {0x00, 0xa8, 0xa8},          // 3: Cyan
    {0xa8, 0x00, 0x00},          // 4: Red
    {0xa8, 0x00, 0xa8},          // 5: Magenta
    {0xa8, 0x54, 0x00},          // 6: Brown
    {0xa8, 0xa8, 0xa8},          // 7: Grey
    {0x54, 0x54, 0x54},          // 8: Dark grey
    {0x54, 0x54, 0xfe},          // 9: Bright blue
    {0x54, 0xfe, 0x54},          // 10: Bright green
    {0x54, 0xfe, 0xfe},          // 11: Bright cyan
    {0xfe, 0x54, 0x54},          // 12: Bright red
    {0xfe, 0x54, 0xfe},          // 13: Bright magenta
    {0xfe, 0xfe, 0x54},          // 14: Yellow
    {0xfe, 0xfe, 0xfe},          // 15: Bright white
};

static TxtSDLEventCallbackFunc event_callback;
static void *event_callback_data;

#define MAX_CONTROLLERS 4
// The first four game controllers; the core's pads stay as long as it
// runs, so they are opened once, as TXT_Init opens SDL's
static SM_Pad *TXT_ControllerHandles[MAX_CONTROLLERS];
// Their buttons held at the last look, for the presses
static int held[MAX_CONTROLLERS][SM_CONTROLLER_BUTTONS];
static int ControllerIndex;
static int joy[MAX_CONTROLLERS][11];
static int joyinputlock[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
static int joyactive = 0;
static unsigned int lastTime = 0;
static int asciitable = 0;
static int spaceflag = 0;
static int updateascii = 0;

static unsigned int GetTicks(void)
{
    return (unsigned int)(SM_Micros() / 1000);
}

static void ResetJoy(void)
{
    for (ControllerIndex = 0; ControllerIndex < MAX_CONTROLLERS; ++ControllerIndex)
    {
        for (int i = 0; i < 11; i++)
            joy[ControllerIndex][i] = 0;
    }
}

static void CalJoy(void)
{
    int JoystickIndex;

    ControllerIndex = 0;

    for (JoystickIndex = 0; JoystickIndex < SM_PadCount(); ++JoystickIndex)
    {
        SM_Pad *pad;

        if (ControllerIndex >= MAX_CONTROLLERS)
        {
            break;
        }

        pad = SM_PadOpen(JoystickIndex);
        if (!pad)
        {
            continue;
        }
        if (!SM_PadIsController(pad))
        {
            SM_PadClose(pad);
            continue;
        }

        TXT_ControllerHandles[ControllerIndex] = pad;
        for (int b = 0; b < SM_CONTROLLER_BUTTONS; b++)
            held[ControllerIndex][b] = SM_PadControllerButton(pad, b);
        ControllerIndex++;
    }
}

static void CloJoy(void)
{
    ResetJoy();

    for (ControllerIndex = 0; ControllerIndex < MAX_CONTROLLERS; ++ControllerIndex)
    {
        SM_PadClose(TXT_ControllerHandles[ControllerIndex]);
        TXT_ControllerHandles[ControllerIndex] = NULL;
    }
}

int TXT_Init(int fullscreen, int resizable, int aspect_ratio_correct)
{
    // No window: the whole screen, in its own mode
    (void)fullscreen;
    (void)resizable;
    (void)aspect_ratio_correct;

    if (!SMT_Init(ega_colors))
        return 0;

    CalJoy();

    TXT_SetInputMode(TXT_INPUT_NORMAL);

    return 1;
}

void TXT_Shutdown(void)
{
    CloJoy();
    SMT_Shutdown();
}

void TXT_LockJoyInputAll(int flag)
{
    ResetJoy();

    for (int i = 0; i < 11; i++)
        joyinputlock[i] = flag;
}

void TXT_LockJoyInput(int buttonaxis, int flag)
{
    ResetJoy();

    joyinputlock[buttonaxis] = flag;
}

// Raptor's EvJoyButton, the buttons it works the menus with
static void EvJoyButton(void)
{
    static const struct
    {
        int joy, button;
    } buttons[] = {
        {TXT_JOY_UP, SM_CONTROLLER_DPAD_UP},
        {TXT_JOY_DOWN, SM_CONTROLLER_DPAD_DOWN},
        {TXT_JOY_LEFT, SM_CONTROLLER_DPAD_LEFT},
        {TXT_JOY_RIGHT, SM_CONTROLLER_DPAD_RIGHT},
        {TXT_JOY_START, SM_CONTROLLER_START},
        {TXT_JOY_BACK, SM_CONTROLLER_BACK},
        {TXT_JOY_A, SM_CONTROLLER_A},
        {TXT_JOY_B, SM_CONTROLLER_B},
        {TXT_JOY_X, SM_CONTROLLER_X},
    };

    for (ControllerIndex = 0; ControllerIndex < MAX_CONTROLLERS; ++ControllerIndex)
    {
        SM_Pad *pad = TXT_ControllerHandles[ControllerIndex];

        if (pad != NULL)
        {
            for (unsigned int i = 0; i < sizeof(buttons) / sizeof(*buttons); i++)
            {
                if (!joyinputlock[buttons[i].joy])
                    joy[ControllerIndex][buttons[i].joy] = SM_PadControllerButton(pad, buttons[i].button);
            }
        }
    }
}

static int ConvJoyAxisValue(int AxisValue, int RangeDivison)
{
    int deadzone = 8000;
    int result;

    if (AxisValue == 0 ||
        (AxisValue > 0 && AxisValue < deadzone) ||
        (AxisValue < 0 && AxisValue > -deadzone))
        return 0;

    if (AxisValue > 0)
        result = (AxisValue - deadzone) * RangeDivison / (32767 - deadzone);
    else
        result = (AxisValue + deadzone) * RangeDivison / (32768 - deadzone);

    return result;
}

static void EvJoyAxis(void)
{
    for (ControllerIndex = 0; ControllerIndex < MAX_CONTROLLERS; ++ControllerIndex)
    {
        SM_Pad *pad = TXT_ControllerHandles[ControllerIndex];

        if (pad != NULL)
        {
            if (!joyinputlock[TXT_JOY_STICKX])
                joy[ControllerIndex][TXT_JOY_STICKX] = ConvJoyAxisValue(SM_PadControllerAxis(pad, SM_CONTROLLER_LEFTX), 6);

            if (!joyinputlock[TXT_JOY_STICKY])
                joy[ControllerIndex][TXT_JOY_STICKY] = ConvJoyAxisValue(SM_PadControllerAxis(pad, SM_CONTROLLER_LEFTY), 6);
        }
    }
}

// The pads' events, as TXT_GetChar takes SDL's: each button pressed to
// the event callback, which may eat it, then the buttons and stick held
static void PollPads(void)
{
    int eaten = 0;

    for (int i = 0; i < MAX_CONTROLLERS; i++)
    {
        SM_Pad *pad = TXT_ControllerHandles[i];

        if (pad == NULL)
            continue;

        SM_PadPoll(pad, NULL, NULL);

        for (int b = 0; b < SM_CONTROLLER_BUTTONS; b++)
        {
            int now = SM_PadControllerButton(pad, b);

            if (now && !held[i][b] && event_callback != NULL &&
                event_callback(b, event_callback_data))
            {
                eaten = 1;
            }
            held[i][b] = now;
        }
    }

    if (!eaten)
    {
        EvJoyButton();
        EvJoyAxis();
    }
}

static int MapJoyText(int index)
{
    if (joy[index][TXT_JOY_A])
    {
        spaceflag = 1;
        asciitable = 0;
        return 0x20;
    }

    if (joy[index][TXT_JOY_X])
    {
        asciitable = 0;
        return KEY_BACKSPACE;
    }

    if (joy[index][TXT_JOY_B] || joy[index][TXT_JOY_BACK])
    {
        asciitable = 0;
        return KEY_ESCAPE;
    }

    if (joy[index][TXT_JOY_START])
    {
        asciitable = 0;
        return KEY_ENTER;
    }

    if (joy[index][TXT_JOY_STICKY] < 0 || joy[index][TXT_JOY_UP])
    {
        if (spaceflag)
        {
            spaceflag = 0;
            asciitable = 0x40;
        }
        if (asciitable)
            asciitable++;
        else if (!asciitable)
            asciitable = 0x41;
        if (asciitable > 0x7e)
            asciitable = 0x41;

        updateascii = 1;
        return KEY_BACKSPACE;
    }

    if (joy[index][TXT_JOY_STICKY] > 0 || joy[index][TXT_JOY_DOWN])
    {
        if (spaceflag)
        {
            spaceflag = 0;
            asciitable = 0x42;
        }
        if (asciitable)
            asciitable--;
        else if (!asciitable)
            asciitable = 0x41;
        if (asciitable < 0x21)
            asciitable = 0x41;

        updateascii = 1;
        return KEY_BACKSPACE;
    }

    return 0;
}

static int MapJoyKey(void)
{
    for (ControllerIndex = 0; ControllerIndex < MAX_CONTROLLERS; ControllerIndex++)
    {
        if (joy[ControllerIndex][TXT_JOY_STICKX] || joy[ControllerIndex][TXT_JOY_STICKY] ||
            joy[ControllerIndex][TXT_JOY_UP] || joy[ControllerIndex][TXT_JOY_DOWN] ||
            joy[ControllerIndex][TXT_JOY_LEFT] || joy[ControllerIndex][TXT_JOY_RIGHT] ||
            joy[ControllerIndex][TXT_JOY_START] || joy[ControllerIndex][TXT_JOY_BACK] ||
            joy[ControllerIndex][TXT_JOY_A] || joy[ControllerIndex][TXT_JOY_B] ||
            joy[ControllerIndex][TXT_JOY_X])
        {
            unsigned int currentTime;
            currentTime = GetTicks();
            joyactive = 1;

            if (currentTime > lastTime + 200)
            {
                lastTime = currentTime;

                if (SMT_GetInputMode() == TXT_INPUT_TEXT)
                    return MapJoyText(ControllerIndex);

                if (joy[ControllerIndex][TXT_JOY_STICKX] > 0 || joy[ControllerIndex][TXT_JOY_RIGHT])
                    return KEY_RIGHTARROW;

                if (joy[ControllerIndex][TXT_JOY_STICKX] < 0 || joy[ControllerIndex][TXT_JOY_LEFT])
                    return KEY_LEFTARROW;

                if (joy[ControllerIndex][TXT_JOY_STICKY] > 0 || joy[ControllerIndex][TXT_JOY_DOWN])
                    return KEY_DOWNARROW;

                if (joy[ControllerIndex][TXT_JOY_STICKY] < 0 || joy[ControllerIndex][TXT_JOY_UP])
                    return KEY_UPARROW;

                if (joy[ControllerIndex][TXT_JOY_START])
                    return KEY_ENTER;

                if (joy[ControllerIndex][TXT_JOY_BACK])
                    return KEY_ESCAPE;

                if (joy[ControllerIndex][TXT_JOY_A])
                    return KEY_ENTER;

                if (joy[ControllerIndex][TXT_JOY_B])
                    return KEY_ESCAPE;

                if (joy[ControllerIndex][TXT_JOY_X])
                    return KEY_F10;
            }
            return 0;
        }
    }
    joyactive = 0;
    return 0;
}

signed int TXT_GetChar(void)
{
    int c;

    PollPads();

    c = SMT_GetChar();
    if (c != -1)
        return c;

    int joykey = MapJoyKey();

    if (joykey)
        return joykey;

    if (updateascii)
    {
        updateascii = 0;
        return TXT_UNICODE_TO_KEY(asciitable);
    }

    return -1;
}

void TXT_Sleep(int timeout)
{
    int fds[MAX_CONTROLLERS];
    int n = 0;

    for (int i = 0; i < MAX_CONTROLLERS; i++)
    {
        if (TXT_ControllerHandles[i] != NULL)
            fds[n++] = SM_PadFd(TXT_ControllerHandles[i]);
    }

    // A pad held: Raptor's txt_sdl.c doesn't wait, so that it repeats;
    // here, until the repeat is due
    if (joyactive)
    {
        int repeat = (int)(lastTime + 200 - GetTicks()) + 1;

        if (repeat < 1)
            return;
        if (timeout == 0 || timeout > repeat)
            timeout = repeat;
    }

    SMT_Sleep(timeout, fds, n);
}

void TXT_SDL_SetEventCallback(TxtSDLEventCallbackFunc callback, void *user_data)
{
    event_callback = callback;
    event_callback_data = user_data;
}
