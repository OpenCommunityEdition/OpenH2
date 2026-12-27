#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_constants.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_profile.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/path_flying.h"
#include "ai/path_obstacle_avoidance.h"
#include "ai/path_smoothing.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\path.cpp"

#define PATH_COST_ESTIMATE_GRANULARITY 0.1f

enum
{
	PATH_HASH_TABLE_SIZE_PER_KEY = 8,
	PATH_HASH_KEY_MASK = 511,
	PATH_HASH_TABLE_MASK = 4095,
	k_maximum_path_links_per_sector = 64
};

static real const k_maximum_raw_path_length = 40.0f;

/* ---------- types */

struct path_link
{
	long adjacent_sector_index;
	short adjacent_pathfinding_sector_flags;
	path_step_source source;
	ai_point3d base_point;
	real_vector3d link_vector;
	bool threshold;
	bool non_blocking_threshold;
	bool use_distance_metric;
};

/* ---------- prototypes */

static bool path_heap_verify(path_state *state, short ignore_node_index, short ignore_heap_location);
void path_heap_bubble_up(path_state *state, short heap_location);
void path_heap_bubble_down(path_state *state, short heap_location);
void path_heap_insert(path_state *state, short node_index, short quantized_cost_estimate);

/* ---------- globals */

static profile_section ai_path_approach_point_from_origin_section = { "ai_path_approach_point_from_origin", NONE, true };
static profile_section ai_path_distance_from_origin_section = { "ai_path_distance_from_origin", NONE, true };
static profile_section ai_path_build_raw_path_unkink_section = { "ai_path_build_raw_path_unkink", NONE, true };
static profile_section ai_path_build_raw_path_section = { "ai_path_build_raw_path", NONE, true };
static profile_section ai_general_path_build_path_section = { "ai_general_path_build_path", NONE, true };
static profile_section ai_general_path_find_section = { "ai_general_path_find", NONE, true };

/* ---------- code */

void path_input_set_start(
	path_input *input,
	ai_point3d const *start_point,
	long start_sector_index)
{
	input->start_valid = true;
	input->start_point = *start_point;
	input->start_sector_index = start_sector_index;
}

void path_input_set_attractor(
	path_input *input,
	real_point3d const *attractor_point,
	real radius,
	long object_index,
	real weight,
	bool obstacle_avoid_attractor)
{
	input->attractor_valid = true;
	input->attractor_point = *attractor_point;
	input->attractor_radius = radius;
	input->attractor_object_index = object_index;
	input->attractor_weight = weight;
	input->obstacle_avoid_attractor = obstacle_avoid_attractor;
}

void path_input_set_search_bounds(
	path_input *input,
	real maximum_distance)
{
	input->search_bounded = true;
	input->search_maximum_distance = maximum_distance;
}

void path_error_stage_advance(
	path_error_info *error_info)
{
	error_info->error_stage++;
	if (error_info->error_stage > k_path_error_max_error_stage)
	{
		error_info->error_stage = 0;
	}
}

void path_state_destination(
	path_state *state,
	ai_point3d const *destination_point,
	long destination_sector_index,
	real destination_accept_radius)
{
	state->destination_valid = true;
	state->destination.point = *destination_point;
	state->destination.sector_index = destination_sector_index;
	state->destination.target_radius = destination_accept_radius;
}

static bool path_heap_verify(
	path_state *state,
	short ignore_node_index,
	short ignore_heap_location)
{
	bool valid = true;
	return valid;
}

void path_heap_bubble_up(
	path_state *state,
	short heap_location)
{
	match_assert(THIS_FILE, 1719, (heap_location >= 1) && (heap_location <= PATH_NODE_LIST_SIZE));
	short node_index = state->heap[heap_location].node_index;
	short node_cost = state->heap[heap_location].quantized_cost_estimate;
	match_assert(THIS_FILE, 1724, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
	match_assert(THIS_FILE, 1725, state->node_list[node_index].quantized_cost_estimate == node_cost);

	while (heap_location > 1)
	{
		match_assert(THIS_FILE, 1729, path_heap_verify(state, node_index, heap_location));
		short parent_location = heap_location >> 1;
		short parent_node_index = state->heap[parent_location].node_index;
		short parent_cost_estimate = state->heap[parent_location].quantized_cost_estimate;
		match_assert(THIS_FILE, 1740, (parent_node_index >= 0) && (parent_node_index < PATH_NODE_LIST_SIZE));
		match_assert(THIS_FILE, 1741, state->node_list[parent_node_index].heap_location == parent_location);
		match_assert(THIS_FILE, 1742, state->node_list[parent_node_index].quantized_cost_estimate == parent_cost_estimate);
		if (node_cost >= parent_cost_estimate)
		{
			break;
		}
		state->heap[heap_location].node_index = parent_node_index;
		state->heap[heap_location].quantized_cost_estimate = parent_cost_estimate;
		state->node_list[parent_node_index].heap_location = heap_location;
		heap_location = parent_location;
	}

	state->heap[heap_location].node_index = node_index;
	state->heap[heap_location].quantized_cost_estimate = node_cost;
	state->node_list[node_index].heap_location = heap_location;
	match_assert(THIS_FILE, 1760, path_heap_verify(state, NONE, NONE));
}

void path_heap_bubble_down(
	path_state *state,
	short heap_location)
{
	match_assert(THIS_FILE, 1777, (heap_location >= 1) && (heap_location <= PATH_NODE_LIST_SIZE));
	short node_index = state->heap[heap_location].node_index;
	short node_cost = state->heap[heap_location].quantized_cost_estimate;
	match_assert(THIS_FILE, 1782, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
	match_assert(THIS_FILE, 1783, state->node_list[node_index].quantized_cost_estimate == node_cost);

	while (true)
	{
		short child;
		short best_heap_location = heap_location;
		short best_node_index = node_index;
		short best_cost = node_cost;

		match_assert(THIS_FILE, 1788, path_heap_verify(state, node_index, heap_location));
		for (child = 0; child < 2; child++)
		{
			short child_heap_location = (short)(heap_location * 2 + child);
			if (child_heap_location < state->heap_count)
			{
				short child_node_index = state->heap[child_heap_location].node_index;
				short child_cost = state->heap[child_heap_location].quantized_cost_estimate;
				match_assert(THIS_FILE, 1803, (child_node_index >= 0) && (child_node_index < PATH_NODE_LIST_SIZE));
				match_assert(THIS_FILE, 1804, state->node_list[child_node_index].heap_location == child_heap_location);
				match_assert(THIS_FILE, 1805, state->node_list[child_node_index].quantized_cost_estimate == child_cost);
				if (child_cost < best_cost)
				{
					best_heap_location = child_heap_location;
					best_node_index = child_node_index;
					best_cost = child_cost;
				}
			}
			else
			{
				break;
			}
		}

		if (best_heap_location == heap_location)
		{
			break;
		}
		state->heap[heap_location].node_index = best_node_index;
		state->heap[heap_location].quantized_cost_estimate = best_cost;
		state->node_list[best_node_index].heap_location = heap_location;
		heap_location = best_heap_location;
	}

	state->heap[heap_location].node_index = node_index;
	state->heap[heap_location].quantized_cost_estimate = node_cost;
	state->node_list[node_index].heap_location = heap_location;
	match_assert(THIS_FILE, 1838, path_heap_verify(state, NONE, NONE));
}

void path_heap_insert(
	path_state *state,
	short node_index,
	short quantized_cost_estimate)
{
	match_assert(THIS_FILE, 1883, path_heap_verify(state, node_index, NONE));
	match_assert(THIS_FILE, 1889, state->heap_count >= 1);
	if (state->heap_count < PATH_NODE_LIST_SIZE)
	{
		short new_heap_location = state->heap_count;
		state->heap_count++;
		state->heap[new_heap_location].node_index = node_index;
		state->heap[new_heap_location].quantized_cost_estimate = quantized_cost_estimate;
		path_heap_bubble_up(state, new_heap_location);
	}
	else
	{
		error(_error_silent, "path_heap_insert: overflowed static size heap");
	}
	match_assert(THIS_FILE, 1897, path_heap_verify(state, NONE, NONE));
}

#ifdef DEBUG
path_node *path_get_node(
	path_state *state,
	short node_index)
{
	match_assert(THIS_FILE, 2226, node_index != NONE);
	match_assert(THIS_FILE, 2227, (node_index >= 0) && (node_index < state->node_count));
	return &state->node_list[node_index];
}
#endif

short path_node_from_hash_table(
	path_state *state,
	long sector_index)
{
	short hash_table_index = (short)((sector_index & PATH_HASH_KEY_MASK) * PATH_HASH_TABLE_SIZE_PER_KEY);
	short node_index;
	do
	{
		node_index = state->hash_table[hash_table_index];
		hash_table_index = (short)((hash_table_index + 1) & PATH_HASH_TABLE_MASK);
		if (node_index == NONE)
		{
			break;
		}
	} while (state->node_list[node_index].sector_index != sector_index);
	return node_index;
}

void closest_point_to_attractor(
	real_point3d const *p0,
	real_point3d const *p1,
	real_point3d const *attractor_point,
	real_point3d *result)
{
	real_vector3d p0p1;
	real_vector3d p0q;
	real mag_squared;
	real t;

	vector_from_points3d(p0, p1, &p0p1);
	mag_squared = magnitude_squared3d(&p0p1);
	if (mag_squared > 0.0f)
	{
		/* an original bug: the vector points the wrong way, so an attractor beside the segment gives p1, not the closest point */
		vector_from_points3d(attractor_point, p0, &p0q);
		t = dot_product3d(&p0p1, &p0q) / mag_squared;
		if (t < 0.0f || t > 1.0f)
		{
			*result = *p1;
		}
		else
		{
			point_from_line3d(p0, &p0p1, t, result);
		}
	}
	else
	{
		*result = *p0;
	}
}

real path_attractor_weight(
	path_state const *state,
	ai_point3d const *p0,
	ai_point3d const *p1,
	real *distance_reference)
{
	real distance_squared;
	real attractor_weight = 0.0f;
	real distance = k_real_max;
	real_point3d local_p1;
	real_point3d local_attractor;
	real_point3d closest_point;

	ai_reference_frame_inverse_transform_point(p0->reference_frame, &p1->point, &local_p1);
	ai_reference_frame_inverse_transform_point(p0->reference_frame, &state->input.attractor_point, &local_attractor);
	closest_point_to_attractor(&p0->point, &local_p1, &local_attractor, &closest_point);
	distance_squared = distance_squared3d(&local_attractor, &closest_point);
	if (distance_squared < SQR(state->input.attractor_radius))
	{
		distance = square_root(distance_squared);
		attractor_weight = (1.0f - distance / state->input.attractor_radius) * state->input.attractor_weight;
	}
	match_assert(THIS_FILE, 2323, distance_reference);
	*distance_reference = distance;
	return attractor_weight;
}
