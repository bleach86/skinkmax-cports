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
//      Skink Max: the saved games of fbdoom, Doom's port before this
//      one, brought over. fbdoom kept them in ~/.fbdoom/savegame, one
//      folder for every game; Chocolate Doom keeps each game's apart
//      (Doom's, Doom II's, Freedoom's ...). So at each start, those that
//      are the game's go into its slots that are empty: a save is the
//      game's when its map is there and has the same sectors and lines,
//      their tags as the save has them (a tag never changes in play;
//      Doom's E1M3 and Doom II's MAP03 are both episode 1, map 3 in the
//      header). ~/.fbdoom is left as it was.
//

#include <stdio.h>
#include <stdlib.h>

#include "doomdata.h"
#include "doomstat.h"
#include "dstrings.h"
#include "m_config.h"
#include "m_misc.h"
#include "p_saveg.h"
#include "w_wad.h"
#include "z_zone.h"

#include "fbdoom_saves.h"

// The load menu's slots
#define SLOTS 6

// The save's header, then each player's record (P_ArchivePlayers: each
// at a 4-byte boundary), then the world (P_ArchiveWorld)
#define HEADER (SAVESTRINGSIZE + VERSIONSIZE + 3 + MAXPLAYERS + 3)
#define PLAYER 280
// The world: each sector 7 shorts, the tag the 7th; each line 3, the
// tag the 3rd, then 5 for each side it has
#define SAVE_SECTOR 14
#define SAVE_LINE 6
#define SAVE_SIDE 10
// The map's lumps: SECTORS 26 bytes each, the tag at 24; LINEDEFS 14,
// the tag at 8, the sides at 10 and 12
#define MAP_SECTOR 26
#define MAP_LINE 14

static int Short(const byte *p)
{
    return (short) (p[0] | (p[1] << 8));
}

// Whether the save is a game of the map its header names, in this game
static boolean SaveIsGames(const byte *save, size_t len)
{
    char name[9];
    const byte *sectors, *linedefs;
    int lump, nsectors, nlines, i;
    size_t pos = HEADER;
    boolean ok = true;

    if (len < HEADER)
    {
        return false;
    }

    if (gamemode == commercial)
    {
        M_snprintf(name, sizeof(name), "MAP%02d",
                   save[SAVESTRINGSIZE + VERSIONSIZE + 2]);
    }
    else
    {
        M_snprintf(name, sizeof(name), "E%dM%d",
                   save[SAVESTRINGSIZE + VERSIONSIZE + 1],
                   save[SAVESTRINGSIZE + VERSIONSIZE + 2]);
    }

    lump = W_CheckNumForName(name);
    if (lump < 0)
    {
        return false;
    }

    for (i = 0; i < MAXPLAYERS; ++i)
    {
        if (save[SAVESTRINGSIZE + VERSIONSIZE + 3 + i])
        {
            pos = (pos + 3) & ~(size_t) 3;
            pos += PLAYER;
        }
    }

    sectors = W_CacheLumpNum(lump + ML_SECTORS, PU_STATIC);
    linedefs = W_CacheLumpNum(lump + ML_LINEDEFS, PU_STATIC);
    nsectors = W_LumpLength(lump + ML_SECTORS) / MAP_SECTOR;
    nlines = W_LumpLength(lump + ML_LINEDEFS) / MAP_LINE;

    for (i = 0; ok && i < nsectors; ++i)
    {
        ok = pos + SAVE_SECTOR <= len
          && Short(save + pos + 12) == Short(sectors + MAP_SECTOR * i + 24);
        pos += SAVE_SECTOR;
    }

    for (i = 0; ok && i < nlines; ++i)
    {
        const byte *line = linedefs + MAP_LINE * i;

        ok = pos + SAVE_LINE <= len
          && Short(save + pos + 4) == Short(line + 8);
        pos += SAVE_LINE;
        pos += SAVE_SIDE * ((Short(line + 10) != -1)
                          + (Short(line + 12) != -1));
    }

    W_ReleaseLumpNum(lump + ML_SECTORS);
    W_ReleaseLumpNum(lump + ML_LINEDEFS);

    // and the thinkers after them
    return ok && pos < len;
}

static boolean CopySave(const char *from, const char *to)
{
    FILE *f;
    byte *save;
    long len;
    boolean ok = false;

    f = fopen(from, "rb");
    if (f == NULL)
    {
        return false;
    }

    len = M_FileLength(f);
    save = len > 0 ? malloc(len) : NULL;
    if (save != NULL && fread(save, 1, len, f) == (size_t) len)
    {
        ok = true;
    }
    fclose(f);

    ok = ok && SaveIsGames(save, len) && M_WriteFile(to, save, len);
    free(save);

    return ok;
}

void D_CopyFbdoomSaves(void)
{
    const char *home = getenv("HOME");
    char *fbdir;
    int slot;

    if (home == NULL || savegamedir == NULL || savegamedir[0] == '\0')
    {
        return;
    }

    fbdir = M_StringJoin(home, "/.fbdoom/savegame/", NULL);

    for (slot = 0; slot < SLOTS; ++slot)
    {
        char name[32];
        char *from, *to;

        M_snprintf(name, sizeof(name), SAVEGAMENAME "%d.dsg", slot);
        from = M_StringJoin(fbdir, name, NULL);
        to = M_StringJoin(savegamedir, name, NULL);

        if (M_FileExists(from) && !M_FileExists(to) && CopySave(from, to))
        {
            printf("Brought fbdoom's %s over\n", from);
        }

        free(from);
        free(to);
    }

    free(fbdir);
}
