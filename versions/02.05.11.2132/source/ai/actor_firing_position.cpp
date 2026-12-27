/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "game/game_time.h"
#include "items/weapon_definitions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\actor_firing_position.cpp"

/* ---------- types */

struct pre_evaluator_table_entry
{
	short evaluation_mode_mask;
	void (*evaluation_function)(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
};

struct post_evaluator_table_entry
{
	short evaluation_mode_mask;
	bool (*evaluation_function)(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
};

/* ---------- prototypes */

static void pre_evaluator_global(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void firing_position_store_evaluation_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, real evaluation, short evaluation_identifier);
static bool firing_position_reject_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, short evaluation_identifier);
static void pre_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_hint_plane(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_panic(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_guard(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_combatmove(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static bool post_evaluator_global(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool post_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool post_evaluator_hide(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool post_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool post_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static void firing_position_compute_line_of_sight(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static void firing_position_pre_evaluate(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static bool firing_position_post_evaluate(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool firing_positions_get_post_evaluation_bound(long actor_index, firing_position_evaluation_context *evaluation_context);
static bool firing_position_compare(long index1, long index2, void *ignored);
static bool firing_position_forced_evaluation(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);

/* ---------- globals */

firing_position_ref FP_REF_NONE = { NONE, NONE };
short global_temporary_sort_firing_position_count;
firing_position const *global_temporary_sort_firing_position_array;
#ifdef _XBOX
static bool global_check_post_evaluation_bound;
#endif

static pre_evaluator_table_entry const global_pre_evaluator_table[] =
{
	{ -1, pre_evaluator_global },
	{ FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_uncover), pre_evaluator_attack },
	{ FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_cover) | FLAG(_firing_point_evaluation_mode_uncover) | FLAG(_firing_point_evaluation_mode_avoid), pre_evaluator_combatmove },
	{ FLAG(_firing_point_evaluation_mode_fight), pre_evaluator_hint_plane },
	{ FLAG(_firing_point_evaluation_mode_guard), pre_evaluator_guard },
	{ FLAG(_firing_point_evaluation_mode_panic), pre_evaluator_panic },
	{ FLAG(_firing_point_evaluation_mode_pursue), pre_evaluator_pursuit },
	{ FLAG(_firing_point_evaluation_mode_uncover), pre_evaluator_uncover },
	{ 0, NULL }
};

static post_evaluator_table_entry const global_post_evaluator_table[] =
{
	{ -1, post_evaluator_global },
	{ FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_avoid), post_evaluator_attack },
	{ FLAG(_firing_point_evaluation_mode_uncover), post_evaluator_uncover },
	{ FLAG(_firing_point_evaluation_mode_panic) | FLAG(_firing_point_evaluation_mode_cover), post_evaluator_hide },
	{ FLAG(_firing_point_evaluation_mode_pursue), post_evaluator_pursuit },
	{ 0, NULL }
};

/* ---------- code */

static void pre_evaluator_global(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	short index;
	actor_datum *actor = actor_get(actor_index);
	firing_position *firing_position;

	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (!firing_position->valid)
		{
			continue;
		}

		if (actor_firing_position_discarded(actor_index, firing_position->original_index))
		{
			if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_previously_discarded))
			{
				firing_position->valid = false;
				continue;
			}
		}

		if (evaluation_context->find_path_direction_from_actor)
		{
			match_assert(THIS_FILE, 240, (actor->danger_zone.danger_type > _actor_danger_zone_none) && actor->danger_zone.noticed_danger);

			real_vector3d danger_vector;
			vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);

			if (distance_squared3d(&actor->danger_zone.bounding_sphere_center, &firing_position->definition->position) < SQR(actor->danger_zone.bounding_sphere_radius + 2.5f))
			{
				real distance_squared;
				if (magnitude3d(&danger_vector) > 0.0f)
				{
					distance_squared = point_to_line_distance_squared3d(&firing_position->definition->position, &actor->danger_zone.position, &danger_vector);
				}
				else
				{
					/* an original bug: this distance is not squared, unlike the one above and the limits below */
					distance_squared = distance3d(&firing_position->definition->position, &actor->danger_zone.position);
				}

				real evaluation = 0.0f;
				if (distance_squared < SQR(actor->danger_zone.danger_radius))
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_danger_zone))
					{
						firing_position->valid = false;
						continue;
					}
				}
				else if (distance_squared < SQR(actor->danger_zone.danger_radius + 2.5f))
				{
					real distance_to_danger = square_root(distance_squared);
					evaluation = (distance_to_danger - actor->danger_zone.danger_radius) * 20.0f / 2.5f;
				}
				else
				{
					evaluation = 20.0f;
				}

				firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_danger_zone);
			}

			if (actor->danger_zone.current_distance_from_center < SQR(actor->danger_zone.bounding_sphere_radius + 3.0f) &&
				actor->danger_zone.current_distance_from_actor > actor->danger_zone.danger_radius)
			{
				real distance_squared = point_to_line_distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.position, &danger_vector);
				if (distance_squared > SQR(actor->danger_zone.danger_radius))
				{
					real_vector3d actor_predicted_movement;
					scale_vector3d(&firing_position->path_direction_from_actor, 3.0f, &actor_predicted_movement);
					if (magnitude_squared3d(&actor_predicted_movement) > 0.0001f)
					{
						if (vector_to_line_distance_squared3d(&actor->input.position.body_position, &actor_predicted_movement, &actor->danger_zone.position, &danger_vector) < SQR(actor->danger_zone.danger_radius))
						{
							if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_move_into_danger_zone))
							{
								firing_position->valid = false;
								continue;
							}
						}
					}
				}
			}
		}

		if (evaluation_context->influence_point_count > 0)
		{
			real closest_dist_ratio = 1.0f;
			short itr;
			for (itr = 0; itr < evaluation_context->influence_point_count; itr++)
			{
				real dist_sq = distance_squared3d(&firing_position->definition->position, &evaluation_context->influence_point[itr].point);
				real ratio = REAL_MAX;
				if (evaluation_context->influence_point[itr].radius > 0.0)
				{
					ratio = dist_sq / SQR(evaluation_context->influence_point[itr].radius);
				}
				if (ratio < closest_dist_ratio)
				{
					closest_dist_ratio = ratio;
				}
			}

			{
				real evaluation = 10.0f;
				if (closest_dist_ratio < 1.0f)
				{
					evaluation = square_root(closest_dist_ratio) * 10.0f;
				}
				firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_point_avoidance);
			}
		}
	}

	if (evaluation_context->directional_driving)
	{
		object_datum *object;
		if (actor->input.vehicle_index != NONE)
		{
			object = object_get(actor->input.vehicle_index);
		}
		else
		{
			object = object_get(actor->meta.unit_index);
		}

		real_point3d object_position;
		object_get_origin(actor->meta.unit_index, &object_position);

		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid)
			{
				real_vector3d vector_to_point;
				vector_from_points3d(&object_position, &firing_position->definition->position, &vector_to_point);
				real distance_squared = magnitude_squared3d(&vector_to_point);
				if (!realcmp(distance_squared, 0.0f) && distance_squared < 900.0f)
				{
					real dot = dot_product3d(&vector_to_point, &object->object.forward) / square_root(distance_squared);
					if ((evaluation_context->directional_driving_cannot_stop || magnitude_squared3d(&object->object.translational_velocity) > (1.0f / 144.0f)) &&
						distance_squared < 64.0f && dot < 0.70710677f)
					{
						if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_directional_driving))
						{
							firing_position->valid = false;
							continue;
						}
					}

					real evaluation = 15.0f;
					if (dot < 0.0f)
					{
						evaluation -= (dot - 0.0f) * 15.0f / -1.0f;
					}
					else if (dot > 0.8660254f)
					{
						evaluation += (dot - 0.8660254f) * 15.0f / (1.0f - 0.8660254f);
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_directional_driving);
				}
			}
		}
	}
}

static void firing_position_store_evaluation_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, real evaluation, short evaluation_identifier)
{
	match_assert(THIS_FILE, 169, (evaluation >= -0.01f) && (evaluation < 1e+03f));
	firing_position->evaluation += evaluation;
	if (evaluation > 0.0f)
	{
	}
}

static bool firing_position_reject_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, short evaluation_identifier)
{
	firing_position->rejected = true;
	return !evaluation_context->allow_rejected_positions;
}

static void pre_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	short index;
	firing_position *firing_position;
	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			if ((real)evaluation_context->target_distance_min > firing_position->path_distance_to_target)
			{
				if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_uncover_pre_evaluate))
				{
					firing_position->valid = false;
				}
				continue;
			}

			real preference = 0.0f;
			if (firing_position->path_distance_to_target < (real)evaluation_context->target_distance_max)
			{
				preference = 20.0f;
			}
			else
			{
				real delta_distance = ((real)evaluation_context->target_distance_max + 20.0f) - firing_position->path_distance_to_target;
				if (delta_distance > 0.0f)
				{
					preference = 20.0f * delta_distance / 20.0f;
				}
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_targethint);
		}
	}

	if (evaluation_context->former_position_valid)
	{
		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			if (fp_ref_equals(firing_position->original_index, evaluation_context->former_position_index) && firing_position->valid)
			{
				real evaluation = 10.0f;
				firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_favor_former_firing_position);
			}
		}
	}
}

static void pre_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	short index;
	firing_position *firing_position;
	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			real evaluation = 0.0f;
			if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range / 2.0f)
			{
				evaluation = 5.0f;
			}
			else if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
			{
				evaluation = ((evaluation_context->maximum_allowable_range - firing_position->path_distance_from_actor) * 5.0f * (1.0f / (evaluation_context->maximum_allowable_range / 2.0f)));
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_pursuit_walkdistance);

			if (evaluation_context->has_target)
			{
				if (firing_position->path_distance_to_target < 20.0f)
				{
					real preference = (20.0f - firing_position->path_distance_to_target) * 10.0f / 20.0f;
					firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_targetdistance);
				}

				if (evaluation_context->find_path_direction_from_target && evaluation_context->target_has_hint_vector)
				{
					real direction_dot = dot_product3d(&firing_position->path_direction_from_target, &evaluation_context->target_hint_vector);
					real preference;
					if (direction_dot > 0.70710677f)
					{
						preference = 10.0f;
					}
					else
					{
						preference = 10.0f * MAX(0.0f, (direction_dot / 0.70710677f));
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_targethint);
				}
			}
		}
	}
}

static void pre_evaluator_hint_plane(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	if (evaluation_context->has_target && evaluation_context->find_path_direction_from_target && evaluation_context->target_has_hint_vector)
	{
		short index;
		firing_position *firing_position;
		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid)
			{
				firing_position->evaluation *= fabs(dot_product3d(&firing_position->path_direction_from_target, &evaluation_context->target_hint_vector));
			}
		}
	}
}

static void pre_evaluator_panic(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	short index;
	firing_position *firing_position;
	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			if (firing_position->path_distance_from_actor < 4.0f)
			{
				if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_panic_walkdistance))
				{
					firing_position->valid = false;
					continue;
				}
			}
			else
			{
				real preference = 0.0f;
				if (firing_position->path_distance_from_actor < 8.0f)
				{
					preference = (firing_position->path_distance_from_actor - 4.0f) * 8.0f / 4.0f;
				}
				else if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
				{
					preference = (evaluation_context->maximum_allowable_range - firing_position->path_distance_from_actor) * 8.0f / (evaluation_context->maximum_allowable_range - 8.0f);
				}
				firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_panic_walkdistance);
			}

			if (evaluation_context->has_target)
			{
				if (firing_position->linear_distance_squared_to_target < 16.0f)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_panic_targetdistance))
					{
						firing_position->valid = false;
						continue;
					}
				}

				real target_preference;
				if (firing_position->linear_distance_squared_to_target < 16.0f)
				{
					target_preference = 0.0f;
				}
				else if (firing_position->linear_distance_squared_to_target < 49.0f)
				{
					real linear_distance = square_root(firing_position->linear_distance_squared_to_target);
					target_preference = (linear_distance - 4.0f) * 10.0f / 3.0f;
				}
				else
				{
					target_preference = 10.0f;
				}
				firing_position_store_evaluation_debug(evaluation_context, firing_position, target_preference, _evaluator_panic_targetdistance);

				if (firing_position->path_closest_approach_to_target < REAL_MAX &&
					evaluation_context->target_current_distance > 0.0f &&
					evaluation_context->target_current_distance < REAL_MAX)
				{
					real fraction = 1.0f - firing_position->path_closest_approach_to_target / (0.8f * evaluation_context->target_current_distance);
					if (fraction > 0.5f)
					{
						if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_panic_closetotarget))
						{
							firing_position->valid = false;
							continue;
						}
					}

					real evaluation = (1.0f - PIN(fraction, 0.0f, 1.0f)) * 8.0f;
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_panic_closetotarget);
				}
			}
		}
	}
}

static void pre_evaluator_guard(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	short index;
	firing_position *firing_position;

	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			real preference = 0.0f;
			if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range / 2.0f)
			{
				preference = 8.0f;
			}
			else if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
			{
				preference = ((evaluation_context->maximum_allowable_range - firing_position->path_distance_from_actor) * 8.0f * (1.0f / (evaluation_context->maximum_allowable_range / 2.0f)));
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_guard_walkdistance);
		}
	}

	if (evaluation_context->guard_area_valid)
	{
		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid)
			{
				bool found = (firing_position->original_index.source_index == evaluation_context->guard_zone_index &&
					firing_position->definition->area_index == evaluation_context->guard_area_index);
				if (!found)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_guard_area))
					{
						firing_position->valid = false;
					}
				}
			}
		}
	}
}

static void pre_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
	short index;
	firing_position *firing_position;

	if (!weapon_properties)
	{
		return;
	}

	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			if (evaluation_context->has_target)
			{
				real linear_distance_to_target = square_root(firing_position->linear_distance_squared_to_target);
				if (weapon_properties->maximum_firing_range > 0.0f)
				{
					real evaluation;
					if (linear_distance_to_target < 0.8f * weapon_properties->maximum_firing_range)
					{
						evaluation = 10.0f;
					}
					else
					{
						evaluation = 10.0f * (0.8f * weapon_properties->maximum_firing_range) / linear_distance_to_target;
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_attack_weaponrange);
				}

				if (weapon_properties->normal_combat_range_upper_bound > 0.0f && linear_distance_to_target < weapon_properties->normal_combat_range_upper_bound)
				{
					real min_range = weapon_properties->normal_combat_range_lower_bound;
					real max_range = weapon_properties->normal_combat_range_upper_bound;
					min_range = MAX(min_range, evaluation_context->target_danger_radius);

					{
						weapon_definition *weapon_definition = actor_get_weapon_definition(actor_index);
						if (weapon_definition && weapon_definition->weapon.ai_minimum_target_range > 0.0f)
						{
							min_range = MAX(min_range, weapon_definition->weapon.ai_minimum_target_range);
						}
					}

					real distance_to_edge = max_range - linear_distance_to_target;
					if (min_range > 0.0f)
					{
						distance_to_edge = MIN(distance_to_edge, (linear_distance_to_target - min_range));
					}

					{
						real evaluation = 0.0f;
						if (distance_to_edge > 2.0f)
						{
							evaluation = 20.0f;
						}
						else if (distance_to_edge > 0.0f)
						{
							evaluation = 20.0f * (distance_to_edge / 2.0f);
						}
						firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_attack_idealrange);
					}
				}
			}

			if (evaluation_context->dangerous_enemy_attack_vector_count > 0)
			{
				real closest_attack_vector_dist_sq = REAL_MAX;
				for (short vector_index = 0; vector_index < evaluation_context->attack_vector_count; vector_index++)
				{
					if (evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_dangerous_enemy)
					{
						match_assert_valid_real_normal3d(THIS_FILE, 846, &evaluation_context->attack_vectors[vector_index].vector);

						real_vector3d vector_to_firing_position;
						vector_from_points3d(&evaluation_context->attack_vectors[vector_index].point, &firing_position->definition->position, &vector_to_firing_position);
						real parallel_distance = dot_product3d(&vector_to_firing_position, &evaluation_context->attack_vectors[vector_index].vector);
						if (parallel_distance > 0.0f)
						{
							point_from_line3d((real_point3d *)&vector_to_firing_position, &evaluation_context->attack_vectors[vector_index].vector, -parallel_distance, (real_point3d *)&vector_to_firing_position);
							real vector_dist_sq = magnitude_squared3d(&vector_to_firing_position);
							if (vector_dist_sq < closest_attack_vector_dist_sq)
							{
								closest_attack_vector_dist_sq = vector_dist_sq;
							}
						}
					}
				}

				{
					real evaluation = 6.0f;
					if (closest_attack_vector_dist_sq < 12.25f)
					{
						real distance = square_root(closest_attack_vector_dist_sq);
						evaluation = distance / 4.0f;
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_attack_dangerousenemy);
				}
			}
		}
	}
}

static void pre_evaluator_combatmove(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	real close_bonus_weight = 8.0f;
	if (evaluation_context->has_target)
	{
		character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
		if (weapon_properties)
		{
			if (evaluation_context->target_current_distance > weapon_properties->maximum_firing_range)
			{
				close_bonus_weight = 0.0f;
			}
			else
			{
				close_bonus_weight *= 1.0f - evaluation_context->target_current_distance / weapon_properties->maximum_firing_range;
			}
		}
	}

	if (close_bonus_weight > 0.0f)
	{
		short index;
		firing_position *firing_position;
		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid)
			{
				if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
				{
					real distance_ratio = firing_position->path_distance_from_actor / evaluation_context->maximum_allowable_range;
					real evaluation = close_bonus_weight * MAX(0.0f, 1.0f - distance_ratio);
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_combatmove_walkdistance);
				}
			}
		}
	}

	if (evaluation_context->friend_attack_vector_count > 0)
	{
		short index;
		firing_position *firing_position;
		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			short occluding_player = _actor_aiming_clear;
			short occluding_ai = _actor_aiming_clear;
			if (firing_position->valid)
			{
				short vector_index;
				for (vector_index = 0; vector_index < evaluation_context->attack_vector_count; vector_index++)
				{
					if (evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_friend ||
						evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_friend_player)
					{
						short occlusion = actor_perception_aiming_vector_test_blockage(
							&evaluation_context->attack_vectors[vector_index].point,
							&evaluation_context->attack_vectors[vector_index].vector,
							&firing_position->definition->position,
							NULL);

						if (evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_friend)
						{
							occluding_ai = MAX(occluding_ai, occlusion);
						}
						else if (evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_friend_player)
						{
							occluding_player = MAX(occluding_player, occlusion);
						}
					}
				}

				{
					real evaluation;
					if (occluding_player >= _actor_aiming_blocked)
					{
						evaluation = 0.0f;
					}
					else if (occluding_player >= _actor_aiming_occluded)
					{
						evaluation = 1.5f;
					}
					else if (occluding_ai >= _actor_aiming_blocked)
					{
						evaluation = 6.0f;
					}
					else if (occluding_ai >= _actor_aiming_occluded)
					{
						evaluation = 8.5f;
					}
					else
					{
						evaluation = 10.0f;
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_combatmove_lineoffire);
				}
			}
		}
	}
}

static bool post_evaluator_global(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	actor_datum *actor = actor_get(actor_index);

	if (evaluation_context->flying)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 15.0f;
		}
		else
		{
			real avoidance_distance = 0.0f;
			bool available = actor_path_3d_available(actor_index, &firing_position->definition->position, &avoidance_distance);
			if (available)
			{
				available = path_3d_available(global_structure_bsp_get(), &actor->input.position.body_position, avoidance_distance, &firing_position->definition->position, NULL, NULL);
			}

			if (available)
			{
				real preference = 15.0f;
				firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_3d_path_available);
			}
			else
			{
				if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_3d_path_available))
				{
					firing_position->valid = false;
				}
			}
		}
	}

	return !firing_position ? 1 : firing_position->valid;
}

static bool post_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	long current_time = game_time_get();
	long position_last_examined_time = NONE;
	short actor_count = 0;

	if (firing_position)
	{
		bool available_position = true;
		short reject_identifier = NONE;

		if (firing_position->line_of_sight == _ai_line_of_sight_clear && firing_position->path_distance_from_actor < 6.0f)
		{
			actor_mark_examined_pursuit_position(actor_index, firing_position->original_index, evaluation_context->evaluation_data.pursue.last_perceived_time);
			position_last_examined_time = current_time;
			actor_count = 7;
			available_position = false;
			reject_identifier = _evaluator_pursuit_visible;
		}
		else if (actor_pursuit_position_already_examined(actor_index, firing_position->original_index, evaluation_context->evaluation_data.pursue.last_perceived_time, &actor_count, &position_last_examined_time))
		{
			available_position = false;
			reject_identifier = _evaluator_pursuit_examined_us;
		}

		if (evaluation_context->evaluation_data.pursue.tenacious)
		{
			if (available_position)
			{
				real preference = 15.0f;
				firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_available);
			}
		}
		else if (!available_position)
		{
			if (firing_position_reject_debug(evaluation_context, firing_position, reject_identifier))
			{
				firing_position->valid = false;
			}
		}

		if (firing_position->valid)
		{
			real evaluation = 0.0f;
			if (position_last_examined_time == NONE || position_last_examined_time + 300 < current_time)
			{
				evaluation = 10.0f;
			}
			else if (position_last_examined_time < current_time)
			{
				evaluation = (real)(current_time - position_last_examined_time) * 10.0f / 300.0f;
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_pursuit_examined_us);

			real actor_evaluation = 0.0f;
			if (actor_count < 4)
			{
				actor_evaluation = (real)(4 - actor_count) * 5.0f;
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, actor_evaluation, _evaluator_pursuit_examined_total);
		}
	}

	return !firing_position ? 0 : firing_position->valid;
}

static bool post_evaluator_hide(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 12.0f;
		}
		else
		{
			real preference = 0.0f;
			switch (firing_position->line_of_sight)
			{
			case _ai_line_of_sight_from_cover:
				preference = 12.0f;
				break;
			case _ai_line_of_sight_obstructed:
				preference = 10.0f;
				break;
			case _ai_line_of_sight_occluded:
				if (evaluation_context->evaluation_data.cover.allow_occluded_points)
				{
					preference = 6.0f;
				}
				else
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_hide_exposed))
					{
						firing_position->valid = false;
					}
				}
				break;
			case _ai_line_of_sight_to_cover:
				preference = 4.0f;
				break;
			case _ai_line_of_sight_clear:
				if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_hide_exposed))
				{
					firing_position->valid = false;
				}
				break;
			default:
				match_halt(THIS_FILE, 1340);
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_hide_cover);
		}
	}

	return !firing_position ? 1 : firing_position->valid;
}

static bool post_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 20.0f;
		}
		else
		{
			real preference = 0.0f;
			switch (firing_position->line_of_sight)
			{
			case _ai_line_of_sight_clear:
				preference = 20.0f;
				break;
			case _ai_line_of_sight_occluded:
				preference = 10.0f;
				break;
			default:
			{
				real acceptable_closer_dist = (evaluation_context->target_current_distance - 7.5f);
				if (acceptable_closer_dist < 0.0f || firing_position->linear_distance_squared_to_target > acceptable_closer_dist * acceptable_closer_dist)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_uncover_blocked))
					{
						firing_position->valid = false;
					}
				}
				break;
			}
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_uncover_visible);
		}
	}

	return !firing_position ? 1 : firing_position->valid;
}

static bool post_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += evaluation_context->target_line_of_sight_optional ? 6.0f : 15.0f;
		}
		else
		{
			real preference = 0.0f;
			switch (firing_position->line_of_sight)
			{
			case _ai_line_of_sight_clear:
				preference = evaluation_context->target_line_of_sight_optional ? 6.0f : 15.0f;
				break;
			case _ai_line_of_sight_occluded:
				preference = evaluation_context->target_line_of_sight_optional ? 2.5f : 5.0f;
				break;
			default:
				if (!evaluation_context->target_line_of_sight_optional)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_attack_visible))
					{
						firing_position->valid = false;
					}
				}
				break;
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_attack_visible);
		}
	}

	return !firing_position ? 1 : firing_position->valid;
}

bool actor_nearby_firing_positions(long actor_index, real_point3d *test_point, long test_sector_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;

	if (!actor->state.flying && test_sector_index != NONE)
	{
		pathfinding_data *pf_data = global_pathfinding_data_get();
		match_assert(THIS_FILE, 1602, (test_sector_index >= 0) && (test_sector_index < pf_data->sectors.count));
	}

	if (actor->state.flying || test_sector_index != NONE)
	{
		path_state nearby_path_state;
		firing_position_definition *firing_position = NULL;

		if (!actor->state.flying)
		{
			character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
			path_input input;
			path_input_new(&input, movement_properties->pathfinding_radius, true, NONE);
			path_input_set_start(&input, test_point, test_sector_index);
			path_input_set_search_bounds(&input, 4.0f);
			path_state_new(&input, &nearby_path_state, NULL);
			path_state_find(&nearby_path_state);
		}

		actor_datum *actor = actor_get(actor_index);
		if (actor->meta.squad_index != NONE)
		{
			squad_area_iterator iterator;
			squad_area_iterator_new(&iterator, (short)actor->meta.squad_index, actor->state.searching);
			while (squad_area_iterator_next(&iterator) != NONE)
			{
				zone_definition *zone_def = zone_definition_get(iterator.zone_index);
				area_definition *area_def = TAG_BLOCK_GET_ELEMENT(&zone_def->areas, iterator.area_index, area_definition);
				for (short firing_position_index = area_def->starting_index; firing_position_index < area_def->starting_index + area_def->count; firing_position_index++)
				{
					firing_position = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, firing_position_index, firing_position_definition);
					if (distance_squared3d(test_point, &firing_position->position) < 16.0f)
					{
						if (actor->state.flying)
						{
							if (path_3d_available(global_structure_bsp_get(), test_point, 0.0f, &firing_position->position, NULL, NULL))
							{
								success = true;
								break;
							}
						}
						else
						{
							real path_distance;
							path_state_estimated_distance(&nearby_path_state, &firing_position->position, firing_position->sector_index, &path_distance, NULL, NULL);
							if (path_distance < 4.0f)
							{
								success = true;
								break;
							}
						}
					}
				}
			}
		}
		else
		{
			success = false;
		}
	}

	return success;
}

firing_position_ref actor_select_firing_position(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *best_firing_position, long *current_owner, path_state *area_path_state, bool *area_path_state_valid)
{
	static profile_section profile_section_ai_firing_position_post_eval = { "ai_firing_position_post_eval", NONE, true };
	static profile_section profile_section_ai_firing_position_line_of_sight = { "ai_firing_position_line_of_sight", NONE, true };
	static profile_section profile_section_ai_firing_position_pre_eval = { "ai_firing_position_pre_eval", NONE, true };
	static profile_section profile_section_ai_firing_position_dist_to_fp_pf = { "ai_firing_position_dist_to_fp_pf", NONE, true };
	static profile_section profile_section_ai_firing_position_dist_to_fp = { "ai_firing_position_dist_to_fp", NONE, true };
	static profile_section profile_section_ai_firing_position_dist_to_target_pf = { "ai_firing_position_dist_to_target_pf", NONE, true };
	static profile_section profile_section_ai_firing_position_dist_to_target = { "ai_firing_position_dist_to_target", NONE, true };
	static profile_section profile_section_ai_general_firing_position_select = { "ai_general_firing_position_select", NONE, true };

	static firing_position fp_array[MAXIMUM_FIRING_POSITIONS_PER_ZONE];
	firing_position_ref result = FP_REF_NONE;

	profile_enter(profile_section_ai_general_firing_position_select);
	{
		actor_datum *actor = actor_get(actor_index);
		actor_set_up_evaluation_context(actor_index, evaluation_context);

		bool found_point_within_range = false;
		short best_firing_position_index = NONE;
		real best_firing_position_evaluation = 0.0f;
		bool debug_evaluation = false;
		short num_firing_positions;
		actor_debug_info *actor_debug;

		if (actor->meta.squad_index == ai_debug.selected_squad_index && (ai_debug.selected_actor_index == NONE || ai_debug.selected_actor_index == actor_index))
		{
			if (ai_debug.render_evaluations && evaluation_context->evaluation_mode != _firing_point_evaluation_mode_pursue)
			{
				debug_evaluation = true;
			}
			if (ai_debug.render_pursuit && evaluation_context->evaluation_mode == _firing_point_evaluation_mode_pursue)
			{
				debug_evaluation = true;
			}
		}

		match_assert(THIS_FILE, 1724, !actor->input.vehicle_passenger);
		actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
		actor_debug->no_firing_positions = false;

		if (ai_globals->selected_firing_position_this_tick)
		{
			error(_error_silent, "AI WARNING: Selected firing positions TWICE in one game tick (tell naimad)");
		}
		ai_globals->selected_firing_position_this_tick = true;

		num_firing_positions = actor_get_available_firing_positions(actor_index, fp_array, MAXIMUM_FIRING_POSITIONS_PER_ZONE, evaluation_context);
		if (num_firing_positions == 0)
		{
			actor_debug->no_firing_positions = true;
			actor_clear_discarded_firing_positions(actor_index, false);
			result = FP_REF_NONE;
		}
		else
		{
			profile_enter(profile_section_ai_firing_position_dist_to_target);
			if (evaluation_context->has_target && evaluation_context->find_path_distance_to_target)
			{
				if (evaluation_context->flying)
				{
					short firing_position_index;
					structure_bsp *structure_bsp = global_structure_bsp_get();
					for (firing_position_index = 0; firing_position_index < num_firing_positions; firing_position_index++)
					{
						firing_position *firing_position = &fp_array[firing_position_index];
						real_vector3d vector_from_target;
						vector_from_points3d(&evaluation_context->target_point, &firing_position->definition->position, &vector_from_target);
						real dist_sq = magnitude_squared3d(&vector_from_target);
						if (dist_sq < 400.0f)
						{
							if (path_3d_available(structure_bsp, &evaluation_context->target_point, 0.0f, &firing_position->definition->position, NULL, NULL))
							{
								firing_position->path_distance_to_target = normalize3d(&vector_from_target);
								if (evaluation_context->find_path_direction_from_target)
								{
									firing_position->path_direction_from_target = vector_from_target;
								}
							}
						}
					}
				}
				else if (evaluation_context->target_pathfinding_surface_index != NONE)
				{
					character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
					path_input input;
					path_state target_path_state;
					short firing_position_index;
					path_input_new(&input, movement_properties->pathfinding_radius, actor->emotions.ignorant_of_broken_surfaces, NONE);
					path_input_set_start(&input, &evaluation_context->target_pathfinding_point, evaluation_context->target_pathfinding_sector_index);
					path_input_set_search_bounds(&input, 20.0f);

					profile_enter(profile_section_ai_firing_position_dist_to_target_pf);
					path_state_new(&input, &target_path_state, NULL);
					path_state_find(&target_path_state);
					profile_exit(profile_section_ai_firing_position_dist_to_target_pf);

					for (firing_position_index = 0; firing_position_index < num_firing_positions; firing_position_index++)
					{
						firing_position *firing_position = &fp_array[firing_position_index];
						path_state_estimated_distance(
							&target_path_state,
							&firing_position->definition->position,
							firing_position->definition->sector_index,
							&firing_position->path_distance_to_target,
							NULL,
							evaluation_context->find_path_direction_from_target ? &firing_position->path_direction_from_target : NULL);
					}
				}
			}
			else if (evaluation_context->find_path_direction_from_target)
			{
				for (short firing_position_index = 0; firing_position_index < num_firing_positions; firing_position_index++)
				{
					firing_position *firing_position = &fp_array[firing_position_index];
					vector_from_points3d(&evaluation_context->target_point, &firing_position->definition->position, &firing_position->path_direction_from_target);
					normalize3d(&firing_position->path_direction_from_target);
				}
			}
			profile_exit(profile_section_ai_firing_position_dist_to_target);

			profile_enter(profile_section_ai_firing_position_dist_to_fp);
			if (!evaluation_context->flying)
			{
				path_input input;
				actor_path_input_new(actor_index, &input);
				path_input_set_search_bounds(&input, evaluation_context->maximum_search_range);
				if (evaluation_context->attractor_enable && evaluation_context->has_target)
				{
					long target_object_index = NONE;
					if (evaluation_context->target_prop_index != NONE)
					{
						prop_ref_datum *target_prop = PROP_REF_GET(evaluation_context->target_prop_index);
						target_object_index = target_prop->object_index;
					}
					path_input_set_attractor(&input, &evaluation_context->target_point, evaluation_context->attractor_radius, target_object_index, evaluation_context->attractor_weight);
				}
				else if (actor->danger_zone.danger_type > _actor_danger_zone_none)
				{
					path_input_set_attractor(&input, &actor->danger_zone.position, actor->danger_zone.danger_radius, actor->danger_zone.object_index, 10.0f);
				}

				path_state_new(&input, area_path_state, ai_debug_get_path_storage(actor_index));

				profile_enter(profile_section_ai_firing_position_dist_to_fp_pf);
				if (path_state_find(area_path_state))
				{
					*area_path_state_valid = true;
				}
				profile_exit(profile_section_ai_firing_position_dist_to_fp_pf);
			}

			for (short firing_position_index = 0; firing_position_index < num_firing_positions; firing_position_index++)
			{
				firing_position *firing_position = &fp_array[firing_position_index];
				if (evaluation_context->has_target)
				{
					firing_position->linear_distance_squared_to_target = distance_squared3d(&evaluation_context->target_point, &firing_position->definition->position);
				}

				real_vector3d vector_from_actor;
				vector_from_points3d(&actor->input.position.body_position, &firing_position->definition->position, &vector_from_actor);
				real dist_sq = magnitude_squared3d(&vector_from_actor);
				if (dist_sq < SQR(evaluation_context->maximum_search_range))
				{
					if (evaluation_context->flying)
					{
						firing_position->path_closest_approach_to_target = point_to_line_distance3d(&evaluation_context->target_point, &actor->input.position.body_position, &vector_from_actor);
						firing_position->path_distance_from_actor = normalize3d(&vector_from_actor);
						if (evaluation_context->find_path_direction_from_actor)
						{
							firing_position->path_direction_from_actor = vector_from_actor;
						}
					}
					else
					{
						path_state_estimated_distance(
							area_path_state,
							&firing_position->definition->position,
							firing_position->definition->sector_index,
							&firing_position->path_distance_from_actor,
							&firing_position->path_closest_approach_to_target,
							evaluation_context->find_path_direction_from_actor ? &firing_position->path_direction_from_actor : NULL);
					}
				}

				if (firing_position->path_distance_from_actor < evaluation_context->maximum_search_range)
				{
					found_point_within_range = true;
				}
				else
				{
					firing_position->valid = false;
				}
			}
			profile_exit(profile_section_ai_firing_position_dist_to_fp);

			if (evaluation_context->allow_outside_range && !found_point_within_range)
			{
				match_assert(THIS_FILE, 1956, num_firing_positions > 0);
				best_firing_position_index = _random_range(get_global_random_seed_address(), THIS_FILE, 1958, 0, num_firing_positions);
				*area_path_state_valid = false;
				actor_clear_discarded_firing_positions(actor_index, false);
				firing_position *firing_position = &fp_array[best_firing_position_index];
				if (!firing_position_forced_evaluation(actor_index, evaluation_context, firing_position))
				{
					best_firing_position_index = NONE;
				}
				if (debug_evaluation)
				{
					ai_debug.firing_positions[firing_position->original_index.firing_position_index].evaluated = true;
					ai_debug.firing_positions[firing_position->original_index.firing_position_index].last_evaluation = *firing_position;
				}
			}
			else
			{
				short index;
				firing_position *firing_position;
				short itr;
				long firing_position_indices[MAXIMUM_FIRING_POSITIONS_PER_ZONE];
				bool expected_to_discard = false;
#ifdef _XBOX
				struct firing_position saved_fp_array[MAXIMUM_FIRING_POSITIONS_PER_ZONE];

				csmemcpy(saved_fp_array, fp_array, sizeof(saved_fp_array));
#endif

				profile_enter(profile_section_ai_firing_position_pre_eval);
				firing_position_pre_evaluate(actor_index, evaluation_context, num_firing_positions, fp_array);
				profile_exit(profile_section_ai_firing_position_pre_eval);

				for (index = 0; index < num_firing_positions; index++)
				{
					firing_position_indices[index] = index;
				}

				global_temporary_sort_firing_position_count = num_firing_positions;
				global_temporary_sort_firing_position_array = fp_array;
				qsort_4byte(firing_position_indices, num_firing_positions, (sort_4byte_compare_function)firing_position_compare, NULL);

				evaluation_context->post_evaluation_bounded = firing_positions_get_post_evaluation_bound(actor_index, evaluation_context);

				for (itr = 0; itr < num_firing_positions; itr++)
				{
					index = (short)firing_position_indices[itr];
					firing_position = &fp_array[index];
#ifdef DEBUG
					if (firing_position->valid)
					{
						evaluation_context->debug_valid_count++;
					}
					if (!firing_position->rejected)
					{
						evaluation_context->debug_nonrejected_count++;
					}
#endif

					if (!firing_position->valid || (evaluation_context->post_evaluation_bounded &&
						firing_position->evaluation + evaluation_context->post_evaluation_bound <= best_firing_position_evaluation))
					{
						if (AI_BEHAVIOR(evaluate_all_positions))
						{
							expected_to_discard = true;
						}
						else
						{
#ifdef DEBUG
							for (short skipped_itr = itr; skipped_itr < num_firing_positions; skipped_itr++)
							{
								if (fp_array[firing_position_indices[skipped_itr]].valid)
								{
									evaluation_context->debug_valid_count++;
									evaluation_context->debug_skipped_count++;
								}
							}
#endif
							break;
						}
					}

					if (firing_position->valid)
					{
						if (evaluation_context->has_target)
						{
							profile_enter(profile_section_ai_firing_position_line_of_sight);
							firing_position_compute_line_of_sight(actor_index, evaluation_context, firing_position);
							profile_exit(profile_section_ai_firing_position_line_of_sight);
						}

#ifdef DEBUG
						evaluation_context->debug_post_eval_count++;
#endif
						firing_position->pre_evaluation = firing_position->evaluation;

						profile_enter(profile_section_ai_firing_position_post_eval);
						bool successful_evaluation = firing_position_post_evaluate(actor_index, evaluation_context, firing_position);
						profile_exit(profile_section_ai_firing_position_post_eval);

#ifdef _XBOX
						if (global_check_post_evaluation_bound && evaluation_context->post_evaluation_bounded)
						{
							match_assert(THIS_FILE, 2090,
								firing_position->evaluation < firing_position->pre_evaluation + evaluation_context->post_evaluation_bound + 1e-03f);
						}
#endif

						if (successful_evaluation && firing_position->evaluation > best_firing_position_evaluation)
						{
							match_assert(THIS_FILE, 2098, !expected_to_discard);
							best_firing_position_index = index;
							best_firing_position_evaluation = firing_position->evaluation;
						}
					}
				}

				if (debug_evaluation)
				{
					for (index = 0, firing_position = fp_array; index < num_firing_positions; index++, firing_position++)
					{
						ai_debug.firing_positions[firing_position->original_index.firing_position_index].evaluated = true;
						ai_debug.firing_positions[firing_position->original_index.firing_position_index].last_evaluation = *firing_position;
					}
				}

#ifdef DEBUG
				if (ai_debug.print_evaluation_statistics)
				{
					char const *mode_names[] = { "fight", "panic", "cover", "uncover", "guard", "pursue" };
					error(_error_silent, "fp-eval %s: encounter %3d consider %3d valid %3d nonrejected %3d post-eval %3d skipped %3d",
						mode_names[evaluation_context->evaluation_mode],
						0,
						evaluation_context->debug_considered_count,
						evaluation_context->debug_valid_count,
						evaluation_context->debug_nonrejected_count,
						evaluation_context->debug_post_eval_count,
						evaluation_context->debug_skipped_count);
				}
#endif
			}

			if (best_firing_position_index != NONE)
			{
				if (best_firing_position)
				{
					*best_firing_position = fp_array[best_firing_position_index];
				}
				result = fp_array[best_firing_position_index].original_index;

				if (current_owner)
				{
					actor_datum *owner = firing_position_get_owner(result);
					if (owner != actor && owner != NULL)
					{
						*current_owner = fp_array[best_firing_position_index].definition->owner_actor_index;
					}
					else
					{
						*current_owner = NONE;
					}
				}
			}
		}
	}
	profile_exit(profile_section_ai_general_firing_position_select);
	return result;
}

static void firing_position_compute_line_of_sight(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	actor_datum *actor = actor_get(actor_index);
	match_assert(THIS_FILE, 1019, evaluation_context->has_target);

	if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_pursue)
	{
		if (firing_position->path_distance_from_actor < 6.0f)
		{
			real_point3d estimated_target_head_position;
			unit_estimate_position(actor->meta.unit_index, _unit_estimate_head_standing, &firing_position->definition->position, NULL, NULL, &estimated_target_head_position);
			firing_position->line_of_sight = ai_test_line_of_sight(
				&actor->input.position.head_position,
				actor->input.position.body_location.cluster_index,
				&estimated_target_head_position,
				firing_position->definition->cluster_index,
				_ai_line_of_sight_normal,
				false,
				NONE,
				actor->input.vehicle_index != NONE,
				true);
		}
		else
		{
			firing_position->line_of_sight = _ai_line_of_sight_obstructed;
		}
	}
	else
	{
		real_point3d line_of_sight_origin_at_firing_position;
		short estimate_mode;
		short line_of_sight_mode = _ai_line_of_sight_normal;
		real_vector3d *estimated_facing_vector;
		real_vector3d *gun_offset_vector;
		real_vector3d computed_facing;
		if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_panic || evaluation_context->evaluation_mode == _firing_point_evaluation_mode_cover)
		{
			estimate_mode = _unit_estimate_head_crouching;
			estimated_facing_vector = NULL;
			gun_offset_vector = NULL;
		}
		else if (evaluation_context->has_gun_offset_stand)
		{
			estimate_mode = _unit_estimate_gun_position;
			gun_offset_vector = &evaluation_context->gun_offset_stand;
			vector_from_points3d(&firing_position->definition->position, &evaluation_context->target_head_position, &computed_facing);
			if (normalize2d((real_vector2d *)&computed_facing) > 0.0f)
			{
				computed_facing.k = 0.0f;
				estimated_facing_vector = &computed_facing;
			}
			else
			{
				estimated_facing_vector = &actor->input.facing_vector;
			}
		}
		else
		{
			estimate_mode = _unit_estimate_head_standing;
			estimated_facing_vector = NULL;
			gun_offset_vector = NULL;
		}

		unit_estimate_position(actor->meta.unit_index, estimate_mode, &firing_position->definition->position, estimated_facing_vector, gun_offset_vector, &line_of_sight_origin_at_firing_position);

		switch (evaluation_context->evaluation_mode)
		{
		case _firing_point_evaluation_mode_panic:
		case _firing_point_evaluation_mode_cover:
		case _firing_point_evaluation_mode_uncover:
			line_of_sight_mode = _ai_line_of_sight_expand_source;
			break;
		}

		bool early_out;
		if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_cover || evaluation_context->evaluation_mode == _firing_point_evaluation_mode_panic)
		{
			early_out = false;
		}
		else
		{
			early_out = true;
		}

		firing_position->line_of_sight = ai_test_line_of_sight(
			&line_of_sight_origin_at_firing_position,
			firing_position->definition->cluster_index,
			&evaluation_context->target_line_of_sight_position,
			evaluation_context->target_cluster_index,
			line_of_sight_mode,
			true,
			evaluation_context->target_ignore_object_index,
			actor->input.vehicle_index != NONE,
			early_out);
	}
}

static void firing_position_pre_evaluate(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	pre_evaluator_table_entry const *evaluator = global_pre_evaluator_table;
	while (evaluator->evaluation_function)
	{
		if (evaluator->evaluation_mode_mask & FLAG(evaluation_context->evaluation_mode))
		{
			evaluator->evaluation_function(actor_index, evaluation_context, firing_position_count, firing_positions);
		}
		evaluator++;
	}
}

static bool firing_position_post_evaluate(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	post_evaluator_table_entry const *evaluator = global_post_evaluator_table;
	bool valid = true;
	while (valid && evaluator->evaluation_function)
	{
		if (evaluator->evaluation_mode_mask & FLAG(evaluation_context->evaluation_mode))
		{
			valid = evaluator->evaluation_function(actor_index, evaluation_context, firing_position);
		}
		evaluator++;
	}
	match_assert(THIS_FILE, 1486, firing_position->valid == valid);
	return valid;
}

static bool firing_positions_get_post_evaluation_bound(long actor_index, firing_position_evaluation_context *evaluation_context)
{
	post_evaluator_table_entry const *evaluator = global_post_evaluator_table;
	bool bounded = true;
	evaluation_context->post_evaluation_bound = 0.0f;
	while (bounded && evaluator->evaluation_function)
	{
		if (evaluator->evaluation_mode_mask & FLAG(evaluation_context->evaluation_mode))
		{
			bounded = evaluator->evaluation_function(actor_index, evaluation_context, NULL);
		}
		evaluator++;
	}
	return bounded;
}

static bool firing_position_compare(long index1, long index2, void *ignored)
{
	firing_position const *position1 = &global_temporary_sort_firing_position_array[index1];
	firing_position const *position2 = &global_temporary_sort_firing_position_array[index2];
	match_assert(THIS_FILE, 1521, global_temporary_sort_firing_position_array);
	match_assert(THIS_FILE, 1522, (index1 >= 0) && (index1 < global_temporary_sort_firing_position_count));
	match_assert(THIS_FILE, 1523, (index2 >= 0) && (index2 < global_temporary_sort_firing_position_count));

	if (position1->valid != position2->valid)
	{
		return (position1->valid ? -1 : 1) > 0;
	}
	if (position1->rejected != position2->rejected)
	{
		return (position1->rejected ? 1 : -1) > 0;
	}
	if (position1->evaluation > position2->evaluation)
	{
		return false;
	}
	else if (position1->evaluation < position2->evaluation)
	{
		return true;
	}
	return false;
}

static bool firing_position_forced_evaluation(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	firing_position->evaluation = 0.0f;
	firing_position->pre_evaluation = 0.0f;
	firing_position->valid = true;
	firing_position->rejected = false;

	firing_position_pre_evaluate(actor_index, evaluation_context, 1, firing_position);
#ifdef DEBUG
	if (firing_position->valid)
	{
		evaluation_context->debug_valid_count++;
	}
	if (!firing_position->rejected)
	{
		evaluation_context->debug_nonrejected_count++;
	}
#endif

	if (firing_position->valid)
	{
		if (evaluation_context->has_target)
		{
			firing_position_compute_line_of_sight(actor_index, evaluation_context, firing_position);
		}
		firing_position->pre_evaluation = firing_position->evaluation;
		firing_position->valid = firing_position_post_evaluate(actor_index, evaluation_context, firing_position);
#ifdef DEBUG
		evaluation_context->debug_post_eval_count++;
#endif
	}

	return firing_position->valid;
}

firing_position_ref actor_active_select_firing_position(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *best_firing_position, long *current_owner, path_state *area_path_state, bool *area_path_state_valid)
{
	actor_datum *actor = actor_get(actor_index);
	firing_position_ref new_firing_position_index = FP_REF_NONE;

	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) && actor->firing_positions.current_position_found_outside_range)
	{
		evaluation_context->allow_outside_range = false;
	}
	else
	{
		evaluation_context->allow_outside_range = true;
	}

	new_firing_position_index = actor_select_firing_position(actor_index, evaluation_context, best_firing_position, current_owner, area_path_state, area_path_state_valid);
	if (fp_ref_equals(new_firing_position_index, FP_REF_NONE) && !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) && actor->firing_positions.current_position_found_outside_range)
	{
		new_firing_position_index = actor->firing_positions.current_position_index;
		if (best_firing_position)
		{
			firing_position_definition *firing_position_definition = firing_position_ref_get_definition(new_firing_position_index);
			best_firing_position->definition = firing_position_definition;
			best_firing_position->original_index = new_firing_position_index;
			best_firing_position->line_of_sight = _ai_line_of_sight_clear;
			best_firing_position->path_distance_from_actor = REAL_MAX;
			best_firing_position->path_distance_to_target = REAL_MAX;
			best_firing_position->path_closest_approach_to_target = REAL_MAX;
			best_firing_position->path_direction_from_target = *global_zero_vector3d;
			best_firing_position->path_direction_from_actor = *global_zero_vector3d;
			if (evaluation_context->has_target)
			{
				best_firing_position->linear_distance_squared_to_target = distance_squared3d(&evaluation_context->target_point, &firing_position_definition->position);
			}
			else
			{
				best_firing_position->linear_distance_squared_to_target = 0.0f;
			}

			firing_position_forced_evaluation(actor_index, evaluation_context, best_firing_position);
		}
		*current_owner = NONE;
		*area_path_state_valid = false;
	}

	return new_firing_position_index;
}

void actor_set_up_evaluation_context(long actor_index, firing_position_evaluation_context *evaluation_context)
{
	actor_datum *actor = actor_get(actor_index);

	evaluation_context->maximum_allowable_range = actor->input.vehicle_driver_type == _actor_vehicle_driver_none ? 15.0f : 80.0f;
	if (evaluation_context->maximum_search_range == 0.0f)
	{
		evaluation_context->maximum_search_range = evaluation_context->maximum_allowable_range;
	}

	evaluation_context->find_path_distance_to_target = (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_pursue) |
		(evaluation_context->evaluation_mode == _firing_point_evaluation_mode_uncover);

	evaluation_context->has_target = false;
	if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_guard)
	{
		evaluation_context->has_target = false;
	}
	else if (evaluation_context->specific_target_enable)
	{
		evaluation_context->has_target = true;
		evaluation_context->target_point = evaluation_context->specific_target_point;
		evaluation_context->target_pathfinding_point = evaluation_context->specific_target_point;
		evaluation_context->target_pathfinding_sector_index = evaluation_context->specific_target_sector_index;
		evaluation_context->target_cluster_index = evaluation_context->specific_target_cluster_index;
		evaluation_context->target_current_distance = distance3d(&actor->input.position.body_position, &evaluation_context->target_point);
		evaluation_context->target_prop_index = NONE;
		evaluation_context->target_ignore_object_index = NONE;
		evaluation_context->target_danger_radius = 0.0f;
		unit_estimate_position(actor->meta.unit_index, _unit_estimate_head_standing, &evaluation_context->target_point, NULL, NULL, &evaluation_context->target_head_position);
		evaluation_context->target_line_of_sight_position = evaluation_context->target_head_position;
	}
	else
	{
		long prop_ref_index = actor->target.target_prop_index;
		if (prop_ref_index != NONE)
		{
			prop_ref_datum *prop_ref = PROP_REF_GET(prop_ref_index);
			if (evaluation_context->find_path_distance_to_target && prop_acknowledged(prop_ref))
			{
				prop_find_pathfinding_location(prop_ref_index);
			}

			prop_state *state = prop_state_get(prop_ref);
			evaluation_context->has_target = true;
			evaluation_context->target_point = state->body_position;
			evaluation_context->target_pathfinding_point = state->pathfinding_point;
			evaluation_context->target_pathfinding_surface_index = state->pathfinding_surface_index;
			evaluation_context->target_pathfinding_sector_index = state->pathfinding_sector_index;
			evaluation_context->target_cluster_index = state->body_location.cluster_index;
			evaluation_context->target_current_distance = prop_ref->distance;
			evaluation_context->target_prop_index = prop_ref_index;
			evaluation_context->target_head_position = state->head_position;
			evaluation_context->target_ignore_object_index = state->vehicle_index;

			real ai_danger_radius = 0.0f;
			unit_datum *unit = unit_try_and_get(prop_ref->object_index);
			if (unit)
			{
				unit_definition *unit_definition = unit_definition_get(unit->definition_index);
				ai_danger_radius = unit_definition->unit.ai_danger_radius;
			}
			evaluation_context->target_danger_radius = ai_danger_radius;

			prop_view *view = prop_view_get(prop_ref);
			evaluation_context->target_line_of_sight_position = state->head_position;

			if (prop_ref->status >= _prop_status_orphan && !evaluation_context->target_has_hint_vector)
			{
				match_assert(THIS_FILE, 2317, view);
				evaluation_context->target_has_hint_vector = true;
				evaluation_context->target_hint_vector = view->orphan_hint_vector;
			}

			evaluation_context->target_line_of_sight_optional = (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_guard || evaluation_context->evaluation_mode == _firing_point_evaluation_mode_avoid);
		}
	}

	{
		character_weapon_properties *weapon_props = actor_weapon_properties_get(actor_index);
		if (weapon_props && magnitude_squared3d(&weapon_props->gun_offset_stand) > 0.0001f)
		{
			evaluation_context->has_gun_offset_stand = true;
			evaluation_context->gun_offset_stand = weapon_props->gun_offset_stand;
		}
		else
		{
			evaluation_context->has_gun_offset_stand = false;
		}
	}

	if (actor->danger_zone.danger_type > _actor_danger_zone_none)
	{
		if (actor->danger_zone.noticed_danger &&
			actor->danger_zone.current_distance_from_actor < actor->danger_zone.bounding_sphere_radius + 3.0f)
		{
			evaluation_context->find_path_direction_from_actor = true;
		}
	}

	evaluation_context->flying = actor->state.flying;
	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		evaluation_context->directional_driving = true;
		evaluation_context->directional_driving_cannot_stop = true;
	}

	evaluation_context->attack_vector_count = 0;
	evaluation_context->friend_attack_vector_count = 0;
	evaluation_context->dangerous_enemy_attack_vector_count = 0;

	bool calculate_attack_vectors = false;
	if (actor->state.combat_status >= _actor_combat_status_definite)
	{
		if (actor->situation.area_friends > 0)
		{
			calculate_attack_vectors = true;
		}
	}

	switch (evaluation_context->evaluation_mode)
	{
	case _firing_point_evaluation_mode_fight:
	case _firing_point_evaluation_mode_cover:
	case _firing_point_evaluation_mode_uncover:
	case _firing_point_evaluation_mode_avoid:
		break;
	default:
		calculate_attack_vectors = false;
		break;
	}

	if (calculate_attack_vectors)
	{
		actor_prop_ref_iterator prop_it;
		prop_ref_datum *prop_ref;
		actor_prop_ref_iterator_new(&prop_it, actor_index);
		while (evaluation_context->attack_vector_count < MAXIMUM_FIRING_POSITION_ATTACK_VECTORS &&
			(prop_ref = actor_prop_ref_iterator_next(&prop_it)) != NULL)
		{
			prop_state *state = prop_state_get(prop_ref);
			prop_view *view = prop_view_get(prop_ref);
			prop_datum *base_prop = PROP_GET(prop_ref->prop_index);
			if (prop_acknowledged(prop_ref) && !state->dead)
			{
				if (!base_prop->enemy && (base_prop->player || state->vehicle_index == NONE))
				{
					real_vector3d attack_vector;
					if (actor_perception_friend_prop_is_attacking(actor_index, prop_it.index, &attack_vector))
					{
						evaluation_context->attack_vectors[evaluation_context->attack_vector_count].type = base_prop->player ? _firing_position_attack_vector_friend_player : _firing_position_attack_vector_friend;
						evaluation_context->attack_vectors[evaluation_context->attack_vector_count].point = state->body_position;
						evaluation_context->attack_vectors[evaluation_context->attack_vector_count].vector = attack_vector;
						evaluation_context->attack_vector_count++;
						evaluation_context->friend_attack_vector_count++;
					}
				}

				if (base_prop->enemy)
				{
					bool dangerous_enemy = false;
					if (view && view->unopposable_enemy)
					{
						if (base_prop->player)
						{
							dangerous_enemy = true;
						}
						else if (state->shooting)
						{
							dangerous_enemy = true;
						}
					}

					if (dangerous_enemy)
					{
						long unit_index = state->vehicle_index != NONE ? state->vehicle_index : prop_ref->object_index;
						evaluation_context->attack_vectors[evaluation_context->attack_vector_count].type = _firing_position_attack_vector_dangerous_enemy;
						evaluation_context->attack_vectors[evaluation_context->attack_vector_count].point = state->body_position;
						unit_get_aiming_vector(unit_index, &evaluation_context->attack_vectors[evaluation_context->attack_vector_count].vector);
						evaluation_context->attack_vector_count++;
						evaluation_context->dangerous_enemy_attack_vector_count++;
					}
				}
			}
		}
	}
}

short actor_get_available_firing_positions(long actor_index, firing_position *fp_array, long max_firing_positions, firing_position_evaluation_context *evaluation_context)
{
	actor_datum *actor = actor_get(actor_index);
	short total_count = 0;
	bool success = false;

	if (actor->meta.squad_index != NONE)
	{
		success = squad_get_available_firing_positions(actor_index, actor->meta.squad_index, fp_array, &total_count, max_firing_positions, evaluation_context);
	}

	return total_count;
}

bool squad_get_available_firing_positions(long actor_index, long squad_index, firing_position *fp_array, short *total_count, long max_firing_positions, firing_position_evaluation_context *evaluation_context)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	squad_datum *squad = DATUM_GET(squad_data, squad_index, squad_datum);

	if (squad->follow_target_unit_index != NONE)
	{
		if (squad->num_dynamic_areas >= 0)
		{
			result = true;
			for (short i = 0; i < squad->num_dynamic_areas; i++)
			{
				area_get_available_firing_positions(actor_index, actor, squad->current_areas[i].zone_index, squad->current_areas[i].area_index, fp_array, total_count, max_firing_positions, evaluation_context);
			}
		}
	}
	else if (squad_valid_orders(squad))
	{
		orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->orders_index, orders_definition);
		if (TEST_BIT(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE)
		{
			result = squad_get_available_firing_positions(actor_index, orders->follow_squad_index, fp_array, total_count, max_firing_positions, evaluation_context);
		}
		else
		{
			result = true;
			for (short i = 0; i < orders->area_set.count; i++)
			{
				orders_area_reference_definition *area_ref = TAG_BLOCK_GET_ELEMENT(&orders->area_set, i, orders_area_reference_definition);
				if (TEST_BIT(area_ref->flags, _order_area_search_bit) && !actor->state.searching)
				{
					continue;
				}
				area_get_available_firing_positions(actor_index, actor, area_ref->zone_index, area_ref->area_index, fp_array, total_count, max_firing_positions, evaluation_context);
			}
		}
	}
	else
	{
		squad_definition *squad_def = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_definition);
		short zone_index = squad_def->initial_zone_index;
		if (zone_index != NONE)
		{
			zone_definition *zone = zone_definition_get(zone_index);
			firing_position_ref fp_ref;
			fp_ref.source_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(zone_index);
			for (short i = 0; *total_count < max_firing_positions && i < zone->firing_points.count; i++)
			{
				fp_ref.firing_position_index = i;
				if (consider_firing_position(actor_index, actor, fp_ref, evaluation_context))
				{
					new_firing_position(fp_ref, &fp_array[*total_count]);
					*total_count = *total_count + 1;
				}
			}
		}
	}

	return result;
}

short area_get_available_firing_positions(long actor_index, actor_datum *actor, long zone_index, long area_index, firing_position *fp_array, short *total_count, long max_firing_positions, firing_position_evaluation_context *evaluation_context)
{
	if (zone_index != NONE && area_index != NONE)
	{
		zone_definition *zone_def = zone_definition_get(zone_index);
		area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone_def->areas, area_index, area_definition);
		firing_position_ref fp_ref;
		fp_ref.source_index = (short)zone_index;
		for (short fpindex = area->starting_index; *total_count < max_firing_positions && fpindex < area->starting_index + area->count; fpindex++)
		{
			fp_ref.firing_position_index = fpindex;
			if (consider_firing_position(actor_index, actor, fp_ref, evaluation_context))
			{
				new_firing_position(fp_ref, &fp_array[*total_count]);
				*total_count = *total_count + 1;
			}
		}
	}

	return *total_count;
}

bool consider_firing_position(long actor_index, actor_datum *actor, firing_position_ref fp_ref, firing_position_evaluation_context *evaluation_context)
{
	bool result = true;
	actor_datum *owner;
	firing_position_definition *fpoint;

	if (evaluation_context == NULL)
	{
		goto done;
	}

	fpoint = firing_position_ref_get_definition(fp_ref);
	if (!evaluation_context->flying && fpoint->sector_index == NONE)
	{
		result = false;
	}
	else
	{
		owner = firing_position_get_owner(fp_ref);
		if (owner != actor && owner != NULL)
		{
			if (owner->meta.team_index == actor->meta.team_index)
			{
				if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_guard && evaluation_context->influence_point_count < MAXIMUM_FIRING_POSITION_INFLUENCE_POINTS)
				{
					evaluation_context->influence_point[evaluation_context->influence_point_count].point = fpoint->position;
					evaluation_context->influence_point[evaluation_context->influence_point_count].radius = 4.0f;
					evaluation_context->influence_point_count++;
					result = false;
				}
				else
				{
					real distance_to_owner = distance3d(&owner->input.position.body_position, &fpoint->position);
					real distance_to_actor = distance3d(&actor->input.position.body_position, &fpoint->position);
					if (distance_to_owner < 1.0f || distance_to_owner < 2.0f * distance_to_actor)
					{
						result = false;
					}
				}
			}
		}
	}

done:
	return result;
}

void new_firing_position(firing_position_ref fp_index, firing_position *new_fp)
{
	firing_position_definition *fpoint = firing_position_ref_get_definition(fp_index);
	new_fp->definition = fpoint;
	new_fp->original_index = fp_index;
	new_fp->line_of_sight = _ai_line_of_sight_clear;
	new_fp->path_distance_from_actor = REAL_MAX;
	new_fp->path_direction_from_actor = *global_zero_vector3d;
	new_fp->path_distance_to_target = REAL_MAX;
	new_fp->path_closest_approach_to_target = REAL_MAX;
	new_fp->path_direction_from_target = *global_zero_vector3d;
	new_fp->linear_distance_squared_to_target = 0.0f;
	new_fp->pre_evaluation = 0.0f;
	new_fp->evaluation = 0.0f;
	new_fp->valid = true;
	new_fp->rejected = false;
}

bool firing_position_valid(long actor_index, firing_position_ref firing_position_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.squad_index != NONE)
	{
		squad_area_iterator iterator;
		squad_area_iterator_new(&iterator, (short)actor->meta.squad_index, actor->state.searching);
		while (squad_area_iterator_next(&iterator) != NONE)
		{
			result = area_valid_firing_positions(iterator.zone_index, iterator.area_index, firing_position_index);
			if (result)
			{
				break;
			}
		}
	}
	return result;
}

bool area_valid_firing_positions(short zone_index, short area_index, firing_position_ref firing_position_index)
{
	bool result = false;
	if (zone_index != NONE && area_index != NONE && zone_index == firing_position_index.source_index)
	{
		zone_definition *zone = zone_definition_get(zone_index);
		area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
		result = (firing_position_index.firing_position_index >= area->starting_index &&
			firing_position_index.firing_position_index < area->starting_index + area->count);
	}
	return result;
}

firing_position_ref actor_change_firing_position(long actor_index, firing_position_ref firing_position_index, long previous_owner, path_state *cached_path_state, bool cached_path_available)
{
	actor_datum *actor = actor_get(actor_index);

	if (fp_ref_equals(firing_position_index, FP_REF_NONE))
	{
		actor_move_halt(actor_index);
		actor_set_current_firing_position(actor_index, FP_REF_NONE);
	}
	else
	{
		if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) && !fp_ref_equals(actor->firing_positions.current_position_index, firing_position_index))
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, true);
		}

		if (previous_owner != NONE)
		{
			match_assert(THIS_FILE, 2880, actor_index != previous_owner);
			actor_move_halt(previous_owner);
			actor_set_current_firing_position(previous_owner, FP_REF_NONE);
		}

		if (!fp_ref_equals(actor->firing_positions.current_position_index, firing_position_index))
		{
			actor_set_current_firing_position(actor_index, firing_position_index);
			actor->firing_positions.current_position_found_outside_range = !cached_path_available;
			actor->firing_positions.moved_away_from_firing_position = false;
		}

		if (!actor_move_to_firing_position(actor_index, firing_position_index, cached_path_available ? cached_path_state : NULL, false))
		{
			actor_set_current_firing_position(actor_index, FP_REF_NONE);
		}
	}

	return actor->firing_positions.current_position_index;
}

void actor_clear_discarded_firing_positions(long actor_index, bool clear_temporary_only)
{
	actor_datum *actor = actor_get(actor_index);
	short index;
	if (!clear_temporary_only)
	{
		actor->firing_positions.current_discarded_firing_positions_entry = NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR - 1;
	}
	for (index = 0; index < NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR; index++)
	{
		if (!clear_temporary_only || actor->firing_positions.discarded_firing_positions[index].temporary)
		{
			actor->firing_positions.discarded_firing_positions[index].index = FP_REF_NONE;
		}
	}
}

void actor_discard_firing_position(long actor_index, firing_position_ref firing_position_index, bool temporary)
{
	if (!fp_ref_equals(firing_position_index, FP_REF_NONE))
	{
		actor_datum *actor = actor_get(actor_index);
		actor_discarded_firing_position *discarded_list = actor->firing_positions.discarded_firing_positions;
		bool valid = true;

		for (short discarded_index = 0; discarded_index < NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR; discarded_index++)
		{
			if (fp_ref_equals(firing_position_index, discarded_list[discarded_index].index))
			{
				valid = false;
				if (!temporary)
				{
					discarded_list[discarded_index].temporary = false;
				}
			}
		}

		if (valid)
		{
			actor->firing_positions.current_discarded_firing_positions_entry = (short)((actor->firing_positions.current_discarded_firing_positions_entry + 1) % NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR);
			discarded_list[actor->firing_positions.current_discarded_firing_positions_entry].temporary = temporary;
			discarded_list[actor->firing_positions.current_discarded_firing_positions_entry].index = firing_position_index;
		}
	}
}

bool actor_firing_position_discarded(long actor_index, firing_position_ref firing_position_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool discarded = false;

	if (!fp_ref_equals(firing_position_index, FP_REF_NONE))
	{
		for (short index = 0; index < NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR; index++)
		{
			if (fp_ref_equals(firing_position_index, actor->firing_positions.discarded_firing_positions[index].index))
			{
				discarded = true;
				break;
			}
		}
	}

	return discarded;
}

void actor_set_current_firing_position(long actor_index, firing_position_ref fpindex)
{
	actor_datum *actor = actor_get(actor_index);
	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		firing_position_definition *old_position = firing_position_ref_get_definition(actor->firing_positions.current_position_index);
		old_position->owner_actor_index = NONE;
	}

	if (!fp_ref_equals(fpindex, FP_REF_NONE))
	{
		firing_position_definition *new_position = firing_position_ref_get_definition(fpindex);
		if (new_position->owner_actor_index != NONE)
		{
			actor_datum *prev_owner = actor_get(new_position->owner_actor_index);
			prev_owner->firing_positions.current_position_index = FP_REF_NONE;
		}
		new_position->owner_actor_index = actor_index;
	}

	actor->firing_positions.current_position_index = fpindex;
}

actor_datum *firing_position_get_owner(firing_position_ref fp_ref)
{
	firing_position_definition *fpoint = firing_position_ref_get_definition(fp_ref);
	long owner_actor_index = fpoint->owner_actor_index;
	if (owner_actor_index != NONE)
	{
		actor_datum *actor = actor_try_and_get(owner_actor_index);
		if (actor && fp_ref_equals(actor->firing_positions.current_position_index, fp_ref))
		{
			return actor;
		}
		fpoint->owner_actor_index = NONE;
		return NULL;
	}
	return NULL;
}

firing_position_definition *firing_position_ref_get_definition(firing_position_ref ref)
{
	zone_definition *zone_def = zone_definition_get(ref.source_index);
	return TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, ref.firing_position_index, firing_position_definition);
}

bool null_firing_position_ref(firing_position_ref ref)
{
	return ref.firing_position_index == NONE || ref.source_index == NONE;
}
