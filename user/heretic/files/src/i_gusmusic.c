//
// Music on Skink Max's Gravis Ultrasound, as DMX played it on an
// UltraSound: the songs made MIDI files (mus2mid.c), read by midifile.c
// and played on libgusmidi's synth, with the patch map the IWAD carries
// for the card, its DMXGUS or DMXGUSC lump. With the sound effects on the
// card (i_gussound.c) the music has the 16 voices past theirs, the card's
// 32 then mixed at 19.3 kHz, and shares its memory; without them it has
// the card, 16 voices of it.
//
// A song's instruments go into the card's memory before it plays, the
// sound effects that aren't playing making room for them, as DMX had its
// patches in the card before the digital audio had the rest. Its events
// are played by a thread of the module's own, at their times.
//
// snd_musicdevice 5 in the config file, the GUS as DMX's setup numbered
// the cards, picks it, and is the default, and so does -gus; 3 (the Sound
// Blaster) or 2 (the AdLib) play the OPL3 (i_oplmusic.c), and so does
// -opl3, and the GUS when it can't be had.
//

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <gusvoice.h>
#include <libgusmidi.h>

#include "doomtype.h"
#include "i_gussound.h"
#include "i_sound.h"
#include "m_misc.h"
#include "memio.h"
#include "midifile.h"
#include "mus2mid.h"
#include "w_wad.h"
#include "z_zone.h"

#define MAXMIDLENGTH (96 * 1024)

// The card's voices the music has
#define MUSIC_VOICES 16

// GM's drums' channel
#define DRUM_CHANNEL 9

// When every track has ended, the song starts again this long after, as
// the OPL3's module waits: an empty song can't keep the thread busy
#define RESTART_DELAY 5000

typedef struct
{
    midi_track_iter_t *iter;
    uint64_t tick;          // the next event's, in the song's ticks
    boolean ended;
} gus_track_t;

static boolean music_initialized = false;
static boolean shared;      // the card shared with the sound effects

// The playing song, the thread's, with player_lock held

static pthread_t player;
static pthread_mutex_t player_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t player_wake;
static boolean player_quit;

static midi_file_t *song;
static gus_track_t *tracks;
static unsigned int num_tracks;
static unsigned int running_tracks;
static boolean song_looping;
static boolean song_paused;
static unsigned int ticks_per_beat;
static unsigned int us_per_beat;
static double song_tick;    // where the song is, in its ticks
static uint64_t last_time;  // when it was there, in microseconds
static uint64_t restart_time;

static int music_level = 16383;  // GM's master volume

static uint64_t Now(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (uint64_t) ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

static void ProcessEvent(midi_event_t *event)
{
    unsigned int chn = event->data.channel.channel;
    unsigned int p1 = event->data.channel.param1;
    unsigned int p2 = event->data.channel.param2;

    switch (event->event_type)
    {
        case MIDI_EVENT_NOTE_OFF:
            gusmidi_note_off(chn, p1, p2);
            break;

        case MIDI_EVENT_NOTE_ON:
            gusmidi_note_on(chn, p1, p2);
            break;

        case MIDI_EVENT_AFTERTOUCH:
            gusmidi_key_pressure(chn, p1, p2);
            break;

        case MIDI_EVENT_CONTROLLER:
            gusmidi_control(chn, p1, p2);
            break;

        case MIDI_EVENT_PROGRAM_CHANGE:
            gusmidi_program(chn, p1);
            break;

        case MIDI_EVENT_PITCH_BEND:
            gusmidi_pitch_bend(chn, (p1 & 0x7f) | ((p2 & 0x7f) << 7));
            break;

        case MIDI_EVENT_SYSEX:
        case MIDI_EVENT_SYSEX_SPLIT:
            gusmidi_sysex(event->data.sysex.data, event->data.sysex.length);
            break;

        case MIDI_EVENT_META:
            if (event->data.meta.type == MIDI_META_SET_TEMPO
             && event->data.meta.length == 3)
            {
                byte *data = event->data.meta.data;

                us_per_beat = (data[0] << 16) | (data[1] << 8) | data[2];
            }
            break;

        default:
            break;
    }
}

// The track whose event is next, NULL if they've all ended

static gus_track_t *NextTrack(void)
{
    gus_track_t *next = NULL;
    unsigned int i;

    for (i = 0; i < num_tracks; ++i)
    {
        if (!tracks[i].ended && (next == NULL || tracks[i].tick < next->tick))
        {
            next = &tracks[i];
        }
    }

    return next;
}

// The song played on by this many microseconds, each event at its time,
// the tempo as it changes

static void PlayEvents(double us)
{
    gus_track_t *track;
    midi_event_t *event;
    double until;

    while ((track = NextTrack()) != NULL)
    {
        until = ((double) track->tick - song_tick) * us_per_beat
              / ticks_per_beat;

        if (until > us)
        {
            song_tick += us * ticks_per_beat / us_per_beat;
            return;
        }

        us -= until;
        song_tick = track->tick;

        if (!MIDI_GetNextEvent(track->iter, &event)
         || (event->event_type == MIDI_EVENT_META
          && event->data.meta.type == MIDI_META_END_OF_TRACK))
        {
            track->ended = true;

            if (--running_tracks == 0)
            {
                restart_time = Now() + RESTART_DELAY;
            }

            continue;
        }

        ProcessEvent(event);
        track->tick += MIDI_GetDeltaTime(track->iter);
    }
}

// Microseconds until the next event

static uint64_t TimeToNextEvent(void)
{
    gus_track_t *track = NextTrack();
    double until;

    if (track == NULL)
    {
        return 0;
    }

    until = ((double) track->tick - song_tick) * us_per_beat / ticks_per_beat;

    return until > 0 ? (uint64_t) until : 0;
}

// Every channel as at the start, and the tracks at theirs

static void StartTracks(void)
{
    unsigned int i;

    for (i = 0; i < num_tracks; ++i)
    {
        MIDI_RestartIterator(tracks[i].iter);
        tracks[i].tick = MIDI_GetDeltaTime(tracks[i].iter);
        tracks[i].ended = false;
    }

    running_tracks = num_tracks;
    song_tick = 0;
    us_per_beat = 500 * 1000;

    gusmidi_reset();
    gusmidi_master_volume(music_level);
}

static void WaitUntil(uint64_t when)
{
    struct timespec ts;

    ts.tv_sec = when / 1000000;
    ts.tv_nsec = (when % 1000000) * 1000;
    pthread_cond_timedwait(&player_wake, &player_lock, &ts);
}

static void *PlayerThread(void *arg)
{
    uint64_t now;

    pthread_mutex_lock(&player_lock);

    while (!player_quit)
    {
        if (num_tracks == 0 || song_paused
         || (running_tracks == 0 && !song_looping))
        {
            pthread_cond_wait(&player_wake, &player_lock);
            continue;
        }

        now = Now();

        if (running_tracks == 0)
        {
            if (now < restart_time)
            {
                WaitUntil(restart_time);
                continue;
            }

            StartTracks();
            last_time = now;
        }

        PlayEvents(now - last_time);
        last_time = now;

        if (running_tracks > 0)
        {
            WaitUntil(now + TimeToNextEvent());
        }
    }

    pthread_mutex_unlock(&player_lock);

    return NULL;
}

// The song's instruments into the card's memory: the programs its
// channels play, the piano those that never change it, and its drums

static void LoadInstruments(midi_file_t *file)
{
    boolean wanted[256];
    boolean changed[MIDI_CHANNELS_PER_TRACK];
    midi_track_iter_t *iter;
    midi_event_t *event;
    unsigned int i, chn;

    memset(wanted, 0, sizeof(wanted));
    memset(changed, 0, sizeof(changed));

    for (i = 0; i < MIDI_NumTracks(file); ++i)
    {
        iter = MIDI_IterateTrack(file, i);

        while (MIDI_GetNextEvent(iter, &event))
        {
            chn = event->data.channel.channel;

            if (event->event_type == MIDI_EVENT_PROGRAM_CHANGE
             && chn != DRUM_CHANNEL)
            {
                wanted[event->data.channel.param1 & 0x7f] = true;
                changed[chn] = true;
            }
            else if (event->event_type == MIDI_EVENT_NOTE_ON
                  && event->data.channel.param2 > 0)
            {
                if (chn == DRUM_CHANNEL)
                {
                    wanted[128 + (event->data.channel.param1 & 0x7f)] = true;
                }
                else if (!changed[chn])
                {
                    wanted[0] = true;
                }
            }
        }

        MIDI_FreeIterator(iter);
    }

    for (i = 0; i < arrlen(wanted); ++i)
    {
        if (wanted[i])
        {
            gusmidi_load(i);
        }
    }
}

// The patch map the game's setup gave DMX for the card, from the IWAD:
// DMXGUS, or DMXGUSC, looked for in that order as gusconf.c looks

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
        printf("I_GUS_InitMusic: the %s patch map\n", name);
    }

    W_ReleaseLumpNum(lumpnum);
}

static void I_GUS_SetMusicVolume(int volume)
{
    if (volume < 0) volume = 0;
    else if (volume > 127) volume = 127;

    pthread_mutex_lock(&player_lock);
    music_level = volume * 16383 / 127;

    if (music_initialized)
    {
        gusmidi_master_volume(music_level);
    }

    pthread_mutex_unlock(&player_lock);
}

// As the OPL3's module pauses, as DMX did: the notes off, the drums left
// to end

static void I_GUS_PauseSong(void)
{
    unsigned int chn;

    if (!music_initialized)
    {
        return;
    }

    pthread_mutex_lock(&player_lock);

    song_paused = true;

    for (chn = 0; chn < MIDI_CHANNELS_PER_TRACK; ++chn)
    {
        gusmidi_control(chn, MIDI_CONTROLLER_ALL_NOTES_OFF, 0);
    }

    pthread_mutex_unlock(&player_lock);
}

static void I_GUS_ResumeSong(void)
{
    if (!music_initialized)
    {
        return;
    }

    pthread_mutex_lock(&player_lock);

    if (song_paused)
    {
        song_paused = false;
        last_time = Now();
        pthread_cond_signal(&player_wake);
    }

    pthread_mutex_unlock(&player_lock);
}

static void I_GUS_StopSong(void)
{
    unsigned int i;

    if (!music_initialized)
    {
        return;
    }

    pthread_mutex_lock(&player_lock);

    for (i = 0; i < MIDI_CHANNELS_PER_TRACK; ++i)
    {
        gusmidi_control(i, MIDI_CONTROLLER_HOLD1_PEDAL, 0);
        gusmidi_control(i, MIDI_CONTROLLER_ALL_NOTES_OFF, 0);
    }

    for (i = 0; i < num_tracks; ++i)
    {
        MIDI_FreeIterator(tracks[i].iter);
    }

    free(tracks);
    tracks = NULL;
    num_tracks = 0;
    running_tracks = 0;
    song = NULL;

    pthread_mutex_unlock(&player_lock);
}

static void I_GUS_PlaySong(void *handle, boolean looping)
{
    midi_file_t *file = handle;
    unsigned int i;

    if (!music_initialized || file == NULL)
    {
        return;
    }

    I_GUS_StopSong();

    if (MIDI_GetFileTimeDivision(file) == 0)
    {
        return;
    }

    gusmidi_release();

    if (shared)
    {
        I_GUS_FreeSounds();
    }

    LoadInstruments(file);

    pthread_mutex_lock(&player_lock);

    num_tracks = MIDI_NumTracks(file);
    tracks = calloc(num_tracks, sizeof(*tracks));

    for (i = 0; i < num_tracks; ++i)
    {
        tracks[i].iter = MIDI_IterateTrack(file, i);
    }

    song = file;
    song_looping = looping;
    ticks_per_beat = MIDI_GetFileTimeDivision(file);
    StartTracks();

    // A new song unpaused, as DMX has it (the OPL3's module)

    song_paused = false;
    last_time = Now();
    pthread_cond_signal(&player_wake);

    pthread_mutex_unlock(&player_lock);
}

static boolean IsMid(byte *mem, int len)
{
    return len > 4 && !memcmp(mem, "MThd", 4);
}

static boolean ConvertMus(byte *musdata, int len, char *filename)
{
    MEMFILE *instream;
    MEMFILE *outstream;
    void *outbuf;
    size_t outbuf_len;
    int result;

    instream = mem_fopen_read(musdata, len);
    outstream = mem_fopen_write();

    result = mus2mid(instream, outstream);

    if (result == 0)
    {
        mem_get_buf(outstream, &outbuf, &outbuf_len);

        M_WriteFile(filename, outbuf, outbuf_len);
    }

    mem_fclose(instream);
    mem_fclose(outstream);

    return result;
}

// As the OPL3's module reads them: a MIDI file, or a MUS one made MIDI

static void *I_GUS_RegisterSong(void *data, int len)
{
    midi_file_t *result;
    char *filename;

    if (!music_initialized)
    {
        return NULL;
    }

    filename = M_TempFile("doom.mid");

    if (IsMid(data, len) && len < MAXMIDLENGTH)
    {
        M_WriteFile(filename, data, len);
    }
    else
    {
        ConvertMus(data, len, filename);
    }

    result = MIDI_LoadFile(filename);

    if (result == NULL)
    {
        fprintf(stderr, "I_GUS_RegisterSong: Failed to load MID.\n");
    }

    M_remove(filename);
    free(filename);

    return result;
}

static void I_GUS_UnRegisterSong(void *handle)
{
    if (!music_initialized || handle == NULL)
    {
        return;
    }

    if (handle == song)
    {
        I_GUS_StopSong();
    }

    MIDI_FreeFile(handle);
}

static boolean I_GUS_MusicIsPlaying(void)
{
    if (!music_initialized)
    {
        return false;
    }

    return num_tracks > 0;
}

// Also called by the sound effects' module as the card closes

static void I_GUS_ShutdownMusic(void)
{
    if (!music_initialized)
    {
        return;
    }

    I_GUS_StopSong();

    pthread_mutex_lock(&player_lock);
    player_quit = true;
    pthread_cond_signal(&player_wake);
    pthread_mutex_unlock(&player_lock);
    pthread_join(player, NULL);
    pthread_cond_destroy(&player_wake);

    gusmidi_close();

    if (shared)
    {
        I_GUS_UnshareCard();
    }
    else
    {
        gus_voice_close();
    }

    music_initialized = false;
}

static boolean I_GUS_InitMusic(void)
{
    pthread_condattr_t attr;
    int first = 0, num_voices;

    num_voices = I_GUS_ShareCard(MUSIC_VOICES, &first, I_GUS_ShutdownMusic);
    shared = num_voices > 0;

    if (!shared)
    {
        num_voices = MUSIC_VOICES;

        if (gus_voice_open(num_voices) != 0)
        {
            return false;
        }

        gus_voice_start();
    }

    if (gusmidi_open(first, num_voices, getuid()) != 0)
    {
        goto fail;
    }

    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&player_wake, &attr);
    pthread_condattr_destroy(&attr);
    player_quit = false;

    if (pthread_create(&player, NULL, PlayerThread, NULL) != 0)
    {
        pthread_cond_destroy(&player_wake);
        gusmidi_close();
        goto fail;
    }

    printf("I_GUS_InitMusic: %d voices from voice %d, %s\n", num_voices,
           first, shared ? "beside the sound effects" : "the card its own");
    LoadPatchMap();
    music_initialized = true;

    return true;

fail:
    if (shared)
    {
        I_GUS_UnshareCard();
    }
    else
    {
        gus_voice_close();
    }

    return false;
}

static const snddevice_t music_gus_devices[] =
{
    SNDDEVICE_GUS,
};

const music_module_t music_gus_module =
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
    NULL,
};
