//
// Sound effects through libskinkmax's mixer, in place of SDL_mixer: Doom's
// sound lumps, mixed at their own rate and played so by the sound card, as
// DMX had a Sound Blaster play them.
//
// The lumps are read as Chocolate Doom's SDL module reads them: the DMX
// header, and DMX's skipping of the first and last 16 samples. Volume and
// separation are applied as that module applies them through SDL_mixer's
// panning.
//
// Pitch (Heretic's and Hexen's random shifts, with snd_pitchshift) as that
// module's PitchShift has it: a sound of length L at pitch p plays over
// (2 - p / NORM_PITCH) * L.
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
#define MIX_RATE 11025         // all of these games' sounds'

static boolean use_sfx_prefix;
static boolean sound_initialized = false;

static boolean CacheSFX(sfxinfo_t *sfxinfo)
{
    int lumpnum;
    unsigned int lumplen;
    int samplerate;
    unsigned int length;
    byte *data;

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

    sfxinfo->driver_data = SM_SoundNew(data + 8 + 16, length - 32, 8,
                                       samplerate);

    W_ReleaseLumpNum(lumpnum);

    return sfxinfo->driver_data != NULL;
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

static void I_ALSA_CacheSounds(sfxinfo_t *sounds, int num_sounds)
{
}

// The volume and separation as libskinkmax's left and right

static int Left(int vol, int sep)
{
    return ((254 - sep) * vol) / 127;
}

static int Right(int vol, int sep)
{
    return (sep * vol) / 127;
}

static void I_ALSA_UpdateSoundParams(int handle, int vol, int sep)
{
    SM_MixVolume(handle, Left(vol, sep), Right(vol, sep));
}

static int I_ALSA_StartSound(sfxinfo_t *sfxinfo, int channel, int vol, int sep,
                             int pitch)
{
    uint32_t step = 1 << 16;

    if (!sound_initialized || channel < 0 || channel >= NUM_CHANNELS)
    {
        return -1;
    }

    if (sfxinfo->driver_data == NULL && !CacheSFX(sfxinfo))
    {
        return -1;
    }

    if (snd_pitchshift && pitch != NORM_PITCH && pitch > 0
     && pitch < 2 * NORM_PITCH)
    {
        step = (uint32_t) (((uint64_t) step * NORM_PITCH) / (2 * NORM_PITCH - pitch));
    }

    SM_MixPlay(channel, sfxinfo->driver_data, step,
               Left(vol, sep), Right(vol, sep));

    return channel;
}

static void I_ALSA_StopSound(int handle)
{
    SM_MixStop(handle);
}

static boolean I_ALSA_SoundIsPlaying(int handle)
{
    return SM_MixPlaying(handle);
}

// libskinkmax's thread does the work; a sound that runs out stops itself

static void I_ALSA_UpdateSound(void)
{
}

static void I_ALSA_ShutdownSound(void)
{
    if (!sound_initialized)
    {
        return;
    }

    SM_MixClose();

    sound_initialized = false;
}

static boolean I_ALSA_InitSound(GameMission_t mission)
{
    use_sfx_prefix = (mission == doom || mission == strife);

    if (SM_MixOpen(MIX_RATE, NUM_CHANNELS) != 0)
    {
        return false;
    }

    sound_initialized = true;

    return true;
}

static const snddevice_t sound_alsa_devices[] =
{
    SNDDEVICE_SB,
    SNDDEVICE_PAS,
    SNDDEVICE_GUS,
    SNDDEVICE_WAVEBLASTER,
    SNDDEVICE_SOUNDCANVAS,
    SNDDEVICE_AWE32,
};

const sound_module_t sound_alsa_module =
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
    I_ALSA_CacheSounds,
};
