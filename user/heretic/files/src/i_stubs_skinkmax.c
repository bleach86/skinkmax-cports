//
// Skink Max: what's left of Chocolate Doom's SDL parts.
//
// - The SDL sound's libsamplerate settings (i_sdlsound.c): kept for the
//   configuration file.
// - The network game's waiting screen (net_gui.c): none; the network
//   game itself needs SDL2_net, which is off.
//

#include "doomtype.h"
#include "i_sound.h"
#include "net_gui.h"

// i_sdlsound.c

int use_libsamplerate = 0;
float libsamplerate_scale = 0.65f;

// net_gui.c

void NET_WaitForLaunch(void)
{
}
