#ifndef __MODELS_H__
#define __MODELS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum string_id;
struct real_matrix4x3;
struct real_orientation;
union real_point3d;
union real_vector3d;
struct render_model_definition;

/* ---------- types */

/* What an object keeps about each region of its model. */
struct object_region_information
{
	char variant_permutation_index;
	char region_state;
	byte region_state_properties;
	byte pad03;
	long looping_effect_index;
};

/* ---------- prototypes */

long model_find_variant_by_name(long model_index, string_id variant_name);
long model_find_region_by_name(long model_index, string_id region_name);
long model_find_permutation_by_name(long model_index, long region_index, string_id permutation_name);
void model_set_region_permutation_direct(long model_index, long region_index, long permutation_index, char *region_permutation_indices, object_region_information *region_information);
void model_select_initial_permutation(long model_index, long variant_index, long region_count, char *region_permutation_indices, object_region_information *region_information, long disabled_regions);
bool model_set_state_or_property_per_region(long object_index, long model_index, long variant_index, long specified_region_index, long model_state, bool force_new_state, long property_flag_index, short region_property_flag_value_bit_vector, long region_count, char *region_permutation_indices, object_region_information *region_information);
long model_find_region_by_physics_region_index(long model_index, long physics_model_region_index);
void model_adjust_node_matrices_children_recursive(render_model_definition const *render_model, real_matrix4x3 const *adjustment_matrix, long root_node_index, long node_matrices_count, real_matrix4x3 *node_matrices);
void model_get_node_orientations(render_model_definition const *render_model, long node_orientation_count, real_orientation *node_orientations);
void model_node_matrices_from_orientations(render_model_definition const *render_model, long node_matrices_count, real_matrix4x3 *node_matrices, long node_orientations_count, real_orientation const *node_orientations, real_point3d const *origin, real_vector3d const *forward, real_vector3d const *up);
real_matrix4x3 const *model_get_default_inverse_matrix(render_model_definition const *render_model, long node_index);
long model_find_node(long model_index, string_id name);
long model_find_node(long model_index, char const *name);
long model_find_node_from_list(long model_index, char const **names);
bool model_has_animation(long model_index);
render_model_definition *model_get_render_model(long model_index);
long model_get_animation_graph_index(long model_index);

#endif // __MODELS_H__
