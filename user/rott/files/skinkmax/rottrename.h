/* Taradino's own FX_ and MUSIC_ functions (rott/fx_man.h, rott/music.h),
 * renamed ROTT_..., so they don't take the names of jfaudiolib's, a
 * different interface by the same names, which the glue (fx_skinkmax.c,
 * music_skinkmax.c) calls in the shared library. Included first in each of
 * the game's files and the glue's. */

#ifndef SKINKMAX_ROTTRENAME_H
#define SKINKMAX_ROTTRENAME_H

#define FX_AllSoundsRTP ROTT_FX_AllSoundsRTP
#define FX_ErrorString ROTT_FX_ErrorString
#define FX_GetReverseStereo ROTT_FX_GetReverseStereo
#define FX_Init ROTT_FX_Init
#define FX_Pan3D ROTT_FX_Pan3D
#define FX_Play ROTT_FX_Play
#define FX_SetCallBack ROTT_FX_SetCallBack
#define FX_SetPan ROTT_FX_SetPan
#define FX_SetPitch ROTT_FX_SetPitch
#define FX_SetReverb ROTT_FX_SetReverb
#define FX_SetReverseStereo ROTT_FX_SetReverseStereo
#define FX_SetupCard ROTT_FX_SetupCard
#define FX_SetVolume ROTT_FX_SetVolume
#define FX_SetXY ROTT_FX_SetXY
#define FX_Shutdown ROTT_FX_Shutdown
#define FX_SoundActive ROTT_FX_SoundActive
#define FX_StartDemandFeedPlayback ROTT_FX_StartDemandFeedPlayback
#define FX_StartRecording ROTT_FX_StartRecording
#define FX_StopAllSounds ROTT_FX_StopAllSounds
#define FX_StopRecord ROTT_FX_StopRecord
#define FX_StopSound ROTT_FX_StopSound
#define FX_VoiceAvailable ROTT_FX_VoiceAvailable
#define MUSIC_Continue ROTT_MUSIC_Continue
#define MUSIC_FadeActive ROTT_MUSIC_FadeActive
#define MUSIC_FadeVolume ROTT_MUSIC_FadeVolume
#define MUSIC_GetSongPosition ROTT_MUSIC_GetSongPosition
#define MUSIC_Init ROTT_MUSIC_Init
#define MUSIC_Pause ROTT_MUSIC_Pause
#define MUSIC_PlaySong ROTT_MUSIC_PlaySong
#define MUSIC_SetSongTime ROTT_MUSIC_SetSongTime
#define MUSIC_SetVolume ROTT_MUSIC_SetVolume
#define MUSIC_Shutdown ROTT_MUSIC_Shutdown
#define MUSIC_SongPlaying ROTT_MUSIC_SongPlaying
#define MUSIC_StopSong ROTT_MUSIC_StopSong

#endif
