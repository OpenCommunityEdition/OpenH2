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

#define THIS_FILE "..\\ai\\path_flying.cpp"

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

static bool flight_test_points(real_point3d const *point0, real_point3d const *point1, long ignore_object_index, long ignore_target_object_index);
static bool firing_position_path_3d_available(real_point3d const *start_point, long ignore_object_index, firing_position_ref firing_position_index, flight_evaluation_cache *flight_cache);
static bool flight_hint_any_point_visible(long flight_hint_index, real_point3d const *start_point, long ignore_object_index, flight_evaluation_cache *flight_cache);
static short test_cache_entry_internal(real_point3d const *start_point, long ignore_object_index, short cache_entry_index, flight_evaluation_cache *flight_cache);
static bool flight_hint_build_3d_path(real_point3d const *start_point, long ignore_object_index, firing_position_ref firing_position_index, flight_evaluation_cache *flight_cache, path_result *path);

/* ---------- code */

void flight_evaluation_cache_new(flight_evaluation_cache *cache)
{
	cache->point_count = 0;
}

void flight_evaluation_cache_add_area(flight_evaluation_cache *cache, short zone_index, short area_index)
{
	if (cache->point_count < k_max_flight_hint_evaluations)
	{
		scenario *scenario = global_scenario_get();

		if (VALID_INDEX(zone_index, scenario->ai_zones.count))
		{
			zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);

			if (VALID_INDEX(area_index, zone->areas.count))
			{
				pathfinding_data *pf_data = global_pathfinding_data_get();

				if (pf_data != NULL && pf_data->user_hints.count > 0)
				{
					user_hint_data *user_hint_data = TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, ::user_hint_data);
					c_static_flags<k_max_flight_hints_per_area> hint_visited;
					area_definition *area;

					hint_visited.clear();
					area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);

					for (short flight_index = 0; flight_index < area->flight_hint_references.count; flight_index++)
					{
						flight_hint_reference *flight = TAG_BLOCK_GET_ELEMENT(&area->flight_hint_references, flight_index, flight_hint_reference);

						if (!hint_visited.test(flight->flight_hint_index))
						{
							bool found = false;

							hint_visited.set(flight->flight_hint_index, true);

							for (short cache_index = 0; cache_index < cache->point_count; cache_index++)
							{
								if (cache->evaluations[cache_index].flight_hint_index == flight->flight_hint_index)
								{
									found = true;
									break;
								}
							}

							if (found)
							{
								break;
							}

							if (VALID_INDEX(flight->flight_hint_index, user_hint_data->flight_hints.count))
							{
								user_flight_hint *hint = TAG_BLOCK_GET_ELEMENT(&user_hint_data->flight_hints, flight->flight_hint_index, user_flight_hint);

								for (short point_index = 0; point_index < hint->points.count; point_index++)
								{
									match_assert(THIS_FILE, 174, cache->point_count < k_max_flight_hint_evaluations);

									cache->evaluations[cache->point_count].flight_hint_index = flight->flight_hint_index;
									cache->evaluations[cache->point_count].point_index = point_index;
									cache->evaluations[cache->point_count].evaluation = _flight_point_undefined;
									cache->point_count++;

									if (cache->point_count >= k_max_flight_hint_evaluations)
									{
										if (point_index < hint->points.count - 1)
										{
											error(_error_category_design, _error_silent, "WARNING: exceeded number of allowable flight hint points in one room. Remove flight hints or remove flight hint points");
										}
										break;
									}
								}

								if (cache->point_count >= k_max_flight_hint_evaluations)
								{
									break;
								}
							}
						}
					}
				}
			}
		}
	}
	else
	{
		error(_error_category_design, _error_silent, "WARNING: exceeded number of allowable flight hint points in one room. Remove flight hints or remove flight hint points");
	}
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

static bool flight_test_points(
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

static bool firing_position_path_3d_available(
	real_point3d const *start_point,
	long ignore_object_index,
	firing_position_ref firing_position_index,
	flight_evaluation_cache *flight_cache)
{
	bool result = false;

	if (FIRING_POSITION_REF_STATIC(firing_position_index))
	{
		scenario *scenario = global_scenario_get();
		firing_position_definition *firing_position = firing_position_ref_get_definition(firing_position_index);
		short zone_index = firing_position_index.source_index;

		if (firing_position != NULL && VALID_INDEX(zone_index, scenario->ai_zones.count))
		{
			zone_definition *zone = zone_definition_get(zone_index);

			if (VALID_INDEX(firing_position->area_index, zone->areas.count))
			{
				area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, firing_position->area_index, area_definition);
				c_static_flags<k_max_flight_hints_per_area> hint_visited;

				hint_visited.clear();

				for (short flight_ref_index = 0; flight_ref_index < area->flight_hint_references.count; flight_ref_index++)
				{
					flight_hint_reference *flight_ref = TAG_BLOCK_GET_ELEMENT(&area->flight_hint_references, flight_ref_index, flight_hint_reference);

					if (!hint_visited.test(flight_ref->flight_hint_index))
					{
						hint_visited.set(flight_ref->flight_hint_index, true);

						if (flight_hint_any_point_visible(flight_ref->flight_hint_index, start_point, ignore_object_index, flight_cache))
						{
							result = true;
							break;
						}
					}
				}
			}
		}
	}

	return result;
}

static bool flight_hint_any_point_visible(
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

static short test_cache_entry_internal(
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

bool path_3d_build_path(
	long actor_index,
	actor_destination_orders *destination_orders,
	real_point3d const *start_point,
	ai_point3d const *raw_destination,
	firing_position_ref firing_position_index,
	flight_evaluation_cache *flight_cache,
	long ignore_target_object_index,
	path_result *path)
{
	actor_datum *actor;
	ai_point3d destination_point;
	bool success;
	ai_point3d waypoint;
	long ignore_object_index;
	bool waypoint_valid = false;
	path_debug_storage *path_debug;

	success = false;
	actor = actor_get(actor_index);
	ignore_object_index = actor->meta.unit_index != NONE ? object_get_ultimate_parent(actor->meta.unit_index) : NONE;
	path_debug = ai_debug_get_path_storage(actor_index);

	csmemset(path, 0, sizeof(path_result));

	if (destination_orders->destination_type == _destination_perch)
	{
		real_vector3d alignment;
		real_point3d perch_pt;

		if (firing_position_get_perch_entry(destination_orders->firing_position.firing_position_index, &perch_pt, &alignment))
		{
			real_point3d world_point;
			real_vector3d pill_direction;
			real_vector3d local_direction;

			if (ai_hint_find_pill_entry_point(
				actor_index,
				_string_id_perch_wall_left,
				_string_id_enter,
				_string_id_flight,
				_string_id_idle,
				&perch_pt,
				&alignment,
				&world_point,
				NULL,
				&pill_direction,
				NULL))
			{
				firing_position_definition *firing_position = firing_position_ref_get_definition(destination_orders->firing_position.firing_position_index);

				if (ai_reference_frame_inverse_transform_vector(firing_position->position.reference_frame, &pill_direction, &local_direction)
					&& ai_reference_frame_inverse_transform_point(firing_position->position.reference_frame, &world_point, &destination_point.point))
				{
					real_point3d world_waypoint;

					destination_point.reference_frame = firing_position->position.reference_frame;
					point_from_line3d(&world_point, &alignment, 1.5f, &world_waypoint);

					if (destination_orders->firing_position.hit_waypoint)
					{
						destination_orders->desired_facing_valid = true;
						destination_orders->desired_facing = pill_direction;
					}
					else if (ai_reference_frame_inverse_transform_point(firing_position->position.reference_frame, &world_waypoint, &waypoint.point))
					{
						waypoint.reference_frame = destination_point.reference_frame;
						waypoint_valid = true;
					}

					success = true;
				}
			}
		}
	}
	else if (destination_orders->destination_type == _destination_firing_position)
	{
		character_general_properties *general = character_definition_general_properties_get(actor->meta.character_definition_index);

		if (general != NULL && !TEST_BIT(general->flags, _character_general_flying_bit))
		{
			firing_position_definition *firing_position = firing_position_ref_get_definition(destination_orders->firing_position.firing_position_index);

			if (firing_position != NULL && TEST_BIT(firing_position->flags, _firing_position_ground_bit))
			{
				real_vector3d landing_direction;
				real_point3d landing_point;

				if (firing_position_get_landing_point(destination_orders->firing_position.firing_position_index, &landing_point, &landing_direction))
				{
					real_vector3d pill_direction;
					real_point3d pill_point;

					if (ai_hint_find_pill_entry_point(
						actor_index,
						_string_id_flight,
						_string_id_land,
						_string_id_flight,
						_string_id_idle,
						&landing_point,
						&landing_direction,
						&pill_point,
						NULL,
						&pill_direction,
						NULL))
					{
						if (ai_reference_frame_inverse_transform_point(firing_position->position.reference_frame, &pill_point, &destination_point.point))
						{
							destination_point.reference_frame = firing_position->position.reference_frame;
							success = true;
						}
					}
				}
			}
		}
	}

	if (!success)
	{
		destination_point = *raw_destination;
		waypoint_valid = false;
	}

	{
		bool direct_route = true;
		real_point3d world_destination_point;

		success = false;
		ai_point_get_position(&destination_point, &world_destination_point);

		path->start_point.point = *start_point;
		path->start_point.reference_frame = NONE;
		path->step_index = 0;

		path->endpoint.point = destination_point;
		path->endpoint.sector_index = NONE;
		path->endpoint.target_radius = 0.0f;

		direct_route = flight_test_points(start_point, &world_destination_point, ignore_object_index, ignore_target_object_index);

		if (direct_route)
		{
			path->steps[0].type = NONE;
			path->steps[0].point = destination_point;
			path->steps[0].sector_index = NONE;
			path->steps[0].hint_index = NONE;
			path->step_count = 1;
			path->steps_finish_path = true;
			success = true;
		}
		else if (FIRING_POSITION_REF_RAW(firing_position_index) != FIRING_POSITION_REF_RAW(FP_REF_NONE)
			&& FIRING_POSITION_REF_STATIC(firing_position_index))
		{
			flight_evaluation_cache local_flight_cache;
			firing_position_definition *fp_def;

			if (flight_cache == NULL)
			{
				fp_def = firing_position_ref_get_definition(firing_position_index);
				flight_cache = &local_flight_cache;
				flight_evaluation_cache_new(flight_cache);
				flight_evaluation_cache_add_area(flight_cache, firing_position_index.source_index, fp_def->area_index);
			}

			success = flight_hint_build_3d_path(start_point, ignore_object_index, firing_position_index, flight_cache, path);

			if (success && path->steps_finish_path && path->step_count > 0)
			{
				path->steps[path->step_count - 1].type = NONE;
				path->steps[path->step_count - 1].point = destination_point;
				path->steps[path->step_count - 1].sector_index = NONE;
				path->steps[path->step_count - 1].hint_index = NONE;
			}
		}
		else
		{
			success = false;
		}

		if (success && path->steps_finish_path && waypoint_valid)
		{
			path_step *step;
			short waypoint_step_index = path->step_count - 1;

			if (path->step_count < MAXIMUM_SMOOTHED_PATH_STEPS)
			{
				path->steps[path->step_count] = path->steps[path->step_count - 1];
				path->step_count++;
			}
			else
			{
				path->steps_finish_path = false;
			}

			step = &path->steps[waypoint_step_index];
			step->type = NONE;
			step->hint_index = NONE;
			step->point = waypoint;
			step->sector_index = NONE;
			step->flags = 0;
		}
	}

	path->valid = success;

	if (path_debug != NULL)
	{
		path_input input;
		ai_point3d origin;

		origin.point = actor->input.position.body_position;
		origin.reference_frame = NONE;

		path_input_new(&input, 0.0f, false, NONE, 0.0f);
		path_input_set_start(&input, &origin, NONE);
		path_state_new(&input, &path_debug->path_state, NULL, NULL, NULL);

		path_debug->structure_bsp_index = global_structure_bsp_index_get();
		path_debug->failure = !success;
		path_debug->result = *path;

		if (success)
		{
			path_debug->raw_step_count = path->step_count;
			csmemcpy(path_debug->raw_steps, path->steps, path->step_count * sizeof(path_step));
			path_debug->smoothed_step_count = 0;
			path_debug->avoided_step_count = 0;
			path_debug->path_build_result = _path_build_result_success;
		}
		else
		{
			path_debug->path_build_result = _path_build_result_obstacle_avoidance_failed;
		}
	}

	if (!success)
	{
		actor_datum *error_actor = actor_get(actor_index);
		path_error_stage_advance(&error_actor->control.path.path.error_info);
	}

	return path->valid;
}

static bool flight_hint_build_3d_path(
	real_point3d const *start_point,
	long ignore_object_index,
	firing_position_ref firing_position_index,
	flight_evaluation_cache *flight_cache,
	path_result *path)
{
	real shortest_path_distance = k_real_max;
	pathfinding_data *pf_data;
	short shortest_path_hint_index = NONE;
	short shortest_start_point_index = NONE;
	short shortest_end_point_index = NONE;
	bool result = false;

	pf_data = global_pathfinding_data_get();

	if (pf_data != NULL && pf_data->user_hints.count > 0)
	{
		firing_position_definition *firing_position;
		scenario *scenario = global_scenario_get();

		if (FIRING_POSITION_REF_STATIC(firing_position_index)
			&& VALID_INDEX(firing_position_index.source_index, scenario->ai_zones.count))
		{
			firing_position = firing_position_ref_get_definition(firing_position_index);

			if (firing_position != NULL)
			{
				zone_definition *zone = zone_definition_get(firing_position_index.source_index);

				if (VALID_INDEX(firing_position->area_index, zone->areas.count)
					&& zone->runtime_structure_bsp_reference_index == global_structure_bsp_index)
				{
					area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, firing_position->area_index, area_definition);
					user_hint_data *user_hint_data = TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, ::user_hint_data);
					c_static_flags<k_max_flight_hints_per_area> hint_visited;
					real_point3d destination_point;

					ai_point_get_position(&firing_position->position, &destination_point);
					hint_visited.clear();

					for (short ref_index = 0; ref_index < area->flight_hint_references.count; ref_index++)
					{
						flight_hint_reference *flight_ref = TAG_BLOCK_GET_ELEMENT(&area->flight_hint_references, ref_index, flight_hint_reference);
						long flight_hint_index = flight_ref->flight_hint_index;

						if (!hint_visited.test(flight_ref->flight_hint_index)
							&& VALID_INDEX(flight_hint_index, user_hint_data->flight_hints.count))
						{
							short cache_point_offset;
							short first_index;
							short middle_index;
							short last_point_index;
							user_flight_hint *hint;

							hint_visited.set(flight_ref->flight_hint_index, true);

							first_index = flight_ref->point_index;
							last_point_index = first_index;
							middle_index = NONE;
							cache_point_offset = NONE;

							{
								c_static_flags<k_max_points_per_flight_hint> points_referenced;

								hint = TAG_BLOCK_GET_ELEMENT(&user_hint_data->flight_hints, flight_hint_index, user_flight_hint);
								points_referenced.clear();

								{
									real nearest_point_to_destination_distance_sq = k_real_max;

									for (short temp_ref_index = ref_index; temp_ref_index < area->flight_hint_references.count; temp_ref_index++)
									{
										flight_hint_reference *temp_flight_ref = TAG_BLOCK_GET_ELEMENT(&area->flight_hint_references, temp_ref_index, flight_hint_reference);

										if (temp_flight_ref->flight_hint_index == flight_hint_index)
										{
											match_assert(THIS_FILE, 522, temp_flight_ref->point_index >= last_point_index);

											last_point_index = temp_flight_ref->point_index;
											points_referenced.set(last_point_index, true);

											if (VALID_INDEX(last_point_index, hint->points.count))
											{
												user_hint_flight_point *flight_point = TAG_BLOCK_GET_ELEMENT(&hint->points, last_point_index, user_hint_flight_point);
												real distance_sq = distance_squared3d(&destination_point, &flight_point->point);

												if (distance_sq < nearest_point_to_destination_distance_sq)
												{
													nearest_point_to_destination_distance_sq = distance_sq;
													middle_index = last_point_index;
												}
											}
										}
										else
										{
											break;
										}
									}
								}

								if (middle_index != NONE)
								{
									for (short cache_entry_index = 0; cache_entry_index < flight_cache->point_count; cache_entry_index++)
									{
										flight_hint_evaluation *entry = &flight_cache->evaluations[cache_entry_index];

										if (entry->flight_hint_index == flight_hint_index)
										{
											cache_point_offset = cache_entry_index;
											match_assert(THIS_FILE, 556, entry->point_index == 0);
											break;
										}
									}

									{
										short delta = 1;
										short position_index = middle_index;

										for (short direction_index = 0; direction_index < 2; direction_index++)
										{
											bool found_in_direction = false;
											short local_end_point_index = middle_index;
											real_point3d *end_flight_point = &TAG_BLOCK_GET_ELEMENT(&hint->points, local_end_point_index, user_hint_flight_point)->point;
											real hint_to_destination_distance = distance3d(end_flight_point, &destination_point);

											while (true)
											{
												short cache_entry_index = position_index + cache_point_offset;

												if (!VALID_INDEX(position_index, hint->points.count))
												{
													break;
												}

												if (found_in_direction
													&& ((direction_index == 0 && position_index > last_point_index)
														|| (direction_index == 1 && position_index < first_index)))
												{
													break;
												}

												if (points_referenced.test(position_index))
												{
													local_end_point_index = position_index;
													end_flight_point = &TAG_BLOCK_GET_ELEMENT(&hint->points, local_end_point_index, user_hint_flight_point)->point;
													hint_to_destination_distance = distance3d(end_flight_point, &destination_point);
												}

												if (VALID_INDEX(cache_entry_index, flight_cache->point_count))
												{
													flight_hint_evaluation *entry = &flight_cache->evaluations[cache_entry_index];

													if (entry->evaluation != _flight_point_obstructed)
													{
														real local_path_distance = 0.0f;
														short local_start_point_index = position_index;
														real_point3d *start_flight_point = &TAG_BLOCK_GET_ELEMENT(&hint->points, local_start_point_index, user_hint_flight_point)->point;

														local_path_distance = distance3d(start_point, start_flight_point)
															+ distance3d(start_flight_point, end_flight_point)
															+ hint_to_destination_distance;

														if (local_path_distance < shortest_path_distance
															&& test_cache_entry_internal(start_point, ignore_object_index, cache_entry_index, flight_cache) == _flight_point_clear)
														{
															shortest_path_distance = local_path_distance;
															shortest_path_hint_index = (short)flight_hint_index;
															shortest_start_point_index = local_start_point_index;
															shortest_end_point_index = local_end_point_index;
															found_in_direction = true;
														}
													}
												}

												position_index += delta;
											}

											delta = -delta;
											position_index = middle_index + delta;
										}
									}
								}
							}
						}
					}

					if (shortest_path_hint_index != NONE
						&& shortest_start_point_index != NONE
						&& shortest_end_point_index != NONE)
					{
						user_flight_hint *hint = TAG_BLOCK_GET_ELEMENT(&user_hint_data->flight_hints, shortest_path_hint_index, user_flight_hint);
						short step_index = 0;
						short point_index = shortest_start_point_index;

						while (step_index < MAXIMUM_SMOOTHED_PATH_STEPS)
						{
							short delta = shortest_end_point_index > shortest_start_point_index ? 1 : -1;
							path_step *step = &path->steps[step_index];
							user_hint_flight_point *flight_point = TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_flight_point);

							step->type = NONE;
							step->hint_index = NONE;
							step->point.point = flight_point->point;
							step->point.reference_frame = NONE;
							step->sector_index = NONE;
							step->flags = 0;
							step_index++;

							if (point_index == shortest_end_point_index)
							{
								break;
							}

							point_index += delta;
						}

						if (step_index < MAXIMUM_SMOOTHED_PATH_STEPS)
						{
							path_step *step = &path->steps[step_index];

							step->type = NONE;
							step->hint_index = NONE;
							step->point.point = destination_point;
							step->point.reference_frame = NONE;
							step->sector_index = NONE;
							step->flags = 0;
							step_index++;
							path->steps_finish_path = true;
						}
						else
						{
							path->steps_finish_path = false;
						}

						path->step_count = (char)step_index;
						result = true;
					}
					else
					{
						result = false;
					}
				}
			}
		}
	}

	return result;
}

#ifdef TAG_BUILD
/* gives every area of the current structure the points of the flight hints that most of its firing positions can see */
void flight_hints_generate_area_references(void)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (pf_data != NULL && pf_data->user_hints.count > 0)
	{
		tag_block *flight_hints = &TAG_BLOCK_GET_ELEMENT(&pf_data->user_hints, 0, user_hint_data)->flight_hints;

		if (flight_hints->count > 0)
		{
			scenario *scenario = global_scenario_get();

			for (short zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
			{
				zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);

				if (zone->runtime_structure_bsp_reference_index == global_structure_bsp_index)
				{
					for (short area_index = 0; area_index < zone->areas.count; area_index++)
					{
						area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
						short reference_count = 0;

						if (area->count > 0)
						{
							tag_block_delete_all_elements(&area->flight_hint_references);
							tag_block_resize(&area->flight_hint_references, k_max_flight_hint_references_per_area);

							for (short hint_index = 0; hint_index < flight_hints->count && reference_count < k_max_flight_hint_references_per_area; hint_index++)
							{
								user_flight_hint *hint = TAG_BLOCK_GET_ELEMENT(flight_hints, hint_index, user_flight_hint);

								for (short point_index = 0; point_index < hint->points.count && reference_count < k_max_flight_hint_references_per_area; point_index++)
								{
									user_hint_flight_point *hint_point = TAG_BLOCK_GET_ELEMENT(&hint->points, point_index, user_hint_flight_point);
									short visible_count = 0;

									for (short firing_position_index = area->starting_index; firing_position_index < area->starting_index + area->count; firing_position_index++)
									{
										firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, firing_position_index, firing_position_definition);
										real_point3d position;

										ai_point_get_position(&firing_position->position, &position);
										if (flight_test_points(&hint_point->point, &position, NONE, NONE))
										{
											visible_count++;
										}
									}

									if ((real)visible_count / (real)area->count > 0.75f)
									{
										flight_hint_reference *reference = TAG_BLOCK_GET_ELEMENT(&area->flight_hint_references, reference_count, flight_hint_reference);

										reference->flight_hint_index = hint_index;
										reference->point_index = point_index;
										reference_count++;
									}
								}
							}
						}

						tag_block_resize(&area->flight_hint_references, reference_count);
					}
				}
			}
		}
	}
}
#endif
