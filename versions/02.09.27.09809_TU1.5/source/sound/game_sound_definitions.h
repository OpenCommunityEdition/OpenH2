#ifndef __GAME_SOUND_DEFINITIONS_H__
#define __GAME_SOUND_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum e_sound_sample_rate
{
	_sound_sample_rate_22k = 0,
	_sound_sample_rate_44k,
	_sound_sample_rate_32k,
	NUMBER_OF_SOUND_SAMPLE_RATES
};

enum e_sound_volume_type
{
	_sound_volume_sphere = 0,
	_sound_volume_cylinder,
	k_number_of_sound_volume_types
};

enum e_sound_gain_scale_type
{
	_sound_gain_scale_linear = 0,
	_sound_gain_scale_intensity,
	_sound_gain_scale_power,
	_sound_gain_scale_ease_in_out,
	k_number_of_sound_gain_scale_types
};

/* ---------- types */

struct real_decibel
{
	real_decibel operator+(real_decibel const &other) const
	{
		real_decibel result = *this;

		return result += other;
	}

	real_decibel &operator+=(real_decibel const &other)
	{
		db += other.db;

		return *this;
	}

	bool operator<(real_decibel const &other) const
	{
		return db < other.db;
	}

	bool operator<=(real_decibel const &other) const
	{
		return db <= other.db;
	}

	bool operator>(real_decibel const &other) const
	{
		return db > other.db;
	}

	bool operator==(real_decibel const &other) const
	{
		return db == other.db;
	}

	real to_real() const
	{
		return db;
	}

	real db;
};

static real_decibel const k_maximum_sound_gain_db = { 0.0f };
static real_decibel const k_minimum_sound_gain_db = { -64.0f };
static real_decibel const k_half_power_sound_gain_db = { -3.0f };
static real_decibel const k_half_amplitude_sound_gain_db = { -6.0206f };
static real_decibel const k_unity_sound_gain_db = { 0.0f };
static real const k_ln2_gain = 0.6931472f;
static real const k_ln10_gain = 2.3025851f;

struct s_sound_playback_parameter
{
	real scale_lower_bound;
	real scale_upper_bound;
	real random_base;
	real random_variance;
};

struct s_sound_stereo_mix_definition
{
	real_decibel left_stereo_mix;
	real_decibel right_stereo_mix;
};

struct s_sound_surround_mix_definition
{
	real_decibel front_surround_mix;
	real_decibel rear_surround_mix;
};

struct s_sound_center_mix_definition
{
	real_decibel front_speaker_gain_db;
	real_decibel center_speaker_gain_db;
};

struct s_sound_global_environment_parameters
{
	real direct_gain;
	real direct_hf_gain;
	real reverb_gain;
	real reverb_hf_gain;
	long speaker_filter_frequency;
	real speaker_filter_gain;
};

struct s_sound_global_mix_configuration
{
	real_decibel mono_unspatialized_attenuation_db;
	real_decibel stereo_to_3d_attenuation_db;
	real_decibel surround_to_stereo_attenuation_db;
	s_sound_center_mix_definition surround_center_mix;
	s_sound_center_mix_definition stereo_center_mix;
	real_decibel stereo_unspatialized_attenuation_db;
	real game_fade_delay;
	real game_fade_out_time;
	real game_fade_in_time;
	real game_music_fade_out_time;
};

struct s_sound_azimuth_image
{
	real start_angle;
	real end_angle;
	real pitch_factor;
	real gain_fraction;
};

/* ---------- prototypes */

real real_decibels_to_gain(real_decibel gain_db);
real_decibel convert_real_to_decibels_direct(real gain_in_decibels);
real_decibel pin_gain_db(real_decibel gain_db);
real_decibel real_decibel_interpolate(e_sound_gain_scale_type scale_type, real_decibel start_gain, real_decibel end_gain, real t);
real_decibel scale_real_decibel(e_sound_gain_scale_type scale_type, real_decibel gain_db, real scale);
real_decibel real_decibel_difference(real_decibel start, real_decibel end);
real_decibel real_gain_to_decibels(real gain);
real sound_playback_parameter_get_value(s_sound_playback_parameter const *parameter, unsigned long *in_out_random_seed, real scale);

/* ---------- inline code */

inline real power_2(real exponent)
{
	return expf(exponent * k_ln2_gain);
}

inline real power_10(real exponent)
{
	return expf(exponent * k_ln10_gain);
}

#endif // __GAME_SOUND_DEFINITIONS_H__
