#ifndef __HAVOK_UTILITIES_H__
#define __HAVOK_UTILITIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "physics/havok_math.h"

/* ---------- constants */

#define HAVOK_UTILITIES_H "e:\\h2v\\main\\source\\physics\\havok_utilities.h"

enum
{
	k_maximum_havok_user_data_index = 16
};

/* ---------- macros */

/* The user data of a shape is a pointer to its s_physics_model_primitive, or a small index. */
#define HAVOK_USER_DATA_IS_INDEX(user_data) IN_RANGE(user_data, 1, k_maximum_havok_user_data_index)

/* ---------- forward declarations */

class hkAabb;
class hkAabbPhantom;
class hkMatrix3;
class hkMoppCode;
class hkQuaternion;
class hkRigidBody;
class hkShape;
class hkTransform;
class hkVector4;
struct tag_data;

/* ---------- types */

struct s_havok_ray_test
{
	real_point3d start_point;
	real_vector3d vector;
	real t;
	real_vector3d collision_normal;
};

/* The result for one sphere of the phantom shape of a vehicle. */
struct s_havok_sphere_test
{
	bool hit;
	real distance;
	c_global_material_type global_material_type;
	real_point3d collision_point;
	real_vector3d collision_normal;
	long havok_component_index;
	long rigid_body_index;
	bool is_moving_surface;
	real_vector3d moving_surface_velocity;
};

/* ---------- classes */

/* node_index can be NONE, for the rigid bodies that are in object space. */
class c_runtime_node_to_physics_model_rigid_body_index_mapping
{
public:
	struct s_node_to_rigid_body_mapping
	{
		char rigid_body_indices[64];
		long rigid_body_count;
	};

	c_runtime_node_to_physics_model_rigid_body_index_mapping(long object_index, bool include_all_permutations);

	long get_node_count() const
	{
		match_assert(HAVOK_UTILITIES_H, 217, _tmpl_IN_RANGE<long>(m_node_count, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))));

		return m_node_count;
	}

	long get_rigid_body_count(long node_index) const
	{
		match_assert(HAVOK_UTILITIES_H, 225, node_index==NONE||IN_RANGE(node_index, 0, get_node_count()-1));

		return node_index == NONE ? m_object_space_node_to_rigid_body_mapping.rigid_body_count : m_node_to_rigid_body_mapping[node_index].rigid_body_count;
	}

	long get_rigid_body_index(long node_index, long node_rigid_body_index) const
	{
		match_assert(HAVOK_UTILITIES_H, 234, IN_RANGE(node_rigid_body_index, 0, get_rigid_body_count(node_index)));

		return node_index == NONE ? m_object_space_node_to_rigid_body_mapping.rigid_body_indices[node_rigid_body_index] : m_node_to_rigid_body_mapping[node_index].rigid_body_indices[node_rigid_body_index];
	}

private:
	long m_node_count;
	s_node_to_rigid_body_mapping m_node_to_rigid_body_mapping[256];
	s_node_to_rigid_body_mapping m_object_space_node_to_rigid_body_mapping;
};

class c_runtime_node_to_havok_component_rigid_body_index_mapping
{
public:
	c_runtime_node_to_havok_component_rigid_body_index_mapping(long object_index);

	long get_node_count() const
	{
		match_assert(HAVOK_UTILITIES_H, 242, _tmpl_IN_RANGE<long>(m_node_count, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))));

		return m_node_count;
	}

	long get_rigid_body_index(long node_index) const
	{
		match_assert(HAVOK_UTILITIES_H, 250, node_index==NONE || IN_RANGE(node_index, 0, get_node_count()-1));

		return node_index == NONE ? m_object_space_node_to_rigid_body_mapping : m_node_to_rigid_body_mapping[node_index];
	}

private:
	long m_node_count;
	char m_node_to_rigid_body_mapping[256];
	char m_object_space_node_to_rigid_body_mapping;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
void mopp_code_data_byte_swap(void *block_element, void *address, long size);
#endif
void calculate_model_region_and_permutation_from_physics_model_region_and_permutation(long object_index, long model_definition_index, long physics_model_region_index, long physics_model_permutation_index, long *model_region_index, long *model_perumtation_index);
bool calculate_conveyor_surface_velocity(long material_index, real_vector3d *surface_velocity);
bool havok_masses_out_of_range(real mass_a, real mass_b);
real havok_masses_get_maximum_scale(void);
void __cdecl havok_calculate_mass_scales(hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b, real *mass_scale_a, real *mass_scale_b);

void real_point3d_from_hkVector4(real_point3d *p, hkVector4 const *v);
void real_vector3d_from_hkVector4(real_vector3d *v, hkVector4 const *w);
void real_rectangle3d_from_hkVector4_half_extents(real_rectangle3d *b, hkVector4 const *v);
void real_rectangle3d_from_hkAabb(real_rectangle3d *bounds, hkAabb const *aabb);
void matrix3x3_from_hkMatrix3(real_matrix3x3 *matrix, hkMatrix3 const *rotation);
void matrix4x3_from_hkTransform(real_matrix4x3 *matrix, hkTransform const *transform);
void real_quaternion_from_hkQuaternion(real_quaternion *quaternion, hkQuaternion const *havok_quaternion);
void hkVector4_from_real_point3d(hkVector4 *v, real_point3d const *p);
void hkVector4_from_real_vector3d(hkVector4 *v, real_vector3d const *w);
void hkVector4_from_real_rectangle3d_center(hkVector4 *v, real_rectangle3d const *b);
void hkVector4_from_real_rectangle3d_half_extents(hkVector4 *v, real_rectangle3d const *b);
void hkAabb_from_real_rectangle3d(hkAabb *aabb, real_rectangle3d const *bounds);
void hkTransform_from_matrix4x3(hkTransform *transform, real_matrix4x3 const *matrix);
void hkMatrix3_from_matrix3x3(hkMatrix3 *rotation, real_matrix3x3 const *matrix);
void hkQuaternion_from_real_quaternion(hkQuaternion *havok_quaternion, real_quaternion const *quaternion);

bool calculate_localized_physics_space_linear_velocity(long localized_physics_havok_component_index, long localized_physics_rigid_body_index, real_point3d const *world_position, real_matrix4x3 const *last_support_havok_component_matrix, real_matrix4x3 *next_support_havok_component_matrix, real_vector3d *last_localized_physics_velocity, real_vector3d *linear_velocity, real_vector3d *space_acceleration, real_matrix3x3 *rotation);
bool is_havok_shape_collection(hkShape const *shape);
bool is_havok_convex_shape(hkShape const *shape);
real calculate_havok_shape_bounding_sphere_radius(hkShape const *shape);
real calculate_havok_shape_bounding_sphere_radius(hkShape const *shape, real *minimum_dimension, real *mimimum_dimension_of_largest_shape);
void calculate_havok_shape_properties(hkShape const *shape, hkRigidBody const *rigid_body, real *friction, real *restitution, c_global_material_type *global_material_type);
real havok_compute_runtime_mass_from_definition_mass(real definition_mass);
real havok_compute_definition_mass_from_runtime_mass(real runtime_mass);
bool calculate_closest_points_between_havok_components(long havok_component_index_a, long havok_component_index_b, real_point3d *point_in_a, real_point3d *point_in_b, real *distance);
bool calculate_closest_point_and_normal_on_havok_component(long havok_component_index, real_point3d const *origin, real_point3d *closest_point, real_vector3d *closest_normal);
long havok_object_compute_rigid_body_index_of_node(long object_index, long node_index);
bool havok_ray_cast_in_aabb_phantom(long havok_component_index, s_havok_ray_test *ray_test);
bool havok_ray_cast_in_aabb_phantom(hkAabbPhantom *aabb_phantom, s_havok_ray_test *ray_test, long havok_component_to_ignore);
hkMoppCode *mopp_code_data_get_mopp_code(tag_data *data, long offset);
#ifdef TAG_BUILD
void mopp_code_data_release_references(tag_data *data, long offset);
long mopp_code_data_add_mopp_code(tag_data *data, hkMoppCode const *mopp_code);
void mopp_code_data_byte_swap(void *block_element, void *address, long size);
#endif
void havok_calculate_features_in_simple_shape_phantom(long havok_component_index, real minimum_k, s_havok_sphere_test *havok_sphere_tests, long sphere_test_count);

/* ---------- inline code */

inline real_point3d const *real_point3d_from_hkVector4_in_place(hkVector4 const *v)
{
	match_assert(HAVOK_UTILITIES_H, 203, v!=NULL);

	return (real_point3d const *)v;
}

inline real_vector3d const *real_vector3d_from_hkVector4_in_place(hkVector4 const *v)
{
	match_assert(HAVOK_UTILITIES_H, 210, v!=NULL);

	return (real_vector3d const *)v;
}

#endif // __HAVOK_UTILITIES_H__
