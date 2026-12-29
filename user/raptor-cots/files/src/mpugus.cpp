// Raptor on Skink Max: the music on the core's Gravis Ultrasound
// (/dev/gus), as DOS Raptor's DMX played it on a GUS: libgusmidi's synth
// on the card's voices, with the patch map Raptor carries for the card,
// FILE0000.GLB's DMXGUS_INI. Beside the digitized effects (dspapi.cpp),
// which open the card, it has the 16 voices past theirs, the card's 30
// then mixed at 20.6 kHz, and shares its memory; without them it has the
// card, 16 voices of it.
//
// A song's instruments and the recordings of its notes are read before
// it starts, the effects that aren't playing making room for them on the
// card. The events are musapi.cpp's player's, MUS's, made
// MIDI as upstream's MIDI devices make them (mpuwinmm.cpp), at
// libskinkmax's timer's ticks, under SND_Lock.

#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#include <gusvoice.h>
#include <libgusmidi.h>
#include "common.h"
#include "dspapi.h"
#include "fileids.h"
#include "glbapi.h"
#include "musapi.h"

// The card's voices the music has
#define GUS_MUSIC_VOICES 16

// Where the MUS header has the offset of the song's events
#define MUS_SCORE_START 6

static int gus_open;    // 1: beside the effects, 2: the card its own

/***************************************************************************
GUS_MapChannel() - MUS's percussion channel, 15, GM's 10th
 ***************************************************************************/
static unsigned int
GUS_MapChannel(
    unsigned int chan
)
{
    if (chan < 9)
        return chan;
    if (chan == 15)
        return 9;
    return chan + 1;
}

/***************************************************************************
GUS_LoadPatchMap() - The patch map Raptor's setup gave DMX for the card
 ***************************************************************************/
static void
GUS_LoadPatchMap(
    void
)
{
    char *text = GLB_GetItem(FILE00d_DMXGUS_INI);

    if (!text)
        return;

    if (gusmidi_dmxgus(text, GLB_ItemSize(FILE00d_DMXGUS_INI)) == 0)
        printf("GUS: the DMXGUS_INI patch map\n");

    GLB_FreeItem(FILE00d_DMXGUS_INI);
}

/***************************************************************************
GUS_Close() - The card given back
 ***************************************************************************/
static void
GUS_Close(
    void
)
{
    if (gus_open == 1)
        DSP_UnshareCard();
    else if (gus_open == 2)
        gus_voice_close();

    gus_open = 0;
}

/***************************************************************************
GUS_Init() - 1, or 0 if the card can't be had
 ***************************************************************************/
static int
GUS_Init(
    int option
)
{
    int first = 0, voices;

    voices = DSP_ShareCard(GUS_MUSIC_VOICES, &first);

    if (voices > 0)
        gus_open = 1;
    else
    {
        voices = GUS_MUSIC_VOICES;

        if (gus_voice_open(voices) != 0)
            return 0;

        gus_voice_start();
        gus_open = 2;
    }

    if (gusmidi_open(first, voices, getuid()) != 0)
    {
        GUS_Close();
        return 0;
    }

    printf("GUS: the music on %d voices from voice %d, %s\n", voices, first,
           gus_open == 1 ? "beside the effects" : "the card its own");
    GUS_LoadPatchMap();

    return 1;
}

/***************************************************************************
GUS_DeInit() -
 ***************************************************************************/
static void
GUS_DeInit(
    void
)
{
    if (!gus_open)
        return;

    gusmidi_close();
    GUS_Close();
}

/***************************************************************************
GUS_LoadSong() - The song's instruments and the recordings of its notes
read before it plays, from its events, MUS_Service's
 ***************************************************************************/
static void
GUS_LoadSong(
    const void *song
)
{
    const uint8_t *mus = (const uint8_t*)song;
    unsigned char programs[16][16] = {}, notes[16][16] = {};
    unsigned int cmd, chan;

    if (!gus_open)
        return;

    gusmidi_release();

    if (gus_open == 1)
        DSP_FreeSounds();

    mus += mus[MUS_SCORE_START] | (mus[MUS_SCORE_START + 1] << 8);

    do
    {
        cmd = *mus++;
        chan = GUS_MapChannel(cmd & 15) & 15;

        switch ((cmd >> 4) & 7)
        {
            case 1:
                notes[chan][(*mus & 127) >> 3] |= 1 << (*mus & 7);
                if (*mus++ & 128)
                    mus++;
                break;

            case 4:
                if (mus[0] == 0)
                    programs[chan][(mus[1] & 127) >> 3] |= 1 << (mus[1] & 7);
                mus += 2;
                break;

            case 0:
            case 2:
            case 3:
                mus++;
                break;
        }

        if (cmd & 128)
        {
            while (*mus++ & 128)
                ;
        }
    } while (((cmd >> 4) & 7) != 6);

    gusmidi_load_song(programs, notes);
}

static void
KeyOffEvent(
    unsigned int chan,
    unsigned int key
)
{
    gusmidi_note_off(GUS_MapChannel(chan), key, 0);
}

static void
KeyOnEvent(
    int chan,
    unsigned int key,
    unsigned int volume
)
{
    gusmidi_note_on(GUS_MapChannel(chan), key, volume);
}

/***************************************************************************
ControllerEvent() - MUS's controllers, as mpuwinmm.cpp maps them
 ***************************************************************************/
static void
ControllerEvent(
    unsigned int chan,
    unsigned int controller,
    unsigned int param
)
{
    static const int event_map[] = {
        0, 0, 1, 7, 10, 11, 91, 93, 64, 67, 120, 123, -1, -1, 121, -1
    };

    if (controller >= sizeof(event_map) / sizeof(event_map[0])
     || event_map[controller] < 0)
        return;

    gusmidi_control(GUS_MapChannel(chan), event_map[controller], param);
}

/***************************************************************************
PitchBendEvent() - MUS's 0 to 255, 128 the middle, as GM's 14 bits
 ***************************************************************************/
static void
PitchBendEvent(
    unsigned int chan,
    int bend
)
{
    gusmidi_pitch_bend(GUS_MapChannel(chan), bend << 6);
}

static void
ProgramEvent(
    unsigned int chan,
    unsigned int param
)
{
    gusmidi_program(GUS_MapChannel(chan), param);
}

static void
AllNotesOffEvent(
    unsigned int chan,
    unsigned int param
)
{
    gusmidi_control(GUS_MapChannel(chan), 123, 0);
}

musdevice_t mus_device_gus = {
    GUS_Init,
    GUS_DeInit,
    NULL,

    KeyOffEvent,
    KeyOnEvent,
    ControllerEvent,
    PitchBendEvent,
    ProgramEvent,
    AllNotesOffEvent,
    GUS_LoadSong,
};
