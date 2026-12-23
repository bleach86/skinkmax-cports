/*
 * Sound effects on Skink Max's GUS (/dev/gus): FX_MAN's calls, which
 * fx_man.c hands to these when the card opened. See fx_gus.c.
 */

#ifndef __FX_GUS_H
#define __FX_GUS_H

enum GUSFX_Errors
   {
   GUSFX_Warning = -2,
   GUSFX_Error = -1,
   GUSFX_Ok = 0,
   GUSFX_NoCard,
   GUSFX_NoVoices,
   GUSFX_NoMemory,
   GUSFX_VoiceNotFound,
   GUSFX_InvalidFile,
   GUSFX_Unsupported,
   };

extern int GUSFX_ErrorCode;

const char *GUSFX_ErrorString( int ErrorNumber );
int  GUSFX_Init( int numvoices );
int  GUSFX_Shutdown( void );
void GUSFX_SetCallBack( void ( *function )( unsigned int ) );
void GUSFX_SetVolume( int volume );
int  GUSFX_GetVolume( void );
void GUSFX_SetReverseStereo( int setting );
int  GUSFX_GetReverseStereo( void );

int GUSFX_VoiceAvailable( int priority );
int GUSFX_EndLooping( int handle );
int GUSFX_SetPan( int handle, int vol, int left, int right );
int GUSFX_SetPitch( int handle, int pitchoffset );
int GUSFX_SetFrequency( int handle, int frequency );
int GUSFX_GetFrequency( int handle, int *frequency );
int GUSFX_Pan3D( int handle, int angle, int distance );
int GUSFX_SoundActive( int handle );
int GUSFX_SoundsPlaying( void );
int GUSFX_StopSound( int handle );
int GUSFX_PauseSound( int handle, int pauseon );
int GUSFX_StopAllSounds( void );

/* VOC or WAV files, which the others are told apart from */
int GUSFX_IsPlayable( const char *ptr, unsigned int length );
int GUSFX_Play( char *ptr, unsigned int length, int loopstart, int loopend,
       int pitchoffset, int vol, int left, int right, int priority,
       unsigned int callbackval );
int GUSFX_Play3D( char *ptr, unsigned int length, int loopstart, int loopend,
       int pitchoffset, int angle, int distance, int priority,
       unsigned int callbackval );

/* The music's voices beside the effects': up to most of those past the
   effects', 32 at most in all, from *first; how many, or 0 if the effects
   aren't on the card or it's shared already. The card is reset to them,
   which stops the effects playing. closing is called as the effects shut
   down, before the card closes; GUSFX_UnshareCard gives the voices back */
int  GUSFX_ShareCard( int most, int *first, void ( *closing )( void ) );
void GUSFX_UnshareCard( void );

#endif
