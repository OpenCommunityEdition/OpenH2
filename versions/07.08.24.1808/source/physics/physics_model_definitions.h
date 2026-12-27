#ifndef __PHYSICS_MODEL_DEFINITIONS_H__
#define __PHYSICS_MODEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/havok_math.h"
#include "physics/havok_shapes.h"
#include "tag_files/tag_groups.h"

#include <hkcollide2/shape/box/hkBoxShape.h>
#include <hkcollide2/shape/bv/hkBvShape.h>
#include <hkcollide2/shape/capsule/hkCapsuleShape.h>
#include <hkcollide2/shape/convex/hkConvexShape.h>
#include <hkcollide2/shape/list/hkListShape.h>
#include <hkcollide2/shape/mopp/hkMoppBvTreeShape.h>
#include <hkcollide2/shape/phantomcallback/hkPhantomCallbackShape.h>
#include <hkcollide2/shape/sphere/hkSphereShape.h>
#include <hkcollide2/shape/transform/hkTransformShape.h>
#include <hkcollide2/shape/triangle/hkTriangleShape.h>
#include <hkmath2/basetypes/hkStridedVertices.h>
/* Bungie's copy of the SDK has the members of these shapes public. */
#define private public
#define protected public
#include <hkcollide2/shape/convexvertices/hkConvexVerticesShape.h>
#include <hkcollide2/shape/multisphere/hkMultiSphereShape.h>
#undef protected
#undef private

/* ---------- constants */

#define PHYSICS_MODEL_DEFINITIONS_H "e:\\h2v\\main\\source\\physics\\physics_model_definitions.h"

enum
{
	k_maximum_rigid_bodies_per_physics_model = 64,
	k_maximum_node_constraint_edges_per_physics_model = 4096,
	k_maximum_shapes_per_physics_model = 1024,
#ifdef TAG_BUILD
	k_maximum_constraints_per_physics_model = 64,
	k_maximum_phantom_types_per_physics_model = 16,
	k_maximum_phantoms_per_physics_model = 1024,
	k_maximum_materials_per_physics_model = 64,
	k_maximum_four_vectors_per_physics_model = 4096,
	k_maximum_plane_equations_per_physics_model = 1024,
	k_maximum_inertia_tensors_per_physics_model = 256,
	k_maximum_list_shapes_per_physics_model = 256,
	k_maximum_mopp_codes_size = 1024 * 1024,
	k_maximum_points_per_point_to_path_curve = 1024,
#endif
	k_minimum_physics_model_shape_reference_count = 128
};

enum e_rigid_body_flag
{
	_rigid_body_flag_disable_collisions_with_self_bit = 0,
	_rigid_body_flag_disable_non_environment_collisions_bit,
	_rigid_body_flag_disable_impact_effects_bit,
	_rigid_body_flag_does_not_need_to_interact_with_environment_bit,
	_rigid_body_flags_best_early_mover_choice_bit,
	_rigid_body_flag_has_no_phantom_power_version_bit,

	k_rigid_body_flags_count
};

enum e_rigid_body_runtime_flag
{
	_rigid_body_runtime_flag_has_phantom_bit = 0,

	k_rigid_body_runtime_flags_count
};

enum e_rigid_body_motion_type
{
	_rigid_body_motion_type_sphere = 0,
	_rigid_body_motion_type_stabilized_sphere,
	_rigid_body_motion_type_box,
	_rigid_body_motion_type_stabilized_box,
	_rigid_body_motion_type_keyframed,
	_rigid_body_motion_type_fixed,

	k_rigid_body_motion_type_count
};

enum e_rigid_body_size
{
	_rigid_body_size_default = 0,
	_rigid_body_size_tiny,
	_rigid_body_size_small,
	_rigid_body_size_medium,
	_rigid_body_size_large,
	_rigid_body_size_huge,
	_rigid_body_size_extra_huge,

	k_rigid_body_size_count
};

enum e_physics_shape_type
{
	_physics_shape_type_sphere = 0,
	_physics_shape_type_pill,
	_physics_shape_type_box,
	_physics_shape_type_triangle,
	_physics_shape_type_polyhedron,
	_physics_shape_type_multi_sphere,
	k_physics_primitive_shape_type_count,

	_physics_shape_type_phantom = k_physics_primitive_shape_type_count,
	_physics_shape_type_list = 14,
	_physics_shape_type_mopp,

	k_physics_shape_type_count
};

enum e_physics_model_primitive_flags
{
	_physics_model_primitive_does_not_collide_with_fixed_bodies_bit = 0,

#ifdef TAG_BUILD
	NUMBER_OF_PHYSICS_MODEL_PRIMITIVE_FLAGS
#endif
};

/* There is one bit for every type of object from _physics_model_phantom_flag_ignores_first_object_type_bit on. */
enum e_physics_model_phantom_flags
{
	_physics_model_phantom_flag_generates_effects_bit = 0,
	_physics_model_phantom_flag_treat_accelerations_as_forces_bit,
	_physics_model_phantom_flag_negates_gravity_bit,
	_physics_model_phantom_flag_ignores_players_bit,
	_physics_model_phantom_flag_ignores_nonplayers_bit,
	_physics_model_phantom_flag_ignores_first_object_type_bit,
	_physics_model_phantom_flag_localizes_physics_bit = 24,
	_physics_model_phantom_flag_disable_linear_damping_bit,
	_physics_model_phantom_flag_disable_angular_damping_bit,
	_physics_model_phantom_flag_ignores_dead_bipeds_bit,

	k_physics_model_phantom_flags_count
};

enum e_physics_model_rigid_body_constraint_edge_constraint_flag
{
	_physics_model_rigid_body_constraint_edge_constraint_is_rigid_bit = 0,
	_physics_model_rigid_body_constraint_edge_constraint_does_not_generate_impacts_bit,

	k_physics_model_rigid_body_constraint_edge_constraint_flag_count
};

enum e_physics_model_constraint_type
{
	_physics_model_constraint_type_hinge = 0,
	_physics_model_constraint_type_limited_hinge,
	_physics_model_constraint_type_ragdoll,
	_physics_model_constraint_type_stiff_spring,
	_physics_model_constraint_type_ball_and_socket,
	_physics_model_constraint_type_prismatic,
	k_constaint_type_count
};

/* ---------- macros */

#define physics_model_definition_get(index) ((struct s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, index))

/* ---------- forward declarations */

enum string_id;
class hkReferencedObject;

/* ---------- shapes */

/* The constructors are for shapes that were loaded with a tag: with one argument they only set the virtual table. */

class c_phantom_shape :
	public hkPhantomCallbackShape
{
public:
	c_phantom_shape(bool finish);
	c_phantom_shape(bool finish, void *user_data);

	long get_phantom_material_index() const
	{
		return getUserData();
	}

	virtual void phantomEnterEvent(hkCollidable const *phantom_collidable, hkCollidable const *other_collidable, hkCollisionInput const &collision_input);
	virtual void phantomLeaveEvent(hkCollidable const *phantom_collidable, hkCollidable const *other_collidable);
};

class c_bv_shape :
	public hkBvShape
{
public:
	c_bv_shape(bool finish);
	c_bv_shape(bool finish, void *user_data, hkShape const *bounding_volume_shape, hkShape const *child_shape);
};

class c_multi_sphere_shape :
	public hkMultiSphereShape
{
public:
	c_multi_sphere_shape(bool finish);
	c_multi_sphere_shape(bool finish, void *user_data);
	c_multi_sphere_shape(hkVector4 const *spheres, int sphere_count);

	virtual ~c_multi_sphere_shape()
	{
		match_unreachable(PHYSICS_MODEL_DEFINITIONS_H, 372);
	}
};

class c_capsule_shape :
	public hkCapsuleShape
{
public:
	c_capsule_shape(bool finish);
	c_capsule_shape(bool finish, void *user_data);
	c_capsule_shape(hkVector4 const &vertex_a, hkVector4 const &vertex_b, hkReal radius);

	virtual ~c_capsule_shape()
	{
		match_unreachable(PHYSICS_MODEL_DEFINITIONS_H, 381);
	}
};

class c_sphere_shape :
	public hkSphereShape
{
public:
	c_sphere_shape(bool finish);
	c_sphere_shape(bool finish, void *user_data);

	virtual ~c_sphere_shape()
	{
		match_unreachable(PHYSICS_MODEL_DEFINITIONS_H, 389);
	}
};

class c_transform_shape :
	public hkTransformShape
{
public:
	c_transform_shape(bool finish);
	c_transform_shape(bool finish, void *user_data, hkShape *child_shape);

	virtual ~c_transform_shape()
	{
		match_unreachable(PHYSICS_MODEL_DEFINITIONS_H, 397);
	}
};

class c_box_shape :
	public hkBoxShape
{
public:
	c_box_shape(bool finish);
	c_box_shape(bool finish, void *user_data);

	virtual ~c_box_shape()
	{
		match_unreachable(PHYSICS_MODEL_DEFINITIONS_H, 405);
	}
};

class c_triangle_shape :
	public hkTriangleShape
{
public:
	c_triangle_shape(bool finish);
	c_triangle_shape(bool finish, void *user_data);

	virtual ~c_triangle_shape()
	{
		match_unreachable(PHYSICS_MODEL_DEFINITIONS_H, 413);
	}
};

class c_convex_vertices_shape :
	public hkConvexVerticesShape
{
public:
	c_convex_vertices_shape(bool finish);
	c_convex_vertices_shape(bool finish, void *user_data, FourVectors *rotated_vertices, hkVector4 *plane_equations);

	virtual ~c_convex_vertices_shape()
	{
		match_unreachable(PHYSICS_MODEL_DEFINITIONS_H, 421);
	}
};

class c_list_shape :
	public hkListShape
{
public:
	c_list_shape(bool finish);
	c_list_shape(bool finish, void *user_data, ChildInfo *child_info);
	c_list_shape(bool finish, void *user_data, long shape_count, ChildInfo *child_info);

	virtual ~c_list_shape()
	{
		match_unreachable(PHYSICS_MODEL_DEFINITIONS_H, 430);
	}
};

class c_mopp_bv_tree_shape :
	public hkMoppBvTreeShape
{
public:
	c_mopp_bv_tree_shape(bool finish);
	c_mopp_bv_tree_shape(bool finish, void *user_data, hkShapeCollection *shape_collection, hkMoppCode *mopp_code);
#ifdef TAG_BUILD
	c_mopp_bv_tree_shape(hkShapeCollection const *shape_collection, hkMoppCode const *mopp_code);
#endif

	virtual ~c_mopp_bv_tree_shape()
	{
		match_unreachable(PHYSICS_MODEL_DEFINITIONS_H, 439);
	}
};

/* ---------- types */

struct s_physics_model_phantom_type
{
	unsigned long flags;
	char minimum_physics_size;
	char maximum_physics_size;
	short pad0;
	string_id marker_name;
	string_id alignment_marker_name;
	real pad1[2];
	real hookes_law_e;
	real linear_acceleration_dead_radius;
	real acceleration_towards_center;
	real maximum_velocity_towards_center;
	real acceleration_towards_axis;
	real maximum_velocity_towards_axis;
	real acceleration_towards_direction;
	real maximum_velocity_towards_direction;
	real pad2[7];
	real angular_hookes_law_e;
	real alignment_angular_acceleration;
	real maximum_alignment_angular_velocity;
	real pad3[2];
};

struct s_physics_model_constraint_reference
{
	short constraint_type;
	short constraint_type_index;
};

struct s_physics_model_node_constraint_edge_constraint
{
	s_physics_model_constraint_reference constraint_reference;
	long flags;
	real friction;
};

struct s_physics_model_node_constraint_edge
{
	c_global_material_type runtime_material_type_a;
	c_global_material_type runtime_material_type_b;
	short node_index_a;
	short node_index_b;
	tag_block constraint_references;              /* s_physics_model_node_constraint_edge_constraint */
	string_id material_name_a;
	string_id material_name_b;
};

struct s_physics_model_rigid_body
{
	short node_index;
	short region_index;
	short permutation_index;
	short pad;
	real_point3d bounding_sphere_model_position;
	real bounding_sphere_radius;
	word flags;
	short motion_type;
	short no_phantom_power_version_rigid_body_index;
	short rigid_body_size;
	real inertia_tensor_scale;
	real linear_damping;
	real angular_damping;
	real_vector3d center_of_mass_offset;
	hkShape const *shape;
	real mass;
	hkVector4 center_of_mass;
	hkMatrix3 inertia_tensor;
	real bounding_sphere_pad;
	real pad2[2];
	short pad3;
	word runtime_flags;
};

#ifdef TAG_BUILD
enum e_physics_model_material_flags
{
	_physics_model_material_does_not_collide_with_fixed_bodies_bit = 0,

	NUMBER_OF_PHYSICS_MODEL_MATERIAL_FLAGS
};
#endif

struct s_physics_model_material
{
	string_id local_name;
	string_id global_name;
	short phantom_type_block_index;
	word flags;
};

struct s_physics_model_primitive
{
	string_id name;
	short material_index;
	c_global_material_type material_type;
	real relative_mass_scale;
	real friction;
	real restitution;
	real volume;
	real mass;
	short mass_distribution_index;
	char phantom_block_index;
	byte flags;
};

struct s_physics_model_sphere :
	public s_physics_model_primitive
{
	c_sphere_shape sphere_shape;
	c_transform_shape transform_shape;
};

struct s_physics_model_multi_sphere :
	public s_physics_model_primitive
{
	c_multi_sphere_shape multi_sphere_shape;
};

struct s_physics_model_pill :
	public s_physics_model_primitive
{
	c_capsule_shape pill_shape;
};

struct s_physics_model_box :
	public s_physics_model_primitive
{
	c_box_shape box_shape;
	c_transform_shape transform_shape;
};

struct s_physics_model_triangle :
	public s_physics_model_primitive
{
	c_triangle_shape triangle_shape;
};

struct s_physics_model_polyhedron :
	public s_physics_model_primitive
{
	c_convex_vertices_shape polyhedron_shape;
};

#ifdef TAG_BUILD
struct s_physics_model_mass_distribution
{
	hkVector4 center_of_mass;
	hkMatrix3 inertia_tensor;
};
#endif

struct s_physics_model_list
{
	c_list_shape list_shape;
};

struct s_physics_model_mopp
{
	c_mopp_bv_tree_shape mopp_shape;
};

struct s_physics_model_phantom
{
	c_bv_shape bv_shape;
	c_phantom_shape phantom_shape;
};

/* Every type of constraint starts like this. */
struct s_physics_model_constraint_bodies
{
	string_id name;
	short node_index_a;
	short node_index_b;
	real_matrix4x3 transform_a;
	real_matrix4x3 transform_b;
	short node_edge_index;
	short pad;
};

struct s_physics_model_hinge_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
};

struct s_physics_model_limited_hinge_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
	real limit_friction;
	real limit_min_angle;
	real limit_max_angle;
};

struct s_physics_model_ragdoll_constraint
{
	s_physics_model_constraint_bodies bodies;
	c_flags_no_init<long, unsigned long, 32> pad; // padding in the tag, but a class: only its clear() is used
	real min_twist;
	real max_twist;
	real min_cone;
	real max_cone;
	real min_plane;
	real max_plane;
	real max_friction_torque;
};

struct s_physics_model_stiff_spring_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
	real spring_length;
};

struct s_physics_model_ball_and_socket_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
};

struct s_physics_model_prismatic_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
	real min_limit;
	real max_limit;
	real max_friction_force;
};

struct s_physics_model_permutation
{
	string_id name;
	tag_block rigid_body_indices;                 /* short */
};

struct s_physics_model_region
{
	string_id name;
	tag_block permutations;                       /* s_physics_model_permutation */
};

struct s_physics_model_node
{
	enum e_physics_model_node_flags
	{
		_does_not_animate_bit = 0,

		k_physics_model_node_flag_count
	};

	string_id name;
	c_flags_no_init<e_physics_model_node_flags, unsigned short, k_physics_model_node_flag_count> flags;
	short parent_node_index;
	short next_sibling_node_index;
	short first_child_node_index;
};

#ifdef TAG_BUILD
struct s_physics_model_point_to_path_curve_point
{
	real_point3d position;
	real t_value;
};
#endif

struct s_physics_model_point_to_path_curve
{
	string_id name;
	short node_index;
	short pad;
	tag_block points;                             /* s_physics_model_point_to_path_curve_point */
};

struct s_physics_model_definition
{
	unsigned long flags;
	real mass;
	real high_frequency_deactivator_scale;
	real low_frequency_deactivator_scale;
	byte pad[0x18];
	tag_block phantom_types;                      /* s_physics_model_phantom_type */
	tag_block node_constraint_edges;              /* s_physics_model_node_constraint_edge */
	tag_block rigid_bodies;                       /* s_physics_model_rigid_body */
	tag_block materials;                          /* s_physics_model_material */
	tag_block spheres;                            /* s_physics_model_sphere */
	tag_block multi_spheres;                      /* s_physics_model_multi_sphere */
	tag_block pills;                              /* s_physics_model_pill */
	tag_block boxes;                              /* s_physics_model_box */
	tag_block triangles;                          /* s_physics_model_triangle */
	tag_block polyhedra;                          /* s_physics_model_polyhedron */
	tag_block polyhedron_vertices;                /* hkConvexVerticesShape::FourVectors */
	tag_block polyhedron_planes;                  /* hkVector4 */
	tag_block mass_distributions;                 /* s_physics_model_mass_distribution */
	tag_block lists;                              /* s_physics_model_list */
	tag_block list_shapes;                        /* hkListShape::ChildInfo */
	tag_block mopps;                              /* s_physics_model_mopp */
	tag_data mopp_codes;
	tag_block hinge_constraints;                  /* s_physics_model_hinge_constraint */
	tag_block ragdoll_constraints;                /* s_physics_model_ragdoll_constraint */
	tag_block regions;                            /* s_physics_model_region */
	tag_block nodes;                              /* s_physics_model_node */
	tag_block import_info;
	tag_block errors;
	tag_block point_to_path_curves;               /* s_physics_model_point_to_path_curve */
	tag_block limited_hinge_constraints;          /* s_physics_model_limited_hinge_constraint */
	tag_block ball_and_socket_constraints;        /* s_physics_model_ball_and_socket_constraint */
	tag_block stiff_spring_constraints;           /* s_physics_model_stiff_spring_constraint */
	tag_block prismatic_constraints;              /* s_physics_model_prismatic_constraint */
	tag_block phantoms;                           /* s_physics_model_phantom */
};

/* ---------- classes */

class c_physics_model_constraint_bodies_iterator
{
public:
	c_physics_model_constraint_bodies_iterator(s_physics_model_definition *physics_model_definition);
	c_physics_model_constraint_bodies_iterator(long physics_model_index);
	s_physics_model_constraint_bodies *get();
	tag_block *get_tag_block(long *element_size);
	e_physics_model_constraint_type get_constraint_type() const;
	long get_constraint_type_index() const;
	s_physics_model_constraint_reference const *get_physics_model_constraint_reference() const;
	void next();

private:
	void init();

	s_physics_model_definition *m_physics_model_definition;
	s_physics_model_constraint_reference m_constraint_reference;
};

/* ---------- prototypes */

void physics_model_fixup(long physics_model_definition_index, bool vtables_only);
string_id physics_model_compute_best_material_rigid_body(long physics_model_index, long rigid_body_index, c_global_material_type *global_material_type);
void update_physics_referenced_object_to_minimum_reference_count(hkReferencedObject const *object);
s_physics_model_constraint_bodies *physics_model_constraint_reference_get_constraint_bodies(s_physics_model_definition *physics_model_definition, s_physics_model_constraint_reference const *reference);
#ifdef TAG_BUILD
tag_block *physics_model_get_primitives(s_physics_model_definition *physics_model, short shape_type);
tag_block const *physics_model_get_primitives(s_physics_model_definition const *physics_model, short shape_type);
s_physics_model_primitive *physics_model_get_primitive(tag_block *primitives, short primitive_index);
s_physics_model_primitive const *physics_model_get_primitive(tag_block const *primitives, short primitive_index);
s_physics_model_primitive *physics_model_get_primitive_from_type_and_index(s_physics_model_definition *physics_model, short shape_type, short primitive_index);
s_physics_model_primitive const *physics_model_get_primitive_from_type_and_index(s_physics_model_definition const *physics_model, short shape_type, short primitive_index);
char const *physics_shape_type_string(short primitive_type);
void physics_model_breakdown_hack(long physics_model_definition_index);
void physics_model_get_type_and_index_from_shape_hack(s_physics_model_definition const *physics_model, hkShape const *shape, short &shape_type, short &shape_index);
#endif

/* ---------- inline code */

/* The user data of a shape that is part of a physics model points to its definition, which is in front of the shape. */
inline s_physics_model_primitive const *hkShape_get_primitive(hkShape const *shape)
{
	s_physics_model_primitive const *primitive = (s_physics_model_primitive const *)shape->getUserData();
	match_assert(PHYSICS_MODEL_DEFINITIONS_H, 842, address_from_pointer(primitive+1)==address_from_pointer(shape));
	return primitive;
}

#endif // __PHYSICS_MODEL_DEFINITIONS_H__
