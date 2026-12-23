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
 * The music on Skink Max's OPL3, through libopl3 (/dev/opl3). The
 * notes are played by Apogee's own AL_MIDI (al_midi.c), set up as the
 * Apogee Sound System's MUSIC_InitFM sets it up for an FM card; the
 * song's events are timed by a thread calling the MIDI service routine
 * tempo * division / 60 times a second, as the sound system's timer
 * interrupt did (miditimer.c).
 */

#include "midifuncs.h"
#include "driver_opl3.h"
#include "miditimer.h"
#include "al_midi.h"
#include "asssys.h"
#include <errno.h>
#include <string.h>
#include <libopl3.h>

enum {
    OPL3Err_Error = -1,
    OPL3Err_Ok    = 0,
    OPL3Err_Open,
    OPL3Err_NotDetected,
    OPL3Err_PlayThread
};

static int ErrorCode = OPL3Err_Ok;
static int opened;  /* the chip, by OPL3Drv_MIDI_Init */

int OPL3Drv_GetError(void)
{
    return ErrorCode;
}

const char *OPL3Drv_ErrorString(int ErrorNumber)
{
    switch (ErrorNumber) {
        case OPL3Err_Error: return OPL3Drv_ErrorString(ErrorCode);
        case OPL3Err_Ok: return "OPL3 ok.";
        case OPL3Err_Open: return "OPL3: can't open /dev/opl3.";
        case OPL3Err_NotDetected: return "OPL3: the chip didn't answer.";
        case OPL3Err_PlayThread: return "OPL3: can't start the playback thread.";
        default: return "Unknown OPL3 error.";
    }
}

int OPL3Drv_MIDI_Init(midifuncs *funcs, const char *params)
{
    (void)params;
    OPL3Drv_MIDI_Shutdown();
    memset(funcs, 0, sizeof(midifuncs));

    if (opl3_open() < 0) {
        ASS_Message("OPL3Drv: /dev/opl3: %s\n", strerror(errno));
        ErrorCode = OPL3Err_Open;
        return OPL3Err_Error;
    }

    if (!AL_DetectFM()) {
        opl3_close();
        ErrorCode = OPL3Err_NotDetected;
        return OPL3Err_Error;
    }
    opened = 1;

    MIDITimer_Init();

    /* MUSIC_InitFM's, for an FM card with no mixer: the sound system
       scales the channels' volumes itself */
    AL_Init();
    funcs->NoteOff           = AL_NoteOff;
    funcs->NoteOn            = AL_NoteOn;
    funcs->PolyAftertouch    = NULL;
    funcs->ControlChange     = AL_ControlChange;
    funcs->ProgramChange     = AL_ProgramChange;
    funcs->ChannelAftertouch = NULL;
    funcs->PitchBend         = AL_SetPitchBend;
    funcs->ReleasePatches    = NULL;
    funcs->LoadPatch         = NULL;
    funcs->SetVolume         = NULL;
    funcs->GetVolume         = NULL;

    return OPL3Err_Ok;
}

void OPL3Drv_MIDI_Shutdown(void)
{
    if (!opened) return;
    MIDITimer_Shutdown();
    AL_Shutdown();
    opl3_close();
    opened = 0;
}

int OPL3Drv_MIDI_StartPlayback(void (*service)(void))
{
    if (MIDITimer_Start(service) != 0) {
        ASS_Message("OPL3Drv: pthread_create returned error\n");
        ErrorCode = OPL3Err_PlayThread;
        return OPL3Err_Error;
    }
    return OPL3Err_Ok;
}

void OPL3Drv_MIDI_HaltPlayback(void)
{
    MIDITimer_Stop();
}

void OPL3Drv_MIDI_SetTempo(int tempo, int division)
{
    MIDITimer_SetTempo(tempo, division);
}

void OPL3Drv_MIDI_Lock(void)
{
    MIDITimer_Lock();
}

void OPL3Drv_MIDI_Unlock(void)
{
    MIDITimer_Unlock();
}
