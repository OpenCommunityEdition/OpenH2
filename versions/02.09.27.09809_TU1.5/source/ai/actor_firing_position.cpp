/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_orders.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/path_flying.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_analysis.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: report a bad area through the native shell. */
#include <stdexcept>
#endif
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\actor_firing_position.cpp"

/* ---------- macros */

#define FIRING_POSITION_REF_KEY(ref) ((long const *)(*(long const *)&(ref)))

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
#ifdef DEBUG
static void firing_position_store_evaluation_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, real evaluation, short evaluation_identifier);
#else
#define firing_position_store_evaluation_debug(evaluation_context, firing_position, value, evaluation_identifier) ((firing_position)->evaluation += (value))
#endif
static bool firing_position_reject_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, short evaluation_identifier);
static void pre_evaluator_cornering(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_hint_plane(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_panic(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_guard(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_postsearch(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_hide(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static void pre_evaluator_combatmove(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static bool post_evaluator_flying(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool post_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool post_evaluator_hide(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool post_evaluator_vehicle_cover(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool post_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool post_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
void path_distance_to_target_flying_point(firing_position *firing_position, firing_position_evaluation_context *evaluation_context);
firing_position_ref actor_select_firing_position_internal(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *fp_array, short num_firing_positions, firing_position *best_firing_position, long *current_owner, path_state *area_path_state, bool *area_path_state_valid);
static void firing_position_compute_line_of_sight(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static void firing_position_pre_evaluate(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions);
static bool firing_position_post_evaluate(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
static bool firing_positions_get_post_evaluation_bound(long actor_index, firing_position_evaluation_context *evaluation_context);
static bool firing_position_compare(long index1, long index2, void *ignored);
static bool firing_position_forced_evaluation(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position);
bool consider_firing_position(long actor_index, actor_datum *actor, firing_position_ref fp_ref, firing_position_evaluation_context *evaluation_context);
bool new_firing_position(firing_position_ref fp_index, firing_position *new_fp);
bool area_valid_firing_positions(short zone_index, short area_index, firing_position_ref firing_position_index);
bool actor_mark_examined_pursuit_position(long actor_index, firing_position_ref position_index, long last_perceived_time);
bool actor_pursuit_position_already_examined(long actor_index, firing_position_ref firing_position_index, long last_perceived_time, short *actor_count, long *position_last_examined_time);
long firing_position_get_owner(firing_position_ref fp_ref);
void actor_set_up_evaluation_context(long actor_index, firing_position_evaluation_context *evaluation_context);
bool squad_get_available_firing_positions(long actor_index, long squad_index, firing_position *fp_array, short *total_count, long max_firing_positions, firing_position_evaluation_context *evaluation_context);
short area_get_available_firing_positions(long actor_index, long zone_index, long area_index, firing_position *fp_array, short *total_count, long max_firing_positions, firing_position_evaluation_context *evaluation_context, short area_type);

/* ---------- globals */

firing_position_ref FP_REF_NONE = { NONE, NONE };
short global_temporary_sort_firing_position_count;
firing_position const *global_temporary_sort_firing_position_array;

static pre_evaluator_table_entry const global_pre_evaluator_table[] =
{
	{ -1, pre_evaluator_global },
	{ FLAG(_firing_point_evaluation_mode_fight), pre_evaluator_attack },
	{ FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_cover) | FLAG(_firing_point_evaluation_mode_uncover) | FLAG(_firing_point_evaluation_mode_avoid), pre_evaluator_combatmove },
	{ FLAG(_firing_point_evaluation_mode_fight), pre_evaluator_hint_plane },
	{ FLAG(_firing_point_evaluation_mode_guard), pre_evaluator_guard },
	{ FLAG(_firing_point_evaluation_mode_postsearch), pre_evaluator_postsearch },
	{ FLAG(_firing_point_evaluation_mode_panic) | FLAG(_firing_point_evaluation_mode_vehicle_cover), pre_evaluator_panic },
	{ FLAG(_firing_point_evaluation_mode_pursue), pre_evaluator_pursuit },
	{ FLAG(_firing_point_evaluation_mode_uncover), pre_evaluator_uncover },
	{ FLAG(_firing_point_evaluation_mode_panic) | FLAG(_firing_point_evaluation_mode_cover), pre_evaluator_hide },
	{ FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_cover) | FLAG(_firing_point_evaluation_mode_uncover), pre_evaluator_cornering },
	{ 0, NULL }
};

static post_evaluator_table_entry const global_post_evaluator_table[] =
{
	{ FLAG(_firing_point_evaluation_mode_fight) | FLAG(_firing_point_evaluation_mode_avoid), post_evaluator_attack },
	{ FLAG(_firing_point_evaluation_mode_uncover), post_evaluator_uncover },
	{ FLAG(_firing_point_evaluation_mode_panic) | FLAG(_firing_point_evaluation_mode_cover), post_evaluator_hide },
	{ FLAG(_firing_point_evaluation_mode_pursue), post_evaluator_pursuit },
	{ FLAG(_firing_point_evaluation_mode_vehicle_cover), post_evaluator_vehicle_cover },
	{ -1, post_evaluator_flying },
	{ 0, NULL }
};

static real const k_firing_position_corner_ray_distance = 0.35f;

static profile_section ai_firing_position_get_available = { "ai_firing_position_get_available", NONE, true };
static profile_section ai_firing_position_post_eval = { "ai_firing_position_post_eval", NONE, true };
static profile_section ai_firing_position_line_of_sight = { "ai_firing_position_line_of_sight", NONE, true };
static profile_section ai_firing_position_pre_eval = { "ai_firing_position_pre_eval", NONE, true };
static profile_section ai_firing_position_dist_to_fp_pf = { "ai_firing_position_dist_to_fp_pf", NONE, true };
static profile_section ai_firing_position_dist_to_fp = { "ai_firing_position_dist_to_fp", NONE, true };
static profile_section ai_firing_position_dist_to_target_pf = { "ai_firing_position_dist_to_target_pf", NONE, true };
static profile_section ai_firing_position_dist_to_target = { "ai_firing_position_dist_to_target", NONE, true };
static profile_section ai_general_firing_position_select = { "ai_general_firing_position_select", NONE, true };
static profile_section ai_firing_position_get_owner = { "ai_firing_position_get_owner", NONE, true };

/* ---------- code */

#ifdef OPENH2_NATIVE
/* port: an empty area can have no starting index. */
static void area_check_firing_positions(zone_definition const *zone, long index)
{
	if (!VALID_INDEX(index, zone->areas.count))
		throw std::runtime_error("Invalid AI area");

	area_definition const *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, index, area_definition const);
	if (area->count < 0 || (area->count && (area->starting_index < 0 ||
		area->count > zone->firing_points.count - area->starting_index)))
		throw std::runtime_error("Invalid AI firing positions");
}
#endif

unsigned long firing_position_ref_hash_function(void const *key)
{
	firing_position_ref fp_ref = *(firing_position_ref const *)&key;
	unsigned long result = fp_ref.firing_position_index & 0xff;
	result <<= 2;
	return result;
}

bool firing_position_ref_hash_compare(void const *key1, void const *key2)
{
	return key1 == key2;
}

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

		if (evaluation_context->avoid_danger_zones)
		{
			match_assert(THIS_FILE, 275, (actor->danger_zone.danger_type > _actor_danger_zone_none) && prop_acknowledged(prop_ref_get(actor->danger_zone.pref_index)));

			real_vector3d danger_vector;
			vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);

			if (distance_squared3d(&actor->danger_zone.bounding_sphere_center, &firing_position->world_position) < SQR(actor->danger_zone.bounding_sphere_radius + 2.5f))
			{
				real distance_squared;
				if (magnitude3d(&danger_vector) > 0.0f)
				{
					distance_squared = point_to_line_distance_squared3d(&firing_position->world_position, &actor->danger_zone.position, &danger_vector);
				}
				else
				{
					/* an original bug: this distance is not squared, unlike the one above and the limits below */
					distance_squared = distance3d(&firing_position->world_position, &actor->danger_zone.position);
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
			real closest_avoid_ratio = 1.0f;
			short itr;
			for (itr = 0; itr < evaluation_context->influence_point_count; itr++)
			{
				real dist_sq = distance_squared3d(&firing_position->world_position, &evaluation_context->influence_point[itr].point);
				real ratio = k_real_max;
				if (evaluation_context->influence_point[itr].radius > 0.0)
				{
					ratio = dist_sq / SQR(evaluation_context->influence_point[itr].radius);
				}
				if (ratio < closest_avoid_ratio)
				{
					closest_avoid_ratio = ratio;
				}
			}

			{
				real evaluation = 10.0f;
				if (closest_avoid_ratio < 1.0f)
				{
					evaluation = square_root(closest_avoid_ratio) * 10.0f;
				}
				firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_point_avoidance);
			}
		}
	}

	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (!firing_position->valid)
		{
			continue;
		}

		if (evaluation_context->flag_prefs_valid)
		{
			if ((evaluation_context->flag_prefs & firing_position->definition->flags) == firing_position->definition->flags)
			{
				real evaluation = 4.0f;
				firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_flag_preferences);
			}
		}

		if (firing_position->goal_area && actor->input.root_vehicle_index == NONE)
		{
			real preference = 4.0f;
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_goal_preferences);
		}
	}

	if (evaluation_context->directional_driving)
	{
		object_datum *object;
		if (actor->input.root_vehicle_index != NONE)
		{
			object = object_get(actor->input.root_vehicle_index);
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
				vector_from_points3d(&object_position, &firing_position->world_position, &vector_to_point);
				real dist_sq = magnitude_squared3d(&vector_to_point);
				if (!realcmp(dist_sq, 0.0f) && dist_sq < 900.0f)
				{
					real dot = dot_product3d(&vector_to_point, &object->object.forward) / square_root(dist_sq);
					if ((evaluation_context->directional_driving_cannot_stop || magnitude_squared3d(&object->object.translational_velocity) > 6.25f) &&
						dist_sq < 64.0f && dot < 0.70710677f)
					{
						if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_directional_driving))
						{
							firing_position->valid = false;
							continue;
						}
					}

					real directional_bonus;
					if (evaluation_context->directional_weight > 0.0f)
					{
						directional_bonus = evaluation_context->directional_weight / 2.0f;
					}
					else
					{
						directional_bonus = 5.0f;
					}

					real evaluation = directional_bonus;
					if (dot < 0.0f)
					{
						evaluation -= (dot - 0.0f) * directional_bonus / -1.0f;
					}
					else if (dot > 0.8660254f)
					{
						evaluation += (dot - 0.8660254f) * directional_bonus / (1.0f - 0.8660254f);
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_directional_driving);
				}
			}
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

#ifdef DEBUG
static void firing_position_store_evaluation_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, real evaluation, short evaluation_identifier)
{
	match_assert(THIS_FILE, 200, (evaluation >= -0.01f) && (evaluation < 1e+03f));
	firing_position->evaluation += evaluation;
}
#endif

static bool firing_position_reject_debug(firing_position_evaluation_context *evaluation_context, firing_position *firing_position, short evaluation_identifier)
{
	firing_position->rejected = true;
	return !evaluation_context->allow_rejected_positions;
}

static void pre_evaluator_cornering(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	if (evaluation_context->find_direction_from_target)
	{
		short index;
		firing_position *firing_position;
		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid && TEST_BIT(firing_position->definition->flags, _firing_position_wall_lean_bit))
			{
				bool valid = false;
				char cornering_type;
				real_point3d corner_point;
				real_vector3d corner_normal;

				if (FIRING_POSITION_REF_STATIC(firing_position->original_index))
				{
					pathfinding_data *pf_data = global_pathfinding_data_get();
					if (pf_data)
					{
						real_vector3d direction_to_target;
						scale_vector3d(&firing_position->direction_from_target, -1.0f, &direction_to_target);
						path_collision_result collision;
						if (pathfinding_test_ray2d(pf_data, &firing_position->definition->position.point, firing_position->definition->sector_index, NONE, &direction_to_target, k_firing_position_corner_ray_distance, &collision) &&
							collision.collision &&
							collision.link_index != UNSIGNED_SHORT_MAX)
						{
							sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, collision.link_index, sector_link);
							if (TEST_BIT(link->flags, _sector_link_leanable_wall))
							{
								if (runtime_cornering_get_info(pf_data, collision.link_index, &firing_position->definition->position, firing_position->definition->sector_index, &direction_to_target, &corner_point, &corner_normal, &cornering_type))
								{
									valid = true;
								}
							}
						}
					}
				}
				else
				{
					match_assert(THIS_FILE, 581, FIRING_POSITION_REF_DYNAMIC(firing_position->original_index));
					if (evaluation_context->corner_markers)
					{
						short marker_index = firing_position->original_index.firing_position_index;
						corner_normal = evaluation_context->corner_markers[marker_index].matrix.up;
						real dot = dot_product3d(&corner_normal, &firing_position->direction_from_target);
						if (dot > 0.70710677f)
						{
							if (ai_reference_frame_inverse_transform_point(firing_position->definition->position.reference_frame, &evaluation_context->corner_markers[marker_index].matrix.position, &corner_point) &&
								ai_reference_frame_inverse_transform_vector(firing_position->definition->position.reference_frame, &corner_normal, &corner_normal))
							{
								cornering_type = (char)firing_position->cornering_type;
								valid = true;
							}
						}
						else
						{
							firing_position->cornering_type = _action_corner_none;
						}
					}
				}

				if (valid && cornering_type != _action_corner_none)
				{
					real evaluation = 4.0f;
					firing_position->cornering_type = cornering_type;
					firing_position->marker_point = corner_point;
					firing_position->marker_alignment = corner_normal;
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_wall_leanable);

					if (FIRING_POSITION_REF_STATIC(firing_position->original_index) &&
						evaluation_context->has_target &&
						(evaluation_context->evaluation_mode == _firing_point_evaluation_mode_fight ||
						 evaluation_context->evaluation_mode == _firing_point_evaluation_mode_uncover) &&
						(cornering_type == _action_corner_left || cornering_type == _action_corner_right))
					{
						real_point3d test_point;
						runtime_cornering_get_test_point(&corner_point, &corner_normal, NONE, cornering_type, true, &test_point, NULL);
						ai_reference_frame_transform_point(firing_position->definition->position.reference_frame, &test_point, &firing_position->world_position);
					}
				}
			}
		}
	}
}

static void pre_evaluator_uncover(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	match_vassert(THIS_FILE, 669, evaluation_context->attractor_enable, "AI ERROR: Attractor must be enabled when running uncover firing position selection");

	short index;
	firing_position *firing_position;
	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			if ((real)evaluation_context->target_distance_min > firing_position->path_distance_to_target ||
				(real)evaluation_context->target_distance_min > firing_position->path_closest_approach_to_target)
			{
				continue;
			}

			real preference = 0.0f;
			if ((real)evaluation_context->target_distance_max <= 0.0f ||
				firing_position->path_distance_to_target < (real)evaluation_context->target_distance_max)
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
}

static void pre_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	short index;
	firing_position *firing_position;
	long pref_index = NONE;
	short last_zone_index = NONE;
	short last_area_index = NONE;
	bool last_discarded = false;
	bool test_direction = false;
	bool test_path_direction = false;

	if (evaluation_context->target_has_hint_vector && magnitude_squared3d(&evaluation_context->target_hint_vector) > 0.0f)
	{
		test_direction = evaluation_context->find_direction_from_target;
		test_path_direction = evaluation_context->find_path_direction_from_target;
	}

	if (evaluation_context->evaluation_data.pursue.orphan_prop_valid)
	{
		pref_index = evaluation_context->evaluation_data.pursue.orphan_prop_index;
	}

	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (pref_index != NONE)
		{
			if (FIRING_POSITION_REF_STATIC(firing_position->original_index))
			{
				short zone_index = firing_position->original_index.source_index;
				short area_index = firing_position_get_area(firing_position->original_index);
				if (zone_index != last_zone_index || area_index != last_area_index)
				{
					last_discarded = pursuit_area_discarded(PROP_REF_GET(pref_index)->prop_index, zone_index, area_index);
					last_zone_index = zone_index;
					last_area_index = area_index;
				}
				if (last_discarded)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_pursuit_area_discarded))
					{
						firing_position->valid = false;
						continue;
					}
				}
			}
			else
			{
				if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_pursuit_area_discarded))
				{
					firing_position->valid = false;
					continue;
				}
			}
		}

		if (firing_position->valid)
		{
			real evaluation = 5.0f;
			if (evaluation_context->evaluation_data.pursue.friendly_pursuit)
			{
				evaluation = 1.0f;
			}

			if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range / 2.0f)
			{
			}
			else if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
			{
				evaluation = ((evaluation_context->maximum_allowable_range - firing_position->path_distance_from_actor) * evaluation * (1.0f / (evaluation_context->maximum_allowable_range / 2.0f)));
			}
			else
			{
				evaluation = 0.0f;
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_pursuit_walkdistance);

			if (evaluation_context->has_target)
			{
				real const maximum_target_distance = 20.0f;
				if (firing_position->path_distance_to_target < maximum_target_distance)
				{
					real preference = (maximum_target_distance - firing_position->path_distance_to_target) * 5.0f / maximum_target_distance;
					firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_targetdistance);
				}
				else if (evaluation_context->evaluation_data.pursue.friendly_pursuit)
				{
					/* a friend may be far away, that only gives no bonus */
				}
				else
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_pursuit))
					{
						firing_position->valid = false;
						continue;
					}
				}

				if (test_path_direction)
				{
					real direction_dot = dot_product3d(&firing_position->path_direction_from_target, &evaluation_context->target_hint_vector);
					real preference = 0.0f;
					if (direction_dot < 0.0f)
					{
						if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_pursuit))
						{
							firing_position->valid = false;
							continue;
						}
					}
					else
					{
						direction_dot /= 0.70710677f;
						preference = 15.0f * (direction_dot < 0.0f ? 0.0f : direction_dot);
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_targethint);
				}

				if (test_direction)
				{
					real direction_dot = dot_product3d(&firing_position->direction_from_target, &evaluation_context->target_hint_vector);
					if (direction_dot < 0.0f)
					{
						if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_pursuit))
						{
							firing_position->valid = false;
							continue;
						}
					}
					else
					{
						direction_dot /= 0.70710677f;
						real preference = 15.0f * (direction_dot < 0.0f ? 0.0f : direction_dot);
						firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_targethint);
					}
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
			real preference = 0.0f;
			if (firing_position->path_distance_from_actor < evaluation_context->evaluation_data.panic.panic_minimum_distance)
			{
				preference = 0.0f;
			}
			else if (firing_position->path_distance_from_actor < 2.0f * evaluation_context->evaluation_data.panic.panic_minimum_distance)
			{
				preference = (firing_position->path_distance_from_actor - evaluation_context->evaluation_data.panic.panic_minimum_distance) * 8.0f / evaluation_context->evaluation_data.panic.panic_minimum_distance;
			}
			else if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
			{
				preference = (evaluation_context->maximum_allowable_range - firing_position->path_distance_from_actor) * 8.0f / (evaluation_context->maximum_allowable_range - 2.0f * evaluation_context->evaluation_data.panic.panic_minimum_distance);
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_panic_walkdistance);

			if (evaluation_context->has_target)
			{
				real target_preference;
				if (firing_position->linear_distance_squared_to_target < SQR(evaluation_context->evaluation_data.panic.panic_minimum_target_distance))
				{
					target_preference = 0.0f;
				}
				else if (firing_position->linear_distance_squared_to_target < SQR(evaluation_context->evaluation_data.panic.panic_ideal_target_distance))
				{
					real linear_distance = square_root(firing_position->linear_distance_squared_to_target);
					target_preference = (linear_distance - evaluation_context->evaluation_data.panic.panic_minimum_target_distance) * 10.0f / (evaluation_context->evaluation_data.panic.panic_ideal_target_distance - evaluation_context->evaluation_data.panic.panic_minimum_target_distance);
				}
				else
				{
					target_preference = 10.0f;
				}
				firing_position_store_evaluation_debug(evaluation_context, firing_position, target_preference, _evaluator_panic_targetdistance);
			}
		}
	}
}

static void pre_evaluator_guard(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	short index;
	firing_position *firing_position;

	if (evaluation_context->maximum_allowable_range > 0.0f)
	{
		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid)
			{
				real preference = 0.0f;
				preference = 8.0f * (1.0f - (firing_position->path_distance_from_actor / evaluation_context->maximum_allowable_range));
				preference = preference < 0.0f ? 0.0f : preference;
				firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_guard_walkdistance);
			}
		}
	}

	if (evaluation_context->guard_area_valid)
	{
		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid)
			{
				bool found = (FIRING_POSITION_REF_STATIC(firing_position->original_index) &&
					firing_position->original_index.source_index == evaluation_context->guard_zone_index &&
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

static void pre_evaluator_postsearch(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	short index;
	firing_position *firing_position;
	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			real preference = 0.0f;
			preference = 8.0f * (1.0f - (firing_position->path_distance_to_target / 20.0f));
			preference = preference < 0.0f ? 0.0f : preference;
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_guard_walkdistance);
		}
	}
}

static void pre_evaluator_hide(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	if (evaluation_context->has_target && evaluation_context->target_current_distance > 0.0f)
	{
		match_vassert(THIS_FILE, 1042, evaluation_context->attractor_enable, "AI ERROR: Attractor must be specified when choosing firing positions in hide mode!");

		short index;
		firing_position *firing_position;
		for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid)
			{
				real distance_ratio;
				if (firing_position->path_closest_approach_to_target < k_real_max)
				{
					distance_ratio = firing_position->path_closest_approach_to_target / (0.8f * evaluation_context->target_current_distance);
				}
				else
				{
					distance_ratio = 1.0f;
				}

				if (distance_ratio < 0.5f)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_panic_closetotarget))
					{
						firing_position->valid = false;
						continue;
					}
				}

				real hide_evaluation = 8.0f * PIN(distance_ratio, 0.0f, 1.0f);
				firing_position_store_evaluation_debug(evaluation_context, firing_position, hide_evaluation, _evaluator_panic_closetotarget);
			}
		}
	}
}

static void pre_evaluator_attack(long actor_index, firing_position_evaluation_context *evaluation_context, short firing_position_count, firing_position *firing_positions)
{
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
	weapon_definition *weapon_definition = actor_get_weapon_definition(actor_index);

	if (!weapon_properties)
	{
		actor_datum *actor = actor_get(actor_index);
		if (actor->input.root_vehicle_index != NONE)
		{
			c_multi_unit_passenger_iterator iterator;
			iterator.begin(actor->input.root_vehicle_index);
			while (iterator.next())
			{
				unit_datum *passenger = unit_get(iterator.m_passenger_unit_index);
				if (passenger->object.object_identifier.get_type() == _object_type_biped)
				{
					long weapon_index = biped_get_current_weapon(iterator.m_passenger_unit_index);
					if (weapon_index != NONE)
					{
						weapon_datum *weapon = weapon_get(weapon_index);
						long passenger_weapon_tag_index = weapon->definition_index;
						long weapon_actor_index = passenger->unit.actor_index != NONE ? passenger->unit.actor_index : actor_index;
						character_weapon_properties *passenger_weapon_properties = character_weapon_properties_get(weapon_actor_index, passenger_weapon_tag_index);
						if (passenger_weapon_properties && (!weapon_properties || weapon_properties->maximum_firing_range > passenger_weapon_properties->maximum_firing_range))
						{
							weapon_properties = passenger_weapon_properties;
							weapon_definition = weapon_definition_get(passenger_weapon_tag_index);
						}
					}
				}
			}
		}
	}

	if (!weapon_properties)
	{
		return;
	}

	style_definition *style = actor_get_style(actor_index);
	real max_range = weapon_properties->normal_combat_range_upper_bound;
	real min_range = weapon_properties->normal_combat_range_lower_bound;
	if (style)
	{
		short attitude = style_get_weapon_attitude(style);
		switch (attitude)
		{
		case _style_attitude_timid:
			max_range = weapon_properties->timid_combat_range_upper_bound;
			min_range = weapon_properties->timid_combat_range_lower_bound;
			break;
		case _style_attitude_aggressive:
			max_range = weapon_properties->aggressive_combat_range_upper_bound;
			min_range = weapon_properties->aggressive_combat_range_lower_bound;
			break;
		}
	}

	short index;
	firing_position *firing_position;
	for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			if (evaluation_context->has_target)
			{
				real distance = square_root(firing_position->linear_distance_squared_to_target);
				if (weapon_properties->maximum_firing_range > 0.0f)
				{
					real evaluation;
					if (distance < 0.8f * weapon_properties->maximum_firing_range)
					{
						evaluation = 10.0f;
					}
					else
					{
						evaluation = 10.0f * (0.8f * weapon_properties->maximum_firing_range) / distance;
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_attack_weaponrange);
				}

				if (max_range > 0.0f && distance < max_range)
				{
					min_range = MAX(min_range, evaluation_context->target_danger_radius);
					real avoidance = max_range - distance;
					if (min_range > 0.0f)
					{
						avoidance = MIN(avoidance, (distance - min_range));
					}

					real evaluation = 0.0f;
					if (avoidance > 2.0f)
					{
						evaluation = 10.0f;
					}
					else if (avoidance > 0.0f)
					{
						evaluation = 10.0f * (avoidance / 2.0f);
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_attack_idealrange);
				}

				if (firing_position->definition->position.reference_frame == evaluation_context->target_pathfinding_point.reference_frame)
				{
					real evaluation = 20.0f;
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_attack_same_frame_of_reference);
				}
			}

			if (evaluation_context->dangerous_enemy_attack_vector_count > 0)
			{
				real closest_attack_vector_dist_sq = k_real_max;
				for (short vector_index = 0; vector_index < evaluation_context->attack_vector_count; vector_index++)
				{
					if (evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_dangerous_enemy)
					{
						match_assert_valid_real_normal3d(THIS_FILE, 1235, &evaluation_context->attack_vectors[vector_index].vector);

						real_vector3d vector_to_firing_position;
						vector_from_points3d(&evaluation_context->attack_vectors[vector_index].point, &firing_position->world_position, &vector_to_firing_position);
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
	actor_datum *actor = actor_get(actor_index);
	bool near_friend_handled = false;

	if (evaluation_context->directional_driving)
	{
		return;
	}

	real walk_weight = 12.0f;
	if (evaluation_context->has_target)
	{
		character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
		if (weapon_properties)
		{
			if (evaluation_context->target_current_distance > 1.5f * weapon_properties->maximum_firing_range)
			{
				walk_weight = 0.0f;
			}
			else if (evaluation_context->target_current_distance > weapon_properties->maximum_firing_range)
			{
				walk_weight *= 1.0f - (evaluation_context->target_current_distance - weapon_properties->maximum_firing_range) / 0.5f * weapon_properties->maximum_firing_range;
			}
		}
		walk_weight = walk_weight > 4.0f ? walk_weight : 4.0f;
	}

	if (walk_weight > 0.0f)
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
					real evaluation = walk_weight * (1.0f - distance_ratio < 0.0f ? 0.0f : 1.0f - distance_ratio);
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_combatmove_walkdistance);
				}
			}
		}
	}

	if (actor->meta.squad_index != NONE)
	{
		squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
		orders_definition *orders = squad_get_orders(squad);
		if (orders &&
			(TEST_BIT(orders->flags, _order_follow_player) ||
				(TEST_BIT(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE)) &&
			squad->follow_target_unit_index != NONE)
		{
			unit_datum *unit = unit_get(squad->follow_target_unit_index);
			if (!game_team_is_enemy(actor->meta.team_index, unit->unit.team_index))
			{
				real desired_distance_sq;
				real max_distance_sq;
				actor_get_desired_follow_range(actor_index, squad->follow_target_unit_index, &desired_distance_sq, &max_distance_sq);
				real desired_distance = square_root(desired_distance_sq);
				real max_distance = square_root(max_distance_sq);
				real_point3d follow_point;
				object_get_origin(squad->follow_target_unit_index, &follow_point);

				short index;
				firing_position *firing_position;
				for (index = 0, firing_position = firing_positions; index < firing_position_count; index++, firing_position++)
				{
					if (firing_position->valid)
					{
						real evaluation = 12.0f;
						real distance = distance3d(&follow_point, &firing_position->world_position);
						if (distance < desired_distance)
						{
						}
						else if (distance < max_distance)
						{
							evaluation *= 1.0f - (distance - desired_distance) / (max_distance - desired_distance);
						}
						firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_combat_move_near_follow_unit);
					}
				}
				near_friend_handled = true;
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
			short occluded_by_friend = _actor_aiming_clear;
			if (firing_position->valid)
			{
				real nearest_distance = k_real_max;
				short vector_index;
				for (vector_index = 0; vector_index < evaluation_context->attack_vector_count; vector_index++)
				{
					real distance = 0.0f;
					if (evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_friend ||
						evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_friend_player)
					{
						short occlusion = actor_perception_aiming_vector_test_blockage(
							&evaluation_context->attack_vectors[vector_index].point,
							&evaluation_context->attack_vectors[vector_index].vector,
							&firing_position->world_position,
							NULL,
							&distance);
						if (distance < nearest_distance)
						{
							nearest_distance = distance;
						}

						if (evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_friend)
						{
							occluding_ai = occluding_ai > occlusion ? occluding_ai : occlusion;
						}
						else if (evaluation_context->attack_vectors[vector_index].type == _firing_position_attack_vector_friend_player)
						{
							occluding_player = occluding_player > occlusion ? occluding_player : occlusion;
						}

						if (occlusion == _actor_aiming_clear && evaluation_context->find_direction_from_target)
						{
							short friend_occlusion = actor_perception_aiming_vector_test_blockage(
								&evaluation_context->attack_vectors[vector_index].point,
								&firing_position->direction_from_target,
								&firing_position->world_position,
								NULL,
								NULL);
							occluded_by_friend = occluded_by_friend > friend_occlusion ? occluded_by_friend : friend_occlusion;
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
						evaluation = 4.0f;
					}
					else if (occluding_ai >= _actor_aiming_occluded)
					{
						evaluation = 6.5f;
					}
					else
					{
						evaluation = 10.0f;
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_combatmove_lineoffire);
				}

				{
					real evaluation;
					if (occluded_by_friend >= _actor_aiming_blocked)
					{
						evaluation = 0.0f;
					}
					else if (occluded_by_friend >= _actor_aiming_occluded)
					{
						evaluation = 3.0f;
					}
					else
					{
						evaluation = 6.0f;
					}
					firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_combatmove_lineoffire_occluded);
				}

				if (!near_friend_handled)
				{
					character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
					if (movement_properties && TEST_BIT(movement_properties->flags, _character_movement_combat_near_friends_bit) && nearest_distance < 15.0f)
					{
						real evaluation = 10.0f;
						if (nearest_distance > 3.0f)
						{
							evaluation = evaluation * (1.0f - (nearest_distance - 3.0f) / 12.0f);
						}
						firing_position_store_evaluation_debug(evaluation_context, firing_position, evaluation, _evaluator_cover_near_friends);
					}
				}
			}
		}
	}
}

static bool post_evaluator_flying(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	actor_datum *actor = actor_get(actor_index);

	if (evaluation_context->flying ||
		(evaluation_context->allow_fly_to_perch && (!firing_position || firing_position->perch_point)) ||
		(evaluation_context->allow_flying && (!firing_position || firing_position->flight_point)))
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 15.0f;
		}
		else if (firing_position->valid)
		{
			if (path_3d_available(&evaluation_context->center_of_mass, &firing_position->definition->position, actor->input.root_vehicle_index, firing_position->original_index, &evaluation_context->flight_cache))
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

	return !firing_position ? true : firing_position->valid;
}

static bool post_evaluator_pursuit(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	if (firing_position)
	{
		if (evaluation_context->evaluation_data.pursue.friendly_pursuit)
		{
			real preference;
			/* the breaks are missing in the original: the preference is always 0 */
			switch (firing_position->line_of_sight)
			{
			case _ai_line_of_sight_clear:
				preference = 10.0f;
			case _ai_line_of_sight_occluded:
				preference = 5.0f;
			default:
				preference = 0.0f;
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_pursuit_available);
		}
		else
		{
			long current_time = game_time_get();
			long position_last_examined_time = NONE;
			short actor_count = 0;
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
				if (position_last_examined_time == NONE || position_last_examined_time + game_seconds_to_ticks_round(10.0f) < current_time)
				{
					evaluation = 10.0f;
				}
				else if (position_last_examined_time < current_time)
				{
					evaluation = game_ticks_to_seconds((real)(current_time - position_last_examined_time)) * 10.0f / 10.0f;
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
	}

	return !firing_position ? false : firing_position->valid;
}

static bool post_evaluator_hide(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 15.0f;
		}
		else if (firing_position->perch_point)
		{
			real preference = 0.0f;
			switch (firing_position->line_of_sight)
			{
			case _ai_line_of_sight_from_cover:
				preference = 15.0f;
				break;
			case _ai_line_of_sight_obstructed:
				preference = 12.0f;
				break;
			case _ai_line_of_sight_to_cover:
				preference = 8.0f;
				break;
			case _ai_line_of_sight_clear:
			case _ai_line_of_sight_occluded:
				preference = 6.0f;
				break;
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_hide_cover);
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
			case _ai_line_of_sight_to_cover:
				preference = 4.0f;
				break;
			case _ai_line_of_sight_occluded:
				if (TEST_BIT(firing_position->definition->flags, _firing_position_wall_lean_bit))
				{
					preference = 0.0f;
					break;
				}
			case _ai_line_of_sight_clear:
				if (firing_position_reject_debug(evaluation_context, firing_position, _evaluator_hide_exposed))
				{
					firing_position->valid = false;
				}
				break;
			default:
				match_vassert(THIS_FILE, 1942, false, "halt()");
				break;
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_hide_cover);
		}
	}

	return !firing_position ? true : firing_position->valid;
}

static bool post_evaluator_vehicle_cover(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 10.0f;
		}
		else
		{
			real preference = 0.0f;
			switch (firing_position->line_of_sight)
			{
			case _ai_line_of_sight_from_cover:
				preference = 0.0f;
				break;
			case _ai_line_of_sight_obstructed:
				preference = 2.0f;
				break;
			case _ai_line_of_sight_occluded:
				preference = 2.0f;
				break;
			case _ai_line_of_sight_to_cover:
				preference = 0.0f;
				break;
			case _ai_line_of_sight_clear:
				preference = 10.0f;
				break;
			default:
				match_vassert(THIS_FILE, 1992, false, "halt()");
			}
			firing_position_store_evaluation_debug(evaluation_context, firing_position, preference, _evaluator_hide_cover);
		}
	}

	return !firing_position ? true : firing_position->valid;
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

	return !firing_position ? true : firing_position->valid;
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

	return !firing_position ? true : firing_position->valid;
}

bool actor_nearby_firing_positions(long actor_index, ai_point3d *test_point, long test_sector_index, real desired_distance, real desired_path_distance)
{
	actor_datum *actor = actor_get(actor_index);
	pathfinding_data *pf_data = global_pathfinding_data_get();
	bool success = false;

	if (actor->meta.squad_index != NONE && ((test_sector_index >= 0 && test_sector_index < pf_data->sectors.count) || actor->state.flying))
	{
		c_path_state nearby_path_state;
		firing_position_definition *firing_position = NULL;

		if (!actor->state.flying && desired_path_distance > 0.0f)
		{
			character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
			path_input input;
			path_input_new(&input, movement_properties->pathfinding_radius, true, NONE, 0.0f);
			path_input_set_start(&input, test_point, test_sector_index);
			path_input_set_search_bounds(&input, desired_path_distance);
			struct special_movement special_movement;
			actor_special_movement_new(actor_index, &special_movement);
			path_state_new(&input, nearby_path_state.m_path_state, NULL, NULL, &special_movement);
			path_state_find(nearby_path_state.m_path_state);
		}

		{
			squad_area_iterator iterator;
			squad_area_iterator_new(&iterator, (short)actor->meta.squad_index, 0xf, actor->input.root_vehicle_index != NONE);
			while (!success && squad_area_iterator_next(&iterator) != NONE)
			{
				zone_definition *zone_def = zone_definition_get(iterator.zone_index);
#ifdef OPENH2_NATIVE
				/* port: check the range before using the area. */
				area_check_firing_positions(zone_def, iterator.area_index);
#endif
				area_definition *area_def = TAG_BLOCK_GET_ELEMENT(&zone_def->areas, iterator.area_index, area_definition);
				for (short fpindex = area_def->starting_index; fpindex < area_def->starting_index + area_def->count; fpindex++)
				{
					if (fpindex >= 0 && fpindex < zone_def->firing_points.count)
					{
						firing_position = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, fpindex, firing_position_definition);
						if (ai_distance_squared3d(test_point, &firing_position->position) < desired_distance * desired_distance)
						{
							if (actor->state.flying)
							{
								real_point3d world_test_point;
								ai_point_get_position(test_point, &world_test_point);
								world_test_point.z += 0.1f;
								if (path_3d_available(&world_test_point, &firing_position->position, actor->meta.unit_index, FP_REF_NONE, NULL))
								{
									success = true;
									break;
								}
							}
							else if (desired_path_distance > 0.0f)
							{
								real path_distance;
								path_state_estimated_distance(nearby_path_state.m_path_state, &firing_position->position, firing_position->sector_index, &path_distance, NULL, NULL);
								if (path_distance < desired_path_distance)
								{
									success = true;
									break;
								}
							}
							else
							{
								success = true;
								break;
							}
						}
					}
				}
			}
		}
	}

	return success;
}

void path_distance_to_target_flying_point(firing_position *firing_position, firing_position_evaluation_context *evaluation_context)
{
	real_vector3d vector_from_target;
	vector_from_points3d(&evaluation_context->target_point, &firing_position->world_position, &vector_from_target);
	real dist_sq = magnitude_squared3d(&vector_from_target);
	if (dist_sq < 400.0f)
	{
		firing_position->path_distance_to_target = normalize3d(&vector_from_target);
		if (evaluation_context->find_path_direction_from_target)
		{
			firing_position->path_direction_from_target = vector_from_target;
		}
	}
}

firing_position_ref actor_select_firing_position(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *best_firing_position, long *current_owner, path_state *area_path_state, bool *area_path_state_valid)
{
	firing_position fp_array[MAXIMUM_FIRING_POSITIONS_PER_ZONE];
	actor_datum *actor = actor_get(actor_index);
	match_assert(THIS_FILE, 2418, area_path_state);

	if (actor->meta.swarm)
	{
		return FP_REF_NONE;
	}

	actor_set_up_evaluation_context(actor_index, evaluation_context);
	if (actor->state.searching)
	{
		actor->firing_positions.search_areas_available = true;
	}

	profile_enter(ai_firing_position_get_available);
	short num_firing_positions = actor_get_available_firing_positions(actor_index, fp_array, MAXIMUM_FIRING_POSITIONS_PER_ZONE, evaluation_context);
	profile_exit(ai_firing_position_get_available);

	return actor_select_firing_position_internal(actor_index, evaluation_context, fp_array, num_firing_positions, best_firing_position, current_owner, area_path_state, area_path_state_valid);
}

firing_position_ref actor_select_firing_position_internal(
	long actor_index,
	firing_position_evaluation_context *evaluation_context,
	firing_position *fp_array,
	short num_firing_positions,
	firing_position *best_firing_position,
	long *current_owner,
	path_state *area_path_state,
	bool *area_path_state_valid)
{
	actor_datum *actor = actor_get(actor_index);
	firing_position_ref result = FP_REF_NONE;
	bool found_point_within_range = false;
	bool found_point_within_infinity = false;
	short best_firing_position_index = NONE;
	real best_firing_position_evaluation = 0.0f;

	match_assert(THIS_FILE, 2473, area_path_state);
	match_assert(THIS_FILE, 2474, area_path_state_valid);
	*area_path_state_valid = false;

	profile_enter(ai_general_firing_position_select);
	{
#ifdef DEBUG
		actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
		bool debug_evaluation = false;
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
#endif

		match_assert(THIS_FILE, 2491, !actor->input.passenger);
#ifdef DEBUG
		actor_debug->no_firing_positions = false;

		if (ai_globals->selected_firing_position_this_tick && ai_debug.naimad_spew)
		{
			error(_error_silent, "AI WARNING: Selected firing positions TWICE in one game tick (tell naimad)");
		}
#endif
		ai_globals->selected_firing_position_this_tick = true;

		if (num_firing_positions == 0)
		{
#ifdef DEBUG
			actor_debug->no_firing_positions = true;
#endif
			actor_clear_discarded_firing_positions(actor_index, false);
			result = FP_REF_NONE;
		}
		else
		{
			profile_enter(ai_firing_position_dist_to_target);
			if (evaluation_context->has_target && evaluation_context->find_path_distance_to_target)
			{
				if (evaluation_context->flying)
				{
					for (short firing_position_index = 0; firing_position_index < num_firing_positions; firing_position_index++)
					{
						firing_position *firing_position = &fp_array[firing_position_index];
						path_distance_to_target_flying_point(firing_position, evaluation_context);
					}
				}
				else if (evaluation_context->target_pathfinding_sector_index != NONE)
				{
					character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
					path_input input;
					path_input_new(&input, movement_properties->pathfinding_radius, actor->emotions.ignorant_of_broken_surfaces, NONE, 0.0f);
					path_input_set_start(&input, &evaluation_context->target_pathfinding_point, evaluation_context->target_pathfinding_sector_index);
					path_input_set_search_bounds(&input, 20.0f);
					special_movement special_movement;
					actor_special_movement_new(actor_index, &special_movement);
					c_path_state target_path_state;

					profile_enter(ai_firing_position_dist_to_target_pf);
					path_state_new(&input, target_path_state.m_path_state, NULL, NULL, &special_movement);
					path_state_find(target_path_state.m_path_state);
					profile_exit(ai_firing_position_dist_to_target_pf);

					for (short firing_position_index = 0; firing_position_index < num_firing_positions; firing_position_index++)
					{
						firing_position *firing_position = &fp_array[firing_position_index];
						if ((firing_position->perch_point && evaluation_context->allow_fly_to_perch) ||
							(firing_position->flight_point && evaluation_context->allow_flying))
						{
							path_distance_to_target_flying_point(firing_position, evaluation_context);
						}
						else
						{
							path_state_estimated_distance(
								target_path_state.m_path_state,
								&firing_position->definition->position,
								firing_position->definition->sector_index,
								&firing_position->path_distance_to_target,
								NULL,
								evaluation_context->find_path_direction_from_target ? &firing_position->path_direction_from_target : NULL);
						}
					}
				}
			}
			else if (evaluation_context->find_path_direction_from_target)
			{
				for (short firing_position_index = 0; firing_position_index < num_firing_positions; firing_position_index++)
				{
					firing_position *firing_position = &fp_array[firing_position_index];
					vector_from_points3d(&evaluation_context->target_point, &firing_position->world_position, &firing_position->path_direction_from_target);
					normalize3d(&firing_position->path_direction_from_target);
				}
			}
			if (evaluation_context->find_direction_from_target)
			{
				for (short firing_position_index = 0; firing_position_index < num_firing_positions; firing_position_index++)
				{
					firing_position *firing_position = &fp_array[firing_position_index];
					vector_from_points3d(&evaluation_context->target_point, &firing_position->world_position, &firing_position->direction_from_target);
					normalize3d(&firing_position->direction_from_target);
				}
			}
			profile_exit(ai_firing_position_dist_to_target);

			profile_enter(ai_firing_position_dist_to_fp);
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
					path_input_set_attractor(&input, &evaluation_context->target_point, evaluation_context->attractor_radius, target_object_index, evaluation_context->attractor_weight, !evaluation_context->attractor_no_avoid);
				}
				else if (actor->danger_zone.danger_type > _actor_danger_zone_none)
				{
					path_input_set_attractor(&input, &actor->danger_zone.position, actor->danger_zone.danger_radius, actor->danger_zone.object_index, 10.0f, true);
				}

				special_movement special_movement;
				actor_special_movement_new(actor_index, &special_movement);
				path_state_new(&input, area_path_state, NULL, ai_debug_get_path_storage(actor_index), &special_movement);

				profile_enter(ai_firing_position_dist_to_fp_pf);
				if (path_state_find(area_path_state))
				{
					*area_path_state_valid = true;
				}
				profile_exit(ai_firing_position_dist_to_fp_pf);
			}

			for (short firing_position_index = 0; firing_position_index < num_firing_positions; firing_position_index++)
			{
				firing_position *firing_position = &fp_array[firing_position_index];
				if (evaluation_context->has_target)
				{
					firing_position->linear_distance_squared_to_target = distance_squared3d(&evaluation_context->target_point, &firing_position->world_position);
				}

				real_vector3d vector_from_actor;
				vector_from_points3d(&actor->input.position.body_position, &firing_position->world_position, &vector_from_actor);
				real dist_sq = magnitude_squared3d(&vector_from_actor);
				if (dist_sq < SQR(evaluation_context->maximum_search_range))
				{
					if (evaluation_context->flying ||
						(firing_position->perch_point && evaluation_context->allow_fly_to_perch) ||
						(firing_position->flight_point && evaluation_context->allow_flying))
					{
						firing_position->path_closest_approach_to_target = point_to_line_distance3d(&evaluation_context->target_point, &actor->input.position.body_position, &vector_from_actor);
						firing_position->path_distance_from_actor = normalize3d(&vector_from_actor);
						if (evaluation_context->avoid_danger_zones)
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
							evaluation_context->avoid_danger_zones ? &firing_position->path_direction_from_actor : NULL);
					}
				}

				if (firing_position->path_distance_from_actor < evaluation_context->maximum_search_range)
				{
					found_point_within_range = true;
				}
				else
				{
					firing_position->valid = false;
					if (firing_position->path_distance_from_actor < k_real_max)
					{
						found_point_within_infinity = true;
					}
				}
			}
			profile_exit(ai_firing_position_dist_to_fp);

			if (!found_point_within_range && !found_point_within_infinity && !evaluation_context->flying && !actor->input.in_midair &&
				(actor->input.pathfinding_sector_index == NONE || (*area_path_state_valid && num_firing_positions > 0 && area_path_state->node_count < 8)))
			{
				actor->control.isolation_count++;
			}
			else
			{
				actor->control.isolation_count = 0;
			}

			if (evaluation_context->allow_outside_range && !found_point_within_range)
			{
				match_assert(THIS_FILE, 2758, num_firing_positions > 0);
				best_firing_position_index = _random_range(get_random_seed_address(), "ai-random-firingpoint", THIS_FILE, 2760, 0, num_firing_positions);
				*area_path_state_valid = false;
				actor_clear_discarded_firing_positions(actor_index, false);
				firing_position *firing_position = &fp_array[best_firing_position_index];
				if (!firing_position_forced_evaluation(actor_index, evaluation_context, firing_position))
				{
					best_firing_position_index = NONE;
				}
#ifdef DEBUG
				if (debug_evaluation)
				{
					ai_debug.firing_positions[firing_position->original_index.firing_position_index].evaluated = true;
					ai_debug.firing_positions[firing_position->original_index.firing_position_index].last_evaluation = *firing_position;
				}
#endif
			}
			else
			{
				short index;
				firing_position *firing_position;
				short itr;
				long firing_position_indices[MAXIMUM_FIRING_POSITIONS_PER_ZONE];
				bool expected_to_discard = false;

				profile_enter(ai_firing_position_pre_eval);
				firing_position_pre_evaluate(actor_index, evaluation_context, num_firing_positions, fp_array);
				profile_exit(ai_firing_position_pre_eval);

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
					if (firing_position->valid)
					{
#ifdef DEBUG
						evaluation_context->debug_valid_count++;
#endif
					}
					if (!firing_position->rejected)
					{
#ifdef DEBUG
						evaluation_context->debug_nonrejected_count++;
#endif
					}

					if (!firing_position->valid || (evaluation_context->post_evaluation_bounded &&
						firing_position->evaluation + evaluation_context->post_evaluation_bound <= best_firing_position_evaluation))
					{
						if (ai_behavior_modification_allowed() && ai_debug.evaluate_all_positions)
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
							profile_enter(ai_firing_position_line_of_sight);
							firing_position_compute_line_of_sight(actor_index, evaluation_context, firing_position);
							profile_exit(ai_firing_position_line_of_sight);
						}

#ifdef DEBUG
						evaluation_context->debug_post_eval_count++;
#endif
						firing_position->pre_evaluation = firing_position->evaluation;

						profile_enter(ai_firing_position_post_eval);
						bool successful_evaluation = firing_position_post_evaluate(actor_index, evaluation_context, firing_position);
						profile_exit(ai_firing_position_post_eval);

						if (successful_evaluation && firing_position->evaluation > best_firing_position_evaluation)
						{
							match_assert(THIS_FILE, 2889, !expected_to_discard);
							best_firing_position_index = index;
							best_firing_position_evaluation = firing_position->evaluation;
						}
					}
				}

#ifdef DEBUG
				if (debug_evaluation)
				{
					for (index = 0, firing_position = fp_array; index < num_firing_positions; index++, firing_position++)
					{
						ai_debug.firing_positions[firing_position->original_index.firing_position_index].evaluated = true;
						ai_debug.firing_positions[firing_position->original_index.firing_position_index].last_evaluation = *firing_position;
					}
				}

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
				long owner_index = firing_position_get_owner(result);
				if (owner_index != actor_index)
				{
					*current_owner = owner_index;
				}
				else
				{
					*current_owner = NONE;
				}
			}

			if (actor->firing_positions.search_areas_available && !actor->state.searching && !fp_array[best_firing_position_index].search_area)
			{
				actor->firing_positions.search_areas_available = false;
			}

			if (evaluation_context->flying)
			{
				path_input input;
				actor_path_input_new(actor_index, &input);
				path_state_new(&input, area_path_state, NULL, ai_debug_get_path_storage(actor_index), NULL);
				area_path_state->flight_cache = evaluation_context->flight_cache;
				*area_path_state_valid = true;
			}
		}
	}
	profile_exit(ai_general_firing_position_select);
	return result;
}

static void firing_position_compute_line_of_sight(long actor_index, firing_position_evaluation_context *evaluation_context, firing_position *firing_position)
{
	actor_datum *actor = actor_get(actor_index);
	match_assert(THIS_FILE, 1533, evaluation_context->has_target);

	if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_pursue && !evaluation_context->evaluation_data.pursue.friendly_pursuit)
	{
		if (firing_position->path_distance_from_actor < 6.0f)
		{
			match_assert(THIS_FILE, 1544, !actor->meta.swarm);
			match_assert(THIS_FILE, 1545, actor->meta.unit_index != NONE);
			real_point3d estimated_target_head_position;
			actor_estimate_position(actor->meta.unit_index, _unit_estimate_head_standing, &firing_position->world_position, NULL, NULL, &estimated_target_head_position);
			long cluster_index;
			if (TEST_BIT(firing_position->definition->flags, _firing_position_mobile_bit))
			{
				cluster_index = ai_scenario_find_cluster_index(global_structure_bsp_get(), &firing_position->world_position);
			}
			else
			{
				cluster_index = firing_position->definition->cluster_index;
			}
			firing_position->line_of_sight = ai_test_line_of_sight(
				&actor->input.position.head_position,
				actor->input.position.body_location.cluster_index,
				&estimated_target_head_position,
				(short)cluster_index,
				_ai_line_of_sight_normal,
				false,
				NONE,
				actor->input.root_vehicle_index != NONE,
				true,
				NULL);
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
		real_vector3d const *estimated_facing_vector;
		real_vector3d const *gun_offset_vector;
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
			vector_from_points3d(&firing_position->world_position, &evaluation_context->target_head_position, &computed_facing);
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

		{
			character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
			if (weapon_properties && TEST_BIT(weapon_properties->flags, _character_weapon_crouch_to_shoot_bit))
			{
				estimate_mode = _unit_estimate_head_crouching;
			}
		}

		match_assert(THIS_FILE, 1642, !actor->meta.swarm);
		match_assert(THIS_FILE, 1643, actor->meta.unit_index != NONE);
		actor_estimate_position(actor->meta.unit_index, estimate_mode, &firing_position->world_position, estimated_facing_vector, gun_offset_vector, &line_of_sight_origin_at_firing_position);
		if (estimate_mode == _unit_estimate_head_crouching && firing_position->cornering_type == _action_bunker)
		{
			line_of_sight_origin_at_firing_position.z -= 0.1f;
		}

		switch (evaluation_context->evaluation_mode)
		{
		case _firing_point_evaluation_mode_cover:
			if (TEST_BIT(firing_position->definition->flags, _firing_position_wall_lean_bit))
			{
				line_of_sight_mode = _ai_line_of_sight_normal;
				break;
			}
		case _firing_point_evaluation_mode_panic:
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

		{
			short cluster_index;
			if (TEST_BIT(firing_position->definition->flags, _firing_position_mobile_bit))
			{
				cluster_index = ai_scenario_find_cluster_index(global_structure_bsp_get(), &line_of_sight_origin_at_firing_position);
			}
			else
			{
				cluster_index = firing_position->definition->cluster_index;
			}

			firing_position->line_of_sight = ai_test_line_of_sight(
				&line_of_sight_origin_at_firing_position,
				cluster_index,
				&evaluation_context->target_line_of_sight_position,
				evaluation_context->target_cluster_index,
				line_of_sight_mode,
				true,
				evaluation_context->target_ignore_object_index,
				actor->input.root_vehicle_index != NONE,
				early_out,
				NULL);
		}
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
	match_assert(THIS_FILE, 2139, firing_position->valid == valid);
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
	match_assert(THIS_FILE, 2174, global_temporary_sort_firing_position_array);
	match_assert(THIS_FILE, 2175, (index1 >= 0) && (index1 < global_temporary_sort_firing_position_count));
	match_assert(THIS_FILE, 2176, (index2 >= 0) && (index2 < global_temporary_sort_firing_position_count));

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
	pathfinding_data *pf_data = global_pathfinding_data_get();
	firing_position->evaluation = 0.0f;
	firing_position->pre_evaluation = 0.0f;
	firing_position->valid = true;
	firing_position->rejected = false;

	if (!evaluation_context->flying)
	{
		if (!pf_data || firing_position->definition->sector_index < 0 || firing_position->definition->sector_index >= pf_data->sectors.count)
		{
			firing_position->valid = false;
			firing_position->rejected = true;
		}
	}

	if (firing_position->valid)
	{
		firing_position_pre_evaluate(actor_index, evaluation_context, 1, firing_position);
		if (firing_position->valid)
		{
#ifdef DEBUG
			evaluation_context->debug_valid_count++;
#endif
		}
		if (!firing_position->rejected)
		{
#ifdef DEBUG
			evaluation_context->debug_nonrejected_count++;
#endif
		}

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
	}

	return firing_position->valid;
}

firing_position_ref actor_active_select_firing_position(
	long actor_index,
	firing_position_evaluation_context *evaluation_context,
	firing_position *best_firing_position,
	long *current_owner,
	path_state *area_path_state,
	bool *area_path_state_valid)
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
			if (firing_position_definition && new_firing_position(new_firing_position_index, best_firing_position))
			{
				if (evaluation_context->has_target)
				{
					best_firing_position->linear_distance_squared_to_target = distance_squared3d(&evaluation_context->target_point, &best_firing_position->world_position);
				}
				else
				{
					best_firing_position->linear_distance_squared_to_target = 0.0f;
				}

				if (!firing_position_forced_evaluation(actor_index, evaluation_context, best_firing_position))
				{
					new_firing_position_index = FP_REF_NONE;
				}
			}
		}
		*current_owner = NONE;
		*area_path_state_valid = false;
	}

	return new_firing_position_index;
}

bool actor_firing_position_force_evaluation(long actor_index, firing_position_ref fp_ref, firing_position_evaluation_context *evaluation_context)
{
	actor_datum *actor = actor_get(actor_index);
	firing_position_definition *firing_position_definition = firing_position_ref_get_definition(fp_ref);
	bool result = false;

	match_assert(THIS_FILE, 3041, evaluation_context);

	if (firing_position_definition)
	{
		actor_set_up_evaluation_context(actor_index, evaluation_context);
		if (consider_firing_position(actor_index, actor, fp_ref, evaluation_context))
		{
			firing_position runtime_firing_position;
			if (new_firing_position(fp_ref, &runtime_firing_position))
			{
				if (FIRING_POSITION_REF_DYNAMIC(fp_ref))
				{
					short fp_index = fp_ref.firing_position_index;
					dynamic_firing_set_datum *dynamic_set = DATUM_GET_ABSOLUTE(dynamic_firing_set_data, FIRING_POSITION_REF_SET_INDEX(fp_ref), dynamic_firing_set_datum);
					runtime_firing_position.cornering_type = dynamic_set->firing_position_types[fp_index];
				}
				else
				{
					runtime_firing_position.goal_area = true;
					runtime_firing_position.perch_point = TEST_BIT(firing_position_definition->flags, _firing_position_perch_bit);
					runtime_firing_position.flight_point = !TEST_BIT(firing_position_definition->flags, _firing_position_ground_bit);
				}

				{
					c_path_state area_path_state;
					long current_owner;
					bool area_path_state_valid;
					firing_position runtime_chosen_firing_position;
					firing_position_ref chosen_ref = actor_select_firing_position_internal(
						actor_index,
						evaluation_context,
						&runtime_firing_position,
						1,
						&runtime_chosen_firing_position,
						&current_owner,
						area_path_state.m_path_state,
						&area_path_state_valid);
					if (fp_ref_equals(chosen_ref, fp_ref))
					{
						result = true;
					}
				}
			}
		}
	}

	return result;
}

void actor_set_up_evaluation_context(long actor_index, firing_position_evaluation_context *evaluation_context)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->input.vehicle_driver_type > _actor_vehicle_driver_none)
	{
		evaluation_context->maximum_allowable_range = 80.0f;
	}
	else if (actor->state.flying)
	{
		evaluation_context->maximum_allowable_range = 30.0f;
	}
	else
	{
		evaluation_context->maximum_allowable_range = 15.0f;
	}

	if (evaluation_context->maximum_search_range == 0.0f)
	{
		evaluation_context->maximum_search_range = evaluation_context->maximum_allowable_range;
	}

	if (actor->input.root_vehicle_index != NONE)
	{
		ai_get_center_of_mass(actor->input.root_vehicle_index, &evaluation_context->center_of_mass);
	}
	else
	{
		ai_get_center_of_mass(actor->meta.unit_index, &evaluation_context->center_of_mass);
	}

	evaluation_context->find_path_distance_to_target = (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_pursue ||
		evaluation_context->evaluation_mode == _firing_point_evaluation_mode_postsearch ||
		evaluation_context->evaluation_mode == _firing_point_evaluation_mode_uncover);

	evaluation_context->has_target = false;
	if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_guard)
	{
		evaluation_context->has_target = false;
	}
	else if (evaluation_context->specific_target_enable)
	{
		evaluation_context->has_target = true;
		evaluation_context->target_point = evaluation_context->specific_target_point;
		evaluation_context->target_pathfinding_point = evaluation_context->specific_target_pathfinding_point;
		evaluation_context->target_pathfinding_sector_index = evaluation_context->specific_target_sector_index;
		evaluation_context->target_cluster_index = evaluation_context->specific_target_cluster_index;
		evaluation_context->target_current_distance = distance3d(&actor->input.position.body_position, &evaluation_context->target_point);
		evaluation_context->target_prop_index = NONE;
		evaluation_context->target_ignore_object_index = NONE;
		evaluation_context->target_danger_radius = 0.0f;
		actor_estimate_position(actor->meta.unit_index, _unit_estimate_head_standing, &evaluation_context->target_point, NULL, NULL, &evaluation_context->target_head_position);
		evaluation_context->target_line_of_sight_position = evaluation_context->target_head_position;
	}
	else
	{
		long prop_ref_index;
		if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_panic)
		{
			match_assert(THIS_FILE, 3174, actor->target.retreat_target_prop_index != NONE);
			prop_ref_index = actor->target.retreat_target_prop_index;
		}
		else
		{
			prop_ref_index = actor->target.target_prop_index;
		}

		if (prop_ref_index != NONE)
		{
			character_vitality_properties *vitality = NULL;
			prop_ref_datum *prop_ref = PROP_REF_GET(prop_ref_index);
			prop_state *state = prop_state_get(prop_ref);
			prop_view *view = prop_view_get(prop_ref);
			object_datum *object = object_get(prop_ref->object_index);

			prop_find_pathfinding_location(prop_ref_index);

			evaluation_context->has_target = true;
			evaluation_context->target_point = state->body_position;
			evaluation_context->target_pathfinding_point = state->pathfinding_point;
			evaluation_context->target_pathfinding_sector_index = state->pathfinding_sector_index;
			evaluation_context->target_cluster_index = state->body_location.cluster_index;
			evaluation_context->target_current_distance = prop_ref->distance;
			evaluation_context->target_prop_index = prop_ref_index;
			evaluation_context->target_head_position = state->head_position;
			evaluation_context->target_ignore_object_index = NONE;

			if (object->object.object_identifier.get_type() != _object_type_biped || object->object.parent_object_index == NONE)
			{
				evaluation_context->target_ignore_object_index = object_get_ultimate_parent(prop_ref->object_index);
			}
			else
			{
				evaluation_context->target_ignore_object_index = object_get_ultimate_parent(object->object.parent_object_index);
			}

			if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_cover &&
				(FLAG(object->object.object_identifier.get_type()) & _object_mask_unit) &&
				prop_ref->visibility < 1 &&
				view &&
				view->last_visible_time >= 0)
			{
				real_point3d target_position;
				ai_point_get_position(&view->last_visible_position, &target_position);
				actor_estimate_position(prop_ref->object_index, _unit_estimate_head_standing, &target_position, NULL, NULL, &evaluation_context->target_line_of_sight_position);
				long leaf_index = bsp3d_test_point(global_bsp3d_get(), 0, &evaluation_context->target_line_of_sight_position);
				if (leaf_index != NONE)
				{
					evaluation_context->target_cluster_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, leaf_index, structure_leaf)->cluster_index;
				}
			}
			else
			{
				evaluation_context->target_line_of_sight_position = state->center_of_mass;
			}

			vitality = character_definition_vitality_properties_get(actor->meta.character_definition_index);
			evaluation_context->target_danger_radius = 0.0f;
			if (vitality)
			{
				evaluation_context->target_danger_radius = vitality->suicide_radius;
			}

			if (prop_ref->status >= _prop_status_orphan && !evaluation_context->target_has_hint_vector)
			{
				match_assert(THIS_FILE, 3254, view);
				evaluation_context->target_has_hint_vector = true;
				evaluation_context->target_hint_vector = view->orphan_hint_vector;
				match_assert(THIS_FILE, 3259, valid_realcmp(magnitude_squared3d(&evaluation_context->target_hint_vector), 0.0f) || valid_realcmp(magnitude_squared3d(&evaluation_context->target_hint_vector), 1.0f));
			}

			if (evaluation_context->target_has_hint_vector)
			{
				match_assert(THIS_FILE, 3267, valid_realcmp(magnitude_squared3d(&evaluation_context->target_hint_vector), 0.0f) || valid_realcmp(magnitude_squared3d(&evaluation_context->target_hint_vector), 1.0f));
			}

			evaluation_context->target_line_of_sight_optional = (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_guard || evaluation_context->evaluation_mode == _firing_point_evaluation_mode_avoid);
		}
	}

	if (evaluation_context->has_target)
	{
		if (evaluation_context->evaluation_mode == _firing_point_evaluation_mode_fight ||
			evaluation_context->evaluation_mode == _firing_point_evaluation_mode_uncover ||
			evaluation_context->evaluation_mode == _firing_point_evaluation_mode_cover ||
			evaluation_context->evaluation_mode == _firing_point_evaluation_mode_avoid)
		{
			evaluation_context->find_direction_from_target = true;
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
		if (PROP_REF_GET(actor->danger_zone.pref_index)->status >= _prop_status_acknowledged &&
			actor->danger_zone.current_distance_from_actor < actor->danger_zone.bounding_sphere_radius + 3.0f)
		{
			evaluation_context->avoid_danger_zones = true;
		}
	}

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		evaluation_context->directional_driving = true;
		evaluation_context->directional_driving_cannot_stop = true;
	}

	evaluation_context->flying |= actor->state.flying;
	{
		character_movement_properties *move_props = character_definition_movement_properties_get(actor->meta.character_definition_index);
		if (move_props)
		{
			if (TEST_BIT(move_props->flags, _character_movement_has_flying_mode_bit))
			{
				evaluation_context->allow_perch &= TEST_BIT(move_props->flags, _character_movement_perch_bit);
				if (evaluation_context->allow_perch)
				{
					evaluation_context->allow_fly_to_perch = true;
				}
				evaluation_context->allow_flying = true;
			}
			else
			{
				evaluation_context->allow_perch = false;
			}

			if (unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_perch)
			{
				character_general_properties *general_props = character_definition_general_properties_get(actor->meta.character_definition_index);
				if (general_props && !TEST_BIT(general_props->flags, _character_general_flying_bit) && TEST_BIT(move_props->flags, _character_movement_has_flying_mode_bit))
				{
					evaluation_context->flying = true;
				}
			}
		}
		else
		{
			evaluation_context->allow_perch = false;
			evaluation_context->allow_flying = false;
			evaluation_context->allow_fly_to_perch = false;
		}
	}

	evaluation_context->attack_vector_count = 0;
	evaluation_context->friend_attack_vector_count = 0;
	evaluation_context->dangerous_enemy_attack_vector_count = 0;

	bool calculate_attack_vectors = false;
	if (actor->state.combat_status >= _actor_combat_status_definite && actor->meta.clump_index != NONE)
	{
		if ((DATUM_GET(clump_data, actor->meta.clump_index, clump_datum))->num_members > 1)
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
			prop_datum *prop = PROP_GET(prop_ref->prop_index);
			if (prop_ref->status >= _prop_status_acknowledged && !state->dead && !prop->enemy && prop->player)
			{
				real_vector3d attack_vector;
				if (actor_perception_friend_prop_is_attacking(actor_index, prop_it.index, &attack_vector))
				{
					evaluation_context->attack_vectors[evaluation_context->attack_vector_count].type = _firing_position_attack_vector_friend_player;
					evaluation_context->attack_vectors[evaluation_context->attack_vector_count].point = state->body_position;
					evaluation_context->attack_vectors[evaluation_context->attack_vector_count].vector = attack_vector;
					evaluation_context->attack_vector_count++;
					evaluation_context->friend_attack_vector_count++;
				}
			}
		}

		if (actor->meta.clump_index != NONE)
		{
			clump_actor_iterator clump_iterator;
			actor_datum *clump_actor;
			clump_actor_iterator_new(&clump_iterator, actor->meta.clump_index);
			while (evaluation_context->attack_vector_count < MAXIMUM_FIRING_POSITION_ATTACK_VECTORS &&
				(clump_actor = clump_actor_iterator_next(&clump_iterator)) != NULL)
			{
				real_vector3d attack_vector;
				if (clump_actor != actor && actor_attacking_target(clump_iterator.index, &attack_vector))
				{
					evaluation_context->attack_vectors[evaluation_context->attack_vector_count].type = _firing_position_attack_vector_friend;
					evaluation_context->attack_vectors[evaluation_context->attack_vector_count].point = clump_actor->input.position.body_position;
					evaluation_context->attack_vectors[evaluation_context->attack_vector_count].vector = attack_vector;
					evaluation_context->attack_vector_count++;
					evaluation_context->friend_attack_vector_count++;
				}
			}
		}
	}

	flight_evaluation_cache_new(&evaluation_context->flight_cache);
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

	if (actor->firing_positions.dynamic_firing_set_index != NONE)
	{
		bool use_dynamic_firing_set = true;

		/* an actor that guards and follows somebody stays with the positions of its squad */
		if (evaluation_context && evaluation_context->evaluation_mode == _firing_point_evaluation_mode_guard && actor->meta.squad_index != NONE && total_count > 0)
		{
			squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
			if (squad_valid_orders(squad) && !actor->meta.squad_limbo)
			{
				orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, squad->orders_index, orders_definition);
				if ((TEST_BIT(orders->flags, _order_follow_player) ||
						(TEST_BIT(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE)) &&
					squad->follow_target_unit_index != NONE)
				{
					use_dynamic_firing_set = false;
				}
			}
		}

		if (use_dynamic_firing_set)
		{
			long dynamic_firing_set_index = actor->firing_positions.dynamic_firing_set_index;
			dynamic_firing_set_datum *dynamic_firing_set = DATUM_GET(dynamic_firing_set_data, dynamic_firing_set_index, dynamic_firing_set_datum);
			for (short i = 0; i < dynamic_firing_set->position_count && total_count < max_firing_positions; i++)
			{
				firing_position_ref ref;
				ref.firing_position_index = i;
				ref.source_index = (short)(DATUM_INDEX_TO_ABSOLUTE_INDEX(dynamic_firing_set_index) | 0x8000);
				if (consider_firing_position(actor_index, actor, ref, evaluation_context) && new_firing_position(ref, &fp_array[total_count]))
				{
					if (dynamic_firing_set->type == _dynamic_set_cover_markers)
					{
						fp_array[total_count].cornering_type = dynamic_firing_set->firing_position_types[i];
					}
					total_count++;
				}
			}
		}
	}

	return total_count;
}

bool squad_get_available_firing_positions(long actor_index, long squad_index, firing_position *fp_array, short *total_count, long max_firing_positions, firing_position_evaluation_context *evaluation_context)
{
	bool result = false;
	squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_datum);

	if (squad->follow_target_unit_index != NONE)
	{
		if (squad->num_dynamic_areas >= 0)
		{
			result = true;
			for (short i = 0; i < squad->num_dynamic_areas; i++)
			{
				area_get_available_firing_positions(actor_index, squad->current_areas[i].zone_index, squad->current_areas[i].area_index, fp_array, total_count, max_firing_positions, evaluation_context, _zone_set_default);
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
			actor_datum *actor = actor_get(actor_index);
			tag_block *area_block = squad->orders_in_secondary ? &orders->secondary_area_set : &orders->primary_area_set;
			result = true;

			short area_type_flags = FLAG(_zone_set_goal);
			if (actor->firing_positions.search_areas_available)
			{
				area_type_flags |= FLAG(_zone_set_search);
			}
			if (evaluation_context)
			{
				if (!evaluation_context->goal_points_only)
				{
					area_type_flags |= FLAG(_zone_set_default);
				}
			}
			else
			{
				area_type_flags |= FLAG(_zone_set_default);
			}

			if (TEST_BIT(area_type_flags, _zone_set_goal) && !TEST_BIT(area_type_flags, _zone_set_default))
			{
				bool found_goal = false;
				for (short area_index = 0; area_index < area_block->count; area_index++)
				{
					order_area_reference *area_ref = !squad->orders_in_secondary ?
						TAG_BLOCK_GET_ELEMENT(&orders->primary_area_set, area_index, order_area_reference) :
						TAG_BLOCK_GET_ELEMENT(&orders->secondary_area_set, area_index, order_area_reference);
					if (area_ref->area_type == _zone_set_goal)
					{
						found_goal = true;
						break;
					}
				}
				if (!found_goal)
				{
					SET_FLAG(area_type_flags, _zone_set_default, true);
				}
			}

			if (evaluation_context)
			{
				evaluation_context->area_type_flags = area_type_flags;
			}

			for (short i = 0; i < area_block->count; i++)
			{
				order_area_reference *area_ref = !squad->orders_in_secondary ?
					TAG_BLOCK_GET_ELEMENT(&orders->primary_area_set, i, order_area_reference) :
					TAG_BLOCK_GET_ELEMENT(&orders->secondary_area_set, i, order_area_reference);
				if (area_type_flags & FLAG(area_ref->area_type))
				{
					area_get_available_firing_positions(actor_index, area_ref->zone_index, area_ref->area_index, fp_array, total_count, max_firing_positions, evaluation_context, area_ref->area_type);
				}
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
			for (short i = 0; i < zone->areas.count; i++)
			{
				area_get_available_firing_positions(actor_index, zone_index, i, fp_array, total_count, max_firing_positions, evaluation_context, _zone_set_default);
			}
		}
	}

	return result;
}

short area_get_available_firing_positions(long actor_index, long zone_index, long area_index, firing_position *fp_array, short *total_count, long max_firing_positions, firing_position_evaluation_context *evaluation_context, short area_type)
{
	actor_datum *actor = actor_get(actor_index);
	bool use_vehicle_areas = actor->input.root_vehicle_index != NONE;

	if (zone_index != NONE && area_index != NONE)
	{
		if (evaluation_context && evaluation_context->guard_area_valid &&
			(zone_index != evaluation_context->guard_zone_index || area_index != evaluation_context->guard_area_index))
		{
		}
		else
		{
			zone_definition *zone_def = zone_definition_get(zone_index);
			if (zone_def->runtime_structure_bsp_reference_index == global_structure_bsp_index_get())
			{
#ifdef OPENH2_NATIVE
				/* port: check the range before using the area. */
				area_check_firing_positions(zone_def, area_index);
#endif
				area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone_def->areas, area_index, area_definition);
				if (use_vehicle_areas == TEST_BIT(area->flags, _area_flags_vehicle_bit))
				{
					bool is_perch_area = TEST_BIT(area->flags, _area_flags_perch_bit);
					bool allow_area = false;
					if (!evaluation_context)
					{
						allow_area = true;
					}
					else if (use_vehicle_areas)
					{
						allow_area = !is_perch_area;
					}
					else if (evaluation_context->perch_only)
					{
						allow_area = is_perch_area;
					}
					else if (evaluation_context->allow_perch)
					{
						allow_area = true;
					}
					else
					{
						allow_area = !is_perch_area;
					}

					if (allow_area)
					{
						for (short fpindex = area->starting_index; *total_count < max_firing_positions && fpindex < area->starting_index + area->count; fpindex++)
						{
							firing_position_ref fp_ref;
							fp_ref.firing_position_index = fpindex;
							fp_ref.source_index = (short)zone_index;
							if (consider_firing_position(actor_index, actor, fp_ref, evaluation_context) && new_firing_position(fp_ref, &fp_array[*total_count]))
							{
								switch (area_type)
								{
								case _zone_set_goal:
									fp_array[*total_count].goal_area = true;
									break;
								case _zone_set_search:
									fp_array[*total_count].search_area = true;
									break;
								}
								fp_array[*total_count].perch_point = TEST_BIT(fp_array[*total_count].definition->flags, _firing_position_perch_bit);
								fp_array[*total_count].flight_point = !TEST_BIT(fp_array[*total_count].definition->flags, _firing_position_ground_bit);
								*total_count = *total_count + 1;
							}
						}

						if (evaluation_context && evaluation_context->flying)
						{
							flight_evaluation_cache_add_area(&evaluation_context->flight_cache, (short)zone_index, (short)area_index);
						}
					}
				}
			}
		}
	}

	return *total_count;
}

bool consider_firing_position(long actor_index, actor_datum *actor, firing_position_ref fp_ref, firing_position_evaluation_context *evaluation_context)
{
	bool result = true;
	if (!evaluation_context)
	{
		/* without a context every position will do */
	}
	else
	{
		firing_position_definition *fpoint = firing_position_ref_get_definition(fp_ref);
		if (!fpoint || (!evaluation_context->flying && !evaluation_context->allow_flying &&
			(fpoint->sector_index == NONE || (!TEST_BIT(fpoint->flags, _firing_position_ground_bit) && !TEST_BIT(fpoint->flags, _firing_position_perch_bit)))))
		{
			result = false;
		}
		else
		{
			bool perch_point = TEST_BIT(fpoint->flags, _firing_position_perch_bit);
			if (evaluation_context->perch_only)
			{
				result = perch_point;
			}
			else if (evaluation_context->allow_perch)
			{
				result = true;
			}
			else
			{
				result = !perch_point;
			}
		}

		if (result)
		{
			long owner = firing_position_get_owner(fp_ref);
			if (owner != actor_index && owner != NONE)
			{
				actor_datum *owner_actor = actor_get(owner);
				if (owner_actor->meta.team_index == actor->meta.team_index)
				{
					real_point3d world_position;
					ai_point_get_position(&fpoint->position, &world_position);
					real distance_to_owner = distance3d(&owner_actor->input.position.body_position, &world_position);
					real distance_to_actor = distance3d(&actor->input.position.body_position, &world_position);
					if (distance_to_owner < 1.0f || distance_to_owner < 2.0f * distance_to_actor)
					{
						result = false;
					}
				}
				else
				{
					result = false;
				}
			}
		}
	}

	return result;
}

bool new_firing_position(firing_position_ref fp_index, firing_position *new_fp)
{
	bool result = false;
	firing_position_definition *fpoint = firing_position_ref_get_definition(fp_index);
	if (fpoint)
	{
		new_fp->definition = fpoint;
		new_fp->original_index = fp_index;
		new_fp->line_of_sight = _ai_line_of_sight_clear;
		new_fp->path_distance_from_actor = k_real_max;
		new_fp->path_direction_from_actor = *global_zero_vector3d;
		new_fp->path_distance_to_target = k_real_max;
		new_fp->direction_from_target = *global_zero_vector3d;
		new_fp->path_closest_approach_to_target = k_real_max;
		new_fp->path_direction_from_target = *global_zero_vector3d;
		new_fp->linear_distance_squared_to_target = 0.0f;
		new_fp->pre_evaluation = 0.0f;
		new_fp->evaluation = 0.0f;
		new_fp->valid = true;
		new_fp->rejected = false;
		new_fp->search_area = false;
		new_fp->goal_area = false;
		new_fp->perch_point = false;
		new_fp->flight_point = false;
		new_fp->cornering_type = _action_corner_none;
		ai_point_get_position(&fpoint->position, &new_fp->world_position);
		result = true;
	}
	return result;
}

bool firing_position_valid(long actor_index, firing_position_ref firing_position_index, bool goal_points_only)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.squad_index != NONE)
	{
		short flags = FLAG(_zone_set_goal);
		if (!goal_points_only)
		{
			flags |= FLAG(_zone_set_default);
		}
		if (actor->firing_positions.search_areas_available)
		{
			flags |= FLAG(_zone_set_search);
		}

		squad_area_iterator iterator;
		squad_area_iterator_new(&iterator, (short)actor->meta.squad_index, flags, actor->input.root_vehicle_index != NONE);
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
	if (!FIRING_POSITION_REF_DYNAMIC(firing_position_index) && zone_index != NONE && area_index != NONE && zone_index == firing_position_index.source_index)
	{
		zone_definition *zone = zone_definition_get(zone_index);
#ifdef OPENH2_NATIVE
		/* port: check the range before using the area. */
		area_check_firing_positions(zone, area_index);
#endif
		area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
		result = (firing_position_index.firing_position_index >= area->starting_index &&
			firing_position_index.firing_position_index < area->starting_index + area->count);
	}
	return result;
}

firing_position_ref actor_change_firing_position(long actor_index, firing_position_ref firing_position_index, long previous_owner, path_state *cached_path_state, bool cached_path_state_valid)
{
	return actor_change_firing_position(actor_index, firing_position_index, previous_owner, cached_path_state, cached_path_state_valid, true);
}

firing_position_ref actor_change_firing_position(long actor_index, firing_position_ref firing_position_index, long previous_owner, path_state *cached_path_state, bool cached_path_state_valid, bool start_moving)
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
			match_assert(THIS_FILE, 4051, actor_index != previous_owner);
			if (datum_try_and_get(actor_data, previous_owner))
			{
				actor_move_halt(previous_owner);
				actor_set_current_firing_position(previous_owner, FP_REF_NONE);
			}
		}

		if (!fp_ref_equals(actor->firing_positions.current_position_index, firing_position_index))
		{
			actor_set_current_firing_position(actor_index, firing_position_index);
			actor->firing_positions.current_position_found_outside_range = !cached_path_state_valid;
			actor->firing_positions.moved_away_from_firing_position = false;
		}

		if (start_moving)
		{
			firing_position_definition *firing_position = firing_position_ref_get_definition(firing_position_index);
			bool success = false;
			if (firing_position)
			{
				if (TEST_BIT(firing_position->flags, _firing_position_perch_bit))
				{
					success = actor_move_to_perch(actor_index, firing_position_index, cached_path_state_valid ? cached_path_state : NULL);
				}
				else if (!TEST_BIT(firing_position->flags, _firing_position_ground_bit))
				{
					success = actor_move_to_air_position(actor_index, firing_position_index, cached_path_state_valid ? cached_path_state : NULL, true);
				}
				else
				{
					success = actor_move_to_firing_position(actor_index, firing_position_index, cached_path_state_valid ? cached_path_state : NULL, false);
				}
			}
			if (!success)
			{
				actor_set_current_firing_position(actor_index, FP_REF_NONE);
			}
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

bool actor_mark_examined_pursuit_position(long actor_index, firing_position_ref position_index, long last_perceived_time)
{
	return false;
}

bool actor_pursuit_position_already_examined(long actor_index, firing_position_ref firing_position_index, long last_perceived_time, short *actor_count, long *position_last_examined_time)
{
	return false;
}

void actor_set_current_firing_position(long actor_index, firing_position_ref fpindex)
{
	actor_datum *actor = actor_get(actor_index);
	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		g_actor_firing_position_hash.remove(FIRING_POSITION_REF_KEY(actor->firing_positions.current_position_index));
#ifdef DEBUG
		long debug_index;
		g_actor_firing_position_hash.find(FIRING_POSITION_REF_KEY(actor->firing_positions.current_position_index), &debug_index);
#endif
	}

	if (!fp_ref_equals(fpindex, FP_REF_NONE))
	{
		long previous_owner_index = NONE;
		g_actor_firing_position_hash.find(FIRING_POSITION_REF_KEY(fpindex), &previous_owner_index);
		if (previous_owner_index != NONE)
		{
			actor_datum *prev_owner = actor_get(previous_owner_index);
			match_assert(THIS_FILE, 4246, fp_ref_equals(prev_owner->firing_positions.current_position_index, fpindex));
			prev_owner->firing_positions.current_position_index = FP_REF_NONE;
			g_actor_firing_position_hash.set_data(FIRING_POSITION_REF_KEY(fpindex), &actor_index);
#ifdef DEBUG
			long dbg_index = NONE;
			g_actor_firing_position_hash.find(FIRING_POSITION_REF_KEY(fpindex), &dbg_index);
			match_vassert(THIS_FILE, 4256, dbg_index == actor_index, "debug_index == actor_index");
#endif
		}
		else
		{
			g_actor_firing_position_hash.add(FIRING_POSITION_REF_KEY(fpindex), &actor_index);
#ifdef DEBUG
			long debug_index = NONE;
			g_actor_firing_position_hash.find(FIRING_POSITION_REF_KEY(fpindex), &debug_index);
			match_assert(THIS_FILE, 4268, debug_index == actor_index);
#endif
		}
	}

	actor->firing_positions.current_position_index = fpindex;
}

long firing_position_get_owner(firing_position_ref fp_ref)
{
	long result = NONE;
	profile_enter(ai_firing_position_get_owner);
	g_actor_firing_position_hash.find(FIRING_POSITION_REF_KEY(fp_ref), &result);
	if (result != NONE)
	{
		match_assert(THIS_FILE, 4286, result != NONE);
		actor_datum *actor = actor_get(result);
		match_assert(THIS_FILE, 4290, fp_ref_equals(actor->firing_positions.current_position_index, fp_ref));
	}
	profile_exit(ai_firing_position_get_owner);
	return result;
}

bool firing_position_get_perch_entry(firing_position_ref firing_position_index, real_point3d *point_ref, real_vector3d *alignment_ref)
{
	bool result = false;
	firing_position_definition *position = firing_position_ref_get_definition(firing_position_index);
	if (position)
	{
		match_assert(THIS_FILE, 4312, point_ref);
		match_assert(THIS_FILE, 4313, alignment_ref);
		match_assert(THIS_FILE, 4314, TEST_BIT(position->flags, _firing_position_perch_bit));
		ai_point_get_position(&position->position, point_ref);
		if (firing_position_get_normal(firing_position_index, alignment_ref))
		{
			alignment_ref->k = 0.0f;
			if (normalize3d(alignment_ref) > 0.0f)
			{
				result = true;
			}
		}
	}
	return result;
}

bool firing_position_get_landing_point(firing_position_ref firing_position_index, real_point3d *point_ref, real_vector3d *alignment_ref)
{
	bool result = false;
	firing_position_definition *position = firing_position_ref_get_definition(firing_position_index);
	if (position)
	{
		match_assert(THIS_FILE, 4341, point_ref);
		match_assert(THIS_FILE, 4342, alignment_ref);
		ai_point_get_position(&position->position, point_ref);
		if (alignment_ref)
		{
			*alignment_ref = *global_up3d;
		}
		result = true;
	}
	return result;
}

firing_position_definition *firing_position_ref_get_definition(firing_position_ref ref)
{
	firing_position_definition *result = NULL;
	if (!fp_ref_equals(ref, FP_REF_NONE))
	{
		if (FIRING_POSITION_REF_DYNAMIC(ref))
		{
			result = dynamic_firing_position_ref_get_definition(ref);
		}
		else
		{
			long position_index = ref.firing_position_index;
			match_assert(THIS_FILE, 4343, FIRING_POSITION_REF_STATIC(ref));
			zone_definition *zone_def = zone_definition_get(ref.source_index);
			if (position_index >= 0 && position_index < zone_def->firing_points.count)
			{
				result = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, position_index, firing_position_definition);
			}
		}
	}
	return result;
}

short firing_position_get_area(firing_position_ref ref)
{
	short result = NONE;
	firing_position_definition *firing_position = firing_position_ref_get_definition(ref);
	if (firing_position)
	{
		result = firing_position->area_index;
	}
	return result;
}

bool verify_firing_position(short zone_index, short firing_position_index, bool verbose)
{
	zone_definition *zone = zone_definition_get(zone_index);
#ifdef OPENH2_NATIVE
	/* port: an absent firing position cannot be verified. */
	if (!VALID_INDEX(firing_position_index, zone->firing_points.count))
		return false;
#endif
	firing_position_definition *firing_point = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, firing_position_index, firing_position_definition);
	bool result = true;

	if (firing_point->area_index < 0 || firing_point->area_index >= zone->areas.count)
	{
		if (verbose)
		{
			error(_error_category_design, _error_silent, "ZONE %s: firing point %d (%f %f %f, frame #%d) has invalid area reference",
				zone->name,
				firing_position_index,
				firing_point->position.point.x,
				firing_point->position.point.y,
				firing_point->position.point.z,
				firing_point->position.reference_frame);
		}
		result = false;
	}

	return result;
}
