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

#define THIS_FILE "..\\ai\\path.cpp"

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

static short build_raw_path(long actor_index, path_state *state, path_result *path, short node_index, short max_raw_path_steps, path_step *raw_steps, bool *steps_finish_path_ref, short *threshold_count_ref, path_step_source *thresholds_crossed, short max_threshold_count);
static bool step_source_threshold(pathfinding_data const *pf_data, path_step_source *source);
static void path_state_reset(path_state *state);
static bool path_state_begin(path_state *state);
static bool path_state_traverse(path_state *state);
static bool path_thresholds_equal(path_step_source const *source1, path_step_source const *source2);
static bool path_heap_verify(path_state *state, short ignore_node_index, short ignore_heap_location);
static void path_heap_bubble_up(path_state *state, short heap_location);
static short path_heap_pop_cheapest_node(path_state *state);
static void path_heap_bubble_down(path_state *state, short heap_location);
static void path_heap_insert(path_state *state, short node_index, short quantized_cost_estimate);
static short build_path_links_for_sector(pathfinding_data const *pf_data, path_node const *node, path_link *path_links, path_state *state);

/* ---------- globals */

static profile_section ai_path_approach_point_from_origin_section = { "ai_path_approach_point_from_origin", NONE, true };
static profile_section ai_path_distance_from_origin_section = { "ai_path_distance_from_origin", NONE, true };
static profile_section ai_path_build_raw_path_unkink_section = { "ai_path_build_raw_path_unkink", NONE, true };
static profile_section ai_path_build_raw_path_section = { "ai_path_build_raw_path", NONE, true };
static profile_section ai_general_path_build_path_section = { "ai_general_path_build_path", NONE, true };
static profile_section ai_general_path_find_section = { "ai_general_path_find", NONE, true };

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
	long source_object_index,
	real hint_link_penalty)
{
	csmemset(input, 0, sizeof(*input));
	input->pathfinding_radius = pathfinding_radius;
	input->ignore_broken_surfaces = ignore_broken_surfaces;
	input->ignore_source_object_index = source_object_index;
	input->ignore_target_object_index = NONE;
	input->hint_link_penalty = hint_link_penalty;
}

void path_input_set_target_object(
	path_input *input,
	long target_object_index)
{
	input->ignore_target_object_index = target_object_index;
}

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

bool path_error_info_contains_link(
	path_error_info const *error_info,
	long link_index)
{
	bool result = false;
	for (short threshold_index = 0; threshold_index < error_info->num_thresholds; threshold_index++)
	{
		if (error_info->failed_threshold[threshold_index].type == NONE
			&& error_info->failed_threshold[threshold_index].sector_link_index == link_index
			&& (error_info->error_stage & FLAG(threshold_index)) != 0)
		{
			result = true;
			break;
		}
	}
	return result;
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

bool path_state_approach_point(
	path_state *state,
	ai_point3d const *end_point,
	long end_sector_index,
	bool *straight_line_reference,
	ai_point3d *approach_point_reference)
{
	short node_index = path_node_from_hash_table(state, end_sector_index);
	bool success = false;

	profile_enter(ai_path_approach_point_from_origin_section);
	if (node_index != NONE)
	{
		path_node *node = path_get_node(state, node_index);
		while (node->parent_node_index != NONE)
		{
			path_node *parent_node = path_get_node(state, node->parent_node_index);
			path_collision_result collision_result;
			if (end_point->reference_frame == parent_node->entry_point.reference_frame)
			{
				if (pathfinding_test_line_segment2d(
					state->pathfinding_data,
					&end_point->point,
					end_sector_index,
					&parent_node->entry_point.point,
					parent_node->sector_index,
					NULL,
					&collision_result))
				{
					break;
				}
			}
			else
			{
				break;
			}
			node_index = node->parent_node_index;
			node = path_get_node(state, node_index);
		}

		match_assert(THIS_FILE, 298, approach_point_reference);
		match_assert(THIS_FILE, 299, straight_line_reference);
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
	profile_exit(ai_path_approach_point_from_origin_section);
	return success;
}

bool path_state_estimated_distance(
	path_state *state,
	ai_point3d const *end_point,
	long end_sector_index,
	real *distance_reference,
	real *closest_approach_to_attractor_reference,
	real_vector3d *estimated_direction_reference)
{
	short end_node_index = path_node_from_hash_table(state, end_sector_index);
	bool can_reach_point;

	match_assert(THIS_FILE, 331, distance_reference);
	profile_enter(ai_path_distance_from_origin_section);
	if (end_node_index != NONE)
	{
		path_node *end_node = path_get_node(state, end_node_index);
		real distance = end_node->path_distance_from_origin + ai_distance3d(&end_node->entry_point, end_point);
		real closest_approach_to_attractor;

		if (state->input.attractor_valid)
		{
			real_point3d world_entry_point;
			real_point3d world_end_point;
			real_point3d closest_point;

			ai_point_get_position(&end_node->entry_point, &world_entry_point);
			ai_point_get_position(end_point, &world_end_point);
			closest_point_to_attractor(&world_entry_point, &world_end_point, &state->input.attractor_point, &closest_point);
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

			ai_point3d const *direction_indicator = (node_index == NONE) ? end_point : &node->entry_point;
			ai_vector_from_points3d(&state->input.start_point, direction_indicator, estimated_direction_reference);
			normalize3d(estimated_direction_reference);
		}
	}
	else
	{
		if (closest_approach_to_attractor_reference != NULL)
		{
			*closest_approach_to_attractor_reference = k_real_max;
		}
		if (estimated_direction_reference != NULL)
		{
			*estimated_direction_reference = *global_zero_vector3d;
		}
		*distance_reference = k_real_max;
		can_reach_point = false;
	}
	profile_exit(ai_path_distance_from_origin_section);
	return can_reach_point;
}

bool path_state_build_path(
	long actor_index,
	path_state *state,
	path_result *path)
{
	profile_enter(ai_general_path_build_path_section);

	actor_datum *actor = NULL;
	if (actor_index != NONE)
	{
		actor = actor_get(actor_index);
	}
#ifdef DEBUG
	if (state->debug != NULL)
	{
		state->debug->path_build_result = _path_build_result_none;
	}
#endif
	path->valid = false;
	path->error_info = state->error_info;
	path->obstacle_on_goal = false;

	if (state->destination_valid)
	{
		short node_index = path_node_from_hash_table(state, state->destination.sector_index);
		path_node *node;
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
			short raw_step_count = 0;
			short smoothed_step_count = 0;
			short avoided_step_count = 0;
			short threshold_count = 0;
			bool steps_finish_path = true;
			path_step raw_steps[MAXIMUM_RAW_PATH_STEPS];
			path_step smoothed_steps[MAXIMUM_SMOOTHED_PATH_STEPS];
			path_step avoided_steps[MAXIMUM_SMOOTHED_PATH_STEPS];
			path_step_source thresholds_crossed[10];
			bool success = true;

			profile_enter(ai_path_build_raw_path_section);
			raw_step_count = build_raw_path(
				actor_index,
				state,
				path,
				node_index,
				MAXIMUM_RAW_PATH_STEPS,
				raw_steps,
				&steps_finish_path,
				&threshold_count,
				thresholds_crossed,
				NUMBEROF(thresholds_crossed));
			profile_exit(ai_path_build_raw_path_section);

			if (ai_behavior_modification_allowed() && AI_DEBUG_ENABLED(path_disable_smoothing))
			{
				smoothed_step_count = MIN(raw_step_count, MAXIMUM_SMOOTHED_PATH_STEPS);
				csmemcpy(smoothed_steps, raw_steps, smoothed_step_count * sizeof(path_step));
			}
			else
			{
				path_smooth(state, raw_step_count, raw_steps, &smoothed_step_count, smoothed_steps, &steps_finish_path);
			}

			if ((ai_behavior_modification_allowed() && AI_DEBUG_ENABLED(path_disable_obstacle_avoidance))
				|| (actor != NULL && actor->orders.move.ignore_obstacles))
			{
				avoided_step_count = MIN(smoothed_step_count, MAXIMUM_SMOOTHED_PATH_STEPS);
				csmemcpy(avoided_steps, smoothed_steps, avoided_step_count * sizeof(path_step));
			}
			else
			{
				long ignorable_object_index = NONE;
				short ignorable_object_type = NONE;
				bool allow_high_threshold = state->force_destructible;

				if (!allow_high_threshold && path->error_info.error_stage > 0)
				{
					allow_high_threshold = (path->error_info.error_stage / (1 << path->error_info.num_thresholds)) % 2 == 1;
				}
				success = path_avoid_obstacles(
					actor_index,
					state,
					smoothed_step_count,
					smoothed_steps,
					allow_high_threshold,
					&avoided_step_count,
					avoided_steps,
					&steps_finish_path,
					&ignorable_object_index,
					&ignorable_object_type,
					&path->obstacle_on_goal);
				if (success)
				{
					path->ignorable_object_index = ignorable_object_index;
					path->ignorable_object_type = ignorable_object_type;
					if (ignorable_object_index != NONE
						&& actor_index != NONE
						&& ignorable_object_type == _obstacle_destructible_bit)
					{
						behavior_stimulus_register(
							actor_index,
							_destroy_obstacle_behavior,
							(short)game_seconds_to_ticks_round(0.2f),
							_desire_important,
							_root_behavior,
							_self_preservation_behavior,
							_custom_entry_type_after);
					}
				}
				else
				{
					path->ignorable_object_index = NONE;
					path->ignorable_object_type = NONE;
				}
#ifdef DEBUG
				if (state->debug != NULL && !success)
				{
					state->debug->path_build_result = _path_build_result_obstacle_avoidance_failed;
				}
#endif
			}

			if (path->error_info.error_stage == 0)
			{
				if (threshold_count > 0)
				{
					path->error_info.failed_threshold[0] = thresholds_crossed[0];
				}
				if (threshold_count > 1)
				{
					path->error_info.failed_threshold[1] = thresholds_crossed[threshold_count - 1];
				}
				if (threshold_count > 2)
				{
					path->error_info.failed_threshold[2] = thresholds_crossed[threshold_count / 2];
				}
				path->error_info.num_thresholds = PIN(threshold_count, 0, MAXIMUM_PATH_ERROR_THRESHOLDS);
			}

			if (success)
			{
				path->valid = true;
				path->steps_finish_path = steps_finish_path;
				path->step_index = 0;
				path->step_count = (char)avoided_step_count;
				path->start_point = state->input.start_point;
				match_assert(THIS_FILE, 633, (avoided_step_count >= 0) && (avoided_step_count <= MAXIMUM_SMOOTHED_PATH_STEPS));
				csmemcpy(path->steps, avoided_steps, avoided_step_count * sizeof(path_step));
				if (path->steps_finish_path)
				{
					if (path->step_count > 0)
					{
						path->endpoint.point = path->steps[path->step_count - 1].point;
						path->endpoint.sector_index = path->steps[path->step_count - 1].sector_index;
					}
					else
					{
						path->endpoint.point = state->input.start_point;
						path->endpoint.sector_index = state->input.start_sector_index;
					}
					path->endpoint.target_radius = ai_distance3d(&path->endpoint.point, &state->destination.point);
				}
#ifdef DEBUG
				if (state->debug != NULL)
				{
					state->debug->path_build_result = _path_build_result_success;
				}
#endif
			}
			else
			{
				path_error_stage_advance(&path->error_info);
			}

#ifdef DEBUG
			if (state->debug != NULL)
			{
				state->debug->raw_step_count = raw_step_count;
				csmemcpy(state->debug->raw_steps, raw_steps, raw_step_count * sizeof(path_step));
				state->debug->smoothed_step_count = smoothed_step_count;
				csmemcpy(state->debug->smoothed_steps, smoothed_steps, smoothed_step_count * sizeof(path_step));
				state->debug->avoided_step_count = avoided_step_count;
				csmemcpy(state->debug->avoided_steps, avoided_steps, avoided_step_count * sizeof(path_step));
			}
#endif
		}
#ifdef DEBUG
		else if (state->debug != NULL)
		{
			state->debug->path_build_result = (state->closest_node_index != NONE)
				? _path_build_result_not_close_enough_to_destination
				: _path_build_result_cached_node_missing;
		}
#endif
	}
#ifdef DEBUG
	else if (state->debug != NULL)
	{
		state->debug->path_build_result = _path_build_result_no_destination;
	}
#endif

#ifdef DEBUG
	if (state->debug != NULL)
	{
		state->debug->result = *path;
		if (state->debug->path_build_result != _path_build_result_success)
		{
			state->debug->failure = true;
		}
		match_assert(THIS_FILE, 709, state->debug->path_build_result != _path_build_result_none);
	}
#endif

	profile_exit(ai_general_path_build_path_section);
	return path->valid;
}

static short build_raw_path(
	long actor_index,
	path_state *state,
	path_result *path,
	short node_index,
	short max_raw_path_steps,
	path_step *raw_steps,
	bool *steps_finish_path_ref,
	short *threshold_count_ref,
	path_step_source *thresholds_crossed,
	short max_threshold_count)
{
	path_node *node;
	short threshold_count;
	short child_node_index = NONE;
	path_node *child_node = NULL;
	short raw_step_count = 0;
	bool steps_finish_path = true;
	long links[MAXIMUM_RAW_PATH_STEPS];

	threshold_count = 0;
	node = path_get_node(state, node_index);
	raw_step_count = MIN(node->depth + 1, max_raw_path_steps);
	for (short raw_step_index = 0; raw_step_index < raw_step_count; raw_step_index++)
	{
		raw_steps[raw_step_index].type = NONE;
		raw_steps[raw_step_index].hint_index = NONE;
		raw_steps[raw_step_index].flags = 0;
		links[raw_step_index] = NONE;
	}

	raw_step_count = 0;
	while (node_index != NONE)
	{
		node = path_get_node(state, node_index);
		if (threshold_count < max_threshold_count && step_source_threshold(state->pathfinding_data, &node->source))
		{
			thresholds_crossed[threshold_count] = node->source;
			threshold_count++;
		}

		if (node->depth >= max_raw_path_steps)
		{
			steps_finish_path = false;
		}
		else
		{
			bool climb_mode_in = false;
			if (raw_step_count == 0)
			{
				raw_step_count = node->depth + 1;
			}
			match_assert(THIS_FILE, 804, (node->depth >= 0) && (node->depth < raw_step_count));
			raw_steps[node->depth].sector_index = node->sector_index;
			if (child_node_index == NONE)
			{
				raw_steps[node->depth].point = path->endpoint.point;
			}
			else
			{
				raw_steps[node->depth].point = child_node->entry_point;
				if (child_node->source.type == NONE)
				{
					links[node->depth] = child_node->source.sector_link_index;
				}
			}

			if (node->source.type == _hint_type_climb)
			{
				pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 822, state->pathfinding_data)->hints, node->source.hint_index, pathfinding_hint_data);
				if (match_assert_return(THIS_FILE, 823, hint)->climb.mode == _climb_hint_mode_in)
				{
					climb_mode_in = true;
				}
			}

			if (node->source.type == _hint_type_jump
				|| node->source.type == _hint_type_wall_jump
				|| node->source.type == _hint_type_hoist
				|| climb_mode_in)
			{
				match_assert(THIS_FILE, 840, node->parent_node_index != NONE);
				path_node *parent_node = path_get_node(state, node->parent_node_index);
				raw_steps[node->depth - 1].type = node->source.type;
				raw_steps[node->depth - 1].hint_index = (short)node->source.hint_index;
				if (!user_hint_get_maneuver_point(
					actor_index,
					state,
					state->pathfinding_data,
					node->source.hint_index,
					&parent_node->entry_point,
					parent_node->sector_index,
					&node->entry_point,
					&parent_node->sector_index,
					&raw_steps[node->depth - 1].point,
					&raw_steps[node->depth - 1].sector_index))
				{
					match_vwarn(THIS_FILE, 860, false, NULL);
				}
			}
			else if (node->source.type == _hint_type_climb)
			{
				pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 867, state->pathfinding_data)->hints, node->source.hint_index, pathfinding_hint_data);
				match_assert(THIS_FILE, 869, hint->climb.mode != _climb_hint_mode_in);
				raw_steps[node->depth - 1].type = _hint_type_climb;
				raw_steps[node->depth - 1].hint_index = (short)node->source.hint_index;
			}
		}

		child_node_index = node_index;
		child_node = node;
		node_index = node->parent_node_index;
	}

	match_assert(THIS_FILE, 881, child_node_index != NONE);
	match_assert(THIS_FILE, 882, child_node->depth == 0);

	profile_enter(ai_path_build_raw_path_unkink_section);
	{
		real radius = state->input.pathfinding_radius * 1.2f;
		for (short step_index = 0; step_index < raw_step_count; step_index++)
		{
			if (links[step_index] >= 0 && links[step_index] < state->pathfinding_data->sector_links.count && links[step_index] != UNSIGNED_SHORT_MAX)
			{
				ai_point3d const *last_point;
				if (step_index > 0)
				{
					last_point = &raw_steps[step_index - 1].point;
				}
				else
				{
					last_point = &state->input.start_point;
				}
				ai_point3d *current_point = &raw_steps[step_index].point;
				{
					sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 905, state->pathfinding_data)->sector_links, links[step_index], sector_link);
					if (link->index != static_cast<unsigned short>(NONE) && link->index2 != static_cast<unsigned short>(NONE))
					{
						real_point3d *p1;
						real_vector3d p0_p1;
						real_point3d *p0;
						real length;
						real_vector3d p0_last;

						p0 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 908, state->pathfinding_data)->sector_vertices, link->index, sector_vertex)->point;
						p1 = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 909, state->pathfinding_data)->sector_vertices, link->index2, sector_vertex)->point;
						vector_from_points3d(p0, p1, &p0_p1);
						vector_from_points3d(p0, &last_point->point, &p0_last);
						length = normalize3d(&p0_p1);
						if (length > 2.0f * radius)
						{
							real t = dot_product3d(&p0_p1, &p0_last);
							t = PIN(t, radius, length - radius);
							point_from_line3d(p0, &p0_p1, t, &current_point->point);
						}
					}
				}
				if (ai_distance_squared3d(&state->input.start_point, &raw_steps[step_index].point) > (k_maximum_raw_path_length * k_maximum_raw_path_length)
					&& step_index < raw_step_count - 1)
				{
					raw_step_count = step_index + 1;
					steps_finish_path = false;
				}
			}
		}
	}
	profile_exit(ai_path_build_raw_path_unkink_section);

	if (steps_finish_path_ref != NULL)
	{
		*steps_finish_path_ref = steps_finish_path;
	}
	if (threshold_count_ref != NULL)
	{
		*threshold_count_ref = threshold_count;
	}
	return raw_step_count;
}

static bool step_source_threshold(
	pathfinding_data const *pf_data,
	path_step_source *source)
{
	bool result = false;
	if (source->type != NONE)
	{
		result = true;
	}
	else if (source->sector_link_index >= 0 && source->sector_link_index < pf_data->sector_links.count)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, source->sector_link_index, sector_link);
		result = TEST_BIT(link->flags, _sector_link_threshold);
	}
	return result;
}

void path_state_new(
	path_input const *input,
	path_state *state,
	path_error_info *error_info,
	path_debug_storage *debug,
	special_movement *movement)
{
	state->destination_valid = false;
	state->closest_node_index = NONE;
	state->node_count = 0;
	state->heap_count = 0;
	if (error_info != NULL)
	{
		state->error_info = *error_info;
	}
	else
	{
		state->error_info.error_stage = 0;
		state->error_info.num_thresholds = 0;
	}
	state->pathfinding_data = global_pathfinding_data_get();
	state->input = *input;
	state->debug = debug;
	state->force_destructible = false;
	if (movement != NULL)
	{
		state->movement = *movement;
	}
	else
	{
		csmemset(&state->movement, 0, sizeof(state->movement));
	}
	flight_evaluation_cache_new(&state->flight_cache);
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

bool path_state_find(
	path_state *state)
{
	bool found = false;

	profile_enter(ai_general_path_find_section);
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
		match_assert(THIS_FILE, 1168, state->debug->path_traverse_result != _path_traverse_result_none);
		if (state->debug->path_traverse_result != _path_traverse_result_success)
		{
			state->debug->failure = true;
		}
	}
#endif

	if (!found)
	{
		if (state->error_info.error_stage == 0)
		{
			state->error_info.error_stage = k_path_error_max_error_stage;
		}
		else
		{
			path_error_stage_advance(&state->error_info);
		}
	}

	profile_exit(ai_general_path_find_section);
	return found;
}

static void path_state_reset(
	path_state *state)
{
	state->node_count = 0;
	state->heap_count = 1;
	csmemset(state->hash_table, NONE, sizeof(state->hash_table));
	state->closest_node_index = NONE;
	state->closest_distance = k_real_max;
	state->closest_cost_estimate = k_real_max;
}

static bool path_state_begin(
	path_state *state)
{
	bool success = false;
	if (state->pathfinding_data == NULL)
	{
		return false;
	}
	pathfinding_data const *pf_data = state->pathfinding_data;
	if (state->input.start_sector_index >= 0
		&& state->input.start_sector_index < pf_data->sectors.count
		&& state->input.start_point.point.z > -1000.0f)
	{
		short initial_node_index;
		real total_cost_estimate;
		long quantized_cost_estimate;
		path_node *initial_node;

		if (state->destination_valid)
		{
			total_cost_estimate = ai_distance3d(&state->input.start_point, &state->destination.point);
			quantized_cost_estimate = (long)(total_cost_estimate / PATH_COST_ESTIMATE_GRANULARITY);
#ifdef DEBUG
			if (quantized_cost_estimate >= SHORT_MAX)
			{
				error(
					_error_silent,
					"pathfinding: attempted to build path from (%.1f %.1f %.1f) to (%.1f %.1f %.1f) ... distance %.1f > maximum allowed %.1f",
					state->input.start_point.point.x,
					state->input.start_point.point.y,
					state->input.start_point.point.z,
					state->destination.point.point.x,
					state->destination.point.point.y,
					state->destination.point.point.z,
					total_cost_estimate,
					PATH_COST_ESTIMATE_GRANULARITY * SHORT_MAX);
			}
#endif
		}
		else
		{
			total_cost_estimate = 0.0f;
			quantized_cost_estimate = 0;
		}

		if (quantized_cost_estimate < SHORT_MAX)
		{
			sector *start_sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1068, state->pathfinding_data)->sectors, state->input.start_sector_index, sector);
			match_assert(THIS_FILE, 1071, state->node_count == 0);
			initial_node_index = state->node_count;
			state->node_count++;
			initial_node = &state->node_list[initial_node_index];
			initial_node->parent_node_index = NONE;
			initial_node->parent_node_sector_index = NONE;
			initial_node->sector_index = state->input.start_sector_index;
			initial_node->entry_point = state->input.start_point;
			initial_node->linear_distance_to_entry_point = 0.0f;
			initial_node->path_distance_from_origin = 0.0f;
			initial_node->closest_approach_to_attractor = k_real_max;
			initial_node->cumulative_cost = 0.0f;
			initial_node->total_cost_estimate = total_cost_estimate;
			initial_node->quantized_cost_estimate = (short)quantized_cost_estimate;
			initial_node->depth = 0;
			initial_node->step_sector = TEST_BIT(start_sector->flags, _sector_step);
			initial_node->perch_sector = (start_sector->flags & _sector_wall_mask) != 0;
			initial_node->use_distance_metric = false;
			initial_node->source.type = NONE;
			initial_node->source.hint_index = NONE;
#ifdef DEBUG
			initial_node->debug_render_traverse_index = NONE;
#endif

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
#ifdef DEBUG
	bool warned_about_discard = false;
#endif
	real hint_link_penalty = state->input.hint_link_penalty;

	while (true)
	{
		short cheapest_node_index = path_heap_pop_cheapest_node(state);
		if (cheapest_node_index == NONE)
		{
#ifdef DEBUG
			if (state->debug != NULL && state->debug->path_traverse_result == _path_traverse_result_none)
			{
				state->debug->path_traverse_result = _path_traverse_result_exhausted_search;
			}
#endif
			break;
		}

		path_node *cheapest_node = path_get_node(state, cheapest_node_index);
		{
			pathfinding_data const *pf_data = state->pathfinding_data;
			match_assert(THIS_FILE, 1230, (cheapest_node->sector_index >= 0) && (cheapest_node->sector_index < pf_data->sectors.count));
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
#ifdef DEBUG
				if (state->debug != NULL && state->debug->path_traverse_result == _path_traverse_result_none)
				{
					state->debug->path_traverse_result = _path_traverse_result_never_close_enough;
				}
#endif
				break;
			}
		}

		{
			path_link links[k_maximum_path_links_per_sector];
			short link_count = build_path_links_for_sector(state->pathfinding_data, cheapest_node, links, state);
			short link_index;
			for (link_index = 0; link_index < link_count; link_index++)
			{
				path_link *link = &links[link_index];
				if (link->adjacent_sector_index == cheapest_node->parent_node_sector_index
					&& !link->use_distance_metric
					&& !cheapest_node->use_distance_metric)
				{
					continue;
				}
				if (!TEST_BIT(link->adjacent_pathfinding_sector_flags, _sector_walkable))
				{
					continue;
				}
				if (cheapest_node->step_sector && TEST_BIT(link->adjacent_pathfinding_sector_flags, _sector_step))
				{
					continue;
				}
				if (state->error_info.error_stage > 0)
				{
					bool found = false;
					path_error_info *error_info = &state->error_info;
					for (short error_index = 0; error_index < error_info->num_thresholds; error_index++)
					{
						if ((error_info->error_stage & FLAG(error_index)) != 0
							&& path_thresholds_equal(&link->source, &error_info->failed_threshold[error_index]))
						{
							found = true;
							break;
						}
					}
					if (found)
					{
						continue;
					}
				}
				if (!state->input.ignore_broken_surfaces
					&& TEST_BIT(link->adjacent_pathfinding_sector_flags, _sector_breakable)
					&& sector_broken(state->pathfinding_data, TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1321, state->pathfinding_data)->sectors, link->adjacent_sector_index, sector)))
				{
					continue;
				}

				real link_length_sq = magnitude_squared3d(&link->link_vector);
				if (link->threshold && !link->non_blocking_threshold && link_length_sq < SQR(2.0f * character_radius))
				{
					continue;
				}

				{
					short new_node_index = NONE;
					ai_point3d link_target_point;
					point_from_line3d(&link->base_point.point, &link->link_vector, 0.5f, &link_target_point.point);
					link_target_point.reference_frame = link->base_point.reference_frame;

					if (state->destination_valid
						&& link_length_sq > 16.0f
						&& link_length_sq > SQR(2.0f * character_radius))
					{
						real link_length = square_root(link_length_sq);
						real_vector3d link_to_destination;
						ai_vector_from_points3d(&link->base_point, &state->destination.point, &link_to_destination);
						real link_t = dot_product3d(&link_to_destination, &link->link_vector) / magnitude_squared3d(&link->link_vector);
						link_t = PIN(link_t, character_radius / link_length, 1.0f - character_radius / link_length);
						point_from_line3d(&link->base_point.point, &link->link_vector, link_t, &link_target_point.point);
					}

					real cost;
					real linear_distance_to_entry_point = ai_distance3d(&cheapest_node->entry_point, &link_target_point);
					real path_distance_from_origin = cheapest_node->path_distance_from_origin + linear_distance_to_entry_point;
					real closest_approach_to_attractor;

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

					if (hint_link_penalty > 0.0f && link->source.type != NONE)
					{
						switch (link->source.type)
						{
						case _hint_type_jump:
						case _hint_type_climb:
						case _hint_type_hoist:
						case _hint_type_wall_jump:
							cost += hint_link_penalty;
							break;
						default:
							break;
						}
					}

					real cumulative_cost = cheapest_node->cumulative_cost + cost;
					real total_cost_estimate = cumulative_cost;
					real heuristic;

					if (state->destination_valid)
					{
						heuristic = ai_distance3d(&link_target_point, &state->destination.point);
						total_cost_estimate += heuristic;
					}

					match_assert(THIS_FILE, 1419, total_cost_estimate - cheapest_node->total_cost_estimate >= -PATH_COST_ESTIMATE_GRANULARITY);
					long quantized_cost_estimate = (long)(total_cost_estimate / PATH_COST_ESTIMATE_GRANULARITY);
					if (quantized_cost_estimate >= SHORT_MAX)
					{
#ifdef DEBUG
						if (!warned_about_discard)
						{
							error(
								_error_delayed,
								"path_state_traverse: cost %.1f exceeded maximum allowed %.1f, discarding node",
								total_cost_estimate,
								PATH_COST_ESTIMATE_GRANULARITY * SHORT_MAX);
							warned_about_discard = true;
						}
#endif
					}
					else if (state->input.search_bounded && path_distance_from_origin > state->input.search_maximum_distance)
					{
						// Discard nodes beyond the search radius before probing the hash table.
					}
					else
					{
						for (short hash_table_index = (short)((link->adjacent_sector_index & PATH_HASH_KEY_MASK) * PATH_HASH_TABLE_SIZE_PER_KEY);
							true;
							hash_table_index = (short)((hash_table_index + 1) & PATH_HASH_TABLE_MASK))
						{
							short node_index = state->hash_table[hash_table_index];
							if (node_index != NONE)
							{
								path_node *node = path_get_node(state, node_index);
								bool same_node = false;
								if (node->sector_index == link->adjacent_sector_index)
								{
									same_node = true;
									if ((node->use_distance_metric || link->use_distance_metric)
										&& distance_squared3d(&link->base_point.point, &node->entry_point.point) > SQR(0.3f))
									{
										same_node = false;
									}
								}
								if (same_node)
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
											match_assert(THIS_FILE, 1485, (heap_location >= 1) && (heap_location < state->heap_count));
											match_assert(THIS_FILE, 1486, state->heap[heap_location].node_index == node_index);
											match_assert(THIS_FILE, 1487, state->heap[heap_location].quantized_cost_estimate == node->quantized_cost_estimate);
										}
									}
									break;
								}
							}
							else
							{
								if (state->node_count < PATH_NODE_LIST_SIZE)
								{
									new_node_index = state->node_count;
									state->node_count++;
									state->hash_table[hash_table_index] = new_node_index;
									state->node_list[new_node_index].heap_location = NONE;
								}
#ifdef DEBUG
								else if (state->debug != NULL && state->debug->path_traverse_result == _path_traverse_result_none)
								{
									state->debug->path_traverse_result = _path_traverse_result_overflowed_nodes;
								}
#endif
								break;
							}
						}
					}

					if (new_node_index != NONE)
					{
						path_node *new_node = path_get_node(state, new_node_index);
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
						new_node->step_sector = TEST_BIT(link->adjacent_pathfinding_sector_flags, _sector_step);
						new_node->perch_sector = (link->adjacent_pathfinding_sector_flags & _sector_wall_mask) > 0;
						new_node->use_distance_metric = link->use_distance_metric;
						new_node->source = link->source;

						switch (new_node->source.type)
						{
						case _hint_type_jump:
						case _hint_type_hoist:
						case _hint_type_wall_jump:
							new_node->depth = cheapest_node->depth + 2;
							break;
						case _hint_type_climb:
							{
								pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1558, state->pathfinding_data)->hints, new_node->source.hint_index, pathfinding_hint_data);
								if (hint->climb.mode == _climb_hint_mode_in)
								{
									new_node->depth = cheapest_node->depth + 2;
								}
								else
								{
									new_node->depth = cheapest_node->depth + 1;
								}
							}
							break;
						default:
							new_node->depth = cheapest_node->depth + 1;
							break;
						}

#ifdef DEBUG
						new_node->debug_render_traverse_index = NONE;
						new_node->closest_distance = k_real_max;
#endif

						if (new_node->heap_location == NONE)
						{
							path_heap_insert(state, new_node_index, (short)quantized_cost_estimate);
						}
						else
						{
							match_assert(THIS_FILE, 1586, (new_node->heap_location >= 1) && (new_node->heap_location < state->heap_count));
							match_assert(THIS_FILE, 1587, quantized_cost_estimate <= state->heap[new_node->heap_location].quantized_cost_estimate);
							state->heap[new_node->heap_location].quantized_cost_estimate = (short)quantized_cost_estimate;
							path_heap_bubble_up(state, new_node->heap_location);
						}
						match_assert(THIS_FILE, 1594, path_heap_verify(state, NONE, NONE));

						if (state->destination_valid)
						{
							real close_distance = heuristic;
							ai_point3d closest_point = new_node->entry_point;
#ifdef DEBUG
							new_node->closest_distance = close_distance;
							new_node->closest_point = closest_point;
#endif
							if (state->destination.target_radius > 0.0f && close_distance < state->closest_distance)
							{
								state->closest_node_index = new_node_index;
								state->closest_distance = close_distance;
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
#ifdef DEBUG
	if (state->debug != NULL && success)
	{
		state->debug->path_traverse_result = _path_traverse_result_success;
	}
#endif
	return success;
}

static bool path_thresholds_equal(
	path_step_source const *source1,
	path_step_source const *source2)
{
	return source1->type == source2->type && source1->hint_index == source2->hint_index;
}

static bool path_heap_verify(
	path_state *state,
	short ignore_node_index,
	short ignore_heap_location)
{
	bool valid = true;
	return valid;
}

static void path_heap_bubble_up(
	path_state *state,
	short heap_location)
{
	match_assert(THIS_FILE, 1715, (heap_location >= 1) && (heap_location <= PATH_NODE_LIST_SIZE));
	short node_index = state->heap[heap_location].node_index;
	short node_cost = state->heap[heap_location].quantized_cost_estimate;
	match_assert(THIS_FILE, 1720, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
	match_assert(THIS_FILE, 1721, state->node_list[node_index].quantized_cost_estimate == node_cost);

	while (heap_location > 1)
	{
		match_assert(THIS_FILE, 1729, path_heap_verify(state, node_index, heap_location));
		short parent_location = heap_location >> 1;
		short parent_node_index = state->heap[parent_location].node_index;
		short parent_cost_estimate = state->heap[parent_location].quantized_cost_estimate;
		match_assert(THIS_FILE, 1736, (parent_node_index >= 0) && (parent_node_index < PATH_NODE_LIST_SIZE));
		match_assert(THIS_FILE, 1737, state->node_list[parent_node_index].heap_location == parent_location);
		match_assert(THIS_FILE, 1738, state->node_list[parent_node_index].quantized_cost_estimate == parent_cost_estimate);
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

static short path_heap_pop_cheapest_node(
	path_state *state)
{
	short node_index = NONE;

	match_assert(THIS_FILE, 1849, path_heap_verify(state, NONE, NONE));
	match_assert(THIS_FILE, 1851, state->heap_count >= 1);
	if (state->heap_count > 1)
	{
		node_index = state->heap[1].node_index;
		match_assert(THIS_FILE, 1856, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
		match_assert(THIS_FILE, 1858, state->node_list[node_index].heap_location == 1);
		match_assert(THIS_FILE, 1859, state->node_list[node_index].quantized_cost_estimate == state->heap[1].quantized_cost_estimate);
		state->node_list[node_index].heap_location = NONE;
		state->heap_count = state->heap_count - 1;
		if (state->heap_count > 1)
		{
			state->heap[1] = state->heap[state->heap_count];
			path_heap_bubble_down(state, 1);
		}
	}
	match_assert(THIS_FILE, 1872, path_heap_verify(state, NONE, NONE));
	return node_index;
}

static void path_heap_bubble_down(
	path_state *state,
	short heap_location)
{
	match_assert(THIS_FILE, 1773, (heap_location >= 1) && (heap_location <= PATH_NODE_LIST_SIZE));
	short node_index = state->heap[heap_location].node_index;
	short node_cost = state->heap[heap_location].quantized_cost_estimate;
	match_assert(THIS_FILE, 1778, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
	match_assert(THIS_FILE, 1779, state->node_list[node_index].quantized_cost_estimate == node_cost);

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
				match_assert(THIS_FILE, 1799, (child_node_index >= 0) && (child_node_index < PATH_NODE_LIST_SIZE));
				match_assert(THIS_FILE, 1800, state->node_list[child_node_index].heap_location == child_heap_location);
				match_assert(THIS_FILE, 1801, state->node_list[child_node_index].quantized_cost_estimate == child_cost);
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

static void path_heap_insert(
	path_state *state,
	short node_index,
	short quantized_cost_estimate)
{
	match_assert(THIS_FILE, 1883, path_heap_verify(state, node_index, NONE));
	match_assert(THIS_FILE, 1885, state->heap_count >= 1);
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

template<typename t_type>
static inline bool sector_index_null_local(t_type sector_index)
{
	return sector_index == static_cast<t_type>(NONE) || sector_index == UNSIGNED_SHORT_MAX;
}

static short build_path_links_for_sector(
	pathfinding_data const *pf_data,
	path_node const *node,
	path_link *path_links,
	path_state *state)
{
	sector const *environment_sectors = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, 0, sector);
	long sector_index = node->sector_index;
	short reference_frame_index = node->entry_point.reference_frame;
	short link_count = 0;

	match_assert(THIS_FILE, 1959, (sector_index >= 0) && (sector_index < pf_data->sectors.count));
	sector *sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1960, pf_data)->sectors, sector_index, ::sector);
	short hint_index = sector->hint_index;

	if (pf_data->hints.count > 0 && hint_index != NONE)
	{
		while (hint_index != NONE && link_count < k_maximum_path_links_per_sector)
		{
			pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
			if ((state->movement.flags & FLAG(hint->type)) != 0)
			{
				switch (hint->type)
				{
				case _hint_type_intersection:
					{
						long link_index = hint->intersection.link_index;
						sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
						bool rev = (sector_index == match_assert_return(THIS_FILE, 1976, link)->sectors[1]);
						word adjacent_sector_index = link->sectors[rev ? 0 : 1];
						if (!sector_index_null_local(adjacent_sector_index))
						{
							path_link *plink = &path_links[link_count];
							plink->source.type = NONE;
							plink->source.sector_link_index = link_index;
							plink->adjacent_sector_index = adjacent_sector_index;
							plink->adjacent_pathfinding_sector_flags = environment_sectors[plink->adjacent_sector_index].flags;
							real_point3d *p0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
							real_point3d *p1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
							plink->base_point.point = *p0;
							plink->base_point.reference_frame = reference_frame_index;
							vector_from_points3d(p0, p1, &plink->link_vector);
							plink->threshold = TEST_BIT(link->flags, _sector_link_threshold);
							plink->non_blocking_threshold = true;
							plink->use_distance_metric = false;
							link_count++;
						}
					}
					break;
				case _hint_type_jump:
				case _hint_type_wall_jump:
					{
						if (hint->jump.point_index0 != static_cast<unsigned short>(NONE)
							&& hint->jump.point_index1 != static_cast<unsigned short>(NONE)
							&& hint->jump.point_index2 != static_cast<unsigned short>(NONE)
							&& hint->jump.point_index3 != static_cast<unsigned short>(NONE)
							&& (state->movement.jump_infinite || (hint->jump.flags & state->movement.jump_height_flags) > 0)
							&& !sector_index_null_local(hint->jump.destination_sector_index))
						{
							bool accept = true;
							short destination_flags = environment_sectors[hint->jump.destination_sector_index].flags;
							if (node->perch_sector)
							{
								real_point3d *p0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->jump.point_index0, sector_vertex)->point;
								if (distance_squared3d(p0, &node->entry_point.point) > SQR(0.3f))
								{
									accept = false;
								}
							}
							if (accept
								&& !TEST_BIT(hint->jump.control_flags, _jump_control_magic_lift_bit)
								&& hint->jump.reference_frame0 != hint->jump.reference_frame1)
							{
								real_point3d *local_point0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->jump.point_index0, sector_vertex)->point;
								real_point3d *local_point2 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->jump.point_index2, sector_vertex)->point;
								real_point3d world_point0;
								real_point3d world_point2;
								ai_reference_frame_transform_point(hint->jump.reference_frame0, local_point0, &world_point0);
								ai_reference_frame_transform_point(hint->jump.reference_frame1, local_point2, &world_point2);
								accept = false;
								for (short height_index = 0; height_index < k_jump_height_count; height_index++)
								{
									if ((state->movement.jump_height_flags & FLAG(height_index)) != 0
										&& ai_hint_test_jump(&world_point0, NULL, &world_point2, NULL, height_index))
									{
										accept = true;
										break;
									}
									if ((hint->jump.flags & FLAG(height_index)) != 0)
									{
										break;
									}
								}
							}
							if (accept)
							{
								real_point3d *point2 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->jump.point_index2, sector_vertex)->point;
								real_point3d *point3 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->jump.point_index3, sector_vertex)->point;
								path_link *plink = &path_links[link_count];
								plink->source.type = hint->type;
								plink->source.hint_index = hint_index;
								plink->adjacent_sector_index = hint->jump.destination_sector_index;
								match_assert(THIS_FILE, 2075, (plink->adjacent_sector_index >= 0) && (plink->adjacent_sector_index < pf_data->sectors.count));
								plink->adjacent_pathfinding_sector_flags = destination_flags;
								plink->adjacent_pathfinding_sector_flags |= FLAG(_sector_walkable);
								plink->threshold = true;
								plink->non_blocking_threshold = true;
								plink->base_point.point = *point2;
								plink->base_point.reference_frame = hint->jump.reference_frame1;
								plink->use_distance_metric = (hint->type == _hint_type_wall_jump);
								vector_from_points3d(point2, point3, &plink->link_vector);
								link_count++;
							}
						}
					}
					break;
				case _hint_type_climb:
					{
						if (hint->climb.point_index != static_cast<unsigned short>(NONE)
							&& hint->climb.normal_index != static_cast<unsigned short>(NONE)
							&& !sector_index_null_local(hint->climb.sector_index))
						{
							bool accept = true;
							real_point3d *p0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->climb.point_index, sector_vertex)->point;
							if (hint->climb.mode == _climb_hint_mode_default || hint->climb.mode == _climb_hint_mode_out)
							{
								if (distance_squared2d((real_point2d const *)p0, (real_point2d const *)&node->entry_point.point) > SQR(0.3f))
								{
									accept = false;
								}
							}
							if (accept)
							{
								path_link *plink = &path_links[link_count];
								plink->source.type = _hint_type_climb;
								plink->source.hint_index = hint_index;
								plink->adjacent_sector_index = hint->climb.sector_index;
								match_assert(THIS_FILE, 2113, (plink->adjacent_sector_index >= 0) && (plink->adjacent_sector_index < pf_data->sectors.count));
								plink->adjacent_pathfinding_sector_flags = environment_sectors[plink->adjacent_sector_index].flags;
								plink->adjacent_pathfinding_sector_flags |= FLAG(_sector_walkable);
								plink->base_point.point = *p0;
								plink->base_point.reference_frame = reference_frame_index;
								plink->link_vector = *global_zero_vector3d;
								plink->threshold = true;
								plink->non_blocking_threshold = true;
								plink->use_distance_metric = (hint->climb.mode == _climb_hint_mode_perch);
								link_count++;
							}
						}
					}
					break;
				case _hint_type_hoist:
					{
						if (hint->hoist.point_index0 != static_cast<unsigned short>(NONE)
							&& hint->hoist.point_index1 != static_cast<unsigned short>(NONE)
							&& hint->hoist.normal_index != static_cast<unsigned short>(NONE)
							&& hint->hoist.sector_index != static_cast<unsigned short>(NONE)
							&& hint->hoist.normal_index != static_cast<unsigned short>(NONE)
							&& !sector_index_null_local(hint->hoist.sector_index)
							&& (((state->movement.hint_type_flags & FLAG(_movement_hint_hoist_step_bit)) != 0 && (hint->hoist.flags & FLAG(_climb_hint_hoist_step_bit)) != 0)
								|| ((state->movement.hint_type_flags & FLAG(_movement_hint_hoist_crouch_bit)) != 0 && (hint->hoist.flags & FLAG(_climb_hint_hoist_crouch_bit)) != 0)
								|| ((state->movement.hint_type_flags & FLAG(_movement_hint_hoist_stand_bit)) != 0 && (hint->hoist.flags & FLAG(_climb_hint_hoist_stand_bit)) != 0)))
						{
							real_point3d *point1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, hint->hoist.point_index1, sector_vertex)->point;
							path_link *plink = &path_links[link_count];
							plink->source.type = _hint_type_hoist;
							plink->source.hint_index = hint_index;
							plink->adjacent_sector_index = hint->hoist.sector_index;
							match_assert(THIS_FILE, 2148, (plink->adjacent_sector_index >= 0) && (plink->adjacent_sector_index < pf_data->sectors.count));
							plink->adjacent_pathfinding_sector_flags = environment_sectors[plink->adjacent_sector_index].flags;
							plink->base_point.point = *point1;
							plink->base_point.reference_frame = reference_frame_index;
							plink->link_vector = *global_zero_vector3d;
							plink->threshold = true;
							plink->non_blocking_threshold = true;
							plink->use_distance_metric = false;
							link_count++;
						}
					}
					break;
				default:
					break;
				}
			}
			hint_index = hint->next_hint;
		}
	}

	if (TEST_BIT(sector->flags, _sector_walkable)
		|| (link_count == 0 && node->parent_node_index == NONE))
	{
		long link_index = sector->first_link_index;
		do
		{
			sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
			bool link_reversed = (sector_index == match_assert_return(THIS_FILE, 2175, link)->sectors[1]);
			long adjacent_sector_index = link->sectors[link_reversed ? 0 : 1];
			if (!sector_index_null(adjacent_sector_index))
			{
				path_link *plink = &path_links[link_count];
				plink->source.type = NONE;
				plink->source.sector_link_index = link_index;
				plink->adjacent_sector_index = adjacent_sector_index;
				plink->adjacent_pathfinding_sector_flags = environment_sectors[plink->adjacent_sector_index].flags;
				plink->threshold = TEST_BIT(link->flags, _sector_link_threshold);
				plink->non_blocking_threshold = false;
				plink->use_distance_metric = false;
				real_point3d *p0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
				real_point3d *p1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
				plink->base_point.point = *match_assert_return(THIS_FILE, 2194, p0);
				plink->base_point.reference_frame = reference_frame_index;
				vector_from_points3d(p0, p1, &plink->link_vector);
				link_count++;
			}
			if (link_count == k_maximum_path_links_per_sector)
			{
				break;
			}
			link_index = link->links[link_reversed];
		} while (link_index != sector->first_link_index);
	}
	return link_count;
}

#ifdef DEBUG
path_node *path_get_node(
	path_state *state,
	short node_index)
{
	match_assert(THIS_FILE, 2222, node_index != NONE);
	match_assert(THIS_FILE, 2223, (node_index >= 0) && (node_index < state->node_count));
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
	match_assert(THIS_FILE, 2319, distance_reference);
	*distance_reference = distance;
	return attractor_weight;
}
