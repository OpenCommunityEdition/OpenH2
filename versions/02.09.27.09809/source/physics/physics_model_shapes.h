#ifndef __PHYSICS_MODEL_SHAPES_H__
#define __PHYSICS_MODEL_SHAPES_H__
#pragma once

/* The constructors that finish the shapes of a tag: they only set what a cache file can't hold. A file that uses them
includes physics/havok_tag_shapes.h before anything else. */

/* ---------- headers */

#include "physics/physics_model_definitions.h"

/* ---------- inline functions */

inline c_capsule_shape::c_capsule_shape(bool finish) :
	hkCapsuleShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_capsule_shape::c_capsule_shape(hkVector4 const &vertex_a, hkVector4 const &vertex_b, hkReal radius) :
	hkCapsuleShape(vertex_a, vertex_b, radius)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_sphere_shape::c_sphere_shape(bool finish) :
	hkSphereShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_transform_shape::c_transform_shape(bool finish, void *user_data, hkShape *child_shape) :
	hkTransformShape(finish, user_data, child_shape)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_multi_sphere_shape::c_multi_sphere_shape(bool finish) :
	hkMultiSphereShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_multi_sphere_shape::c_multi_sphere_shape(bool finish, void *user_data) :
	hkMultiSphereShape(finish, user_data)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_multi_sphere_shape::c_multi_sphere_shape(hkVector4 const *spheres, int sphere_count) :
	hkMultiSphereShape(spheres, sphere_count)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_mopp_bv_tree_shape::c_mopp_bv_tree_shape(bool finish) :
	hkMoppBvTreeShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_mopp_bv_tree_shape::c_mopp_bv_tree_shape(bool finish, void *user_data, hkShapeCollection *shape_collection, hkMoppCode *mopp_code) :
	hkMoppBvTreeShape(finish, user_data, shape_collection, mopp_code)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_phantom_shape::c_phantom_shape(bool finish) :
	hkPhantomCallbackShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_phantom_shape::c_phantom_shape(bool finish, void *user_data) :
	hkPhantomCallbackShape(finish, user_data)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_bv_shape::c_bv_shape(bool finish) :
	hkBvShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_bv_shape::c_bv_shape(bool finish, void *user_data, hkShape const *bounding_volume_shape, hkShape const *child_shape) :
	hkBvShape(finish, user_data, bounding_volume_shape, child_shape)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_capsule_shape::c_capsule_shape(bool finish, void *user_data) :
	hkCapsuleShape(finish, user_data)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_sphere_shape::c_sphere_shape(bool finish, void *user_data) :
	hkSphereShape(finish, user_data)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_transform_shape::c_transform_shape(bool finish) :
	hkTransformShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_box_shape::c_box_shape(bool finish) :
	hkBoxShape(finish)
{
}

inline c_box_shape::c_box_shape(bool finish, void *user_data) :
	hkBoxShape(finish, user_data)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_triangle_shape::c_triangle_shape(bool finish) :
	hkTriangleShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_triangle_shape::c_triangle_shape(bool finish, void *user_data) :
	hkTriangleShape(finish, user_data)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_convex_vertices_shape::c_convex_vertices_shape(bool finish) :
	hkConvexVerticesShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_convex_vertices_shape::c_convex_vertices_shape(bool finish, void *user_data, FourVectors *rotated_vertices, hkVector4 *plane_equations) :
	hkConvexVerticesShape(finish, user_data, rotated_vertices, plane_equations)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_list_shape::c_list_shape(bool finish) :
	hkListShape(finish)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

inline c_list_shape::c_list_shape(bool finish, void *user_data, ChildInfo *child_info) :
	hkListShape(finish, user_data, child_info)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

#endif // __PHYSICS_MODEL_SHAPES_H__
