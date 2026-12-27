#ifndef __FOG_DEFINITIONS_H__
#define __FOG_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"
#include "scenario/scenario_fog.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_FOG_SCREEN_LAYERS = 4
};

/* fog_definition.flags */
enum
{
	_fog_is_water_bit = 0
};

/* fog_screen.flags */
enum
{
	_fog_screen_no_environment_multipass_bit = 0,
	_fog_screen_no_model_multipass_bit,
	_fog_screen_no_texture_based_falloff_bit,
	NUMBER_OF_FOG_SCREEN_FLAGS
};

/* ---------- macros */

#define fog_definition_get(index) ((fog_definition *)tag_get(PLANAR_FOG_DEFINITION_TAG, index))

/* ---------- types */

struct fog_screen
{
	word flags;
	short layer_count;
	real near_distance;
	real far_distance;
	real near_density;
	real far_density;
	real start_distance_from_fog_plane;
	long unused1[1];
	unsigned long color;
	real rotation_multiplier;
	real strafing_multiplier;
	real zoom_multiplier;
	long unused2[2];
	real map_scale;
	tag_reference map;                            /* bitmap_group */
	real animation_period;
	real animation_unused[1];
	real wind_velocity_lower_bound;
	real wind_velocity_upper_bound;
	real wind_period_lower_bound;
	real wind_period_upper_bound;
	real wind_acceleration_weight;
	real wind_perpendicular_weight;
	long wind_unused[2];
};

struct fog_definition
{
	unsigned long flags;
	real animation_distance;
	long animation_unused[19];
	long unused1[1];
	real maximum_density;
	long unused2[1];
	real maximum_distance;
	long unused3[1];
	real maximum_depth;
	long unused4[2];
	real distance_to_water_plane;
	real_rgb_color color;
	fog_screen screen;
	tag_reference background_sound;               /* looping_sound_definition */
	tag_reference sound_environment;              /* sound_environment */
	long sound_unused[30];
};

#endif // __FOG_DEFINITIONS_H__
