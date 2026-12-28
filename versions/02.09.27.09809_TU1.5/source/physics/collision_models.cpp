/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: read the mapping from the loaded model. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\physics\\collision_models.cpp"

/* ---------- public code */

bool collision_model_instance_new(
	collision_model_instance *instance,
	long object_index)
{
	object_datum const *object = object_get(object_index);
	object_definition const *object_definition = (::object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	bool success = false;

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition const *model = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		if (model->collision_model.index != NONE)
		{
			collision_model_definition const *collision_model = (collision_model_definition const *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model->collision_model.index);
			long node_matrices_count;
			char *region_permutation_indices;
			long region_count;
			real_matrix4x3 const *node_matrices;

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			node_matrices = object_get_node_matrices(object_index, &node_matrices_count);

			match_assert(THIS_FILE, 43, region_count==model->runtime_regions.count);
			match_assert(THIS_FILE, 44, node_matrices_count==model->runtime_nodes.count);

			instance->object_index = object_index;
			instance->model = model;
			instance->collision_model = collision_model;
			instance->region_permutation_indices = region_permutation_indices;
			instance->matrices = node_matrices;

			success = true;
		}
	}

	return success;
}

void collision_model_bsp_iterator_new(
	collision_model_bsp_iterator *iterator,
	s_model_definition const *model,
	collision_model_definition const *collision_model,
	char const *region_permutation_indices)
{
	match_assert(THIS_FILE, 68, iterator);
	match_assert(THIS_FILE, 69, collision_model);

	iterator->collision_model = collision_model;
	iterator->bsp_reference = NONE;

	if (region_permutation_indices == NULL)
	{
		csmemset(iterator->collision_region_permutation_indices, 0, sizeof(iterator->collision_region_permutation_indices));
	}
	else if (model == NULL)
	{
		csmemcpy(iterator->collision_region_permutation_indices, region_permutation_indices, sizeof(iterator->collision_region_permutation_indices));
	}
	else
	{
#ifdef OPENH2_NATIVE
		/* port: the iterator has one slot per model region. */
		if (model->runtime_regions.count > MAXIMUM_REGIONS_PER_MODEL ||
			!cache_file_tag_block_valid<s_model_region>(model->runtime_regions))
			throw std::runtime_error("Invalid model regions");
#endif
		long region_count = MIN(model->runtime_regions.count, MAXIMUM_REGIONS_PER_MODEL);
		long region_index;

		match_assert(THIS_FILE, 90, model->runtime_regions.count <= MAXIMUM_REGIONS_PER_MODEL);

		csmemset(iterator->collision_region_permutation_indices, NONE, sizeof(iterator->collision_region_permutation_indices));

		for (region_index = 0; region_index < region_count; region_index++)
		{
			s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region const);
			long permutation_index = region_permutation_indices[region_index];
#ifdef OPENH2_NATIVE
			/* port: NONE leaves this region out of collision queries. */
			if (region->collision_region_index != NONE &&
				(!VALID_INDEX(region->collision_region_index, MAXIMUM_REGIONS_PER_MODEL) ||
				!cache_file_tag_block_valid<s_model_permutation>(region->permutations)))
				throw std::runtime_error("Invalid collision region");
#endif

			if (region->collision_region_index != NONE && permutation_index >= 0 && permutation_index < region->permutations.count)
			{
				s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation const);

				if (permutation->collision_permutation_index != NONE)
				{
					match_assert(THIS_FILE, 109, region->collision_region_index>=0 && region->collision_region_index<MAXIMUM_REGIONS_PER_MODEL);

					iterator->collision_region_permutation_indices[region->collision_region_index] = permutation->collision_permutation_index;
				}
			}
		}
	}
}

bool collision_model_bsp_iterator_next(
	collision_model_bsp_iterator *iterator)
{
	long region_index;
	long permutation_index;
	long bsp_index;
	collision_model_region const *region;
	collision_model_permutation const *permutation;

	match_assert(THIS_FILE, 128, iterator);

	if (iterator->bsp_reference == NONE)
	{
		region_index = NONE;
		permutation_index = NONE;
		bsp_index = NONE;
		region = NULL;
		permutation = NULL;
	}
	else
	{
		region_index = (iterator->bsp_reference >> 24) & 0xFF;
		permutation_index = (iterator->bsp_reference >> 16) & 0xFF;
		bsp_index = (iterator->bsp_reference >> 8) & 0xFF;
		region = TAG_BLOCK_GET_ELEMENT(&iterator->collision_model->regions, region_index, collision_model_region const);
		permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation const);
	}

	if (permutation != NULL && bsp_index + 1 < permutation->bsps.count)
	{
		bsp_index++;
	}
	else
	{
		do
		{
			region_index = region_index == NONE ? 0 : region_index + 1;

			if (region_index < iterator->collision_model->regions.count)
			{
				region = TAG_BLOCK_GET_ELEMENT(&iterator->collision_model->regions, region_index, collision_model_region const);
				permutation_index = iterator->collision_region_permutation_indices[region_index];

				if (permutation_index >= 0 && permutation_index < region->permutations.count)
				{
					permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation const);

					if (permutation->bsps.count > 0)
					{
						bsp_index = 0;
						break;
					}
				}
			}
			else
			{
				region_index = NONE;
				break;
			}
		}
		while (true);
	}

	if (region_index == NONE)
	{
		iterator->bsp_reference = NONE;
		iterator->bsp = NULL;
	}
	else
	{
		collision_model_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_index, collision_model_bsp const);

		match_assert(THIS_FILE, 202, bsp->node_index>=0 && bsp->node_index<iterator->collision_model->nodes.count);
		match_assert(THIS_FILE, 203, bsp->bsp.bsp3d.nodes.count>0);

		iterator->bsp_reference = ((region_index & 0xFF) << 24) | ((permutation_index & 0xFF) << 16) | ((bsp_index & 0xFF) << 8) | (bsp->node_index & 0xFF);
		iterator->bsp = &bsp->bsp;
	}

	return iterator->bsp != NULL;
}

collision_bsp const *collision_model_get_bsp(
	collision_model_instance const *instance,
	unsigned long bsp_reference)
{
	match_assert(THIS_FILE, 220, instance);
	match_assert(THIS_FILE, 221, instance->collision_model);
	match_assert(THIS_FILE, 222, bsp_reference!=NONE);

	collision_model_region const *region = TAG_BLOCK_GET_ELEMENT(&instance->collision_model->regions, (bsp_reference >> 24) & 0xFF, collision_model_region const);
	collision_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, (bsp_reference >> 16) & 0xFF, collision_model_permutation const);
	collision_model_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, (bsp_reference >> 8) & 0xFF, collision_model_bsp const);

	return &bsp->bsp;
}

long collision_model_get_bsp_node_index(
	collision_model_instance const *instance,
	unsigned long bsp_reference)
{
	match_assert(THIS_FILE, 237, instance);
	match_assert(THIS_FILE, 238, instance->collision_model);
	match_assert(THIS_FILE, 239, bsp_reference!=NONE);

	long node_index = bsp_reference & 0xFF;

	match_assert(THIS_FILE, 242, node_index>=0 && node_index<instance->collision_model->nodes.count);

	return node_index;
}

void collision_model_plane_from_designator(
	collision_model_instance const *instance,
	unsigned long bsp_reference,
	long plane_designator,
	real_plane3d *plane)
{
	collision_bsp const *bsp = collision_model_get_bsp(instance, bsp_reference);
	long node_index = collision_model_get_bsp_node_index(instance, bsp_reference);

	match_assert(THIS_FILE, 257, bsp);

	bsp3d_get_plane_from_designator(&bsp->bsp3d, plane_designator, plane);
	matrix4x3_transform_plane(&instance->matrices[node_index], plane, plane);
}

bool collision_model_test_point(
	collision_model_instance const *instance,
	real_point3d const *point)
{
	collision_model_bsp_iterator iterator;

	collision_model_bsp_iterator_new(&iterator, instance->model, instance->collision_model, instance->region_permutation_indices);

	while (collision_model_bsp_iterator_next(&iterator))
	{
		real_point3d transformed_point;
		long node_index = iterator.bsp_reference & 0xFF;

		matrix4x3_inverse_transform_point(&instance->matrices[node_index], point, &transformed_point);

		if (bsp3d_test_point(&iterator.bsp->bsp3d, 0, &transformed_point) == NONE)
		{
			return true;
		}
	}

	return false;
}

bool collision_model_test_sphere(
	collision_model_instance const *instance,
	real_point3d const *center,
	real radius)
{
	collision_model_bsp_iterator iterator;

	collision_model_bsp_iterator_new(&iterator, instance->model, instance->collision_model, instance->region_permutation_indices);

	while (collision_model_bsp_iterator_next(&iterator))
	{
		long node_index = iterator.bsp_reference & 0xFF;
		real_matrix4x3 inverted_matrix;
		real_point3d transformed_center;
		real transformed_radius;

		matrix4x3_inverse(&instance->matrices[node_index], &inverted_matrix);
		matrix4x3_transform_point(&inverted_matrix, center, &transformed_center);

		transformed_radius = inverted_matrix.scale * radius;
	}

	return false;
}

bool collision_model_test_vector(
	collision_model_instance const *instance,
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	collision_model_test_vector_result *result)
{
	collision_model_bsp_iterator iterator;
	bool hit = false;

	collision_log_begin_function(_collision_function_vector_intersect_model);

	result->bsp_result.t = k_real_max;

	collision_model_bsp_iterator_new(&iterator, instance->model, instance->collision_model, instance->region_permutation_indices);

	while (collision_model_bsp_iterator_next(&iterator))
	{
		real_point3d transformed_point;
		real_matrix4x3 inverted_matrix;
		real_vector3d transformed_vector;
		long node_index = iterator.bsp_reference & 0xFF;

		matrix4x3_inverse(&instance->matrices[node_index], &inverted_matrix);
		matrix4x3_transform_point(&inverted_matrix, point, &transformed_point);
		matrix4x3_transform_vector(&inverted_matrix, vector, &transformed_vector);

		if (collision_bsp_test_vector(flags, iterator.bsp, 0, NULL, &transformed_point, &transformed_vector, result->bsp_result.t, &result->bsp_result))
		{
			result->bsp_reference = iterator.bsp_reference;
			result->node_index = (short)node_index;
			result->region_index = (short)((iterator.bsp_reference >> 24) & 0xFF);
			hit = true;
		}
	}

	collision_log_end_function(_collision_function_vector_intersect_model);

	return hit;
}

bool collision_model_test_pill(
	collision_model_instance const *instance,
	real_point3d const *point,
	real_vector3d const *vector,
	real radius,
	collision_model_test_pill_result *result)
{
	collision_model_bsp_iterator iterator;
	bool hit = false;

	result->bsp_result.t = k_real_max;

	collision_model_bsp_iterator_new(&iterator, instance->model, instance->collision_model, instance->region_permutation_indices);

	while (collision_model_bsp_iterator_next(&iterator))
	{
		real_point3d transformed_point;
		real_matrix4x3 inverted_matrix;
		real_vector3d transformed_vector;
		long node_index = iterator.bsp_reference & 0xFF;
		real transformed_radius;

		matrix4x3_inverse(&instance->matrices[node_index], &inverted_matrix);
		matrix4x3_transform_point(&inverted_matrix, point, &transformed_point);
		matrix4x3_transform_vector(&inverted_matrix, vector, &transformed_vector);

		transformed_radius = inverted_matrix.scale * radius;

		if (collision_bsp_test_pill(iterator.bsp, &transformed_point, &transformed_vector, transformed_radius, result->bsp_result.t, &result->bsp_result))
		{
			result->bsp_reference = iterator.bsp_reference;
			result->node_index = (short)node_index;
			result->region_index = (short)((iterator.bsp_reference >> 24) & 0xFF);
			hit = true;
		}
	}

	return hit;
}

bool collision_model_get_features_in_sphere(
	collision_model_instance const *instance,
	real_point3d const *center,
	real radius,
	real height,
	real width,
	collision_feature_list *features)
{
	collision_model_bsp_iterator iterator;
	bool added_features = false;

	collision_model_bsp_iterator_new(&iterator, instance->model, instance->collision_model, instance->region_permutation_indices);

	while (collision_model_bsp_iterator_next(&iterator))
	{
		collision_bsp_test_sphere_result result;
		real_matrix4x3 inverted_matrix;
		real_point3d transformed_center;
		long node_index = iterator.bsp_reference & 0xFF;
		real_matrix4x3 const *matrix = &instance->matrices[node_index];
		real transformed_radius;

		matrix4x3_inverse(matrix, &inverted_matrix);
		matrix4x3_transform_point(&inverted_matrix, center, &transformed_center);

		transformed_radius = inverted_matrix.scale * radius;

		if (collision_bsp_test_sphere(iterator.bsp, 0, NULL, &transformed_center, transformed_radius, &result))
		{
			collision_bsp_get_features_in_sphere(iterator.bsp, &result, matrix, height, width, instance->object_index, iterator.bsp_reference, features);

			added_features = true;
		}
	}

	return added_features;
}

void render_debug_collision_model(
	collision_model_instance const *instance)
{
	collision_model_bsp_iterator iterator;

	collision_model_bsp_iterator_new(&iterator, instance->model, instance->collision_model, instance->region_permutation_indices);

	while (collision_model_bsp_iterator_next(&iterator))
	{
		if (iterator.bsp->surfaces.count > 0 && iterator.bsp->edges.count > 0 && iterator.bsp->vertices.count > 0)
		{
			long node_index = iterator.bsp_reference & 0xFF;

			render_debug_collision_bsp(iterator.bsp, &instance->matrices[node_index]);
		}
	}
}
