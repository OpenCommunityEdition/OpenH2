#ifndef __DECAL_DEFINITIONS_H__
#define __DECAL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_decal_definition_flags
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
#ifdef TAG_BUILD
	_decal_definition_unused_bit,
#endif
	NUMBER_OF_DECAL_DEFINITION_FLAGS
};

enum e_decal_type
{
	_decal_type_scratch = 0,
	_decal_type_splatter,
	_decal_type_burn,
	_decal_type_sign,
	NUMBER_OF_DECAL_TYPES
};

/* ---------- macros */

#define DECAL_DEFINITION_TAG 'deca'

#define decal_definition_get(index) ((struct decal_definition *)tag_get(DECAL_DEFINITION_TAG, index))

/* ---------- types */

struct _shader_decal
{
	byte unknown0[0x1C];
	tag_reference map;
	byte unknown24[0x14];
};

struct decal_definition
{
	word flags;
	short type;
	short layer;
	word maximum_overlapping_count;
	tag_reference next_decal_in_chain;
	real radius_lower_bounds;
	real radius_upper_bounds;
	real radius_overlap_rejection;
	real_rgb_color color_lower_bounds;
	real_rgb_color color_upper_bounds;
	real lifetime_lower_bounds;
	real lifetime_upper_bounds;
	real decay_time_lower_bounds;
	real decay_time_upper_bounds;
	byte unknown44[0x28];
	_shader_decal shader;
	real runtime_maximum_sprite_extent;
	word runtime_incremental_counter;
	word pad;
};

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_decal_reference;
#endif

#endif // __DECAL_DEFINITIONS_H__
