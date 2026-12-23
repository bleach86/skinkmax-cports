//
// Sound effects on Skink Max's GUS (/dev/gus), in place of SDL_mixer: each
// sound's samples in the card's memory, and a voice of the card's playing
// it, as DOS Heretic could play them on a Gravis Ultrasound. The card
// mixes them; the CPU doesn't. Through libgus, MikMod's DOS GUS library,
// as The Ur-Quan Masters plays its sound effects on Skink Max.
//
// The lumps are read as Chocolate Doom's SDL module reads them (the DMX
// header, and DMX's skipping of the first and last 16 samples) and go into
// the card's memory as they're first played, 8-bit, at their own rate. The
// shareware's sounds alone nearly fill its 1 MB, so when one doesn't fit,
// the sounds played longest ago, and not playing, make room.
//
// Volume and separation as the SDL module applies them, on the card's
// linear volume and its 16 pan positions, sent only when they change.
// Pitch (Heretic's and Hexen's random shifts, with snd_pitchshift) as that
// module's PitchShift has it: a sound of length L at pitch p plays over
// (2 - p / NORM_PITCH) * L, so at that much lower a rate.
//
// The music can share the card (i_gusmusic.c), as the music played beside
// the sound effects on an UltraSound in DOS: I_GUS_ShareCard gives it the
// voices past the effects', and the card's memory is shared out by
// libgus's allocator.
//
// Without the card (no /dev/gus, or in use), the ALSA module plays them.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "deh_str.h"
#include "i_gussound.h"
#include "i_sound.h"
#include "m_misc.h"
#include "w_wad.h"
#include "z_zone.h"
#include "doomtype.h"

#include <dosgus.h>

// Heretic's and Hexen's channels (snd_Channels); 16 voices play at
// 41.16 kHz
#define NUM_VOICES 16

// The card's most, the music's with the effects'
#define MAX_CARD_VOICES 32

// The library's command queue, and timer 1's rate: commands go to the
// card at its ticks
#define QUEUE_SIZE 4096
#define TICKS_PER_SECOND 140

// Silence after each sound, in samples, as The Ur-Quan Masters has it: a
// voice that reaches its end stops there still sounding its last sample
// until its volume comes down
#define END_SILENCE 32

typedef struct
{
    unsigned int program;   // its instrument in the card, 0: not loaded
    unsigned int rate;
    unsigned int size;      // bytes, with END_SILENCE
    unsigned int last_used;
} gus_sound_t;

typedef struct
{
    sfxinfo_t *sfxinfo;     // NULL: not playing
    unsigned int started;   // gus.t1_ticks when told
    unsigned short volume, pan;     // as the card was last told
} gus_voice_t;

static gus_voice_t voices[NUM_VOICES];
static sfxinfo_t *loaded_sfx[1024];
static int num_loaded;
static unsigned int next_program = 1;
static unsigned int use_counter;
static boolean use_sfx_prefix;
static boolean sound_initialized = false;

// Called as the card closes, when the music shares it
static void (*music_closing)(void);

// Told to play: the card hears of it at timer 1's next tick or two.
// With the library's lock held.

static boolean VoicePlaying(int voice)
{
    if (voices[voice].sfxinfo == NULL)
    {
        return false;
    }

    if ((gus.t1_ticks - voices[voice].started) < 3
     || gus_get_voice_status(voice))
    {
        return true;
    }

    voices[voice].sfxinfo = NULL;

    return false;
}

static boolean SoundPlaying(sfxinfo_t *sfxinfo)
{
    int i;

    for (i = 0; i < NUM_VOICES; ++i)
    {
        if (voices[i].sfxinfo == sfxinfo && VoicePlaying(i))
        {
            return true;
        }
    }

    return false;
}

static void FreeProgram(gus_sound_t *snd)
{
    gus_instrument_t instrument;

    memset(&instrument, 0, sizeof(instrument));
    instrument.mode = GUS_INSTR_SIMPLE;
    instrument.number.instrument = snd->program;
    gus_memory_free(&instrument);
    snd->program = 0;
}

// Into the card's memory, freeing the sounds played longest ago, and not
// playing, until it fits. With the library's lock held.

static boolean LoadProgram(sfxinfo_t *sfxinfo, byte *samples)
{
    gus_sound_t *snd = sfxinfo->driver_data;
    gus_instrument_t instrument;
    gus_layer_t layer;
    gus_wave_t wave;

    memset(&wave, 0, sizeof(wave));
    memset(&layer, 0, sizeof(layer));
    memset(&instrument, 0, sizeof(instrument));
    wave.format = GUS_WAVE_INVERT;
    wave.begin.ptr = samples;
    wave.size = snd->size;
    wave.loop_start = 0;
    wave.loop_end = wave.size << 4;
    layer.wave = &wave;
    instrument.mode = layer.mode = wave.mode = GUS_INSTR_SIMPLE;
    instrument.number.instrument = next_program;
    instrument.info.layer = &layer;

    while (gus_memory_alloc(&instrument) != 0)
    {
        sfxinfo_t *oldest = NULL;
        int i, oldest_i = -1;

        for (i = 0; i < num_loaded; ++i)
        {
            gus_sound_t *other = loaded_sfx[i]->driver_data;

            if ((oldest == NULL
              || other->last_used
               < ((gus_sound_t *) oldest->driver_data)->last_used)
             && !SoundPlaying(loaded_sfx[i]))
            {
                oldest = loaded_sfx[i];
                oldest_i = i;
            }
        }

        if (oldest == NULL)
        {
            return false;
        }

        FreeProgram(oldest->driver_data);
        loaded_sfx[oldest_i] = loaded_sfx[--num_loaded];
    }

    snd->program = next_program++;
    loaded_sfx[num_loaded++] = sfxinfo;

    return true;
}

// The lump's samples, with END_SILENCE after them. With the library's
// lock held.

static boolean CacheSFX(sfxinfo_t *sfxinfo)
{
    gus_sound_t *snd = sfxinfo->driver_data;
    int lumpnum;
    unsigned int lumplen;
    int samplerate;
    unsigned int length;
    byte *data, *samples;
    boolean loaded;

    if (snd != NULL && snd->program != 0)
    {
        return true;
    }

    if (num_loaded >= arrlen(loaded_sfx))
    {
        return false;
    }

    lumpnum = sfxinfo->lumpnum;
    data = W_CacheLumpNum(lumpnum, PU_STATIC);
    lumplen = W_LumpLength(lumpnum);

    // Check the header, and ensure this is a valid sound

    if (lumplen < 8
     || data[0] != 0x03 || data[1] != 0x00)
    {
        W_ReleaseLumpNum(lumpnum);
        return false;
    }

    // 16 bit sample rate field, 32 bit length field

    samplerate = (data[3] << 8) | data[2];
    length = (data[7] << 24) | (data[6] << 16) | (data[5] << 8) | data[4];

    // As Chocolate Doom: a length past the lump's end is invalid, and DMX
    // discards sounds of 48 samples or fewer

    if (length > lumplen - 8 || length <= 48 || samplerate == 0)
    {
        W_ReleaseLumpNum(lumpnum);
        return false;
    }

    // DMX skips the first 16 and last 16 samples

    length -= 32;

    if (snd == NULL)
    {
        snd = calloc(1, sizeof(*snd));
        sfxinfo->driver_data = snd;
    }

    snd->rate = samplerate;
    snd->size = length + END_SILENCE;

    samples = malloc(snd->size);
    memcpy(samples, data + 8 + 16, length);
    memset(samples + length, 0x80, END_SILENCE);

    W_ReleaseLumpNum(lumpnum);

    loaded = LoadProgram(sfxinfo, samples);
    free(samples);

    return loaded;
}

static void GetSfxLumpName(sfxinfo_t *sfx, char *buf, size_t buf_len)
{
    // Linked sfx lumps? Get the lump number for the sound linked to.

    if (sfx->link != NULL)
    {
        sfx = sfx->link;
    }

    // Doom adds a DS* prefix to sound lumps; Heretic and Hexen don't
    // do this.

    if (use_sfx_prefix)
    {
        M_snprintf(buf, buf_len, "ds%s", DEH_String(sfx->name));
    }
    else
    {
        M_StringCopy(buf, DEH_String(sfx->name), buf_len);
    }
}

static int I_GUS_GetSfxLumpNum(sfxinfo_t *sfx)
{
    char namebuf[9];

    GetSfxLumpName(sfx, namebuf, sizeof(namebuf));

    return W_GetNumForName(namebuf);
}

// The sounds go into the card as they're first played

static void I_GUS_CacheSounds(sfxinfo_t *sounds, int num_sounds)
{
}

static unsigned short Volume(int vol)
{
    if (vol < 0) vol = 0;
    else if (vol > 127) vol = 127;

    return (unsigned short) (vol * 0x3fff / 127);
}

// sep 0-254, left to right, onto the card's pan positions 0-15

static unsigned short Pan(int sep)
{
    if (sep < 0) sep = 0;
    else if (sep > 254) sep = 254;

    return (unsigned short) ((sep * 15 / 254) << 10);
}

static void I_GUS_UpdateSoundParams(int handle, int vol, int sep)
{
    if (!sound_initialized || handle < 0 || handle >= NUM_VOICES)
    {
        return;
    }

    __gus_lock();

    // Only what's changed: the game tells each playing sound's every tic

    if (VoicePlaying(handle))
    {
        unsigned short volume = Volume(vol), pan = Pan(sep);

        if (volume != voices[handle].volume)
        {
            gus_do_voice_volume(handle, volume);
            voices[handle].volume = volume;
        }

        if (pan != voices[handle].pan)
        {
            gus_do_voice_pan(handle, pan);
            voices[handle].pan = pan;
        }

        gus_do_flush();
    }

    __gus_unlock();
}

static int I_GUS_StartSound(sfxinfo_t *sfxinfo, int channel, int vol, int sep,
                            int pitch)
{
    gus_sound_t *snd;
    unsigned int rate;

    if (!sound_initialized || channel < 0 || channel >= NUM_VOICES)
    {
        return -1;
    }

    __gus_lock();

    // A sound on this voice now stops, as the SDL module's
    // Mix_PlayChannel stops it

    voices[channel].sfxinfo = NULL;

    if (!CacheSFX(sfxinfo))
    {
        __gus_unlock();
        return -1;
    }

    snd = sfxinfo->driver_data;
    snd->last_used = ++use_counter;
    rate = snd->rate;

    if (snd_pitchshift && pitch != NORM_PITCH && pitch > 0
     && pitch < 2 * NORM_PITCH)
    {
        rate = rate * NORM_PITCH / (2 * NORM_PITCH - pitch);
    }

    voices[channel].volume = Volume(vol);
    voices[channel].pan = Pan(sep);
    gus_do_voice_start(channel, snd->program, rate,
                       voices[channel].volume, voices[channel].pan);
    gus_do_flush();

    voices[channel].sfxinfo = sfxinfo;
    voices[channel].started = gus.t1_ticks;

    __gus_unlock();

    return channel;
}

static void I_GUS_StopSound(int handle)
{
    if (!sound_initialized || handle < 0 || handle >= NUM_VOICES)
    {
        return;
    }

    __gus_lock();

    if (voices[handle].sfxinfo != NULL)
    {
        gus_do_voice_stop(handle, 0);
        gus_do_flush();
        voices[handle].sfxinfo = NULL;
    }

    __gus_unlock();
}

static boolean I_GUS_SoundIsPlaying(int handle)
{
    boolean playing;

    if (!sound_initialized || handle < 0 || handle >= NUM_VOICES)
    {
        return false;
    }

    __gus_lock();
    playing = VoicePlaying(handle);
    __gus_unlock();

    return playing;
}

// The card and timer 1's IRQ do the work

static void I_GUS_UpdateSound(void)
{
}

// The card reset to this many voices, the effects' first, which stops
// every voice

static void SetCardVoices(int num_voices)
{
    int i;

    __gus_lock();

    for (i = 0; i < NUM_VOICES; ++i)
    {
        voices[i].sfxinfo = NULL;
    }

    gus_reset(num_voices, 0);

    __gus_unlock();
}

int I_GUS_ShareCard(int most, int *first, void (*closing)(void))
{
    int num_voices;

    if (!sound_initialized || music_closing != NULL)
    {
        return 0;
    }

    num_voices = MAX_CARD_VOICES - NUM_VOICES;

    if (most < num_voices)
    {
        num_voices = most;
    }

    if (num_voices < 1)
    {
        return 0;
    }

    SetCardVoices(NUM_VOICES + num_voices);
    music_closing = closing;
    *first = NUM_VOICES;

    return num_voices;
}

void I_GUS_UnshareCard(void)
{
    if (music_closing == NULL)
    {
        return;
    }

    music_closing = NULL;
    SetCardVoices(NUM_VOICES);
}

void I_GUS_FreeSounds(void)
{
    int i;

    if (!sound_initialized)
    {
        return;
    }

    __gus_lock();

    for (i = 0; i < num_loaded; )
    {
        if (SoundPlaying(loaded_sfx[i]))
        {
            ++i;
        }
        else
        {
            FreeProgram(loaded_sfx[i]->driver_data);
            loaded_sfx[i] = loaded_sfx[--num_loaded];
        }
    }

    __gus_unlock();
}

static void I_GUS_ShutdownSound(void)
{
    void (*closing)(void);

    if (!sound_initialized)
    {
        return;
    }

    // The music off the card first, if it shares it

    closing = music_closing;
    music_closing = NULL;

    if (closing != NULL)
    {
        closing();
    }

    gus_close(0);
    sound_initialized = false;
}

static boolean I_GUS_InitSound(GameMission_t mission)
{
    use_sfx_prefix = (mission == doom || mission == strife);

    memset(voices, 0, sizeof(voices));

    if (gus_open(0, QUEUE_SIZE, 0) < 0)
    {
        return false;
    }

    __gus_lock();
    gus_reset(NUM_VOICES, 0);
    gus_do_tempo(TICKS_PER_SECOND);
    __gus_unlock();

    printf("I_GUS_InitSound: %d voices at %u Hz, %u KB\n",
           gus.voices, gus.freq, gus.ram);

    sound_initialized = true;

    return true;
}

static const snddevice_t sound_gus_devices[] =
{
    SNDDEVICE_SB,
    SNDDEVICE_PAS,
    SNDDEVICE_GUS,
    SNDDEVICE_WAVEBLASTER,
    SNDDEVICE_SOUNDCANVAS,
    SNDDEVICE_AWE32,
};

const sound_module_t sound_gus_module =
{
    sound_gus_devices,
    arrlen(sound_gus_devices),
    I_GUS_InitSound,
    I_GUS_ShutdownSound,
    I_GUS_GetSfxLumpNum,
    I_GUS_UpdateSound,
    I_GUS_UpdateSoundParams,
    I_GUS_StartSound,
    I_GUS_StopSound,
    I_GUS_SoundIsPlaying,
    I_GUS_CacheSounds,
};
