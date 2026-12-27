/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef _XBOX
#include <xmmintrin.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\models\\model_skinning.cpp"

/* ---------- macros */

/* Only the Xbox has something to prefetch with, see sse_prefetch_L1 of collision_bsp.cpp. That the function is one for prefetching is inferred from the
	Vista build of August 2007, which calls an empty function with these addresses; its name is a guess. */
#ifdef _XBOX
#define sse_prefetch(address) _mm_prefetch((char const *)(address), _MM_HINT_T0)
#else
inline void sse_prefetch(void const *address)
{
}
#endif

/* ---------- prototypes */

static void model_skinning_matrix_from_real_matrix4x3(s_model_skinning_matrix *result, real_matrix4x3 const *matrix);
static void real_matrix4x3_from_model_skinning_matrix(real_matrix4x3 *result, s_model_skinning_matrix const *matrix);

/* ---------- globals */

bool debug_render_model_skinning_disable = false;

/* ---------- public code */

long render_model_get_skinning_matrix_count(long render_model_index, long level_of_detail, byte const *region_section_indices)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	match_assert(THIS_FILE, 37, render_model);
	long result = 0;

	match_assert(THIS_FILE, 41, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
	match_assert(THIS_FILE, 42, region_section_indices);

	if (TEST_BIT(render_model->flags, _render_model_force_node_maps_bit))
	{
		result = 1;
	}
	else
	{
		long section_group_index;
		render_model_section_group const *section_group;

		result += render_model->nodes.count;
		section_group_index = render_model->section_group_indices[level_of_detail];
		section_group = TAG_BLOCK_GET_ELEMENT(&render_model->section_groups, section_group_index, render_model_section_group);
		match_assert(THIS_FILE, 58, section_group);
		result += section_group->compound_nodes.count;
	}

	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		if (region_section_indices[region_index] != 255)
		{
			long section_index = region_section_indices[region_index];
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
			match_assert(THIS_FILE, 75, section);

			match_assert(THIS_FILE, 76, section->section_info.node_map_size>0 || !TEST_BIT(render_model->flags, _render_model_force_node_maps_bit));

			result += section->section_info.node_map_size;
		}
	}

	return result;
}

long render_model_get_skinning_size_in_bytes(long skinning_matrix_count)
{
	long result = 0;

	if (skinning_matrix_count > 0)
	{
		s_model_skinning z;
		long const k_header_size = sizeof(z) - sizeof(z.matrices);

		result = skinning_matrix_count * sizeof(s_model_skinning_matrix) + k_header_size;
	}

	return result;
}

long render_model_build_skinning_for_base_nodes(long render_model_index, real_matrix4x3 const *object_node_matrices, s_model_skinning_matrix *base_node_matrices)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	match_assert(THIS_FILE, 107, render_model);

	match_assert(THIS_FILE, 109, object_node_matrices);
	match_assert(THIS_FILE, 110, base_node_matrices);

	for (long node_index = 0; node_index < render_model->nodes.count; node_index++)
	{
		sse_prefetch((char const *)(&object_node_matrices[node_index] + 1));
		sse_prefetch((char const *)(&object_node_matrices[node_index] + 1) + 32);

		render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

		sse_prefetch((char const *)&(node + 1)->default_inverse_matrix);
		sse_prefetch((char const *)&(node + 1)->default_inverse_matrix + 32);

		s_model_skinning_matrix *base_node_matrix = &base_node_matrices[node_index];

		if (debug_render_model_skinning_disable)
		{
			real_matrix4x3 default_matrix;
			real_matrix4x3 root_to_world;

			matrix4x3_translation(&root_to_world, &object_node_matrices->position);
			matrix4x3_from_point_and_quaternion(&default_matrix, &node->default_translation, &node->default_rotation);
			matrix4x3_multiply(&root_to_world, &default_matrix, &default_matrix);
			model_skinning_matrix_from_real_matrix4x3(base_node_matrix, &default_matrix);
		}
		else
		{
			real_matrix4x3 node_matrix;

			matrix4x3_multiply(&object_node_matrices[node_index], &node->default_inverse_matrix, &node_matrix);
			model_skinning_matrix_from_real_matrix4x3(base_node_matrix, &node_matrix);
		}
	}

	return render_model->nodes.count;
}

void render_model_build_skinning(long object_index, long render_model_index, real_matrix4x3 const *input_object_node_matrices, byte const *region_section_indices, long level_of_detail, bool first_person, long expected_total_matrix_count, s_model_skinning *skinning)
{
#ifdef _XBOX
	__declspec(align(16)) s_model_skinning_matrix base_node_matrix_storage[MAXIMUM_NODES_PER_MODEL];
#else
	s_model_skinning_matrix base_node_matrix_storage[MAXIMUM_NODES_PER_MODEL];
#endif
	s_model_skinning_matrix *base_node_matrices = base_node_matrix_storage;
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	match_assert(THIS_FILE, 168, render_model);
	long section_group_index = render_model->section_group_indices[level_of_detail];
	long base_node_matrix_count = 0;

	match_assert(THIS_FILE, 172, input_object_node_matrices);
	match_assert(THIS_FILE, 173, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
	match_assert(THIS_FILE, 174, skinning);

	real_matrix4x3 const *rendering_node_matrices = input_object_node_matrices;

	if (!first_person && object_index != NONE)
	{
		rendering_node_matrices = object_compute_render_time_node_matrices(object_index, render_model_index, region_section_indices, input_object_node_matrices);
	}

	/* When every section has a node map, only the root node and the mapped nodes are kept. */
	if (TEST_BIT(render_model->flags, _render_model_force_node_maps_bit))
	{
		base_node_matrices = base_node_matrix_storage;
	}
	else
	{
		base_node_matrices = skinning->matrices;
	}

	skinning->region_count = (word)render_model->regions.count;

	match_assert(THIS_FILE, 201, render_model->nodes.count<=NUMBEROF(skinning->matrices));

	base_node_matrix_count = render_model_build_skinning_for_base_nodes(render_model_index, rendering_node_matrices, base_node_matrices);

	render_model_section_group const *section_group = TAG_BLOCK_GET_ELEMENT(&render_model->section_groups, section_group_index, render_model_section_group);
	match_assert(THIS_FILE, 213, section_group);

	for (long compound_node_index = 0; compound_node_index < section_group->compound_nodes.count; compound_node_index++)
	{
		render_model_compound_node const *compound_node = TAG_BLOCK_GET_ELEMENT(&section_group->compound_nodes, compound_node_index, render_model_compound_node);
#ifndef _XBOX
		real_orientation temp_orientation;
		real node_weight_sum = 0.0f;

		csmemset(&temp_orientation, 0, sizeof(temp_orientation));
#else
		real node_weight_sum = 0.0f;
		s_model_skinning_matrix compound_matrix;

		csmemset(&compound_matrix, 0, sizeof(compound_matrix));
#endif

		for (long node_num = 0; node_num < NUMBEROF(compound_node->node_indices); node_num++)
		{
			long node_index = compound_node->node_indices[node_num];

			match_assert(THIS_FILE, 289, node_index==255 || (node_index>=0 && node_index<render_model->nodes.count));

			if (node_index != 255)
			{
#ifndef _XBOX
				real_matrix4x3 const *node_matrix = &rendering_node_matrices[node_index];
#else
				s_model_skinning_matrix const *node_matrix = &base_node_matrices[node_index];
#endif
#ifndef _XBOX
				real_orientation orientation;
#endif
				real node_weight;

				/* The last weight is what is missing to one. */
				if (node_num < NUMBEROF(compound_node->node_weights))
				{
					node_weight = compound_node->node_weights[node_num];
				}
				else
				{
					node_weight = 1.0f - node_weight_sum;
				}

				match_assert(THIS_FILE, 306, node_index>=0 && node_index<render_model->nodes.count);
				match_assert(THIS_FILE, 307, node_weight>=0.0f && node_weight<=1.0f);

#ifndef _XBOX
				matrix4x3_to_orientation(node_matrix, &orientation);
				quaternions_interpolate_and_normalize(&temp_orientation.rotation, &orientation.rotation, node_weight_sum / node_weight, &temp_orientation.rotation);
				temp_orientation.translation.x += node_weight * orientation.translation.x;
				temp_orientation.translation.y += node_weight * orientation.translation.y;
				temp_orientation.translation.z += node_weight * orientation.translation.z;
				temp_orientation.scale += node_weight * orientation.scale;
#else
				offset_vector4d(&compound_matrix.x, &node_matrix->x, node_weight, &compound_matrix.x);
				offset_vector4d(&compound_matrix.y, &node_matrix->y, node_weight, &compound_matrix.y);
				offset_vector4d(&compound_matrix.z, &node_matrix->z, node_weight, &compound_matrix.z);
#endif

				node_weight_sum += node_weight;
			}
			else
			{
				match_vassert(THIS_FILE, 324, (unsigned long)node_num>=2, "node_num>=2");
				break;
			}
		}

		match_assert(THIS_FILE, 329, fabsf(node_weight_sum - 1.0f)<_real_epsilon);
		match_assert(THIS_FILE, 330, base_node_matrix_count<NUMBEROF(skinning->matrices));

#ifndef _XBOX
		{
			real_matrix4x3 matrix;

			quaternion_normalize(&temp_orientation.rotation);
			matrix4x3_from_orientation(&matrix, &temp_orientation);
			model_skinning_matrix_from_real_matrix4x3(&base_node_matrices[base_node_matrix_count++], &matrix);
		}
#else
		base_node_matrices[base_node_matrix_count++] = compound_matrix;
#endif
	}

	if (TEST_BIT(render_model->flags, _render_model_force_node_maps_bit))
	{
		base_node_matrix_count = 0;
		skinning->matrices[base_node_matrix_count++] = base_node_matrices[0];
	}

	skinning->base_node_matrix_count = (word)base_node_matrix_count;

	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		if (region_section_indices[region_index] != 255)
		{
			long section_index = region_section_indices[region_index];
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
			render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);

			if (section_data->node_map.count > 0)
			{
				byte const *node_map = TAG_BLOCK_GET_ELEMENT(&section_data->node_map, 0, byte);

				skinning->regions[region_index].first_matrix_index = (short)base_node_matrix_count;
				skinning->regions[region_index].matrix_count = (word)section_data->node_map.count;

				for (long node_map_index = 0; node_map_index < section_data->node_map.count; node_map_index++)
				{
					long node_index = node_map[node_map_index];

					match_assert(THIS_FILE, 379, base_node_matrix_count<NUMBEROF(skinning->matrices));

					skinning->matrices[base_node_matrix_count++] = base_node_matrices[node_index];
				}
			}
			else
			{
				skinning->regions[region_index].first_matrix_index = 0;
				skinning->regions[region_index].matrix_count = section->section_info.hardware_node_count;

				if (skinning->regions[region_index].matrix_count == 0)
				{
					skinning->regions[region_index].matrix_count = (word)MIN(k_maximum_skinning_nodes_per_section, render_model->nodes.count);
				}
			}
		}
		else
		{
			skinning->regions[region_index].first_matrix_index = 0;
			skinning->regions[region_index].matrix_count = 0;
		}
	}
}

s_model_skinning_matrix const *model_skinning_get_region_matrices(s_model_skinning const *skinning, long region_index, long *count)
{
	match_assert(THIS_FILE, 420, skinning);
	match_assert(THIS_FILE, 421, region_index>=0 && region_index<NUMBEROF(skinning->regions));
	match_assert(THIS_FILE, 422, count);

	*count = skinning->regions[region_index].matrix_count;

	return &skinning->matrices[skinning->regions[region_index].first_matrix_index];
}

s_model_skinning_matrix const *model_skinning_get_rigid_region_matrix(s_model_skinning const *skinning, long region_index)
{
	match_assert(THIS_FILE, 434, skinning);
	match_assert(THIS_FILE, 435, region_index>=0 && region_index<NUMBEROF(skinning->regions));
	match_assert(THIS_FILE, 437, skinning->regions[region_index].matrix_count==1);

	return &skinning->matrices[skinning->regions[region_index].first_matrix_index];
}

s_model_skinning_matrix const *model_skinning_get_node_matrix(s_model_skinning const *skinning, long node_index, real_matrix4x3 *result)
{
	s_model_skinning_matrix const *matrix = NULL;

	match_assert(THIS_FILE, 450, skinning);
	match_assert(THIS_FILE, 451, node_index>=0 && node_index<skinning->base_node_matrix_count);

	matrix = &skinning->matrices[node_index];
	if (result)
	{
		real_matrix4x3_from_model_skinning_matrix(result, matrix);
	}

	return matrix;
}

void model_skinning_inverse_transform_normal(s_model_skinning const *skinning, long node_index, real_vector3d const *normal, real_vector3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 471, skinning);
	match_assert(THIS_FILE, 472, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 473, normal);
	match_assert(THIS_FILE, 474, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_inverse_transform_normal(&node_matrix, normal, result);
}

void model_skinning_inverse_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 490, skinning);
	match_assert(THIS_FILE, 491, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 492, point);
	match_assert(THIS_FILE, 493, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_inverse_transform_point(&node_matrix, point, result);
}

void model_skinning_transform_normal(s_model_skinning const *skinning, long node_index, real_vector3d const *normal, real_vector3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 509, skinning);
	match_assert(THIS_FILE, 510, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 511, normal);
	match_assert(THIS_FILE, 512, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_transform_normal(&node_matrix, normal, result);
}

void model_skinning_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 528, skinning);
	match_assert(THIS_FILE, 529, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 530, point);
	match_assert(THIS_FILE, 531, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_transform_point(&node_matrix, point, result);
}

void model_skinning_build_blended_matrix(s_model_skinning const *skinning, byte const *node_indices, real const *node_weights, long node_index_count, real_matrix4x3 *result)
{
	s_model_skinning_matrix temp_matrix;
	long node_num;

	match_assert(THIS_FILE, 549, skinning);
	match_assert(THIS_FILE, 550, node_indices);
	match_assert(THIS_FILE, 551, node_weights);
	match_assert(THIS_FILE, 552, node_index_count>0);
	match_assert(THIS_FILE, 553, result);

	csmemset(&temp_matrix, 0, sizeof(temp_matrix));

	for (node_num = 0; node_num < node_index_count; node_num++)
	{
		real node_weight = node_weights[node_num];

		if (node_weight != 0.0f)
		{
			long node_index = node_indices[node_num];

			match_assert(THIS_FILE, 565, node_index>=0 && node_index<skinning->base_node_matrix_count);
			match_assert(THIS_FILE, 566, node_weight>=0.0f && node_weight<=1.0f);

			offset_vector4d(&temp_matrix.x, &skinning->matrices[node_index].x, node_weight, &temp_matrix.x);
			offset_vector4d(&temp_matrix.y, &skinning->matrices[node_index].y, node_weight, &temp_matrix.y);
			offset_vector4d(&temp_matrix.z, &skinning->matrices[node_index].z, node_weight, &temp_matrix.z);
		}
	}

	real_matrix4x3_from_model_skinning_matrix(result, &temp_matrix);
}

/* ---------- private code */

static void model_skinning_matrix_from_real_matrix4x3(s_model_skinning_matrix *result, real_matrix4x3 const *matrix)
{
	match_assert(THIS_FILE, 597, result);
	match_assert(THIS_FILE, 598, matrix);

	result->x.i = matrix->forward.i * matrix->scale;
	result->x.j = matrix->left.i * matrix->scale;
	result->x.k = matrix->up.i * matrix->scale;
	result->y.i = matrix->forward.j * matrix->scale;
	result->y.j = matrix->left.j * matrix->scale;
	result->y.k = matrix->up.j * matrix->scale;
	result->z.i = matrix->forward.k * matrix->scale;
	result->z.j = matrix->left.k * matrix->scale;
	result->z.k = matrix->up.k * matrix->scale;
	result->x.l = matrix->position.x;
	result->y.l = matrix->position.y;
	result->z.l = matrix->position.z;
}

static void real_matrix4x3_from_model_skinning_matrix(real_matrix4x3 *result, s_model_skinning_matrix const *matrix)
{
	match_assert(THIS_FILE, 621, result);
	match_assert(THIS_FILE, 622, matrix);

	result->forward.i = matrix->x.i;
	result->left.i = matrix->x.j;
	result->up.i = matrix->x.k;
	result->forward.j = matrix->y.i;
	result->left.j = matrix->y.j;
	result->up.j = matrix->y.k;
	result->forward.k = matrix->z.i;
	result->left.k = matrix->z.j;
	result->up.k = matrix->z.k;
	result->position.x = matrix->x.l;
	result->position.y = matrix->y.l;
	result->position.z = matrix->z.l;
	result->scale = 1.0f;
}

