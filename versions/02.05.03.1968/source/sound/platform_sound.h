#ifndef __PLATFORM_SOUND_H__
#define __PLATFORM_SOUND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "sound/sound_preferences.h"

/* ---------- constants */

enum
{
	MAXIMUM_SOUND_SOURCES = 188,
	MAXIMUM_SOUND_VOICES = 64
};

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
	k_number_of_platform_sound_source_flags
};

enum e_platform_sound_output_effect
{
	_platform_sound_output_effect_none = 0,
	_platform_sound_output_front_speakers,
	_platform_sound_output_rear_speakers,
	_platform_sound_output_center_speakers,
	k_number_of_platform_sound_output_effects
};

/* ---------- forward declarations */

struct sound_environment;
struct sound_location;
struct sound_permutation;

/* ---------- types */

struct s_platform_sound_source_properties
{
	real pitch;
	real gain;
	real reverb_damping_factor;
	real first_person_gain;
	short output_3d_channel_index;
	real output_3d_gain;
	long hardware_synch_id;
	unsigned long flags;
	unsigned short output_effect;
};

struct s_platform_sound_voice_properties
{
	real minimum_distance;
	real maximum_distance;
	real inner_cone_angle;
	real outer_cone_angle;
	real outer_cone_gain;
	real reverb_damping_factor;
	real doppler_factor;
	real doppler_shift;
};

/* The sources are sorted by state, and the indices of each type of source are in a row. */
struct s_platform_sound_status
{
	unsigned long sources_by_state[k_number_of_sound_source_states][BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SOUND_SOURCES)];
	short source_first_indices[k_number_of_sound_source_states];
	short source_last_indices[k_number_of_sound_source_states];
	unsigned long available_voices[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SOUND_VOICES)];
};

struct platform_sound_listener_properties
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d translational_velocity;
	sound_environment const *environment;
};

/* ---------- prototypes */

bool platform_sound_initialize(sound_preferences const *preferences);
void platform_sound_dispose(void);
void platform_sound_begin_scene(void);
void platform_sound_end_scene(void);
void platform_sound_flush(void);
void platform_sound_set_pause(bool paused);
void platform_sound_get_status(s_platform_sound_status *out_platform_status);
void platform_sound_synch_playback(long hardware_synch_id);
void platform_sound_set_global_doppler_factor(real doppler_factor);
void platform_sound_source_queue_sound(short source_index, sound_permutation const *sound);
bool platform_sound_source_verify_sounds(short source_index, sound_permutation const *sound, sound_permutation const *queued_sound);
void platform_sound_source_stop(short source_index);
short platform_sound_source_get_state(short source_index);
void platform_sound_source_initialize_properties(short source_index, s_platform_sound_source_properties const *source_properties);
void platform_sound_source_update_properties(short source_index, s_platform_sound_source_properties const *source_properties, bool gain_only);
void platform_sound_listener_set_properties(platform_sound_listener_properties const *properties);
bool platform_sound_voice_is_idle_async(short voice_index);
void platform_sound_voice_set_location(short voice_index, bool spatialized, sound_location const *location, real obstruction, real occlusion, bool underwater);
void platform_sound_voice_initialize_properties(short voice_index, s_platform_sound_voice_properties const *voice_properties);
void platform_sound_debug_render(void);

#endif // __PLATFORM_SOUND_H__
