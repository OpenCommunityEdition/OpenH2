#ifndef __OBJECT_SCENARIO_DEFINITIONS_H__
#define __OBJECT_SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_scenario_object_placement_flags
{
	_scenario_object_placement_not_automatic_bit = 0,
	_scenario_object_placement_not_on_easy_bit,
	_scenario_object_placement_not_on_normal_bit,
	_scenario_object_placement_not_on_hard_bit,
	_scenario_object_placement_editor_lock_type_bit,
	_scenario_object_placement_editor_lock_position_and_rotation_bit,
	_scenario_object_placement_never_bit,
	_scenario_object_placement_editor_lock_name_bit,
	_scenario_object_placement_create_at_rest_bit,
	k_scenario_object_placement_flags_count
};

enum e_scenario_object_bsp_placement_policy
{
	_scenario_object_bsp_placement_default = 0,
	_scenario_object_bsp_placement_always,
	_scenario_object_bsp_placement_manual_flags,
	k_number_of_scenario_object_bsp_placement_policies
};

enum
{
	k_scenario_object_change_color_count = 4
};

/* ---------- types */

struct scenario_object_palette_entry
{
	tag_reference reference;
	unsigned long unused[8];
};

struct s_scenario_object_header
{
	short palette_entry_index;
	short name_index;
};

struct s_scenario_object_datum
{
	c_flags<e_scenario_object_placement_flags, unsigned long, k_scenario_object_placement_flags_count> placement_flags;
	real_point3d position;
	real_euler_angles3d rotation;
	real scale;
	word transform_flags;
	word manual_bsp_flags;
	c_object_identifier object_identifier;
	c_enum<e_scenario_object_bsp_placement_policy, char, _scenario_object_bsp_placement_default, k_number_of_scenario_object_bsp_placement_policies> bsp_placement_policy;
	char pad[1]; /* a character array: it gives the functions with a light of the scenario among their locals their security cookie */
	short editor_folder_index;
};

/* Every kind of object in the scenario starts like this. */
struct s_scenario_object
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
};

/* one for every structure bsp */
struct pathfinding_object_index_list
{
	short bsp_index;
	short pathfinding_object_index;
};

struct s_scenario_object_permutation
{
	string_id variant_name;
	unsigned long active_change_color_flags;
	pixel32 change_colors[k_scenario_object_change_color_count];
};

struct s_scenario_object_with_permutation
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_object_permutation permutation;
};

#endif // __OBJECT_SCENARIO_DEFINITIONS_H__
