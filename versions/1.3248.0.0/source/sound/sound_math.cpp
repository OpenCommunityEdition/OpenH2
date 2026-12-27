#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "sound/sound_math.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_math.cpp"

/* ---------- prototypes */

void calculate_positional_speaker_gain_internal(real_vector3d const *localized_and_normalized_sound_position, c_static_array<real, k_number_of_positional_speakers_plus_center> *out_speaker_gains, bool use_linear_speaker_gain, long speaker_count);

/* ---------- globals */

static real_vector3d const k_speaker_positions[k_number_of_positional_speakers_plus_center] =
{
	{ 0.70710677f, 0.70710677f, 0.0f },
	{ 0.70710677f, -0.70710677f, 0.0f },
	{ -0.70710677f, 0.70710677f, 0.0f },
	{ -0.70710677f, -0.70710677f, 0.0f },
	{ 0.70710677f, 0.0f, 0.0f }
};

/* ---------- public code */

real calculate_individual_positional_speaker_gain(real_vector3d const *localized_and_normalized_sound_position, e_sound_speaker speaker_index, bool use_linear_speaker_gain)
{
	real speaker_factor = 0.0f;

	match_assert(THIS_FILE, 31, IN_RANGE(speaker_index, 0, k_number_of_positional_speakers_plus_center-1));

	if (IN_RANGE(speaker_index, 0, k_number_of_positional_speakers_plus_center - 1))
	{
		real const k_spatialization_alpha = 0.2f;
		real_vector3d speaker_normal;

		if (use_linear_speaker_gain)
		{
			speaker_normal.i = (localized_and_normalized_sound_position->i - k_speaker_positions[speaker_index].i) / 2.0f;
			speaker_normal.j = (localized_and_normalized_sound_position->j - k_speaker_positions[speaker_index].j) / 2.0f;
			speaker_normal.k = (localized_and_normalized_sound_position->k - k_speaker_positions[speaker_index].k) / 2.0f;
			speaker_factor = magnitude_squared3d(&speaker_normal);
			speaker_factor = PIN(speaker_factor, 0.0f, 1.0f);
		}
		else
		{
			speaker_normal.i = localized_and_normalized_sound_position->i - k_speaker_positions[speaker_index].i;
			speaker_normal.j = localized_and_normalized_sound_position->j - k_speaker_positions[speaker_index].j;
			speaker_normal.k = localized_and_normalized_sound_position->k - k_speaker_positions[speaker_index].k;
			speaker_factor = magnitude3d(&speaker_normal);
			speaker_factor = 1.0f - expf(-power(2.0f, speaker_factor) * k_spatialization_alpha);
		}
	}

	return 1.0f - speaker_factor;
}

void calculate_positional_speaker_gain(real_vector3d const *localized_and_normalized_sound_position, c_static_array<real, k_number_of_positional_speakers> *out_speaker_gains, bool use_linear_speaker_gain)
{
	c_static_array<real, k_number_of_positional_speakers_plus_center> temp_gain;

	match_assert(THIS_FILE, 68, localized_and_normalized_sound_position);
	match_assert(THIS_FILE, 69, out_speaker_gains);

	calculate_positional_speaker_gain_internal(localized_and_normalized_sound_position, &temp_gain, use_linear_speaker_gain, k_number_of_positional_speakers);
	(*out_speaker_gains)[_speaker_front_left] = temp_gain[_speaker_front_left];
	(*out_speaker_gains)[_speaker_front_right] = temp_gain[_speaker_front_right];
	(*out_speaker_gains)[_speaker_back_left] = temp_gain[_speaker_back_left];
	(*out_speaker_gains)[_speaker_back_right] = temp_gain[_speaker_back_right];
}

void calculate_positional_plus_center_speaker_gain(real_vector3d const *localized_and_normalized_sound_position, c_static_array<real, k_number_of_positional_speakers_plus_center> *out_speaker_gains, bool use_linear_speaker_gain)
{
	match_assert(THIS_FILE, 86, localized_and_normalized_sound_position);
	match_assert(THIS_FILE, 87, out_speaker_gains);

	calculate_positional_speaker_gain_internal(localized_and_normalized_sound_position, out_speaker_gains, use_linear_speaker_gain, k_number_of_positional_speakers_plus_center);
}

real calculate_distance_attenuation(real minimum_distance, real maximum_distance, real distance)
{
	real linear_attenuation = normalize_and_clamp_linear(maximum_distance, minimum_distance, distance, false);
	real rolloff_factor;

	match_assert(THIS_FILE, 105, MAX(minimum_distance,distance) != 0);
	rolloff_factor = minimum_distance / MAX(minimum_distance, distance);

	return rolloff_factor * linear_attenuation;
}

void calculate_positional_speaker_gain_internal(real_vector3d const *localized_and_normalized_sound_position, c_static_array<real, k_number_of_positional_speakers_plus_center> *out_speaker_gains, bool use_linear_speaker_gain, long speaker_count)
{
	match_assert(THIS_FILE, 119, localized_and_normalized_sound_position);
	match_assert(THIS_FILE, 120, out_speaker_gains);
	match_assert(THIS_FILE, 121, speaker_count <= NUMBEROF(k_speaker_positions));

	for (long speaker_index = 0; speaker_index < speaker_count; speaker_index++)
	{
		(*out_speaker_gains)[speaker_index] = calculate_individual_positional_speaker_gain(localized_and_normalized_sound_position, (e_sound_speaker)speaker_index, use_linear_speaker_gain);
	}
}
