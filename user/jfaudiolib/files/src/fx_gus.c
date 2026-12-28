/*
 * Sound effects on Skink Max's GUS (/dev/gus), in place of MultiVoc's
 * mixing in software: each sound's samples in the card's memory, and a
 * voice of the card's playing it. The card mixes them; the CPU doesn't.
 * Through libgus, MikMod's DOS GUS library, as Chocolate Heretic plays its
 * sound effects on Skink Max. fx_man.c hands FX_MAN's calls to these when
 * the card opened, as Apogee's FX_MAN handed them to the card it chose.
 *
 * Voices, handles, priorities and the callback as MultiVoc has them: a
 * sound takes a free voice, or the lowest-priority one when its priority
 * is as high, and the callback is called with its value when it ends or is
 * stopped. Its loudness as MultiVoc's pan table and volume tables have it,
 * on each side, scaled by the total volume: the louder side's is the
 * voice's volume, on the card's linear scale, and the two sides' balance
 * its pan position. Pitch as MultiVoc's, through PITCH_GetScale.
 *
 * VOC files (8- and 16-bit blocks, the ones MultiVoc plays; silence,
 * markers and text skipped, as it skips them; repeats as it plays them, a
 * section repeated for ever looping on the card, one repeated n times
 * there n + 1 times) and WAV files (PCM), stereo ones mixed down, go into
 * the card's memory as they're first played, at their own rate. When one
 * doesn't fit, the sounds played longest ago, and not playing, make room.
 * Sounds are known by the pointer and length the game gives and bytes of
 * their data, as the game's cache can reuse a sound's memory for another.
 * A looped sound loops as MultiVoc loops it: in its first block, played to
 * loopend, from loopstart to loopend, which past the block's end is the
 * block's end.
 *
 * Voices that end are found at the card's timer ticks, in the thread that
 * takes its IRQ, which calls the game's callback for them, as MultiVoc's
 * mixing thread does.
 *
 * The music can share the card, as the GUS's music did beside its sound
 * effects in DOS: GUSFX_ShareCard gives it the voices past the effects',
 * and the card's memory is shared out by libgus's allocator.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "asssys.h"
#include "assmisc.h"
#include "pitch.h"
#include "fx_man.h"
#include "fx_gus.h"
#include <dosgus.h>

/* The library's command queue, and timer 1's rate: commands go to the card
   at its ticks */
#define QUEUE_SIZE        4096
#define TICKS_PER_SECOND  140

/* Silence after each sound, in samples, as Chocolate Heretic has it: a
   voice that reaches its end stops there still sounding its last sample
   until its volume comes down */
#define END_SILENCE       32

#define MAX_VOICES        32
#define MAX_SOUNDS        1024
#define MIN_HANDLE        1

/* MultiVoc's pan positions and volume steps (_multivc.h, multivoc.c) */
#define NUM_PAN_POSITIONS 32
#define MAX_VOLUME        63
#define MIX_VOLUME( volume ) \
   ( ( max( 0, min( ( volume ), 255 ) ) * ( MAX_VOLUME + 1 ) ) >> 8 )

/* The card's pan positions, 0 left to 15 right */
#define MAX_GUS_PAN       15

/* Bytes of a sound's file compared each time it plays: its start, middle
   and end */
#define PROBE_SPAN        32

typedef struct
   {
   const char *ptr;            /* the file, as the game gave it */
   unsigned int length;
   int loopstart, loopend;     /* as played; loopstart < 0: not looped */
   unsigned char probe[ 3 * PROBE_SPAN ];
   unsigned int probe_length;
   unsigned int program;       /* its instrument in the card */
   unsigned int rate;
   unsigned int last_used;
   } GUSSound;

typedef struct
   {
   int handle;                 /* 0: free */
   int priority;
   unsigned int callbackval;
   GUSSound *sound;
   unsigned int started;       /* gus.t1_ticks when told to start */
   unsigned int rate;          /* the sound's rate, with the pitch */
   int left, right;            /* MultiVoc's 0-255 on each side */
   unsigned short volume, pan; /* as the card was last told */
   int paused;
   } GUSVoice;

int GUSFX_ErrorCode = GUSFX_Ok;

static int GUSFX_Installed = FALSE;
static int GUSFX_NumVoices;
static GUSVoice GUSFX_Voices[ MAX_VOICES ];
static GUSSound GUSFX_Sounds[ MAX_SOUNDS ];
static int GUSFX_NumSounds;
static unsigned int GUSFX_NextProgram = 1;
static unsigned int GUSFX_UseCounter;
static int GUSFX_VoiceHandle = MIN_HANDLE;
static int GUSFX_TotalVolume = 255;
static int GUSFX_SwapLeftRight = FALSE;
static void ( *GUSFX_CallBackFunc )( unsigned int ) = NULL;
static void ( *GUSFX_SharedClosing )( void ) = NULL;

typedef struct
   {
   unsigned char left;
   unsigned char right;
   } GUSPan;

static GUSPan GUSFX_PanTable[ NUM_PAN_POSITIONS ][ MAX_VOLUME + 1 ];

#define GUSFX_SetErrorCode( status ) \
   GUSFX_ErrorCode = ( status );

#define LE16( p ) ( ( unsigned int )( p )[ 0 ] | ( ( unsigned int )( p )[ 1 ] << 8 ) )
#define LE32( p ) ( LE16( p ) | ( LE16( ( p ) + 2 ) << 16 ) )


const char *GUSFX_ErrorString
   (
   int ErrorNumber
   )

   {
   switch( ErrorNumber )
      {
      case GUSFX_Warning :
      case GUSFX_Error :
         return GUSFX_ErrorString( GUSFX_ErrorCode );

      case GUSFX_Ok :
         return "GUS ok.";

      case GUSFX_NoCard :
         return "No GUS at /dev/gus, or it's in use.";

      case GUSFX_NoVoices :
         return "No free voices available on the GUS.";

      case GUSFX_NoMemory :
         return "Not enough GUS memory for the sound.";

      case GUSFX_VoiceNotFound :
         return "No voice with matching handle found.";

      case GUSFX_InvalidFile :
         return "Invalid VOC or WAV file passed in to the GUS.";

      case GUSFX_Unsupported :
         return "The GUS doesn't play that.";

      default :
         return "Unknown GUS error code.";
      }
   }


/* MultiVoc's MV_CalcPanTable */
static void GUSFX_CalcPanTable
   (
   void
   )

   {
   int level, angle, distance, ramp;
   int HalfAngle = NUM_PAN_POSITIONS / 2;

   for( distance = 0; distance <= MAX_VOLUME; distance++ )
      {
      level = ( 255 * ( MAX_VOLUME - distance ) ) / MAX_VOLUME;
      for( angle = 0; angle <= HalfAngle / 2; angle++ )
         {
         ramp = level - ( ( level * angle ) / ( NUM_PAN_POSITIONS / 4 ) );

         GUSFX_PanTable[ angle ][ distance ].left = ramp;
         GUSFX_PanTable[ HalfAngle - angle ][ distance ].left = ramp;
         GUSFX_PanTable[ HalfAngle + angle ][ distance ].left = level;
         GUSFX_PanTable[ NUM_PAN_POSITIONS - 1 - angle ][ distance ].left = level;

         GUSFX_PanTable[ angle ][ distance ].right = level;
         GUSFX_PanTable[ HalfAngle - angle ][ distance ].right = level;
         GUSFX_PanTable[ HalfAngle + angle ][ distance ].right = ramp;
         GUSFX_PanTable[ NUM_PAN_POSITIONS - 1 - angle ][ distance ].right = ramp;
         }
      }
   }


/* The voice's volume and pan position from its two sides' levels, as
   MultiVoc's volume tables step them */
static void GUSFX_Levels
   (
   GUSVoice *voice
   )

   {
   int left  = MIX_VOLUME( voice->left );
   int right = MIX_VOLUME( voice->right );
   int loud, pan, tmp;

   if ( GUSFX_SwapLeftRight )
      {
      tmp   = left;
      left  = right;
      right = tmp;
      }

   loud = max( left, right );
   voice->volume = ( unsigned short )( ( loud * GUSFX_TotalVolume * 0x3fff ) /
      ( MAX_VOLUME * 255 ) );

   if ( loud == 0 )
      {
      pan = ( MAX_GUS_PAN + 1 ) / 2;
      }
   else
      {
      pan = ( MAX_GUS_PAN * ( loud + right - left ) + loud ) / ( 2 * loud );
      pan = max( 0, min( pan, MAX_GUS_PAN ) );
      }

   voice->pan = ( unsigned short )( pan << 10 );
   }


static unsigned int GUSFX_PitchedRate
   (
   unsigned int rate,
   int pitchoffset
   )

   {
   return ( unsigned int )( ( ( uint64_t )rate * PITCH_GetScale( pitchoffset ) ) >> 16 );
   }


/* Told to play: the card hears of it at timer 1's next tick or two. With
   the library's lock held. */
static int GUSFX_VoiceDone
   (
   GUSVoice *voice
   )

   {
   if ( voice->paused || ( gus.t1_ticks - voice->started ) < 3 )
      {
      return FALSE;
      }

   return !gus_get_voice_status( ( int )( voice - GUSFX_Voices ) );
   }


static GUSVoice *GUSFX_GetVoice
   (
   int handle
   )

   {
   int i;

   if ( handle < MIN_HANDLE )
      {
      return NULL;
      }

   for( i = 0; i < GUSFX_NumVoices; i++ )
      {
      if ( GUSFX_Voices[ i ].handle == handle )
         {
         return &GUSFX_Voices[ i ];
         }
      }

   return NULL;
   }


/* Voices that have ended: freed, and the callback called for them. Timer
   1's callback, in the IRQ's thread, with the library's lock held. */
static void GUSFX_Service
   (
   void
   )

   {
   int i;
   unsigned int callbackval;

   for( i = 0; i < GUSFX_NumVoices; i++ )
      {
      if ( GUSFX_Voices[ i ].handle && GUSFX_VoiceDone( &GUSFX_Voices[ i ] ) )
         {
         callbackval = GUSFX_Voices[ i ].callbackval;
         GUSFX_Voices[ i ].handle = 0;
         GUSFX_Voices[ i ].sound  = NULL;

         if ( GUSFX_CallBackFunc )
            {
            GUSFX_CallBackFunc( callbackval );
            }
         }
      }
   }


/* Stopped, and freed; the callback is the caller's to call, without the
   lock. With the library's lock held. */
static void GUSFX_StopVoice
   (
   GUSVoice *voice
   )

   {
   gus_do_voice_stop( ( unsigned char )( voice - GUSFX_Voices ), 0 );
   gus_do_flush();
   voice->handle = 0;
   voice->sound  = NULL;
   }


static int GUSFX_SoundPlaying
   (
   GUSSound *sound
   )

   {
   int i;

   for( i = 0; i < GUSFX_NumVoices; i++ )
      {
      if ( GUSFX_Voices[ i ].handle && GUSFX_Voices[ i ].sound == sound )
         {
         return TRUE;
         }
      }

   return FALSE;
   }


static void GUSFX_FreeSound
   (
   GUSSound *sound
   )

   {
   gus_instrument_t instrument;
   GUSSound *last;
   int i;

   memset( &instrument, 0, sizeof( instrument ) );
   instrument.mode = GUS_INSTR_SIMPLE;
   instrument.number.instrument = sound->program;
   gus_memory_free( &instrument );

   // The last sound takes its place, and the voices playing it follow it
   last = &GUSFX_Sounds[ --GUSFX_NumSounds ];
   if ( sound != last )
      {
      *sound = *last;
      for( i = 0; i < GUSFX_NumVoices; i++ )
         {
         if ( GUSFX_Voices[ i ].sound == last )
            {
            GUSFX_Voices[ i ].sound = sound;
            }
         }
      }
   }


/* The sound played longest ago, and not playing, or NULL */
static GUSSound *GUSFX_OldestSound
   (
   void
   )

   {
   GUSSound *oldest = NULL;
   int i;

   for( i = 0; i < GUSFX_NumSounds; i++ )
      {
      if ( ( oldest == NULL ||
         GUSFX_Sounds[ i ].last_used < oldest->last_used ) &&
         !GUSFX_SoundPlaying( &GUSFX_Sounds[ i ] ) )
         {
         oldest = &GUSFX_Sounds[ i ];
         }
      }

   return oldest;
   }


static unsigned int GUSFX_Probe
   (
   const char *ptr,
   unsigned int length,
   unsigned char *probe
   )

   {
   if ( length <= sizeof( ( ( GUSSound * )0 )->probe ) )
      {
      memcpy( probe, ptr, length );
      return length;
      }

   memcpy( probe, ptr, PROBE_SPAN );
   memcpy( probe + PROBE_SPAN, ptr + length / 2, PROBE_SPAN );
   memcpy( probe + 2 * PROBE_SPAN, ptr + length - PROBE_SPAN, PROBE_SPAN );
   return 3 * PROBE_SPAN;
   }


static GUSSound *GUSFX_FindSound
   (
   const char *ptr,
   unsigned int length,
   int loopstart,
   int loopend
   )

   {
   unsigned char probe[ 3 * PROBE_SPAN ];
   unsigned int probe_length;
   int i;

   probe_length = GUSFX_Probe( ptr, length, probe );

   for( i = 0; i < GUSFX_NumSounds; i++ )
      {
      GUSSound *sound = &GUSFX_Sounds[ i ];

      if ( sound->ptr == ptr && sound->length == length &&
         sound->loopstart == loopstart && sound->loopend == loopend &&
         sound->probe_length == probe_length &&
         !memcmp( sound->probe, probe, probe_length ) )
         {
         return sound;
         }
      }

   return NULL;
   }


/* A sound file's samples: where they are, and how */
typedef struct
   {
   const unsigned char *data;
   unsigned int bytes;
   } GUSSegment;

#define MAX_SEGMENTS 64

typedef struct
   {
   GUSSegment segment[ MAX_SEGMENTS ];
   int segments;
   int loop_segment;           /* from it to the end for ever; -1: none */
   unsigned int rate;
   unsigned int bits;
   unsigned int channels;
   } GUSSamples;


/* The data blocks of a VOC file, as MultiVoc's MV_GetNextVOCBlock reads
   them, those after the first in the first one's format; only the first
   when looped */
static int GUSFX_ReadVOC
   (
   const unsigned char *ptr,
   unsigned int length,
   int looped,
   GUSSamples *samples
   )

   {
   const unsigned char *end = ptr + length;
   const unsigned char *p;
   unsigned int blocktype, blocklength;
   unsigned int tc = 0, packtype = 0, voicemode = 0, lastblocktype = 0;
   unsigned int rate, bits, channels, repeat_count = 0;
   int repeat_from = -1, repeat_to, k, s;
   int done = FALSE;

   samples->loop_segment = -1;

   if ( length < 0x1a )
      {
      return FALSE;
      }

   p = ptr + LE16( ptr + 0x14 );
   samples->segments = 0;

   while( !done && p + 4 <= end )
      {
      blocktype   = p[ 0 ];
      blocklength = LE32( p + 1 ) & 0x00ffffff;
      p += 4;

      if ( blocktype == 0 )
         {
         break;
         }

      if ( blocklength > ( unsigned int )( end - p ) )
         {
         blocklength = ( unsigned int )( end - p );
         }

      rate = 0;
      bits = 0;
      channels = 0;

      switch( blocktype )
         {
         case 1 :
            // Sound data block
            if ( blocklength < 2 )
               {
               done = TRUE;
               break;
               }
            channels = voicemode + 1;
            if ( lastblocktype != 8 )
               {
               tc = ( unsigned int )p[ 0 ] << 8;
               packtype = p[ 1 ];
               }
            voicemode = 0;
            if ( packtype == 0 )
               {
               rate = 256000000L / ( channels * ( 65536 - tc ) );
               bits = 8;
               if ( samples->segments < MAX_SEGMENTS )
                  {
                  samples->segment[ samples->segments ].data  = p + 2;
                  samples->segment[ samples->segments ].bytes = blocklength - 2;
                  }
               }
            break;

         case 2 :
            // Sound continuation block, as the block before it
            if ( samples->segments > 0 )
               {
               rate = samples->rate;
               bits = samples->bits;
               channels = samples->channels;
               if ( samples->segments < MAX_SEGMENTS )
                  {
                  samples->segment[ samples->segments ].data  = p;
                  samples->segment[ samples->segments ].bytes = blocklength;
                  }
               }
            break;

         case 8 :
            // Extended block: the next sound data block's format
            if ( blocklength >= 4 )
               {
               tc = LE16( p );
               packtype = p[ 2 ];
               voicemode = p[ 3 ];
               }
            break;

         case 9 :
            // New sound data block
            if ( blocklength >= 12 &&
               ( p[ 5 ] == 1 || p[ 5 ] == 2 ) &&
               ( ( p[ 4 ] == 8 && LE16( p + 6 ) == 0 ) ||
                 ( p[ 4 ] == 16 && LE16( p + 6 ) == 4 ) ) )
               {
               rate = LE32( p );
               bits = p[ 4 ];
               channels = p[ 5 ];
               if ( samples->segments < MAX_SEGMENTS )
                  {
                  samples->segment[ samples->segments ].data  = p + 12;
                  samples->segment[ samples->segments ].bytes = blocklength - 12;
                  }
               }
            break;

         case 6 :
            // Repeat begin: the blocks to the repeat end again, its count
            // more times, 0xffff for ever; not in a looped sound, as
            // MultiVoc has it
            if ( !looped && blocklength >= 2 )
               {
               repeat_from  = samples->segments;
               repeat_count = LE16( p );
               }
            break;

         case 7 :
            // Repeat end
            repeat_to = samples->segments;
            if ( repeat_from >= 0 && lastblocktype != 6 && repeat_to > repeat_from )
               {
               if ( repeat_count == 0xffff )
                  {
                  samples->loop_segment = repeat_from;
                  done = TRUE;
                  }
               else
                  {
                  for( k = 0; k < ( int )repeat_count; k++ )
                     {
                     for( s = repeat_from; s < repeat_to &&
                        samples->segments < MAX_SEGMENTS; s++ )
                        {
                        samples->segment[ samples->segments++ ] = samples->segment[ s ];
                        }
                     }
                  }
               }
            repeat_from = -1;
            break;

         case 3 :
         case 4 :
         case 5 :
            // Silence, marker, text: skipped, as MultiVoc skips them
            break;

         default :
            // Unknown data. Probably not a VOC file.
            done = TRUE;
            break;
         }

      if ( rate != 0 && samples->segments < MAX_SEGMENTS )
         {
         if ( samples->segments == 0 )
            {
            samples->rate = rate;
            samples->bits = bits;
            samples->channels = channels;
            samples->segments = 1;
            }
         else if ( rate == samples->rate && bits == samples->bits &&
            channels == samples->channels )
            {
            samples->segments++;
            }
         else
            {
            done = TRUE;
            }

         if ( looped )
            {
            done = TRUE;
            }
         }

      lastblocktype = blocktype;
      p += blocklength;
      }

   return samples->segments > 0 && samples->rate > 0;
   }


/* A WAV file's PCM data */
static int GUSFX_ReadWAV
   (
   const unsigned char *ptr,
   unsigned int length,
   GUSSamples *samples
   )

   {
   const unsigned char *end = ptr + length;
   const unsigned char *p = ptr + 12;
   unsigned int chunk, format = 0;

   samples->segments = 0;
   samples->rate = 0;

   while( p + 8 <= end )
      {
      chunk = LE32( p + 4 );
      if ( chunk > ( unsigned int )( end - p - 8 ) )
         {
         chunk = ( unsigned int )( end - p - 8 );
         }

      if ( !memcmp( p, "fmt ", 4 ) && chunk >= 16 )
         {
         format = LE16( p + 8 );
         samples->channels = LE16( p + 10 );
         samples->rate = LE32( p + 12 );
         samples->bits = LE16( p + 22 );
         }
      else if ( !memcmp( p, "data", 4 ) )
         {
         samples->segment[ 0 ].data  = p + 8;
         samples->segment[ 0 ].bytes = chunk;
         samples->segments = 1;
         break;
         }

      p += 8 + chunk + ( chunk & 1 );
      }

   return samples->segments == 1 && format == 1 && samples->rate > 0 &&
      ( samples->bits == 8 || samples->bits == 16 ) &&
      ( samples->channels == 1 || samples->channels == 2 );
   }


/* One frame of the samples, mixed down to mono */
static int GUSFX_Frame
   (
   const unsigned char *p,
   const GUSSamples *samples
   )

   {
   int a, b;

   if ( samples->bits == 8 )
      {
      a = p[ 0 ];
      b = p[ 1 ];
      }
   else
      {
      a = ( int16_t )LE16( p );
      b = ( int16_t )LE16( p + 2 );
      }

   return ( a + b ) / 2;
   }


/* Into the card's memory, the sounds played longest ago, and not playing,
   freed until it fits. With the library's lock held. */
static GUSSound *GUSFX_LoadSound
   (
   const char *ptr,
   unsigned int length,
   int loopstart,
   int loopend
   )

   {
   GUSSamples samples;
   GUSSound *sound;
   gus_instrument_t instrument;
   gus_layer_t layer;
   gus_wave_t wave;
   unsigned int framebytes, outbytes, frames, i, j, f;
   unsigned int loop_from = 0, loop_to = 0;
   unsigned char *out, *o;
   int looped = loopstart >= 0;
   int ok;

   if ( !memcmp( ptr, "Creative Voice File", 19 ) )
      {
      ok = GUSFX_ReadVOC( ( const unsigned char * )ptr, length, looped, &samples );
      }
   else if ( length >= 12 && !memcmp( ptr, "RIFF", 4 ) && !memcmp( ptr + 8, "WAVE", 4 ) )
      {
      ok = GUSFX_ReadWAV( ( const unsigned char * )ptr, length, &samples );
      samples.loop_segment = -1;
      }
   else
      {
      ok = FALSE;
      }

   if ( !ok )
      {
      GUSFX_SetErrorCode( GUSFX_InvalidFile );
      return NULL;
      }

   framebytes = samples.channels * samples.bits / 8;
   outbytes = samples.bits / 8;

   if ( looped )
      {
      // As MultiVoc: the first block, to loopend, from loopstart to loopend,
      // in its bytes
      if ( ( unsigned int )loopend < samples.segment[ 0 ].bytes )
         {
         samples.segment[ 0 ].bytes = ( unsigned int )loopend;
         }
      samples.segments = 1;
      loop_from = ( unsigned int )loopstart / framebytes;
      loop_to   = samples.segment[ 0 ].bytes / framebytes;
      if ( loop_from >= loop_to )
         {
         looped = FALSE;
         }
      }

   frames = 0;
   for( i = 0; i < ( unsigned int )samples.segments; i++ )
      {
      if ( ( int )i == samples.loop_segment )
         {
         loop_from = frames;
         }
      frames += samples.segment[ i ].bytes / framebytes;
      }

   // A section repeated for ever: from it to the end, looped
   if ( !looped && samples.loop_segment >= 0 && loop_from < frames )
      {
      looped = TRUE;
      loop_to = frames;
      }

   if ( frames == 0 )
      {
      GUSFX_SetErrorCode( GUSFX_InvalidFile );
      return NULL;
      }

   out = malloc( ( frames + END_SILENCE ) * outbytes );
   if ( out == NULL )
      {
      GUSFX_SetErrorCode( GUSFX_NoMemory );
      return NULL;
      }

   o = out;
   for( i = 0; i < ( unsigned int )samples.segments; i++ )
      {
      if ( samples.channels == 1 )
         {
         j = samples.segment[ i ].bytes / framebytes * framebytes;
         memcpy( o, samples.segment[ i ].data, j );
         o += j;
         continue;
         }
      for( j = 0; j + framebytes <= samples.segment[ i ].bytes; j += framebytes )
         {
         f = ( unsigned int )GUSFX_Frame( samples.segment[ i ].data + j, &samples );
         *o++ = ( unsigned char )f;
         if ( samples.bits == 16 )
            {
            *o++ = ( unsigned char )( f >> 8 );
            }
         }
      }
   memset( o, samples.bits == 8 ? 0x80 : 0, END_SILENCE * outbytes );
   if ( looped )
      {
      // The card blends a loop's last sample toward the one after it
      memcpy( o, out + loop_from * outbytes, outbytes );
      }

   memset( &wave, 0, sizeof( wave ) );
   memset( &layer, 0, sizeof( layer ) );
   memset( &instrument, 0, sizeof( instrument ) );
   // 8-bit samples are unsigned, the card's signed
   wave.format = samples.bits == 16 ? GUS_WAVE_16BIT : GUS_WAVE_INVERT;
   wave.begin.ptr = out;
   wave.size = ( frames + END_SILENCE ) * outbytes;
   if ( looped )
      {
      wave.format |= GUS_WAVE_LOOP;
      wave.loop_start = ( loop_from * outbytes ) << 4;
      wave.loop_end = ( loop_to * outbytes ) << 4;
      }
   else
      {
      wave.loop_start = 0;
      wave.loop_end = wave.size << 4;
      }
   layer.wave = &wave;
   instrument.mode = layer.mode = wave.mode = GUS_INSTR_SIMPLE;
   instrument.number.instrument = GUSFX_NextProgram;
   instrument.info.layer = &layer;

   if ( GUSFX_NumSounds >= MAX_SOUNDS )
      {
      sound = GUSFX_OldestSound();
      if ( sound == NULL )
         {
         free( out );
         GUSFX_SetErrorCode( GUSFX_NoMemory );
         return NULL;
         }
      GUSFX_FreeSound( sound );
      }

   while( gus_memory_alloc( &instrument ) != 0 )
      {
      sound = GUSFX_OldestSound();
      if ( sound == NULL )
         {
         free( out );
         GUSFX_SetErrorCode( GUSFX_NoMemory );
         return NULL;
         }
      GUSFX_FreeSound( sound );
      }

   free( out );

   sound = &GUSFX_Sounds[ GUSFX_NumSounds++ ];
   sound->ptr = ptr;
   sound->length = length;
   sound->loopstart = loopstart;
   sound->loopend = loopend;
   sound->probe_length = GUSFX_Probe( ptr, length, sound->probe );
   sound->program = GUSFX_NextProgram++;
   sound->rate = samples.rate;

   return sound;
   }


/* A free voice, or the lowest-priority one when this is as high, stopped
   (its callback value in *stolen, its callback the caller's to call), as
   MultiVoc's MV_AllocVoice. With the library's lock held. */
static GUSVoice *GUSFX_AllocVoice
   (
   int priority,
   int *stolen,
   unsigned int *stolenval
   )

   {
   GUSVoice *voice = NULL;
   int i;

   *stolen = FALSE;

   for( i = 0; i < GUSFX_NumVoices; i++ )
      {
      if ( !GUSFX_Voices[ i ].handle )
         {
         voice = &GUSFX_Voices[ i ];
         break;
         }
      }

   if ( voice == NULL )
      {
      voice = &GUSFX_Voices[ 0 ];
      for( i = 1; i < GUSFX_NumVoices; i++ )
         {
         if ( GUSFX_Voices[ i ].priority < voice->priority )
            {
            voice = &GUSFX_Voices[ i ];
            }
         }

      if ( priority < voice->priority )
         {
         return NULL;
         }

      *stolen = TRUE;
      *stolenval = voice->callbackval;
      GUSFX_StopVoice( voice );
      }

   do
      {
      GUSFX_VoiceHandle++;
      if ( GUSFX_VoiceHandle < MIN_HANDLE )
         {
         GUSFX_VoiceHandle = MIN_HANDLE;
         }
      }
   while( GUSFX_GetVoice( GUSFX_VoiceHandle ) != NULL );

   voice->handle = GUSFX_VoiceHandle;

   return voice;
   }


static int GUSFX_Start
   (
   char *ptr,
   unsigned int length,
   int loopstart,
   int loopend,
   int pitchoffset,
   int left,
   int right,
   int priority,
   unsigned int callbackval
   )

   {
   GUSSound *sound;
   GUSVoice *voice;
   int stolen, handle;
   unsigned int stolenval = 0;

   if ( !GUSFX_Installed )
      {
      GUSFX_SetErrorCode( GUSFX_NoCard );
      return GUSFX_Error;
      }

   if ( loopstart < 0 )
      {
      loopstart = -1;
      loopend = -1;
      }

   __gus_lock();

   sound = GUSFX_FindSound( ptr, length, loopstart, loopend );
   if ( sound == NULL )
      {
      sound = GUSFX_LoadSound( ptr, length, loopstart, loopend );
      if ( sound == NULL )
         {
         __gus_unlock();
         return GUSFX_Error;
         }
      }

   voice = GUSFX_AllocVoice( priority, &stolen, &stolenval );
   if ( voice == NULL )
      {
      __gus_unlock();
      GUSFX_SetErrorCode( GUSFX_NoVoices );
      return GUSFX_Error;
      }

   sound->last_used = ++GUSFX_UseCounter;

   voice->priority = priority;
   voice->callbackval = callbackval;
   voice->sound = sound;
   voice->paused = FALSE;
   voice->left = left;
   voice->right = right;
   voice->rate = GUSFX_PitchedRate( sound->rate, pitchoffset );
   GUSFX_Levels( voice );

   gus_do_voice_start( ( unsigned char )( voice - GUSFX_Voices ), sound->program,
      voice->rate, voice->volume, voice->pan );
   gus_do_flush();
   voice->started = gus.t1_ticks;
   handle = voice->handle;

   __gus_unlock();

   if ( stolen && GUSFX_CallBackFunc )
      {
      GUSFX_CallBackFunc( stolenval );
      }

   return handle;
   }


int GUSFX_IsPlayable
   (
   const char *ptr,
   unsigned int length
   )

   {
   return ( length >= 20 && !memcmp( ptr, "Creative Voice File\x1a", 20 ) ) ||
      ( length >= 12 && !memcmp( ptr, "RIFF", 4 ) && !memcmp( ptr + 8, "WAVE", 4 ) );
   }


int GUSFX_Play
   (
   char *ptr,
   unsigned int length,
   int loopstart,
   int loopend,
   int pitchoffset,
   int vol,
   int left,
   int right,
   int priority,
   unsigned int callbackval
   )

   {
   (void)vol;

   return GUSFX_Start( ptr, length, loopstart, loopend, pitchoffset,
      left, right, priority, callbackval );
   }


/* As MultiVoc's MV_Pan3D: the sides' levels from the pan table */
static void GUSFX_Angle
   (
   int angle,
   int distance,
   int *left,
   int *right
   )

   {
   int volume;

   if ( distance < 0 )
      {
      distance = -distance;
      angle   += NUM_PAN_POSITIONS / 2;
      }

   volume = MIX_VOLUME( distance );
   angle &= NUM_PAN_POSITIONS - 1;

   *left  = GUSFX_PanTable[ angle ][ volume ].left;
   *right = GUSFX_PanTable[ angle ][ volume ].right;
   }


int GUSFX_Play3D
   (
   char *ptr,
   unsigned int length,
   int loopstart,
   int loopend,
   int pitchoffset,
   int angle,
   int distance,
   int priority,
   unsigned int callbackval
   )

   {
   int left, right;

   GUSFX_Angle( angle, distance, &left, &right );

   return GUSFX_Start( ptr, length, loopstart, loopend, pitchoffset,
      left, right, priority, callbackval );
   }


/* The card told of a voice's new volume and pan, only what's changed */
static void GUSFX_Update
   (
   GUSVoice *voice
   )

   {
   unsigned short volume = voice->volume, pan = voice->pan;
   unsigned char v = ( unsigned char )( voice - GUSFX_Voices );

   GUSFX_Levels( voice );

   if ( voice->paused )
      {
      return;
      }

   if ( voice->volume != volume )
      {
      gus_do_voice_volume( v, voice->volume );
      }

   if ( voice->pan != pan )
      {
      gus_do_voice_pan( v, voice->pan );
      }

   gus_do_flush();
   }


int GUSFX_SetPan
   (
   int handle,
   int vol,
   int left,
   int right
   )

   {
   GUSVoice *voice;

   (void)vol;

   __gus_lock();

   voice = GUSFX_GetVoice( handle );
   if ( voice == NULL )
      {
      __gus_unlock();
      GUSFX_SetErrorCode( GUSFX_VoiceNotFound );
      return GUSFX_Warning;
      }

   voice->left = left;
   voice->right = right;
   GUSFX_Update( voice );

   __gus_unlock();

   return GUSFX_Ok;
   }


int GUSFX_Pan3D
   (
   int handle,
   int angle,
   int distance
   )

   {
   int left, right;

   GUSFX_Angle( angle, distance, &left, &right );

   return GUSFX_SetPan( handle, max( 0, 255 - distance ), left, right );
   }


int GUSFX_SetFrequency
   (
   int handle,
   int frequency
   )

   {
   GUSVoice *voice;

   __gus_lock();

   voice = GUSFX_GetVoice( handle );
   if ( voice == NULL )
      {
      __gus_unlock();
      GUSFX_SetErrorCode( GUSFX_VoiceNotFound );
      return GUSFX_Warning;
      }

   voice->rate = ( unsigned int )max( 0, frequency );
   if ( !voice->paused )
      {
      gus_do_voice_frequency( ( unsigned char )( voice - GUSFX_Voices ), voice->rate );
      gus_do_flush();
      }

   __gus_unlock();

   return GUSFX_Ok;
   }


int GUSFX_SetPitch
   (
   int handle,
   int pitchoffset
   )

   {
   GUSVoice *voice;
   int rate;

   __gus_lock();

   voice = GUSFX_GetVoice( handle );
   if ( voice == NULL )
      {
      __gus_unlock();
      GUSFX_SetErrorCode( GUSFX_VoiceNotFound );
      return GUSFX_Warning;
      }

   rate = ( int )GUSFX_PitchedRate( voice->sound->rate, pitchoffset );

   __gus_unlock();

   return GUSFX_SetFrequency( handle, rate );
   }


int GUSFX_GetFrequency
   (
   int handle,
   int *frequency
   )

   {
   GUSVoice *voice;

   __gus_lock();

   voice = GUSFX_GetVoice( handle );
   if ( voice == NULL )
      {
      __gus_unlock();
      GUSFX_SetErrorCode( GUSFX_VoiceNotFound );
      return GUSFX_Warning;
      }

   // As MultiVoc's MV_GetFrequency: the sound's own rate
   *frequency = ( int )voice->sound->rate;

   __gus_unlock();

   return GUSFX_Ok;
   }


int GUSFX_EndLooping
   (
   int handle
   )

   {
   GUSVoice *voice;

   __gus_lock();

   voice = GUSFX_GetVoice( handle );
   if ( voice == NULL )
      {
      __gus_unlock();
      GUSFX_SetErrorCode( GUSFX_VoiceNotFound );
      return GUSFX_Warning;
      }

   gus_do_voice_stop( ( unsigned char )( voice - GUSFX_Voices ), 1 );
   gus_do_flush();

   __gus_unlock();

   return GUSFX_Ok;
   }


/* Paused: still, and silent; then at its rate and volume again */
int GUSFX_PauseSound
   (
   int handle,
   int pauseon
   )

   {
   GUSVoice *voice;
   unsigned char v;

   __gus_lock();

   voice = GUSFX_GetVoice( handle );
   if ( voice == NULL )
      {
      __gus_unlock();
      GUSFX_SetErrorCode( GUSFX_VoiceNotFound );
      return GUSFX_Warning;
      }

   v = ( unsigned char )( voice - GUSFX_Voices );
   pauseon = pauseon != 0;
   if ( pauseon != voice->paused )
      {
      voice->paused = pauseon;
      gus_do_voice_volume( v, pauseon ? 0 : voice->volume );
      gus_do_voice_frequency( v, pauseon ? 0 : voice->rate );
      gus_do_flush();
      }

   __gus_unlock();

   return GUSFX_Ok;
   }


int GUSFX_SoundActive
   (
   int handle
   )

   {
   int active;

   __gus_lock();
   active = GUSFX_GetVoice( handle ) != NULL;
   __gus_unlock();

   return active;
   }


int GUSFX_SoundsPlaying
   (
   void
   )

   {
   int i, playing = 0;

   __gus_lock();
   for( i = 0; i < GUSFX_NumVoices; i++ )
      {
      if ( GUSFX_Voices[ i ].handle )
         {
         playing++;
         }
      }
   __gus_unlock();

   return playing;
   }


int GUSFX_VoiceAvailable
   (
   int priority
   )

   {
   int i, lowest = -1;

   __gus_lock();

   for( i = 0; i < GUSFX_NumVoices; i++ )
      {
      if ( !GUSFX_Voices[ i ].handle )
         {
         __gus_unlock();
         return TRUE;
         }

      if ( lowest < 0 || GUSFX_Voices[ i ].priority < GUSFX_Voices[ lowest ].priority )
         {
         lowest = i;
         }
      }

   i = lowest >= 0 && priority >= GUSFX_Voices[ lowest ].priority;

   __gus_unlock();

   return i;
   }


int GUSFX_StopSound
   (
   int handle
   )

   {
   GUSVoice *voice;
   unsigned int callbackval;

   __gus_lock();

   voice = GUSFX_GetVoice( handle );
   if ( voice == NULL )
      {
      __gus_unlock();
      GUSFX_SetErrorCode( GUSFX_VoiceNotFound );
      return GUSFX_Warning;
      }

   callbackval = voice->callbackval;
   GUSFX_StopVoice( voice );

   __gus_unlock();

   // As MultiVoc's MV_Kill
   if ( GUSFX_CallBackFunc )
      {
      GUSFX_CallBackFunc( callbackval );
      }

   return GUSFX_Ok;
   }


/* All but music, as MultiVoc's MV_KillAllVoices */
int GUSFX_StopAllSounds
   (
   void
   )

   {
   int i, handle;

   for( i = 0; i < GUSFX_NumVoices; i++ )
      {
      __gus_lock();
      handle = GUSFX_Voices[ i ].handle;
      if ( handle && GUSFX_Voices[ i ].priority >= FX_MUSIC_PRIORITY )
         {
         handle = 0;
         }
      __gus_unlock();

      if ( handle )
         {
         GUSFX_StopSound( handle );
         }
      }

   return GUSFX_Ok;
   }


void GUSFX_SetVolume
   (
   int volume
   )

   {
   int i;

   __gus_lock();

   GUSFX_TotalVolume = max( 0, min( volume, 255 ) );
   for( i = 0; i < GUSFX_NumVoices; i++ )
      {
      if ( GUSFX_Voices[ i ].handle )
         {
         GUSFX_Update( &GUSFX_Voices[ i ] );
         }
      }

   __gus_unlock();
   }


int GUSFX_GetVolume
   (
   void
   )

   {
   return GUSFX_TotalVolume;
   }


void GUSFX_SetReverseStereo
   (
   int setting
   )

   {
   GUSFX_SwapLeftRight = setting;
   }


int GUSFX_GetReverseStereo
   (
   void
   )

   {
   return GUSFX_SwapLeftRight;
   }


void GUSFX_SetCallBack
   (
   void ( *function )( unsigned int )
   )

   {
   __gus_lock();
   GUSFX_CallBackFunc = function;
   __gus_unlock();
   }


int GUSFX_Init
   (
   int numvoices
   )

   {
   if ( GUSFX_Installed )
      {
      GUSFX_Shutdown();
      }

   numvoices = max( 1, min( numvoices, MAX_VOICES ) );

   if ( gus_open( 0, QUEUE_SIZE, 0 ) < 0 )
      {
      GUSFX_SetErrorCode( GUSFX_NoCard );
      return GUSFX_Error;
      }

   GUSFX_CalcPanTable();
   memset( GUSFX_Voices, 0, sizeof( GUSFX_Voices ) );
   GUSFX_NumSounds = 0;
   GUSFX_NumVoices = numvoices;

   __gus_lock();
   // The card's fewest voices, 14, play at 44.1 kHz
   gus_reset( max( numvoices, 14 ), 0 );
   gus_do_tempo( TICKS_PER_SECOND );
   gus_timer_callback( GUSFX_Service );
   __gus_unlock();

   ASS_Message( "GUSFX_Init: %d voices at %u Hz, %u KB\n",
      numvoices, gus.freq, gus.ram );

   GUSFX_Installed = TRUE;

   return GUSFX_Ok;
   }


/* Every voice stopped, with its callback, as MultiVoc's MV_Shutdown stops
   them */
static void GUSFX_StopVoices
   (
   void
   )

   {
   int i, handle;

   for( i = 0; i < GUSFX_NumVoices; i++ )
      {
      __gus_lock();
      handle = GUSFX_Voices[ i ].handle;
      __gus_unlock();

      if ( handle )
         {
         GUSFX_StopSound( handle );
         }
      }
   }


/* The card's voices, the effects' first: the card reset to them, which
   stops every voice, so the effects' are stopped first */
static void GUSFX_SetCardVoices
   (
   int voices
   )

   {
   GUSFX_StopVoices();

   __gus_lock();
   gus_reset( max( voices, 14 ), 0 );
   __gus_unlock();

   ASS_Message( "GUSFX: %d voices at %u Hz\n", gus.voices, gus.freq );
   }


int GUSFX_ShareCard
   (
   int most,
   int *first,
   void ( *closing )( void )
   )

   {
   int voices;

   if ( !GUSFX_Installed || GUSFX_SharedClosing )
      {
      return 0;
      }

   voices = min( most, MAX_VOICES - GUSFX_NumVoices );
   if ( voices < 1 )
      {
      return 0;
      }

   GUSFX_SetCardVoices( GUSFX_NumVoices + voices );
   GUSFX_SharedClosing = closing;
   *first = GUSFX_NumVoices;

   return voices;
   }


void GUSFX_UnshareCard
   (
   void
   )

   {
   if ( !GUSFX_SharedClosing )
      {
      return;
      }

   GUSFX_SharedClosing = NULL;
   GUSFX_SetCardVoices( GUSFX_NumVoices );
   }


int GUSFX_Shutdown
   (
   void
   )

   {
   void ( *closing )( void );

   if ( !GUSFX_Installed )
      {
      return GUSFX_Ok;
      }

   // The music off the card first, if it shares it
   closing = GUSFX_SharedClosing;
   GUSFX_SharedClosing = NULL;
   if ( closing )
      {
      closing();
      }

   GUSFX_StopVoices();

   __gus_lock();
   gus_timer_callback( NULL );
   __gus_unlock();

   gus_close( 0 );

   GUSFX_NumSounds = 0;
   GUSFX_Installed = FALSE;

   return GUSFX_Ok;
   }
