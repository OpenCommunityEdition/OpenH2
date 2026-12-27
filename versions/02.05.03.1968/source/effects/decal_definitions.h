#ifndef __DECAL_DEFINITIONS_H__
#define __DECAL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/color_math.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_decal_definition_geometry_inherited_by_next_decal_in_chain_bit = 0,
	_decal_definition_color_interpolate_in_hsv_bit,
	_decal_definition_color_interpolate_along_farthest_hue_path_bit,
	_decal_definition_no_random_rotation_bit,
	_decal_definition_water_effect_bit,
	_decal_definition_SAPIEN_ONLY_snap_to_axis_bit,
	_decal_definition_SAPIEN_ONLY_incremental_counter_bit,
	_decal_definition_animation_loop_bit,
	_decal_definition_preserve_aspect_bit,
	NUMBER_OF_DECAL_DEFINITION_FLAGS
};

enum
{
	_decal_type_scratch = 0,
	_decal_type_splatter,
	_decal_type_burn,
	_decal_type_sign,
	NUMBER_OF_DECAL_TYPES
};

/* ---------- macros */

#define decal_definition_get(index) ((decal_definition *)tag_get(DECAL_DEFINITION_TAG, (index)))

/* ---------- structures */

struct decal_definition
{
	word flags;
	short type;
	short layer;
	word pad1;
	tag_reference next_decal_in_chain;
	real radius_lower_bounds;
	real radius_upper_bounds;
	long unused1[3];
	real intensity_lower_bounds;
	real intensity_upper_bounds;
	real_rgb_color color_lower_bounds;
	real_rgb_color color_upper_bounds;
	long unused2[3];
	short animation_loop_frame_index;
	short animation_speed;
	long unused3[7];
	real lifetime_lower_bounds;
	real lifetime_upper_bounds;
	real decay_time_lower_bounds;
	real decay_time_upper_bounds;
	long unused5[3];
	shader_decal shader;
	real runtime_maximum_sprite_extent;
	word runtime_incremental_counter;
	word pad2;
	long unused6[2];
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_decal_reference;
#endif

#endif // __DECAL_DEFINITIONS_H__
