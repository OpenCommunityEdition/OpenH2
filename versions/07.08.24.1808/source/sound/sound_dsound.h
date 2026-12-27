#ifndef __SOUND_DSOUND_H__
#define __SOUND_DSOUND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "math/real_math.h"
#include "sound/game_sound_definitions.h"

/* ---------- constants */

/* limits of the Xbox, which DirectSound for Windows does not have */
#ifndef DSBVOLUME_HW_MIN
#define DSBVOLUME_HW_MIN -6400
#endif
#ifndef DSBPITCH_MIN
#define DSBPITCH_MIN -32767
#define DSBPITCH_MAX 8191
#endif

/* ---------- macros */

#define SOUND_DSOUND_H "e:\\h2v\\main\\source\\sound\\sound_dsound.h"

/* ---------- inline code */

inline long dsound_volume_from_gain(real gain, long maximum)
{
	long volume;

	match_assert(SOUND_DSOUND_H, 51, gain>=0.f && gain<=1.f);

	if (gain == 0.0f)
	{
		volume = DSBVOLUME_HW_MIN;
	}
	else
	{
		volume = (long)(2000.0f * log10(gain) + maximum);
		volume = PIN(volume, DSBVOLUME_HW_MIN, maximum);
	}

	return volume;
}

inline real_decibel dsound_volume_from_gain_db(long volume)
{
	return convert_real_to_decibels_direct(volume / 100.0f);
}

inline long dsound_volume_from_gain_db(real_decibel gain_db, long maximum)
{
	match_assert(SOUND_DSOUND_H, 76, gain_db<=dsound_volume_from_gain_db(maximum));

	real scale = normalize_and_clamp_linear(k_minimum_sound_gain_db.to_real(), dsound_volume_from_gain_db(maximum).to_real(), gain_db.to_real(), true);

	return (long)interpolate_linear(DSBVOLUME_HW_MIN, (real)maximum, scale);
}

inline long dsound_volume_from_gain_db_default(real_decibel gain_db)
{
	return dsound_volume_from_gain_db(gain_db, DSBVOLUME_MAX);
}

inline long dsound_pitch_from_pitch_cents(real pitch_in_cents, long base_pitch)
{
	return (long)PIN(pitch_in_cents * 4096.0f / 1200.0f + base_pitch, DSBPITCH_MIN, DSBPITCH_MAX);
}

inline long dsound_obstruction_from_obstruction(real obstruction)
{
	return dsound_volume_from_gain(1.0f - obstruction, DSBVOLUME_MAX);
}

inline long dsound_occlusion_from_occlusion(real occlusion)
{
	return dsound_volume_from_gain(1.0f - occlusion, DSBVOLUME_MAX);
}

#endif // __SOUND_DSOUND_H__
