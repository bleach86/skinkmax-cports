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

int OPL3Drv_GetError(void);
const char *OPL3Drv_ErrorString( int ErrorNumber );

int  OPL3Drv_MIDI_Init(midifuncs *, const char *);
void OPL3Drv_MIDI_Shutdown(void);
int  OPL3Drv_MIDI_StartPlayback(void (*service)(void));
void OPL3Drv_MIDI_HaltPlayback(void);
void OPL3Drv_MIDI_SetTempo(int tempo, int division);
void OPL3Drv_MIDI_Lock(void);
void OPL3Drv_MIDI_Unlock(void);
