/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/behavior_misc.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/path.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\behavior_misc.cpp"

/* ---------- prototypes */

short smash_obstacle_get_impulse(long actor_index, behavior_state *new_data);
static bool smash_obstacle_test_direction(long object_index, real_point3d const *local_point, real_vector3d const *direction, long sector_index, real *distance_ref);
static short behavior_blind_panic_get_desire(long actor_index);
static bool behavior_blind_panic_activate(long actor_index, behavior_state *data);
static void behavior_blind_panic_deactivate(long actor_index, behavior_state *data);
static short behavior_blind_panic_next(long actor_index, behavior_state *data, behavior_state *new_data);
static bool behavior_blind_panic_perform(long actor_index, behavior_state *data);
static void behavior_blind_panic_control(long actor_index, behavior_state *data);

/* ---------- private variables */

static real const k_smash_test_distance = 1.5f;
static long smash_obstacle_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static short _actor_action_null = -1;
static short _actor_action_continue = -2;

/* ---------- globals */

Primitive_behavior blind_panic_behavior(
	_blind_panic_behavior,
	NONE,
	behavior_blind_panic_get_desire,
	behavior_blind_panic_next,
	behavior_blind_panic_activate,
	behavior_blind_panic_deactivate,
	NONE,
	behavior_blind_panic_perform,
	NULL,
	behavior_blind_panic_control);

Behavior_impulse smash_obstacle_impulse(
	_smash_obstacle_impulse,
	smash_obstacle_condition_flags,
	smash_obstacle_get_impulse);

/* ---------- code */

short smash_obstacle_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	path_result *path = &actor->control.path.path;

	if (path->ignorable_object_index != NONE &&
		path->ignorable_object_type == _obstacle_smashable_bit &&
		!unit_is_busy(actor->meta.unit_index) &&
		actor->control.moving)
	{
		object_datum *obstacle_object = (object_datum *)object_get_and_verify_type(path->ignorable_object_index, NONE);
		real_vector3d actor_to_obstacle;
		real_vector3d facing2d;
		real movement_distance;
		real_vector3d movement_vector;
		real obstacle_distance;

#ifdef DEBUG
		{
			actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
			actor_debug->dynamic_hint_valid = true;
			actor_debug->smash = true;
			actor_debug->dynamic_hint_object_index = path->ignorable_object_index;
		}
#endif

		movement_vector = actor->control.moving_towards_vector;
		movement_vector.k = 0.0f;
		facing2d = actor->input.facing_vector;
		facing2d.k = 0.0f;

		movement_distance = normalize3d(&movement_vector);
		if (movement_distance > 0.0f && normalize3d(&facing2d) > 0.0f)
		{
			character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
			match_assert(THIS_FILE, 313, movement_properties);
			real pathfinding_radius = movement_properties->pathfinding_radius;

			vector_from_points3d(&actor->input.position.body_position, &obstacle_object->object.bounding_sphere_center, &actor_to_obstacle);
			obstacle_distance = dot_product3d(&movement_vector, &actor_to_obstacle);

			if (obstacle_distance > 0.0f &&
				obstacle_distance < movement_distance + pathfinding_radius + obstacle_object->object.bounding_sphere_radius)
			{
				real_vector3d left;
				real left_distance;

				left.i = -movement_vector.j;
				left.j = movement_vector.i;
				left.k = 0.0f;
				left_distance = dot_product3d(&left, &actor_to_obstacle);

				if (fabs(left_distance) < (pathfinding_radius + obstacle_object->object.bounding_sphere_radius) * 0.6f)
				{
					object_datum *unit = (object_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
					real end_range;
					short keyframe_tick_count;
					short end_tick_count;
					real keyframe_range;

					if (unit->object.object_identifier.get_type() == _object_type_biped)
					{
						struct biped_definition *biped_definition = (struct biped_definition *)tag_get(BIPED_DEFINITION_TAG, unit->definition_index);
						obstacle_distance -= biped_definition->biped.physics.collision_radius;
					}

					obstacle_distance -= obstacle_object->object.bounding_sphere_radius;

					if (dot_product3d(&facing2d, &movement_vector) > 0.95f)
					{
						bool found_direction = false;
						short direction = _action_smash_forward;
						real left_rating = 0.0f;
						real right_rating = 0.0f;
						long sector_index;
						ai_point3d local_point;
						real_vector3d right;

						object_get_pathfinding_location(path->ignorable_object_index, &sector_index, &local_point);
						scale_vector3d(&left, -1.0f, &right);

						{
							bool left_success = smash_obstacle_test_direction(path->ignorable_object_index, &local_point.point, &left, sector_index, &left_rating);
							if (left_success && left_distance > 0.0f)
							{
								direction = _action_smash_left;
								found_direction = true;
							}
						}

						if (!found_direction)
						{
							bool right_success = smash_obstacle_test_direction(path->ignorable_object_index, &local_point.point, &right, sector_index, &right_rating);
							if (right_success && left_distance < 0.0f)
							{
								direction = _action_smash_right;
								found_direction = true;
							}
						}

						if (!found_direction)
						{
							if (MAX(left_rating, right_rating) > 0.5f)
							{
								left_rating += left_distance;
								right_rating -= left_distance;
								if (left_rating > right_rating)
								{
									direction = _action_smash_left;
								}
								else
								{
									direction = _action_smash_right;
								}
							}
							else
							{
								direction = _action_smash_forward;
							}
							found_direction = true;
						}

						if (found_direction)
						{
							string_id animation_name;

							switch (direction)
							{
							case _action_smash_forward:
							case _action_smash_left:
								animation_name = _string_id_smash_left;
								break;
							case _action_smash_right:
								animation_name = _string_id_smash_right;
								break;
							}

							bool submit = false;

							if (unit_animation_range_and_ticks_by_seat_and_state(
								actor->meta.unit_index,
								_string_id_current,
								animation_name,
								&keyframe_tick_count,
								&keyframe_range,
								&end_tick_count,
								&end_range))
							{
								submit = obstacle_distance < 1.33f * keyframe_range;
							}
							else
							{
								submit = obstacle_distance < 0.4f;
							}

							if (submit)
							{
								unit_action_request request;
								request.type = _unit_action_smash;
								request.smash.smash_direction = direction;
								request.smash.object_index = path->ignorable_object_index;
								unit_action_submit(actor->meta.unit_index, &request);
							}
						}
					}
				}
			}
		}
	}

	return _actor_action_null;
}

static bool smash_obstacle_test_direction(
	long object_index,
	real_point3d const *local_point,
	real_vector3d const *direction,
	long sector_index,
	real *distance_ref)
{
	pathfinding_data *pf_data = global_pathfinding_data_get();
	path_collision_result collision_result;

	pathfinding_test_ray2d(
		pf_data,
		local_point,
		sector_index,
		NONE,
		direction,
		k_smash_test_distance,
		&collision_result);

	if (collision_result.collision &&
		collision_result.link_index >= 0 &&
		collision_result.link_index < pf_data->sector_links.count)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, collision_result.link_index, sector_link);
		if (TEST_BIT(link->flags, _sector_link_ledge))
		{
			collision_result.collision = false;
			collision_result.t = k_smash_test_distance;
		}
	}

	if (distance_ref != NULL)
	{
		*distance_ref = collision_result.t;
	}

	return !collision_result.collision;
}

bool behavior_plan_grenade_throw(
	long actor_index,
	ai_point3d const *grenade_target,
	long grenade_target_prop_index,
	bool aim_at_prop)
{
	bool result = false;
	long grenade_ignore_object_index = NONE;
	short grenade_enemy_count;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	real_point3d world_grenade_target;

	ai_point_get_position(grenade_target, &world_grenade_target);

	if (unit_action_validate_animation(actor->meta.unit_index, _string_id_throw_grenade, NULL))
	{
		if (clump_request_grenade_throw(actor_index, actor->meta.clump_index))
		{
			real_vector2d grenade_target_direction;

			vector_from_points2d(
				(real_point2d *)&actor->input.position.body_position,
				(real_point2d *)&world_grenade_target,
				&grenade_target_direction);

			if (normalize2d(&grenade_target_direction) > 0.0f &&
				dot_product2d(&grenade_target_direction, (real_vector2d *)&actor->input.facing_vector) >= 0.0f)
			{
				character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
				if (grenade_properties == NULL)
				{
				}
				else if (actor_combat_find_grenade_target(
					actor_index,
					&world_grenade_target,
					grenade_target_prop_index,
					&grenade_ignore_object_index))
				{
					if (!behavior_check_collateral_damage(
						actor_index,
						grenade_properties->enemy_radius,
						grenade_properties->collateral_damage_radius,
						&world_grenade_target,
						&grenade_enemy_count))
					{
						if (actor_combat_plan_grenade_trajectory(
							actor_index,
							grenade_properties->trajectory_type,
							grenade_target,
							grenade_target_prop_index,
							grenade_ignore_object_index,
							aim_at_prop))
						{
							result = true;
						}
					}
				}
			}
		}
	}

	return result;
}

bool behavior_try_to_throw_grenade(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	bool success = false;
	object_datum *unit = (object_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);

	if (!unit_is_busy(actor->meta.unit_index) && unit->object.current_body_damage == 0.0f)
	{
		success = behavior_plan_grenade_throw(
			actor_index,
			&actor->control.grenade_current_target,
			actor->control.grenade_current_prop_index,
			actor->control.grenade_aim_at_prop);
	}

	return success;
}

bool behavior_check_collateral_damage(
	long actor_index,
	real enemy_radius,
	real collateral_damage_radius,
	real_point3d const *target_point,
	short *enemy_count_ref)
{
	clump_datum *clump;
	real_point3d origin;
	real max_radius = MAX(enemy_radius, collateral_damage_radius);
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	bool friendly_hit = false;
	short num_enemies = 0;
	bool enemy;
	real collateral_radius_squared = SQR(max_radius);
	real enemy_radius_squared = SQR(enemy_radius);
	clump_iterator iterator;
	clump_actor_iterator clump_actor_iter;
	actor_datum *other;

	clump_iterator_new(&iterator);
	while ((clump = clump_iterator_next(&iterator)) != NULL)
	{
		enemy = game_team_is_enemy(actor->meta.team_index, clump->team_index);
		if (distance3d(&clump->position, target_point) < max_radius + 6.0)
		{
			clump_actor_iterator_new(&clump_actor_iter, clump);
			while ((other = clump_actor_iterator_next(&clump_actor_iter)) != NULL)
			{
				if (other->meta.unit_index != NONE)
				{
					object_get_origin(other->meta.unit_index, &origin);
					real distance_squared = distance_squared3d(target_point, &origin);
					if (enemy)
					{
						if (distance_squared < enemy_radius_squared)
						{
							num_enemies++;
						}
					}
					else if (distance_squared < collateral_radius_squared)
					{
						friendly_hit = true;
						break;
					}
				}
			}
		}
	}

	if (!friendly_hit && !game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
	{
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->unit_index != NONE)
			{
				object_datum *player_unit = (object_datum *)object_get_and_verify_type(player->unit_index, _object_mask_unit);
				real distance_squared = distance_squared3d(target_point, &player_unit->object.bounding_sphere_center);
				if (distance_squared < collateral_radius_squared)
				{
					friendly_hit = true;
					break;
				}
			}
		}
	}

	if (enemy_count_ref != NULL)
	{
		*enemy_count_ref = num_enemies;
	}

	return friendly_hit;
}

pursuit_location *actor_get_pursuit_location(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	pursuit_location *result = NULL;

	if (actor_executing(actor_index, _search_behavior) && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = DATUM_GET(prop_ref_data, actor->target.target_prop_index, prop_ref_datum);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			result = &view->pursuit_location;
		}
	}

	return result;
}

static short behavior_blind_panic_get_desire(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	short result;

	if (actor->meta.unit_index != NONE)
	{
		result = _desire_important;
	}
	else
	{
		result = _desire_none;
	}

	return result;
}

static bool behavior_blind_panic_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	bool result = false;

	if (actor->meta.unit_index != NONE)
	{
		data->blind_panic.ticks = (short)game_seconds_integer_to_ticks(10);
		data->blind_panic.direction = actor->input.facing_vector;
		data->blind_panic.direction.k = 0.0f;

		if (normalize3d(&data->blind_panic.direction) > 0.0f)
		{
			if (object_pathfinding_immediate(actor->meta.unit_index))
			{
				actor_find_pathfinding_location(actor_index);

				if (actor->input.pathfinding_sector_index != NONE)
				{
					pathfinding_data *pf_data = global_pathfinding_data_get();
					short const k_num_panic_directions = 8;
					real const k_panic_ray_distance = 5.0f;
					real best_weight = 0.0f;
					bool found = false;
					real_vector3d local_facing;
					real_vector3d best_direction;

					ai_reference_frame_inverse_transform_vector(actor->input.pathfinding_point.reference_frame, &actor->input.facing_vector, &local_facing);

					for (short direction_index = 0; direction_index < k_num_panic_directions; direction_index++)
					{
						real angle = (real)direction_index * (2.0f * _pi) / (real)k_num_panic_directions;
						real_vector3d direction = local_facing;
						rotate_vector_about_axis(&direction, global_up3d, sine(angle), cosine(angle));

						path_collision_result collision_result;
						pathfinding_test_ray2d(
							pf_data,
							&actor->input.pathfinding_point.point,
							actor->input.pathfinding_sector_index,
							NONE,
							&direction,
							k_panic_ray_distance,
							&collision_result);

						real weight = (dot_product3d(&local_facing, &direction) + 1.0f) * (collision_result.t / k_panic_ray_distance);
						if (weight > best_weight)
						{
							best_weight = weight;
							best_direction = direction;
							found = true;
						}
					}

					if (found)
					{
						ai_reference_frame_inverse_transform_vector(actor->input.pathfinding_point.reference_frame, &best_direction, &data->blind_panic.direction);
					}
				}
			}

			unit_start_running_blindly(actor->meta.unit_index);

			if (unit_action_get_current_posture(actor->meta.unit_index) != _unit_posture_none)
			{
				unit_action_submit(actor->meta.unit_index, _unit_action_posture_exit);
			}

			result = true;
		}
	}

	return result;
}

static void behavior_blind_panic_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	unit_stop_running_blindly(actor->meta.unit_index);
}

static short behavior_blind_panic_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = _actor_action_continue;

	data->blind_panic.ticks--;
	if (data->blind_panic.ticks <= 0)
	{
		result = _actor_action_null;
	}
	else if (data->blind_panic.ticks > game_seconds_to_ticks_round(0.5f))
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		if (actor->meta.unit_index != NONE)
		{
			object_datum *unit = (object_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
			bool projectiles_attached = false;
			long child_object_index = unit->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				object_datum *child_object = (object_datum *)object_get_and_verify_type(child_object_index, NONE);
				if (child_object->object.object_identifier.get_type() == _object_type_projectile)
				{
					projectiles_attached = true;
					break;
				}
				child_object_index = child_object->object.next_object_index;
			}

			if (!projectiles_attached)
			{
				data->blind_panic.ticks = (short)game_seconds_to_ticks_round(0.5f);
			}
		}
	}

	return result;
}

static bool behavior_blind_panic_perform(long actor_index, behavior_state *data)
{
	return true;
}

static void behavior_blind_panic_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	actor->orders.move.override_movement_direction_vector = data->blind_panic.direction;
	actor->orders.move.override_movement_type = _string_id_flee;
	actor->orders.move.override_movement_direction = true;
}
