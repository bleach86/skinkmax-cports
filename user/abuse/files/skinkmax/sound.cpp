/*
 *  Abuse on Skink Max: the sound effects and music, with jfaudiolib in
 *  place of src/sdlport/sound.cpp's SDL_mixer: the effects mixed and
 *  sent to ALSA, the music (the HMI files, turned into MIDI by hmi.cpp
 *  as upstream's are) played on the GUS, one of the cards their tracks
 *  are for, through libgusmidi, or (opl3 in abuserc, or -opl3) or
 *  without a GUS on the OPL3, a real one, through its AL_MIDI player.
 *
 *  Copyright (c) 2001 Anthony Kruize <trandor@labyrinth.net.au>
 *  Copyright (c) 2005-2011 Sam Hocevar <sam@hocevar.net>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 */

#if defined HAVE_CONFIG_H
#   include "config.h"
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

#include "fx_man.h"
#include "music.h"
#include "sndcards.h"

#include "sound.h"
#include "hmi.h"
#include "specs.h"
#include "setup.h"

extern flags_struct flags;
static int sound_enabled = 0;

/* The effects playing at once; upstream's SDL_mixer had 50, a lot to
 * mix on the board */
#define VOICES 16

/* The song playing: jfaudiolib plays one at a time */
static song *current_song;

//
// sound_init()
// Initialise audio
//
int sound_init( int argc, char **argv )
{
    char *datadir;
    char sfxdir[1024];
    struct stat st;
    int channels = 2, bits = 16, rate = 11025; // the effects' own
    int status;

    (void)argc;
    (void)argv;

    // Disable sound if requested.
    if( flags.nosound )
    {
        // User requested that sound be disabled
        printf( "Sound: Disabled (-nosound)\n" );
        return 0;
    }

    // Check for the sfx directory, disable sound if we can't find it.
    datadir = get_filename_prefix();
    snprintf( sfxdir, sizeof(sfxdir), "%ssfx", datadir );
    if( stat( sfxdir, &st ) != 0 || !S_ISDIR( st.st_mode ) )
    {
        // Didn't find the directory, so disable sound.
        printf( "Sound: Disabled (couldn't find the sfx directory %s)\n", sfxdir );
        return 0;
    }

    status = FX_Init( ASS_ALSA, VOICES, &channels, &bits, &rate, NULL );
    if( status != FX_Ok )
    {
        printf( "Sound: Unable to open audio - %s\nSound: Disabled (error)\n",
                FX_ErrorString( FX_Error ) );
        return 0;
    }
    sound_enabled = SFX_INITIALIZED;

    // opl3 in abuserc or -opl3 (setup.cpp)
    if( ( !flags.opl3 && MUSIC_Init( ASS_GUS, NULL ) == MUSIC_Ok ) ||
        MUSIC_Init( ASS_OPL3, NULL ) == MUSIC_Ok )
        sound_enabled |= MUSIC_INITIALIZED;
    else
        printf( "Sound: No music - %s\n", MUSIC_ErrorString( MUSIC_ErrorCode ) );

    printf( "Sound: Enabled\n" );

    // It's all good
    return sound_enabled;
}

//
// sound_uninit
//
// Shutdown audio and release any memory left over.
//
void sound_uninit()
{
    if (!sound_enabled)
        return;

    if (sound_enabled & MUSIC_INITIALIZED)
        MUSIC_Shutdown();
    FX_Shutdown();
    current_song = NULL;
    sound_enabled = 0;
}

//
// sound_effect constructor
//
// Read in the requested .wav file.
//
sound_effect::sound_effect(char const *filename)
{
    m_data = NULL;
    m_size = 0;

    if (!(sound_enabled & SFX_INITIALIZED))
        return;

    jFILE fp(filename, "rb");
    if (fp.open_failure())
        return;

    m_size = fp.file_size();
    m_data = (char *)malloc(m_size);
    if (m_data && fp.read(m_data, m_size) != (int)m_size)
    {
        free(m_data);
        m_data = NULL;
    }
}

//
// sound_effect destructor
//
// Release the audio data.
//
sound_effect::~sound_effect()
{
    if (!m_data)
        return;

    // Sound effect deletion only happens on level load, so there
    // is no problem in stopping everything, as upstream's does.
    if (sound_enabled & SFX_INITIALIZED)
        FX_StopAllSounds();
    free(m_data);
}

//
// sound_effect::play
//
// Add a new sample for playing.
// panpot defines the pan position for the sound effect.
//   0   - Completely to the right.
//   128 - Centered.
//   255 - Completely to the left.
//
void sound_effect::play(int volume, int pitch, int panpot)
{
    (void)pitch;   // unused, as upstream's

    if (!m_data || !(sound_enabled & SFX_INITIALIZED))
        return;

    // As SDL_mixer's: the volume out of 128, then each side's share
    // out of 255
    int vol = volume < 0 ? 0 : volume > 127 ? 254 : volume * 2;
    if (panpot < 0)
        panpot = 0;
    if (panpot > 255)
        panpot = 255;
    FX_PlayWAV(m_data, m_size, 0, vol, vol * panpot / 255,
               vol * (255 - panpot) / 255, 1, 0);
}


// Play music

song::song(char const * filename)
{
    data = NULL;
    data_size = 0;
    Name = strdup(filename);

    char realname[255];
    snprintf(realname, sizeof(realname), "%s%s", get_filename_prefix(),
             filename);

    data = load_hmi(realname, data_size);

    if (!data)
    {
        printf("Sound: ERROR - could not load %s\n", realname);
        return;
    }
}

song::~song()
{
    if(playing())
        stop();
    if (current_song == this)
        current_song = NULL;
    free(data);
    free(Name);
}

void song::play( unsigned char volume )
{
    if (!data || !(sound_enabled & MUSIC_INITIALIZED))
        return;

    current_song = this;
    MUSIC_SetVolume(volume * 2);
    MUSIC_PlaySong(data, data_size, MUSIC_PlayOnce);
}

void song::stop( long fadeout_time )
{
    (void)fadeout_time;

    if (current_song != this || !(sound_enabled & MUSIC_INITIALIZED))
        return;
    MUSIC_StopSong();
    current_song = NULL;
}

int song::playing()
{
    return current_song == this && (sound_enabled & MUSIC_INITIALIZED) &&
           MUSIC_SongPlaying();
}

void song::set_volume( int volume )
{
    if (sound_enabled & MUSIC_INITIALIZED)
        MUSIC_SetVolume(volume * 2);
}
