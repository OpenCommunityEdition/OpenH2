#ifndef __PLATFORM_SOUND_H__
#define __PLATFORM_SOUND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "sound/game_sound_definitions.h"
#include "sound/sound_math.h"
#include "sound/sound_preferences.h"

/* ---------- constants */

enum e_platform_sound_source_state
{
	_sound_source_idle = 0,
	_sound_source_stopping,
	_sound_source_playing,
	_sound_source_full,
	k_number_of_sound_source_states,

	k_needs_packet_states = FLAG(_sound_source_playing) | FLAG(_sound_source_full)
};

enum e_platform_sound_source_bit
{
	_platform_sound_source_suppress_default_output_bit = 0,
	_platform_sound_source_use_center_channel_bit,
	_platform_sound_source_suppress_global_effects_bit,
	_platform_sound_source_bypass_global_effects_bit,
	_platform_sound_source_ambient_mix_bit,
	_platform_sound_source_override_speaker_output_bit,
	_platform_sound_source_ignore_stereo_headroom_bit,
	k_number_of_platform_sound_source_flags
};

enum e_sound_speaker_encoding
{
	_sound_effect_none = 0,
	_sound_output_front_speakers,
	_sound_output_rear_speakers,
	_sound_output_center_speakers,
	k_number_of_platform_sound_effects
};

enum
{
	_platform_sound_voice_underwater_bit = 0,
	_platform_sound_voice_override_rolloff_bit,
	k_number_of_platform_sound_voice_flags
};

/* ---------- forward declarations */

struct sound_environment;

/* ---------- types */

struct s_platform_sound_source_properties
{
	long listener_index;
	long sample_rate;                                /* e_sound_sample_rate */
	real pitch_in_cents;
	real_decibel gain_db;
	short sound_class_index;
	short override_speaker_index;
	real_decibel reverb_gain_db;
	real_decibel first_person_gain_db;
	real_decibel left_stereo_mix_db;
	real_decibel right_stereo_mix_db;
	short output_3d_channel_index;
	real_decibel output_3d_gain_db;
	long hardware_synch_id;
	c_flags<e_platform_sound_source_bit, unsigned long, k_number_of_platform_sound_source_flags> flags;
	unsigned short effect_type;
	c_static_array<real_decibel, k_number_of_positional_speakers> override_speaker_gain_db;
};

/* The sources are sorted by state, and the indices of each type of source are in a row. */
struct s_platform_sound_status
{
	c_static_flags<128> sources_by_state[k_number_of_sound_source_states];
	c_static_array<long, k_number_of_sound_channel_source_types> source_first_indices;
	c_static_array<long, k_number_of_sound_channel_source_types> source_last_indices;
	c_static_flags<64> available_voices;
};

struct s_platform_sound_listener_reverb
{
	sound_environment const *reverb_settings;
	s_sound_azimuth_image azimuth_image;
	real gain;
};

struct platform_sound_listener_properties
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d translational_velocity;
	long reverb_count;
	s_platform_sound_listener_reverb const *reverbs;
};

struct s_platform_sound_voice_update_definition
{
	unsigned long flags;
	real_point3d position;
	real occlusion;
	real obstruction;
	real_decibel reverb_gain_db;
	real occlusion_interpolation_speed;
	real obstruction_interpolation_speed;
};

#endif // __PLATFORM_SOUND_H__
