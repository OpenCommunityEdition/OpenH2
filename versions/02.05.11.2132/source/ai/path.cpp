/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_profile.h"
#include "ai/path.h"
#include "ai/path_obstacle_avoidance.h"
#include "ai/path_smoothing.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/collision_bsp.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\path.cpp"

#define PATH_COST_ESTIMATE_GRANULARITY 0.1f

enum
{
	PATH_HASH_TABLE_SIZE_PER_KEY = 8,
	PATH_HASH_KEY_MASK = 511,
	PATH_HASH_TABLE_MASK = 4095,
	k_maximum_path_links_per_sector = 64
};

/* ---------- types */

struct path_link
{
	long adjacent_sector_index;
	short adjacent_pathfinding_sector_flags;
	long sector_link_index;
	real_point3d base_point;
	real_vector3d link_vector;
};

/* ---------- prototypes */

static void path_state_reset(path_state *state);
static bool path_state_begin(path_state *state);
static bool path_state_traverse(path_state *state);
static bool path_heap_verify(path_state *state, short node_index, short heap_location);
static void path_heap_bubble_up(path_state *state, short heap_location);
static short path_heap_pop_cheapest_node(path_state *state);
static void path_heap_bubble_down(path_state *state, short heap_location);
static void path_heap_insert(path_state *state, short node_index, short quantized_cost_estimate);
static short build_path_links_for_sector(pathfinding_data const *pf_data, long sector_index, path_link *path_links);

/* ---------- code */

void paths_initialize(void)
{
}

void paths_dispose(void)
{
}

void paths_initialize_for_new_map(void)
{
}

void paths_dispose_from_old_map(void)
{
}

void path_input_new(
	path_input *input,
	real pathfinding_radius,
	bool ignore_broken_surfaces,
	long source_object_index)
{
	csmemset(input, 0, sizeof(*input));
	input->pathfinding_radius = pathfinding_radius;
	input->ignore_broken_surfaces = ignore_broken_surfaces;
	input->ignore_source_object_index = source_object_index;
	input->ignore_target_object_index = NONE;
}

void path_input_set_target_object(
	path_input *input,
	long target_object_index)
{
	input->ignore_target_object_index = target_object_index;
}

void path_input_set_start(
	path_input *input,
	real_point3d const *start_point,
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
	real weight)
{
	input->attractor_valid = true;
	input->attractor_point = *attractor_point;
	input->attractor_radius = radius;
	input->attractor_object_index = object_index;
	input->attractor_weight = weight;
}

void path_input_set_search_bounds(
	path_input *input,
	real maximum_distance)
{
	input->search_bounded = true;
	input->search_maximum_distance = maximum_distance;
}

bool path_3d_available(
	structure_bsp *structure_bsp,
	real_point3d const *start_point,
	real avoidance_distance,
	real_point3d const *end_point,
	bool *finishing_path_reference,
	real_point3d *path_endpoint)
{
	collision_bsp_test_vector_result result;
	real_vector3d path_vector;
	bool can_reach = false;
	bool finishing_path = false;
	real_point3d endpoint = *end_point;
	bool blocked = false;

	vector_from_points3d(start_point, end_point, &path_vector);

	if (collision_bsp_test_vector(
		FLAG(_collision_bsp_test_front_facing_surfaces_bit),
		TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, collision_bsp),
		0,
		NULL,
		start_point,
		&path_vector,
		REAL_MAX,
		&result))
	{
		if (result.t >= 1.0f || magnitude_squared3d(&path_vector) * ((1.0f - result.t) * (1.0f - result.t)) < 0.1f)
		{
		}
		else
		{
			blocked = true;
		}
	}

	if (!blocked)
	{
		can_reach = true;
		finishing_path = true;
	}

	if (finishing_path_reference)
	{
		*finishing_path_reference = finishing_path;
	}

	if (path_endpoint)
	{
		*path_endpoint = endpoint;
	}

	return can_reach;
}

bool path_3d_build_path(
	structure_bsp *structure_bsp,
	real_point3d const *start_point,
	real avoidance_distance,
	real_point3d const *end_point,
	path_result *path)
{
	bool finishing_path;
	real_point3d path_endpoint;

	csmemset(path, 0, sizeof(*path));

	if (path_3d_available(structure_bsp, start_point, avoidance_distance, end_point, &finishing_path, &path_endpoint))
	{
		path->step_count = 1;
		path->steps[0].point = path_endpoint;
		path->steps[0].sector_index = NONE;
		path->step_index = 0;
		path->steps_finish_path = finishing_path;
		path->endpoint.point = *end_point;
		path->endpoint.sector_index = NONE;
		path->endpoint.target_radius = 0.0f;
		path->valid = true;
	}

	return path->valid;
}

bool path_state_approach_point(
	path_state *state,
	real_point3d const *end_point,
	long end_sector_index,
	bool *straight_line_reference,
	real_point3d *approach_point_reference)
{
	static profile_section profile_section_ai_path_approach_point_from_origin = { "ai_path_approach_point_from_origin", NONE, true };

	short node_index = path_node_from_hash_table(state, end_sector_index);
	bool success = false;

	profile_enter(profile_section_ai_path_approach_point_from_origin);
	if (node_index != NONE)
	{
		path_node *node = path_get_node(state, node_index);
		while (node->parent_node_index != NONE)
		{
			path_node *parent_node = path_get_node(state, node->parent_node_index);
			path_collision_result collision_result;

			if (pathfinding_test_line_segment2d(
				state->pf_data,
				end_point,
				end_sector_index,
				&parent_node->entry_point,
				parent_node->sector_index,
				&collision_result))
			{
				break;
			}

			node_index = node->parent_node_index;
			node = path_get_node(state, node_index);
		}

		match_assert(THIS_FILE, 326, approach_point_reference);
		match_assert(THIS_FILE, 327, straight_line_reference);
		if (node->parent_node_index == NONE)
		{
			*straight_line_reference = true;
			*approach_point_reference = state->input.start_point;
		}
		else
		{
			*straight_line_reference = false;
			*approach_point_reference = node->entry_point;
		}
		success = true;
	}
	profile_exit(profile_section_ai_path_approach_point_from_origin);
	return success;
}

bool path_state_estimated_distance(
	path_state *state,
	real_point3d const *end_point,
	long end_sector_index,
	real *distance_reference,
	real *closest_approach_to_attractor_reference,
	real_vector3d *estimated_direction_reference)
{
	static profile_section profile_section_ai_path_distance_from_origin = { "ai_path_distance_from_origin", NONE, true };

	short end_node_index = path_node_from_hash_table(state, end_sector_index);
	bool can_reach_point;

	match_assert(THIS_FILE, 359, distance_reference);
	profile_enter(profile_section_ai_path_distance_from_origin);
	if (end_node_index != NONE)
	{
		path_node *end_node = path_get_node(state, end_node_index);
		real distance = end_node->path_distance_from_origin + distance3d(&end_node->entry_point, end_point);
		real closest_approach_to_attractor;

		if (state->input.attractor_valid)
		{
			real_point3d closest_point;

			closest_point_to_attractor(&end_node->entry_point, end_point, &state->input.attractor_point, &closest_point);
			closest_approach_to_attractor = distance3d(&state->input.attractor_point, &closest_point);
			closest_approach_to_attractor = MIN(closest_approach_to_attractor, end_node->closest_approach_to_attractor);
		}
		else
		{
			closest_approach_to_attractor = 0.0f;
		}

		if (closest_approach_to_attractor_reference != NULL)
		{
			*closest_approach_to_attractor_reference = closest_approach_to_attractor;
		}
		*distance_reference = distance;
		can_reach_point = true;

		if (estimated_direction_reference != NULL)
		{
			short node_index = end_node_index;
			short previous_node_index = NONE;
			real reverse_distance = 0.0f;
			path_node *node;

			while (node_index != NONE)
			{
				node = path_get_node(state, node_index);
				node->child_node_index = previous_node_index;
				previous_node_index = node_index;
				node_index = node->parent_node_index;
			}

			node_index = previous_node_index;
			while (node_index != NONE && reverse_distance < 0.8f)
			{
				node = path_get_node(state, node_index);
				reverse_distance += node->linear_distance_to_entry_point;
				node_index = node->child_node_index;
			}

			real_point3d const *direction_indicator = (node_index == NONE) ? end_point : &node->entry_point;
			vector_from_points3d(&state->input.start_point, direction_indicator, estimated_direction_reference);
			normalize3d(estimated_direction_reference);
		}
	}
	else
	{
		if (closest_approach_to_attractor_reference != NULL)
		{
			*closest_approach_to_attractor_reference = REAL_MAX;
		}
		if (estimated_direction_reference != NULL)
		{
			*estimated_direction_reference = *global_zero_vector3d;
		}
		*distance_reference = REAL_MAX;
		can_reach_point = false;
	}
	profile_exit(profile_section_ai_path_distance_from_origin);
	return can_reach_point;
}

bool path_state_build_path(
	long actor_index,
	path_state *state,
	path_result *path)
{
	static profile_section profile_section_ai_general_path_build_path = { "ai_general_path_build_path", NONE, true };

	profile_enter(profile_section_ai_general_path_build_path);

	actor_datum *actor = NULL;

	if (actor_index != NONE)
	{
		actor = actor_get(actor_index);
	}

	if (state->debug)
	{
		state->debug->path_build_result = _path_build_result_none;
	}

	path->valid = false;

	if (state->destination_valid)
	{
		path_node const *node;
		short node_index = path_node_from_hash_table(state, state->destination.sector_index);

		if (node_index != NONE)
		{
			node = path_get_node(state, node_index);
			path->endpoint = state->destination;
			path->endpoint.target_radius = 0.0f;
		}
		else if (state->closest_distance < state->destination.target_radius)
		{
			node_index = state->closest_node_index;
			node = path_get_node(state, node_index);
			path->endpoint.point = state->closest_point;
			path->endpoint.sector_index = node->sector_index;
			path->endpoint.target_radius = state->closest_distance;
		}

		if (node_index != NONE)
		{
			path_step raw_steps[MAXIMUM_RAW_PATH_STEPS];
			path_step smoothed_steps[MAXIMUM_SMOOTHED_PATH_STEPS];
			short raw_step_count = 0;
			path_step avoided_steps[MAXIMUM_SMOOTHED_PATH_STEPS];
			short smoothed_step_count = 0;
			short avoided_step_count = 0;
			bool steps_finish_path = true;
			bool success = true;

			{
				short child_node_index = NONE;
				path_node const *child_node = NULL;

				raw_step_count = MIN(node->depth + 1, MAXIMUM_RAW_PATH_STEPS);

				while (node_index != NONE)
				{
					node = path_get_node(state, node_index);

					if (node->depth >= MAXIMUM_RAW_PATH_STEPS)
					{
						steps_finish_path = false;
					}
					else
					{
						match_assert(THIS_FILE, 519, (node->depth >= 0) && (node->depth < raw_step_count));

						raw_steps[node->depth].sector_index = node->sector_index;
						raw_steps[node->depth].sector_link_index = node->sector_link_index;

						if (child_node_index == NONE)
						{
							raw_steps[node->depth].point = path->endpoint.point;
						}
						else
						{
							match_assert(THIS_FILE, 531, node->depth == child_node->depth - 1);

							raw_steps[node->depth].point = child_node->entry_point;
						}
					}

					child_node_index = node_index;
					child_node = node;
					node_index = node->parent_node_index;
				}

				match_assert(THIS_FILE, 542, child_node_index != NONE);
				match_assert(THIS_FILE, 543, child_node->depth == 0);
			}

			if (!game_is_networked() && ai_debug.path_disable_smoothing)
			{
				smoothed_step_count = MIN(raw_step_count, MAXIMUM_SMOOTHED_PATH_STEPS);
				csmemcpy(smoothed_steps, raw_steps, sizeof(*smoothed_steps) * smoothed_step_count);
			}
			else
			{
				path_smooth(state, raw_step_count, raw_steps, &smoothed_step_count, smoothed_steps, &steps_finish_path);
			}

			if ((!game_is_networked() && ai_debug.path_disable_obstacle_avoidance) || (actor != NULL && actor->orders.move.ignore_obstacles))
			{
				avoided_step_count = MIN(smoothed_step_count, MAXIMUM_SMOOTHED_PATH_STEPS);
				csmemcpy(avoided_steps, smoothed_steps, sizeof(*avoided_steps) * avoided_step_count);
			}
			else
			{
				success = path_avoid_obstacles(actor_index, state, smoothed_step_count, smoothed_steps, &avoided_step_count, avoided_steps, &steps_finish_path);

				if (state->debug && !success)
				{
					state->debug->path_build_result = _path_build_result_obstacle_avoidance_failed;
				}
			}

			if (success)
			{
				path->valid = true;
				path->steps_finish_path = steps_finish_path;
				path->step_index = 0;
				path->step_count = (char)avoided_step_count;
				match_assert(THIS_FILE, 595, (avoided_step_count >= 0) && (avoided_step_count <= MAXIMUM_SMOOTHED_PATH_STEPS));
				csmemcpy(path->steps, avoided_steps, sizeof(*path->steps) * avoided_step_count);
				path->start_point = state->input.start_point;

				if (path->steps_finish_path)
				{
					path->endpoint.point = path->steps[path->step_count - 1].point;
					path->endpoint.sector_index = path->steps[path->step_count - 1].sector_index;
					path->endpoint.target_radius = distance3d(&path->endpoint.point, &state->destination.point);
				}

				if (state->debug)
				{
					state->debug->path_build_result = _path_build_result_success;
				}
			}

			if (state->debug)
			{
				state->debug->raw_step_count = raw_step_count;
				csmemcpy(state->debug->raw_steps, raw_steps, sizeof(*raw_steps) * raw_step_count);
				state->debug->smoothed_step_count = smoothed_step_count;
				csmemcpy(state->debug->smoothed_steps, smoothed_steps, sizeof(*smoothed_steps) * smoothed_step_count);
				state->debug->avoided_step_count = avoided_step_count;
				csmemcpy(state->debug->avoided_steps, avoided_steps, sizeof(*avoided_steps) * avoided_step_count);
			}
		}
		else if (state->debug)
		{
			state->debug->path_build_result = state->closest_node_index == NONE ? _path_build_result_cached_node_missing : _path_build_result_not_close_enough_to_destination;
		}
	}
	else if (state->debug)
	{
		state->debug->path_build_result = _path_build_result_no_destination;
	}

	if (state->debug)
	{
		state->debug->result = *path;

		if (state->debug->path_build_result != _path_build_result_success)
		{
			state->debug->failure = true;
		}

		match_assert(THIS_FILE, 666, state->debug->path_build_result != _path_build_result_none);
	}

	profile_exit(profile_section_ai_general_path_build_path);

	return path->valid;
}

void path_state_new(
	path_input const *input,
	path_state *state,
	path_debug_storage *debug)
{
	scenario *scenario;

	csmemset(state, 0, sizeof(*state));

	scenario = global_scenario_get();
	if (global_structure_bsp_index < scenario->ai_pathfinding_data.count)
	{
		state->pf_data = TAG_BLOCK_GET_ELEMENT(&scenario->ai_pathfinding_data, global_structure_bsp_index, pathfinding_data);
	}
	else
	{
		state->pf_data = NULL;
	}

	state->input = *input;
	state->debug = debug;
}

void path_state_destination(
	path_state *state,
	real_point3d const *destination_point,
	long destination_sector_index,
	real destination_accept_radius)
{
	state->destination_valid = true;
	state->destination.point = *destination_point;
	state->destination.sector_index = destination_sector_index;
	state->destination.target_radius = destination_accept_radius;
}

bool path_state_find(
	path_state *state)
{
	static profile_section profile_section_ai_general_path_find = { "ai_general_path_find", NONE, true };

	bool found = false;

	profile_enter(profile_section_ai_general_path_find);
	if (state->destination_valid)
	{
		ai_profile.meters[_ai_meter_path_find].current_count = ai_profile.meters[_ai_meter_path_find].current_count + 1;
	}
	else
	{
		ai_profile.meters[_ai_meter_path_flood].current_count = ai_profile.meters[_ai_meter_path_flood].current_count + 1;
	}

	path_state_reset(state);
#ifdef DEBUG
	if (state->debug != NULL)
	{
		state->debug->path_traverse_result = _path_traverse_result_none;
	}
#endif

	if (path_state_begin(state))
	{
		found = path_state_traverse(state);
	}
#ifdef DEBUG
	else if (state->debug != NULL)
	{
		state->debug->path_traverse_result = _path_traverse_result_initial_not_pathfindable;
	}
#endif

#ifdef DEBUG
	if (state->debug != NULL)
	{
		state->debug->path_state = *state;
		state->debug->structure_bsp_index = global_structure_bsp_index_get();
		match_assert(THIS_FILE, 893, state->debug->path_traverse_result != _path_traverse_result_none);
		if (state->debug->path_traverse_result != _path_traverse_result_success)
		{
			state->debug->failure = true;
		}
	}
#endif

	profile_exit(profile_section_ai_general_path_find);
	return found;
}

static void path_state_reset(
	path_state *state)
{
	state->node_count = 0;
	state->heap_count = 1;
	csmemset(state->hash_table, NONE, sizeof(state->hash_table));
	state->closest_node_index = NONE;
	state->closest_distance = REAL_MAX;
	state->closest_cost_estimate = REAL_MAX;
#ifdef _XBOX
	csmemset(state->heap, NONE, sizeof(state->heap));
#endif
}

static bool path_state_begin(
	path_state *state)
{
	bool success = false;

	if (state->pf_data == NULL)
	{
		return false;
	}

	if (state->input.start_sector_index != NONE && state->input.start_point.z > -1000.0f)
	{
		real total_cost_estimate;
		long quantized_cost_estimate;
		pathfinding_data const *pf_data = state->pf_data;
		short initial_node_index;
		path_node *initial_node;

		match_assert(THIS_FILE, 762, (state->input.start_sector_index >= 0) && (state->input.start_sector_index < pf_data->sectors.count));

		if (state->destination_valid)
		{
			total_cost_estimate = distance3d(&state->input.start_point, &state->destination.point);
			quantized_cost_estimate = (long)(total_cost_estimate / PATH_COST_ESTIMATE_GRANULARITY);

			if (quantized_cost_estimate >= SHORT_MAX)
			{
				error(
					_error_silent,
					"pathfinding: attempted to build path from (%.1f %.1f %.1f) to (%.1f %.1f %.1f) ... distance %.1f > maximum allowed %.1f",
					state->input.start_point.x,
					state->input.start_point.y,
					state->input.start_point.z,
					state->destination.point.x,
					state->destination.point.y,
					state->destination.point.z,
					total_cost_estimate,
					SHORT_MAX * PATH_COST_ESTIMATE_GRANULARITY);
			}
		}
		else
		{
			total_cost_estimate = 0.0f;
			quantized_cost_estimate = 0;
		}

		if (quantized_cost_estimate < SHORT_MAX)
		{
			match_assert(THIS_FILE, 789, state->node_count == 0);

			initial_node_index = state->node_count++;
			initial_node = &state->node_list[initial_node_index];
			initial_node->parent_node_index = NONE;
			initial_node->parent_node_sector_index = NONE;
			initial_node->sector_index = state->input.start_sector_index;
			initial_node->entry_point = state->input.start_point;
			initial_node->linear_distance_to_entry_point = 0.0f;
			initial_node->path_distance_from_origin = 0.0f;
			initial_node->closest_approach_to_attractor = REAL_MAX;
			initial_node->cumulative_cost = 0.0f;
			initial_node->total_cost_estimate = total_cost_estimate;
			initial_node->quantized_cost_estimate = (short)quantized_cost_estimate;
			initial_node->depth = 0;
			initial_node->sector_link_index = NONE;
			initial_node->debug_render_traverse_index = NONE;

			if (state->destination_valid)
			{
				state->closest_node_index = initial_node_index;
				state->closest_distance = total_cost_estimate;
				state->closest_point = state->input.start_point;
				state->closest_cost_estimate = total_cost_estimate;
			}

			state->hash_table[(initial_node->sector_index & PATH_HASH_KEY_MASK) * PATH_HASH_TABLE_SIZE_PER_KEY] = initial_node_index;
			path_heap_insert(state, initial_node_index, (short)quantized_cost_estimate);
			success = true;
		}
	}

	return success;
}

static bool path_state_traverse(
	path_state *state)
{
	real character_radius = MAX(0.2f, state->input.pathfinding_radius);
	bool success = true;
	bool warned = false;

	while (true)
	{
		path_node *cheapest_node;
		short cheapest_node_index = path_heap_pop_cheapest_node(state);

		if (cheapest_node_index == NONE)
		{
			if (state->debug && state->debug->path_traverse_result == _path_traverse_result_none)
			{
				state->debug->path_traverse_result = _path_traverse_result_exhausted_search;
			}

			break;
		}

		cheapest_node = path_get_node(state, cheapest_node_index);

		{
			pathfinding_data const *pf_data = state->pf_data;

			match_assert(THIS_FILE, 941, (cheapest_node->sector_index >= 0) && (cheapest_node->sector_index < pf_data->sectors.count));
		}

		if (state->destination_valid)
		{
			if (cheapest_node->sector_index == state->destination.sector_index)
			{
				state->closest_node_index = cheapest_node_index;
				state->closest_distance = 0.0f;
				state->closest_point = state->destination.point;

				break;
			}

			if (cheapest_node->total_cost_estimate > 10.0f * MAX(5.0f, state->closest_distance) + state->closest_cost_estimate)
			{
				if (state->debug && state->debug->path_traverse_result == _path_traverse_result_none)
				{
					state->debug->path_traverse_result = _path_traverse_result_never_close_enough;
				}

				break;
			}
		}

		{
			path_link links[k_maximum_path_links_per_sector];
			short link_count = build_path_links_for_sector(state->pf_data, cheapest_node->sector_index, links);
			short link_index;

			for (link_index = 0; link_index < link_count; link_index++)
			{
				path_link const *link = &links[link_index];
				bool valid = true;

				if (link->adjacent_sector_index == cheapest_node->parent_node_sector_index)
				{
					valid = false;
				}

				if (!TEST_FLAG(link->adjacent_pathfinding_sector_flags, _sector_walkable))
				{
					valid = false;
				}

				if (!state->input.ignore_broken_surfaces &&
					TEST_FLAG(link->adjacent_pathfinding_sector_flags, _sector_breakable))
				{
					valid = false;
				}

				if (valid)
				{
					real_point3d link_target_point;
					real linear_distance_to_entry_point;
					real path_distance_from_origin;
					real closest_approach_to_attractor;
					real cost;
					real cumulative_cost;
					real total_cost_estimate;
					real heuristic;
					long quantized_cost_estimate;
					short new_node_index = NONE;

					point_from_line3d(&link->base_point, &link->link_vector, 0.5f, &link_target_point);

					if (state->destination_valid)
					{
						real link_length_sq = magnitude_squared3d(&link->link_vector);

						if (link_length_sq > 16.0f && link_length_sq > SQR(2.0f * character_radius))
						{
							real_vector3d link_to_destination;
							real link_length = square_root(link_length_sq);
							real link_t;

							vector_from_points3d(&link->base_point, &state->destination.point, &link_to_destination);
							link_t = dot_product3d(&link_to_destination, &link->link_vector) / magnitude_squared3d(&link->link_vector);

							link_t = PIN(link_t, character_radius / link_length, 1.0f - character_radius / link_length);
							point_from_line3d(&link->base_point, &link->link_vector, link_t, &link_target_point);
						}
					}

					linear_distance_to_entry_point = distance3d(&cheapest_node->entry_point, &link_target_point);
					path_distance_from_origin = cheapest_node->path_distance_from_origin + linear_distance_to_entry_point;

					if (state->input.attractor_valid)
					{
						cost = linear_distance_to_entry_point * (1.0f + path_attractor_weight(state, &cheapest_node->entry_point, &link_target_point, &closest_approach_to_attractor));
						closest_approach_to_attractor = MIN(cheapest_node->closest_approach_to_attractor, closest_approach_to_attractor);
					}
					else
					{
						closest_approach_to_attractor = 0.0f;
						cost = linear_distance_to_entry_point;
					}

					cumulative_cost = cheapest_node->cumulative_cost + cost;
					total_cost_estimate = cumulative_cost;

					if (state->destination_valid)
					{
						heuristic = distance3d(&link_target_point, &state->destination.point);
						total_cost_estimate += heuristic;
					}

					match_assert(THIS_FILE, 1081, total_cost_estimate - cheapest_node->total_cost_estimate >= -PATH_COST_ESTIMATE_GRANULARITY);

					quantized_cost_estimate = (long)(total_cost_estimate / PATH_COST_ESTIMATE_GRANULARITY);

					if (quantized_cost_estimate >= SHORT_MAX)
					{
						if (!warned)
						{
							error(
								_error_log,
								"path_state_traverse: cost %.1f exceeded maximum allowed %.1f, discarding node",
								total_cost_estimate,
								SHORT_MAX * PATH_COST_ESTIMATE_GRANULARITY);
							warned = true;
						}
					}
					else if (state->input.search_bounded && path_distance_from_origin > state->input.search_maximum_distance)
					{
					}
					else
					{
						for (short hash_index = (short)((link->adjacent_sector_index & PATH_HASH_KEY_MASK) * PATH_HASH_TABLE_SIZE_PER_KEY); true; hash_index = (hash_index + 1) & PATH_HASH_TABLE_MASK)
						{
							path_node *node;
							short node_index = state->hash_table[hash_index];

							if (node_index != NONE)
							{
								node = path_get_node(state, node_index);

								if (node->sector_index == link->adjacent_sector_index)
								{
									if (quantized_cost_estimate < node->quantized_cost_estimate)
									{
										short heap_location = node->heap_location;

										if (heap_location == NONE)
										{
											error(_error_silent, "path_state_traverse: found a 'better' path to a closed node");
										}
										else
										{
											new_node_index = node_index;

											match_assert(THIS_FILE, 1135, (heap_location >= 1) && (heap_location < state->heap_count));
											match_assert(THIS_FILE, 1136, state->heap[heap_location].node_index == node_index);
											match_assert(THIS_FILE, 1137, state->heap[heap_location].quantized_cost_estimate == node->quantized_cost_estimate);
										}
									}

									break;
								}
							}
							else
							{
								if (state->node_count < PATH_NODE_LIST_SIZE)
								{
									new_node_index = state->node_count++;
									state->hash_table[hash_index] = new_node_index;
									state->node_list[new_node_index].heap_location = NONE;
								}
								else if (state->debug && state->debug->path_traverse_result == _path_traverse_result_none)
								{
									state->debug->path_traverse_result = _path_traverse_result_overflowed_nodes;
								}

								break;
							}
						}
					}

					if (new_node_index != NONE)
					{
						path_node *new_node = path_get_node(state, new_node_index);
						path_node previous_node_values = *new_node;

						new_node->parent_node_index = cheapest_node_index;
						new_node->parent_node_sector_index = cheapest_node->sector_index;
						new_node->sector_index = link->adjacent_sector_index;
						new_node->entry_point = link_target_point;
						new_node->linear_distance_to_entry_point = linear_distance_to_entry_point;
						new_node->closest_approach_to_attractor = closest_approach_to_attractor;
						new_node->path_distance_from_origin = path_distance_from_origin;
						new_node->cumulative_cost = cumulative_cost;
						new_node->total_cost_estimate = total_cost_estimate;
						new_node->quantized_cost_estimate = (short)quantized_cost_estimate;
						new_node->depth = cheapest_node->depth + 1;
						new_node->sector_link_index = link->sector_link_index;
						new_node->debug_render_traverse_index = NONE;
#ifdef DEBUG
						new_node->closest_distance = REAL_MAX;
#endif

						{
							pathfinding_data const *pf_data = state->pf_data;

							match_assert(THIS_FILE, 1205, (new_node->sector_index >= 0) && (new_node->sector_index < pf_data->sectors.count));
						}

						if (new_node->heap_location == NONE)
						{
							path_heap_insert(state, new_node_index, (short)quantized_cost_estimate);
						}
						else
						{
							match_assert(THIS_FILE, 1216, (new_node->heap_location >= 1) && (new_node->heap_location < state->heap_count));
							match_assert(THIS_FILE, 1217, quantized_cost_estimate <= state->heap[new_node->heap_location].quantized_cost_estimate);

							state->heap[new_node->heap_location].quantized_cost_estimate = (short)quantized_cost_estimate;
							path_heap_bubble_up(state, new_node->heap_location);
						}

						match_assert(THIS_FILE, 1224, path_heap_verify(state, NONE, NONE));

						if (state->destination_valid)
						{
							real closest_distance = heuristic;
							real_point3d closest_point = new_node->entry_point;

#ifdef DEBUG
							new_node->closest_distance = closest_distance;
							new_node->closest_point = closest_point;
#endif

							if (closest_distance < state->closest_distance)
							{
								state->closest_node_index = new_node_index;
								state->closest_distance = closest_distance;
								state->closest_point = closest_point;
								state->closest_cost_estimate = total_cost_estimate;
							}
						}
					}
				}
			}
		}
	}

	if (state->destination_valid)
	{
		success = state->closest_distance <= state->destination.target_radius;
	}

	if (state->debug && success)
	{
		state->debug->path_traverse_result = _path_traverse_result_success;
	}

	return success;
}

static bool path_heap_verify(
	path_state *state,
	short node_index,
	short heap_location)
{
	bool valid = true;

	return valid;
}

static void path_heap_bubble_up(
	path_state *state,
	short heap_location)
{
	match_assert(THIS_FILE, 1343, (heap_location >= 1) && (heap_location <= PATH_NODE_LIST_SIZE));
	short node_index = state->heap[heap_location].node_index;
	short node_cost = state->heap[heap_location].quantized_cost_estimate;
	match_assert(THIS_FILE, 1348, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
	match_assert(THIS_FILE, 1349, state->node_list[node_index].quantized_cost_estimate == node_cost);

	while (heap_location > 1)
	{
		match_assert(THIS_FILE, 1357, path_heap_verify(state, node_index, heap_location));
		short parent_location = heap_location >> 1;
		short parent_node_index = state->heap[parent_location].node_index;
		short parent_cost_estimate = state->heap[parent_location].quantized_cost_estimate;
		match_assert(THIS_FILE, 1364, (parent_node_index >= 0) && (parent_node_index < PATH_NODE_LIST_SIZE));
		match_assert(THIS_FILE, 1365, state->node_list[parent_node_index].heap_location == parent_location);
		match_assert(THIS_FILE, 1366, state->node_list[parent_node_index].quantized_cost_estimate == parent_cost_estimate);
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
	match_assert(THIS_FILE, 1388, path_heap_verify(state, NONE, NONE));
}

static short path_heap_pop_cheapest_node(
	path_state *state)
{
	short node_index = NONE;

	match_assert(THIS_FILE, 1477, path_heap_verify(state, NONE, NONE));
	match_assert(THIS_FILE, 1479, state->heap_count >= 1);
	if (state->heap_count > 1)
	{
		node_index = state->heap[1].node_index;
		match_assert(THIS_FILE, 1484, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
		match_assert(THIS_FILE, 1486, state->node_list[node_index].heap_location == 1);
		match_assert(THIS_FILE, 1487, state->node_list[node_index].quantized_cost_estimate == state->heap[1].quantized_cost_estimate);
		state->node_list[node_index].heap_location = NONE;
		state->heap_count = state->heap_count - 1;
		if (state->heap_count > 1)
		{
			state->heap[1] = state->heap[state->heap_count];
			path_heap_bubble_down(state, 1);
		}
	}
	match_assert(THIS_FILE, 1500, path_heap_verify(state, NONE, NONE));
	return node_index;
}

static void path_heap_bubble_down(
	path_state *state,
	short heap_location)
{
	match_assert(THIS_FILE, 1401, (heap_location >= 1) && (heap_location <= PATH_NODE_LIST_SIZE));
	short node_index = state->heap[heap_location].node_index;
	short node_cost = state->heap[heap_location].quantized_cost_estimate;
	match_assert(THIS_FILE, 1406, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
	match_assert(THIS_FILE, 1407, state->node_list[node_index].quantized_cost_estimate == node_cost);

	while (true)
	{
		short child;
		short best_heap_location = heap_location;
		short best_node_index = node_index;
		short best_cost = node_cost;

		match_assert(THIS_FILE, 1416, path_heap_verify(state, node_index, heap_location));
		for (child = 0; child < 2; child++)
		{
			short child_heap_location = (short)(heap_location * 2 + child);
			if (child_heap_location < state->heap_count)
			{
				short child_node_index = state->heap[child_heap_location].node_index;
				short child_cost = state->heap[child_heap_location].quantized_cost_estimate;
				match_assert(THIS_FILE, 1427, (child_node_index >= 0) && (child_node_index < PATH_NODE_LIST_SIZE));
				match_assert(THIS_FILE, 1428, state->node_list[child_node_index].heap_location == child_heap_location);
				match_assert(THIS_FILE, 1429, state->node_list[child_node_index].quantized_cost_estimate == child_cost);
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
	match_assert(THIS_FILE, 1466, path_heap_verify(state, NONE, NONE));
}

static void path_heap_insert(
	path_state *state,
	short node_index,
	short quantized_cost_estimate)
{
	match_assert(THIS_FILE, 1511, path_heap_verify(state, node_index, NONE));

	match_assert(THIS_FILE, 1513, state->heap_count >= 1);

	if (state->heap_count < PATH_NODE_LIST_SIZE)
	{
		short heap_location = state->heap_count++;

		state->heap[heap_location].node_index = node_index;
		state->heap[heap_location].quantized_cost_estimate = quantized_cost_estimate;
		path_heap_bubble_up(state, heap_location);
	}
	else
	{
		error(_error_silent, "path_heap_insert: overflowed static size heap");
	}

	match_assert(THIS_FILE, 1529, path_heap_verify(state, NONE, NONE));
}

static short build_path_links_for_sector(
	pathfinding_data const *pf_data,
	long sector_index,
	path_link *path_links)
{
	sector const *environment_sectors = (sector const *)pf_data->sectors.address;
	short link_count = 0;
	short hint_index;
	sector *sector;

	match_assert(THIS_FILE, 1580, (sector_index >= 0) && (sector_index < pf_data->sectors.count));

	sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, struct sector);

	{
		long link_index = sector->first_link_index;

		do
		{
			sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
			bool link_reversed = sector_index == link->sectors[1];

			{
				path_link *plink = &path_links[link_count++];
				sector_vertex *p0;
				sector_vertex *p1;

				plink->adjacent_sector_index = link->sectors[!link_reversed];
				plink->sector_link_index = link_index;

				if (plink->adjacent_sector_index != NONE)
				{
					match_assert(THIS_FILE, 1603, (plink->adjacent_sector_index >= 0) && (plink->adjacent_sector_index < pf_data->sectors.count));
				}

				plink->adjacent_pathfinding_sector_flags = environment_sectors[plink->adjacent_sector_index].flags;
				p0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex);
				p1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex);
				plink->base_point = p0->point;
				vector_from_points3d(&p0->point, &p1->point, &plink->link_vector);
			}

			if (link_count == k_maximum_path_links_per_sector)
			{
				break;
			}

			link_index = link->links[link_reversed];
		}
		while (link_index != sector->first_link_index);
	}

	hint_index = sector->hint_index;

	if (pf_data->hints.count > 0)
	{
		while (hint_index != NONE && link_count < k_maximum_path_links_per_sector)
		{
			pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);

			switch (hint->type)
			{
			case _hint_type_intersection:
				{
					long link_index = hint->intersection.link_index;
					sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
					path_link *plink = &path_links[link_count++];
					bool rev = sector_index == link->sectors[1];
					sector_vertex *p0;
					sector_vertex *p1;

					plink->adjacent_sector_index = link->sectors[!rev];
					plink->sector_link_index = link_index;
					plink->adjacent_pathfinding_sector_flags = environment_sectors[plink->adjacent_sector_index].flags;
					p0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex);
					p1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex);
					plink->base_point = p0->point;
					vector_from_points3d(&p0->point, &p1->point, &plink->link_vector);
				}
				break;
			}

			hint_index = hint->next_hint;
		}
	}

	return link_count;
}

#ifdef DEBUG
path_node *path_get_node(
	path_state *state,
	short node_index)
{
	match_assert(THIS_FILE, 1675, node_index != NONE);
	match_assert(THIS_FILE, 1676, (node_index >= 0) && (node_index < state->node_count));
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
	real_point3d const *p0,
	real_point3d const *p1,
	real *distance_reference)
{
	real_point3d closest_point;
	real distance_squared;
	real attractor_weight = 0.0f;
	real distance = REAL_MAX;

	closest_point_to_attractor(p0, p1, &state->input.attractor_point, &closest_point);
	distance_squared = distance_squared3d(&state->input.attractor_point, &closest_point);

	if (distance_squared < SQR(state->input.attractor_radius))
	{
		distance = square_root(distance_squared);
		attractor_weight = (1.0f - distance / state->input.attractor_radius) * state->input.attractor_weight;
	}

	match_assert(THIS_FILE, 1762, distance_reference);

	*distance_reference = distance;

	return attractor_weight;
}
