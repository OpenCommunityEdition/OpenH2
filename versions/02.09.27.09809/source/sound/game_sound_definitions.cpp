/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "sound/game_sound_definitions.h"
#ifdef TAG_BUILD
#include "tag_files/tag_groups.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\sound\\game_sound_definitions.cpp"

/* ---------- globals */

#ifdef TAG_BUILD

GLOBAL_TAG_STRUCT(sound_playback_parameter_definition, 'spl1', "", sizeof(s_sound_playback_parameter))
{
	{ _field_real_bounds, "scale bounds" },
	{ _field_real_bounds, "random base and variance" },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- public code */

real real_decibels_to_gain(real_decibel gain_db)
{
	return power_10(pin_gain_db(gain_db).to_real() / 20.0f);
}

real_decibel convert_real_to_decibels_direct(real gain_in_decibels)
{
	real_decibel db;

	db.db = gain_in_decibels;

	return db;
}

real_decibel pin_gain_db(real_decibel gain_db)
{
	return PIN(gain_db, k_minimum_sound_gain_db, k_maximum_sound_gain_db);
}

real_decibel real_decibel_interpolate(e_sound_gain_scale_type scale_type, real_decibel start_gain, real_decibel end_gain, real t)
{
	real_decibel scaled_gain_db = end_gain;

	switch (scale_type)
	{
	case _sound_gain_scale_linear:
		scaled_gain_db.db = interpolate_linear(start_gain.to_real(), end_gain.to_real(), t);
		break;

	case _sound_gain_scale_power:
	{
		real start_amplitude = real_decibels_to_gain(start_gain);
		real end_amplitude = real_decibels_to_gain(end_gain);
		real scale = start_amplitude < end_amplitude ? square_root(t) : 1.0f - square_root(1.0f - t);
		real gain = interpolate_linear(start_amplitude, end_amplitude, scale);

		scaled_gain_db = real_gain_to_decibels(gain);
		break;
	}

	case _sound_gain_scale_intensity:
	{
		real start_amplitude = real_decibels_to_gain(start_gain);
		real end_amplitude = real_decibels_to_gain(end_gain);
		real gain = interpolate_linear(start_amplitude, end_amplitude, t);

		scaled_gain_db = real_gain_to_decibels(gain);
		break;
	}

	case _sound_gain_scale_ease_in_out:
	{
		real start_amplitude = real_decibels_to_gain(start_gain);
		real end_amplitude = real_decibels_to_gain(end_gain);
		real gain = interpolate_linear(start_amplitude, end_amplitude, ease_in_ease_out(t));

		scaled_gain_db = real_gain_to_decibels(gain);
		break;
	}

	default:
		match_halt(THIS_FILE, 81);
		break;
	}

	return scaled_gain_db;
}

real_decibel scale_real_decibel(e_sound_gain_scale_type scale_type, real_decibel gain_db, real scale)
{
	scale = PIN(scale, 0.0f, 1.0f);

	return real_decibel_interpolate(scale_type, k_minimum_sound_gain_db, gain_db, scale);
}

real_decibel real_decibel_difference(real_decibel start, real_decibel end)
{
	real_decibel difference = end;

	difference.db -= start.db;

	return difference;
}

real_decibel real_gain_to_decibels(real gain)
{
	real_decibel gain_db;
	real true_gain = PIN(gain, 0.0f, 1.0f);
	real decibels;

	if (gain > 0.0f)
	{
		decibels = 20.0f * log10(true_gain);
		decibels = PIN(decibels, k_minimum_sound_gain_db.to_real(), k_maximum_sound_gain_db.to_real());
	}
	else
	{
		decibels = k_minimum_sound_gain_db.to_real();
	}

	gain_db.db = decibels;

	return pin_gain_db(gain_db);
}

real sound_playback_parameter_get_value(s_sound_playback_parameter const *parameter, unsigned long *in_out_random_seed, real scale)
{
	match_assert(THIS_FILE, 131, parameter);
	match_assert(THIS_FILE, 132, in_out_random_seed);

	real scale_value = interpolate_linear(parameter->scale_lower_bound, parameter->scale_upper_bound, scale);
	real random_value = parameter->random_base + (_real_random_range(in_out_random_seed, NULL, THIS_FILE, 135, -parameter->random_variance, parameter->random_variance));

	return scale_value + random_value;
}
