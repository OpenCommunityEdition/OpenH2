#ifndef __PHYSICS_MODEL_DEFINITIONS_H__
#define __PHYSICS_MODEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_math.h"
#include "physics/havok_sdk_shapes.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_rigid_bodies_per_physics_model = 64,
	k_maximum_materials_per_physics_model = 64,
	k_maximum_shapes_per_physics_model = 64,
	k_maximum_four_vectors_per_physics_model = 4096,
	k_maximum_plane_equations_per_physics_model = 1024,
	k_maximum_inertia_tensors_per_physics_model = 256,
	k_maximum_list_shapes_per_physics_model = 256,
	k_maximum_constraints_per_physics_model = 64,
	k_maximum_mopp_codes_size = MEG
};

enum e_physics_shape_type
{
	_physics_shape_type_sphere = 0,
	_physics_shape_type_pill,
	_physics_shape_type_box,
	_physics_shape_type_triangle,
	_physics_shape_type_polyhedron,
	_physics_shape_type_list,
	_physics_shape_type_mopp,

	k_physics_shape_type_count,

	/* these have a s_physics_model_primitive */
	k_physics_primitive_shape_type_count = _physics_shape_type_list
};

/* ---------- macros */

#define physics_model_definition_get(index) ((s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, index))

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

struct s_physics_model_rigid_body
{
	short node_index;
	short region_index;
	short permutation_index;
	short pad;
	word flags;
	short motion_type;
	real inertia_tensor_scale;
	real linear_damping;
	real angular_damping;
	hkShape *shape;
	real mass;
	hkVector4 center_of_mass;
	hkMatrix3 inertia_tensor;
};

/* The user data of a shape points to the primitive in front of it. */
struct s_physics_model_primitive
{
	string_id name;
	short material_index;
	word flags;
	real relative_mass_scale;
	real friction;
	real restitution;
	real volume;
	real mass;
	short mass_distribution_index;
	short pad;
};

struct s_physics_model_sphere :
	public s_physics_model_primitive
{
	hkSphereShape sphere_shape;
	hkTransformShape transform_shape;
};

struct s_physics_model_pill :
	public s_physics_model_primitive
{
	hkLineSegmentShape pill_shape;
};

struct s_physics_model_box :
	public s_physics_model_primitive
{
	hkBoxShape box_shape;
	hkTransformShape transform_shape;
};

struct s_physics_model_triangle :
	public s_physics_model_primitive
{
	hkTriangleShape triangle_shape;
};

struct s_physics_model_polyhedron :
	public s_physics_model_primitive
{
	hkConvexVerticesShape polyhedron_shape;
};

struct s_physics_model_material
{
	string_id name;
	string_id global_name;
};

/* The inertia tensor is that of a mass of one. */
struct s_physics_model_mass_distribution
{
	hkVector4 center_of_mass;
	hkMatrix3 inertia_tensor;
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
	string_id name;
	short pad;
	short parent_node_index;
	short next_sibling_node_index;
	short first_child_node_index;
};

struct s_physics_model_definition
{
	unsigned long flags;
	real mass;
	byte unused08[0x38];
	tag_block rigid_bodies;                       /* s_physics_model_rigid_body */
	tag_block materials;                          /* s_physics_model_material */
	tag_block spheres;                            /* s_physics_model_sphere */
	tag_block pills;                              /* s_physics_model_pill */
	tag_block boxes;                              /* s_physics_model_box */
	tag_block triangles;                          /* s_physics_model_triangle */
	tag_block polyhedra;                          /* s_physics_model_polyhedron */
	tag_block polyhedron_vertices;                /* hkConvexVerticesShape::FourVectors */
	tag_block polyhedron_planes;                  /* hkVector4 */
	tag_block mass_distributions;                 /* s_physics_model_mass_distribution */
	tag_block lists;                              /* hkListShape */
	tag_block list_shapes;                        /* hkShape * */
	tag_block mopps;                              /* hkMoppBvTreeShape */
	tag_data mopp_codes;                          /* hkMoppCode */
	tag_block hinge_constraints;
	tag_block ragdoll_constraints;
	tag_block regions;                            /* s_physics_model_region */
	tag_block nodes;                              /* s_physics_model_node */
	tag_block import_info;                        /* tag_import_info */
	tag_block errors;                             /* error_report_category */
};

/* ---------- prototypes */

void physics_model_fixup(long physics_model_definition_index, bool vtables_only);
hkShape *physics_model_fixup_shape_pointer(s_physics_model_definition const *physics_model, hkShape const *shape);
hkShape *physics_model_get_shape_from_type_and_index(s_physics_model_definition const *physics_model, short shape_type, short shape_index);
hkShape const *shape_pointer_from_type_and_index(short shape_type, short shape_index);
short shape_type_from_pointer(hkShape const *shape);
short shape_index_from_pointer(hkShape const *shape);

tag_block *physics_model_get_primitives(s_physics_model_definition *physics_model, short shape_type);
tag_block const *physics_model_get_primitives(s_physics_model_definition const *physics_model, short shape_type);
s_physics_model_primitive *physics_model_get_primitive(tag_block *primitives, short primitive_index);
s_physics_model_primitive const *physics_model_get_primitive(tag_block const *primitives, short primitive_index);
char const *physics_shape_type_string(short primitive_type);

#ifdef TAG_BUILD
void physics_model_get_type_and_index_from_shape_hack(s_physics_model_definition const *physics_model, hkShape const *shape, short &shape_type, short &shape_index);
void physics_model_breakdown_hack(long physics_model_definition_index);
#endif

/* ---------- code */

inline s_physics_model_primitive const *hkShape_get_primitive(hkShape const *shape)
{
	s_physics_model_primitive const *primitive = (s_physics_model_primitive const *)shape->getUserData();

	match_assert("..\\..\\source\\physics\\physics_model_definitions.h", 361, address_from_pointer(primitive+1)==address_from_pointer(shape));

	return primitive;
}

#endif // __PHYSICS_MODEL_DEFINITIONS_H__
