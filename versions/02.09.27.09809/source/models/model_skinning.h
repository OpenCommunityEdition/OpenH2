#ifndef __MODEL_SKINNING_H__
#define __MODEL_SKINNING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"

/* ---------- constants */

enum
{
	k_maximum_skinning_nodes_per_section = 40,
	k_maximum_skinning_matrices = MAXIMUM_NODES_PER_MODEL + MAXIMUM_REGIONS_PER_MODEL * k_maximum_skinning_nodes_per_section
};

/* ---------- types */

/* A 4x3 matrix by rows: x holds the i components of the axes and the x of the position. */
struct s_model_skinning_matrix
{
	real_vector4d x;
	real_vector4d y;
	real_vector4d z;
};

struct s_model_skinning_region
{
	short first_matrix_index;
	word matrix_count;
};

/* The matrices of the nodes come first (only the root's if the model forces node maps), then those of each region with a node map. */
struct s_model_skinning
{
	word base_node_matrix_count;
	word region_count;
	s_model_skinning_region regions[MAXIMUM_REGIONS_PER_MODEL];
	s_model_skinning_matrix matrices[k_maximum_skinning_matrices];
};

/* ---------- prototypes */

long render_model_get_skinning_matrix_count(long render_model_index, long level_of_detail, byte const *region_section_indices);
long render_model_get_skinning_size_in_bytes(long skinning_matrix_count);
long render_model_build_skinning_for_base_nodes(long render_model_index, real_matrix4x3 const *object_node_matrices, s_model_skinning_matrix *base_node_matrices);
void render_model_build_skinning(long object_index, long render_model_index, real_matrix4x3 const *input_object_node_matrices, byte const *region_section_indices, long level_of_detail, bool first_person, long expected_total_matrix_count, s_model_skinning *skinning);
s_model_skinning_matrix const *model_skinning_get_region_matrices(s_model_skinning const *skinning, long region_index, long *count);
s_model_skinning_matrix const *model_skinning_get_rigid_region_matrix(s_model_skinning const *skinning, long region_index);
s_model_skinning_matrix const *model_skinning_get_node_matrix(s_model_skinning const *skinning, long node_index, real_matrix4x3 *result);
void model_skinning_inverse_transform_normal(s_model_skinning const *skinning, long node_index, real_vector3d const *normal, real_vector3d *result);
void model_skinning_inverse_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result);
void model_skinning_transform_normal(s_model_skinning const *skinning, long node_index, real_vector3d const *normal, real_vector3d *result);
void model_skinning_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result);
void model_skinning_build_blended_matrix(s_model_skinning const *skinning, byte const *node_indices, real const *node_weights, long node_index_count, real_matrix4x3 *result);

/* ---------- globals */

extern bool debug_render_model_skinning_disable;

#endif // __MODEL_SKINNING_H__
