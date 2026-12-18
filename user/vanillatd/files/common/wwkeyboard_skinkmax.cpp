//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection

/*
** Skink Max's keyboard, mouse and pad, in place of SDL2's
** (wwkeyboard_sdl2.cpp, which this follows):
**
**   keyboard : the console's, read raw (libskinkmax), its keycodes as
**              Windows' virtual keys, those of a US keyboard
**   mouse    : the first event device with one (libskinkmax), moving the
**              pointer as SDL2's raw input does
**   pad      : player 1's, the first of libskinkmax's pads with a
**              gamepad's buttons, its buttons as SDL2's game controller has them, by
**              position, its left stick moving the pointer and its right
**              one scrolling the map; but its d-pad moves the pointer too,
**              in place of keys 1 to 4, as MiSTer gives a pad without
**              sticks its d-pad as the left stick as well. Always read,
**              without SDL2's ControllerEnabled: a pad not touched gives
**              nothing.
*/

#include "macros.h"
#include "wwkeyboard_skinkmax.h"
#include "video.h"
#include "settings.h"
#include <cmath>
#include <cstdlib>
#include <string.h>
#include <linux/input.h>

void Focus_Loss();
void Focus_Restore();
void Process_Network();

/*
** Linux's keycodes (linux/input-event-codes.h), as virtual keys
*/
static const unsigned char keymap[] = {
    VK_NONE,      VK_ESCAPE,    VK_1,         VK_2,         VK_3,         VK_4,         VK_5,         VK_6,
    VK_7,         VK_8,         VK_9,         VK_0,         VK_NONE_BD,   VK_NONE_BB,   VK_BACK,      VK_TAB,
    VK_Q,         VK_W,         VK_E,         VK_R,         VK_T,         VK_Y,         VK_U,         VK_I,
    VK_O,         VK_P,         VK_NONE_DB,   VK_NONE_DD,   VK_RETURN,    VK_CONTROL,   VK_A,         VK_S,
    VK_D,         VK_F,         VK_G,         VK_H,         VK_J,         VK_K,         VK_L,         VK_NONE_BA,
    VK_NONE_DE,   VK_NONE_C0,   VK_SHIFT,     VK_NONE_DC,   VK_Z,         VK_X,         VK_C,         VK_V,
    VK_B,         VK_N,         VK_M,         VK_NONE_BC,   VK_NONE_BE,   VK_NONE_BF,   VK_SHIFT,     VK_MULTIPLY,
    VK_MENU,      VK_SPACE,     VK_CAPITAL,   VK_F1,        VK_F2,        VK_F3,        VK_F4,        VK_F5,
    VK_F6,        VK_F7,        VK_F8,        VK_F9,        VK_F10,       VK_NUMLOCK,   VK_SCROLL,    VK_NUMPAD7,
    VK_NUMPAD8,   VK_NUMPAD9,   VK_SUBTRACT,  VK_NUMPAD4,   VK_NUMPAD5,   VK_NUMPAD6,   VK_ADD,       VK_NUMPAD1,
    VK_NUMPAD2,   VK_NUMPAD3,   VK_NUMPAD0,   VK_DECIMAL,   VK_NONE,      VK_NONE,      VK_NONE,      VK_F11,
    VK_F12,       VK_NONE,      VK_NONE,      VK_NONE,      VK_NONE,      VK_NONE,      VK_NONE,      VK_NONE,
    VK_RETURN,    VK_CONTROL,   VK_DIVIDE,    VK_PRINT,     VK_MENU,      VK_NONE,      VK_HOME,      VK_UP,
    VK_PRIOR,     VK_LEFT,      VK_RIGHT,     VK_END,       VK_DOWN,      VK_NEXT,      VK_INSERT,    VK_DELETE,
    VK_NONE,      VK_NONE,      VK_NONE,      VK_NONE,      VK_NONE,      VK_NONE,      VK_NONE,      VK_PAUSE,
};

static WWKeyboardClassSkinkMax* Current;

static void Key(int code, int pressed)
{
    Current->Handle_Key(code, pressed);
}

static void Mouse_Moved(int dx, int dy)
{
    Move_Video_Mouse(static_cast<float>(dx), static_cast<float>(dy));
}

static void Mouse_Button(int n, int pressed)
{
    Current->Handle_Mouse_Button(n, pressed);
}

static void Mouse_Wheel(int clicks)
{
    Current->Handle_Mouse_Wheel(clicks);
}

WWKeyboardClassSkinkMax::~WWKeyboardClassSkinkMax()
{
    Close_Controller();
}

void WWKeyboardClassSkinkMax::Handle_Key(int code, int pressed)
{
    if (code >= 0 && code < ARRAY_SIZE(keymap) && keymap[code] != VK_NONE) {
        Put_Key_Message(keymap[code], !pressed);
    }
}

void WWKeyboardClassSkinkMax::Handle_Mouse_Button(int n, int pressed)
{
    static const unsigned short keys[] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON};
    int x, y;

    if (n > 2) {
        return; // the side buttons: none the game knows
    }
    Get_Video_Mouse(x, y);
    Put_Mouse_Message(keys[n], x, y, !pressed);
}

void WWKeyboardClassSkinkMax::Handle_Mouse_Wheel(int clicks)
{
    if (clicks > 0) { // scroll up
        Put_Key_Message(VK_MOUSEWHEEL_UP, false);
    } else if (clicks < 0) { // scroll down
        Put_Key_Message(VK_MOUSEWHEEL_DOWN, false);
    }
}

void WWKeyboardClassSkinkMax::Fill_Buffer_From_System(void)
{
#ifdef NETWORKING
    Process_Network();
#endif
    Current = this;

    if (!Is_Buffer_Full()) {
        SM_PollKeyboard(Key);
        SM_PollMouseEvents(Mouse_Moved, Mouse_Button, Mouse_Wheel);
        Poll_Controller();
    }

    if (Is_Gamepad_Active()) {
        Process_Controller_Axis_Motion();
    }
}

bool WWKeyboardClassSkinkMax::Is_Gamepad_Active()
{
    return Pad != nullptr;
}

void WWKeyboardClassSkinkMax::Open_Controller()
{
    for (int i = 0; i < SM_PadCount() && !Pad; i++) {
        SM_Pad* pad = SM_PadOpen(i);

        if (pad && SM_PadHasButton(pad, BTN_SOUTH)) {
            Pad = pad;
        } else {
            SM_PadClose(pad);
        }
    }
}

void WWKeyboardClassSkinkMax::Close_Controller()
{
    SM_PadClose(Pad);
    Pad = nullptr;
}

void WWKeyboardClassSkinkMax::Controller_Event(SM_Pad*, int type, int code, int value, void* user)
{
    WWKeyboardClassSkinkMax* self = (WWKeyboardClassSkinkMax*)user;

    if (type == EV_KEY) {
        self->Handle_Controller_Button(code, value != 0);
        return;
    }
    switch (code) {
    case ABS_X:
        self->StickX = value;
        break;
    case ABS_Y:
        self->StickY = value;
        break;
    case ABS_HAT0X:
        self->HatX = value < 0 ? -32768 : value > 0 ? 32767 : 0;
        break;
    case ABS_HAT0Y:
        self->HatY = value < 0 ? -32768 : value > 0 ? 32767 : 0;
        break;
    case ABS_RX:
        self->ControllerRightXAxis = value;
        break;
    case ABS_RY:
        self->ControllerRightYAxis = value;
        break;
    default:
        return;
    }
    self->Axes = true;
}

void WWKeyboardClassSkinkMax::Poll_Controller()
{
    if (!Pad) {
        return;
    }

    Axes = false;
    SM_PadPoll(Pad, Controller_Event, this);
    if (Axes) {
        Handle_Controller_Axes();
    }
}

void WWKeyboardClassSkinkMax::Process_Controller_Axis_Motion()
{
    const uint32_t currentTime = SM_Micros() / 1000;
    const float deltaTime = currentTime - LastControllerTime;
    LastControllerTime = currentTime;

    if (ControllerLeftXAxis != 0 || ControllerLeftYAxis != 0) {
        const int16_t xSign = (ControllerLeftXAxis > 0) - (ControllerLeftXAxis < 0);
        const int16_t ySign = (ControllerLeftYAxis > 0) - (ControllerLeftYAxis < 0);

        float movX = std::pow(std::abs(ControllerLeftXAxis), CONTROLLER_AXIS_SPEEDUP) * xSign * deltaTime
                     * Settings.Mouse.ControllerPointerSpeed / CONTROLLER_SPEED_MOD;
        float movY = std::pow(std::abs(ControllerLeftYAxis), CONTROLLER_AXIS_SPEEDUP) * ySign * deltaTime
                     * Settings.Mouse.ControllerPointerSpeed / CONTROLLER_SPEED_MOD;

        Move_Video_Mouse(movX, movY);
    }
}

void WWKeyboardClassSkinkMax::Handle_Controller_Axes()
{
    AnalogScrollActive = false;
    ScrollDirType directionX = SDIR_NONE;
    ScrollDirType directionY = SDIR_NONE;

    /*
    ** The pointer: the stick or the d-pad, whichever is pushed further;
    ** the same when one is the other.
    */
    int16_t x = std::abs(HatX) > std::abs(StickX) ? HatX : StickX;
    int16_t y = std::abs(HatY) > std::abs(StickY) ? HatY : StickY;

    ControllerLeftXAxis = std::abs(x) > CONTROLLER_L_DEADZONE ? x : 0;
    ControllerLeftYAxis = std::abs(y) > CONTROLLER_L_DEADZONE ? y : 0;

    if (std::abs(ControllerRightXAxis) > CONTROLLER_R_DEADZONE) {
        AnalogScrollActive = true;
        directionX = ControllerRightXAxis > 0 ? SDIR_E : SDIR_W;
    }
    if (std::abs(ControllerRightYAxis) > CONTROLLER_R_DEADZONE) {
        AnalogScrollActive = true;
        directionY = ControllerRightYAxis > 0 ? SDIR_S : SDIR_N;
    }

    if (directionX == SDIR_E && directionY == SDIR_N) {
        ScrollDirection = SDIR_NE;
    } else if (directionX == SDIR_E && directionY == SDIR_S) {
        ScrollDirection = SDIR_SE;
    } else if (directionX == SDIR_W && directionY == SDIR_N) {
        ScrollDirection = SDIR_NW;
    } else if (directionX == SDIR_W && directionY == SDIR_S) {
        ScrollDirection = SDIR_SW;
    } else if (directionX == SDIR_E) {
        ScrollDirection = SDIR_E;
    } else if (directionX == SDIR_W) {
        ScrollDirection = SDIR_W;
    } else if (directionY == SDIR_S) {
        ScrollDirection = SDIR_S;
    } else if (directionY == SDIR_N) {
        ScrollDirection = SDIR_N;
    }
}

/*
** As SDL2's game controller's buttons, by position: its A the bottom face
** button, B the right, X the left, Y the top
*/
void WWKeyboardClassSkinkMax::Handle_Controller_Button(int code, bool pressed)
{
    bool keyboardPress = false;
    bool mousePress = false;
    unsigned short key = VK_NONE;

    switch (code) {
    case BTN_SOUTH:
        mousePress = true;
        key = VK_LBUTTON;
        break;
    case BTN_EAST:
        mousePress = true;
        key = VK_RBUTTON;
        break;
    case BTN_WEST:
        keyboardPress = true;
        key = VK_G;
        break;
    case BTN_NORTH:
        keyboardPress = true;
        key = VK_F;
        break;
    case BTN_SELECT:
        keyboardPress = true;
        key = VK_ESCAPE;
        break;
    case BTN_START:
        keyboardPress = true;
        key = VK_RETURN;
        break;
    case BTN_TL:
        keyboardPress = true;
        key = VK_CONTROL;
        break;
    case BTN_TR:
        keyboardPress = true;
        key = VK_MENU;
        break;
    default:
        break;
    }

    if (keyboardPress) {
        Put_Key_Message(key, !pressed);
    } else if (mousePress) {
        int x, y;
        Get_Video_Mouse(x, y);
        Put_Mouse_Message(key, x, y, !pressed);
    }
}

bool WWKeyboardClassSkinkMax::Is_Analog_Scroll_Active()
{
    return AnalogScrollActive;
}

unsigned char WWKeyboardClassSkinkMax::Get_Scroll_Direction()
{
    return ScrollDirection;
}

/*
** A US keyboard's characters, as Windows' ToAscii gives them for the
** virtual keys: without shift, then with it
*/
KeyASCIIType WWKeyboardClassSkinkMax::To_ASCII(unsigned short key)
{
    static const struct
    {
        unsigned char Key;
        char Plain;
        char Shifted;
    } symbols[] = {
        {VK_SPACE, ' ', ' '},        {VK_0, '0', ')'},        {VK_1, '1', '!'},        {VK_2, '2', '@'},
        {VK_3, '3', '#'},            {VK_4, '4', '$'},        {VK_5, '5', '%'},        {VK_6, '6', '^'},
        {VK_7, '7', '&'},            {VK_8, '8', '*'},        {VK_9, '9', '('},        {VK_NONE_BA, ';', ':'},
        {VK_NONE_BB, '=', '+'},      {VK_NONE_BC, ',', '<'},  {VK_NONE_BD, '-', '_'},  {VK_NONE_BE, '.', '>'},
        {VK_NONE_BF, '/', '?'},      {VK_NONE_C0, '`', '~'},  {VK_NONE_DB, '[', '{'},  {VK_NONE_DC, '\\', '|'},
        {VK_NONE_DD, ']', '}'},      {VK_NONE_DE, '\'', '"'}, {VK_NUMPAD0, '0', '0'},  {VK_NUMPAD1, '1', '1'},
        {VK_NUMPAD2, '2', '2'},      {VK_NUMPAD3, '3', '3'},  {VK_NUMPAD4, '4', '4'},  {VK_NUMPAD5, '5', '5'},
        {VK_NUMPAD6, '6', '6'},      {VK_NUMPAD7, '7', '7'},  {VK_NUMPAD8, '8', '8'},  {VK_NUMPAD9, '9', '9'},
        {VK_MULTIPLY, '*', '*'},     {VK_ADD, '+', '+'},      {VK_SUBTRACT, '-', '-'}, {VK_DECIMAL, '.', '.'},
        {VK_DIVIDE, '/', '/'},       {VK_RETURN, '\r', '\r'}, {VK_BACK, '\b', '\b'},   {VK_TAB, '\t', '\t'},
        {VK_ESCAPE, '\x1b', '\x1b'},
    };

    if (key & WWKEY_RLS_BIT) {
        return KA_NONE;
    }

    bool shift = (key & WWKEY_SHIFT_BIT) != 0;
    key &= 0xFF; // drop all mods

    if (key >= VK_A && key <= VK_Z) {
        return (KeyASCIIType)(shift ? key : key + ('a' - 'A'));
    }

    for (unsigned i = 0; i < ARRAY_SIZE(symbols); i++) {
        if (symbols[i].Key == key) {
            return (KeyASCIIType)(shift ? symbols[i].Shifted : symbols[i].Plain);
        }
    }

    return KA_NONE;
}

WWKeyboardClass* CreateWWKeyboardClass(void)
{
    return new WWKeyboardClassSkinkMax;
}
