#ifndef __SOUND_MANAGER_INTERNALS_H__
#define __SOUND_MANAGER_INTERNALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "sound/platform_sound.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_preferences.h"

/* ---------- constants */

#define SOUND_MANAGER_INTERNALS_H "..\\..\\source\\sound\\sound_manager_internals.h"

enum
{
	MAXIMUM_SOUNDS_PER_MAP = 512,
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

	k_sound_type_loop_flags = FLAG(_sound_start_track) | FLAG(_sound_loop_track) | FLAG(_sound_stopping_track) | FLAG(_sound_stop_track)
};

enum
{
	_sound_delayed_bit = 0,
	_sound_cached_bit,
	_sound_inaudible_bit,
	_sound_waiting_for_cache_bit,
	_sound_waiting_to_play_linked_permutations_bit,
	NUMBER_OF_SOUND_FLAGS
};

enum
{
	_sound_fade_mode_linear = 0,
	_sound_fade_mode_crossfade,
	NUMBER_OF_SOUND_FADE_MODES
};

enum
{
	_sound_channel_output_unused_bit = 0,
	_sound_channel_output_first_person_bit,
	_sound_channel_output_3d_bit,
	k_number_of_sound_channel_output_flags
};

/* ---------- macros */

#define sound_get(index) DATUM_GET(g_sound_data, index, sound_datum)
#define sound_try_and_get_datum(index) ((sound_datum *)datum_try_and_get(g_sound_data, index))

#define sound_get_playing_permutation(sound) \
	TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&sound_definition_get((sound)->definition_index)->pitch_ranges, (sound)->pitch_range_index, sound_pitch_range)->permutations, (sound)->permutation_index, sound_permutation)

/* ---------- types */

/* sound_data */
struct sound_datum
{
	short identifier;
	short type;
	unsigned short flags;
	unsigned short playback_flags;
	long listener_index;
	long definition_index;
	long source_identifier;
	sound_track_proc track_proc;
	sound_notify_proc notify_proc;
	sound_source source;
	byte track_data[MAXIMUM_SOUND_CALLBACK_DATA];
	long start_time;
	real pitch;
	short playing_channel_index;
	short pitch_range_index;
	short permutation_index;
	short fade_mode;
	short loop_track_index;
	real fade_interpolation_start;
	real fade_interpolation_end;
	long fade_start_time;
	long fade_stop_time;
};

struct sound_channel_datum
{
	long sound_index;
	short type_index;
	unsigned short output_flags;
	unsigned short last_update_output_flags;
	short hardware_source_index;
	short hardware_voice_index;
	real estimated_tick_time;
	real pitch;
	long transition_start_time;
	real output_3d_gain;
	real first_person_gain;
	sound_permutation *playing_permutation;
	sound_permutation *queued_permutation;
};

struct sound_channel_summary
{
	short like_definition_count;
	short like_definition_channels[16];
	short maximum_instance_count;
	short like_source_count;
	short like_source_channels[16];
	short maximum_source_instance_count;
};

struct s_sound_channel_properties
{
	s_platform_sound_source_properties source;
	s_platform_sound_voice_properties voice;
};

struct sound_listener
{
	bool valid;
	bool underwater;
	real_matrix4x3 matrix;
	real_vector3d velocity;
};

struct s_sound_manager_globals
{
	s_platform_sound_status platform_sound_status;
	unsigned long used_sources[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SOUND_SOURCES)];
	unsigned long used_voices[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SOUND_VOICES)];
	bool fully_initialized;
	bool active;
	bool game_active;
	bool paused;
	bool idling;
	bool recursion_lock;
	bool flip_flop;
	long render_time;
	real ticks_elapsed;
	sound_listener listeners[k_number_of_users];
	sound_environment environment;
	real nondialog_gain;
	short channel_count;
	short voice_count;
};

/* ---------- prototypes */

sound_channel_datum *channel_get(short index);

/* ---------- globals */

extern s_data_array *g_sound_data;
extern s_sound_manager_globals *g_sound_manager_globals;
extern sound_channel_datum *g_sound_channels;

/* ---------- inline code */

inline real sound_scale_random_value(real base_lower_bound, real base_upper_bound, real lower_bound_modifier, real upper_bound_modifier, real scale)
{
	return _real_random_range(get_global_local_random_seed_address(), SOUND_MANAGER_INTERNALS_H, 273, base_lower_bound, base_upper_bound) * ((upper_bound_modifier - lower_bound_modifier) * scale + lower_bound_modifier);
}

inline real sound_scale_value(real base, real lower_bound_modifier, real upper_bound_modifier, real scale)
{
	return base * ((upper_bound_modifier - lower_bound_modifier) * scale + lower_bound_modifier);
}

#endif // __SOUND_MANAGER_INTERNALS_H__
