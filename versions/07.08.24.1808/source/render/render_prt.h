#ifndef __RENDER_PRT_H__
#define __RENDER_PRT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"

/* ---------- constants */

enum
{
	k_pca_weights_per_vertex = 4,
	k_prt_sh_order = 3,
	k_prt_sh_coefficient_count = k_prt_sh_order * k_prt_sh_order,
	k_prt_color_channel_count = 3,
	k_maximum_prt_rendered_models = 24
};

/* ---------- forward declarations */

struct rasterizer_vertex_buffer;
struct s_model_skinning;
struct tag_block;

/* ---------- types */

/* The vertices of the buffers with the weights of a model's precomputed radiance transfer. */
struct s_pca_vertex
{
	real cluster_index;
	real weights[k_pca_weights_per_vertex];
};

struct s_compressed_pca_vertex
{
	short cluster_index;
	short unused;
	short weights[k_pca_weights_per_vertex];
};

/* What a model needs for precomputed radiance transfer in this frame. The transforms of all regions are in one piece of memory. */
struct s_per_model_info_new
{
	long object_index;
	short level_of_detail;
	long memory_index;
	long region_transform_offsets[MAXIMUM_REGIONS_PER_MODEL];
	byte region_transform_counts[MAXIMUM_REGIONS_PER_MODEL];
	real_vector3d bump_direction;
};

/* ---------- classes */

class c_prt_manager
{
public:
	static void init_frame(void);
	static bool precompute_pca_new(real_point3d const &object_position, prt_info *info, long level_of_detail, long object_index, s_model_skinning *skinning, long region_count, unsigned char *region_section_indices, long render_model_index);
	static void set_constant_registers_new(prt_info const *info, long object_index, long region_index);

	static long find_render_model(long object_index)
	{
		for (short model_index = 0; model_index < m_num_of_rendered_models; model_index++)
		{
			if (m_model_info_new[model_index].object_index == object_index)
			{
				return model_index;
				break;
			}
		}

		return NONE;
	}

	static bool sample_prt_lighting(long object_index, long region_index, s_pca_vertex const *vertex0, s_pca_vertex const *vertex1, s_pca_vertex const *vertex2, long node_index, real s, real t, real_vector3d *radiosity, real_rgb_color *color);
	static rasterizer_vertex_buffer *get_pca_weights_vb_new(prt_info *info, long object_index, long section_index);

	static bool m_render_sh_dynamic_models;
	static bool m_debug_lightprobes;

private:
	static void interpolotate_sh(real const *a, real const *b, long order, real t, real *result)
	{
		for (long i = 0; i < order * order; i++)
		{
			result[i] = (b[i] - a[i]) * t + a[i];
		}
	}

	static void calculate_incident_lighting_new(real_point3d const &position, tag_block const *lighting_environments, real *red, real *green, real *blue, unsigned char order, real_vector3d *bump_direction);

	static void interpolotate_dir(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result)
	{
		result->i = (b->i - a->i) * t + a->i;
		result->j = (b->j - a->j) * t + a->j;
		result->k = (b->k - a->k) * t + a->k;
	}

	static void compute_pca_new(real const *red, real const *green, real const *blue, prt_info *info, real const *cluster_basis, real *transforms);

	static real m_overide_lightprobe[k_prt_color_channel_count][k_prt_sh_coefficient_count];
	static s_per_model_info_new m_model_info_new[k_maximum_prt_rendered_models];
	static long m_num_of_rendered_models;
	static real m_timer;
	static real m_t;
	static bool m_overide_sampling;
};

#endif // __RENDER_PRT_H__
