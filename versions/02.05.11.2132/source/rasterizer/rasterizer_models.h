#ifndef __RASTERIZER_MODELS_H__
#define __RASTERIZER_MODELS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "models/render_model_definitions.h"

/* ---------- constants */

enum
{
	k_maximum_rasterizer_model_function_values = 4,
	k_maximum_rasterizer_model_change_colors = 2
};

/* flags of the functions that fill s_render_submission_parameters */
enum
{
	_render_submission_parameters_shader_inputs_bit = 0
};

/* ---------- forward declarations */

struct render_lighting;
struct s_model_skinning;
struct s_rasterizer_memory_cost;
struct s_rendered_model_storage;

/* ---------- types */

struct s_render_submission_parameters
{
	long object_index;
	long render_model_index;
	real_matrix4x3 const *node_matrices;
	char const *region_permutation_indices;
	s_rendered_model_storage *rendered_model_storage;
	byte function_value_count;
	byte change_color_count;
	real function_values[k_maximum_rasterizer_model_function_values];
	long function_names[k_maximum_rasterizer_model_function_values];
	pixel32 change_colors[k_maximum_rasterizer_model_change_colors];
};

struct s_rendered_model_info
{
	long object_index;
	long level_of_detail;
	real model_alpha;
	real shadow_alpha;
	long render_model_index;
	real_matrix4x3 const *node_matrices;
	char const *region_permutation_indices;
};

struct s_rasterizer_model_function_value
{
	long name;
	real value;
};

struct s_rasterizer_model_region
{
	short vertex_buffer_index;

	/* made by rasterizer_memory_allocate */
	long planes;
};

struct s_rasterizer_model
{
	long render_model_index;
	real_matrix4x3 const *object_node_matrices;
	short lightmap_index;
	char level_of_detail;
	bool shadow_carmack_reverse;
	bool unused_pad0;
	byte model_alpha;
	byte shadow_alpha;
	byte unused_pad1[4];
	byte function_value_count;
	byte change_color_count;
	s_rasterizer_model_function_value function_values[k_maximum_rasterizer_model_function_values];
	pixel32 change_colors[k_maximum_rasterizer_model_change_colors];
	byte region_section_indices[MAXIMUM_REGIONS_PER_MODEL];
	s_rasterizer_model_region regions[MAXIMUM_REGIONS_PER_MODEL];

	/* made by rasterizer_memory_allocate */
	long skinning_memory_index;

	render_lighting const *lighting;
	bool shadow_manifold;
	real diameter_in_pixels;
	long object_index;
};

/* ---------- prototypes */

s_rasterizer_model_region *rasterizer_model_get_region(s_rasterizer_model *rasterizer_model, long region_index);
s_rasterizer_model_region const *rasterizer_model_get_region_const(s_rasterizer_model const *rasterizer_model, long region_index);
s_model_skinning *rasterizer_model_get_skinning(s_rasterizer_model const *model);
void rasterizer_model_compute_cost(s_rendered_model_info const *info, bool ignore_memory, s_rasterizer_memory_cost *cost);
void rasterizer_model_degrade_level_of_detail(s_rendered_model_info *info);
bool rasterizer_model_process(s_render_submission_parameters const *parameters, s_rendered_model_info const *info, bool shadow_carmack_reverse, s_rasterizer_model *model);
void rasterizer_model_draw(s_rasterizer_model const *model, long object_index);
long rasterizer_model_compute_lightmap_index_from_object(long object_index);

#endif // __RASTERIZER_MODELS_H__
