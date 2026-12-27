#ifndef __PHYSICS_DEFINITIONS_H__
#define __PHYSICS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MAXIMUM_PHYSICS_INERTIAL_MATRICES 2

enum
{
	PHYSICS_DEFINITION_TAG = 'phys',
	MATERIAL_PHYSICS_DEFINITION_TAG = 'mpdt',
	MAXIMUM_POWERED_MASS_POINTS_PER_PHYSICS = 32,
	MAXIMUM_MASS_POINTS_PER_PHYSICS = 32
};

enum
{
	_physics_inertial_matrix = 0,
	_physics_inertial_matrix_inverse
};

/* powered_mass_point_definition.flags */
enum
{
	_powered_mass_point_ground_friction_bit = 0,
	_powered_mass_point_water_friction_bit,
	_powered_mass_point_air_friction_bit,
	_powered_mass_point_water_lift_bit,
	_powered_mass_point_air_lift_bit,
	_powered_mass_point_thrust_bit,
	_powered_mass_point_antigrav_bit,
	_powered_mass_point_gets_damage_from_region_bit,
	NUMBER_OF_POWERED_MASS_POINT_DEFINITION_FLAGS
};

/* mass_point_definition.friction_type */
enum
{
	_friction_type_point = 0,
	_friction_type_forward,
	_friction_type_left,
	_friction_type_up,
	NUMBER_OF_FRICTION_TYPES
};

/* mass_point_definition.flags */
enum
{
	_mass_point_metallic_bit = 0,
	NUMBER_OF_MASS_POINT_DEFINITION_FLAGS
};

/* ---------- macros */

#define physics_definition_get(index) ((physics_definition *)tag_get(PHYSICS_DEFINITION_TAG, index))

/* ---------- types */

struct powered_mass_point_definition
{
	char name[32];
	unsigned long flags;
	real antigrav_strength;
	real antigrav_offset;
	real antigrav_height;
	real antigrav_damp_fraction;
	real antigrav_normal_k1;
	real antigrav_normal_k0;
	string_id damage_source_region_name;
	real unused[16];
};

struct mass_point_definition
{
	char name[32];
	short powered_mass_point_index;
	short model_node_index;
	unsigned long flags;
	real relative_mass;
	real mass;
	real relative_density;
	real density;
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	short friction_type;
	short pad;
	real friction_parallel_scale;
	real friction_perpendicular_scale;
	real radius;
	real unused[5];
};

struct physics_definition
{
	real radius;
	real moment;
	real mass;
	real_point3d center_of_mass;
	real density;
	real gravity_scale;
	real ground_friction;
	real ground_depth;
	real ground_damp_fraction;
	real ground_normal_k1;
	real ground_normal_k0;
	real ground_unused;
	real water_friction;
	real water_depth;
	real water_density;
	real water_unused;
	real air_friction;
	real air_unused;
	real xx_moment;
	real yy_moment;
	real zz_moment;
	tag_block inertial_matrix;                    /* real_matrix3x3 */
	tag_block powered_mass_points;                /* powered_mass_point_definition */
	tag_block mass_points;                        /* mass_point_definition */
};

/* What a material changes in the physics of a vehicle that is on it: a scale of 0 changes nothing. */
struct s_material_physics_definition
{
	real ground_friction_scale;
	real ground_friction_normal_k1_scale;
	real ground_friction_normal_k0_scale;
	real ground_depth_scale;
	real ground_damp_fraction_scale;
};

#endif // __PHYSICS_DEFINITIONS_H__
