#ifndef __SOUND_MATH_H__
#define __SOUND_MATH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_sound_speaker
{
	_speaker_front_left = 0,
	_speaker_front_right,
	_speaker_back_left,
	_speaker_back_right,
	k_number_of_positional_speakers,

	_speaker_center = k_number_of_positional_speakers,
	k_number_of_positional_speakers_plus_center
};

/* ---------- prototypes */

real calculate_individual_positional_speaker_gain(real_vector3d const *localized_and_normalized_sound_position, e_sound_speaker speaker_index, bool use_linear_speaker_gain);
void calculate_positional_speaker_gain(real_vector3d const *localized_and_normalized_sound_position, c_static_array<real, k_number_of_positional_speakers> *out_speaker_gains, bool use_linear_speaker_gain);
void calculate_positional_plus_center_speaker_gain(real_vector3d const *localized_and_normalized_sound_position, c_static_array<real, k_number_of_positional_speakers_plus_center> *out_speaker_gains, bool use_linear_speaker_gain);
real calculate_distance_attenuation(real minimum_distance, real maximum_distance, real distance);

#endif // __SOUND_MATH_H__
