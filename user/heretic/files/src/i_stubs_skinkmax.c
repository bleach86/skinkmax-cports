//
// Skink Max: what's left of Chocolate Doom's SDL parts.
//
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
#include "i_sound.h"
#include "net_gui.h"
#include "txt_main.h"
#include "txt_io.h"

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
