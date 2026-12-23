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

int GUSDrv_GetError(void);
const char *GUSDrv_ErrorString( int ErrorNumber );

int  GUSDrv_MIDI_Init(midifuncs *, const char *);
void GUSDrv_MIDI_Shutdown(void);
int  GUSDrv_MIDI_StartPlayback(void (*service)(void));
void GUSDrv_MIDI_HaltPlayback(void);
void GUSDrv_MIDI_SetTempo(int tempo, int division);
void GUSDrv_MIDI_Lock(void);
void GUSDrv_MIDI_Unlock(void);
