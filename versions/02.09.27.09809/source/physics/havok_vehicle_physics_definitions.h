#ifndef __HAVOK_VEHICLE_PHYSICS_DEFINITIONS_H__
#define __HAVOK_VEHICLE_PHYSICS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_anti_gravity_points_per_vehicle_physics_definition = 16,
	k_maximum_friction_points_per_vehicle_physics_definition = 16
};

enum
{
	_anti_gravity_point_definition_gets_damage_from_region_bit = 0,
	k_anti_gravity_point_definition_flags_count
};

enum
{
	_friction_point_definition_friction_type_point = 0,
	_friction_point_definition_friction_type_forward,
	k_friction_point_definition_friction_types_count
};

enum e_friction_point_definition_flags
{
	_friction_point_definition_gets_damage_from_region_bit = 0,
	_friction_point_powered_bit,
	_friction_point_front_turning_bit,
	_friction_point_rear_turning_bit,
	_friction_point_attached_to_e_brake_bit,
	_friction_point_can_be_destroyed_bit,
	k_friction_point_definition_flags_count
};

enum
{
	_havok_vehicle_physics_definition_invalid_bit = 0,
	k_havok_vehicle_physics_definition_flags_count
};

/* ---------- forward declarations */

class hkShape;

/* ---------- types */

struct s_anti_gravity_point_definition
{
	string_id marker_name;
	unsigned long flags;
	real antigrav_strength;
	real antigrav_offset;
	real antigrav_height;
	real antigrav_damp_fraction;
	real antigrav_normal_k1;
	real antigrav_normal_k0;
	real radius;
	long unused[3];
	word pad;
	short runtime_damage_source_region_index;
	string_id damage_source_region_name;
	real damage_error[5];
};

struct s_friction_point_definition
{
	string_id marker_name;
	c_flags_no_init<e_friction_point_definition_flags, unsigned long, k_friction_point_definition_flags_count> flags;
	real fraction_of_total_vehicle_mass;
	real radius;
	real damaged_radius;
	short friction_type;
	word pad;
	real moving_friction_velocity_difference;
	real emergency_brake_moving_friction;
	real emergency_brake_friction;
	real emergency_braking_moving_friction_velocity_difference;
	long unused[5];
	string_id collision_global_material_name;
	c_global_material_type collision_global_material_type;
	short model_state_friction_point_destroyed;      /* e_model_state */
	string_id destroyed_region_name;
	long destroyed_runtime_region_index;
};

struct s_havok_vehicle_physics_definition
{
	unsigned long flags;
	real ground_friction;
	real ground_depth;
	real ground_damp_factor;
	real ground_moving_friction;
	real ground_maximum_slope0;
	real ground_maximum_slope1;
	long unused[4];
	real anti_gravity_bank_lift;
	real steering_bank_reaction_scale;
	real gravity_scale;
	real radius;
	tag_block anti_gravity_points;                   /* s_anti_gravity_point_definition */
	tag_block friction_points;                       /* s_friction_point_definition */
	tag_block phantom_shapes;                        /* s_vehicle_phantom_shape_definition */
};

/* ---------- prototypes */

hkShape const *havok_vehicle_physics_get_phantom_shape(s_havok_vehicle_physics_definition const *physics);
bool havok_vehicle_physics_get_phantom_aabb(s_havok_vehicle_physics_definition const *physics, real_rectangle3d *aabb);
bool havok_vehicle_physics_has_suspension(s_havok_vehicle_physics_definition const *physics);
void havok_vehicle_physics_definition_fixup(s_havok_vehicle_physics_definition *physics);
#ifdef TAG_BUILD
void havok_vehicle_physics_definition_postprocess(long vehicle_definition_index);
#endif

#ifdef TAG_BUILD
/* ---------- tag definitions */

extern tag_struct_definition havok_vehicle_physics_struct;

void havok_vehicle_physics_definition_postprocess(long vehicle_definition_index);
#endif

#endif // __HAVOK_VEHICLE_PHYSICS_DEFINITIONS_H__
