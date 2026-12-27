#pragma once

#include "game/materials.h"
#include "tag_files/tag_groups.h"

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

static_assert(offsetof(s_physics_model_definition, rigid_bodies) == 0x38);
static_assert(offsetof(s_physics_model_definition, nodes) == 0xC8);
static_assert(offsetof(s_physics_model_definition, phantoms) == 0x108);

class hkShape;

struct s_physics_model_rigid_body
{
	short node_index;
	byte unknown02[0x38 - 2];
	hkShape const *shape;
	byte unknown40[0x10];
	byte center_of_mass[0x10];
	byte unknown60[0xA0 - 0x60];
};
static_assert(sizeof(s_physics_model_rigid_body) == 0xA0);

#define physics_model_definition_get(index) ((struct s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, index))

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

static_assert(sizeof(s_physics_model_primitive) == 0x20);

#define PHYSICS_MODEL_DEFINITIONS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\physics_model_definitions.h"
s_physics_model_primitive const *hkShape_get_primitive(hkShape const *shape);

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
