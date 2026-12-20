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

static void I_ALSA_PrecacheSounds(sfxinfo_t *sounds, int num_sounds)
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

static int I_ALSA_StartSound(sfxinfo_t *sfxinfo, int channel, int vol, int sep)
{

    if (!sound_initialized || channel < 0 || channel >= NUM_CHANNELS)
    {
        return -1;
    }

    if (sfxinfo->driver_data == NULL && !CacheSFX(sfxinfo))
    {
        return -1;
    }

    SM_MixPlay(channel, sfxinfo->driver_data, 1 << 16,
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

// Whether most of the sounds (the lumps DS*, with DMX's header) are over
// 11025 Hz, Doom's own rate: Freedoom's are 22050

static boolean MostlyHighRate(void)
{
    int high = 0, total = 0;
    unsigned int i;

    for (i = 0; i < numlumps; ++i)
    {
        byte header[8];

        if (strncasecmp(lumpinfo[i].name, "ds", 2) != 0
         || lumpinfo[i].size <= sizeof(header)
         || W_Read(lumpinfo[i].wad_file, lumpinfo[i].position,
                   header, sizeof(header)) != sizeof(header)
         || header[0] != 0x03 || header[1] != 0x00)
        {
            continue;
        }

        ++total;
        high += ((header[3] << 8) | header[2]) > 11025;
    }

    return high * 2 > total;
}

static boolean I_ALSA_InitSound(boolean _use_sfx_prefix)
{
    use_sfx_prefix = _use_sfx_prefix;

    if (SM_MixOpen(MostlyHighRate() ? 22050 : 11025, NUM_CHANNELS) != 0)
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
