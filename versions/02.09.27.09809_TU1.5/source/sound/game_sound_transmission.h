#ifndef __GAME_SOUND_TRANSMISSION_H__
#define __GAME_SOUND_TRANSMISSION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_maximum_number_of_game_sound_transmission_sources = 72
};

/* ---------- forward declarations */

struct s_sound_source;

/* ---------- types */

struct s_sound_environment_parameters
{
	real obstruction;
	real exclusion;
	real occlusion;
};

struct s_game_sound_transmission_source
{
	long listener_index;
	real_point3d interior_end_points[2];
	real interior_obstruction_scales[2];
	real_point3d position;
	s_sound_environment_parameters environment_parameters;
	long cluster_index;
	long leaf_index;
	bool ignore_position;
	bool use_interior_end_points;
	bool ignore_object_obstruction;
	bool use_large_sound_calculation;
};

struct s_game_sound_obstruction_parameters
{
	c_static_stack<s_game_sound_transmission_source, k_maximum_number_of_game_sound_transmission_sources> sources;
};

/* ---------- prototypes */

void game_sound_calculate_obstruction(long listener_index, s_game_sound_obstruction_parameters *obstruction_parameters);
bool sound_occluded_simply(long user_index, s_sound_source const *source, real occlusion_multiplier);

/* ---------- globals */

extern bool g_debug_dynamic_sound_transmission;

#endif // __GAME_SOUND_TRANSMISSION_H__
