#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior_misc.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_combat.cpp"

/* ---------- prototypes */

bool actor_combat_allow_special_fire_situation(long actor_index, short special_fire_situation);
void actor_get_weapon_vector(long actor_index, real_vector3d *weapon_vector);
static bool actor_combat_retarget_grenade(long actor_index, ai_point3d const *desired_grenade_target);
static bool actor_combat_reaim_grenade(long actor_index, real_point3d const *grenade_origin);
long actor_get_grenade_definition(short grenade_type);
static bool actor_combat_build_grenade_trajectory(short grenade_type, real_point3d const *grenade_origin, real velocity_ideal, real velocity_max, real_point3d const *desired_impact_point, real *optional_ballistic_fraction_min, bool lob, real_vector3d *aim_vector, real *aim_speed, real *arc_time, real_vector3d *arc_initial_velocity, real *arc_acceleration);
bool actor_target_get_target_point(long actor_index, long pref_index, real_point3d *world_position_ref, ai_point3d *target_position_ref);

/* ---------- code */

__declspec(noinline) void actor_get_gun_position(
	long actor_index,
	bool primary_trigger,
	real_point3d *gun_position)
{
	actor_datum *actor = actor_get(actor_index);

	/* an original bug: primary_trigger is ignored, so for the secondary trigger the position of the primary one is returned */
	if (actor->input.gunning_unit_index != NONE)
	{
		if (!unit_get_gun_position(actor->input.gunning_unit_index, true, gun_position))
		{
			unit_get_camera_position(actor->meta.unit_index, gun_position);
		}
	}
	else if (!unit_get_gun_position(actor->meta.unit_index, true, gun_position))
	{
		*gun_position = actor->input.position.head_position;
	}
}

bool actor_combat_allow_special_fire_situation(
	long actor_index,
	short special_fire_situation)
{
	actor_datum *actor = actor_get(actor_index);
	bool allow_special_firing = true;

	switch (special_fire_situation)
	{
	case _actor_special_fire_situation_strafing:
		{
			match_assert(THIS_FILE, 1267, actor->control.current_fire_target_type == _actor_fire_target_prop);

			prop_ref_datum *target_prop = PROP_REF_GET(actor->control.current_fire_target_prop_index);
			prop_state *state = prop_state_get(target_prop);

			if (state->vehicle_index != NONE)
			{
				allow_special_firing = true;
			}
			else if (PROP_GET(target_prop->prop_index)->player)
			{
				allow_special_firing = false;
			}
			else
			{
				short enemies_nearby = 0;
				actor_combat_check_collateral_damage(actor_index, 6.0f, 0.0f, &state->body_position, &enemies_nearby);
				allow_special_firing = enemies_nearby >= 3;
			}
		}
		break;
	}

	return allow_special_firing;
}

void actor_combat_fire_wildly(
	long actor_index,
	long fire_ticks)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.fire_state = _actor_fire_state_wild;
	actor->control.fire_state_timer = (short)fire_ticks;
}

void actor_combat_disable_bursts(
	long actor_index,
	long disable_timer)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.burst_disable_timer = (short)(actor->control.burst_disable_timer > disable_timer ? actor->control.burst_disable_timer : disable_timer);
}

bool actor_firing_blindly(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	return actor->control.fire_state == _actor_fire_state_wild;
}

bool actor_combat_currently_firing_burst(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool firing = false;

	if (actor->control.current_fire_target_type > _actor_fire_target_none)
	{
		firing = actor->control.fire_state == _actor_fire_state_bursting;
	}

	return firing;
}

bool actor_aim_projectile(
	long actor_index,
	real_point3d const *origin,
	real_vector3d *vector,
	real *desired_velocity,
	real *error_reference,
	long *aim_unit_index_ref)
{
	actor_datum *actor = actor_get(actor_index);
	long aim_unit_index = NONE;
	bool result = false;

	if (actor->control.fire_state == _actor_fire_state_wild)
	{
		result = true;
	}
	else if (actor->control.fire_state == _actor_fire_state_bursting)
	{
		result = true;
#ifdef DEBUG
		actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
		ACTOR_DEBUG_SET(actor_debug, aim_last_time, game_time_get());

		if (actor->control.current_fire_target_type == _actor_fire_target_prop &&
			actor->control.current_fire_target_prop_index != NONE)
		{
			prop_ref_datum *pref = PROP_REF_GET(actor->control.current_fire_target_prop_index);

			if (pref->status >= _prop_status_acknowledged)
			{
				aim_unit_index = pref->object_index;
			}
		}

		match_assert(THIS_FILE, 1379, vector);

		ACTOR_DEBUG_SET(actor_debug, aim_last_by_vector, actor->control.burst_aim_by_vector);
		ACTOR_DEBUG_SET(actor_debug, aim_last_origin, *origin);

		if (actor->control.burst_aim_by_vector)
		{
			*vector = actor->control.burst_aim_vector;
			if (desired_velocity != NULL)
			{
				*desired_velocity = actor->control.burst_aim_by_vector_velocity;
			}
		}
		else
		{
			ACTOR_DEBUG_SET(actor_debug, aim_last_target, actor->control.burst_target);
			vector_from_points3d(origin, &actor->control.burst_target, vector);
			normalize3d(vector);
		}

		match_assert_valid_real_normal3d(THIS_FILE, 1401, vector);

		ACTOR_DEBUG_SET(actor_debug, aim_last_vector, *vector);

		{
			real_vector3d weapon_vector;
			actor_get_weapon_vector(actor_index, &weapon_vector);

			if (dot_product3d(vector, &weapon_vector) < 0.8660254f)
			{
				bool rotate = true;
				real_vector3d rotation_axis;

				cross_product3d(&weapon_vector, vector, &rotation_axis);
				if (normalize3d(&rotation_axis) == 0.0f)
				{
					perpendicular3d(&weapon_vector, &rotation_axis);
					if (normalize3d(&rotation_axis) == 0.0f)
					{
						rotate = false;
					}
				}

				*vector = weapon_vector;
				if (rotate)
				{
					rotate_vector_about_axis(vector, &rotation_axis, 0.5f, 0.8660254f);
				}

				ACTOR_DEBUG_SET(actor_debug, aim_last_rotated, true);
				ACTOR_DEBUG_SET(actor_debug, aim_last_rotated_original_vector, weapon_vector);
				ACTOR_DEBUG_SET(actor_debug, aim_last_rotated_vector, *vector);
			}
			else
			{
				ACTOR_DEBUG_SET(actor_debug, aim_last_rotated, false);
			}
		}
		*error_reference = actor->control.burst_error;
	}

	if (aim_unit_index_ref != NULL)
	{
		*aim_unit_index_ref = aim_unit_index;
	}

	return result;
}

weapon_definition *actor_get_weapon_definition(
	long actor_index)
{
	struct weapon_definition *weapon_definition = NULL;
	long weapon_index = actor_get_weapon(actor_index);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition = weapon_definition_get(weapon->definition_index);
	}

	return weapon_definition;
}

__declspec(noinline) void actor_get_weapon_vector(
	long actor_index,
	real_vector3d *weapon_vector)
{
	actor_datum *actor = actor_get(actor_index);
	long unit_index = actor->meta.unit_index;
	bool locked = false;

	match_assert(THIS_FILE, 1479, weapon_vector);

	if (actor->input.gunner && actor->input.gunning_unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->input.gunning_unit_index);
		unit_index = actor->input.gunning_unit_index;

		if (object_get_type(actor->input.gunning_unit_index) == _object_type_vehicle)
		{
			struct vehicle_definition *vehicle_definition = vehicle_definition_get(unit->definition_index);
			match_assert(THIS_FILE, 1490, vehicle_definition);

			if (vehicle_definition->vehicle.flags.test(_vehicle_ai_weapon_cannot_rotate_bit))
			{
				unit_get_facing_vector(actor->input.gunning_unit_index, weapon_vector);
				locked = true;
			}
		}
	}

	if (!locked)
	{
		unit_get_aiming_vector(unit_index, weapon_vector);
		unit_clip_vector_to_aiming_screen_bounds(unit_index, weapon_vector, false);
	}
}

long actor_aim_grenade(
	long actor_index,
	real_point3d const *origin,
	real_vector3d *initial_velocity)
{
	actor_datum *actor = actor_get(actor_index);
	long aim_unit_index = NONE;

	if (actor->control.grenade_current_prop_index != NONE)
	{
		prop_ref_datum *target_prop = PROP_REF_GET(actor->control.grenade_current_prop_index);

		if (target_prop->status >= _prop_status_acknowledged)
		{
			aim_unit_index = target_prop->object_index;
		}

		if (target_prop->status > _prop_status_unacknowledged && actor->control.grenade_aim_at_prop)
		{
			prop_state *state = prop_state_get(target_prop);
			prop_find_pathfinding_location(actor->control.grenade_current_prop_index);

			ai_point3d new_desired_target = state->pathfinding_point;
			new_desired_target.point.z += 0.2f;

			actor_combat_retarget_grenade(actor_index, &new_desired_target);
		}
	}

	actor_combat_reaim_grenade(actor_index, origin);

	real_vector3d aim_vector = actor->control.grenade_current_aim_vector;

	if (actor->input.root_vehicle_index == NONE)
	{
		real_vector2d horizontal_aim_vector = *(real_vector2d *)&aim_vector;

		real horizontal_aim_vector_magnitude = normalize2d(&horizontal_aim_vector);
		if (horizontal_aim_vector_magnitude > 0.0f && dot_product2d((real_vector2d *)&actor->input.facing_vector, &horizontal_aim_vector) < 0.0f)
		{
			real_vector3d new_aim_vector = actor->input.facing_vector;
			bool rotate_left = cross_product2d((real_vector2d *)&actor->input.facing_vector, &horizontal_aim_vector) > 0.0f;

			rotate_vector_about_axis(&new_aim_vector, global_up3d, (real)(rotate_left ? 1 : -1) * 0.5f, 0.0f);

			if (normalize2d((real_vector2d *)&new_aim_vector) > 0.0f)
			{
				new_aim_vector.i *= horizontal_aim_vector_magnitude;
				new_aim_vector.j *= horizontal_aim_vector_magnitude;
			}
			else
			{
				new_aim_vector.i = aim_vector.i;
				new_aim_vector.j = aim_vector.j;
			}

			new_aim_vector.k = aim_vector.k;

			match_assert_valid_real_normal3d(THIS_FILE, 2206, &new_aim_vector);
			aim_vector = new_aim_vector;
		}
	}

	scale_vector3d(&aim_vector, actor->control.grenade_current_aim_speed, initial_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 2215, &aim_vector);

	return aim_unit_index;
}

static bool actor_combat_retarget_grenade(
	long actor_index,
	ai_point3d const *desired_grenade_target)
{
	actor_datum *actor = actor_get(actor_index);
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
	bool success = false;
	real_point3d world_target_point;

	ai_point_get_position(desired_grenade_target, &world_target_point);

	if (grenade_properties != NULL &&
		actor_combat_check_collateral_damage(
			actor_index,
			grenade_properties->enemy_radius,
			grenade_properties->collateral_damage_radius,
			&world_target_point,
			NULL))
	{
		actor->control.grenade_current_target = *desired_grenade_target;
		success = true;
	}

	return success;
}

static bool actor_combat_reaim_grenade(
	long actor_index,
	real_point3d const *grenade_origin)
{
	real_point3d world_target_point;
	real_vector3d aim_vector;
	real aim_speed;
	real arc_time;
	bool linear;
	bool success = false;
	actor_datum *actor = actor_get(actor_index);
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);

	if (grenade_properties == NULL)
	{
		goto exit;
	}

	ai_point_get_position(&actor->control.grenade_current_target, &world_target_point);

	{
		long projectile_definition_index = actor_get_grenade_definition(grenade_properties->grenade_type);
		match_assert(THIS_FILE, 1991, projectile_definition_index != NONE);

		if (projectile_aim(
			projectile_definition_index,
			grenade_origin,
			&world_target_point,
			NULL,
			NULL,
			NULL,
			&actor->control.grenade_current_aim_speed,
			actor->control.grenade_current_lob,
			&aim_vector,
			&aim_speed,
			&arc_time,
			NULL,
			&linear))
		{
			real_vector2d horizontal_aiming_direction = *(real_vector2d *)&aim_vector;

			if (normalize2d(&horizontal_aiming_direction) > 0.0f &&
				dot_product2d(&horizontal_aiming_direction, (real_vector2d *)&actor->input.facing_vector) > 0.8660254f)
			{
				real_vector3d arc_initial_velocity;
				scale_vector3d(&aim_vector, aim_speed, &arc_initial_velocity);

				real arc_acceleration = linear ? 0.0f : projectile_get_ballistic_acceleration(projectile_definition_index);

				if (ai_test_ballistic_line_of_fire(
					actor_index,
					grenade_origin,
					arc_time,
					&arc_initial_velocity,
					arc_acceleration,
					actor->control.grenade_current_ignore_object_index,
					actor->input.root_vehicle_index != NONE))
				{
					actor->control.grenade_current_aim_vector = aim_vector;
					actor->control.grenade_current_aim_speed = aim_speed;
					success = true;
				}
			}
		}
	}

exit:
	return success;
}

long actor_get_grenade_definition(
	short grenade_type)
{
	s_game_globals_grenade *grenade = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), grenades, grenade_type, s_game_globals_grenade);
	long defintion_index = NONE;

	if (grenade != NULL && grenade->projectile.index != NONE)
	{
		defintion_index = grenade->projectile.index;
	}

	return defintion_index;
}

bool actor_combat_find_grenade_target(
	long actor_index,
	real_point3d const *grenade_target,
	long grenade_target_prop_index,
	long *grenade_ignore_object_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);

	if (grenade_properties == NULL)
	{
		goto exit;
	}

	{
		real distance = distance3d(&actor->input.position.body_position, grenade_target);

		if (distance > grenade_properties->grenade_range_lower_bound &&
			distance < grenade_properties->grenade_range_upper_bound)
		{
			if (grenade_target_prop_index != NONE)
			{
				prop_ref_datum *target_prop = PROP_REF_GET(grenade_target_prop_index);
				prop_state *state = prop_state_get(target_prop);

				if (PROP_GET(target_prop->prop_index)->enemy &&
					!state->dead &&
					((target_prop->status >= _prop_status_acknowledged && target_prop->status <= _prop_status_becoming_orphaned) || uninspected_orphan(target_prop)))
				{
					*grenade_ignore_object_index = state->vehicle_index;
					success = true;
				}
			}
			else
			{
				success = true;
			}
		}
	}

exit:
	return success;
}

bool actor_combat_check_collateral_damage(
	long actor_index,
	real enemy_radius,
	real collateral_damage_radius,
	real_point3d const *target_point,
	short *enemy_count_reference)
{
	actor_datum *actor = actor_get(actor_index);
	real search_radius = enemy_radius > collateral_damage_radius ? enemy_radius : collateral_damage_radius;
	real enemy_radius_squared = SQR(enemy_radius);
	actor_datum *current_actor;
	real collateral_radius_squared = SQR(collateral_damage_radius);
	bool safe_target = true;
	short enemy_count = 0;

	actor_nearby_actors_iterator iterator;

	actor_nearby_actors_iterator_new(&iterator, target_point, search_radius, actor->meta.team_index, _actor_nearby_actors_all);

	while ((current_actor = actor_nearby_actors_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.team_index != current_actor->meta.team_index &&
			game_team_is_enemy(actor->meta.team_index, current_actor->meta.team_index))
		{
			if (iterator.actor_distance_squared < enemy_radius_squared)
			{
				if (current_actor->meta.swarm_index != NONE)
				{
					swarm_datum *swarm = DATUM_GET(swarm_data, current_actor->meta.swarm_index, swarm_datum);
					enemy_count += swarm->member_count;
				}
				else
				{
					enemy_count = enemy_count + 1;
				}
			}
		}
		else if (iterator.actor_distance_squared < collateral_radius_squared)
		{
			safe_target = false;
			break;
		}
	}

	if (safe_target)
	{
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->unit_index != NONE)
			{
				unit_datum *player_unit = unit_get(player->unit_index);
				real distance_squared = distance_squared3d(target_point, &player_unit->object.bounding_sphere_center);

				if (actor->meta.team_index != _campaign_team_player &&
					game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
				{
					if (distance_squared < enemy_radius_squared)
					{
						enemy_count = enemy_count + 1;
					}
				}
				else if (distance_squared < collateral_radius_squared)
				{
					safe_target = false;
					break;
				}
			}
		}
	}

	if (enemy_count_reference != NULL)
	{
		*enemy_count_reference = enemy_count;
	}

	return safe_target;
}

bool actor_combat_plan_grenade_trajectory(
	long actor_index,
	short trajectory_type,
	ai_point3d const *grenade_target,
	long grenade_target_prop_index,
	long grenade_ignore_object_index,
	bool aim_at_prop)
{
	actor_datum *actor = actor_get(actor_index);
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
	bool success = false;
	real_point3d world_grenade_target;

	ai_point_get_position(grenade_target, &world_grenade_target);

	if (grenade_properties == NULL)
	{
		goto exit;
	}

	real_vector3d to_target;
	vector_from_points3d(&actor->input.position.body_position, &world_grenade_target, &to_target);

	if (normalize2d((real_vector2d *)&to_target) == 0.0f)
	{
		*(real_vector2d *)&to_target = *(real_vector2d *)&actor->input.facing_vector;
	}
	to_target.k = 0.0f;

	real_point3d origin;
	origin = actor->input.position.head_position;
	{
		real aim_speed;
		real arc_time;
		real_vector3d aim_vector;
		real_vector3d arc_initial_velocity;
		real arc_acceleration;

		if (actor_combat_build_grenade_trajectory(
			grenade_properties->grenade_type,
			&origin,
			grenade_properties->grenade_ideal_velocity,
			grenade_properties->grenade_maximum_velocity,
			&world_grenade_target,
			NULL,
			false,
			&aim_vector,
			&aim_speed,
			&arc_time,
			&arc_initial_velocity,
			&arc_acceleration))
		{
			if (ai_test_ballistic_line_of_fire(
				actor_index,
				&origin,
				arc_time,
				&arc_initial_velocity,
				arc_acceleration,
				grenade_ignore_object_index,
				actor->input.root_vehicle_index != NONE))
			{
				actor->control.grenade_request_ticks = (short)game_seconds_integer_to_ticks(1);
				actor->control.grenade_current_target = *grenade_target;
				actor->control.grenade_current_prop_index = grenade_target_prop_index;
				actor->control.grenade_current_ignore_object_index = grenade_ignore_object_index;
				actor->control.grenade_current_aim_vector = aim_vector;
				actor->control.grenade_current_aim_speed = aim_speed;
				actor->control.grenade_current_lob = false;
				actor->control.grenade_aim_at_prop = aim_at_prop;
				success = true;
			}
		}
	}

exit:
	return success;
}

static bool actor_combat_build_grenade_trajectory(
	short grenade_type,
	real_point3d const *grenade_origin,
	real velocity_ideal,
	real velocity_max,
	real_point3d const *desired_impact_point,
	real *optional_ballistic_fraction_min,
	bool lob,
	real_vector3d *aim_vector,
	real *aim_speed,
	real *arc_time,
	real_vector3d *arc_initial_velocity,
	real *arc_acceleration)
{
	bool success = false;

	/* an original bug: velocity_ideal is not used, so the ideal grenade velocity of the character has no effect */
	match_assert(THIS_FILE, 2055, grenade_origin && desired_impact_point && aim_vector && aim_speed);

	long projectile_definition_index = actor_get_grenade_definition(grenade_type);
	real min_velocity;

	if (projectile_definition_index != NONE)
	{
		bool linear = false;

		if (projectile_aim(
			projectile_definition_index,
			grenade_origin,
			desired_impact_point,
			&velocity_max,
			&min_velocity,
			optional_ballistic_fraction_min,
			NULL,
			lob,
			aim_vector,
			aim_speed,
			arc_time,
			NULL,
			&linear))
		{
			success = true;
		}

		if (!success && min_velocity > 0.0f && min_velocity < velocity_max)
		{
			min_velocity += 0.01f;

			if (projectile_aim(
				projectile_definition_index,
				grenade_origin,
				desired_impact_point,
				&min_velocity,
				NULL,
				optional_ballistic_fraction_min,
				NULL,
				lob,
				aim_vector,
				aim_speed,
				arc_time,
				NULL,
				&linear))
			{
				success = true;
			}
		}

		if (success)
		{
			if (arc_initial_velocity != NULL)
			{
				scale_vector3d(aim_vector, *aim_speed, arc_initial_velocity);
			}

			if (arc_acceleration != NULL)
			{
				*arc_acceleration = linear ? 0.0f : projectile_get_ballistic_acceleration(projectile_definition_index);
			}
		}
	}

	return success;
}

bool actor_weapon_aim(
	long actor_index,
	long weapon_index,
	short barrel_index,
	real_point3d const *origin,
	real_point3d const *target_point,
	bool lob,
	real_vector3d *result_aim_vector,
	real *result_ticks,
	real *result_distance,
	real *result_velocity,
	bool *result_linear)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
	bool result = false;

	if (weapon_properties != NULL)
	{
		real ballistic_fraction = 0.0f;
		bool ballistic = false;
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		bool barrel_index_valid = barrel_index >= 0 && barrel_index < weapon_definition->weapon.barrels.count;
		if (barrel_index_valid)
		{
			weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.barrels, barrel_index, weapon_barrel_definition);
			actor_datum *actor = actor_get(actor_index);

			if (barrel_definition->projectile.index != NONE)
			{
				projectile_definition *projectile_definition = projectile_definition_get(barrel_definition->projectile.index);

				if (projectile_definition->projectile.flags.test(_projectile_aim_ballistic_bit) && projectile_definition->projectile.air_gravity_scale > 0.0f)
				{
					real range = distance3d(origin, target_point);
					real max_fraction = 1.0f - PIN(weapon_properties->max_ballistic_fraction, 0.0f, 1.0f);
					real min_fraction = 1.0f - PIN(weapon_properties->min_ballistic_fraction, 0.0f, 1.0f);

					if (range >= weapon_properties->max_ballistic_range)
					{
						ballistic_fraction = max_fraction;
					}
					else if (range <= weapon_properties->min_ballistic_range)
					{
						ballistic_fraction = min_fraction;
					}
					else
					{
						ballistic_fraction = min_fraction + (max_fraction - min_fraction) * (range - weapon_properties->min_ballistic_range) / (weapon_properties->max_ballistic_range - weapon_properties->min_ballistic_range);
					}

					ballistic = true;
				}
			}

			if (!ballistic && actor->input.root_vehicle_index == NONE)
			{
				real_point3d approximate_head_position = actor->input.position.body_position;
				approximate_head_position.z = origin->z;

				result = weapon_aim(
					weapon_index,
					barrel_index,
					&approximate_head_position,
					target_point,
					ballistic ? &ballistic_fraction : NULL,
					lob,
					result_aim_vector,
					result_ticks,
					result_distance,
					result_velocity,
					result_linear);
			}
			else
			{
				result = weapon_aim(
					weapon_index,
					barrel_index,
					origin,
					target_point,
					ballistic ? &ballistic_fraction : NULL,
					lob,
					result_aim_vector,
					result_ticks,
					result_distance,
					result_velocity,
					result_linear);
			}
		}
	}

	return result;
}

bool actor_target_choose_target_marker(
	long actor_index,
	long object_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
	real best_score = 0.0f;
	string_id best_marker_name = _string_id_invalid;
	real_point3d object_position;

	if (object->object.object_identifier.get_type() == _object_type_biped &&
		((unit_datum *)object)->unit.player_index != NONE)
	{
		goto exit;
	}

	{
		object_get_origin(object_index, &object_position);

		if (weapon_properties != NULL &&
			distance_squared3d(&actor->input.position.body_position, &object_position) < SQR(weapon_properties->max_special_target_distance) &&
			match_assert_return(THIS_FILE, 2669, object_definition)->object.model.index != NONE)
		{
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

			if (model->targets.count > 0)
			{
				real_point3d gun_position;
				actor_get_gun_position(actor_index, true, &gun_position);

				for (short target_index = 0; target_index < model->targets.count; target_index++)
				{
					string_id marker_name;
					s_model_target *model_target = TAG_BLOCK_GET_ELEMENT(&model->targets, target_index, s_model_target);
					marker_name = model_target->marker_name;

					if (model_target->damage_section_index >= 0)
					{
						object_datum *local_object = object_get(object_index);
						match_assert(THIS_FILE, 2695, local_object);

						long damage_section_count;
						object_damage_section *damage_section;
						object_damage_section *object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, local_object, &local_object->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

						if (model_target->damage_section_index < damage_section_count)
						{
							damage_section = &object_damage_sections[model_target->damage_section_index];
							if (damage_section->current_damage == UNSIGNED_CHAR_MAX)
							{
								continue;
							}
						}
						else
						{
							continue;
						}
					}

					object_marker marker;
					if (object_get_markers_by_string_id(object_index, marker_name, &marker, 1) != 0)
					{
						real_vector3d target_to_gun;
						vector_from_points3d(&marker.matrix.position, &gun_position, &target_to_gun);

						if (normalize3d(&target_to_gun) != 0.0f)
						{
							real angle = angle_between_vectors3d(&marker.matrix.forward, &target_to_gun);

							if (angle < 0.5f * _pi && angle < model_target->cone_angle)
							{
								real score = 1.0f - angle / (0.5f * _pi);
								if (marker_name == actor->target.target_marker)
								{
									score += 0.3f;
								}

								if (score > best_score)
								{
									best_score = score;
									best_marker_name = marker_name;
								}
							}
						}
					}
				}
			}
		}
	}

exit:
	if (best_marker_name != _string_id_invalid)
	{
		actor->target.target_marker = best_marker_name;
		result = true;
	}
	else
	{
		actor->target.target_marker = _string_id_empty_string;
	}

	return result;
}

bool actor_target_get_target_point(
	long actor_index,
	long pref_index,
	real_point3d *world_position_ref,
	ai_point3d *target_position_ref)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_state *prop_state = prop_state_get(pref);
	bool success = false;
	short reference_frame_index = NONE;
	real_point3d world_target_position;

	if (target_position_ref != NULL)
	{
		prop_find_pathfinding_location(pref_index);
		reference_frame_index = prop_state->pathfinding_point.reference_frame;
	}

	if (actor->target.target_region_chosen_this_tick &&
		pref_index == actor->target.target_prop_index &&
		actor->target.target_marker != _string_id_empty_string)
	{
		long ultimate_parent = object_get_ultimate_parent(pref->object_index);
		object_marker marker;

		if (object_get_markers_by_string_id(ultimate_parent, actor->target.target_marker, &marker, 1) != 0)
		{
			world_target_position = marker.matrix.position;
			success = true;
		}
	}

	if (!success)
	{
		struct prop_state *target_prop_state = prop_state_get(pref);
		world_target_position = target_prop_state->center_of_mass;
		success = true;
	}

	if (success)
	{
		if (world_position_ref != NULL)
		{
			*world_position_ref = world_target_position;
		}

		if (target_position_ref != NULL)
		{
			success = ai_point_from_world_position(reference_frame_index, &world_target_position, target_position_ref);
		}
	}

	return success;
}

void actor_suppress_shooting(
	long actor_index,
	short ticks)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.suppress_shooting_ticks < ticks)
	{
		actor->control.suppress_shooting_ticks = ticks;
	}
}

void actor_handle_projectile_impact(
	long projectile_index,
	long hit_object_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	match_assert(THIS_FILE, 2828, projectile);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 2830, projectile_definition);

	if (!projectile_definition->projectile.flags.test(_projectile_aim_ballistic_bit))
	{
		object_datum *object = object_try_and_get(projectile->projectile.ignore_object_index);

		if (object != NULL && object->object.object_identifier.get_type() == _object_type_biped)
		{
			unit_datum *biped = (unit_datum *)object;

			if (biped->unit.actor_index != NONE)
			{
				actor_datum *actor = actor_get(biped->unit.actor_index);
				long time = game_time_get();

				if (!actor->control.moved_since_last_burst &&
					actor->control.last_burst_start_time > 0 &&
					actor->control.current_fire_target_type == _actor_fire_target_prop &&
					actor->control.current_fire_target_prop_index != NONE &&
					time - actor->control.last_burst_start_time >= projectile->projectile.time_of_flight_ticks)
				{
					bool blocked = true;

					if (projectile->projectile.odometer + 0.5f > actor->control.burst_distance)
					{
						blocked = false;
					}
					else if (object_try_and_get(hit_object_index) != NULL)
					{
						prop_ref_datum *target = PROP_REF_GET(actor->control.current_fire_target_prop_index);
						if (object_get_ultimate_parent(hit_object_index) == object_get_ultimate_parent(target->object_index))
						{
							blocked = false;
						}
					}

					if (blocked)
					{
						actor->control.blocked_projectiles_count++;
					}
					else
					{
						actor->control.blocked_projectiles_count -= 2;
						if (actor->control.blocked_projectiles_count < 0)
						{
							actor->control.blocked_projectiles_count = 0;
						}
					}
				}
			}
		}
	}
}

bool actor_firing_blocked(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	return actor->control.blocked_timer > game_seconds_integer_to_ticks(1) ||
		actor->control.blocked_projectiles_count > 6;
}




void actor_combat_find_nearby_target(
	real_point3d *target_point,
	real miss_distance)
{
	real_point3d cast_from_point;
	point_from_line3d(target_point, global_up3d, 1.5f, &cast_from_point);

	real_vector3d offset_vector;
	vector3d_from_angle(&offset_vector, _real_random_range(get_random_seed_address(), "ai-nearby-target", THIS_FILE, 0x642, -_pi, _pi));

	real_point3d new_target;
	point_from_line3d(&cast_from_point, &offset_vector, miss_distance, &new_target);

	{
		collision_result collision;
		if (collision_test_line(k_perception_early_out_collision_flags, target_point, &cast_from_point, NONE, NONE, &collision))
		{
			cast_from_point = *target_point;
		}

		if (collision_test_line(k_perception_collision_flags, &cast_from_point, &new_target, NONE, NONE, &collision))
		{
			real move_dist = MAX(0.0f, miss_distance * collision.t - 0.1f);
			point_from_line3d(&cast_from_point, &offset_vector, move_dist, &new_target);
		}
	}

	*target_point = new_target;
}
