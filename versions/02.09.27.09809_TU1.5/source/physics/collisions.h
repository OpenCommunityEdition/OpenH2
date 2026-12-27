#ifndef __COLLISIONS_H__
#define __COLLISIONS_H__
#pragma once

/* ---------- headers */

#include "game/materials.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum e_collision_result_type
{
	_collision_result_none = 0,
	_collision_result_structure,
	_collision_result_media,
	_collision_result_instanced_geometry,
	_collision_result_object,

	k_collision_result_type_count
};

/* What a test looks for. The object types follow e_object_type. */
enum e_collision_test_flag
{
	_collision_test_structure_bit = 0,
	_collision_test_media_bit,
	_collision_test_instanced_geometry_bit,
	_collision_test_objects_bit,

	_collision_test_objects_first_type_bit,
	_collision_test_objects_bipeds_bit = _collision_test_objects_first_type_bit,
	_collision_test_objects_vehicles_bit,
	_collision_test_objects_weapons_bit,
	_collision_test_objects_equipment_bit,
	_collision_test_objects_garbage_bit,
	_collision_test_objects_projectiles_bit,
	_collision_test_objects_scenery_bit,
	_collision_test_objects_machines_bit,
	_collision_test_objects_controls_bit,
	_collision_test_objects_light_fixtures_bit,
	_collision_test_objects_sound_scenery_bit,
	_collision_test_objects_crates_bit,
	_collision_test_objects_creatures_bit,
	_collision_test_objects_last_type_bit = _collision_test_objects_creatures_bit,

	_collision_test_ignore_child_objects_bit,
	_collision_test_ignore_nonpathfindable_objects_bit,
	_collision_test_ignore_cinematic_objects_bit,
	_collision_test_ignore_dead_bipeds_bit,
	_collision_test_ignore_geometry_that_ignores_aoe_bit,
	_collision_test_ignore_passthrough_bipeds_bit,
	_collision_test_front_facing_surfaces_bit,
	_collision_test_back_facing_surfaces_bit,
	_collision_test_ignore_two_sided_surfaces_bit,
	_collision_test_ignore_invisible_surfaces_bit,
	_collision_test_ignore_breakable_surfaces_bit,
	_collision_test_allow_early_out_bit,
	_collision_test_try_to_keep_location_valid_bit,
	_collision_test_ignore_non_prt_objects_bit,

	k_collision_test_flags_count
};

/* The flags of the usual tests. */
enum
{
	_collision_test_objects_all_types_flags = MASK(_collision_test_objects_last_type_bit + 1) & ~MASK(_collision_test_objects_first_type_bit),

	_collision_test_objects_sight_blocking_flags =
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_vehicles_bit) |
		FLAG(_collision_test_objects_scenery_bit) |
		FLAG(_collision_test_objects_machines_bit) |
		FLAG(_collision_test_objects_crates_bit),

	_collision_test_structure_geometry_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit),

	_collision_test_environment_flags =
		_collision_test_structure_geometry_flags |
		FLAG(_collision_test_media_bit),

	_collision_test_for_projectiles_flags =
		_collision_test_environment_flags |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit) |
		FLAG(_collision_test_try_to_keep_location_valid_bit),

	_collision_test_for_projectiles_fat_flags =
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit),

	_collision_test_for_melee_obstruction_flags =
		_collision_test_for_projectiles_flags |
		FLAG(_collision_test_allow_early_out_bit),

	_collision_test_for_line_of_sight_flags =
		_collision_test_objects_sight_blocking_flags |
		_collision_test_structure_geometry_flags |
		FLAG(_collision_test_ignore_two_sided_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit),

	_collision_test_for_line_of_sight_obstruction_flags =
		_collision_test_for_line_of_sight_flags |
		FLAG(_collision_test_allow_early_out_bit),

	_collision_test_for_damage_flags =
		_collision_test_objects_sight_blocking_flags |
		_collision_test_structure_geometry_flags |
		FLAG(_collision_test_ignore_geometry_that_ignores_aoe_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit),

	_collision_test_for_damage_obstruction_flags =
		_collision_test_for_damage_flags |
		FLAG(_collision_test_allow_early_out_bit),

	_collision_test_for_vehicles_flags =
		_collision_test_objects_sight_blocking_flags |
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit),

	_collision_test_for_unit_access_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit),

	_collision_test_for_unit_access_obstruction_flags =
		_collision_test_for_unit_access_flags |
		FLAG(_collision_test_allow_early_out_bit),

	_collision_test_for_unit_access_offset_flags =
		_collision_test_for_unit_access_flags |
		FLAG(_collision_test_try_to_keep_location_valid_bit),

	_collision_test_unit_enter_seat_flags =
		_collision_test_structure_geometry_flags |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_machines_bit),

	_collision_test_for_biped_sight_position_offset_flags =
		_collision_test_objects_sight_blocking_flags |
		_collision_test_structure_geometry_flags |
		FLAG(_collision_test_ignore_invisible_surfaces_bit),

	_collision_test_ragdoll_bring_inside_world_flags =
		_collision_test_structure_geometry_flags |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_scenery_bit),

	_collision_test_for_items_flags =
		_collision_test_structure_geometry_flags |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_scenery_bit) |
		FLAG(_collision_test_objects_machines_bit) |
		FLAG(_collision_test_objects_controls_bit) |
		FLAG(_collision_test_objects_crates_bit) |
		FLAG(_collision_test_ignore_dead_bipeds_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit) |
		FLAG(_collision_test_try_to_keep_location_valid_bit),

	_collision_test_pathfinding_flags =
		_collision_test_structure_geometry_flags |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_ignore_nonpathfindable_objects_bit),

	_collision_test_pathfinding_structure_only_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit),

	k_movement_collision_flags =
		_collision_test_objects_sight_blocking_flags |
		_collision_test_structure_geometry_flags |
		FLAG(_collision_test_back_facing_surfaces_bit),

	k_perception_collision_flags =
		_collision_test_objects_sight_blocking_flags |
		_collision_test_environment_flags |
		FLAG(_collision_test_back_facing_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit),

	k_perception_early_out_collision_flags =
		k_perception_collision_flags |
		FLAG(_collision_test_allow_early_out_bit),

	k_trivial_obstruction_collision_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_allow_early_out_bit)
};

/* ---------- forward declarations */

struct collision_feature_list;
struct collision_plane;

/* ---------- types */

/* What is set depends on the type: an instance has instanced_geometry_instance_index, an object everything from
   object_index to bsp_reference. leaf_index, surface_index and plane_designator are those of the bsp that was hit. */
struct collision_result
{
	e_collision_result_type type;
	real t;
	real_point3d point;
	location start_location;
	location location;
	c_global_material_type global_material_type;
	real_plane3d plane;
	long fog_plane_index;
	long instanced_geometry_instance_index;
	long object_index;
	short region_index;
	short node_index;
	unsigned long bsp_reference;
	long leaf_index;
	long surface_index;
	long plane_designator;
	byte flags;
	byte breakable_surface_index;
	short material_index;
};

/* ---------- prototypes */

bool collision_test_vector(unsigned long flags, real_point3d const *point, real_vector3d const *vector, long first_ignore_object_index, long second_ignore_object_index, collision_result *collision);
bool object_test_vector(long object_index, unsigned long flags, real_point3d const *point, real_vector3d const *vector, long first_ignore_object_index, long second_ignore_object_index, collision_result *collision);
bool collision_test_line(unsigned long flags, real_point3d const *point0, real_point3d const *point1, long first_ignore_object_index, long second_ignore_object_index, collision_result *collision);
bool collision_test_point(unsigned long flags, real_point3d const *point, long first_ignore_object_index, long second_ignore_object_index);
bool collision_find_good_projectile_point(real_point3d const *known_good_point, real_point3d const *desired_point, real_point3d *good_point, long first_ignore_object_index, long second_ignore_object_index);
bool collision_test_sphere(unsigned long flags, real_point3d const *center, real radius, long first_ignore_object_index, long second_ignore_object_index);
bool collision_test_vector_exit(collision_result const *previous_collision, real_point3d const *point, real_vector3d const *vector, collision_result *exit_collision);
bool collision_test_line_exit(collision_result const *previous_collision, real_point3d const *point0, real_point3d const *point1, collision_result *exit_collision);
bool collision_test_pill(unsigned long flags, real_point3d const *point, real_vector3d const *vector, real radius, long first_ignore_object_index, long second_ignore_object_index, collision_result *collision);
bool collision_get_features_in_sphere(unsigned long flags, real_point3d const *center, real radius, real height, real width, long first_ignore_object_index, long second_ignore_object_index, collision_feature_list *features);
short collision_move_point(real_point3d const *old_position, real_vector3d const *old_velocity, collision_feature_list const *features, real_point3d *new_position, real_vector3d *new_velocity, short maximum_collision_count, collision_plane *collisions);
short collision_move_sphere(unsigned long flags, real_point3d const *old_position, real_vector3d const *old_velocity, real radius, long first_ignore_object_index, long second_ignore_object_index, real_point3d *new_position, real_vector3d *new_velocity, short maximum_collision_count, collision_plane *collisions);
short collision_move_pill(unsigned long flags, real_point3d const *old_position, real_vector3d const *old_velocity, real height, real width, long first_ignore_object_index, long second_ignore_object_index, real_point3d *new_position, real_vector3d *new_velocity, short maximum_collision_count, collision_plane *collisions);
bool collision_fix_pill(unsigned long flags, real_point3d const *old_position, real distance, real height, real width, long first_ignore_object_index, long second_ignore_object_index, real_point3d *new_position);
bool collision_get_unobstructed_point(unsigned long flags, real_point3d const *center, real radius, long first_ignore_object_index, long second_ignore_object_index, real_point3d *new_center, real *new_radius);
unsigned short collision_compute_object_cull_flags(long object_index);
bool instanced_geometry_test_vector(long instanced_geometry_instance_index, unsigned long flags, real_point3d const *point, real_vector3d const *vector, collision_result *collision);
bool instanced_geometry_test_vector_internal(long instanced_geometry_instance_index, unsigned long flags, unsigned long bsp_flags, real_point3d const *point, real_vector3d const *vector, collision_result *collision);

/* ---------- globals */

extern bool debug_collision_object_payload_collision;
extern bool debug_collision_skip_instanced_geometry;
extern bool debug_collision_skip_objects;
extern bool debug_collision_skip_vectors;

#endif // __COLLISIONS_H__
