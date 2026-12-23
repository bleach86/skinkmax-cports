/*
 * sound_skinkmax.cpp
 *
 * xu4 on Skink Max: sound effects and music through jfaudiolib, in place
 * of sound_faun.cpp, as Duke Nukem 3D and Rise of the Triad have them
 * there (skinkmax-cports user/duke3d, user/rott): the effects mixed and
 * played through ALSA at 44.1 kHz, the music on the device of the Sound
 * Options' Music Device: the GUS (/dev/gus), by libgusmidi and the
 * Gravis patches, or the OPL3 (/dev/opl3), by Apogee's AL_MIDI; the OPL3
 * if the GUS can't be had. The module's effects are WAV files and its music
 * Markus Brenner's MIDI files of the Apple II score, as the package
 * builds it. The voices of the U4-Recreated module aren't played.
 *
 * This file is part of XU4.
 *
 * XU4 is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "sound.h"

#include "config.h"
#include "context.h"
#include "debug.h"
#include "error.h"
#include "event.h"
#include "settings.h"
#include "xu4.h"

extern "C" {
#include "fx_man.h"
#include "music.h"
#include "sndcards.h"
}

extern uint32_t getTicks();

#define FX_VOICES   8

struct SoundBuffer {
    char*    data;      // The WAV file.
    uint32_t bytes;
    uint16_t ms;        // Duration; 1 if it failed to load.
    uint16_t resGroup;
};

static SoundBuffer buffers[SOUND_MAX];
static char* musicData[MUSIC_MAX];
static uint32_t musicBytes[MUSIC_MAX];
static int fxStarted;
static int musicStarted;
static int musicDevice;         // The Music Device the music was started on.
static int musicEnabled;
static int currentTrack;
static int soundVolume;         // 0-255
static int musicVolume;         // 0-255
static int limitHandle;         // Playing for limitTime, if not 0.
static uint32_t limitTime;

#define MS_FAILED   1

/*
 * The bytes of a module entry.
 */
static char* loadEntry(const CDIEntry* ent, uint32_t* bytes)
{
    FILE* fp;
    char* data;

    if (! ent)
        return NULL;
    fp = fopen(xu4.config->modulePath(ent), "rb");
    if (! fp)
        return NULL;
    data = (char*) malloc(ent->bytes);
    if (data && (fseek(fp, ent->offset, SEEK_SET) != 0 ||
                 fread(data, 1, ent->bytes, fp) != ent->bytes)) {
        free(data);
        data = NULL;
    }
    fclose(fp);
    *bytes = ent->bytes;
    return data;
}

static uint32_t le32(const uint8_t* p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t) p[3] << 24);
}

/*
 * A WAV file's duration in milliseconds, or 0.
 */
static int wavMs(const char* data, uint32_t bytes)
{
    const uint8_t* p = (const uint8_t*) data;
    const uint8_t* end = p + bytes;
    uint32_t rate = 0, frameBytes = 0;

    if (bytes < 12 || memcmp(p, "RIFF", 4) || memcmp(p + 8, "WAVE", 4))
        return 0;
    for (p += 12; p + 8 <= end; ) {
        uint32_t len = le32(p + 4);
        if (! memcmp(p, "fmt ", 4) && len >= 16) {
            rate = le32(p + 12);
            frameBytes = p[20] | (p[21] << 8);
        } else if (! memcmp(p, "data", 4)) {
            if (! rate || ! frameBytes)
                return 0;
            return (int) ((uint64_t) len * 1000 / ((uint64_t) rate * frameBytes));
        }
        p += 8 + len + (len & 1);
    }
    return 0;
}

static int loadSoundBuffer(int sound)
{
    SoundBuffer* buf = buffers + sound;
    int ms = 0;

    buf->data = loadEntry(xu4.config->soundFile(sound), &buf->bytes);
    if (buf->data)
        ms = wavMs(buf->data, buf->bytes);
    if (ms <= 0) {
        free(buf->data);
        buf->data = NULL;
        ms = MS_FAILED;
    }
    buf->ms = (ms > 0xffff) ? 0xffff : ms;
    buf->resGroup = xu4.resGroup;
    return buf->ms;
}

/*
 * The Music Device setting's choices, by number.
 */
enum { MUSIC_GUS, MUSIC_OPL3 };

const char** soundGetMusicDevices()
{
    static const char* names[] = { "GUS", "OPL3", NULL };
    return names;
}

/*
 * Start the music on a Music Device; on the OPL3 if the GUS fails.
 */
static int musicOpen(int device)
{
    if (device == MUSIC_GUS && MUSIC_Init(ASS_GUS, NULL) == MUSIC_Ok)
        return 1;
    if (MUSIC_Init(ASS_OPL3, NULL) == MUSIC_Ok)
        return 1;
    errorWarning("Unable to start the music: %s",
                 MUSIC_ErrorString(MUSIC_ErrorCode));
    return 0;
}

/*
 * Initialize sound & music service.
 */
int soundInit()
{
    int channels = 2, bits = 16, rate = 44100;
    int status;

    memset(buffers, 0, sizeof(buffers));
    memset(musicData, 0, sizeof(musicData));
    currentTrack = MUSIC_NONE;
    limitHandle = 0;

    status = FX_Init(ASS_ALSA, FX_VOICES, &channels, &bits, &rate, NULL);
    if (status == FX_Ok)
        fxStarted = 1;
    else
        errorWarning("Unable to start the sound: %s",
                     FX_ErrorString(FX_Error));

    musicDevice = xu4.settings->musicDevice;
    musicStarted = musicOpen(musicDevice);

    musicEnabled = 1;
    musicSetVolume(xu4.settings->musicVol);
    soundSetVolume(xu4.settings->soundVol);
    return fxStarted || musicStarted;
}

void soundDelete()
{
    int i;

    if (musicStarted) {
        MUSIC_StopSong();
        MUSIC_Shutdown();
        musicStarted = 0;
    }
    if (fxStarted) {
        FX_StopAllSounds();
        FX_Shutdown();
        fxStarted = 0;
    }
    for (i = 0; i < SOUND_MAX; ++i)
        free(buffers[i].data);
    for (i = 0; i < MUSIC_MAX; ++i)
        free(musicData[i]);
    memset(buffers, 0, sizeof(buffers));
    memset(musicData, 0, sizeof(musicData));
}

void soundSuspend(int halt)
{
    if (musicStarted) {
        if (halt)
            MUSIC_Pause();
        else
            MUSIC_Continue();
    }
    if (fxStarted && halt)
        FX_StopAllSounds();
}

void soundFreeResourceGroup(uint16_t group)
{
    int i;
    for (i = 0; i < SOUND_MAX; ++i) {
        SoundBuffer* buf = buffers + i;
        if (buf->ms > MS_FAILED && buf->resGroup == group) {
            if (fxStarted)
                FX_StopAllSounds();
            free(buf->data);
            memset(buf, 0, sizeof(*buf));
        }
    }
}

void soundPlay(Sound sound, int limitMSec)
{
    SoundBuffer* buf;
    int handle;

    ASSERT(sound < SOUND_MAX, "Invalid soundPlay() id");

    // Do nothing if muted or soundInit failed.
    if (! fxStarted || soundVolume <= 0)
        return;

    buf = buffers + sound;
    if (buf->ms == 0)
        loadSoundBuffer(sound);
    if (! buf->data)
        return;

    handle = FX_PlayWAV(buf->data, buf->bytes, 0, soundVolume, soundVolume,
                        soundVolume, 1, sound);
    if (handle > FX_Ok && limitMSec > 0) {
        if (limitHandle)
            FX_StopSound(limitHandle);
        limitHandle = handle;
        limitTime = getTicks() + limitMSec;
    }
}

/*
 * Stop a sound played for a limited time once its time is up; called
 * each frame.
 */
void soundTick()
{
    if (limitHandle && (int32_t) (getTicks() - limitTime) >= 0) {
        FX_StopSound(limitHandle);
        limitHandle = 0;
    }
}

/*
 * Play a line of spoken dialogue: not done.
 */
void soundSpeakLine(int streamId, int line, bool wait) {
    (void) streamId;
    (void) line;
    (void) wait;
}

/*
 * Return duration in milliseconds.
 */
int soundDuration(Sound sound)
{
    int ms = buffers[sound].ms;
    if (ms == 0)
        ms = loadSoundBuffer(sound);
    if (ms == MS_FAILED)
        return 0;
    return ms;
}

/*
 * Stop all sound effects.  Use musicStop() to halt music playback.
 */
void soundStop() {
    if (fxStarted)
        FX_StopAllSounds();
    limitHandle = 0;
}

/*
 * Start playing a music track.
 *
 * Return true if the song begins playing from the start.  If the song
 * is already playing or it cannot be loaded then false is returned.
 */
static bool music_start(int music) {
    ASSERT(music < MUSIC_MAX, "Invalid music_start() track id");

    // Track already loaded
    if (music == currentTrack)
        return false;

    MUSIC_StopSong();
    currentTrack = music;
    if (music == MUSIC_NONE)
        return false;

    if (! musicData[music])
        musicData[music] = loadEntry(xu4.config->musicFile(music),
                                     &musicBytes[music]);
    if (! musicData[music])
        return false;

    MUSIC_SetVolume(musicVolume);
    return MUSIC_PlaySong(musicData[music], musicBytes[music],
                          MUSIC_LoopSong) == MUSIC_Ok;
}

void musicPlay(int track)
{
    if (musicStarted && musicEnabled && musicVolume > 0)
        music_start(track);
}

void musicPlayLocale()
{
    musicPlay(c->location->map->music);
}

void musicStop()
{
    currentTrack = MUSIC_NONE;
    if (musicStarted)
        MUSIC_StopSong();
}

void musicFadeOut(int msec)
{
    (void) msec;
    if (currentTrack != MUSIC_NONE)
        musicStop();
}

void musicFadeIn(int msec, bool loadFromMap)
{
    (void) msec;
    if (loadFromMap || currentTrack == MUSIC_NONE)
        musicPlay(c->location->map->music);
}

void musicUpdate() {}

void musicSetVolume(int volume)
{
    musicVolume = volume * 255 / MAX_VOLUME;
    if (musicStarted)
        MUSIC_SetVolume(musicVolume);
    if (musicVolume <= 0)
        musicStop();
}

int musicVolumeDec()
{
    if (xu4.settings->musicVol > 0)
        musicSetVolume(--xu4.settings->musicVol);
    return (xu4.settings->musicVol * 100 / MAX_VOLUME);  // percentage
}

int musicVolumeInc()
{
    if (xu4.settings->musicVol < MAX_VOLUME)
        musicSetVolume(++xu4.settings->musicVol);
    return (xu4.settings->musicVol * 100 / MAX_VOLUME);  // percentage
}

/**
 * Toggle the music on/off.
 */
bool musicToggle()
{
    musicEnabled = ! musicEnabled;
    if (musicEnabled)
        musicFadeIn(1000, true);
    else
        musicFadeOut(1000);

    return musicEnabled;
}

/*
 * Move the music to another Music Device, the track playing started
 * again there.
 */
void musicSetDevice(int device)
{
    int track = currentTrack;

    if (device == musicDevice)
        return;
    musicDevice = device;
    if (musicStarted) {
        MUSIC_StopSong();
        MUSIC_Shutdown();
    }
    musicStarted = musicOpen(device);
    currentTrack = MUSIC_NONE;
    if (musicStarted) {
        MUSIC_SetVolume(musicVolume);
        musicPlay(track);
    }
}

/*
 * Set volume for sound effects.
 */
void soundSetVolume(int volume) {
    soundVolume = volume * 255 / MAX_VOLUME;
}

int soundVolumeDec()
{
    if (xu4.settings->soundVol > 0)
        soundSetVolume(--xu4.settings->soundVol);
    return (xu4.settings->soundVol * 100 / MAX_VOLUME);  // percentage
}

int soundVolumeInc()
{
    if (xu4.settings->soundVol < MAX_VOLUME)
        soundSetVolume(++xu4.settings->soundVol);
    return (xu4.settings->soundVol * 100 / MAX_VOLUME);  // percentage
}
