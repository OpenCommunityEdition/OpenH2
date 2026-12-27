#ifndef __FOG_DEFINITIONS_H__
#define __FOG_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "game/materials.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_planar_fog_flags
{
	_planar_fog_render_only_submerged_geometry_bit = 0,
	_planar_fog_extend_infinitely_while_visible_bit,
	_planar_fog_do_not_floodfill_bit,
	_planar_fog_aggressive_floodfill_bit,
	_planar_fog_do_not_render_bit,
	_planar_fog_do_not_render_unless_submerged_bit,
	k_planar_fog_flag_count
};

enum e_fog_sound_event
{
	_fog_sound_event_enter = 0,
	_fog_sound_event_exit,
	k_number_of_fog_sound_events
};

enum e_patchy_fog_flags
{
	_patchy_fog_separate_layer_depths_bit = 0,
	_patchy_fog_sort_behind_transparents_bit,
	k_patchy_fog_flag_count
};

/* ---------- macros */

#define planar_fog_definition_get(index) ((s_planar_fog_definition *)tag_get(PLANAR_FOG_DEFINITION_TAG, index))

/* ---------- types */

struct s_planar_fog_patchy_fog
{
	real_rgb_color color0;
	real_rgb_color color1;
	real min_density;
	real max_density;
	real min_distance;
	real max_distance;
	real min_depth_fraction;
	tag_reference patchy_fog;
};

/* Only the start. */
struct s_planar_fog_definition
{
	word flags;
	short priority;
	string_id global_material_name;
	c_global_material_type runtime_global_material_type;
	short pad;
	real max_density;
	real max_distance;
	real max_depth;
	real min_atmospheric_depth;
	real max_atmospheric_depth;
	real eye_offset_scale;
	real_rgb_color color;
	tag_block patchy_fog;
	tag_reference background_sound;
	tag_reference sound_environment;
	real environment_damping_factor;
	real background_sound_gain;
	tag_reference sound_events[k_number_of_fog_sound_events];
};

struct s_patchy_fog_definition
{
	word flags;
	real rotation_multiplier;
	real strafing_multiplier;
	real zoom_multiplier;
	real noise_map_scale;
	tag_reference noise_map;
	real noise_vertical_scale_forward;
	real noise_vertical_scale_up;
	real noise_opacity_scale_up;
	real animation_period;
	real_bounds2d wind_velocity;
	real_bounds2d wind_period;
	real wind_acceleration_weight;
	real wind_perpendicular_weight;
	real_vector3d wind_constant_velocity;
};

#endif // __FOG_DEFINITIONS_H__
