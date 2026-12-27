#ifndef __OBJECT_SCENARIO_DEFINITIONS_H__
#define __OBJECT_SCENARIO_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* s_scenario_object_datum.placement_flags */
enum e_scenario_object_placement_flags
{
	_scenario_object_placement_not_automatic_bit = 0,
	_scenario_object_placement_unused1_bit,
	_scenario_object_placement_unused2_bit,
	_scenario_object_placement_unused3_bit,
	_scenario_object_placement_editor_lock_type_bit,
	_scenario_object_placement_editor_lock_position_and_rotation_bit,
	k_scenario_object_placement_flags_count
};

/* s_scenario_object_datum.transform_flags */
enum
{
	_scenario_object_transform_mirrored_bit = 0,
	k_scenario_object_transform_flags_count
};

enum
{
	MAXIMUM_SCENARIO_OBJECT_PALETTE_ENTRIES_PER_BLOCK = 256,

	MAXIMUM_SCENERY_DATUMS_PER_SCENARIO = 2000,
	MAXIMUM_BIPED_DATUMS_PER_SCENARIO = 128,
	MAXIMUM_VEHICLE_DATUMS_PER_SCENARIO = 256,
	MAXIMUM_EQUIPMENT_DATUMS_PER_SCENARIO = 256,
	MAXIMUM_WEAPON_DATUMS_PER_SCENARIO = 128,
	MAXIMUM_DEVICE_GROUPS_PER_SCENARIO = 128,
	MAXIMUM_MACHINE_DATUMS_PER_SCENARIO = 400,
	MAXIMUM_CONTROL_DATUMS_PER_SCENARIO = 100,
	MAXIMUM_LIGHT_FIXTURE_DATUMS_PER_SCENARIO = 500,
	MAXIMUM_SOUND_SCENERY_DATUMS_PER_SCENARIO = 256,
	MAXIMUM_LIGHTS_PER_SCENARIO = 500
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
	unsigned long placement_flags;
	real_point3d position;
	real_euler_angles3d rotation;
	real scale;
	word transform_flags;
	word manual_bsp_flags;
	long environment_object_index;                   /* scenario_environment_object */
};

/* Every kind of object in the scenario starts like this. */
struct s_scenario_object
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
};

struct s_scenario_object_permutation
{
	string_id variant_name;
	unsigned long unused0[4];
	unsigned long unused1[4];
};

struct s_scenario_object_with_permutation
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_object_permutation permutation;
};

#endif // __OBJECT_SCENARIO_DEFINITIONS_H__
