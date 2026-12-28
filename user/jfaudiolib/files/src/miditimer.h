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
 * The song's timing for the MIDI drivers that play the notes themselves
 * (the OPL3's, the GUS's): a thread calling the MIDI service routine
 * tempo * division / 60 times a second, as the sound system's timer
 * interrupt did, with the lock held; while there's nothing to play it
 * sleeps, up to 20 ms, and makes the calls together. One driver has it at
 * a time.
 */

#ifndef __MIDITIMER_H
#define __MIDITIMER_H

void MIDITimer_Init(void);
void MIDITimer_Shutdown(void);
/* 0, or -1 if the thread can't start */
int  MIDITimer_Start(void (*service)(void));
void MIDITimer_Stop(void);
void MIDITimer_SetTempo(int tempo, int division);
void MIDITimer_Lock(void);
void MIDITimer_Unlock(void);

#endif
