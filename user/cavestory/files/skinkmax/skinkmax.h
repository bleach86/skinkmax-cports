/*
 * NXEngine-evo on Skink Max: what the parts of SDL's stand-in share
 * between them.
 */

#ifndef SKINKMAX_H
#define SKINKMAX_H

#include "SDL.h"

/* What SDL_GetError() gives next */
void SM_SetError(const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(1);

#endif
