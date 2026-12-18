#pragma once
#include "soundio_imp.h"

/*
** Skink Max's sound (soundio_skinkmax.cpp) beyond soundio_imp.h's: a
** sample held where it is and let go again, as OpenAL's alSourcePause and
** alSourcePlay, for the movies' sound (vqaaudio_skinkmax.cpp)
*/
void SoundImp_Pause_Sample(SampleTrackerTypeImp* st, bool paused);
