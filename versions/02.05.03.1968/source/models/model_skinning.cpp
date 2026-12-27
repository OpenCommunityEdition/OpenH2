/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\models\\model_skinning.cpp"

/* ---------- prototypes */

static void model_skinning_matrix_from_real_matrix4x3(s_model_skinning_matrix *result, real_matrix4x3 const *matrix);
static void real_matrix4x3_from_model_skinning_matrix(real_matrix4x3 *result, s_model_skinning_matrix const *matrix);

/* ---------- globals */

bool debug_render_model_skinning_disable = false;

/* ---------- public code */

long render_model_get_skinning_matrix_count(long render_model_index, long level_of_detail, byte const *region_section_indices)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	long result = 0;

	match_assert(THIS_FILE, 33, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
	match_assert(THIS_FILE, 34, region_section_indices);

	result += render_model->nodes.count;

	{
		long section_group_index = render_model->section_group_indices[level_of_detail];
		render_model_section_group const *section_group = TAG_BLOCK_GET_ELEMENT(&render_model->section_groups, section_group_index, render_model_section_group);

		result += section_group->compound_nodes.count;
	}

	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		long section_index = region_section_indices[region_index];
		render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

		result += section->section_info.node_map_size;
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

void render_model_build_skinning(long render_model_index, real_matrix4x3 const *object_node_matrices, byte const *region_section_indices, long level_of_detail, long expected_total_matrix_count, s_model_skinning *skinning)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	long section_group_index = render_model->section_group_indices[level_of_detail];
	long matrix_index = 0;

	match_assert(THIS_FILE, 91, object_node_matrices);
	match_assert(THIS_FILE, 92, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
	match_assert(THIS_FILE, 93, skinning);

	skinning->region_count = (word)render_model->regions.count;

	match_assert(THIS_FILE, 102, render_model->nodes.count<=NUMBEROF(skinning->matrices));

	for (long node_index = 0; node_index < render_model->nodes.count; node_index++)
	{
		render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);
		s_model_skinning_matrix *base_node_matrix = &skinning->matrices[matrix_index++];

		if (debug_render_model_skinning_disable)
		{
			real_matrix4x3 root_to_world;
			real_matrix4x3 temp_matrix;

			matrix4x3_translation(&root_to_world, &object_node_matrices->position);
			matrix4x3_from_point_and_quaternion(&temp_matrix, &node->default_translation, &node->default_rotation);
			matrix4x3_multiply(&root_to_world, &temp_matrix, &temp_matrix);
			model_skinning_matrix_from_real_matrix4x3(base_node_matrix, &temp_matrix);
		}
		else
		{
			real_matrix4x3 matrix;

			matrix4x3_multiply(&object_node_matrices[node_index], &node->default_inverse_matrix, &matrix);
			model_skinning_matrix_from_real_matrix4x3(base_node_matrix, &matrix);
		}
	}

	{
		render_model_section_group const *section_group = TAG_BLOCK_GET_ELEMENT(&render_model->section_groups, section_group_index, render_model_section_group);
		long compound_node_index;

		for (compound_node_index = 0; compound_node_index < section_group->compound_nodes.count; compound_node_index++)
		{
			render_model_compound_node const *compound_node = TAG_BLOCK_GET_ELEMENT(&section_group->compound_nodes, compound_node_index, render_model_compound_node);
			real node_weight_sum = 0.0f;
			s_model_skinning_matrix compound_matrix;
			long node_num;

			csmemset(&compound_matrix, 0, sizeof(compound_matrix));

			for (node_num = 0; node_num < NUMBEROF(compound_node->node_indices); node_num++)
			{
				long node_index = compound_node->node_indices[node_num];

				match_assert(THIS_FILE, 148, node_index==255 || (node_index>=0 && node_index<render_model->nodes.count));

				if (node_index != 255)
				{
					s_model_skinning_matrix const *matrix = &skinning->matrices[node_index];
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

					match_assert(THIS_FILE, 164, node_index>=0 && node_index<render_model->nodes.count);
					match_assert(THIS_FILE, 165, node_weight>=0.0f && node_weight<=1.0f);

					offset_vector4d(&compound_matrix.x, &matrix->x, node_weight, &compound_matrix.x);
					offset_vector4d(&compound_matrix.y, &matrix->y, node_weight, &compound_matrix.y);
					offset_vector4d(&compound_matrix.z, &matrix->z, node_weight, &compound_matrix.z);

					node_weight_sum += node_weight;
				}
				else
				{
					match_assert(THIS_FILE, 187, node_num>=2);
					break;
				}
			}

			match_assert(THIS_FILE, 192, fabsf(node_weight_sum - 1.0f)<_real_epsilon);
			match_assert(THIS_FILE, 193, matrix_index<NUMBEROF(skinning->matrices));

			skinning->matrices[matrix_index++] = compound_matrix;
		}
	}

	skinning->base_node_matrix_count = (word)matrix_index;

	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		long section_index = region_section_indices[region_index];
		render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
		render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);

		if (section_data->node_map.count > 0)
		{
			byte const *node_map = TAG_BLOCK_GET_ELEMENT(&section_data->node_map, 0, byte);
			long node_num;

			skinning->regions[region_index].first_matrix_index = (short)matrix_index;
			skinning->regions[region_index].matrix_count = (word)section_data->node_map.count;

			for (node_num = 0; node_num < section_data->node_map.count; node_num++)
			{
				long node_index = node_map[node_num];

				match_assert(THIS_FILE, 223, matrix_index<NUMBEROF(skinning->matrices));

				skinning->matrices[matrix_index++] = skinning->matrices[node_index];
			}
		}
		else
		{
			skinning->regions[region_index].first_matrix_index = 0;
			skinning->regions[region_index].matrix_count = section->section_info.hardware_node_count;

			if (skinning->regions[region_index].matrix_count == 0)
			{
				skinning->regions[region_index].matrix_count = (word)MIN(k_maximum_hardware_nodes_per_section, render_model->nodes.count);
			}
		}
	}

	match_assert(THIS_FILE, 243, matrix_index==expected_total_matrix_count);
}

s_model_skinning_matrix const *model_skinning_get_region_matrices(s_model_skinning const *skinning, long region_index, long *count)
{
	match_assert(THIS_FILE, 254, skinning);
	match_assert(THIS_FILE, 255, region_index>=0 && region_index<NUMBEROF(skinning->regions));
	match_assert(THIS_FILE, 256, count);

	*count = skinning->regions[region_index].matrix_count;

	return &skinning->matrices[skinning->regions[region_index].first_matrix_index];
}

s_model_skinning_matrix const *model_skinning_get_node_matrix(s_model_skinning const *skinning, long node_index, real_matrix4x3 *result)
{
	s_model_skinning_matrix const *matrix = NULL;

	match_assert(THIS_FILE, 270, skinning);
	match_assert(THIS_FILE, 271, node_index>=0 && node_index<skinning->base_node_matrix_count);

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

	match_assert(THIS_FILE, 291, skinning);
	match_assert(THIS_FILE, 292, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 293, normal);
	match_assert(THIS_FILE, 294, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_inverse_transform_normal(&node_matrix, normal, result);
}

void model_skinning_inverse_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 310, skinning);
	match_assert(THIS_FILE, 311, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 312, point);
	match_assert(THIS_FILE, 313, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_inverse_transform_point(&node_matrix, point, result);
}

void model_skinning_transform_normal(s_model_skinning const *skinning, long node_index, real_vector3d const *normal, real_vector3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 329, skinning);
	match_assert(THIS_FILE, 330, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 331, normal);
	match_assert(THIS_FILE, 332, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_transform_normal(&node_matrix, normal, result);
}

void model_skinning_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 348, skinning);
	match_assert(THIS_FILE, 349, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 350, point);
	match_assert(THIS_FILE, 351, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_transform_point(&node_matrix, point, result);
}

void model_skinning_build_blended_matrix(s_model_skinning const *skinning, byte const *node_indices, real const *node_weights, long node_index_count, real_matrix4x3 *result)
{
	long node_num;
	s_model_skinning_matrix temp_matrix;

	match_assert(THIS_FILE, 369, skinning);
	match_assert(THIS_FILE, 370, node_indices);
	match_assert(THIS_FILE, 371, node_weights);
	match_assert(THIS_FILE, 372, node_index_count>0);
	match_assert(THIS_FILE, 373, result);

	csmemset(&temp_matrix, 0, sizeof(temp_matrix));

	for (node_num = 0; node_num < node_index_count; node_num++)
	{
		real node_weight = node_weights[node_num];

		if (node_weight != 0.0f)
		{
			long node_index = node_indices[node_num];

			match_assert(THIS_FILE, 385, node_index>=0 && node_index<skinning->base_node_matrix_count);
			match_assert(THIS_FILE, 386, node_weight>=0.0f && node_weight<=1.0f);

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
	match_assert(THIS_FILE, 417, result);
	match_assert(THIS_FILE, 418, matrix);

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
	match_assert(THIS_FILE, 441, result);
	match_assert(THIS_FILE, 442, matrix);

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
