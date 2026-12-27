#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/character_definitions.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/path_flying.h"
#include "ai/sector.h"
#include "ai/zone.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\path_flying.cpp"

enum
{
	k_max_flight_hints_per_area = 50,
	k_max_points_per_flight_hint = 10,
	k_max_flight_hint_references_per_area = 10
};

enum
{
	_flight_point_undefined = 0,
	_flight_point_clear,
	_flight_point_obstructed
};

/* ---------- types */

struct flight_hint_reference
{
	short flight_hint_index;
	short point_index;
};

/* ---------- prototypes */

bool flight_test_points(real_point3d const *point0, real_point3d const *point1, long ignore_object_index, long ignore_target_object_index);
bool firing_position_path_3d_available(real_point3d const *start_point, long ignore_object_index, firing_position_ref firing_position_index, flight_evaluation_cache *flight_cache);
bool flight_hint_any_point_visible(long flight_hint_index, real_point3d const *start_point, long ignore_object_index, flight_evaluation_cache *flight_cache);
short test_cache_entry_internal(real_point3d const *start_point, long ignore_object_index, short cache_entry_index, flight_evaluation_cache *flight_cache);

/* ---------- code */

void flight_evaluation_cache_new(flight_evaluation_cache *cache)
{
	cache->point_count = 0;
}

bool path_3d_available(
	real_point3d const *start_point,
	ai_point3d const *end_point,
	long ignore_object_index,
	firing_position_ref firing_position_index,
	flight_evaluation_cache *flight_cache)
{
	bool found_path = false;
	bool path_blocked = false;
	{
		real_point3d world_end_point;

		ai_point_get_position(end_point, &world_end_point);
		path_blocked = !flight_test_points(start_point, &world_end_point, ignore_object_index, NONE);

		if (path_blocked
			&& flight_cache != NULL
			&& FIRING_POSITION_REF_RAW(firing_position_index) != FIRING_POSITION_REF_RAW(FP_REF_NONE)
			&& FIRING_POSITION_REF_STATIC(firing_position_index))
		{
			path_blocked = !firing_position_path_3d_available(start_point, ignore_object_index, firing_position_index, flight_cache);
		}

		if (!path_blocked)
		{
			found_path = true;
		}
	}

	return found_path;
}

bool flight_test_points(
	real_point3d const *point0,
	real_point3d const *point1,
	long ignore_object_index,
	long ignore_target_object_index)
{
	collision_result collision_result;
	bool result = true;

	if (collision_test_line(k_movement_collision_flags, point0, point1, ignore_object_index, ignore_target_object_index, &collision_result))
	{
		if (collision_result.t >= 1.0f
			|| distance_squared3d(point0, point1) * ((1.0f - collision_result.t) * (1.0f - collision_result.t)) < 0.1f)
		{
		}
		else
		{
			result = false;
		}
	}

	return result;
}

bool firing_position_path_3d_available(
	real_point3d const *start_point,
	long ignore_object_index,
	firing_position_ref firing_position_index,
	flight_evaluation_cache *flight_cache);

bool flight_hint_any_point_visible(
	long flight_hint_index,
	real_point3d const *start_point,
	long ignore_object_index,
	flight_evaluation_cache *flight_cache)
{
	bool result = false;
	bool found_hint_reference = false;

	for (short entry_index = 0; entry_index < flight_cache->point_count; entry_index++)
	{
		flight_hint_evaluation *evaluation = &flight_cache->evaluations[entry_index];

		if (evaluation->flight_hint_index == flight_hint_index)
		{
			found_hint_reference = true;

			if (evaluation->evaluation == _flight_point_clear)
			{
				result = true;
			}
		}
	}

	if (!result && found_hint_reference)
	{
		for (short entry_index = 0; entry_index < flight_cache->point_count; entry_index++)
		{
			flight_hint_evaluation *evaluation = &flight_cache->evaluations[entry_index];

			if (evaluation->flight_hint_index == flight_hint_index)
			{
				short value = test_cache_entry_internal(start_point, ignore_object_index, entry_index, flight_cache);

				if (value == _flight_point_clear)
				{
					result = true;
					break;
				}
			}
		}
	}

	return result;
}

short test_cache_entry_internal(
	real_point3d const *start_point,
	long ignore_object_index,
	short cache_entry_index,
	flight_evaluation_cache *flight_cache)
{
	flight_hint_evaluation *entry = &flight_cache->evaluations[cache_entry_index];
	short result = _flight_point_undefined;

	if (entry->evaluation != _flight_point_undefined)
	{
		result = entry->evaluation;
	}
	else
	{
		pathfinding_data *pf_data = global_pathfinding_data_get();

		result = _flight_point_obstructed;

		if (pf_data != NULL && pf_data->user_hints.count > 0)
		{
			user_hint_data *user_hint_data = TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, ::user_hint_data);
			user_flight_hint *hint = TAG_BLOCK_GET_ELEMENT(&user_hint_data->flight_hints, entry->flight_hint_index, user_flight_hint);
			real_point3d *flight_point;
			bool clear = false;

			match_assert(THIS_FILE, 272, entry && hint && (entry->point_index >= 0) && (entry->point_index < hint->points.count));

			flight_point = &TAG_BLOCK_GET_ELEMENT(&hint->points, entry->point_index, user_hint_flight_point)->point;
			clear = flight_test_points(start_point, flight_point, ignore_object_index, NONE);

			if (clear)
			{
				result = _flight_point_clear;
			}
			else
			{
				result = _flight_point_obstructed;
			}
		}

		entry->evaluation = result;
	}

	return result;
}
