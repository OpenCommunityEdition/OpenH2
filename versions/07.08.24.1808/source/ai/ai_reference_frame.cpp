/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/collision_models.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\ai_reference_frame.cpp"

enum
{
	k_maximum_environment_objects_per_scenario = 2000
};

/* ---------- globals */

ai_reference_frame *g_ai_reference_frame_data;

/* ---------- public code */

bool environment_object_refresh_reference_frame(pathfinding_data *data, long object_index)
{
	bool result = false;
	short object_ref_index = environment_object_get_object_ref_index(object_index);
	if (object_ref_index >= 0 && object_ref_index < data->object_refs.count)
	{
		environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&data->object_refs, object_ref_index, environment_object_reference);
		if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit))
		{
			for (short node_index = 0; node_index < object_ref->nodes.count; node_index++)
			{
				environment_object_node_reference *node_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, node_index, environment_object_node_reference);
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
			environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&data->object_refs, object_ref_index, environment_object_reference);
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
	if (match_assert_return(THIS_FILE, 539, position)->reference_frame != NONE)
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
				environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&data->object_refs, object_ref_index, environment_object_reference);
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

#ifdef TAG_BUILD

static short object_ref_get_reference_frame_index(pathfinding_data *data, long object_ref_index, short node_index)
{
	short reference_frame_index = NONE;

	match_assert(THIS_FILE, 732, object_ref_index != NONE);

	environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&data->object_refs, object_ref_index, environment_object_reference);

	if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit) && node_index >= 0 && node_index < object_ref->nodes.count)
	{
		reference_frame_index = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, node_index, environment_object_node_reference)->reference_frame_index;
	}

	return reference_frame_index;
}

static void ai_reference_frame_remap(
	pathfinding_data *data,
	short *reference_frame,
	real_point3d *point,
	bool regenerated,
	ai_reference_frame *old_frames)
{
	if (*reference_frame >= 0 && *reference_frame < k_maximum_reference_frames_per_map)
	{
		ai_reference_frame *frame = &old_frames[*reference_frame];

		if (regenerated)
		{
			if (frame->object_index != NONE)
			{
				short object_ref_index = environment_object_get_object_ref_index(frame->object_index);

				if (object_ref_index != NONE)
				{
					*reference_frame = object_ref_get_reference_frame_index(data, object_ref_index, frame->node_index);
				}
				else
				{
					object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
					long scenario_object_index;

					object->object.object_identifier.find_scenario_object(&scenario_object_index);

					if (object->object.object_identifier.get_type() == _object_type_scenery)
					{
						/* an original bug: the index is not passed */
						error(_error_category_ai, _error_silent, "AI WARNING: DETACHING POINT reference frame object not represented in new frame list. (scenery %i)");
					}
					else if (object->object.object_identifier.get_type() == _object_type_machine)
					{
						error(_error_category_ai, _error_silent, "AI WARNING: DETACHING POINT reference frame object not represented in new frame list. (machine %i)", scenario_object_index);
					}
					else
					{
						error(_error_category_ai, _error_silent, "AI WARNING: DETACHING POINT reference frame object not represented in new frame list.");
					}

					if (point != NULL)
					{
						if (frame->node_index != NONE)
						{
							ai_reference_frame_transform_point_manual(frame, point, point);
							*reference_frame = NONE;
						}
						else
						{
							match_vassert(THIS_FILE, 805, false, "CATASTROPHIC PATHFINDING ERROR: SEE ABOVE WARNING (DEBUG.TXT)");
						}
					}
				}
			}
			else
			{
				error(_error_category_ai, _error_silent, "AI ERROR: missing object reference.");
				error(_error_category_design, _error_silent, "If this was intentional, be sure to delete ALL dynamic points on this object");
				error(_error_category_design, _error_silent, "(hints, firing points, cs-points, etc.) before regenerating pathfinding");
				match_vassert(THIS_FILE, 816, false, "CATASTROPHIC PATHFINDING ERROR: SEE ABOVE WARNING (DEBUG.TXT)");
			}
		}
		else if (frame->object_ref_index >= 0 && frame->object_ref_index < data->object_refs.count)
		{
			*reference_frame = object_ref_get_reference_frame_index(data, frame->object_ref_index, frame->node_index);
		}
	}
}

void ai_reference_frames_build(scenario *scenario, bool assign)
{
	short num_frames = 0;

	for (short structure_bsp_index = 0; structure_bsp_index < scenario->ai_pathfinding_data.count && num_frames < k_maximum_reference_frames_per_map; structure_bsp_index++)
	{
		pathfinding_data *data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, structure_bsp_index, pathfinding_data);

		for (short object_ref_index = 0; object_ref_index < data->object_refs.count && num_frames < k_maximum_reference_frames_per_map; object_ref_index++)
		{
			environment_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&data->object_refs, object_ref_index, environment_object_reference);

			if (TEST_FLAG(object_ref->flags, _pathfinding_object_mobile_bit))
			{
				for (short node_index = 0; node_index < object_ref->nodes.count; node_index++)
				{
					environment_object_node_reference *node_ref = TAG_BLOCK_GET_ELEMENT(&object_ref->nodes, node_index, environment_object_node_reference);

					if (assign)
					{
						node_ref->reference_frame_index = num_frames;
					}
					else
					{
						match_assert(THIS_FILE, 863, node_ref->reference_frame_index == num_frames);
					}

					ai_reference_frame *frame = &g_ai_reference_frame_data[num_frames];

					frame->object_ref_index = object_ref_index;
					frame->node_index = node_index;
					frame->structure_bsp_index = structure_bsp_index;
					frame->projection_axis = node_ref->projection_axis;
					frame->projection_sign = node_ref->projection_sign;

					num_frames++;
					if (num_frames >= k_maximum_reference_frames_per_map)
					{
						break;
					}
				}
			}
		}
	}
}

void ai_reference_frames_initialize_for_new_structure_bsp(void)
{
	ai_reference_frames_build(global_scenario_get(), false);
	ai_refresh_reference_frames();
}

/* numbers the frames again, and gives all points of the scenario the new numbers of their frames */
void ai_reference_frames_rebuild(scenario *scenario, bool pathfinding_regenerated)
{
	ai_reference_frame old_frames[k_maximum_reference_frames_per_map];

	for (short frame_index = 0; frame_index < k_maximum_reference_frames_per_map; frame_index++)
	{
		ai_reference_frame *frame = &g_ai_reference_frame_data[frame_index];

		old_frames[frame_index] = *frame;
		frame->object_index = NONE;
		frame->object_ref_index = NONE;
		frame->node_index = NONE;
		frame->unknownC = NONE;
		frame->unknownE = NONE;
	}

	ai_reference_frames_build(scenario, true);
	ai_refresh_reference_frames();

	for (short structure_bsp_index = 0; structure_bsp_index < scenario->ai_pathfinding_data.count; structure_bsp_index++)
	{
		pathfinding_data *data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, structure_bsp_index, pathfinding_data);
		bool regenerated = pathfinding_regenerated && data == global_pathfinding_data_get();

		if (data->user_hints.count > 0)
		{
			user_hint_data *hints = TAG_BLOCK_GET_ELEMENT(&data->user_hints, 0, user_hint_data);

			for (short point_index = 0; point_index < hints->point_geometry.count; point_index++)
			{
				user_hint_point *point = TAG_BLOCK_GET_ELEMENT(&hints->point_geometry, point_index, user_hint_point);

				ai_reference_frame_remap(data, &point->point.reference_frame, &point->point.point, regenerated, old_frames);
			}

			for (short ray_index = 0; ray_index < hints->ray_geometry.count; ray_index++)
			{
				user_hint_ray *ray = TAG_BLOCK_GET_ELEMENT(&hints->ray_geometry, ray_index, user_hint_ray);

				ai_reference_frame_remap(data, &ray->point.reference_frame, &ray->point.point, regenerated, old_frames);
			}

			for (short line_index = 0; line_index < hints->line_segment_geometry.count; line_index++)
			{
				user_hint_line_segment *line = TAG_BLOCK_GET_ELEMENT(&hints->line_segment_geometry, line_index, user_hint_line_segment);

				ai_reference_frame_remap(data, &line->point0.reference_frame, &line->point0.point, regenerated, old_frames);
				ai_reference_frame_remap(data, &line->point1.reference_frame, &line->point1.point, regenerated, old_frames);
			}

			for (short parallelogram_index = 0; parallelogram_index < hints->parallelogram_geometry.count; parallelogram_index++)
			{
				user_hint_parallelogram *parallelogram = TAG_BLOCK_GET_ELEMENT(&hints->parallelogram_geometry, parallelogram_index, user_hint_parallelogram);

				ai_reference_frame_remap(data, &parallelogram->point0.reference_frame, &parallelogram->point0.point, regenerated, old_frames);
				ai_reference_frame_remap(data, &parallelogram->point1.reference_frame, &parallelogram->point1.point, regenerated, old_frames);
				ai_reference_frame_remap(data, &parallelogram->point2.reference_frame, &parallelogram->point2.point, regenerated, old_frames);
				ai_reference_frame_remap(data, &parallelogram->point3.reference_frame, &parallelogram->point3.point, regenerated, old_frames);
			}

			for (short polygon_index = 0; polygon_index < hints->polygon_geometry.count; polygon_index++)
			{
				user_hint_polygon *polygon = TAG_BLOCK_GET_ELEMENT(&hints->polygon_geometry, polygon_index, user_hint_polygon);

				for (short point_index = 0; point_index < polygon->points.count; point_index++)
				{
					user_hint_point *point = TAG_BLOCK_GET_ELEMENT(&polygon->points, point_index, user_hint_point);

					ai_reference_frame_remap(data, &point->point.reference_frame, &point->point.point, regenerated, old_frames);
				}
			}

			for (short well_index = 0; well_index < hints->well_hints.count; well_index++)
			{
				user_hint_well *well = TAG_BLOCK_GET_ELEMENT(&hints->well_hints, well_index, user_hint_well);

				for (short point_index = 0; point_index < well->points.count; point_index++)
				{
					user_hint_well_point *point = TAG_BLOCK_GET_ELEMENT(&well->points, point_index, user_hint_well_point);

					ai_reference_frame_remap(data, &point->position.reference_frame, &point->position.point, regenerated, old_frames);
				}
			}
		}

		if (!regenerated)
		{
			for (short hint_index = 0; hint_index < data->hints.count; hint_index++)
			{
				pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&data->hints, hint_index, pathfinding_hint_data);

				if (hint->type == _hint_type_jump)
				{
					short reference_frame1 = hint->jump.reference_frame0;
					short reference_frame3 = hint->jump.reference_frame1;

					/* an original bug: all four are the first point */
					sector_vertex *point0 = TAG_BLOCK_GET_ELEMENT(&data->sector_vertices, hint->jump.point_index0, sector_vertex);
					sector_vertex *point1 = TAG_BLOCK_GET_ELEMENT(&data->sector_vertices, hint->jump.point_index0, sector_vertex);
					sector_vertex *point2 = TAG_BLOCK_GET_ELEMENT(&data->sector_vertices, hint->jump.point_index0, sector_vertex);
					sector_vertex *point3 = TAG_BLOCK_GET_ELEMENT(&data->sector_vertices, hint->jump.point_index0, sector_vertex);

					ai_reference_frame_remap(data, &hint->jump.reference_frame0, &point0->point, regenerated, old_frames);
					ai_reference_frame_remap(data, &hint->jump.reference_frame1, &point2->point, regenerated, old_frames);
					ai_reference_frame_remap(data, &reference_frame1, &point1->point, regenerated, old_frames);
					ai_reference_frame_remap(data, &reference_frame3, &point3->point, regenerated, old_frames);
				}
			}
		}

		for (short zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
		{
			zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);

			if (zone->runtime_structure_bsp_reference_index == structure_bsp_index)
			{
				for (short firing_position_index = 0; firing_position_index < zone->firing_points.count; firing_position_index++)
				{
					firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, firing_position_index, firing_position_definition);

					ai_reference_frame_remap(data, &firing_position->position.reference_frame, &firing_position->position.point, regenerated, old_frames);
				}

				for (short area_index = 0; area_index < zone->areas.count; area_index++)
				{
					area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);

					if (TEST_FLAG(area->flags, _area_flags_manual_reference_frame_bit))
					{
						ai_reference_frame_remap(data, &area->manual_reference_frame, NULL, regenerated, old_frames);
					}
				}
			}
		}

		if (scenario->cs_script_data.count > 0)
		{
			cs_script_data *script_data = cs_scenario_get_script_data(scenario);

			for (short point_set_index = 0; point_set_index < script_data->point_sets.count; point_set_index++)
			{
				cs_point_set *point_set = cs_get_point_set(point_set_index);

				if (point_set->manual_bsp_index == structure_bsp_index)
				{
					for (short point_index = 0; point_index < point_set->point_data.count; point_index++)
					{
						cs_point *point = TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point);

						ai_reference_frame_remap(data, &point->position.reference_frame, &point->position.point, regenerated, old_frames);
					}

					if (TEST_BIT(point_set->flags, 0))
					{
						ai_reference_frame_remap(data, &point_set->manual_reference_frame, NULL, regenerated, old_frames);
					}
				}
			}
		}

		for (short squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
		{
			squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_definition);

			for (short location_index = 0; location_index < squad->starting_locations.count; location_index++)
			{
				actor_starting_location_definition *location = TAG_BLOCK_GET_ELEMENT(&squad->starting_locations, location_index, actor_starting_location_definition);
				short reference_frame = location->position.reference_frame;

				if (reference_frame >= 0 && reference_frame < k_maximum_reference_frames_per_map &&
					old_frames[reference_frame].structure_bsp_index == structure_bsp_index)
				{
					ai_reference_frame_remap(data, &location->position.reference_frame, &location->position.point, regenerated, old_frames);
				}
			}
		}
	}
}

#endif // TAG_BUILD
