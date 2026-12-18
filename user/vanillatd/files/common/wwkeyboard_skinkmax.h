#pragma once
#include "wwkeyboard.h"
#include <libskinkmax.h>
#include <stdint.h>

/*
** Skink Max's keyboard, mouse and pad, in place of SDL2's
** (wwkeyboard_sdl2.cpp, which this follows). The keys come as Windows'
** virtual keys, as the game's own (wwkeyboard.h without SDL).
*/
class WWKeyboardClassSkinkMax : public WWKeyboardClass
{
public:
    virtual ~WWKeyboardClassSkinkMax();

    virtual void Fill_Buffer_From_System(void);
    virtual bool Is_Gamepad_Active();
    virtual void Open_Controller();
    virtual void Close_Controller();
    virtual bool Is_Analog_Scroll_Active();
    virtual unsigned char Get_Scroll_Direction();
    virtual KeyASCIIType To_ASCII(unsigned short key);

    void Handle_Key(int code, int pressed);
    void Handle_Mouse_Button(int n, int pressed);
    void Handle_Mouse_Wheel(int clicks);

private:
    void Poll_Controller();
    static void Controller_Event(SM_Pad* pad, int type, int code, int value, void* user);
    void Handle_Controller_Axes();
    void Handle_Controller_Button(int code, bool pressed);
    void Process_Controller_Axis_Motion();

    // as wwkeyboard_sdl2.h's: these turn user-friendly pointer speed values
    // into more useable ones
    static constexpr float CONTROLLER_SPEED_MOD = 2000000.0f;
    // bigger value correndsponds to faster pointer movement speed with bigger stick axis values
    static constexpr float CONTROLLER_AXIS_SPEEDUP = 1.03f;

    enum
    {
        CONTROLLER_L_DEADZONE = 4000,
        CONTROLLER_R_DEADZONE = 6000,
    };

    SM_Pad* Pad = nullptr;
    bool Axes = false;
    // the axes as SDL's, -32768 to 32767
    int16_t StickX = 0;
    int16_t StickY = 0;
    int16_t HatX = 0;
    int16_t HatY = 0;
    int16_t ControllerLeftXAxis = 0;
    int16_t ControllerLeftYAxis = 0;
    int16_t ControllerRightXAxis = 0;
    int16_t ControllerRightYAxis = 0;
    uint32_t LastControllerTime = 0;
    bool AnalogScrollActive = false;
    ScrollDirType ScrollDirection = SDIR_NONE;
};
