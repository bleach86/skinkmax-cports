//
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
//      Skink Max: the IWAD the game plays, picked in the setup
//      (iwad_skinkmax.c).
//

#ifndef SETUP_IWAD_SKINKMAX_H
#define SETUP_IWAD_SKINKMAX_H

#include "txt_widget.h"

// The game's IWAD, the config file's iwad, for Doom, the one game with
// more than one
void BindIWADVariable(void);

// The IWADs installed, as a dropdown list that sets iwad
txt_widget_t *GameIWADSelector(void);

#endif /* #ifndef SETUP_IWAD_SKINKMAX_H */
