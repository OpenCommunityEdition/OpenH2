#ifndef __SOUND_MANAGER_INTERNALS_H__
#define __SOUND_MANAGER_INTERNALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/data.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "math/random_math.h"
#include "sound/platform_sound.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#include "sound/sound_preferences.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

enum
{
	MAXIMUM_SOUNDS_PER_MAP = 384,
	k_sound_transition_time = 1000
};

enum
{
	_sound_impulse = 0,
	_sound_start_track,
	_sound_loop_track,
	_sound_stopping_track,
	_sound_stop_track,
	NUMBER_OF_SOUND_TYPES,

	k_sound_type_impulse_flags = FLAG(_sound_impulse),
	k_sound_type_loop_flags = FLAG(_sound_start_track) | FLAG(_sound_loop_track) | FLAG(_sound_stopping_track) | FLAG(_sound_stop_track)
};

enum e_sound_fade_mode
{
	_sound_fade_mode_linear = 0,
	_sound_fade_mode_crossfade,
	NUMBER_OF_SOUND_FADE_MODES
};

/* ---------- macros */

#define sound_get(index) (DATUM_GET(g_sound_data, index, sound_datum))

#define SOUND_MANAGER_INTERNALS_H "..\\..\\source\\sound\\sound_manager_internals.h"

#define sound_get_playing_permutation(sound) sound_pitch_range_get_permutation(sound_definition_get_pitch_range(sound_definition_get((sound)->definition_index), (sound)->pitch_range_index), (sound)->permutation_index)

/* World units per second, and milliseconds per world unit. */
static real const k_speed_of_sound = 340.0f / 3.048f;
static real oo_speed_of_sound = 1.0f / k_speed_of_sound * 1000.0f;

/* ---------- types */

/* sound_data */
struct sound_datum
{
	short identifier;
	char type;
	char controller_synch_id;
	c_sound_datum_flags flags;
	unsigned short playback_flags;
	long playback_designator;
	long definition_index;
	long source_identifier;
	s_sound_tracker const *tracker;
	s_sound_source source;
	byte track_data[MAXIMUM_SOUND_CALLBACK_DATA];
	long start_time;
	real pitch;
	real_decibel gain_db;
	unsigned long random_seed;
	char pitch_range_index;
	char permutation_index;
	short chunk_index;
	char promotion_rule_index;
	char listener_index;
	c_enum<char, short, 0, MAXIMUM_SOUND_VOICES> override_voice_index;
	char override_speaker_index;
	long playback_controller_index;
	short playing_channel_index;
	short fade_mode;
	real_decibel fade_db_reference;
	long fade_lower_time;
	long fade_upper_time;
};

struct sound_channel_datum
{
	long sound_index;
	long managed_voice_index;
	c_enum<e_sound_channel_type, char, 0, k_number_of_sound_channel_source_types> type_index;
	bool paused;
	c_sound_playback_flags output_flags;
	c_sound_playback_flags last_update_output_flags;
	short hardware_source_index;
	short hardware_voice_index;
	real estimated_elapsed_seconds;
	long transition_start_tick;
	short playing_chunk_index;
	short queued_chunk_index;
	s_cache_file_sound_permutation *playing_permutation;
	s_cache_file_sound_permutation *queued_permutation;
};

struct sound_channel_summary
{
	short like_definition_count;
	short like_definition_channels[16];
	short maximum_instance_count;
	bool like_source_any_other_sound_started_playing_this_tick;
	short like_source_count;
	short like_source_channels[16];
	short maximum_source_instance_count;
};

struct s_sound_channel_properties
{
	s_platform_sound_source_properties source;
	s_platform_sound_playback_submit_parameters playback;
	s_platform_sound_low_frequency_output_definition low_frequency_output;
};

struct s_sound_manager_globals
{
	s_platform_sound_status platform_sound_status;
	c_static_flags<MAXIMUM_SOUND_SOURCES> used_sources;
	c_static_flags<MAXIMUM_SOUND_VOICES> used_voices;
	bool fully_initialized;
	bool active;
	bool game_active;
	bool paused;
	bool idling;
	bool recursion_lock;
	bool sound_completed_frame;
	byte flip_flop;
	unsigned long system_render_time;
	long render_time;
	s_sound_listener listeners[k_number_of_sound_manager_listeners];
	c_static_array<s_sound_manager_reverb, k_number_of_simultaneous_sound_environments> active_reverbs;
	real seconds_elapsed;
	real game_fade_scale;
	long game_fade_timer;
	real game_fade_delay;
	real game_fade_out_time;
	real game_fade_in_time;
	e_sound_class_ducker active_ducker_type;
	real active_ducker_time;
	e_sound_class_ducker last_ducker_type;
	real last_ducker_inactive_time;
	short channel_count;
	short voice_count;
};

/* ---------- prototypes */

bool sound_track_and_update(long sound_index, s_sound_tracker const *tracker, c_sound_datum_flags *out_sound_flags);
inline real sound_source_dequantize_cone_angle(unsigned short angle);
inline real sound_source_get_minimum_distance(s_sound_source const *source, long sound_definition_index);
inline real sound_source_get_maximum_distance(s_sound_source const *source, long sound_definition_index);
inline real looping_sound_source_get_maximum_distance(s_sound_source const *source, long looping_sound_definition_index);
inline real sound_source_get_inner_cone_angle(s_sound_source const *source, long sound_definition_index);
inline real sound_source_get_outer_cone_angle(s_sound_source const *source, long sound_definition_index);
inline real_decibel sound_source_get_outer_cone_gain_db(s_sound_source const *source, long sound_definition_index);
inline bool sound_source_has_directional_attenuation(s_sound_source const *source, long sound_definition_index);
inline real_decibel sound_pitch_range_map_gain_db(s_cache_file_sound_definition const *sound, s_cache_file_sound_pitch_range const *range, real pitch);
inline real sound_scale_value(real base, real scale, s_sound_parameter_range_shorts const *range);
inline real sound_scale_value(real base, real scale, s_sound_parameter_range const *range);
inline real sound_source_get_effect_scale(s_sound_source const *source, real rolloff_factor);
inline real sound_definition_map_pitch(s_cache_file_sound_definition const *sound, real pitch, real scale);
inline real_decibel sound_definition_map_gain_db(s_cache_file_sound_definition const *sound, real_decibel gain_db, real scale);
inline real sound_definition_skip_fraction(s_cache_file_sound_definition const *sound, real scale);
inline real_decibel sound_definition_random_gain_db(s_cache_file_sound_definition const *sound);
inline real sound_definition_random_pitch_deterministic(s_cache_file_sound_definition const *sound, unsigned long *random_seed);
inline real sound_definition_random_pitch(s_cache_file_sound_definition const *sound);

/* ---------- globals */

extern s_data_array *g_sound_data;
extern s_sound_manager_globals *g_sound_manager_globals;
extern sound_channel_datum *g_sound_channels;

/* ---------- inline code */

inline real sound_source_dequantize_cone_angle(unsigned short angle)
{
	return dequantize_real(angle, 0.0f, _pi, SHORT_BITS, false);
}

inline real sound_source_get_minimum_distance(s_sound_source const *source, long sound_definition_index)
{
	match_assert(SOUND_MANAGER_INTERNALS_H, 331, source);

	return source->flags.test(_sound_source_overrides_minimum_distance_bit) ? source->override_minimum_distance : sound_definition_get_minimum_distance(sound_definition_index);
}

inline real sound_source_get_maximum_distance(s_sound_source const *source, long sound_definition_index)
{
	match_assert(SOUND_MANAGER_INTERNALS_H, 342, source);

	return source->flags.test(_sound_source_overrides_maximum_distance_bit) ? source->override_maximum_distance : sound_definition_get_maximum_distance(sound_definition_index);
}

inline real looping_sound_source_get_maximum_distance(s_sound_source const *source, long looping_sound_definition_index)
{
	match_assert(SOUND_MANAGER_INTERNALS_H, 353, source);

	real result;

	if (source->flags.test(_sound_source_overrides_maximum_distance_bit))
	{
		result = source->override_maximum_distance;
	}
	else
	{
		result = ((looping_sound_definition const *)tag_get(LOOPING_SOUND_DEFINITION_TAG, looping_sound_definition_index))->runtime_maximum_distance;
	}

	return result;
}

inline bool sound_source_has_directional_attenuation(s_sound_source const *source, long sound_definition_index)
{
	return source->flags.test(_sound_source_overrides_inner_cone_angle_bit)
		|| source->flags.test(_sound_source_overrides_outer_cone_angle_bit)
		|| !TEST_BIT(((s_cache_file_sound_definition const *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index))->flags, _sound_definition_no_directional_attenuation_bit);
}

inline real sound_source_get_inner_cone_angle(s_sound_source const *source, long sound_definition_index)
{
	match_assert(SOUND_MANAGER_INTERNALS_H, 374, source);

	real result;

	if (source->flags.test(_sound_source_overrides_inner_cone_angle_bit))
	{
		result = sound_source_dequantize_cone_angle(source->quantized_override_inner_cone_angle);
	}
	else
	{
		result = sound_definition_get_playback_parameters((s_cache_file_sound_definition const *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index))->inner_cone_angle;
	}

	return result;
}

inline real sound_source_get_outer_cone_angle(s_sound_source const *source, long sound_definition_index)
{
	match_assert(SOUND_MANAGER_INTERNALS_H, 385, source);

	real result;

	if (source->flags.test(_sound_source_overrides_outer_cone_angle_bit))
	{
		result = sound_source_dequantize_cone_angle(source->quantized_override_outer_cone_angle);
	}
	else
	{
		result = sound_definition_get_playback_parameters((s_cache_file_sound_definition const *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index))->outer_cone_angle;
	}

	return result;
}

inline real_decibel sound_source_get_outer_cone_gain_db(s_sound_source const *source, long sound_definition_index)
{
	match_assert(SOUND_MANAGER_INTERNALS_H, 396, source);

	real_decibel result;

	if (source->flags.test(_sound_source_overrides_outer_cone_gain_bit))
	{
		result = source->override_outer_cone_gain_db;
	}
	else
	{
		result = sound_definition_get_playback_parameters((s_cache_file_sound_definition const *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index))->outer_cone_gain_db;
	}

	return result;
}

inline real_decibel sound_pitch_range_map_gain_db(s_cache_file_sound_definition const *sound, s_cache_file_sound_pitch_range const *range, real pitch)
{
	real_decibel gain_db = k_maximum_sound_gain_db;

	if (TEST_BIT(sound->flags, _sound_definition_overlapping_pitch_ranges_bit))
	{
		s_sound_parameter_range_shorts const *outer_bend = sound_pitch_range_get_bend_bounds(range);
		s_sound_parameter_range_shorts const *runtime_bend = sound_pitch_range_get_runtime_bend_bounds(range);

		if (!realcmp(pitch, runtime_bend->lower_bound) && pitch < runtime_bend->lower_bound)
		{
			gain_db = scale_real_decibel(_sound_gain_scale_power, k_maximum_sound_gain_db, normalize_and_clamp_linear(outer_bend->lower_bound, runtime_bend->lower_bound, pitch, true));
		}
		else if (!realcmp(pitch, runtime_bend->upper_bound) && pitch > runtime_bend->upper_bound)
		{
			gain_db = scale_real_decibel(_sound_gain_scale_power, k_maximum_sound_gain_db, normalize_and_clamp_linear(outer_bend->upper_bound, runtime_bend->upper_bound, pitch, false));
		}
	}

	return gain_db;
}

inline real sound_scale_value(real base, real scale, s_sound_parameter_range_shorts const *range)
{
	return base * interpolate_linear(range->lower_bound, range->upper_bound, scale);
}

inline real sound_scale_value(real base, real scale, s_sound_parameter_range const *range)
{
	return base * interpolate_linear(range->lower_bound, range->upper_bound, scale);
}

inline real sound_source_get_effect_scale(s_sound_source const *source, real rolloff_factor)
{
	match_assert(SOUND_MANAGER_INTERNALS_H, 465, source);

	real result;

	if (source->flags.test(_sound_source_radioize_hack_bit))
	{
		result = square_root(1.0f - rolloff_factor) * source->scale;
	}
	else
	{
		result = source->scale;
	}

	return result;
}

inline real sound_definition_map_pitch(s_cache_file_sound_definition const *sound, real pitch, real scale)
{
	return pitch + sound_scale_value(1.0f, scale, &sound_definition_get_scale_modifiers(sound)->pitch_bounds);
}

inline real_decibel sound_definition_map_gain_db(s_cache_file_sound_definition const *sound, real_decibel gain_db, real scale)
{
	return gain_db + sound_manager_master_gain_db(sound->class_index) + real_decibel_interpolate(_sound_gain_scale_intensity, sound_definition_get_scale_gain_lower_bound(sound), sound_definition_get_scale_gain_upper_bound(sound), scale);
}

inline real sound_definition_skip_fraction(s_cache_file_sound_definition const *sound, real scale)
{
	return sound_scale_value(sound_definition_get_playback_parameters(sound)->skip_fraction, scale, &sound_definition_get_scale_modifiers(sound)->skip_fraction_bounds);
}

inline real_decibel sound_definition_random_gain_db(s_cache_file_sound_definition const *sound)
{
	s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(sound);

	return playback->gain_base_db + real_decibel_interpolate(_sound_gain_scale_linear, k_unity_sound_gain_db, playback->gain_attenuation_range_db, _real_random(get_local_random_seed_address(), NULL, SOUND_MANAGER_INTERNALS_H, 511));
}

inline real sound_definition_random_pitch_deterministic(s_cache_file_sound_definition const *sound, unsigned long *random_seed)
{
	match_assert(SOUND_MANAGER_INTERNALS_H, 518, random_seed);

	s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(sound);

	return _real_random_range(random_seed, NULL, SOUND_MANAGER_INTERNALS_H, 520, playback->pitch_bounds.lower_bound, playback->pitch_bounds.upper_bound);
}

inline real sound_definition_random_pitch(s_cache_file_sound_definition const *sound)
{
	return sound_definition_random_pitch_deterministic(sound, get_local_random_seed_address());
}

#endif // __SOUND_MANAGER_INTERNALS_H__
