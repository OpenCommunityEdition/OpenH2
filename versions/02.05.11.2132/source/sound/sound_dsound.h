#ifndef __SOUND_DSOUND_H__
#define __SOUND_DSOUND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries_platform.h"
#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

#define SOUND_DSOUND_H "..\\..\\source\\sound\\sound_dsound.h"

/* ---------- inline code */

inline long dsound_volume_from_gain(real gain, long maximum_volume)
{
	long volume;

	match_assert(SOUND_DSOUND_H, 43, gain>=0.f && gain<=1.f);

	if (gain == 0.0f)
	{
		volume = DSBVOLUME_MIN;
	}
	else
	{
		volume = (long)(log10(gain) * 2000.0f + maximum_volume);
		volume = PIN(volume, DSBVOLUME_MIN, maximum_volume);
	}

	return volume;
}

inline unsigned long dsound_frequency_from_pitch(long samples_per_second, real pitch)
{
	match_assert(SOUND_DSOUND_H, 62, samples_per_second==22050 || samples_per_second==44100);

	return (unsigned long)PIN(samples_per_second * pitch, DSBFREQUENCY_MIN, DSBFREQUENCY_MAX);
}

inline long dsound_angle_from_angle(real angle)
{
	return (long)(angle * 57.29578f);
}

inline long dsound_occlusion_from_occlusion(real occlusion)
{
	return dsound_volume_from_gain(1.0f - occlusion, 0);
}

inline long dsound_obstruction_from_obstruction(real obstruction)
{
	return dsound_volume_from_gain(1.0f - obstruction, 0);
}

#endif // __SOUND_DSOUND_H__
