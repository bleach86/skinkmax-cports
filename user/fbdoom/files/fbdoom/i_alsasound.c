//
// Sound effects through ALSA, in place of SDL_mixer: Doom's sound lumps,
// mixed in software and written to the default PCM device, as DOS Doom
// mixed them for a Sound Blaster's DAC.
//
// The lumps are read as Chocolate Doom's SDL module reads them (the DMX
// header, and DMX's skipping of the first and last 16 samples), and played
// at their own rate, stepped through with linear interpolation, at
// MIX_RATE. Volume and separation are applied as that module applies them
// through SDL_mixer's panning. libskinkmax's sound thread has a period
// mixed at a time; the game's calls change the channels under its lock.
//

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libskinkmax.h>

#include "deh_str.h"
#include "i_sound.h"
#include "m_misc.h"
#include "w_wad.h"
#include "z_zone.h"
#include "doomtype.h"

#define NUM_CHANNELS 16
#define MIX_RATE 48000
#define PERIOD_FRAMES 512

// A sound, decoded once: signed 16-bit mono at its own rate
typedef struct
{
    int16_t *samples;
    uint32_t length;
    uint32_t step;          // 16.16: its rate over MIX_RATE
} alsa_sound_t;

typedef struct
{
    sfxinfo_t *sfxinfo;     // NULL: not playing
    alsa_sound_t *snd;
    uint64_t pos;           // 16.16, in the sound's samples
    int left, right;        // 0-255
} alsa_channel_t;

static alsa_channel_t channels[NUM_CHANNELS];
static boolean use_sfx_prefix;
static boolean sound_initialized = false;

static boolean CacheSFX(sfxinfo_t *sfxinfo)
{
    int lumpnum;
    unsigned int lumplen;
    int samplerate;
    unsigned int length;
    byte *data;
    alsa_sound_t *snd;
    unsigned int i;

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

    data += 16;
    length -= 32;

    snd = malloc(sizeof(*snd));
    snd->samples = malloc(length * sizeof(int16_t));
    snd->length = length;
    snd->step = ((uint64_t) samplerate << 16) / MIX_RATE;

    for (i = 0; i < length; ++i)
    {
        snd->samples[i] = (int16_t) ((data[8 + i] - 128) << 8);
    }

    W_ReleaseLumpNum(lumpnum);

    sfxinfo->driver_data = snd;

    return true;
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

static int I_ALSA_GetSfxLumpNum(sfxinfo_t *sfx)
{
    char namebuf[9];

    GetSfxLumpName(sfx, namebuf, sizeof(namebuf));

    return W_GetNumForName(namebuf);
}

// The sounds are decoded as they're first played

static void I_ALSA_PrecacheSounds(sfxinfo_t *sounds, int num_sounds)
{
}

static void I_ALSA_UpdateSoundParams(int handle, int vol, int sep)
{
    int left, right;

    if (!sound_initialized || handle < 0 || handle >= NUM_CHANNELS)
    {
        return;
    }

    left = ((254 - sep) * vol) / 127;
    right = ((sep) * vol) / 127;

    if (left < 0) left = 0;
    else if ( left > 255) left = 255;
    if (right < 0) right = 0;
    else if (right > 255) right = 255;

    SM_AudioLock();
    channels[handle].left = left;
    channels[handle].right = right;
    SM_AudioUnlock();
}

static int I_ALSA_StartSound(sfxinfo_t *sfxinfo, int channel, int vol, int sep)
{
    alsa_sound_t *snd;

    if (!sound_initialized || channel < 0 || channel >= NUM_CHANNELS)
    {
        return -1;
    }

    if (sfxinfo->driver_data == NULL && !CacheSFX(sfxinfo))
    {
        return -1;
    }

    snd = sfxinfo->driver_data;

    SM_AudioLock();
    channels[channel].sfxinfo = sfxinfo;
    channels[channel].snd = snd;
    channels[channel].pos = 0;
    SM_AudioUnlock();

    I_ALSA_UpdateSoundParams(channel, vol, sep);

    return channel;
}

static void I_ALSA_StopSound(int handle)
{
    if (!sound_initialized || handle < 0 || handle >= NUM_CHANNELS)
    {
        return;
    }

    SM_AudioLock();
    channels[handle].sfxinfo = NULL;
    SM_AudioUnlock();
}

static boolean I_ALSA_SoundIsPlaying(int handle)
{
    boolean playing;

    if (!sound_initialized || handle < 0 || handle >= NUM_CHANNELS)
    {
        return false;
    }

    SM_AudioLock();
    playing = channels[handle].sfxinfo != NULL;
    SM_AudioUnlock();

    return playing;
}

// The mixing thread does the work; a channel that runs out stops itself

static void I_ALSA_UpdateSound(void)
{
}

// Mix n frames, up to a period, of every playing channel into out,
// interleaved stereo

static void MixPeriod(int16_t *out, int n)
{
    static int32_t acc[PERIOD_FRAMES * 2];
    int c, i;

    memset(acc, 0, n * 2 * sizeof(acc[0]));

    for (c = 0; c < NUM_CHANNELS; ++c)
    {
        alsa_channel_t *ch = &channels[c];
        alsa_sound_t *snd = ch->snd;

        if (ch->sfxinfo == NULL)
        {
            continue;
        }

        for (i = 0; i < n; ++i)
        {
            uint32_t at = ch->pos >> 16;
            int32_t frac = ch->pos & 0xffff;
            int32_t a, b, s;

            if (at >= snd->length)
            {
                ch->sfxinfo = NULL;
                break;
            }

            a = snd->samples[at];
            b = at + 1 < snd->length ? snd->samples[at + 1] : a;
            // In 64 bits: (b - a) * frac passes 2^31 when neighbouring
            // samples are over half the range apart (the imp's claw)
            s = a + (int32_t) (((int64_t) (b - a) * frac) >> 16);

            acc[i * 2] += (s * ch->left) >> 8;
            acc[i * 2 + 1] += (s * ch->right) >> 8;

            ch->pos += snd->step;
        }
    }

    for (i = 0; i < n * 2; ++i)
    {
        int32_t s = acc[i];

        if (s > INT16_MAX) s = INT16_MAX;
        else if (s < INT16_MIN) s = INT16_MIN;

        out[i] = (int16_t) s;
    }
}

// libskinkmax's thread, under its lock: frames of interleaved stereo, a
// period at a time

static void Fill(void *user, int16_t *out, int frames)
{
    for (; frames > 0; frames -= PERIOD_FRAMES, out += PERIOD_FRAMES * 2)
    {
        MixPeriod(out, frames < PERIOD_FRAMES ? frames : PERIOD_FRAMES);
    }
}

static void I_ALSA_ShutdownSound(void)
{
    if (!sound_initialized)
    {
        return;
    }

    SM_AudioClose();

    sound_initialized = false;
}

static boolean I_ALSA_InitSound(boolean _use_sfx_prefix)
{
    use_sfx_prefix = _use_sfx_prefix;

    memset(channels, 0, sizeof(channels));

    // Stereo 16-bit at MIX_RATE, four periods buffered

    if (SM_AudioOpen(MIX_RATE, 2, PERIOD_FRAMES, 4, Fill, NULL) != 0)
    {
        return false;
    }

    sound_initialized = true;

    return true;
}

static snddevice_t sound_alsa_devices[] =
{
    SNDDEVICE_SB,
    SNDDEVICE_PAS,
    SNDDEVICE_GUS,
    SNDDEVICE_WAVEBLASTER,
    SNDDEVICE_SOUNDCANVAS,
    SNDDEVICE_AWE32,
};

sound_module_t sound_alsa_module =
{
    sound_alsa_devices,
    arrlen(sound_alsa_devices),
    I_ALSA_InitSound,
    I_ALSA_ShutdownSound,
    I_ALSA_GetSfxLumpNum,
    I_ALSA_UpdateSound,
    I_ALSA_UpdateSoundParams,
    I_ALSA_StartSound,
    I_ALSA_StopSound,
    I_ALSA_SoundIsPlaying,
    I_ALSA_PrecacheSounds,
};
