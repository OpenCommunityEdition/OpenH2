/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_reference_frame.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/collision_models.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: report invalid map references to the native shell. */
#include <stdexcept>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\ai_reference_frame.cpp"

enum
{
	k_maximum_environment_objects_per_scenario = 2000
};

/* ---------- globals */

ai_reference_frame *g_ai_reference_frame_data;

/* ---------- public code */

#ifdef OPENH2_NATIVE
/* port: frame storage is allocated separately from the environment object table. */
static void ai_reference_frame_check(short index)
{
	if (!g_ai_reference_frame_data || index < 0 || index >= k_maximum_reference_frames_per_map)
		throw std::runtime_error("Invalid AI reference frame");
}
#endif

bool environment_object_refresh_reference_frame(pathfinding_data *data, long object_index)
{
	bool result = false;
	short object_ref_index = environment_object_get_object_ref_index(object_index);
	if (object_ref_index >= 0 && object_ref_index < data->object_refs.count)
	{
		pathfinding_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&data->object_refs, object_ref_index, pathfinding_object_reference);
		if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit))
		{
#ifdef OPENH2_NATIVE
			/* port: validate every assignment before changing any frame for this object. */
			if (object_ref->nodes.count < 0 || object_ref->nodes.count > SHORT_MAX ||
				(object_ref->nodes.count && !object_ref->nodes.address))
				throw std::runtime_error("Invalid AI reference node count");
			for (long i = 0; i < object_ref->nodes.count; i++)
			{
				environment_object_node_reference const *node = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, i, environment_object_node_reference);
				if (node->reference_frame_index != NONE)
					ai_reference_frame_check(node->reference_frame_index);
			}
#endif
			for (short node_index = 0; node_index < object_ref->nodes.count; node_index++)
			{
				environment_object_node_reference *node_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, node_index, environment_object_node_reference);
#ifdef OPENH2_NATIVE
				/* port: nodes without a frame have no entry to update. */
				if (node_ref->reference_frame_index == NONE)
					continue;
#endif
				/* an original bug: the array has only k_maximum_reference_frames_per_map entries, so this lets bad indices through */
				match_assert(THIS_FILE, 54, node_ref->reference_frame_index < k_maximum_environment_objects_per_scenario);
				ai_reference_frame *frame = &g_ai_reference_frame_data[node_ref->reference_frame_index];
				frame->object_index = object_index;
				frame->node_index = node_index;
				frame->projection_axis = node_ref->projection_axis;
				frame->projection_sign = node_ref->projection_sign;
			}
		}
	}
	return result;
}

void ai_refresh_reference_frames()
{
	long runtime_environment_object_indices[k_maximum_environment_objects_per_scenario];
	scenario *scenario = global_scenario_get();
	long object_count = find_runtime_environment_objects(scenario, runtime_environment_object_indices, NUMBEROF(runtime_environment_object_indices));
	::pathfinding_data *pathfinding_data = global_pathfinding_data_get();

	for (short frame_index = 0; frame_index < k_maximum_reference_frames_per_map; frame_index++)
	{
		ai_reference_frame *frame = &g_ai_reference_frame_data[frame_index];
		frame->object_index = NONE;
	}

	if (pathfinding_data != NULL)
	{
		for (short pathfinding_object_index = 0; pathfinding_object_index < object_count; pathfinding_object_index++)
		{
			long object_index = runtime_environment_object_indices[pathfinding_object_index];
			if (object_index != NONE)
			{
				environment_object_refresh_reference_frame(pathfinding_data, object_index);
			}
		}
	}
}

short ai_reference_frame_get(long object_index, dword bsp_reference)
{
	short result = NONE;
	pathfinding_data *data = global_pathfinding_data_get();
	if (data != NULL)
	{
		short object_ref_index = environment_object_get_object_ref_index(object_index);
		if (object_ref_index >= 0 && object_ref_index < data->object_refs.count)
		{
			pathfinding_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&data->object_refs, object_ref_index, pathfinding_object_reference);
			if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit) && bsp_reference != (dword)NONE)
			{
				collision_model_instance instance;
				if (collision_model_instance_new(&instance, object_index))
				{
					short node_index = (short)collision_model_get_bsp_node_index(&instance, bsp_reference);
					if (node_index >= 0 && node_index < object_ref->nodes.count)
					{
						environment_object_node_reference *node_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, node_index, environment_object_node_reference);
						result = node_ref->reference_frame_index;
					}
				}
			}
		}
	}
	return result;
}

void ai_reference_frame_handle_deleted_object(long object_index)
{
	object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);
	if (object->object.object_identifier.get_type() == _object_type_machine)
	{
		for (short frame_index = 0; frame_index < k_maximum_reference_frames_per_map; frame_index++)
		{
			ai_reference_frame *frame = &g_ai_reference_frame_data[frame_index];
			if (frame->object_index == object_index)
			{
				frame->object_index = NONE;
			}
		}
	}
}

collision_bsp const *ai_reference_frame_get_collision_bsp(short ai_reference_frame_index)
{
	collision_bsp const *bsp = NULL;
	if (ai_reference_frame_index != NONE)
	{
#ifdef OPENH2_NATIVE
		/* port: use the same frame limit as the refresh caller. */
		ai_reference_frame_check(ai_reference_frame_index);
#endif
		match_assert(THIS_FILE, 160, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			collision_model_instance instance;
			if (collision_model_instance_new(&instance, frame->object_index))
			{
				collision_model_bsp_iterator iterator;
				collision_model_bsp_iterator_new(&iterator, instance.model, instance.collision_model, instance.region_permutation_indices);
				while (collision_model_bsp_iterator_next(&iterator))
				{
					if (collision_model_get_bsp_node_index(&instance, iterator.bsp_reference) == frame->node_index)
					{
						bsp = collision_model_get_bsp(&instance, iterator.bsp_reference);
						break;
					}
				}
			}
		}
	}
	else
	{
		bsp = global_collision_bsp_get();
	}
	return bsp;
}

bool ai_point3d_new(real_point3d *world_position, long object_index, dword bsp_reference, ai_point3d *out)
{
	if (object_index == NONE)
	{
		out->point = *world_position;
		out->reference_frame = NONE;
	}
	else
	{
		short reference_frame = ai_reference_frame_get(object_index, bsp_reference);
		if (reference_frame == NONE)
		{
			out->point = *world_position;
			out->reference_frame = NONE;
		}
		else
		{
			if (ai_reference_frame_inverse_transform_point(reference_frame, world_position, &out->point))
			{
				out->reference_frame = reference_frame;
			}
			else
			{
				out->point = *world_position;
				out->reference_frame = NONE;
			}
		}
	}
	return true;
}

bool ai_reference_frame_transform_point(short ai_reference_frame_index, real_point3d const *point_in, real_point3d *point_out)
{
	bool result = false;
	if (ai_reference_frame_index != NONE)
	{
#ifdef OPENH2_NATIVE
		/* port: use the same frame limit as the refresh caller. */
		ai_reference_frame_check(ai_reference_frame_index);
#endif
		match_assert(THIS_FILE, 242, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(frame->object_index, &node_count);
			if (frame->node_index >= 0 && frame->node_index < node_count)
			{
				real_point3d temp_point;
				inverse_project_point3d(point_in, frame->projection_axis, frame->projection_sign, &temp_point);
				matrix4x3_transform_point(&node_matrices[frame->node_index], &temp_point, point_out);
				result = true;
			}
			else
			{
				*point_out = *point_in;
#ifdef DEBUG
				if (ai_debug.naimad_spew)
				{
					object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
					error(_error_silent, "AI ERROR: Reference frame node reference out of bounds for object %s", tag_get_name(object->definition_index));
				}
#endif
			}
		}
		else
		{
			*point_out = *point_in;
		}
	}
	else
	{
		*point_out = *point_in;
		result = true;
	}
	return result;
}

bool ai_reference_frame_transform_point_manual(ai_reference_frame *frame, real_point3d const *point_in, real_point3d *point_out)
{
	bool result = false;
	if (frame->object_index != NONE)
	{
		long node_count;
		real_matrix4x3 *node_matrices = object_get_node_matrices(frame->object_index, &node_count);
		if (frame->node_index >= 0 && frame->node_index < node_count)
		{
			real_point3d temp_point;
			inverse_project_point3d(point_in, frame->projection_axis, frame->projection_sign, &temp_point);
			matrix4x3_transform_point(&node_matrices[frame->node_index], &temp_point, point_out);
			result = true;
		}
		else
		{
			*point_out = *point_in;
#ifdef DEBUG
			if (ai_debug.naimad_spew)
			{
				object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
				error(_error_silent, "AI ERROR: Reference frame node reference out of bounds for object %s", tag_get_name(object->definition_index));
			}
#endif
		}
	}
	else
	{
		*point_out = *point_in;
	}
	return result;
}

bool ai_reference_frame_transform_vector(short ai_reference_frame_index, real_vector3d const *vector_in, real_vector3d *vector_out)
{
	bool result = false;
	if (ai_reference_frame_index != NONE)
	{
#ifdef OPENH2_NATIVE
		/* port: use the same frame limit as the refresh caller. */
		ai_reference_frame_check(ai_reference_frame_index);
#endif
		match_assert(THIS_FILE, 344, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(frame->object_index, &node_count);
			if (frame->node_index >= 0 && frame->node_index < node_count)
			{
				real_vector3d temp_vector;
				inverse_project_point3d((real_point3d const *)vector_in, frame->projection_axis, frame->projection_sign, (real_point3d *)&temp_vector);
				matrix4x3_transform_vector(&node_matrices[frame->node_index], &temp_vector, vector_out);
				result = true;
			}
			else
			{
				*vector_out = *vector_in;
#ifdef DEBUG
				if (ai_debug.naimad_spew)
				{
					object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
					error(_error_silent, "AI ERROR: Reference frame node reference out of bounds for object %s", tag_get_name(object->definition_index));
				}
#endif
			}
		}
		else
		{
			*vector_out = *vector_in;
		}
	}
	else
	{
		*vector_out = *vector_in;
		result = true;
	}
	return result;
}

bool ai_reference_frame_inverse_transform_point(short ai_reference_frame_index, real_point3d const *point_in, real_point3d *point_out)
{
	bool result = false;
	if (ai_reference_frame_index != NONE)
	{
#ifdef OPENH2_NATIVE
		/* port: use the same frame limit as the refresh caller. */
		ai_reference_frame_check(ai_reference_frame_index);
#endif
		match_assert(THIS_FILE, 401, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(frame->object_index, &node_count);
			if (frame->node_index >= 0 && frame->node_index < node_count)
			{
				real_point3d temp_point;
				matrix4x3_inverse_transform_point(&node_matrices[frame->node_index], point_in, &temp_point);
				project_point3d(&temp_point, frame->projection_axis, frame->projection_sign, point_out);
				result = true;
			}
			else
			{
				*point_out = *point_in;
#ifdef DEBUG
				if (ai_debug.naimad_spew)
				{
					object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
					error(_error_silent, "AI ERROR: Reference frame node reference out of bounds for object %s", tag_get_name(object->definition_index));
				}
#endif
			}
		}
		else
		{
			*point_out = *point_in;
		}
	}
	else
	{
		*point_out = *point_in;
		result = true;
	}
	return result;
}

bool ai_reference_frame_inverse_transform_vector(short ai_reference_frame_index, real_vector3d const *vector_in, real_vector3d *vector_out)
{
	bool result = false;
	if (ai_reference_frame_index != NONE)
	{
#ifdef OPENH2_NATIVE
		/* port: use the same frame limit as the refresh caller. */
		ai_reference_frame_check(ai_reference_frame_index);
#endif
		match_assert(THIS_FILE, 458, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(frame->object_index, &node_count);
			if (frame->node_index >= 0 && frame->node_index < node_count)
			{
				real_vector3d temp_vector;
				matrix4x3_inverse_transform_vector(&node_matrices[frame->node_index], vector_in, &temp_vector);
				project_point3d((real_point3d const *)&temp_vector, frame->projection_axis, frame->projection_sign, (real_point3d *)vector_out);
				result = true;
			}
			else
			{
				*vector_out = *vector_in;
#ifdef DEBUG
				if (ai_debug.naimad_spew)
				{
					object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
					error(_error_silent, "AI ERROR: Reference frame node reference out of bounds for object %s", tag_get_name(object->definition_index));
				}
#endif
			}
		}
		else
		{
			*vector_out = *vector_in;
		}
	}
	else
	{
		*vector_out = *vector_in;
		result = true;
	}
	return result;
}

bool ai_reference_frame_transform_ai_point(short reference_frame, ai_point3d const *point_in, ai_point3d *point_out)
{
	bool result = false;
	if (point_in->reference_frame == reference_frame)
	{
		result = true;
		if (point_in != point_out)
		{
			*point_out = *point_in;
		}
	}
	else
	{
		real_point3d world_point_in;
		ai_point_get_position(point_in, &world_point_in);
		if (ai_reference_frame_inverse_transform_point(reference_frame, &world_point_in, &point_out->point))
		{
			result = true;
		}
		point_out->reference_frame = reference_frame;
	}
	return result;
}

real_point3d *ai_point_get_position(ai_point3d const *position, real_point3d *result)
{
	if (position->reference_frame != NONE)
	{
		if (ai_reference_frame_transform_point(position->reference_frame, &position->point, result))
		{
		}
		else
		{
			*result = position->point;
		}
	}
	else
	{
		*result = position->point;
	}
	return result;
}

bool ai_point_from_world_position(short reference_frame, real_point3d const *world_point, ai_point3d *point_out)
{
	bool result = false;
	if (ai_reference_frame_inverse_transform_point(reference_frame, world_point, &point_out->point))
	{
		point_out->reference_frame = reference_frame;
		result = true;
	}
	return result;
}

short sector_find_reference_frame(long sector_index)
{
	short result = NONE;
	pathfinding_data *data = global_pathfinding_data_get();
	if (data != NULL && sector_index >= 0 && sector_index < data->sectors.count)
	{
		::sector *sector = TAG_BLOCK_GET_ELEMENT(&data->sectors, sector_index, ::sector);
		if (TEST_FLAG(sector->flags, _sector_mobile))
		{
			for (short object_ref_index = 0; object_ref_index < data->object_refs.count; object_ref_index++)
			{
				pathfinding_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&data->object_refs, object_ref_index, pathfinding_object_reference);
				if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit)
					&& sector_index >= object_ref->first_sector_index
					&& sector_index <= object_ref->last_sector_index)
				{
					for (short bsp2d_ref_index = 0; bsp2d_ref_index < object_ref->bsps.count; bsp2d_ref_index++)
					{
						environment_object_bsp_reference *bsp2d_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->bsps, bsp2d_ref_index, environment_object_bsp_reference);
						if (sector_index >= bsp2d_ref->first_sector_index && sector_index <= bsp2d_ref->last_sector_index)
						{
							if (bsp2d_ref->node_index >= 0 && bsp2d_ref->node_index < object_ref->nodes.count)
							{
								environment_object_node_reference *node_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, bsp2d_ref->node_index, environment_object_node_reference);
								result = node_ref->reference_frame_index;
							}
							break;
						}
					}
					break;
				}
			}
		}
	}
	return result;
}

real ai_distance3d(ai_point3d const *p0, ai_point3d const *p1)
{
	return square_root(ai_distance_squared3d(p0, p1));
}

real ai_distance_squared3d(ai_point3d const *p0, ai_point3d const *p1)
{
	real result;
	if (p0->reference_frame == p1->reference_frame)
	{
		result = distance_squared3d(&p0->point, &p1->point);
	}
	else
	{
		real_point3d wp0;
		real_point3d wp1;
		ai_point_get_position(p0, &wp0);
		ai_point_get_position(p1, &wp1);
		result = distance_squared3d(&wp0, &wp1);
	}
	return result;
}

real ai_distance3d(ai_point3d const *p0, real_point3d const *p1)
{
	return square_root(ai_distance_squared3d(p0, p1));
}

real ai_distance_squared3d(ai_point3d const *p0, real_point3d const *p1)
{
	real result;
	if (p0->reference_frame == NONE)
	{
		result = distance_squared3d(&p0->point, p1);
	}
	else
	{
		real_point3d wp0;
		ai_point_get_position(p0, &wp0);
		result = distance_squared3d(&wp0, p1);
	}
	return result;
}

void ai_vector_from_points3d(ai_point3d const *p0, ai_point3d const *p1, real_vector3d *result)
{
	if (p0->reference_frame == p1->reference_frame)
	{
		vector_from_points3d(&p0->point, &p1->point, result);
		if (p0->reference_frame != NONE)
		{
			ai_reference_frame_transform_vector(p0->reference_frame, result, result);
		}
	}
	else
	{
		real_point3d wp0;
		real_point3d wp1;
		ai_point_get_position(p0, &wp0);
		ai_point_get_position(p1, &wp1);
		vector_from_points3d(&wp0, &wp1, result);
	}
}

void ai_vector_from_points3d(real_point3d const *p0, ai_point3d const *p1, real_vector3d *result)
{
	if (p1->reference_frame == NONE)
	{
		vector_from_points3d(p0, &p1->point, result);
	}
	else
	{
		real_point3d wp1;
		ai_point_get_position(p1, &wp1);
		vector_from_points3d(p0, &wp1, result);
	}
}

bool ai_reference_frame_verify(short frame_index)
{
	bool result = true;
	if (frame_index == NONE)
	{
		result = true;
	}
	else
	{
#ifdef OPENH2_NATIVE
		/* port: verification can report an unavailable frame directly. */
		if (!g_ai_reference_frame_data || frame_index < 0 || frame_index >= k_maximum_reference_frames_per_map)
			return false;
#endif
		ai_reference_frame *frame = &g_ai_reference_frame_data[frame_index];
		if (frame->object_index == NONE)
		{
			result = false;
		}
		else
		{
			object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
			if (object->object.location.cluster_index == NONE)
			{
				result = false;
			}
			else
			{
				result = true;
			}
		}
	}
	return result;
}
