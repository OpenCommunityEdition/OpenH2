#ifndef __RENDER_MODELS_H__
#define __RENDER_MODELS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/string_ids.h"

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

/* node_matrix places the marker relative to its node, matrix in the world. */
struct object_marker
{
	short node_index;
	real_matrix4x3 node_matrix;
	real_matrix4x3 matrix;
};

/* ---------- prototypes */

long render_model_find_marker_group_by_string(long render_model_index, char const *name);
long render_model_find_marker_group_by_string_id(long render_model_index, string_id name);
long render_model_get_markers_by_string(long render_model_index, char const *name, char const *region_permutation_indices, long const *node_remapping_table, long node_count, real_matrix4x3 const *node_matrices, bool mirrored_flag, object_marker *markers, long maximum_marker_count);
long render_model_get_markers_by_string_id(long render_model_index, string_id name, char const *region_permutation_indices, long const *node_remapping_table, long node_count, real_matrix4x3 const *node_matrices, bool mirrored_flag, object_marker *markers, long maximum_marker_count);
bool render_model_check_shadow_manifold_by_section_pair(long render_model_index, long lower_section_index, long upper_section_index);
bool render_model_check_shadow_manifold(long render_model_index, char const *region_permutation_indices);

/* ---------- globals */

extern bool debug_render_model_no_geometry;
extern bool debug_render_model_markers;
extern bool debug_render_model_all_costs;
extern bool debug_render_model_geometry_usage;
extern bool debug_render_model_texture_usage;
extern bool debug_render_model_collision_surface_counts;
extern bool debug_render_model_collision_vertex_counts;
extern bool debug_render_model_triangle_counts;
extern bool debug_render_model_vertex_counts;
extern bool debug_render_model_point_counts;
extern bool debug_render_model_nodes_old;
extern bool debug_render_model_nodes;
extern bool debug_render_model_names;

#endif // __RENDER_MODELS_H__
