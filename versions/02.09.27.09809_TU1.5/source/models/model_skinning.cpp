/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include <xmmintrin.h>
#ifdef OPENH2_NATIVE
/* port: check model blocks against the loaded tags before allocating matrices. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\models\\model_skinning.cpp"

/* ---------- prototypes */

static void model_skinning_matrix_from_real_matrix4x3(s_model_skinning_matrix *result, real_matrix4x3 const *matrix);
static void real_matrix4x3_from_model_skinning_matrix(real_matrix4x3 *result, s_model_skinning_matrix const *matrix);

/* ---------- globals */

bool debug_render_model_skinning_disable = false;

#ifdef OPENH2_NATIVE
/* port: base matrices are also built directly by the object diagnostics. */
static bool render_model_skinning_nodes_valid(render_model_definition const *model)
{
	return model && model->nodes.count <= MAXIMUM_NODES_PER_MODEL &&
		cache_file_tag_block_valid<render_model_node>(model->nodes);
}

/* port: forced maps keep the compound nodes in the smaller temporary array. */
static long render_model_skinning_base_count(render_model_definition const *model, long level_of_detail)
{
	if (!render_model_skinning_nodes_valid(model) || !VALID_INDEX(level_of_detail, NUMBER_OF_GEOMETRY_DETAIL_LEVELS) ||
		model->regions.count > MAXIMUM_REGIONS_PER_MODEL || !cache_file_tag_block_valid<render_model_region>(model->regions) ||
		!cache_file_tag_block_valid<render_model_section>(model->sections) ||
		!cache_file_tag_block_valid<render_model_section_group>(model->section_groups))
		throw std::runtime_error("Invalid skinning model");

	long group_index = model->section_group_indices[level_of_detail];
	if (!VALID_INDEX(group_index, model->section_groups.count))
		throw std::runtime_error("Invalid skinning group");
	render_model_section_group const *group = TAG_BLOCK_GET_ELEMENT(&model->section_groups, group_index, render_model_section_group const);
	bool forced = TEST_BIT(model->flags, _render_model_force_node_maps_bit);
	long capacity = forced ? MAXIMUM_NODES_PER_MODEL : k_maximum_skinning_matrices;
	if ((forced && !model->nodes.count) || group->compound_nodes.count > capacity - model->nodes.count ||
		!cache_file_tag_block_valid<render_model_compound_node>(group->compound_nodes))
		throw std::runtime_error("Invalid compound node count");

	for (long i = 0; i < group->compound_nodes.count; i++)
	{
		render_model_compound_node const *node = TAG_BLOCK_GET_ELEMENT(&group->compound_nodes, i, render_model_compound_node const);
		for (long j = 0; j < NUMBEROF(node->node_indices) && node->node_indices[j] != 255; j++)
			if (node->node_indices[j] >= model->nodes.count)
				throw std::runtime_error("Invalid compound node");
	}
	return model->nodes.count + group->compound_nodes.count;
}

/* port: a loaded section may live in the geometry cache or in the tag itself. */
static bool render_model_skinning_map_valid(render_model_section const *section, long base_count)
{
	geometry_block_info const &info = section->block_info;
	bool cached = geometry_cache_in_use();
	if (section->section_data.count != 1 || !section->section_data.address ||
		(unsigned long)section->section_data.address % alignof(render_model_section_data))
		return false;
	if (cached)
	{
		if (!info.runtime_section_data_valid || info.runtime_cache_block_index == NONE ||
			info.section_data_size < (long)sizeof(render_model_section_data) || info.resource_data_size < 0)
			return false;
	}
	else if (!cache_file_tag_block_valid<render_model_section_data>(section->section_data))
		return false;

	render_model_section_data const *data = (render_model_section_data const *)section->section_data.address;
	tag_block const &map = data->node_map;
	if (map.count != section->section_info.node_map_size || map.count > k_maximum_skinning_nodes_per_section)
		return false;
	if (!map.count)
		return section->section_info.hardware_node_count <= base_count &&
			section->section_info.hardware_node_count <= k_maximum_skinning_nodes_per_section;
	if (cached)
	{
		unsigned long offset = (unsigned long)map.address - (unsigned long)data;
		if (!map.address || offset < (unsigned long)info.section_data_size || map.count > info.resource_data_size ||
			offset - info.section_data_size > (unsigned long)(info.resource_data_size - map.count))
			return false;
	}
	else if (!cache_file_tag_block_valid<byte>(map))
		return false;

	byte const *indices = (byte const *)map.address;
	for (long i = 0; i < map.count; i++)
		if (indices[i] >= base_count)
			return false;
	return true;
}
#endif

/* ---------- public code */

long render_model_get_skinning_matrix_count(long render_model_index, long level_of_detail, byte const *region_section_indices)
{
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
	long result = 0;

#ifdef OPENH2_NATIVE
	/* port: check all sources before the caller publishes a skinning allocation. */
	if (!region_section_indices)
		throw std::runtime_error("Missing skinning sections");
	long base_count = render_model_skinning_base_count(render_model, level_of_detail);
#endif
	match_assert(THIS_FILE, 39, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
	match_assert(THIS_FILE, 40, region_section_indices);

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
		result += section_group->compound_nodes.count;
	}

	for (long region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		if (region_section_indices[region_index] != 255)
		{
			long section_index = region_section_indices[region_index];
#ifdef OPENH2_NATIVE
			/* port: each visible region names a loaded section. */
			if (!VALID_INDEX(section_index, render_model->sections.count))
				throw std::runtime_error("Invalid skinning section");
#endif
			render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

#ifdef OPENH2_NATIVE
			/* port: reserve exactly as many matrices as the loaded node map will write. */
			if (section->section_info.node_map_size > k_maximum_skinning_matrices - result ||
				(!section->section_info.node_map_size && TEST_BIT(render_model->flags, _render_model_force_node_maps_bit)) ||
				!render_model_skinning_map_valid(section, base_count))
				throw std::runtime_error("Invalid skinning node map");
#endif
			match_assert(THIS_FILE, 72, section->section_info.node_map_size>0 || !TEST_BIT(render_model->flags, _render_model_force_node_maps_bit));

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

#ifdef OPENH2_NATIVE
	/* port: this entry also accepts a model outside the normal draw path. */
	if (!render_model_skinning_nodes_valid(render_model) || !object_node_matrices || !base_node_matrices)
		throw std::runtime_error("Invalid base skinning matrices");
#endif
	match_assert(THIS_FILE, 104, object_node_matrices);
	match_assert(THIS_FILE, 105, base_node_matrices);

	for (long node_index = 0; node_index < render_model->nodes.count; node_index++)
	{
		_mm_prefetch((char const *)(&object_node_matrices[node_index] + 1), _MM_HINT_T0);
		_mm_prefetch((char const *)(&object_node_matrices[node_index] + 1) + 32, _MM_HINT_T0);

		render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

		_mm_prefetch((char const *)&(node + 1)->default_inverse_matrix, _MM_HINT_T0);
		_mm_prefetch((char const *)&(node + 1)->default_inverse_matrix + 32, _MM_HINT_T0);

		s_model_skinning_matrix *base_node_matrix = &base_node_matrices[node_index];

		if (debug_render_model_skinning_disable)
		{
			real_matrix4x3 root_to_world;
			real_matrix4x3 default_matrix;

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
	__declspec(align(16)) s_model_skinning_matrix base_node_matrix_storage[MAXIMUM_NODES_PER_MODEL];
	s_model_skinning_matrix *base_node_matrices = base_node_matrix_storage;
	render_model_definition const *render_model = render_model_definition_get(render_model_index);
#ifdef OPENH2_NATIVE
	/* port: a draw must still fit the allocation made for these sections. */
	if (!skinning || !input_object_node_matrices ||
		expected_total_matrix_count != render_model_get_skinning_matrix_count(render_model_index, level_of_detail, region_section_indices))
		throw std::runtime_error("Invalid skinning allocation");
#endif
	long section_group_index = render_model->section_group_indices[level_of_detail];
	long base_node_matrix_count = 0;

	match_assert(THIS_FILE, 166, input_object_node_matrices);
	match_assert(THIS_FILE, 167, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
	match_assert(THIS_FILE, 168, skinning);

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

	match_assert(THIS_FILE, 195, render_model->nodes.count<=NUMBEROF(skinning->matrices));

	base_node_matrix_count = render_model_build_skinning_for_base_nodes(render_model_index, rendering_node_matrices, base_node_matrices);

	render_model_section_group const *section_group = TAG_BLOCK_GET_ELEMENT(&render_model->section_groups, section_group_index, render_model_section_group);

	for (long compound_node_index = 0; compound_node_index < section_group->compound_nodes.count; compound_node_index++)
	{
		render_model_compound_node const *compound_node = TAG_BLOCK_GET_ELEMENT(&section_group->compound_nodes, compound_node_index, render_model_compound_node);
		real node_weight_sum = 0.0f;
		s_model_skinning_matrix matrix;

		csmemset(&matrix, 0, sizeof(matrix));

		for (long node_num = 0; node_num < NUMBEROF(compound_node->node_indices); node_num++)
		{
			long node_index = compound_node->node_indices[node_num];

			match_assert(THIS_FILE, 222, node_index==255 || (node_index>=0 && node_index<render_model->nodes.count));

			if (node_index != 255)
			{
				s_model_skinning_matrix const *node_matrix = &base_node_matrices[node_index];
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

				match_assert(THIS_FILE, 238, node_index>=0 && node_index<render_model->nodes.count);
				match_assert(THIS_FILE, 239, node_weight>=0.0f && node_weight<=1.0f);

				offset_vector4d(&matrix.x, &node_matrix->x, node_weight, &matrix.x);
				offset_vector4d(&matrix.y, &node_matrix->y, node_weight, &matrix.y);
				offset_vector4d(&matrix.z, &node_matrix->z, node_weight, &matrix.z);

				node_weight_sum += node_weight;
			}
			else
			{
				match_assert(THIS_FILE, 261, node_num>=2);
				break;
			}
		}

		match_assert(THIS_FILE, 266, fabsf(node_weight_sum - 1.0f)<_real_epsilon);
		match_assert(THIS_FILE, 267, base_node_matrix_count<NUMBEROF(skinning->matrices));

		base_node_matrices[base_node_matrix_count++] = matrix;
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

					match_assert(THIS_FILE, 372, base_node_matrix_count<NUMBEROF(skinning->matrices));

					skinning->matrices[base_node_matrix_count++] = base_node_matrices[node_index];
				}
			}
			else
			{
				match_assert(THIS_FILE, 379, !TEST_BIT(render_model->flags, _render_model_force_node_maps_bit));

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

	match_assert(THIS_FILE, 400, base_node_matrix_count==expected_total_matrix_count);
}

s_model_skinning_matrix const *model_skinning_get_region_matrices(s_model_skinning const *skinning, long region_index, long *count)
{
	match_assert(THIS_FILE, 411, skinning);
	match_assert(THIS_FILE, 412, region_index>=0 && region_index<NUMBEROF(skinning->regions));
	match_assert(THIS_FILE, 413, count);

	*count = skinning->regions[region_index].matrix_count;

	return &skinning->matrices[skinning->regions[region_index].first_matrix_index];
}

s_model_skinning_matrix const *model_skinning_get_rigid_region_matrix(s_model_skinning const *skinning, long region_index)
{
	match_assert(THIS_FILE, 425, skinning);
	match_assert(THIS_FILE, 426, region_index>=0 && region_index<NUMBEROF(skinning->regions));
	match_assert(THIS_FILE, 428, skinning->regions[region_index].matrix_count==1);

	return &skinning->matrices[skinning->regions[region_index].first_matrix_index];
}

s_model_skinning_matrix const *model_skinning_get_node_matrix(s_model_skinning const *skinning, long node_index, real_matrix4x3 *result)
{
	s_model_skinning_matrix const *matrix = NULL;

	match_assert(THIS_FILE, 441, skinning);
	match_assert(THIS_FILE, 442, node_index>=0 && node_index<skinning->base_node_matrix_count);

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

	match_assert(THIS_FILE, 462, skinning);
	match_assert(THIS_FILE, 463, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 464, normal);
	match_assert(THIS_FILE, 465, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_inverse_transform_normal(&node_matrix, normal, result);
}

void model_skinning_inverse_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 481, skinning);
	match_assert(THIS_FILE, 482, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 483, point);
	match_assert(THIS_FILE, 484, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_inverse_transform_point(&node_matrix, point, result);
}

void model_skinning_transform_normal(s_model_skinning const *skinning, long node_index, real_vector3d const *normal, real_vector3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 500, skinning);
	match_assert(THIS_FILE, 501, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 502, normal);
	match_assert(THIS_FILE, 503, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_transform_normal(&node_matrix, normal, result);
}

void model_skinning_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 519, skinning);
	match_assert(THIS_FILE, 520, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 521, point);
	match_assert(THIS_FILE, 522, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_transform_point(&node_matrix, point, result);
}

void model_skinning_build_blended_matrix(s_model_skinning const *skinning, byte const *node_indices, real const *node_weights, long node_index_count, real_matrix4x3 *result)
{
	long node_num;
	s_model_skinning_matrix temp_matrix;

	match_assert(THIS_FILE, 540, skinning);
	match_assert(THIS_FILE, 541, node_indices);
	match_assert(THIS_FILE, 542, node_weights);
	match_assert(THIS_FILE, 543, node_index_count>0);
	match_assert(THIS_FILE, 544, result);

	csmemset(&temp_matrix, 0, sizeof(temp_matrix));

	for (node_num = 0; node_num < node_index_count; node_num++)
	{
		real node_weight = node_weights[node_num];

		if (node_weight != 0.0f)
		{
			long node_index = node_indices[node_num];

			match_assert(THIS_FILE, 556, node_index>=0 && node_index<skinning->base_node_matrix_count);
			match_assert(THIS_FILE, 557, node_weight>=0.0f && node_weight<=1.0f);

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
	match_assert(THIS_FILE, 588, result);
	match_assert(THIS_FILE, 589, matrix);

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
	match_assert(THIS_FILE, 612, result);
	match_assert(THIS_FILE, 613, matrix);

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
