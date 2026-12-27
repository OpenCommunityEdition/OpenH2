/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "math/spherical_harmonics.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "render/render_debug.h"
#include "render/render_prt.h"
#include "scenario/scenario.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"



/* ---------- constants */

#define THIS_FILE "..\\render\\render_prt.cpp"

enum
{
	k_maximum_prt_sh_order = 4,
	k_maximum_prt_sh_coefficient_count = k_maximum_prt_sh_order * k_maximum_prt_sh_order,
	k_maximum_prt_transforms_per_region = 2,
	k_reals_per_vertex_register = 4,

	/* the mean color, and the weights of the principal components for red, green and blue */
	k_prt_registers_per_cluster = 4,
	k_maximum_prt_clusters = 10
};

enum
{
	_prt_bump_direction_register = 68,
	_prt_constants_register,
	_prt_transforms_register
};

/* ---------- globals */

real c_prt_manager::m_overide_lightprobe[k_prt_color_channel_count][k_prt_sh_coefficient_count];
s_per_model_info_new c_prt_manager::m_model_info_new[k_maximum_prt_rendered_models];
long c_prt_manager::m_num_of_rendered_models;
real c_prt_manager::m_timer;
real c_prt_manager::m_t;
bool c_prt_manager::m_overide_sampling;
bool c_prt_manager::m_render_sh_dynamic_models;
bool c_prt_manager::m_debug_lightprobes;

/* ---------- public code */

inline real clamp(real value, real minimum, real maximum)
{
	real result = value;

	if (value > maximum)
	{
		result = maximum;
	}

	if (value < minimum)
	{
		result = minimum;
	}

	return result;
}

/* Returns how far along the segment the point is, as a fraction that can be outside of 0 to 1. */
inline real closest_point_to_segment(real_point3d const &point, real_point3d const &segment_start, real_point3d const &segment_end)
{
	real_vector3d p_to_start;
	real_vector3d end_to_start;
	real length;
	real t;

	vector_from_points3d(&point, &segment_start, &p_to_start);
	vector_from_points3d(&segment_end, &segment_start, &end_to_start);
	length = magnitude3d(&end_to_start);
	t = 0.0f;

	if (length > k_real_epsilon)
	{
		scale_vector3d(&end_to_start, (real)(1.0f / length), &end_to_start);
		t = dot_product3d(&end_to_start, &p_to_start) / length;
	}

	return t;
}

inline long calculate_prt_transforms_count(s_per_model_info_new *model_info, s_model_skinning *skinning, short region_count, long transform_size)
{
	long total_count = 0;

	for (long region_index = 0; region_index < region_count; region_index++)
	{
		model_info->region_transform_offsets[region_index] = total_count * transform_size;

		long count = skinning->regions[region_index].matrix_count;

		match_assert(THIS_FILE, 308, count <= 4 && count>=0);

		if (count > k_maximum_prt_transforms_per_region)
		{
			count = k_maximum_prt_transforms_per_region;
		}

		model_info->region_transform_counts[region_index] = (byte)count;
		total_count += count;
	}

	return total_count;
}

inline void s_model_skinning_matrix_to_real_matrix4x3(s_model_skinning_matrix const *skinning_matrix, real_matrix4x3 *matrix)
{
	matrix->forward.i = skinning_matrix->x.i;
	matrix->left.i = skinning_matrix->x.j;
	matrix->up.i = skinning_matrix->x.k;
	matrix->position.x = skinning_matrix->x.l;
	matrix->forward.j = skinning_matrix->y.i;
	matrix->left.j = skinning_matrix->y.j;
	matrix->up.j = skinning_matrix->y.k;
	matrix->position.y = skinning_matrix->y.l;
	matrix->forward.k = skinning_matrix->z.i;
	matrix->left.k = skinning_matrix->z.j;
	matrix->up.k = skinning_matrix->z.k;
	matrix->position.z = skinning_matrix->z.l;
	matrix->scale = 1.0f;
}

inline real_point3d const *get_region_node_position(byte *region_section_indices, long render_model_index, long object_index, long region_index, long node_map_index)
{
	real_point3d const *position = NULL;

	if (render_model_index != NONE)
	{
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
		long section_index = region_section_indices[region_index];
		render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

		if (geometry_cache_block_load(&section->block_info))
		{
			render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
			byte node_index = *TAG_BLOCK_GET_ELEMENT(&section_data->node_map, node_map_index, byte);
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_count);
			match_assert(THIS_FILE, 349, node_matrices);

			position = &node_matrices[node_index].position;
		}
	}

	return position;
}

void c_prt_manager::init_frame(void)
{
	for (long i = 0; i < k_maximum_prt_rendered_models; i++)
	{
		m_model_info_new[i].memory_index = NONE;
		m_model_info_new[i].level_of_detail = NONE;
		m_model_info_new[i].object_index = NONE;
		csmemset(m_model_info_new[i].region_transform_offsets, 0, sizeof(m_model_info_new[i].region_transform_offsets));
		csmemset(m_model_info_new[i].region_transform_counts, 0, sizeof(m_model_info_new[i].region_transform_counts));
	}

	m_num_of_rendered_models = 0;

	if (rasterizer_lightmaps_available())
	{
		structure_lightmap *lightmap = global_structure_lightmap_get();
		structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		long environment_count = group->lighting_environments.count;

		if (environment_count > 0)
		{
			for (long environment_index = 0; environment_index < environment_count; environment_index++)
			{
				structure_lightmap_lighting_environment *environment = TAG_BLOCK_GET_ELEMENT(&group->lighting_environments, environment_index, structure_lightmap_lighting_environment);

				if (environment->rotation_speed != 0.0f)
				{
					real_matrix3x3 rotation;
					real out[k_prt_sh_coefficient_count];

					matrix3x3_from_axis_and_angle(&rotation, &environment->rotation_axis, sinf(environment->rotation_speed), cosf(environment->rotation_speed));
					sh_rotate(out, k_prt_sh_order, &rotation, environment->red_coefficients);
					csmemcpy(environment->red_coefficients, out, sizeof(out));
					sh_rotate(out, k_prt_sh_order, &rotation, environment->green_coefficients);
					csmemcpy(environment->green_coefficients, out, sizeof(out));
					sh_rotate(out, k_prt_sh_order, &rotation, environment->blue_coefficients);
					csmemcpy(environment->blue_coefficients, out, sizeof(out));
				}
			}

			if (lightmap->light_probe_interpolation_override > 0.0f)
			{
				m_overide_sampling = true;

				real last_time = m_timer;
				m_timer = rasterizer_time_get();
				real elapsed_time = m_timer - last_time;

				m_t += elapsed_time / lightmap->light_probe_interpolation_override;
				m_t -= (long)m_t;

				if (m_t < 0.0f)
				{
					m_t = 0.0f;
				}

				if (environment_count == 1)
				{
					structure_lightmap_lighting_environment *environment = TAG_BLOCK_GET_ELEMENT(&group->lighting_environments, 0, structure_lightmap_lighting_environment);

					csmemcpy(m_overide_lightprobe[0], environment->red_coefficients, sizeof(m_overide_lightprobe[0]));
					csmemcpy(m_overide_lightprobe[1], environment->green_coefficients, sizeof(m_overide_lightprobe[1]));
					csmemcpy(m_overide_lightprobe[2], environment->blue_coefficients, sizeof(m_overide_lightprobe[2]));
				}
				else
				{
					real interval = 1.0f / (environment_count - 1);
					long interval_index = (long)(m_t / interval);
					real t = (m_t - interval_index * interval) / interval;
					long first_index = interval_index;
					long end_index = interval_index + 1;
					structure_lightmap_lighting_environment *environment0 = TAG_BLOCK_GET_ELEMENT(&group->lighting_environments, first_index, structure_lightmap_lighting_environment);
					structure_lightmap_lighting_environment *environment1 = TAG_BLOCK_GET_ELEMENT(&group->lighting_environments, end_index, structure_lightmap_lighting_environment);

					interpolotate_sh(environment0->red_coefficients, environment1->red_coefficients, k_prt_sh_order, t, m_overide_lightprobe[0]);
					interpolotate_sh(environment0->green_coefficients, environment1->green_coefficients, k_prt_sh_order, t, m_overide_lightprobe[1]);
					interpolotate_sh(environment0->blue_coefficients, environment1->blue_coefficients, k_prt_sh_order, t, m_overide_lightprobe[2]);
				}
			}
			else
			{
				m_overide_sampling = false;
			}
		}
	}
}

void c_prt_manager::calculate_incident_lighting_new(real_point3d const &position, tag_block const *lighting_environments, real *red, real *green, real *blue, byte order, real_vector3d *bump_direction)
{
	structure_lightmap *lightmap = global_structure_lightmap_get();
	structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
	match_assert(THIS_FILE, 152, lightmap_group);
	long environment_count = lightmap_group->lighting_environments.count;

	if (lightmap_group->lighting_environments.count > 0)
	{
		if (!m_overide_sampling)
		{
			if (environment_count == 1)
			{
				structure_lightmap_lighting_environment *env = TAG_BLOCK_GET_ELEMENT(lighting_environments, 0, structure_lightmap_lighting_environment);
				match_assert(THIS_FILE, 162, env);
				match_assert(THIS_FILE, 163, order*order < INT_MAX/sizeof(real));
				match_assert(THIS_FILE, 164, order*order <= _countof(env->red_coefficients));

				csmemcpy(red, env->red_coefficients, order * order * sizeof(real));
				csmemcpy(green, env->green_coefficients, order * order * sizeof(real));
				csmemcpy(blue, env->blue_coefficients, order * order * sizeof(real));
				*bump_direction = env->bump_direction;

				if (m_debug_lightprobes)
				{
					render_debug_line(true, &position, &env->sample_point, global_real_argb_yellow);
				}
			}
			else
			{
				real fraction = 0.0f;
				structure_lightmap_lighting_environment *closest_probe;
				structure_lightmap_lighting_environment *opposite_probe;
				real closest_distance = 1048576.0f;
				long best_index = 0;

				for (long environment_index = 0; environment_index < environment_count; environment_index++)
				{
					structure_lightmap_lighting_environment *environment = TAG_BLOCK_GET_ELEMENT(lighting_environments, environment_index, structure_lightmap_lighting_environment);
					real distance_squared = distance_squared3d(&environment->sample_point, &position);

					if (distance_squared < closest_distance)
					{
						closest_distance = distance_squared;
						best_index = environment_index;
					}
				}

				closest_distance = 1048576.0f;
				closest_probe = TAG_BLOCK_GET_ELEMENT(lighting_environments, best_index, structure_lightmap_lighting_environment);

				real_vector3d closest_to_point;
				vector_from_points3d(&closest_probe->sample_point, &position, &closest_to_point);

				/* the closest one on the other side of the position */
				long opposite_probe_index = NONE;

				for (long environment_index = 0; environment_index < environment_count; environment_index++)
				{
					structure_lightmap_lighting_environment *environment = TAG_BLOCK_GET_ELEMENT(lighting_environments, environment_index, structure_lightmap_lighting_environment);

					if (environment_index != best_index)
					{
						real_vector3d second_to_point;
						vector_from_points3d(&environment->sample_point, &position, &second_to_point);

						if (dot_product3d(&closest_to_point, &second_to_point) <= 0.0f)
						{
							real distance_squared = distance_squared3d(&environment->sample_point, &position);

							if (distance_squared < closest_distance)
							{
								closest_distance = distance_squared;
								opposite_probe_index = environment_index;
							}
						}
					}
				}

				closest_probe = TAG_BLOCK_GET_ELEMENT(lighting_environments, best_index, structure_lightmap_lighting_environment);
				opposite_probe = opposite_probe_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(lighting_environments, opposite_probe_index, structure_lightmap_lighting_environment);

				if (opposite_probe)
				{
					fraction = closest_point_to_segment(position, closest_probe->sample_point, opposite_probe->sample_point);

					if (fraction <= 0.0f)
					{
						csmemcpy(red, closest_probe->red_coefficients, order * order * sizeof(real));
						csmemcpy(green, closest_probe->green_coefficients, order * order * sizeof(real));
						csmemcpy(blue, closest_probe->blue_coefficients, order * order * sizeof(real));
						*bump_direction = closest_probe->bump_direction;
					}
					else if (fraction >= 1.0f)
					{
						csmemcpy(red, opposite_probe->red_coefficients, order * order * sizeof(real));
						csmemcpy(green, opposite_probe->green_coefficients, order * order * sizeof(real));
						csmemcpy(blue, opposite_probe->blue_coefficients, order * order * sizeof(real));
						*bump_direction = opposite_probe->bump_direction;
					}
					else
					{
						interpolotate_sh(closest_probe->red_coefficients, opposite_probe->red_coefficients, order, fraction, red);
						interpolotate_sh(closest_probe->green_coefficients, opposite_probe->green_coefficients, order, fraction, green);
						interpolotate_sh(closest_probe->blue_coefficients, opposite_probe->blue_coefficients, order, fraction, blue);
						interpolotate_dir(&closest_probe->bump_direction, &opposite_probe->bump_direction, fraction, bump_direction);
					}
				}
				else
				{
					csmemcpy(red, closest_probe->red_coefficients, order * order * sizeof(real));
					csmemcpy(green, closest_probe->green_coefficients, order * order * sizeof(real));
					csmemcpy(blue, closest_probe->blue_coefficients, order * order * sizeof(real));
					*bump_direction = closest_probe->bump_direction;
				}

				if (m_debug_lightprobes)
				{
					if (opposite_probe)
					{
						real_point3d interpolated_point;

						points_interpolate(&closest_probe->sample_point, &opposite_probe->sample_point, fraction, &interpolated_point);
						render_debug_line(true, &closest_probe->sample_point, &opposite_probe->sample_point, global_real_argb_white);
						render_debug_line(true, &position, &interpolated_point, global_real_argb_yellow);
					}
					else
					{
						render_debug_line(true, &position, &closest_probe->sample_point, global_real_argb_purple);
					}
				}
			}
		}
		else
		{
			csmemcpy(red, m_overide_lightprobe[0], sizeof(m_overide_lightprobe[0]));
			csmemcpy(green, m_overide_lightprobe[1], sizeof(m_overide_lightprobe[1]));
			csmemcpy(blue, m_overide_lightprobe[2], sizeof(m_overide_lightprobe[2]));
		}
	}
	else
	{
		real_vector3d dir;

		dir.i = 0.0f;
		dir.j = 0.0f;
		dir.k = -1.0f;
		sh_eval_directional_light(order, &dir, 0.0f, 1.0f, 0.0f, red, green, blue);
	}
}

bool c_prt_manager::precompute_pca_new(real_point3d const &object_position, prt_info *info, long level_of_detail, long object_index, s_model_skinning *skinning, long region_count, byte *region_section_indices, long render_model_index)
{
	bool result = true;
	bool computed = false;

	for (short model_index = 0; model_index < m_num_of_rendered_models; model_index++)
	{
		if (m_model_info_new[model_index].object_index == object_index)
		{
			computed = true;
			continue;
		}
	}

	if (!computed && m_num_of_rendered_models < k_maximum_prt_rendered_models)
	{
		real red_sh[k_maximum_prt_sh_coefficient_count];
		real green_sh[k_maximum_prt_sh_coefficient_count];
		real blue_sh[k_maximum_prt_sh_coefficient_count];

		m_model_info_new[m_num_of_rendered_models].object_index = object_index;
		m_model_info_new[m_num_of_rendered_models].level_of_detail = (short)level_of_detail;

		bool use_lightmaps = rasterizer_lightmaps_available();

		if (!use_lightmaps)
		{
			real_vector3d dir;

			dir.i = 0.0f;
			dir.j = 0.0f;
			dir.k = -1.0f;
			sh_eval_directional_light(info->m_sh_order, &dir, 1.0f, 1.0f, 1.0f, red_sh, green_sh, blue_sh);
		}

		real *basis_data = TAG_BLOCK_GET_ELEMENT(&info->cluster_basis, 0, real);
		long lod_info_index = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - level_of_detail - 1 < info->lod_info.count - 1 ? NUMBER_OF_GEOMETRY_DETAIL_LEVELS - level_of_detail - 1 : info->lod_info.count - 1;
		prt_lod_info *lod_info = TAG_BLOCK_GET_ELEMENT(&info->lod_info, lod_info_index, prt_lod_info);
		long cluster_offset = lod_info->cluster_offset;
		real *current_basis = basis_data + cluster_offset;
		long memory_size = 0;
		bool uses_color = true;
		long num_channels = uses_color ? k_prt_color_channel_count : 1;
		long region_size = info->number_of_clusters * (info->pca_vectors_per_cluster * num_channels + k_reals_per_vertex_register);

		memory_size = calculate_prt_transforms_count(&m_model_info_new[m_num_of_rendered_models], skinning, (short)region_count, region_size) * region_size * sizeof(real);

		if (memory_size)
		{
			long memory_index = rasterizer_memory_allocate(_rasterizer_memory_pool_CPU, 1, memory_size);

			if (memory_index != NONE)
			{
				real *transforms = (real *)rasterizer_memory_get(memory_index);
				real red_sh_local[k_maximum_prt_sh_coefficient_count];
				real green_sh_local[k_maximum_prt_sh_coefficient_count];
				real blue_sh_local[k_maximum_prt_sh_coefficient_count];

				m_model_info_new[m_num_of_rendered_models].memory_index = memory_index;

				for (long region_index = 0; region_index < region_count; region_index++)
				{
					long count = 0;
					s_model_skinning_matrix const *matrices = model_skinning_get_region_matrices(skinning, region_index, &count);

					if (count)
					{
						real_matrix4x3 local_transform;

						s_model_skinning_matrix_to_real_matrix4x3(matrices, &local_transform);

						if (use_lightmaps)
						{
							structure_lightmap *lightmap = global_structure_lightmap_get();
							structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
							real_point3d const *position = get_region_node_position(region_section_indices, render_model_index, object_index, region_index, 0);

							if (position)
							{
								calculate_incident_lighting_new(*position, &group->lighting_environments, red_sh, green_sh, blue_sh, (byte)info->m_sh_order, &m_model_info_new[m_num_of_rendered_models].bump_direction);
							}
						}

						real_matrix3x3 local_transform_inv;

						matrix3x3_inverse(&local_transform.matrix3x3, matrix3x3_determinant(&local_transform.matrix3x3), &local_transform_inv);
						sh_rotate(red_sh_local, k_prt_sh_order, &local_transform_inv, red_sh);
						sh_rotate(green_sh_local, k_prt_sh_order, &local_transform_inv, green_sh);
						sh_rotate(blue_sh_local, k_prt_sh_order, &local_transform_inv, blue_sh);
						compute_pca_new(red_sh_local, green_sh_local, blue_sh_local, info, current_basis, transforms);
						transforms += region_size;

						if (count > 1)
						{
							s_model_skinning_matrix_to_real_matrix4x3(matrices + 1, &local_transform);
							matrix3x3_inverse(&local_transform.matrix3x3, matrix3x3_determinant(&local_transform.matrix3x3), &local_transform_inv);

							if (use_lightmaps)
							{
								structure_lightmap *lightmap = global_structure_lightmap_get();
								structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
								real_point3d const *position = get_region_node_position(region_section_indices, render_model_index, object_index, region_index, 1);

								if (position)
								{
									calculate_incident_lighting_new(*position, &group->lighting_environments, red_sh, green_sh, blue_sh, (byte)info->m_sh_order, &m_model_info_new[m_num_of_rendered_models].bump_direction);
								}
							}

							sh_rotate(red_sh_local, k_prt_sh_order, &local_transform_inv, red_sh);
							sh_rotate(green_sh_local, k_prt_sh_order, &local_transform_inv, green_sh);
							sh_rotate(blue_sh_local, k_prt_sh_order, &local_transform_inv, blue_sh);
							compute_pca_new(red_sh_local, green_sh_local, blue_sh_local, info, current_basis, transforms);
							transforms += region_size;
						}
					}
				}

				m_num_of_rendered_models++;
			}
			else
			{
				result = false;
			}
		}
	}

	return result;
}

void c_prt_manager::compute_pca_new(real const *red, real const *green, real const *blue, prt_info *info, real const *cluster_basis, real *transforms)
{
	real *region_transforms = transforms;
	bool uses_color = true;
	long num_channels = uses_color ? k_prt_color_channel_count : 1;
	long number_of_coefficients = info->m_sh_order * info->m_sh_order;
	long basis_size = number_of_coefficients * num_channels;
	long cluster_size = (info->pca_vectors_per_cluster + 1) * basis_size;
	long channel_size = (uses_color ? 1 : 0) * number_of_coefficients;

	for (long cluster_index = 0; cluster_index < info->number_of_clusters; cluster_index++)
	{
		match_vassert(THIS_FILE, 573, info->m_sh_order==3, "info->m_sh_order== 3");

		real mean_red = sh_dot_order3(&cluster_basis[cluster_index * cluster_size + 0 * channel_size], red);
		real mean_green = sh_dot_order3(&cluster_basis[cluster_index * cluster_size + channel_size], green);
		real mean_blue = sh_dot_order3(&cluster_basis[cluster_index * cluster_size + 2 * channel_size], blue);

		region_transforms[(info->pca_vectors_per_cluster * k_prt_color_channel_count + k_reals_per_vertex_register) * cluster_index] = mean_red;
		region_transforms[(info->pca_vectors_per_cluster * k_prt_color_channel_count + k_reals_per_vertex_register) * cluster_index + 1] = mean_green;
		region_transforms[(info->pca_vectors_per_cluster * k_prt_color_channel_count + k_reals_per_vertex_register) * cluster_index + 2] = mean_blue;

		real *pca_vectors = &region_transforms[(info->pca_vectors_per_cluster * k_prt_color_channel_count + k_reals_per_vertex_register) * cluster_index + k_reals_per_vertex_register];

		for (long vector_index = 0; vector_index < info->pca_vectors_per_cluster; vector_index++)
		{
			long basis_offset = cluster_index * cluster_size + (vector_index + 1) * basis_size;
			real r_pca_coefficient = sh_dot_order3(&cluster_basis[basis_offset + 0 * channel_size], red);
			real g_pca_coefficient = sh_dot_order3(&cluster_basis[basis_offset + channel_size], green);
			real b_pca_coefficient = sh_dot_order3(&cluster_basis[basis_offset + 2 * channel_size], blue);

			pca_vectors[0 * info->pca_vectors_per_cluster + vector_index] = r_pca_coefficient;
			pca_vectors[info->pca_vectors_per_cluster + vector_index] = g_pca_coefficient;
			pca_vectors[2 * info->pca_vectors_per_cluster + vector_index] = b_pca_coefficient;
		}
	}
}

void c_prt_manager::set_constant_registers_new(prt_info const *info, long object_index, long region_index)
{
	long model_index = find_render_model(object_index);

	if (model_index != NONE)
	{
		real *transforms = (real *)rasterizer_memory_get(m_model_info_new[model_index].memory_index);
		transforms += m_model_info_new[model_index].region_transform_offsets[region_index];

		long transform_size = info->number_of_clusters * (info->pca_vectors_per_cluster * k_prt_color_channel_count + k_reals_per_vertex_register);
		long region_transform_count = MIN(m_model_info_new[model_index].region_transform_counts[region_index], k_maximum_prt_transforms_per_region);

		if (region_transform_count > 0)
		{
			long register_count = transform_size * region_transform_count / k_reals_per_vertex_register;
			long transforms_register = _prt_transforms_register;

			real_vector4d one_cons;

			one_cons.i = 1.0f;
			one_cons.j = (real)k_prt_registers_per_cluster;
			one_cons.k = 10200.5f;
			one_cons.l = 1.001f / 255.0f;

			/* the last component is whatever follows the direction */
			rasterizer_submit_vertex_shader_constants(_prt_bump_direction_register, &m_model_info_new[model_index].bump_direction, 1, true);
			rasterizer_submit_vertex_shader_constants(_prt_constants_register, &one_cons, 1, true);
			rasterizer_submit_vertex_shader_constants(transforms_register, transforms, register_count, true);
		}
	}
}

bool c_prt_manager::sample_prt_lighting(long object_index, long region_index, s_pca_vertex const *vertex0, s_pca_vertex const *vertex1, s_pca_vertex const *vertex2, long node_index, real s, real t, real_vector3d *radiosity, real_rgb_color *color)
{
	bool result = false;
	long rendered_model_index = NONE;

	for (short model_index = 0; model_index < m_num_of_rendered_models; model_index++)
	{
		if (m_model_info_new[model_index].object_index == object_index)
		{
			rendered_model_index = model_index;
			break;
		}
	}

	if (rendered_model_index != NONE)
	{
		*radiosity = m_model_info_new[rendered_model_index].bump_direction;
		scale_vector3d(radiosity, 0.8f, radiosity);

		real_rgb_color colors[3];
		real *data = (real *)rasterizer_memory_get(m_model_info_new[rendered_model_index].memory_index);
		data += m_model_info_new[rendered_model_index].region_transform_offsets[region_index];

		/* an original bug: compute_pca_new packs info->number_of_clusters clusters, so with fewer than the maximum the second node is read from the wrong place */
		long region_size = k_maximum_prt_clusters * k_prt_registers_per_cluster * k_reals_per_vertex_register;

		if (node_index > m_model_info_new[rendered_model_index].region_transform_counts[region_index] - 1)
		{
			node_index = 0;
		}

		data += region_size * node_index;

		s_pca_vertex const *pca_vectors[3];

		pca_vectors[0] = vertex0;
		pca_vectors[1] = vertex1;
		pca_vectors[2] = vertex2;

		for (long vertex_index = 0; vertex_index < 3; vertex_index++)
		{
			real_vector4d const *cluster = (real_vector4d const *)data + (long)pca_vectors[vertex_index]->cluster_index * k_prt_registers_per_cluster;

			colors[vertex_index].red = pca_vectors[vertex_index]->weights[0] * cluster[1].i + pca_vectors[vertex_index]->weights[1] * cluster[1].j + pca_vectors[vertex_index]->weights[2] * cluster[1].k + pca_vectors[vertex_index]->weights[3] * cluster[1].l + cluster[0].i;
			colors[vertex_index].green = pca_vectors[vertex_index]->weights[0] * cluster[2].i + pca_vectors[vertex_index]->weights[1] * cluster[2].j + pca_vectors[vertex_index]->weights[2] * cluster[2].k + pca_vectors[vertex_index]->weights[3] * cluster[2].l + cluster[0].j;
			colors[vertex_index].blue = pca_vectors[vertex_index]->weights[0] * cluster[3].i + pca_vectors[vertex_index]->weights[1] * cluster[3].j + pca_vectors[vertex_index]->weights[2] * cluster[3].k + pca_vectors[vertex_index]->weights[3] * cluster[3].l + cluster[0].k;
		}

		color->red = clamp(shade_scalar(colors[0].red, colors[1].red, colors[2].red, s, t), 0.0f, 1.0f);
		color->green = clamp(shade_scalar(colors[0].green, colors[1].green, colors[2].green, s, t), 0.0f, 1.0f);
		color->blue = clamp(shade_scalar(colors[0].blue, colors[1].blue, colors[2].blue, s, t), 0.0f, 1.0f);
		result = true;
	}
	else
	{
		result = false;
	}

	return result;
}

rasterizer_vertex_buffer *c_prt_manager::get_pca_weights_vb_new(prt_info *info, long object_index, long section_index)
{
	long model_index = find_render_model(object_index);

	if (model_index != NONE)
	{
		long detail_level = m_model_info_new[model_index].level_of_detail;
		long lod_index = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - detail_level - 1 < info->lod_info.count - 1 ? NUMBER_OF_GEOMETRY_DETAIL_LEVELS - detail_level - 1 : info->lod_info.count - 1;
		prt_lod_info *lod_info = TAG_BLOCK_GET_ELEMENT(&info->lod_info, lod_index, prt_lod_info);
		long section_pca_data_offset = 0;
		long vertex_offset = 0;
		bool found = false;

		for (long section_info_index = 0; section_info_index < lod_info->section_info.count; section_info_index++)
		{
			prt_section_info *section_info = TAG_BLOCK_GET_ELEMENT(&lod_info->section_info, section_info_index, prt_section_info);

			if (section_info->section_index == section_index)
			{
				found = true;
				section_pca_data_offset = section_info->pca_data_offset;
				vertex_offset = section_pca_data_offset / (k_pca_weights_per_vertex + 1);
				break;
			}
		}

		if (found && geometry_cache_block_load(&info->block_info))
		{
			rasterizer_vertex_buffer *vertex_buffer = TAG_BLOCK_GET_ELEMENT(&info->vertex_buffers, 0, rasterizer_vertex_buffer);
			match_assert(THIS_FILE, 836, vertex_buffer);
			bool compressed = vertex_buffer->type == _rasterizer_vertex_declaration_pca_weights_compressed;
			long byte_offset = compressed ? vertex_offset * sizeof(s_compressed_pca_vertex) : vertex_offset * sizeof(s_pca_vertex);
			match_assert(THIS_FILE, 839, (byte_offset % 4) == 0);

			vertex_buffer->actual_vertex_offset_bytes = byte_offset;
			vertex_buffer->default_vertex_offset_bytes = byte_offset;

			return vertex_buffer;
		}
	}

	return NULL;
}
