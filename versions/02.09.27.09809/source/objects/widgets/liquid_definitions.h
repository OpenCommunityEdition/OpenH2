#ifndef __LIQUID_DEFINITIONS_H__
#define __LIQUID_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_liquid_type_standard = 0,
	_liquid_type_weapon_to_projectile,
	_liquid_type_projectile_from_weapon,
	k_liquid_type_count
};

/* s_liquid_arc.flags */
enum
{
	_liquid_arc_basis_marker_relative_bit = 0,
	_liquid_arc_spread_by_external_input_bit,
	_liquid_arc_collide_with_stuff_bit,
	_liquid_arc_no_perspective_midpoints_bit
};

enum
{
	k_maximum_arcs_per_liquid = 3,
	k_maximum_octaves_per_liquid_arc = 9
};

/* ---------- macros */

#define liquid_definition_get(index) ((struct s_liquid_definition *)tag_get(LIQUID_DEFINITION_TAG, index))

/* ---------- types */

struct s_liquid_core
{
	byte unknown0[0xC]; /* 0x00 */
	short bitmap_index;
	word pad;
	c_function_definition thickness;
	c_function_definition color;
	c_function_definition brightness_time;
	c_function_definition brightness_facing;
	c_function_definition along_axis_scale;
};

struct s_liquid_arc
{
	word flags;
	short sprite_count;                           /* 4 * 2^n + 1 sprites */
	real natural_length;
	short instance_count;
	word instance_pad;
	real instance_spread_angle;
	real instance_rotation_period;
	byte unknown14[0x8]; /* 0x14 */
	tag_reference material_effects;
	tag_reference bitmap;
	byte unknown2C[0x8]; /* 0x2C */
	c_function_definition horizontal_range;
	c_function_definition vertical_range;
	real vertical_negative_scale;
	c_function_definition roughness;
	byte unknown50[0x40]; /* 0x50 */
	real octave_frequencies[k_maximum_octaves_per_liquid_arc];
	byte unknownB4[0x1C]; /* 0xB4 */
	word octave_flags;
	word octave_pad;

	/* s_liquid_core */
	tag_block cores;

	c_function_definition range_collision_scale;
	c_function_definition brightness_collision_scale;
};

struct s_liquid_definition
{
	word flags;
	word type;
	string_id attachment_marker_name;
	byte unknown8[0x38]; /* 0x08 */
	real falloff_distance;
	real cutoff_distance;
	byte unknown48[0x20]; /* 0x48 */

	/* s_liquid_arc */
	tag_block arcs;
};

#endif // __LIQUID_DEFINITIONS_H__
