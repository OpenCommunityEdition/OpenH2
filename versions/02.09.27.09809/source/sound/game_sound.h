#ifndef __GAME_SOUND_H__
#define __GAME_SOUND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum e_sound_spatialization_mode
{
	_sound_spatialization_mode_none = 0,
	_sound_spatialization_mode_absolute,
	_sound_spatialization_mode_relative,
	NUMBER_OF_SOUND_SPATIALIZATION_MODES
};

enum e_game_looping_sound_state
{
	_game_looping_sound_starting = 0,
	_game_looping_sound_active,
	_game_looping_sound_deactivating,
	_game_looping_sound_inactive,
	k_number_of_game_looping_sound_states,

	k_game_looping_sound_active_flags = FLAG(_game_looping_sound_starting) | FLAG(_game_looping_sound_active)
};

/* ---------- types */

struct s_sound_location
{
	real_point3d position;
	unsigned long quantized_forward;
	real_vector3d translational_velocity;
	location game_location;
};

struct s_game_looping_sound_parameters
{
	e_game_looping_sound_state loop_state;
	bool use_alternate;
};

/* ---------- forward declarations */

enum string_id;
struct location;
union real_point3d;
union real_vector3d;
struct s_game_looping_sound_parameters;
struct s_platform_sound_playback_definition;
struct s_sound_source;
struct s_sound_tracker;
struct structure_bsp;
struct s_game_sound_deterministic_permutation;
struct s_game_sound_globals;
struct s_data_array;

/* ---------- classes */

class c_game_sound_impulse_parameters
{
public:
	c_game_sound_impulse_parameters(long definition_index, real scale);

	long submit_attached_sound(long object_index, short node_index, real_point3d const *position, real_vector3d const *forward);
	long submit_attached_sound_from_marker(long object_index, string_id marker_label);
	long submit_unattached_object_sound(long object_index, string_id marker_label);
	long submit_unattached_sound(s_sound_location const *location);
	long submit_unspatialized_sound();

	c_game_sound_impulse_parameters &set_playback_label(string_id playback_label)
	{
		m_playback_label = playback_label;

		return *this;
	}

	c_game_sound_impulse_parameters &set_deterministic_permutation(s_game_sound_deterministic_permutation const *deterministic_permutation)
	{
		m_deterministic_permutation = deterministic_permutation;

		return *this;
	}

private:
	string_id m_playback_label;
	long m_definition_index;
	real m_scale;
	s_game_sound_deterministic_permutation const *m_deterministic_permutation;
};

/* ---------- prototypes */

void game_sound_initialize(void);
void game_sound_dispose(void);
void game_sound_initialize_for_new_map(void);
void game_sound_dispose_from_old_map(void);
void game_sound_initialize_for_new_structure_bsp(void);
void game_sound_dispose_from_old_structure_bsp(void);
void game_sound_reset_at_round_finish(void);
void game_sound_disable_at_game_finish(void);
real_vector3d *game_sound_dequantize_normal3d(unsigned long quantized_normal, real_vector3d *out_normal);
long game_looping_sound_attachment_new(long object_index, long definition_index, long attachment_index, string_id object_function_reference);
void game_looping_sound_delete(long object_attachment_index, long looping_sound_index);
s_sound_tracker const *object_get_sound_tracker(long definition_index, long object_index);
long object_unattached_impulse_sound_new(long object_index, long definition_index, s_sound_location const *location, real scale);
long multiplayer_announcer_sound_impulse_new(long definition_index, real scale);
void scripted_sound_trigger(long definition_index, long source_object_index, real scale, long count);
void scripted_sound_new(long definition_index, long source_object_index, real scale);
void scripted_sound_new_3d(long definition_index, real azimuth, real scale);
void scripted_sound_new_cutscene(long definition_index, long source_object_index, real scale, real positional_gain, real first_person_gain);
void scripted_sound_new_with_effect(long definition_index, long source_object_index, real scale, string_id playback_name);
void scripted_sound_new_with_effect_id(long definition_index, long source_object_index, real scale, string_id playback_id, real *out_play_time_seconds);
void game_sound_impulse_stop(long game_sound_impulse_index);
long scripted_sound_time_legacy_do_not_use(long definition_index);
long scripted_sound_time_explicit_hs_ticks(long definition_index, long total_playing_time_in_hs_ticks);
long scripted_sound_language_time_explicit_hs_ticks(long definition_index);
long scripted_sound_time_explicit_game_ticks(long definition_index, long total_playing_time_in_hs_ticks);
void scripted_sound_stop(long definition_index);
void scripted_foley_predict(long definition_index);
void scripted_looping_sound_start(long definition_index, long source_object_index, real scale);
void scripted_looping_sound_stop(long definition_index);
void scripted_looping_sound_stop_immediately(long definition_index);
void scripted_looping_sound_set_scale(long definition_index, real scale);
void scripted_looping_sound_set_alternate(long definition_index, bool alternate);
void scripted_sound_set_tag_parameter_unsafe(char const *tag_name, char const *tag_group_name, long parameter_type, long parameter_index, long parameter_sub_index, real value1, real value2, real value3);
void scripting_looping_sound_spam(void);
long unattached_looping_sound_start(long definition_index, long source_object_index, real scale);
void unattached_looping_sound_stop(long looping_sound_index);
long impact_looping_sound_start(long definition_index, long impact_index);
void impact_looping_sound_set_alternate(long looping_sound_index, bool use_alternate);
void impact_looping_sound_stop(long looping_sound_index);
long effect_looping_sound_new(long definition_index, long effect_index);
void effect_looping_sound_stop(long looping_sound_index);
void game_sound_update_background_sound(structure_bsp *structure, long user_index, real_point3d const *listener_position, long cluster_index, long fog_definition_index, real dt);
void game_sound_update(real dt);
bool game_sound_scripted_dialog_is_playing(void);
void game_sound_reset_scripted_dialog_timer(void);
real game_sound_get_door_occlusion(long machine_door_portal_index);
void scripting_game_sound_set_global_environment(real direct_gain, real direct_hf_gain, real reverb_gain, real reverb_hf_gain, long speaker_filter_frequency, real speaker_filter_gain);
real game_sound_get_cluster_distance(long start_cluster_index, long end_cluster_index);
void game_looping_sound_get_source(long game_looping_sound_index, s_sound_source *out_source);
void game_looping_sound_get_parameters(long game_looping_sound_index, s_game_looping_sound_parameters *out_loop_parameters);
long game_sound_find_closest_portal(real_point3d const *position, long cluster_index, real *out_closest_distance);
long game_sound_find_closest_portal_directed(real_point3d const *position, real_vector3d const *direction, long cluster_index, real *out_closest_distance);
real game_sound_get_closest_portal_distance(real_point3d const *position, long cluster_index);
s_platform_sound_playback_definition const *game_sound_get_platform_playback_definition(long definition_index, long playback_designator);
s_platform_sound_playback_definition const *game_sound_get_default_platform_playback_definition(long definition_index);
long game_sound_get_playing_time(long definition_index);
long game_sound_get_scripting_time(long definition_index);
long game_sound_find_platform_playback_by_label(string_id playback_label);
void game_sound_set_door_occlusion(long machine_door_portal_index, real occlusion);
void scripting_game_sound_enable_ambience_details(bool enable);
void scripting_game_sound_suppress_ambience_update_on_revert(void);
void game_sound_clear(long game_state_proc_flags);
void game_sound_restore(long game_state_proc_flags);
unsigned long game_sound_quantize_normal3d(real_vector3d const *normal);
long unattached_impulse_sound_new(long definition_index, s_sound_location const *location, real scale);
long unspatialized_impulse_sound_new(long definition_index, real scale);
bool projectile_flyby_sound_try_new(long user_index, long owner_player_index, long definition_index, real_point3d const *projectile_position, real_vector3d const *travel_distance, location const *projectile_location);

/* ---------- globals */

extern s_game_sound_globals *game_sound_globals;
extern s_data_array *game_looping_sound_data;
extern bool debug_sound_environment;
extern bool debug_sound_impulse_time;
extern bool background_sound_meter_display;
extern bool g_use_dynamic_object_obstruction;

#endif // __GAME_SOUND_H__
