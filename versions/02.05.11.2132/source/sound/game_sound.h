#ifndef __GAME_SOUND_H__
#define __GAME_SOUND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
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
	_game_looping_sound_active = 0,
	_game_looping_sound_deactivating,
	_game_looping_sound_inactive,
	k_number_of_game_looping_sound_states
};

/* ---------- types */

struct sound_location
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d translational_velocity;
	location game_location;
};

struct sound_attachment_data
{
	long definition_index;
	short function_index;
	short node_index;
	real_point3d position;
	real_vector3d forward;
};

/* ---------- forward declarations */

struct location;
union real_point3d;
union real_vector3d;
struct sound_source;
struct game_sound_global_data;
struct s_data_array;

/* ---------- prototypes */

void game_sound_initialize(void);
void game_sound_dispose(void);
void game_sound_initialize_for_new_map(void);
void game_sound_dispose_from_old_map(void);
void game_looping_sound_delete(long looping_sound_index);
void scripted_sound_predict(long definition_index);
void scripted_sound_new(long definition_index, long source_object_index, real scale);
void scripted_sound_stop(long definition_index);
void scripted_foley_predict(long definition_index);
void scripted_looping_sound_start(long definition_index, long source_object_index, real scale);
void scripted_looping_sound_stop(long definition_index);
void scripted_looping_sound_set_scale(long definition_index, real scale);
void scripted_looping_sound_set_alternate(long definition_index, unsigned char alternate);
long unattached_looping_sound_start(long definition_index, long source_object_index, real scale);
void unattached_looping_sound_stop(long looping_sound_index);
void game_sound_update(real dt);
bool game_sound_scripted_dialog_is_playing(void);
void game_sound_reset_scripted_dialog_timer(void);
void game_sound_clear(void);
void game_sound_restore(void);
long unattached_impulse_sound_new(long definition_index, sound_location const *location, real scale);
long unspatialized_impulse_sound_new(long definition_index, real scale);
long game_looping_sound_new(long object_index, long definition_index, char const *marker_name, short function_index);
long scripted_sound_time(long definition_index);
bool track_object_impulse_sound(long object_index, sound_attachment_data const *attachment_data, sound_source *source);
void game_sound_set_mouth_aperture(long object_index, real mouth_aperture);
void compute_sound_obstruction(long local_player_index, sound_source *source, real distance);

/* ---------- globals */

extern game_sound_global_data *game_sound_globals;
extern s_data_array *game_looping_sound_data;
extern bool debug_sound_environment;

#endif // __GAME_SOUND_H__
