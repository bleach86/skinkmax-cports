/*
 Copyright (C) 2026 Skink Max

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

 See the GNU General Public License for more details.
 */

/**
 * The music on Skink Max's GUS (/dev/gus), played by libgusmidi's synth:
 * its patches in the card's memory, the card's voices playing them, as
 * the Apogee Sound System played a song on an UltraSound. With the sound
 * effects on the card (fx_gus.c), the music takes the 16 voices past
 * theirs and shares its memory; with the effects elsewhere it has the
 * card, 24 voices of it. The song's EMIDI tracks are the UltraSound's,
 * its instruments and the recordings of its notes read before it plays,
 * so nothing's read from the disk during it, and its events timed as the
 * OPL3's are (miditimer.c).
 */

#include <string.h>
#include <unistd.h>
#include <gusvoice.h>
#include <libgusmidi.h>
#include "midifuncs.h"
#include "driver_gus.h"
#include "miditimer.h"
#include "fx_gus.h"
#include "asssys.h"
#include "_midi.h"

/* The card's voices the music has at most: its fewest, 14, play at
   44.1 kHz, 24 at 25.7 kHz, 32 at 19.3 kHz */
#define MAX_VOICES 24
/* And beside the effects: 8 of theirs and these keep the card at 25.7 kHz */
#define SHARED_VOICES 16

enum {
    GUSErr_Error = -1,
    GUSErr_Ok    = 0,
    GUSErr_Open,
    GUSErr_Synth,
    GUSErr_PlayThread
};

extern int MUSIC_EMIDIPersonality;

static int ErrorCode = GUSErr_Ok;
static int opened;  /* 1: the music shares the effects' card, 2: has its own */

int GUSDrv_GetError(void)
{
    return ErrorCode;
}

const char *GUSDrv_ErrorString(int ErrorNumber)
{
    switch (ErrorNumber) {
        case GUSErr_Error: return GUSDrv_ErrorString(ErrorCode);
        case GUSErr_Ok: return "GUS ok.";
        case GUSErr_Open: return "GUS: can't open /dev/gus.";
        case GUSErr_Synth: return "GUS: no room for the music's synth.";
        case GUSErr_PlayThread: return "GUS: can't start the playback thread.";
        default: return "Unknown GUS error.";
    }
}

static void NoteOff(int channel, int key, int velocity)
{
    gusmidi_note_off(channel, key, velocity);
}

static void NoteOn(int channel, int key, int velocity)
{
    gusmidi_note_on(channel, key, velocity);
}

static void PolyAftertouch(int channel, int key, int pressure)
{
    gusmidi_key_pressure(channel, key, pressure);
}

static void ControlChange(int channel, int number, int value)
{
    gusmidi_control(channel, number, value);
}

static void ProgramChange(int channel, int program)
{
    gusmidi_program(channel, program);
}

static void PitchBend(int channel, int lsb, int msb)
{
    gusmidi_pitch_bend(channel, (lsb & 0x7f) | ((msb & 0x7f) << 7));
}

/* The song's instruments, and the recordings of its notes */
static void LoadSong(const unsigned char programs[16][16],
                     const unsigned char notes[16][16])
{
    gusmidi_load_song(programs, notes);
}

static void ReleasePatches(void)
{
    gusmidi_release();
}

/* The music's volume, 0 to 255, as GM's master volume */
static void SetVolume(int volume)
{
    if (volume < 0) volume = 0;
    if (volume > 255) volume = 255;
    gusmidi_master_volume((volume * 16383 + 127) / 255);
}

static void SysEx(const unsigned char *data, int length)
{
    gusmidi_sysex(data, length);
}

/* The effects shutting down, the card with them */
static void Closing(void)
{
    GUSDrv_MIDI_Shutdown();
}

int GUSDrv_MIDI_Init(midifuncs *funcs, const char *params)
{
    int first = 0, voices;

    GUSDrv_MIDI_Shutdown();
    memset(funcs, 0, sizeof(midifuncs));

    voices = GUSFX_ShareCard(SHARED_VOICES, &first, Closing);
    if (voices > 0) {
        opened = 1;
    } else {
        voices = MAX_VOICES;
        if (gus_voice_open(voices) != 0) {
            ErrorCode = GUSErr_Open;
            return GUSErr_Error;
        }
        gus_voice_start();
        opened = 2;
    }

    if (gusmidi_open(first, voices, getuid()) != 0) {
        if (opened == 1)
            GUSFX_UnshareCard();
        else
            gus_voice_close();
        opened = 0;
        ErrorCode = GUSErr_Synth;
        return GUSErr_Error;
    }

    ASS_Message("GUSDrv: %d voices from voice %d, %s\n", voices, first,
                opened == 1 ? "beside the effects" : "the card its own");
    if (params && *params) {
        if (gusmidi_ultramid(params) == 0)
            ASS_Message("GUSDrv: patch map %s\n", params);
        else
            ASS_Message("GUSDrv: can't read the patch map %s\n", params);
    }
    /* The piano the synth opened with: the songs load what they play */
    gusmidi_release();

    MIDITimer_Init();
    MUSIC_EMIDIPersonality = EMIDI_Ultrasound;

    funcs->NoteOff           = NoteOff;
    funcs->NoteOn            = NoteOn;
    funcs->PolyAftertouch    = PolyAftertouch;
    funcs->ControlChange     = ControlChange;
    funcs->ProgramChange     = ProgramChange;
    funcs->ChannelAftertouch = NULL;
    funcs->PitchBend         = PitchBend;
    funcs->ReleasePatches    = ReleasePatches;
    funcs->LoadSong          = LoadSong;
    funcs->SetVolume         = SetVolume;
    funcs->GetVolume         = NULL;
    funcs->SysEx             = SysEx;

    return GUSErr_Ok;
}

void GUSDrv_MIDI_Shutdown(void)
{
    if (!opened) return;
    MIDITimer_Shutdown();
    MUSIC_EMIDIPersonality = EMIDI_GeneralMIDI;
    gusmidi_close();
    if (opened == 1)
        GUSFX_UnshareCard();
    else
        gus_voice_close();
    opened = 0;
}

int GUSDrv_MIDI_StartPlayback(void (*service)(void))
{
    if (MIDITimer_Start(service) != 0) {
        ASS_Message("GUSDrv: pthread_create returned error\n");
        ErrorCode = GUSErr_PlayThread;
        return GUSErr_Error;
    }
    return GUSErr_Ok;
}

void GUSDrv_MIDI_HaltPlayback(void)
{
    MIDITimer_Stop();
}

void GUSDrv_MIDI_SetTempo(int tempo, int division)
{
    MIDITimer_SetTempo(tempo, division);
}

void GUSDrv_MIDI_Lock(void)
{
    MIDITimer_Lock();
}

void GUSDrv_MIDI_Unlock(void)
{
    MIDITimer_Unlock();
}
