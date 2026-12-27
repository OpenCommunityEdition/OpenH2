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

#define THIS_FILE "..\\ai\\actor_combat.cpp"

/* ---------- prototypes */

static bool actor_combat_enable_special_fire_situation(long actor_index, short special_fire_situation);
static bool actor_combat_allow_special_fire_situation(long actor_index, short special_fire_situation);
static void actor_get_weapon_vector(long actor_index, real_vector3d *weapon_vector);
bool character_firing_pattern_calculate(long actor_index, real accuracy, character_firing_pattern *firing_pattern);
static void actor_start_burst(long actor_index, character_weapon_properties *weapon_properties, character_firing_pattern *firing_pattern);
static void actor_combat_find_nearby_target(real_point3d *target_point, real miss_distance);
static void actor_start_pause(long actor_index, character_weapon_properties *weapon_properties, character_firing_pattern *firing_pattern);
static bool actor_start_first_burst_delay(long actor_index, character_weapon_properties *weapon_properties, character_firing_pattern *firing_pattern);
static bool actor_combat_retarget_grenade(long actor_index, ai_point3d const *desired_grenade_target);
static bool actor_combat_reaim_grenade(long actor_index, real_point3d const *grenade_origin);
static long actor_get_grenade_definition(short grenade_type);
static bool actor_combat_build_grenade_trajectory(short grenade_type, real_point3d const *grenade_origin, real velocity_ideal, real velocity_max, real_point3d const *desired_impact_point, real *optional_ballistic_fraction_min, bool lob, real_vector3d *aim_vector, real *aim_speed, real *arc_time, real_vector3d *arc_initial_velocity, real *arc_acceleration);
bool actor_target_get_target_point(long actor_index, long pref_index, real_point3d *world_position_ref, ai_point3d *target_position_ref);

/* ---------- code */

void actor_get_gun_position(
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

void actor_combat_update(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long weapon_index = actor_get_weapon(actor_index);
	long secondary_weapon_index = actor_get_secondary_weapon(actor_index);
	character_weapon_properties *weapon_properties = NULL;
	weapon_definition *weapon_definition = NULL;
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
	unit_datum *unit = NULL;
	short new_state = NONE;
	bool clear_to_fire = false;
	bool hold_burst_start = false;
	bool ranged_weapon = false;
	bool targeting_disallowed = false;
	bool new_target = false;
	weapon_datum *weapon = NULL;
	bool world_target_point_valid = false;
	character_firing_pattern firing_pattern;
	real_point3d gun_position;
	real_point3d world_target_point;

	if (actor->meta.unit_index != NONE)
	{
		unit = unit_get(actor->meta.unit_index);
	}

	actor->control.weapon_flags = 0;

	if (actor->control.moving)
	{
		actor->control.moved_since_last_burst = true;
		actor->control.blocked_projectiles_count = 0;
	}

#ifdef DEBUG
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
	short firing_decision = NONE;

	if (weapon_index != NONE)
	{
		weapon = weapon_get(weapon_index);
		weapon_definition = actor_get_weapon_definition(actor_index);
		weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);

		if (weapon != NULL && weapon->weapon.flags.test(_weapon_overheated_bit))
		{
			SET_BIT(actor->control.weapon_flags, _actor_weapon_overheated_bit, true);
		}
	}

	if (actor->orders.combat.shoot_at_target)
	{
		actor_unit_control_lower_weapon(actor_index, false);
	}
	else if (actor->orders.combat.lower_weapon)
	{
		actor_unit_control_lower_weapon(actor_index, true);
	}
	else if (actor->orders.combat.raise_weapon)
	{
		actor_unit_control_lower_weapon(actor_index, false);
	}
	else
	{
		bool lower = actor->state.combat_status < _actor_combat_status_certain;
		actor_unit_control_lower_weapon(actor_index, lower);
	}

	ranged_weapon = actor_has_ranged_weapon(actor_index);

	if (actor->control.fire_state_timer > 0)
	{
		actor->control.fire_state_timer = actor->control.fire_state_timer - 1;
	}
	if (actor->control.burst_disable_timer > 0)
	{
		actor->control.burst_disable_timer = actor->control.burst_disable_timer - 1;
	}
	if (actor->control.trigger_delay_timer > 0)
	{
		actor->control.trigger_delay_timer = actor->control.trigger_delay_timer - 1;
	}
	if (actor->control.special_fire_delay > 0)
	{
		actor->control.special_fire_delay = actor->control.special_fire_delay - 1;
	}
	if (actor->control.current_fire_target_type > _actor_fire_target_none)
	{
		actor->control.current_fire_target_timer++;
	}
	if (actor->control.suppress_shooting_ticks > 0)
	{
		actor->control.suppress_shooting_ticks = actor->control.suppress_shooting_ticks - 1;
	}

	if (unit != NULL && unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		object_datum *vehicle = (object_datum *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
		struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(THIS_FILE, 205, vehicle_definition);
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 207, vehicle_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		if (seat->flags.test(_unit_seat_ai_firing_disabled_at_full_acceleration_bit) && unit_acceleration_prevent_action(actor->meta.unit_index))
		{
			actor->control.current_fire_target_type = _actor_fire_target_none;
			targeting_disallowed = true;
			actor_say(_dialogue_vehicle_slow_down, actor_index, NONE, NONE, NULL);
		}
	}

	if (!targeting_disallowed && actor->control.fire_state != _actor_fire_state_bursting)
	{
		short desired_fire_target_type = _actor_fire_target_none;

		if (actor->orders.combat.shoot_at_target)
		{
			if (actor->orders.combat.use_manual_target_point)
			{
				desired_fire_target_type = _actor_fire_target_manual_point;
			}
			else if (actor->target.target_prop_index != NONE)
			{
				desired_fire_target_type = _actor_fire_target_prop;
			}
		}

		if (desired_fire_target_type != actor->control.current_fire_target_type)
		{
			new_target = true;
		}
		else if (desired_fire_target_type == _actor_fire_target_prop)
		{
			new_target = actor->target.target_prop_index != actor->control.current_fire_target_prop_index;
		}
		else if (desired_fire_target_type == _actor_fire_target_manual_point)
		{
			new_target = ai_distance_squared3d(&actor->control.current_fire_target_manual_point, &actor->orders.combat.target_point) > 0.25f;
		}

		if (new_target)
		{
			actor->control.current_fire_target_timer = 0;
		}

		actor->control.current_fire_target_type = desired_fire_target_type;

		if (desired_fire_target_type == _actor_fire_target_prop)
		{
			actor->control.current_fire_target_prop_index = actor->target.target_prop_index;
			match_assert(THIS_FILE, 268, actor->control.current_fire_target_prop_index != NONE);
		}
		else if (desired_fire_target_type == _actor_fire_target_manual_point)
		{
			actor->control.current_fire_target_manual_point = actor->orders.combat.target_point;
		}
	}

	actor->control.aiming_at_fire_target = false;
	actor_get_gun_position(actor_index, true, &gun_position);

	if (actor->control.grenade_request_ticks > 0)
	{
		bool grenade_success = false;

		if (behavior_try_to_throw_grenade(actor_index))
		{
			if (grenade_properties != NULL &&
				unit_get_grenade_count(actor->meta.unit_index, grenade_properties->grenade_type) == 0)
			{
				unit_add_grenade_type_to_inventory(actor->meta.unit_index, grenade_properties->grenade_type, 1);
			}

			if (actor_unit_control_throw_grenade(actor_index))
			{
				actor_say(_dialogue_throwing_grenade, actor_index, NONE, NONE, NULL);
				clump_notify_grenade_throw(actor_index, actor->meta.clump_index);
				actor->control.grenade_request_ticks = 0;
				clear_to_fire = false;
				grenade_success = true;
			}
		}

		if (!grenade_success)
		{
			actor->control.grenade_request_ticks--;

			if (AI_DEBUG_ENABLED(naimad_spew) && actor->control.grenade_request_ticks == 0)
			{
				error(_error_silent, "AI WARNING: Ran out of time for grenade throw!");
			}
		}
	}
	else if (actor->control.suppress_shooting_ticks > 0)
	{
		clear_to_fire = false;
	}
	else if (!actor_has_ranged_weapon(actor_index))
	{
		clear_to_fire = false;
	}
	else if (actor->control.weapon_lowered || !unit_animation_weapon_raised(actor->meta.unit_index))
	{
		clear_to_fire = false;
	}
	else if (actor->input.root_vehicle_index != NONE && actor->control.crouching)
	{
		clear_to_fire = false;
	}
	else if (unit != NULL && unit->object.object_identifier.get_type() == _object_type_biped && biped_is_stunned(actor->meta.unit_index))
	{
		clear_to_fire = false;
	}
	else if (actor->control.fire_state == _actor_fire_state_wild)
	{
		clear_to_fire = true;
	}
	else if (actor->state.suppress_combat)
	{
		clear_to_fire = false;
	}
	else if (weapon_properties == NULL)
	{
		clear_to_fire = false;
	}
	else if (unit != NULL && !actor->input.passenger && TEST_BIT(weapon_properties->flags, _character_weapon_crouch_to_shoot_bit) && unit->unit.crouch < 1.0f)
	{
		clear_to_fire = false;
	}
	else
	{
		match_assert(THIS_FILE, 364, weapon_index != NONE);

		if (weapon_properties->special_fire_mode > _actor_special_fire_mode_none)
		{
			real random_chance = weapon_properties->special_fire_chance;
			real delay_time = weapon_properties->special_fire_delay;
			bool allow_special_firing = true;

			if (actor->control.fire_state == _actor_fire_state_bursting ||
				actor->control.fire_state == _actor_fire_state_wild)
			{
				allow_special_firing = false;
			}
			else if (actor->control.special_fire_delay > 0 ||
				actor->control.special_fire_deny_attempts > 0)
			{
				allow_special_firing = false;
			}

			if (allow_special_firing)
			{
				delay_time *= game_difficulty_get_team_value(_game_difficulty_special_fire_delay_scale, actor->meta.team_index);

				switch (weapon_properties->special_fire_mode)
				{
				case _actor_special_fire_mode_overcharge:
					random_chance *= game_difficulty_get_team_value(_game_difficulty_overcharge_chance_scale, actor->meta.team_index);
					if (weapon_definition->weapon.barrels.count <= 0)
					{
						allow_special_firing = false;
					}
					break;

				case _actor_special_fire_mode_secondary:
					allow_special_firing = weapon_definition->weapon.barrels.count > 1;
					break;
				}
			}

			if (allow_special_firing)
			{
				allow_special_firing = actor_combat_enable_special_fire_situation(actor_index, weapon_properties->special_fire_situation);
			}

			if (allow_special_firing)
			{
				/* an original bug: random_chance and delay_time, scaled by the difficulty above, are not used here,
					so the difficulty has no effect on the chance and the delay of special fire */
				real random_delay_time = _real_random_range(get_random_seed_address(), "ai-fire-special-time", THIS_FILE, 0x19e, 0.0f, 1.5f) + weapon_properties->special_fire_delay;
				real random_value = _real_random(get_random_seed_address(), "ai-fire-special", THIS_FILE, 0x19f);

				actor->control.special_fire_delay = (short)game_seconds_to_ticks_round(random_delay_time);
				allow_special_firing = random_value < weapon_properties->special_fire_chance;
			}

			if (allow_special_firing)
			{
				allow_special_firing = actor_combat_allow_special_fire_situation(actor_index, weapon_properties->special_fire_situation);
			}

			if (allow_special_firing)
			{
				if (weapon_properties->special_fire_situation == _actor_special_fire_situation_strafing)
				{
					actor->control.special_fire_deny_attempts = 3;
				}

				switch (weapon_properties->special_fire_mode)
				{
				case _actor_special_fire_mode_overcharge:
					actor->control.overcharging_weapon = true;
					break;

				case _actor_special_fire_mode_secondary:
					actor->control.next_burst_secondary = true;
					break;
				}
			}
		}

		if (actor->control.current_fire_target_type > _actor_fire_target_none)
		{
			long line_of_sight_interval = game_seconds_to_ticks_round(0.33f);

			if (actor->control.current_fire_target_type == _actor_fire_target_prop)
			{
				prop_ref_datum *target_prop = PROP_REF_GET(actor->control.current_fire_target_prop_index);
				prop_state *state = prop_state_get(target_prop);
				prop_view *view = prop_view_get(target_prop);

				actor->control.current_fire_target_range = target_prop->distance;
				actor_target_get_target_point(actor_index, actor->control.current_fire_target_prop_index, &world_target_point, &actor->control.current_fire_target_position);
				world_target_point_valid = true;

				if (view != NULL)
				{
					actor->control.current_fire_target_line_of_sight = view->line_of_sight;
				}
				else if (actor->control.current_fire_target_timer % line_of_sight_interval == 0)
				{
					actor->control.current_fire_target_line_of_sight = ai_test_line_of_sight(
						&actor->input.position.head_position,
						actor->input.position.body_location.cluster_index,
						&world_target_point,
						NONE,
						_ai_line_of_sight_normal,
						false,
						NONE,
						actor->input.root_vehicle_index != NONE,
						true,
						NULL);
				}

				actor->control.current_fire_target_underwater = state->underwater;
				actor->control.current_fire_target_outside_active_area = true;

				if (state->body_location.cluster_index != NONE)
				{
					actor->control.current_fire_target_outside_active_area = !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 494, game_get_cluster_activation()), state->body_location.cluster_index);
				}
			}
			else
			{
				match_assert(THIS_FILE, 499, actor->control.current_fire_target_type == _actor_fire_target_manual_point);

				actor->control.current_fire_target_position = actor->control.current_fire_target_manual_point;
				actor->control.current_fire_target_range = ai_distance3d(&actor->control.current_fire_target_manual_point, &actor->input.position.head_position);
				actor->control.current_fire_target_underwater = false;
				actor->control.current_fire_target_outside_active_area = false;
				ai_point_get_position(&actor->control.current_fire_target_position, &world_target_point);
				world_target_point_valid = true;

				if (actor->control.current_fire_target_timer % line_of_sight_interval == 0)
				{
					actor->control.current_fire_target_line_of_sight = ai_test_line_of_sight(
						&actor->input.position.head_position,
						actor->input.position.body_location.cluster_index,
						&world_target_point,
						NONE,
						_ai_line_of_sight_normal,
						false,
						NONE,
						actor->input.root_vehicle_index != NONE,
						true,
						NULL);
				}
			}

			actor->control.current_fire_target_superballistic = false;
			actor->control.current_fire_target_bombardment = actor->orders.combat.bombard_target && weapon_properties->weapon_bombardment_range > 0.0f;

			if (!actor_weapon_aim(
				actor_index,
				weapon_index,
				0,
				&gun_position,
				&world_target_point,
				actor->control.current_fire_target_superballistic,
				&actor->control.current_fire_target_aim_vector,
				NULL,
				&actor->control.current_fire_target_distance,
				NULL,
				NULL))
			{
				actor->control.current_fire_target_type = _actor_fire_target_none;
			}
		}

		if (actor->control.current_fire_target_type == _actor_fire_target_none)
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_no_target;
		}
		else if (actor->control.current_fire_target_outside_active_area)
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_outside_active_region;
		}
		else if (!actor->orders.combat.override_firing_restrictions && actor->control.burst_disable_timer > 0)
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_disabled;
		}
		else if (actor_move_animation_busy(actor_index))
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_animation_busy;
		}
		else if (!actor->orders.combat.override_firing_restrictions && actor->input.in_midair && !actor->state.flying)
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_in_midair;
		}
		else if (actor->control.current_fire_target_underwater || actor->input.underwater)
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_underwater;
		}
		else if (!actor->control.aiming_succeeded || (!actor->orders.combat.use_manual_target_point && (!aiming_at_target(actor_index) || !looking_at_target(actor_index))))
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_wrong_target;
		}
		else if (actor->control.fire_state == _actor_fire_state_bursting)
		{
			clear_to_fire = true;
		}
		else
		{
			actor->control.current_fire_target_visible =
				actor->control.current_fire_target_line_of_sight == _ai_line_of_sight_clear ||
				actor->control.current_fire_target_line_of_sight == _ai_line_of_sight_occluded;

			if (!actor->orders.combat.disregard_visibility && !actor->control.current_fire_target_visible && !actor->control.current_fire_target_bombardment)
			{
				clear_to_fire = false;
				firing_decision = _firing_decision_not_visible;
			}
			else if (!actor->orders.combat.override_firing_restrictions && ranged_weapon && weapon_properties != NULL && actor->control.current_fire_target_range >= weapon_properties->maximum_firing_range)
			{
				clear_to_fire = false;
				firing_decision = _firing_decision_outside_range;
			}
			else if (!actor->orders.combat.override_firing_restrictions && ranged_weapon && weapon_properties != NULL && actor->control.current_fire_target_range <= weapon_properties->minimum_firing_range)
			{
				clear_to_fire = false;
				firing_decision = _firing_decision_outside_range;
			}
			else
			{
				clear_to_fire = true;
				actor->control.aiming_at_fire_target = true;
				ACTOR_DEBUG_SET(actor_debug, fire_alignment_time, game_time_get());

				real acceptable_firing_deviation;
				if (actor->control.current_fire_target_range < 1.5f)
				{
					acceptable_firing_deviation = 0.70710677f + (0.97f - 0.70710677f) * actor->control.current_fire_target_range / 1.5f;
				}
				else
				{
					acceptable_firing_deviation = 0.97f;
				}

				real_vector3d weapon_vector;
				actor_get_weapon_vector(actor_index, &weapon_vector);

				real current_firing_deviation = dot_product3d(&actor->control.current_fire_target_aim_vector, &weapon_vector);
				if (current_firing_deviation < acceptable_firing_deviation)
				{
					hold_burst_start = true;
				}

				ACTOR_DEBUG_SET(actor_debug, fire_alignment_weapon_vector, weapon_vector);
				ACTOR_DEBUG_SET(actor_debug, fire_alignment_aim_vector, actor->control.current_fire_target_aim_vector);
				ACTOR_DEBUG_SET(actor_debug, fire_alignment_threshold, acceptable_firing_deviation);
				ACTOR_DEBUG_SET(actor_debug, fire_alignment_dot_product, current_firing_deviation);
				ACTOR_DEBUG_SET(actor_debug, fire_alignment_aligned, current_firing_deviation >= acceptable_firing_deviation);
				ACTOR_DEBUG_SET(actor_debug, fire_alignment_ignored, false);
			}
		}
	}

	if (clear_to_fire &&
		actor->control.current_fire_target_type > _actor_fire_target_none &&
		world_target_point_valid &&
		weapon_definition->weapon.barrels.count > 0)
	{
		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.barrels, 0, weapon_barrel_definition);

		if (barrel_definition->projectile.index != NONE)
		{
			struct projectile_definition *projectile_definition = projectile_definition_get(barrel_definition->projectile.index);

			if (projectile_definition->projectile.danger_radius > 0.0f &&
				behavior_check_collateral_damage(actor_index, 0.0f, projectile_definition->projectile.danger_radius + 1.0f, &world_target_point, NULL))
			{
				clear_to_fire = false;
				firing_decision = _firing_decision_blocked;
			}
		}
	}

	if (!clear_to_fire)
	{
		actor->control.fire_state = _actor_fire_state_none;
	}

	if (actor->control.fire_state != _actor_fire_state_none)
	{
		match_assert(THIS_FILE, 747, firing_decision == NONE);

		switch (actor->control.fire_state)
		{
		case _actor_fire_state_wild:
			firing_decision = _firing_decision_firing_wildly;
			break;

		case _actor_fire_state_holding:
			firing_decision = actor->control.fire_state_timer == 0 ? _firing_decision_first_burst_align : _firing_decision_first_burst_delay;
			break;

		case _actor_fire_state_bursting:
			firing_decision = _firing_decision_bursting;
			break;

		case _actor_fire_state_pausing:
			firing_decision = actor->control.fire_state_timer == 0 ? _firing_decision_burst_pause_align : _firing_decision_burst_pause;
			break;

		default:
			match_vassert(THIS_FILE, 754, false, "halt()");
			break;
		}
	}

	switch (actor->control.fire_state)
	{
	case _actor_fire_state_none:
		if (clear_to_fire)
		{
			new_state = _actor_fire_state_holding;
		}
		break;

	case _actor_fire_state_holding:
		if (!hold_burst_start && actor->control.fire_state_timer == 0)
		{
			new_state = _actor_fire_state_bursting;
		}
		break;

	case _actor_fire_state_bursting:
		if (actor->control.fire_state_timer == 0)
		{
			new_state = _actor_fire_state_pausing;
		}
		break;

	case _actor_fire_state_pausing:
		if (!hold_burst_start && actor->control.fire_state_timer == 0)
		{
			new_state = _actor_fire_state_bursting;
		}
		break;

	case _actor_fire_state_wild:
		if (actor->control.fire_state_timer == 0)
		{
			new_state = _actor_fire_state_none;
		}
		break;

	default:
		match_vassert(THIS_FILE, 805, false, "halt()");
	}

	if (weapon_properties != NULL)
	{
		character_accuracy_parameters *accuracy_params;
		short difficulty = game_difficulty_level_get();

		switch (difficulty)
		{
		case _campaign_difficulty_level_impossible:
			accuracy_params = &weapon_properties->legendary_accuracy;
			break;

		case _campaign_difficulty_level_hard:
			accuracy_params = &weapon_properties->heroic_accuracy;
			break;

		default:
			accuracy_params = &weapon_properties->normal_accuracy;
			break;
		}

		if (new_target || actor->control.fire_state == _actor_fire_state_holding || actor->control.fire_state == _actor_fire_state_wild)
		{
			actor->control.accuracy = accuracy_params->starting_accuracy;
		}
		else if (actor->control.fire_state == _actor_fire_state_none)
		{
			actor->control.accuracy = accuracy_params->starting_accuracy;
		}
		else
		{
			real accuracy_delta = accuracy_params->ending_accuracy - accuracy_params->starting_accuracy;
			match_assert(THIS_FILE, 839, accuracy_params->accuracy_time>0.0f);
			accuracy_delta /= game_seconds_to_ticks_real(accuracy_params->accuracy_time);
			actor->control.accuracy += accuracy_delta;
		}

		actor->control.accuracy = PIN(actor->control.accuracy, 0.0f, accuracy_params->ending_accuracy);

		if (!character_firing_pattern_calculate(actor_index, actor->control.accuracy, &firing_pattern))
		{
			if (actor->control.fire_state == _actor_fire_state_none)
			{
				new_state = NONE;
			}
			else
			{
				new_state = _actor_fire_state_none;
			}
		}
	}

	if (new_state != NONE)
	{
		match_assert(THIS_FILE, 859, new_state!=actor->control.fire_state);

		switch (new_state)
		{
		case _actor_fire_state_holding:
			{
				bool delay = actor_start_first_burst_delay(actor_index, weapon_properties, &firing_pattern);
				if (!delay && !hold_burst_start)
				{
					new_state = _actor_fire_state_bursting;
					actor_start_burst(actor_index, weapon_properties, &firing_pattern);
				}
			}
			break;

		case _actor_fire_state_bursting:
			match_assert(THIS_FILE, 881, !hold_burst_start);
			actor_start_burst(actor_index, weapon_properties, &firing_pattern);
			break;

		case _actor_fire_state_pausing:
			actor_start_pause(actor_index, weapon_properties, &firing_pattern);
			break;
		}

		actor->control.fire_state = new_state;
	}

	if (weapon_properties != NULL)
	{
		bool shoot_primary = false;
		bool shoot_secondary = false;

		actor->control.burst_aim_by_vector = false;

		if (actor->control.fire_state == _actor_fire_state_wild)
		{
			shoot_primary = true;
			actor->control.last_burst_start_time = NONE;
		}
		else if (actor->control.fire_state == _actor_fire_state_bursting)
		{
			long line_of_fire_ignore_unit_index = NONE;
			real_vector3d fire_vector;

			match_assert(THIS_FILE, 911, weapon_index != NONE);

			ai_point_get_position(&actor->control.burst_initial_position, &actor->control.burst_origin);
			ACTOR_DEBUG_SET(actor_debug, burst_tracked_position, actor->control.burst_origin);
			ACTOR_DEBUG_SET(actor_debug, burst_lead_vector, *global_zero_vector3d);

			if (actor->control.current_fire_target_type == _actor_fire_target_prop)
			{
				prop_ref_datum *target_prop = PROP_REF_GET(actor->control.current_fire_target_prop_index);
				prop_state *state = prop_state_get(target_prop);

				ACTOR_DEBUG_SET(actor_debug, burst_last_known_position, state->center_of_mass);
				line_of_fire_ignore_unit_index = state->parent_object_index;

				{
					real target_track_fraction = firing_pattern.target_track_fraction;
					target_track_fraction += game_difficulty_get_value(_game_difficulty_target_tracking_bonus);
					target_track_fraction = MIN(1.0f, target_track_fraction);

					if (target_track_fraction > 0.0f && !actor->control.current_fire_target_bombardment)
					{
						real_point3d world_burst_initial_position;
						real_point3d current_target_position;
						real_vector3d target_motion;

						ai_point_get_position(&actor->control.burst_initial_position, &world_burst_initial_position);
						actor_target_get_target_point(actor_index, actor->control.current_fire_target_prop_index, &current_target_position, NULL);
						vector_from_points3d(&world_burst_initial_position, &current_target_position, &target_motion);
						point_from_line3d(&actor->control.burst_origin, &target_motion, firing_pattern.target_track_fraction, &actor->control.burst_origin);
					}
				}
				ACTOR_DEBUG_SET(actor_debug, burst_tracked_position, actor->control.burst_origin);

				{
					real target_lead_fraction = firing_pattern.target_lead_fraction;
					target_lead_fraction = MIN(1.0f, target_lead_fraction);

					if (target_lead_fraction > 0.0f)
					{
						real lead_time = weapon_estimate_time_to_target(
							weapon_index,
							actor->control.fire_burst_secondary ? 1 : 0,
							actor->control.current_fire_target_distance);
						real_vector3d lead_vector;

						scale_vector3d(&state->velocity, lead_time, &lead_vector);
						ACTOR_DEBUG_SET(actor_debug, burst_lead_vector, lead_vector);
						point_from_line3d(&actor->control.burst_origin, &lead_vector, firing_pattern.target_lead_fraction, &actor->control.burst_origin);
					}
				}
			}
			else
			{
				match_assert(THIS_FILE, 996, actor->control.current_fire_target_type == _actor_fire_target_manual_point);
				ACTOR_DEBUG_SET(actor_debug, burst_last_known_position, actor->control.burst_origin);
			}

			add_vectors3d(&actor->control.burst_adjustment, &actor->control.burst_relative_position, &actor->control.burst_relative_position);
			point_from_line3d(&actor->control.burst_origin, &actor->control.burst_relative_position, 1.0f, &actor->control.burst_target);

			if (actor->control.fire_burst_secondary)
			{
				actor_get_gun_position(actor_index, false, &gun_position);
			}

			{
				bool aim_linear;
				bool aiming_success;
				real calculated_velocity;

				{
					real target_distance_sq = distance_squared3d(&gun_position, &actor->control.burst_target);

					if (target_distance_sq < SQR(weapon_properties->minimum_firing_range))
					{
						real_vector3d gun_to_target;
						vector_from_points3d(&gun_position, &actor->control.burst_target, &gun_to_target);

						if (normalize3d(&gun_to_target) > 0.0f)
						{
							point_from_line3d(
								&actor->control.burst_target,
								&gun_to_target,
								weapon_properties->minimum_firing_range - sqrt(target_distance_sq),
								&actor->control.burst_target);
						}
					}
				}

				aiming_success = actor_weapon_aim(
					actor_index,
					weapon_index,
					actor->control.fire_burst_secondary ? 1 : 0,
					&gun_position,
					&actor->control.burst_target,
					actor->control.current_fire_target_superballistic,
					&actor->control.burst_aim_vector,
					NULL,
					NULL,
					&calculated_velocity,
					&aim_linear);

				match_assert(THIS_FILE, 1054, aiming_success);
				match_assert_valid_real_normal3d(THIS_FILE, 1055, &actor->control.burst_aim_vector);

				actor->control.burst_aim_by_vector = !aim_linear;
				if (actor->control.burst_aim_by_vector)
				{
					actor->control.burst_aim_by_vector_velocity = calculated_velocity;
				}
			}

			vector_from_points3d(&gun_position, &actor->control.burst_target, &fire_vector);
			long blocking_prop_index;

			if (ai_test_line_of_fire(actor_index, line_of_fire_ignore_unit_index, &gun_position, &fire_vector, &blocking_prop_index))
			{
				actor->control.blocked_timer = 0;

				if (actor->control.fire_burst_secondary)
				{
					shoot_secondary = true;
				}
				else
				{
					shoot_primary = true;
				}
			}
			else
			{
				if (actor->control.blocked_timer < game_seconds_integer_to_ticks(60))
				{
					actor->control.blocked_timer = actor->control.blocked_timer + 1;
				}
				actor->control.fire_state_timer = actor->control.fire_state_timer + 1;
				firing_decision = _firing_decision_blocked;
			}
		}

		{
			bool primary_trigger = false;
			bool secondary_trigger = false;
			real analog_trigger = 0.0f;

			if (shoot_primary)
			{
				real rate_of_fire = firing_pattern.rate_of_fire;

				if (ice_cream_flavor_available(_ice_cream_flavor_angry) && game_team_is_enemy(_campaign_team_player, actor->meta.team_index))
				{
					rate_of_fire *= 2.0f;
				}

				if (actor->control.overcharging_weapon)
				{
					actor->control.overcharging_weapon = false;
				}
				else if (rate_of_fire < _real_epsilon)
				{
					primary_trigger = true;
					analog_trigger = 1.0f;
				}
				else if (actor->control.trigger_delay_timer == 0)
				{
					primary_trigger = true;
					analog_trigger = 1.0f;
					ACTOR_DEBUG_SET(actor_debug, shooting_rof, rate_of_fire);
					short ticks_between_shots = (short)game_seconds_to_ticks_round(1.0f / rate_of_fire);
					actor->control.trigger_delay_timer = (short)MAX(2, ticks_between_shots);
				}
			}
			else if (shoot_secondary)
			{
				if (actor->control.overcharging_weapon)
				{
					actor->control.overcharging_weapon = false;
				}
				else
				{
					secondary_trigger = true;
				}
			}
			else if (actor->control.overcharging_weapon)
			{
				primary_trigger = true;
				analog_trigger = 1.0f;
			}

			SET_BIT(actor->output.control_flags, _unit_control_primary_weapon_primary_trigger_bit, primary_trigger);
			actor->output.analog_primary_trigger = analog_trigger;
			SET_BIT(actor->output.control_flags, _unit_control_primary_weapon_secondary_trigger_bit, secondary_trigger);

			if (secondary_weapon_index != NONE)
			{
				SET_BIT(actor->output.control_flags, _unit_control_secondary_weapon_primary_trigger_bit, primary_trigger);
				actor->output.analog_secondary_trigger = analog_trigger;
				SET_BIT(actor->output.control_flags, _unit_control_secondary_weapon_secondary_trigger_bit, secondary_trigger);
			}
		}
	}

	ACTOR_DEBUG_SET(actor_debug, firing_decision, firing_decision);
}

static bool actor_combat_enable_special_fire_situation(
	long actor_index,
	short special_fire_situation)
{
	actor_datum *actor = actor_get(actor_index);
	bool enable_special_firing = false;

	switch (special_fire_situation)
	{
	case _actor_special_fire_situation_enemy_visible:
		enable_special_firing = actor->control.current_fire_target_type == _actor_fire_target_prop &&
			target_get_prop_class(actor) >= _prop_class_visible_enemy;
		break;

	case _actor_special_fire_situation_enemy_out_of_sight:
		enable_special_firing = actor->control.current_fire_target_type == _actor_fire_target_none &&
			target_get_prop_class(actor) >= _prop_class_uninspected_orphan &&
			game_ticks_to_seconds((real)actor->target.since_any_target_visible_timer) >= 2.5f;
		break;

	case _actor_special_fire_situation_strafing:
		enable_special_firing = actor->control.current_fire_target_type == _actor_fire_target_prop &&
			target_get_prop_class(actor) >= _prop_class_visible_enemy &&
			actor->input.gunner;
		break;
	}

	return enable_special_firing;
}

static bool actor_combat_allow_special_fire_situation(
	long actor_index,
	short special_fire_situation)
{
	actor_datum *actor = actor_get(actor_index);
	bool allow_special_firing = true;

	switch (special_fire_situation)
	{
	case _actor_special_fire_situation_strafing:
		{
			match_assert(THIS_FILE, 1266, actor->control.current_fire_target_type == _actor_fire_target_prop);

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

		match_assert(THIS_FILE, 1378, vector);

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

		match_assert_valid_real_normal3d(THIS_FILE, 1400, vector);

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

static void actor_get_weapon_vector(
	long actor_index,
	real_vector3d *weapon_vector)
{
	actor_datum *actor = actor_get(actor_index);
	long unit_index = actor->meta.unit_index;
	bool locked = false;

	match_assert(THIS_FILE, 1478, weapon_vector);

	if (actor->input.gunner && actor->input.gunning_unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->input.gunning_unit_index);
		unit_index = actor->input.gunning_unit_index;

		if (object_get_type(actor->input.gunning_unit_index) == _object_type_vehicle)
		{
			struct vehicle_definition *vehicle_definition = vehicle_definition_get(unit->definition_index);
			match_assert(THIS_FILE, 1489, vehicle_definition);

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

bool character_firing_pattern_calculate(
	long actor_index,
	real accuracy,
	character_firing_pattern *firing_pattern)
{
	bool result = false;
	character_firing_pattern_properties *firing_properties = actor_firing_pattern_properties_get(actor_index);

	if (firing_properties != NULL)
	{
		if (firing_properties->firing_patterns.count > 0)
		{
			character_firing_pattern *pattern0 = TAG_BLOCK_GET_ELEMENT(&firing_properties->firing_patterns, 0, character_firing_pattern);
			result = true;

			if (firing_properties->firing_patterns.count < 2)
			{
				*firing_pattern = *pattern0;
			}
			else
			{
				character_firing_pattern *pattern1 = TAG_BLOCK_GET_ELEMENT(&firing_properties->firing_patterns, 1, character_firing_pattern);

				firing_pattern->rate_of_fire = (1.0f - accuracy) * pattern0->rate_of_fire + pattern1->rate_of_fire * accuracy;
				firing_pattern->target_track_fraction = (1.0f - accuracy) * pattern0->target_track_fraction + pattern1->target_track_fraction * accuracy;
				firing_pattern->target_lead_fraction = (1.0f - accuracy) * pattern0->target_lead_fraction + pattern1->target_lead_fraction * accuracy;
				firing_pattern->burst_origin_radius = (1.0f - accuracy) * pattern0->burst_origin_radius + pattern1->burst_origin_radius * accuracy;
				firing_pattern->burst_origin_angle = (1.0f - accuracy) * pattern0->burst_origin_angle + pattern1->burst_origin_angle * accuracy;
				firing_pattern->burst_return_length_lower_bound = (1.0f - accuracy) * pattern0->burst_return_length_lower_bound + pattern1->burst_return_length_lower_bound * accuracy;
				firing_pattern->burst_return_length_upper_bound = (1.0f - accuracy) * pattern0->burst_return_length_upper_bound + pattern1->burst_return_length_upper_bound * accuracy;
				firing_pattern->burst_return_angle = (1.0f - accuracy) * pattern0->burst_return_angle + pattern1->burst_return_angle * accuracy;
				firing_pattern->burst_duration_lower_bound = (1.0f - accuracy) * pattern0->burst_duration_lower_bound + pattern1->burst_duration_lower_bound * accuracy;
				firing_pattern->burst_duration_upper_bound = (1.0f - accuracy) * pattern0->burst_duration_upper_bound + pattern1->burst_duration_upper_bound * accuracy;
				firing_pattern->burst_separation_lower_bound = (1.0f - accuracy) * pattern0->burst_separation_lower_bound + pattern1->burst_separation_lower_bound * accuracy;
				firing_pattern->burst_separation_upper_bound = (1.0f - accuracy) * pattern0->burst_separation_upper_bound + pattern1->burst_separation_upper_bound * accuracy;
				firing_pattern->weapon_damage_modifier = (1.0f - accuracy) * pattern0->weapon_damage_modifier + pattern1->weapon_damage_modifier * accuracy;
				firing_pattern->projectile_error_angle = (1.0f - accuracy) * pattern0->projectile_error_angle + pattern1->projectile_error_angle * accuracy;
				firing_pattern->burst_maximum_angular_velocity = (1.0f - accuracy) * pattern0->burst_maximum_angular_velocity + pattern1->burst_maximum_angular_velocity * accuracy;
				firing_pattern->burst_maximum_error_angle = (1.0f - accuracy) * pattern0->burst_maximum_error_angle + pattern1->burst_maximum_error_angle * accuracy;
			}
		}
		else
		{
			long weapon_index = actor_get_weapon(actor_index);
			if (weapon_index != NONE)
			{
				actor_datum *actor = actor_get(actor_index);
				weapon_datum *weapon = weapon_get(weapon_index);
				long weapon_definition_index = weapon->definition_index;

				error(_error_silent, "AI WARNING: empty firing pattern block for weapon %s for character %s",
					tag_get_name(weapon_definition_index),
					tag_get_name(actor->meta.character_definition_index));
			}
		}
	}
	else
	{
		long weapon_index = actor_get_weapon(actor_index);
		if (weapon_index != NONE)
		{
			actor_datum *actor = actor_get(actor_index);
			weapon_datum *weapon = weapon_get(weapon_index);
			long weapon_definition_index = weapon->definition_index;

			error(_error_silent, "AI WARNING: No firing pattern found for weapon %s for character %s",
				tag_get_name(weapon_definition_index),
				tag_get_name(actor->meta.character_definition_index));
		}
	}

	return result;
}

static void actor_start_burst(
	long actor_index,
	character_weapon_properties *weapon_properties,
	character_firing_pattern *firing_pattern)
{
	actor_datum *actor = actor_get(actor_index);
	bool bombard = false;

	if (actor->control.next_burst_secondary &&
		!actor_combat_allow_special_fire_situation(actor_index, weapon_properties->special_fire_situation))
	{
		actor->control.next_burst_secondary = false;
	}

	actor->control.fire_burst_secondary = actor->control.next_burst_secondary;
	actor->control.next_burst_secondary = false;

	real burst_duration = _real_random_range(get_random_seed_address(), "ai-burst-time", THIS_FILE, 0x680, firing_pattern->burst_duration_lower_bound, firing_pattern->burst_duration_upper_bound);
	actor->control.fire_state_timer = (short)game_seconds_to_ticks_round(burst_duration);
	actor->control.last_burst_start_time = game_time_get();
	actor->control.moved_since_last_burst = actor->control.moving;
	actor->control.burst_error = firing_pattern->projectile_error_angle;
	actor->control.burst_damage_modifier = 0.0f;

	if (firing_pattern->weapon_damage_modifier > 0.0f)
	{
		actor->control.burst_damage_modifier = firing_pattern->weapon_damage_modifier;
	}

	if (actor->control.fire_burst_secondary || actor->control.overcharging_weapon)
	{
		if (weapon_properties->special_damage_modifier > 0.0f)
		{
			actor->control.burst_damage_modifier *= weapon_properties->special_damage_modifier;
		}
		actor->control.burst_error += weapon_properties->special_projectile_error;
	}

	if (weapon_properties->weapon_bombardment_range > 0.0f &&
		actor->control.current_fire_target_type == _actor_fire_target_prop)
	{
		prop_ref_datum *target_prop = PROP_REF_GET(actor->control.current_fire_target_prop_index);
		bombard = !(target_prop->status >= _prop_status_acknowledged && target_prop->visibility != 0);
	}

	{
		real_point3d origin;
		real_vector3d offset;
		real_vector3d adjustment;

		ai_point_get_position(&actor->control.current_fire_target_position, &origin);

		if (bombard)
		{
			actor_combat_find_nearby_target(&origin, weapon_properties->weapon_bombardment_range);
		}

		{
			real_vector3d x;
			real_vector3d y;
			real_vector3d z;

			vector_from_points3d(&actor->input.position.head_position, &origin, &z);
			set_real_vector3d(&y, 0.0f, 0.0f, 1.0f);
			cross_product3d(&z, &y, &x);
			normalize3d(&x);

			real distance = magnitude3d(&z);
			actor->control.burst_distance = distance;

			if (_random_boolean(get_random_seed_address(), "ai-burst-reverse", THIS_FILE, 0x6d6))
			{
				negate_vector3d(&x, &x);
			}

			{
				real cosine_offset_angle;
				real sine_offset_angle;
				real cosine_return_angle;
				real sine_return_angle;

				real pattern_origin_angle = firing_pattern->burst_origin_angle;
				real pattern_return_angle = firing_pattern->burst_return_angle;
				real pattern_origin_radius = firing_pattern->burst_origin_radius;
				real pattern_return_length_lower_bound = firing_pattern->burst_return_length_lower_bound;
				real pattern_return_length_upper_bound = firing_pattern->burst_return_length_upper_bound;
				real pattern_maximum_angular_velocity = firing_pattern->burst_maximum_angular_velocity;

				real offset_angle = _real_random_range(get_random_seed_address(), "ai-burst-offset-angle", THIS_FILE, 0x6ec, -pattern_origin_angle, pattern_origin_angle);
				real return_angle = offset_angle + _real_random_range(get_random_seed_address(), "ai-burst-return-angle", THIS_FILE, 0x6ef, -pattern_return_angle, pattern_return_angle);
				real return_radius = _real_random_range(get_random_seed_address(), "ai-burst-return-radius", THIS_FILE, 0x6f2, pattern_return_length_lower_bound, pattern_return_length_upper_bound);

				if (pattern_origin_radius > 0.0f && distance > 0.0f)
				{
					real angle = arctangent(pattern_origin_radius, distance);
					if (angle > firing_pattern->burst_maximum_error_angle)
					{
						pattern_origin_radius = tangent(firing_pattern->burst_maximum_error_angle) * distance;
					}
				}

				if (return_radius > 0.0f && distance > 0.0f)
				{
					real angle = arctangent(return_radius, distance);
					if (angle > 2.0f * firing_pattern->burst_maximum_error_angle)
					{
						return_radius = tangent(2.0f * firing_pattern->burst_maximum_error_angle) * distance;
					}
				}

				if (actor->control.fire_state_timer > 0 && pattern_maximum_angular_velocity > 0.0f)
				{
					real maximum_burst_angle = game_ticks_to_seconds((real)actor->control.fire_state_timer) * pattern_maximum_angular_velocity;
					maximum_burst_angle = MIN(maximum_burst_angle, 0.25f * _pi);

					real maximum_burst_size = tangent(maximum_burst_angle) * actor->control.current_fire_target_range;
					if (pattern_origin_radius > maximum_burst_size)
					{
						real burst_length_adjustment;

						if (pattern_origin_radius < maximum_burst_size * 1.5f)
						{
							burst_length_adjustment = pattern_origin_radius / maximum_burst_size;
							actor->control.fire_state_timer = (short)real_to_long_round((real)actor->control.fire_state_timer * burst_length_adjustment);
						}
						else
						{
							burst_length_adjustment = 1.5f;
							actor->control.fire_state_timer = (short)real_to_long_round((real)actor->control.fire_state_timer * burst_length_adjustment);
							maximum_burst_size *= burst_length_adjustment;
							return_radius *= maximum_burst_size / pattern_origin_radius;
							pattern_origin_radius = maximum_burst_size;
						}
					}
				}

				cosine_offset_angle = cosine(offset_angle);
				sine_offset_angle = sine(offset_angle);
				cosine_return_angle = cosine(return_angle);
				sine_return_angle = sine(return_angle);

				offset.i = (x.i * cosine_offset_angle + y.i * sine_offset_angle) * pattern_origin_radius;
				offset.j = (x.j * cosine_offset_angle + y.j * sine_offset_angle) * pattern_origin_radius;
				offset.k = (x.k * cosine_offset_angle + y.k * sine_offset_angle) * pattern_origin_radius;

				adjustment.i = -return_radius * (x.i * cosine_return_angle + y.i * sine_return_angle);
				adjustment.j = -return_radius * (x.j * cosine_return_angle + y.j * sine_return_angle);
				adjustment.k = -return_radius * (x.k * cosine_return_angle + y.k * sine_return_angle);
			}
		}

		if (actor->control.fire_state_timer > 0)
		{
			scale_vector3d(&adjustment, 1.0f / (real)actor->control.fire_state_timer, &adjustment);
		}

		actor->control.burst_initial_position = actor->control.current_fire_target_position;
		actor->control.burst_relative_position = offset;
		actor->control.burst_adjustment = adjustment;
		point_from_line3d(&origin, &actor->control.burst_relative_position, 1.0f, &actor->control.burst_target);
	}
}

static void actor_combat_find_nearby_target(
	real_point3d *target_point,
	real miss_distance)
{
	real_point3d cast_from_point;
	point_from_line3d(target_point, global_up3d, 1.5f, &cast_from_point);

	real_vector3d offset_vector;
	vector3d_from_angle(&offset_vector, _real_random_range(get_random_seed_address(), "ai-nearby-target", THIS_FILE, 0x641, -_pi, _pi));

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

static void actor_start_pause(
	long actor_index,
	character_weapon_properties *weapon_properties,
	character_firing_pattern *firing_pattern)
{
	actor_datum *actor = actor_get(actor_index);
	real burst_separation = _real_random_range(get_random_seed_address(), "ai-burst-separation", THIS_FILE, 0x753, firing_pattern->burst_separation_lower_bound, firing_pattern->burst_separation_upper_bound);

	burst_separation *= game_difficulty_get_team_value(_game_difficulty_burst_separation_delay_scale, actor->meta.team_index);
	actor->control.fire_state_timer = (short)game_seconds_to_ticks_round(burst_separation);
}

static bool actor_start_first_burst_delay(
	long actor_index,
	character_weapon_properties *weapon_properties,
	character_firing_pattern *firing_pattern)
{
	actor_datum *actor = actor_get(actor_index);
	bool fire_immediately = actor->orders.combat.override_firing_restrictions;

	if (actor->control.current_fire_target_type == _actor_fire_target_prop)
	{
		prop_ref_datum *target_prop = PROP_REF_GET(actor->control.current_fire_target_prop_index);
		if (target_prop->status >= _prop_status_orphan)
		{
			fire_immediately = true;
		}
	}

	if (fire_immediately || weapon_properties == NULL)
	{
		actor->control.fire_state_timer = 0;
	}
	else if (weapon_properties != NULL)
	{
		real first_burst_delay = _real_random_range(get_random_seed_address(), "ai-first-burst-delay", THIS_FILE, 0x775, weapon_properties->first_burst_delay_lower_bound, weapon_properties->first_burst_delay_upper_bound);
		first_burst_delay *= game_difficulty_get_value(_game_difficulty_new_target_delay_scale);
		actor->control.fire_state_timer = (short)game_seconds_to_ticks_round(first_burst_delay);
	}

	return !fire_immediately;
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

			match_assert_valid_real_normal3d(THIS_FILE, 0x896, &new_aim_vector);
			aim_vector = new_aim_vector;
		}
	}

	scale_vector3d(&aim_vector, actor->control.grenade_current_aim_speed, initial_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 0x89f, &aim_vector);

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
		match_assert(THIS_FILE, 1983, projectile_definition_index != NONE);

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

static long actor_get_grenade_definition(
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
			match_assert_return(THIS_FILE, 2661, object_definition)->object.model.index != NONE)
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
						match_assert(THIS_FILE, 2687, local_object);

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
	match_assert(THIS_FILE, 2820, projectile);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 2822, projectile_definition);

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
