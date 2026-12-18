//
// Skink Max: what's left of Chocolate Doom's SDL parts.
//
// - The joystick (i_joystick.c, SDL's game controllers): none yet. Its
//   variables are bound all the same, so a configuration file keeps them.
// - textscreen (SDL's): TXT_Init fails, so Heretic and Hexen skip their
//   text startup screens; and there's no ENDTEXT screen at exit
//   (i_endoom.c).
// - The SDL sound's libsamplerate settings (i_sdlsound.c): kept for the
//   configuration file.
// - The network game's waiting screen (net_gui.c, textscreen's): none; the
//   network game itself needs SDL2_net, which is off.
//

#include <stdlib.h>

#include "doomtype.h"
#include "i_endoom.h"
#include "i_joystick.h"
#include "i_sound.h"
#include "m_config.h"
#include "m_misc.h"
#include "net_gui.h"
#include "txt_main.h"
#include "txt_io.h"

// i_joystick.c

static int usejoystick = 0;
static int use_gamepad = 0;
static int gamepad_type = 0;
static char *joystick_guid = "";
static int joystick_index = -1;
static int joystick_x_axis = 0;
static int joystick_x_invert = 0;
static int joystick_y_axis = 1;
static int joystick_y_invert = 0;
static int joystick_strafe_axis = -1;
static int joystick_strafe_invert = 0;
static int joystick_look_axis = -1;
static int joystick_look_invert = 0;
static int joystick_x_dead_zone = 33;
static int joystick_y_dead_zone = 33;
static int joystick_strafe_dead_zone = 33;
static int joystick_look_dead_zone = 33;
int use_analog = 0;
int joystick_turn_sensitivity = 10;
int joystick_move_sensitivity = 10;
int joystick_look_sensitivity = 10;
static int joystick_physical_buttons[NUM_VIRTUAL_BUTTONS] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
};

void I_InitJoystick(void)
{
}

void I_ShutdownJoystick(void)
{
}

void I_UpdateJoystick(void)
{
}

void I_BindJoystickVariables(void)
{
    int i;

    M_BindIntVariable("use_joystick",          &usejoystick);
    M_BindIntVariable("use_gamepad",           &use_gamepad);
    M_BindIntVariable("gamepad_type",          &gamepad_type);
    M_BindStringVariable("joystick_guid",      &joystick_guid);
    M_BindIntVariable("joystick_index",        &joystick_index);
    M_BindIntVariable("joystick_x_axis",       &joystick_x_axis);
    M_BindIntVariable("joystick_y_axis",       &joystick_y_axis);
    M_BindIntVariable("joystick_strafe_axis",  &joystick_strafe_axis);
    M_BindIntVariable("joystick_x_invert",     &joystick_x_invert);
    M_BindIntVariable("joystick_y_invert",     &joystick_y_invert);
    M_BindIntVariable("joystick_strafe_invert",&joystick_strafe_invert);
    M_BindIntVariable("joystick_look_axis",    &joystick_look_axis);
    M_BindIntVariable("joystick_look_invert",  &joystick_look_invert);
    M_BindIntVariable("joystick_x_dead_zone", &joystick_x_dead_zone);
    M_BindIntVariable("joystick_y_dead_zone", &joystick_y_dead_zone);
    M_BindIntVariable("joystick_strafe_dead_zone", &joystick_strafe_dead_zone);
    M_BindIntVariable("joystick_look_dead_zone", &joystick_look_dead_zone);
    M_BindIntVariable("use_analog", &use_analog);
    M_BindIntVariable("joystick_turn_sensitivity", &joystick_turn_sensitivity);
    M_BindIntVariable("joystick_move_sensitivity", &joystick_move_sensitivity);
    M_BindIntVariable("joystick_look_sensitivity", &joystick_look_sensitivity);

    for (i = 0; i < NUM_VIRTUAL_BUTTONS; ++i)
    {
        char name[32];
        M_snprintf(name, sizeof(name), "joystick_physical_button%i", i);
        M_BindIntVariable(name, &joystick_physical_buttons[i]);
    }
}

// i_sdlsound.c

int use_libsamplerate = 0;
float libsamplerate_scale = 0.65f;

// i_endoom.c

void I_Endoom(byte *endoom_data)
{
}

// net_gui.c

void NET_WaitForLaunch(void)
{
}

// textscreen

int TXT_Init(void)
{
    return 0;
}

void TXT_Shutdown(void)
{
}

unsigned char *TXT_GetScreenData(void)
{
    return NULL;
}

int TXT_GetChar(void)
{
    return -1;
}

void TXT_UpdateScreen(void)
{
}

void TXT_SetWindowTitle(const char *title)
{
}

void TXT_PutChar(int c)
{
}

void TXT_Puts(const char *s)
{
}

void TXT_GotoXY(int x, int y)
{
}

void TXT_FGColor(txt_color_t color)
{
}

void TXT_BGColor(int color, int blinking)
{
}
