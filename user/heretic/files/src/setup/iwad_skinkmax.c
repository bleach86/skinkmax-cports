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
//      Skink Max: the IWAD the game plays, picked in the setup and kept
//      in the config file (iwad, d_iwad.c's iwad_file), for the game to
//      play when it isn't given one with -iwad; a dropdown list of the
//      IWADs installed, as the network game's (multiplayer.c's
//      IWADSelector).
//

#include <stdlib.h>
#include <strings.h>

#include "textscreen.h"

#include "d_iwad.h"
#include "m_config.h"
#include "m_misc.h"

#include "iwad_skinkmax.h"
#include "mode.h"

static const iwad_t **iwads;
static int selected;

void BindIWADVariable(void)
{
    if (gamemission == doom)
    {
        M_BindStringVariable("iwad", &iwad_file);
    }
}

static void IWADSelected(TXT_UNCAST_ARG(widget), TXT_UNCAST_ARG(unused))
{
    iwad_file = M_StringDuplicate(iwads[selected]->name);
}

// The config file's IWAD, if it's installed, or else the one the game
// finds first

static int CurrentIWAD(int num_iwads)
{
    GameMission_t mission;
    char *saved, *found;
    int i, result = 0;

    saved = iwad_file;
    for (i = 0; i < num_iwads; ++i)
    {
        if (!strcasecmp(iwads[i]->name, saved))
        {
            return i;
        }
    }

    iwad_file = "";
    found = D_FindIWAD(IWAD_MASK_DOOM, &mission);
    iwad_file = saved;

    for (i = 0; found != NULL && i < num_iwads; ++i)
    {
        if (!strcasecmp(iwads[i]->name, M_BaseName(found)))
        {
            result = i;
        }
    }

    free(found);
    return result;
}

txt_widget_t *GameIWADSelector(void)
{
    txt_dropdown_list_t *dropdown;
    const char **labels;
    int num_iwads;
    int i;

    iwads = GetIwads();

    for (num_iwads = 0; iwads[num_iwads] != NULL; ++num_iwads)
    {
    }

    if (num_iwads == 0)
    {
        return (txt_widget_t *) TXT_NewLabel("No IWADs found");
    }

    labels = malloc(sizeof(*labels) * num_iwads);

    for (i = 0; i < num_iwads; ++i)
    {
        labels[i] = iwads[i]->description;
    }

    selected = CurrentIWAD(num_iwads);

    dropdown = TXT_NewDropdownList(&selected, labels, num_iwads);
    TXT_SignalConnect(dropdown, "changed", IWADSelected, NULL);

    return (txt_widget_t *) TXT_NewHorizBox(TXT_NewLabel("Game: "),
                                            dropdown, NULL);
}
