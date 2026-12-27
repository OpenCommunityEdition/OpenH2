#include "mcc/vista.h"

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

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\collision_models.cpp"

/* ---------- public code */

bool collision_model_instance_new(
	collision_model_instance *instance,
	long object_index)
{
	object_datum const *object = object_get(object_index);
	object_definition const *object_definition = (::object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 27, object_definition);
	bool success = false;

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition const *model = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		if (model->collision_model.index != NONE)
		{
			collision_model_definition const *collision_model = (collision_model_definition const *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model->collision_model.index);
			long region_count;
			char *region_permutation_indices;
			long node_matrices_count;
			real_matrix4x3 const *node_matrices;

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			node_matrices = object_get_node_matrices(object_index, &node_matrices_count);

			match_assert(THIS_FILE, 45, region_count==model->runtime_regions.count);
			match_assert(THIS_FILE, 46, node_matrices_count==model->runtime_nodes.count);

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

__declspec(noinline) bool collision_model_bsp_iterator_next(
	collision_model_bsp_iterator *iterator)
{
	collision_model_region const *region;
	collision_model_permutation const *permutation;
	long region_index;
	long permutation_index;
	long bsp_index;

	match_assert(THIS_FILE, 130, iterator);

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
				match_assert(THIS_FILE, 170, region_index >= 0 && region_index < _countof(iterator->collision_region_permutation_indices));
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
		match_assert(THIS_FILE, 206, bsp);

		match_assert(THIS_FILE, 207, bsp->node_index>=0 && bsp->node_index<iterator->collision_model->nodes.count);
		match_assert(THIS_FILE, 208, bsp->bsp.bsp3d.nodes.count>0);

		iterator->bsp_reference = ((region_index & 0xFF) << 24) | ((permutation_index & 0xFF) << 16) | ((bsp_index & 0xFF) << 8) | (bsp->node_index & 0xFF);
		iterator->bsp = &bsp->bsp;
	}

	return iterator->bsp != NULL;
}

collision_bsp const *collision_model_get_bsp(
	collision_model_instance const *instance,
	unsigned long bsp_reference)
{
	match_assert(THIS_FILE, 225, instance);
	match_assert(THIS_FILE, 226, instance->collision_model);
	match_assert(THIS_FILE, 227, bsp_reference!=NONE);

	collision_model_region const *region = TAG_BLOCK_GET_ELEMENT(&instance->collision_model->regions, (bsp_reference >> 24) & 0xFF, collision_model_region const);
	collision_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, (bsp_reference >> 16) & 0xFF, collision_model_permutation const);
	collision_model_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, (bsp_reference >> 8) & 0xFF, collision_model_bsp const);

	return &bsp->bsp;
}

long collision_model_get_bsp_node_index(
	collision_model_instance const *instance,
	unsigned long bsp_reference)
{
	match_assert(THIS_FILE, 242, instance);
	match_assert(THIS_FILE, 243, instance->collision_model);
	match_assert(THIS_FILE, 244, bsp_reference!=NONE);

	long node_index = bsp_reference & 0xFF;

	match_assert(THIS_FILE, 247, node_index>=0 && node_index<instance->collision_model->nodes.count);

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

	match_assert(THIS_FILE, 262, bsp);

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
