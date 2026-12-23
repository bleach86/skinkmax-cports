//
// Music on Skink Max's Gravis Ultrasound, as DMX played it on an
// UltraSound: the songs made MIDI files (Chocolate Doom's mus2mid.c) and
// played by jfaudiolib's GUS driver, through libgusmidi, with the patch
// map the IWAD carries for the card, its DMXGUS or DMXGUSC lump.
//
// snd_musicdevice 5 in the config file picks it, the GUS as DMX's setup
// numbered the cards, and so does -gus; 3 (the Sound Blaster, the
// default) or 2 (the AdLib) play the OPL3 (i_oplmusic.c), and so does the
// GUS when it can't be had.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libgusmidi.h>
#include <music.h>
#include <sndcards.h>

#include "doomtype.h"
#include "i_sound.h"
#include "memio.h"
#include "mus2mid.h"
#include "w_wad.h"
#include "z_zone.h"

typedef struct
{
    void *data;
    unsigned int len;
} gus_song_t;

static boolean music_initialized = false;

static boolean IsMid(byte *mem, int len)
{
    return len > 4 && !memcmp(mem, "MThd", 4);
}

// The patch map Doom's setup gave DMX for the card, from the IWAD: Doom's
// DMXGUS, or Doom II's DMXGUSC, looked for in that order as Chocolate
// Doom's gusconf.c looks
static void LoadPatchMap(void)
{
    char *name = "DMXGUS";
    int lumpnum = W_CheckNumForName(name);

    if (lumpnum < 0)
    {
        name = "DMXGUSC";
        lumpnum = W_CheckNumForName(name);
    }

    if (lumpnum < 0)
    {
        return;
    }

    if (gusmidi_dmxgus(W_CacheLumpNum(lumpnum, PU_STATIC),
                       W_LumpLength(lumpnum)) == 0)
    {
        printf("I_GUS: the %s patch map\n", name);
    }

    W_ReleaseLumpNum(lumpnum);
}

static boolean I_GUS_InitMusic(void)
{
    if (MUSIC_Init(ASS_GUS, NULL) != MUSIC_Ok)
    {
        fprintf(stderr, "I_GUS_InitMusic: %s\n",
                MUSIC_ErrorString(MUSIC_ErrorCode));
        return false;
    }

    LoadPatchMap();
    music_initialized = true;

    return true;
}

static void I_GUS_ShutdownMusic(void)
{
    if (music_initialized)
    {
        MUSIC_StopSong();
        MUSIC_Shutdown();
        music_initialized = false;
    }
}

// Doom's 0 to 127, the driver's 0 to 255
static void I_GUS_SetMusicVolume(int volume)
{
    if (music_initialized)
    {
        MUSIC_SetVolume(volume * 2);
    }
}

static void I_GUS_PauseSong(void)
{
    if (music_initialized)
    {
        MUSIC_Pause();
    }
}

static void I_GUS_ResumeSong(void)
{
    if (music_initialized)
    {
        MUSIC_Continue();
    }
}

static void *I_GUS_RegisterSong(void *data, int len)
{
    gus_song_t *song;
    void *buf;
    size_t buflen;

    if (!music_initialized)
    {
        return NULL;
    }

    song = malloc(sizeof(*song));

    if (song == NULL)
    {
        return NULL;
    }

    if (IsMid(data, len))
    {
        buf = data;
        buflen = len;
        song->data = malloc(buflen);

        if (song->data != NULL)
        {
            memcpy(song->data, buf, buflen);
        }
    }
    else
    {
        // A MUS lump, made a MIDI file
        MEMFILE *instream = mem_fopen_read(data, len);
        MEMFILE *outstream = mem_fopen_write();

        song->data = NULL;

        if (mus2mid(instream, outstream) == 0)
        {
            mem_get_buf(outstream, &buf, &buflen);
            song->data = malloc(buflen);

            if (song->data != NULL)
            {
                memcpy(song->data, buf, buflen);
            }
        }

        mem_fclose(instream);
        mem_fclose(outstream);
    }

    if (song->data == NULL)
    {
        fprintf(stderr, "I_GUS_RegisterSong: Failed to load MID.\n");
        free(song);
        return NULL;
    }

    song->len = buflen;

    return song;
}

static void I_GUS_UnRegisterSong(void *handle)
{
    gus_song_t *song = handle;

    if (song != NULL)
    {
        free(song->data);
        free(song);
    }
}

static void I_GUS_PlaySong(void *handle, boolean looping)
{
    gus_song_t *song = handle;

    if (!music_initialized || song == NULL)
    {
        return;
    }

    MUSIC_PlaySong(song->data, song->len,
                   looping ? MUSIC_LoopSong : MUSIC_PlayOnce);
}

static void I_GUS_StopSong(void)
{
    if (music_initialized)
    {
        MUSIC_StopSong();
    }
}

static boolean I_GUS_MusicIsPlaying(void)
{
    return music_initialized && MUSIC_SongPlaying();
}

static snddevice_t music_gus_devices[] =
{
    SNDDEVICE_GUS,
};

music_module_t music_gus_module =
{
    music_gus_devices,
    arrlen(music_gus_devices),
    I_GUS_InitMusic,
    I_GUS_ShutdownMusic,
    I_GUS_SetMusicVolume,
    I_GUS_PauseSong,
    I_GUS_ResumeSong,
    I_GUS_RegisterSong,
    I_GUS_UnRegisterSong,
    I_GUS_PlaySong,
    I_GUS_StopSong,
    I_GUS_MusicIsPlaying,
    NULL,  // Poll
};
