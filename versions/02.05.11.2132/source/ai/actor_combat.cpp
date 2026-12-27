/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/character_definitions.h"
#include "ai/props.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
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
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\actor_combat.cpp"

#define ACTOR_COMBAT_FIRE_TARGET_MOVED_DISTANCE 0.5f
#define ACTOR_COMBAT_STRAFING_ENEMY_RADIUS 6.0f
#define ACTOR_COMBAT_GRENADE_TARGET_HEIGHT 0.2f
#define ACTOR_COMBAT_GUN_OFFSET_EPSILON 0.0001f

enum
{
	ACTOR_COMBAT_MINIMUM_TRIGGER_DELAY_TICKS = 2,
	ACTOR_COMBAT_SPECIAL_FIRE_DENY_ATTEMPTS = 3,
	ACTOR_COMBAT_STRAFING_MINIMUM_ENEMY_COUNT = 3,
	ACTOR_COMBAT_MANUAL_TARGET_LINE_OF_SIGHT_TICKS = 10,
	MAXIMUM_COLLATERAL_DAMAGE_ENEMY_ACTORS = 32,
	ACTOR_COMBAT_BLOCKED_COMMUNICATION_TICKS = 45,
	ACTOR_COMBAT_OUT_OF_SIGHT_TICKS = 75
};

/* ---------- prototypes */

static bool actor_combat_enable_special_fire_situation(long actor_index, short special_fire_situation);
static bool actor_combat_allow_special_fire_situation(long actor_index, short special_fire_situation);
static void actor_get_weapon_vector(long actor_index, real_vector3d *weapon_vector);
static void actor_combat_find_nearby_target(real_point3d *target_point, real miss_distance);
static void actor_start_burst(long actor_index);
static void actor_start_pause(long actor_index);
static bool actor_start_first_burst_delay(long actor_index, character_weapon_properties *weapon_properties);
static void actor_combat_get_firing_parameters(long actor_index, character_weapon_properties *weapon_properties, character_burst_geometry **burst_geometry_reference, actor_firing_pattern **firing_pattern_reference);
static projectile_definition *actor_get_grenade_definition(short grenade_type);
static bool actor_combat_retarget_grenade(long actor_index, real_point3d const *desired_grenade_target);
static bool actor_combat_reaim_grenade(long actor_index, real_point3d const *grenade_origin);
static bool actor_combat_build_grenade_trajectory(short grenade_type, real_point3d const *grenade_origin, real velocity_max, real_point3d const *desired_impact_point, real *optional_ballistic_fraction_min, bool lob, real_vector3d *aim_vector, real *aim_speed, real *arc_time, real_vector3d *arc_initial_velocity, real *arc_acceleration);

/* ---------- code */

void actor_combat_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long weapon_index = actor_get_weapon(actor_index);
	character_weapon_properties *weapon_properties = NULL;
	weapon_definition *weapon_definition = NULL;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		weapon_definition = actor_get_weapon_definition(actor_index);
		weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
	}

	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
	short new_state = NONE;
	bool clear_to_fire = false;
	bool hold_burst_start = false;
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
	short firing_decision = NONE;

	if (actor->control.fire_state_timer > 0)
	{
		actor->control.fire_state_timer -= 1;
	}

	if (actor->control.burst_disable_timer > 0)
	{
		actor->control.burst_disable_timer -= 1;
	}

	if (actor->control.trigger_delay_timer > 0)
	{
		actor->control.trigger_delay_timer -= 1;
	}

	if (actor->control.special_fire_delay > 0)
	{
		actor->control.special_fire_delay -= 1;
	}

	if (actor->control.current_fire_target_type > _actor_fire_target_none)
	{
		actor->control.current_fire_target_timer++;
	}

	if (actor->control.fire_state != _actor_fire_state_bursting)
	{
		short desired_fire_target_type = _actor_fire_target_none;
		bool new_target = false;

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
			new_target = distance_squared3d(&actor->orders.combat.target_point, &actor->control.current_fire_target_manual_point) >
				ACTOR_COMBAT_FIRE_TARGET_MOVED_DISTANCE * ACTOR_COMBAT_FIRE_TARGET_MOVED_DISTANCE;
		}

		if (new_target)
		{
			actor->control.current_fire_target_timer = 0;
		}

		actor->control.current_fire_target_type = desired_fire_target_type;

		if (desired_fire_target_type == _actor_fire_target_prop)
		{
			actor->control.current_fire_target_prop_index = actor->target.target_prop_index;
			match_assert(THIS_FILE, 144, actor->control.current_fire_target_prop_index != NONE);
		}
		else if (desired_fire_target_type == _actor_fire_target_manual_point)
		{
			actor->control.current_fire_target_manual_point = actor->orders.combat.target_point;
		}
	}

	actor->control.aiming_at_fire_target = false;
	actor->control.weapon_maximum_range = actor_has_ranged_weapon(actor_index) && weapon_properties ? weapon_properties->maximum_firing_range : 0.0f;

	if (actor->orders.combat.throw_grenade)
	{
		if (grenade_properties &&
			unit_get_grenade_count(actor->meta.unit_index, grenade_properties->grenade_type) == 0)
		{
			unit_add_grenade_type_to_inventory(actor->meta.unit_index, grenade_properties->grenade_type, 1);
		}

		actor_unit_control_throw_grenade(actor_index);
		ai_communication_event(_ai_communication_grenade_throwing, actor->meta.unit_index, NONE, NONE, NONE, NULL);
		clear_to_fire = false;
	}
	else if (!actor_has_ranged_weapon(actor_index))
	{
		clear_to_fire = false;
	}
	else if (actor->control.fire_state == _actor_fire_state_wild)
	{
		clear_to_fire = true;
	}
	else if (weapon_properties)
	{
		bool weapon_linear = true;

		match_assert(THIS_FILE, 184, weapon_index != NONE);

		if (weapon_properties->special_fire_mode > _actor_special_fire_mode_none)
		{
			real random_chance = weapon_properties->special_fire_chance;
			real delay_time = weapon_properties->special_fire_delay;
			bool allow_special_firing = true;

			if (actor->control.fire_state == _actor_fire_state_bursting || actor->control.fire_state == _actor_fire_state_wild)
			{
				allow_special_firing = false;
			}
			else if (actor->control.special_fire_delay > 0 || actor->control.special_fire_deny_attempts > 0)
			{
				allow_special_firing = false;
			}

			if (allow_special_firing)
			{
				weapon_datum *weapon = weapon_get(weapon_index);
				struct weapon_definition *special_weapon_definition = weapon_definition_get(weapon->definition_index);

				delay_time *= game_difficulty_get_team_value(_game_difficulty_special_fire_delay_scale, actor->meta.team_index);

				switch (weapon_properties->special_fire_mode)
				{
					case _actor_special_fire_mode_overcharge:
						random_chance *= game_difficulty_get_team_value(_game_difficulty_overcharge_chance_scale, actor->meta.team_index);

						if (special_weapon_definition->weapon.triggers.count <= 0)
						{
							allow_special_firing = false;
						}
						break;

					case _actor_special_fire_mode_secondary:
						allow_special_firing = special_weapon_definition->weapon.triggers.count > 1;
						break;
				}
			}

			if (allow_special_firing)
			{
				allow_special_firing = actor_combat_enable_special_fire_situation(actor_index, weapon_properties->special_fire_situation);
			}

			if (allow_special_firing)
			{
				real random_delay_time = _real_random_range(get_global_random_seed_address(), THIS_FILE, 238, 0.0f, 1.5f) + weapon_properties->special_fire_delay;
				real random_value = _real_random(get_global_random_seed_address(), THIS_FILE, 239);

				actor->control.special_fire_delay = (short)(random_delay_time * TICKS_PER_SECOND);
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
					actor->control.special_fire_deny_attempts = ACTOR_COMBAT_SPECIAL_FIRE_DENY_ATTEMPTS;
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
			if (actor->control.current_fire_target_type == _actor_fire_target_prop)
			{
				prop_ref_datum *target_prop = prop_ref_get(actor->control.current_fire_target_prop_index);
				prop_state *state = prop_state_get(target_prop);
				prop_view *view = prop_view_get(target_prop);
				actor->control.current_fire_target_range = target_prop->distance;
				actor->control.current_fire_target_position = state->center_of_mass;

				if (view)
				{
					actor->control.current_fire_target_line_of_sight = view->line_of_sight;
				}
				else if (actor->control.current_fire_target_timer % ACTOR_COMBAT_MANUAL_TARGET_LINE_OF_SIGHT_TICKS == 0)
				{
					actor->control.current_fire_target_line_of_sight = ai_test_line_of_sight(
						&actor->input.position.head_position,
						actor->input.position.body_location.cluster_index,
						&actor->control.current_fire_target_position,
						NONE,
						_ai_line_of_sight_normal,
						false,
						NONE,
						actor->input.vehicle_index != NONE,
						true);
				}

				actor->control.current_fire_target_underwater = state->underwater;

				{
					unsigned long const *combined_pvs = players_get_combined_pvs();
					actor->control.current_fire_target_outside_active_area = true;

					if (state->body_location.cluster_index != NONE)
					{
						actor->control.current_fire_target_outside_active_area = !BIT_VECTOR_TEST_FLAG(combined_pvs, state->body_location.cluster_index);
					}
				}
			}
			else
			{
				match_assert(THIS_FILE, 318, actor->control.current_fire_target_type == _actor_fire_target_manual_point);

				actor->control.current_fire_target_position = actor->control.current_fire_target_manual_point;
				actor->control.current_fire_target_range = distance3d(&actor->input.position.head_position, &actor->control.current_fire_target_manual_point);
				actor->control.current_fire_target_underwater = false;
				actor->control.current_fire_target_outside_active_area = false;

				if (actor->control.current_fire_target_timer % ACTOR_COMBAT_MANUAL_TARGET_LINE_OF_SIGHT_TICKS == 0)
				{
					actor->control.current_fire_target_line_of_sight = ai_test_line_of_sight(
						&actor->input.position.head_position,
						actor->input.position.body_location.cluster_index,
						&actor->control.current_fire_target_position,
						NONE,
						_ai_line_of_sight_normal,
						false,
						NONE,
						actor->input.vehicle_index != NONE,
						true);
				}
			}

			actor->control.current_fire_target_superballistic = false;

			if (weapon_properties->weapon_super_ballistic_range > 0.0f &&
				actor->control.current_fire_target_range > weapon_properties->weapon_super_ballistic_range)
			{
				actor->control.current_fire_target_superballistic = true;
			}

			actor->control.current_fire_target_bombardment = actor->orders.combat.bombard_target &&
				weapon_properties->weapon_bombardment_range > 0.0f;

			if (!weapon_aim(
				weapon_index,
				0,
				&actor->input.position.head_position,
				&actor->control.current_fire_target_position,
				actor->control.current_fire_target_superballistic,
				&actor->control.current_fire_target_aim_vector,
				NULL,
				&actor->control.current_fire_target_distance,
				&weapon_linear))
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
		else if (!actor->orders.combat.override_firing_restrictions &&
			actor->input.in_midair &&
			!actor->state.flying)
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_in_midair;
		}
		else if (actor->control.current_fire_target_underwater || actor->input.underwater)
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_underwater;
		}
		else if (weapon_definition &&
			weapon_definition->weapon.ai_minimum_target_range > 0.0f &&
			actor->control.current_fire_target_range < weapon_definition->weapon.ai_minimum_target_range)
		{
			clear_to_fire = false;
			firing_decision = _firing_decision_minimum_range;
		}
		else if ((!actor->orders.combat.use_manual_target_point && (!aiming_at_target(actor_index) || !looking_at_target(actor_index))) ||
			actor->control.aiming_away_from_primary)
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

			if (!actor->orders.combat.disregard_visibility &&
				!actor->control.current_fire_target_visible &&
				!actor->control.current_fire_target_bombardment)
			{
				clear_to_fire = false;
				firing_decision = _firing_decision_not_visible;
			}
			else if (!actor->orders.combat.override_firing_restrictions &&
				actor->control.current_fire_target_range >= actor->control.weapon_maximum_range)
			{
				clear_to_fire = false;
				firing_decision = _firing_decision_outside_range;
			}
			else
			{
				clear_to_fire = true;
				actor->control.aiming_at_fire_target = true;
				actor_debug->fire_alignment_time = game_time_get();

				{
					real_vector3d weapon_vector;
					real acceptable_firing_deviation;
					real current_firing_deviation;

					if (actor->control.current_fire_target_range < 1.5f)
					{
						acceptable_firing_deviation = (0.97f - 0.70710677f) * actor->control.current_fire_target_range / 1.5f + 0.70710677f;
					}
					else
					{
						acceptable_firing_deviation = 0.97f;
					}

					actor_get_weapon_vector(actor_index, &weapon_vector);
					current_firing_deviation = dot_product3d(&actor->control.current_fire_target_aim_vector, &weapon_vector);

					if (current_firing_deviation < acceptable_firing_deviation)
					{
						hold_burst_start = true;
					}

					actor_debug->fire_alignment_weapon_vector = weapon_vector;
					actor_debug->fire_alignment_aim_vector = actor->control.current_fire_target_aim_vector;
					actor_debug->fire_alignment_threshold = acceptable_firing_deviation;
					actor_debug->fire_alignment_dot_product = current_firing_deviation;
					actor_debug->fire_alignment_aligned = current_firing_deviation >= acceptable_firing_deviation;
					actor_debug->fire_alignment_ignored = false;
				}
			}
		}
	}

	if (!clear_to_fire)
	{
		actor->control.fire_state = _actor_fire_state_none;
	}

	if (actor->control.fire_state != _actor_fire_state_none)
	{
		match_assert(THIS_FILE, 573, firing_decision == NONE);

		switch (actor->control.fire_state)
		{
			case _actor_fire_state_wild:
				firing_decision = _firing_decision_firing_wildly;
				break;

			case _actor_fire_state_holding:
				firing_decision = actor->control.fire_state_timer ? _firing_decision_first_burst_delay : _firing_decision_first_burst_align;
				break;

			case _actor_fire_state_bursting:
				firing_decision = _firing_decision_bursting;
				break;

			case _actor_fire_state_pausing:
				firing_decision = actor->control.fire_state_timer ? _firing_decision_burst_pause : _firing_decision_burst_pause_align;
				break;

			default:
				match_vassert(THIS_FILE, 594, false, NULL);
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
			match_vassert(THIS_FILE, 638, false, NULL);
			break;
	}

	if (new_state != NONE)
	{
		match_assert(THIS_FILE, 644, new_state!=actor->control.fire_state);

		switch (new_state)
		{
			case _actor_fire_state_holding:
			{
				bool delay = actor_start_first_burst_delay(actor_index, weapon_properties);

				if (!delay && !hold_burst_start)
				{
					new_state = _actor_fire_state_bursting;
					actor_start_burst(actor_index);
				}
				break;
		}

		case _actor_fire_state_bursting:
			match_assert(THIS_FILE, 667, !hold_burst_start);
			actor_start_burst(actor_index);
			break;

		case _actor_fire_state_pausing:
			actor_start_pause(actor_index);
			break;
		}

		actor->control.fire_state = new_state;
	}

	if (weapon_properties)
	{
		bool shoot_primary = false;
		bool shoot_secondary = false;

		actor->control.burst_aim_by_vector = false;

		if (actor->control.fire_state == _actor_fire_state_wild)
		{
			shoot_primary = true;
		}
		else if (actor->control.fire_state == _actor_fire_state_bursting)
		{
			long line_of_fire_ignore_unit_index = NONE;
			long blocking_prop_index;
			real_point3d gun_position;
			real_vector3d fire_vector;

			match_assert(THIS_FILE, 697, weapon_index != NONE);

			actor->control.burst_origin = actor->control.burst_initial_position;
			actor_debug->burst_tracked_position = actor->control.burst_origin;
			actor_debug->burst_lead_vector = *global_zero_vector3d;

			if (actor->control.current_fire_target_type == _actor_fire_target_prop)
			{
				prop_ref_datum *target_prop = prop_ref_get(actor->control.current_fire_target_prop_index);
				prop_state *state = prop_state_get(target_prop);

				actor_debug->burst_last_known_position = state->center_of_mass;
				line_of_fire_ignore_unit_index = state->parent_object_index;

				{
					real target_track_fraction;

					target_track_fraction = weapon_properties->target_track_fraction;
					target_track_fraction += game_difficulty_get_team_value(_game_difficulty_target_tracking_bonus, actor->meta.team_index);
					target_track_fraction = MIN(1.0f, target_track_fraction);

					if (target_track_fraction > 0.0f && !actor->control.current_fire_target_bombardment)
					{
						real_vector3d target_motion;

						vector_from_points3d(&actor->control.burst_initial_position, &state->center_of_mass, &target_motion);
						point_from_line3d(&actor->control.burst_origin, &target_motion, (weapon_properties->target_track_fraction), &actor->control.burst_origin);
					}
				}

				actor_debug->burst_tracked_position = actor->control.burst_origin;

				{
					real target_lead_fraction;

					target_lead_fraction = weapon_properties->target_lead_fraction;
					target_lead_fraction += game_difficulty_get_team_value(_game_difficulty_target_leading_bonus, actor->meta.team_index);
					target_lead_fraction = MIN(1.0f, target_lead_fraction);

					if (target_lead_fraction > 0.0f)
					{
						real lead_time = weapon_estimate_time_to_target(weapon_index, actor->control.fire_burst_secondary ? 1 : 0, actor->control.current_fire_target_distance);
						real_vector3d lead_vector;

						scale_vector3d(&state->velocity, lead_time, &lead_vector);
						actor_debug->burst_lead_vector = lead_vector;
						point_from_line3d(&actor->control.burst_origin, &lead_vector, (weapon_properties->target_lead_fraction), &actor->control.burst_origin);
					}
				}
			}
			else
			{
				match_assert(THIS_FILE, 763, actor->control.current_fire_target_type == _actor_fire_target_manual_point);
				actor_debug->burst_last_known_position = actor->control.burst_origin;
			}

			add_vectors3d(&actor->control.burst_adjustment, &actor->control.burst_relative_position, &actor->control.burst_relative_position);
			point_from_line3d(&actor->control.burst_origin, &actor->control.burst_relative_position, 1.0f, &actor->control.burst_target);

			if (actor->input.vehicle_index != NONE)
			{
				unit_get_camera_position(actor->meta.unit_index, &gun_position);
			}
			else
			{
				real_vector3d *gun_offset = NULL;

				if (actor->control.crouching)
				{
					if (magnitude_squared3d(&weapon_properties->gun_offset_crouch) > ACTOR_COMBAT_GUN_OFFSET_EPSILON)
					{
						gun_offset = &weapon_properties->gun_offset_crouch;
					}
				}
				else
				{
					if (magnitude_squared3d(&weapon_properties->gun_offset_stand) > ACTOR_COMBAT_GUN_OFFSET_EPSILON)
					{
						gun_offset = &weapon_properties->gun_offset_stand;
					}
				}

				if (!gun_offset)
				{
					gun_position = actor->input.position.head_position;
				}
				else
				{
					real_vector3d horizontal_aiming_vector;

					vector_from_points3d(&actor->control.burst_target, &actor->input.position.body_position, &horizontal_aiming_vector);

					if (normalize2d((real_vector2d *)&horizontal_aiming_vector) > 0.0f)
					{
						horizontal_aiming_vector.k = 0.0f;
					}
					else
					{
						horizontal_aiming_vector = actor->input.facing_vector;
					}

					unit_estimate_position(
						actor->meta.unit_index,
						_unit_estimate_gun_position,
						&actor->input.position.body_position,
						&horizontal_aiming_vector,
						gun_offset,
						&gun_position);
				}
			}

			{
				bool aiming_success;
				bool aim_linear;

				aiming_success = weapon_aim(
					weapon_index,
					actor->control.fire_burst_secondary ? 1 : 0,
					&gun_position,
					&actor->control.burst_target,
					actor->control.current_fire_target_superballistic,
					&actor->control.burst_aim_vector,
					NULL,
					NULL,
					&aim_linear);
				match_assert(THIS_FILE, 846, aiming_success);
				match_assert_valid_real_normal3d(THIS_FILE, 847, &actor->control.burst_aim_vector);

				actor->control.burst_aim_by_vector = !aim_linear;
				vector_from_points3d(&gun_position, &actor->control.burst_target, &fire_vector);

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
					actor->control.blocked_timer += 1;
					actor->control.fire_state_timer += 1;
					firing_decision = _firing_decision_blocked;

					if (actor->control.blocked_timer >= ACTOR_COMBAT_BLOCKED_COMMUNICATION_TICKS &&
						target_get_prop_class(actor) >= _prop_class_visible_enemy)
					{
						long blocking_unit_index = NONE;

						if (blocking_prop_index != NONE)
						{
							prop_ref_datum *target_prop = prop_ref_get(blocking_prop_index);

							blocking_unit_index = target_prop->object_index;
						}

						ai_communication_event(_ai_communication_blocked, actor->meta.unit_index, blocking_unit_index, _comm_hostility_friend, NONE, NULL);
						actor->control.blocked_timer = 0;
					}
				}
			}
		}

		{
			bool primary_trigger = false;
			bool secondary_trigger = false;
			real analog_trigger = 0.0f;

			if (shoot_primary)
			{
				real rate_of_fire = weapon_properties->rate_of_fire;

				if (actor->control.overcharging_weapon)
				{
					actor->control.overcharging_weapon = false;
				}
				else if (rate_of_fire == 0.0f)
				{
					primary_trigger = true;
					analog_trigger = 1.0f;
				}
				else if (actor->control.trigger_delay_timer == 0)
				{
					primary_trigger = true;
					analog_trigger = 1.0f;
					rate_of_fire *= game_difficulty_get_team_value(_game_difficulty_rate_of_fire_scale, actor->meta.team_index);

					character_burst_geometry *burst_geometry;
					actor_firing_pattern *firing_pattern = NULL;
					short delay;

					actor_combat_get_firing_parameters(actor_index, weapon_properties, &burst_geometry, &firing_pattern);

					if (firing_pattern && firing_pattern->rate_of_fire_modifier > 0.0f)
					{
						rate_of_fire *= firing_pattern->rate_of_fire_modifier;
					}

					actor_debug->shooting_rof = rate_of_fire;
					delay = (short)real_to_long_round(TICKS_PER_SECOND / rate_of_fire);
					actor->control.trigger_delay_timer = MAX(ACTOR_COMBAT_MINIMUM_TRIGGER_DELAY_TICKS, delay);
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

			actor_unit_control_primary_trigger(actor_index, primary_trigger, analog_trigger);
			actor_unit_control_secondary_trigger(actor_index, secondary_trigger);
		}
	}

	actor_debug->firing_decision = firing_decision;
}

static bool actor_combat_enable_special_fire_situation(long actor_index, short special_fire_situation)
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
				actor->target.target_really_alive &&
				actor->target.since_any_target_visible_timer >= ACTOR_COMBAT_OUT_OF_SIGHT_TICKS;
			break;

		case _actor_special_fire_situation_strafing:
			enable_special_firing = actor->control.current_fire_target_type == _actor_fire_target_prop &&
				target_get_prop_class(actor) >= _prop_class_visible_enemy &&
				actor->input.vehicle_gunner;
			break;
	}

	return enable_special_firing;
}

static bool actor_combat_allow_special_fire_situation(long actor_index, short special_fire_situation)
{
	actor_datum *actor = actor_get(actor_index);
	bool allow_special_firing = true;

	switch (special_fire_situation)
	{
		case _actor_special_fire_situation_strafing:
		{
			prop_ref_datum *target_prop;
			prop_state *state;

			match_assert(THIS_FILE, 1029, actor->control.current_fire_target_type == _actor_fire_target_prop);

			target_prop = prop_ref_get(actor->control.current_fire_target_prop_index);
			state = prop_state_get(target_prop);

			if (state->vehicle_index != NONE)
			{
				allow_special_firing = true;
			}
			else if (prop_get(target_prop->prop_index)->player)
			{
				allow_special_firing = false;
			}
			else
			{
				short enemies_nearby = 0;

				actor_combat_check_collateral_damage(actor_index, ACTOR_COMBAT_STRAFING_ENEMY_RADIUS, 0.0f, &state->body_position, &enemies_nearby);
				allow_special_firing = enemies_nearby >= ACTOR_COMBAT_STRAFING_MINIMUM_ENEMY_COUNT;
			}
			break;
	}
	}

	return allow_special_firing;
}

void actor_combat_fire_wildly(long actor_index, long fire_ticks)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.fire_state = _actor_fire_state_wild;
	actor->control.fire_state_timer = (short)fire_ticks;
}

void actor_combat_disable_bursts(long actor_index, long disable_timer)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.burst_disable_timer = (short)MAX(actor->control.burst_disable_timer, disable_timer);
}

bool actor_firing_blindly(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	return actor->control.fire_state == _actor_fire_state_wild;
}

bool actor_combat_currently_firing_burst(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool firing = false;

	if (actor->control.current_fire_target_type > _actor_fire_target_none)
	{
		firing = actor->control.fire_state == _actor_fire_state_bursting;
	}

	return firing;
}

long actor_aim_projectile(long actor_index, real_point3d const *origin, real_vector3d *vector, real *error_reference)
{
	actor_datum *actor = actor_get(actor_index);
	long aim_unit_index = NONE;

	if (actor->control.fire_state == _actor_fire_state_bursting)
	{
		actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

		actor_debug->aim_last_time = game_time_get();

		if (actor->control.current_fire_target_type == _actor_fire_target_prop && actor->control.current_fire_target_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(actor->control.current_fire_target_prop_index);

			if (prop_acknowledged(pref))
			{
				aim_unit_index = pref->object_index;
			}
		}

		match_assert(THIS_FILE, 1133, vector);

		actor_debug->aim_last_by_vector = actor->control.burst_aim_by_vector;
		actor_debug->aim_last_origin = *origin;

		if (actor->control.burst_aim_by_vector)
		{
			*vector = actor->control.burst_aim_vector;
		}
		else
		{
			actor_debug->aim_last_target = actor->control.burst_target;
			vector_from_points3d(origin, &actor->control.burst_target, vector);
			normalize3d(vector);
		}

		match_assert_valid_real_normal3d(THIS_FILE, 1152, vector);

		actor_debug->aim_last_vector = *vector;

		{
			real_vector3d weapon_vector;

			actor_get_weapon_vector(actor_index, &weapon_vector);

			if (dot_product3d(vector, &weapon_vector) < 0.8660254f)
			{
				real_vector3d rotation_axis;
				bool rotate = true;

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

				actor_debug->aim_last_rotated = true;
				actor_debug->aim_last_rotated_original_vector = weapon_vector;
				actor_debug->aim_last_rotated_vector = *vector;
			}
			else
			{
				actor_debug->aim_last_rotated = false;
			}
		}

		*error_reference = actor->control.burst_error;
	}

	return aim_unit_index;
}

weapon_definition *actor_get_weapon_definition(long actor_index)
{
	weapon_definition *weapon_definition = NULL;
	long weapon_index = actor_get_weapon(actor_index);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		weapon_definition = weapon_definition_get(weapon->definition_index);
	}

	return weapon_definition;
}

static void actor_get_weapon_vector(long actor_index, real_vector3d *weapon_vector)
{
	actor_datum *actor = actor_get(actor_index);
	long unit_index = actor->meta.unit_index;
	bool locked = false;

	match_assert(THIS_FILE, 1228, weapon_vector);

	if (actor->input.vehicle_gunner)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

		unit_index = actor->input.vehicle_index;

		if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_ai_weapon_cannot_rotate_bit))
		{
			*weapon_vector = vehicle->object.forward;
			locked = true;
		}
	}

	if (!locked)
	{
		unit_get_aiming_vector(unit_index, weapon_vector);
		unit_clip_to_aiming_bounds(unit_index, weapon_vector, true);
	}
}

static void actor_combat_find_nearby_target(real_point3d *target_point, real miss_distance)
{
	real_vector3d offset_vector;
	real_point3d cast_from_point;
	real_point3d new_target;

	point_from_line3d(target_point, global_up3d, 1.5f, &cast_from_point);
	vector3d_from_angle(&offset_vector, _real_random_range(get_global_random_seed_address(), THIS_FILE, 1285, -_pi, _pi));
	point_from_line3d(&cast_from_point, &offset_vector, miss_distance, &new_target);

	{
		collision_result collision;

		if (collision_test_line(
			FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit) | FLAG(_collision_test_structure_bit),
			target_point,
			&cast_from_point,
			NONE,
			&collision))
		{
			cast_from_point = *target_point;
		}

		if (collision_test_line(
			FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit) | FLAG(_collision_test_structure_bit),
			&cast_from_point,
			&new_target,
			NONE,
			&collision))
		{
			real move_dist = MAX(0.0f, miss_distance * collision.t - 0.1f);

			point_from_line3d(&cast_from_point, &offset_vector, move_dist, &new_target);
		}
	}

	*target_point = new_target;
}

static void actor_start_burst(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
	character_burst_geometry *geometry = NULL;
	actor_firing_pattern *pattern = NULL;
	bool bombard = false;

	if (!weapon_properties)
	{
	}
	else
	{
		if (actor->control.next_burst_secondary &&
			!actor_combat_allow_special_fire_situation(actor_index, weapon_properties->special_fire_situation))
		{
			actor->control.next_burst_secondary = false;
		}

		actor->control.fire_burst_secondary = actor->control.next_burst_secondary;
		actor->control.next_burst_secondary = false;

		if (actor->input.vehicle_index == NONE)
		{
			actor->control.firing_while_moving = actor->input.in_midair || actor->control.moving;
		}
		else
		{
			vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
			actor->control.firing_while_moving = magnitude_squared3d(&vehicle->object.translational_velocity) > 1.0f;
		}

		actor->control.firing_at_new_target = false;
		actor_combat_get_firing_parameters(actor_index, weapon_properties, &geometry, &pattern);

		{
			real burst_duration;

			if (actor->orders.combat.override_burst_duration > 0.0f)
			{
				burst_duration = actor->orders.combat.override_burst_duration;
			}
			else
			{
				burst_duration = _real_random_range(get_global_random_seed_address(), THIS_FILE, 1378, geometry->burst_duration_lower_bound, geometry->burst_duration_upper_bound);

				if (pattern && pattern->burst_duration_modifier != 0.0f)
				{
					burst_duration *= pattern->burst_duration_modifier;
				}
			}

			actor->control.fire_state_timer = (short)(burst_duration * TICKS_PER_SECOND);
		}

		{
			real burst_error = weapon_properties->projectile_error_angle;
			burst_error *= game_difficulty_get_team_value(_game_difficulty_fire_projectile_error_scale, actor->meta.team_index);

			if (pattern && pattern->error_angle_modifier != 0.0f)
			{
				burst_error *= pattern->error_angle_modifier;
			}

			actor->control.burst_error = burst_error;
			actor->control.burst_damage_modifier = 0.0f;

			if (weapon_properties->weapon_damage_modifier > 0.0f)
			{
				actor->control.burst_damage_modifier = weapon_properties->weapon_damage_modifier;
			}

			if (actor->control.fire_burst_secondary || actor->control.overcharging_weapon)
			{
				if (weapon_properties->special_damage_modifier > 0.0f)
				{
					actor->control.burst_damage_modifier *= weapon_properties->special_damage_modifier;
				}

				actor->control.burst_error += weapon_properties->special_projectile_error;
			}
		}

		if (weapon_properties->weapon_bombardment_range > 0.0f &&
			actor->control.current_fire_target_type == _actor_fire_target_prop)
		{
			prop_ref_datum *target_prop = prop_ref_get(actor->control.current_fire_target_prop_index);

			bombard = !(prop_acknowledged(target_prop) && target_prop->perception != 0);
		}

		{
			real_point3d origin;
			real_vector3d offset;
			real_vector3d adjustment;

			origin = actor->control.current_fire_target_position;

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

				if (_random_boolean(get_global_random_seed_address(), THIS_FILE, 1511))
				{
					negate_vector3d(&x, &x);
				}

				{
					real offset_angle;
					real return_angle;
					real offset_radius;
					real return_radius;
					real cosine_offset_angle;
					real sine_offset_angle;
					real cosine_return_angle;
					real sine_return_angle;

					offset_angle = _real_random_range(get_global_random_seed_address(), THIS_FILE, 1526, -geometry->burst_origin_angle, geometry->burst_origin_angle);
					return_angle = _real_random_range(get_global_random_seed_address(), THIS_FILE, 1529, -geometry->burst_return_angle, geometry->burst_return_angle) + offset_angle;
					offset_radius = game_difficulty_get_team_value(_game_difficulty_burst_error_scale, actor->meta.team_index) * geometry->burst_origin_radius;
					return_radius = _real_random_range(get_global_random_seed_address(), THIS_FILE, 1535, geometry->burst_return_length_lower_bound, geometry->burst_return_length_upper_bound);
					return_radius *= game_difficulty_get_team_value(_game_difficulty_burst_error_scale, actor->meta.team_index);

					if (actor->control.fire_state_timer > 0 && geometry->burst_maximum_angular_velocity > 0.0f)
					{
						real maximum_burst_angle = (real)actor->control.fire_state_timer * geometry->burst_maximum_angular_velocity / TICKS_PER_SECOND;
						real maximum_burst_size;

						maximum_burst_angle = MIN(maximum_burst_angle, _pi / 4.0f);
						maximum_burst_size = tangent(maximum_burst_angle) * actor->control.current_fire_target_range;

						if (offset_radius > maximum_burst_size)
						{
							real burst_length_adjustment;

							if (offset_radius < maximum_burst_size * 1.5f)
							{
								burst_length_adjustment = offset_radius / maximum_burst_size;
								actor->control.fire_state_timer = (short)real_to_long_round((real)actor->control.fire_state_timer * burst_length_adjustment);
							}
							else
							{
								burst_length_adjustment = 1.5f;
								actor->control.fire_state_timer = (short)real_to_long_round((real)actor->control.fire_state_timer * burst_length_adjustment);
								maximum_burst_size *= burst_length_adjustment;
								return_radius *= maximum_burst_size / offset_radius;
								offset_radius = maximum_burst_size;
							}
						}
					}

					cosine_offset_angle = cosine(offset_angle);
					sine_offset_angle = sine(offset_angle);
					cosine_return_angle = cosine(return_angle);
					sine_return_angle = sine(return_angle);

					offset.i = (x.i * cosine_offset_angle + y.i * sine_offset_angle) * offset_radius;
					offset.j = (x.j * cosine_offset_angle + y.j * sine_offset_angle) * offset_radius;
					offset.k = (x.k * cosine_offset_angle + y.k * sine_offset_angle) * offset_radius;

					adjustment.i = -return_radius * (x.i * cosine_return_angle + y.i * sine_return_angle);
					adjustment.j = -return_radius * (x.j * cosine_return_angle + y.j * sine_return_angle);
					adjustment.k = -return_radius * (x.k * cosine_return_angle + y.k * sine_return_angle);

					if (actor->control.fire_state_timer > 0)
					{
						scale_vector3d(&adjustment, 1.0f / (real)actor->control.fire_state_timer, &adjustment);
					}
				}
			}

			actor->control.burst_initial_position = origin;
			actor->control.burst_relative_position = offset;
			actor->control.burst_adjustment = adjustment;
			point_from_line3d(&actor->control.burst_initial_position, &actor->control.burst_relative_position, 1.0f, &actor->control.burst_target);
		}

		if (actor->state.combat_status >= _actor_combat_status_visible)
		{
			short communication_type;
			bool is_ally = false;
			long target_unit_index = NONE;

			if (actor->control.current_fire_target_type == _actor_fire_target_prop)
			{
				prop_ref_datum *target_prop = prop_ref_get(actor->control.current_fire_target_prop_index);

				is_ally = prop_get(target_prop->prop_index)->ally;
				target_unit_index = target_prop->object_index;
			}

			if (actor->emotions.berserk)
			{
				communication_type = _ai_communication_shooting_berserk;
			}
			else if (is_ally)
			{
				communication_type = _ai_communication_shooting_traitor;
			}
			else if (actor->situation.visible_enemies >= 5)
			{
				communication_type = _ai_communication_shooting_group;
			}
			else if (actor->input.vehicle_gunner)
			{
				communication_type = _ai_communication_shooting_vehicle;
			}
			else
			{
				communication_type = _ai_communication_shooting;
			}

			ai_communication_event(communication_type, actor->meta.unit_index, target_unit_index, _comm_hostility_enemy, NONE, NULL);
		}
	}
}

static void actor_start_pause(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	character_burst_geometry *geometry = NULL;
	actor_firing_pattern *pattern = NULL;
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);

	if (!weapon_properties)
	{
	}
	else
	{
		actor_combat_get_firing_parameters(actor_index, weapon_properties, &geometry, &pattern);

		real burst_separation = _real_random_range(get_global_random_seed_address(), THIS_FILE, 1668, geometry->burst_separation_lower_bound, geometry->burst_separation_upper_bound);
		burst_separation *= game_difficulty_get_team_value(_game_difficulty_burst_separation_delay_scale, actor->meta.team_index);

		if (pattern && pattern->burst_separation_modifier != 0.0f)
		{
			burst_separation *= pattern->burst_separation_modifier;
		}

		actor->control.fire_state_timer = (short)(burst_separation * TICKS_PER_SECOND);
	}
}

static bool actor_start_first_burst_delay(long actor_index, character_weapon_properties *weapon_properties)
{
	actor_datum *actor = actor_get(actor_index);
	bool fire_immediately = actor->orders.combat.override_firing_restrictions;

	if (actor->control.current_fire_target_type == _actor_fire_target_prop)
	{
		prop_ref_datum *target_prop = prop_ref_get(actor->control.current_fire_target_prop_index);

		if (target_prop->status >= _prop_status_orphan)
		{
			fire_immediately = true;
		}
	}

	if (fire_immediately || !weapon_properties)
	{
		actor->control.fire_state_timer = 0;
	}
	else if (weapon_properties)
	{
		real first_burst_delay = _real_random_range(get_global_random_seed_address(), THIS_FILE, 1717, weapon_properties->first_burst_delay_lower_bound, weapon_properties->first_burst_delay_upper_bound);

		actor->control.fire_state_timer = (short)(first_burst_delay * TICKS_PER_SECOND);
	}

	return !fire_immediately;
}

static void actor_combat_get_firing_parameters(long actor_index, character_weapon_properties *weapon_properties, character_burst_geometry **burst_geometry_reference, actor_firing_pattern **firing_pattern_reference)
{
	character_burst_geometry *burst_geometry = &weapon_properties->burst_geometry;

	match_assert(THIS_FILE, 1752, burst_geometry_reference && firing_pattern_reference);

	*burst_geometry_reference = burst_geometry;
	*firing_pattern_reference = NULL;
}

static projectile_definition *actor_get_grenade_definition(short grenade_type)
{
	s_game_globals_grenade *grenade = scenario_get_game_globals()->grenades.count ? TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, grenade_type, s_game_globals_grenade) : NULL;
	projectile_definition *projectile_definition = NULL;

	if (grenade && grenade->projectile.index != NONE)
	{
		projectile_definition = projectile_definition_get(grenade->projectile.index);
	}

	return projectile_definition;
}

static bool actor_combat_retarget_grenade(long actor_index, real_point3d const *desired_grenade_target)
{
	actor_datum *actor = actor_get(actor_index);
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
	bool success = false;

	if (grenade_properties && actor_combat_check_collateral_damage(
		actor_index,
		grenade_properties->enemy_radius,
		grenade_properties->collateral_damage_radius,
		desired_grenade_target,
		NULL))
	{
		actor->control.grenade_current_target = *desired_grenade_target;
		success = true;
	}

	return success;
}

static bool actor_combat_reaim_grenade(long actor_index, real_point3d const *grenade_origin)
{
	real_vector3d aim_vector;
	real aim_speed;
	real arc_time;
	bool linear;
	bool success = false;
	actor_datum *actor = actor_get(actor_index);
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
	projectile_definition *projectile_definition;

	if (!grenade_properties)
	{
		goto exit;
	}

	projectile_definition = actor_get_grenade_definition(grenade_properties->grenade_type);

	match_assert(THIS_FILE, 1819, projectile_definition);

	if (projectile_aim(
		projectile_definition,
		grenade_origin,
		&actor->control.grenade_current_target,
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
		real_vector2d horizontal_aiming_direction;

		horizontal_aiming_direction.i = aim_vector.i;
		horizontal_aiming_direction.j = aim_vector.j;

		if (normalize2d(&horizontal_aiming_direction) > 0.0f &&
			dot_product2d(&horizontal_aiming_direction, (real_vector2d *)&actor->input.facing_vector) > 0.8660254f)
		{
			real_vector3d arc_initial_velocity;
			real arc_acceleration;

			scale_vector3d(&aim_vector, aim_speed, &arc_initial_velocity);
			arc_acceleration = linear ? 0.0f : projectile_get_ballistic_acceleration(projectile_definition);

			if (ai_test_ballistic_line_of_fire(
				actor_index,
				grenade_origin,
				arc_time,
				&arc_initial_velocity,
				arc_acceleration,
				actor->control.grenade_current_ignore_object_index,
				actor->input.vehicle_index != NONE))
			{
				actor->control.grenade_current_aim_vector = aim_vector;
				actor->control.grenade_current_aim_speed = aim_speed;
				success = true;
			}
		}
	}

exit:
	return success;
}

static bool actor_combat_build_grenade_trajectory(short grenade_type, real_point3d const *grenade_origin, real velocity_max, real_point3d const *desired_impact_point, real *optional_ballistic_fraction_min, bool lob, real_vector3d *aim_vector, real *aim_speed, real *arc_time, real_vector3d *arc_initial_velocity, real *arc_acceleration)
{
	bool success = false;
	projectile_definition *projectile_definition;

	match_assert(THIS_FILE, 1869, grenade_origin && desired_impact_point && aim_vector && aim_speed);

	projectile_definition = actor_get_grenade_definition(grenade_type);

	if (projectile_definition)
	{
		bool linear = false;

		if (projectile_aim(
			projectile_definition,
			grenade_origin,
			desired_impact_point,
			&velocity_max,
			NULL,
			optional_ballistic_fraction_min,
			NULL,
			false,
			aim_vector,
			aim_speed,
			arc_time,
			NULL,
			&linear))
		{
			success = true;

			if (arc_initial_velocity)
			{
				scale_vector3d(aim_vector, *aim_speed, arc_initial_velocity);
			}

			if (arc_acceleration)
			{
				*arc_acceleration = linear ? 0.0f : projectile_get_ballistic_acceleration(projectile_definition);
			}
		}
	}

	return success;
}

long actor_aim_grenade(long actor_index, real_point3d const *origin, real_vector3d *vector)
{
	actor_datum *actor = actor_get(actor_index);
	long aim_unit_index = NONE;
	real_vector3d aim_vector;

	if (actor->control.grenade_current_prop_index != NONE)
	{
		prop_ref_datum *target_prop = prop_ref_get(actor->control.grenade_current_prop_index);

		if (prop_acknowledged(target_prop))
		{
			aim_unit_index = target_prop->object_index;
		}

		if (target_prop->status > _prop_status_unacknowledged)
		{
			prop_state *state = prop_state_get(target_prop);
			real_point3d new_desired_target = state->body_position;

			new_desired_target.z += ACTOR_COMBAT_GRENADE_TARGET_HEIGHT;
			actor_combat_retarget_grenade(actor_index, &new_desired_target);
		}
	}

	actor_combat_reaim_grenade(actor_index, origin);
	aim_vector = actor->control.grenade_current_aim_vector;

	if (actor->input.vehicle_index == NONE)
	{
		real_vector2d horizontal_aim_vector = *(real_vector2d *)&aim_vector;
		real horizontal_aim_vector_magnitude = normalize2d(&horizontal_aim_vector);

		if (horizontal_aim_vector_magnitude > 0.0f &&
			dot_product2d((real_vector2d *)&actor->input.facing_vector, &horizontal_aim_vector) < 0.0f)
		{
			real_vector3d new_aim_vector = actor->input.facing_vector;
			bool rotate_left = cross_product2d((real_vector2d *)&actor->input.facing_vector, &horizontal_aim_vector) > 0.0f;

			rotate_vector_about_axis(&new_aim_vector, global_up3d, (rotate_left ? 1 : -1) * 0.5f, 0.0f);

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
			match_assert_valid_real_normal3d(THIS_FILE, 1966, &new_aim_vector);

			aim_vector = new_aim_vector;
		}
	}

	scale_vector3d(&aim_vector, actor->control.grenade_current_aim_speed, vector);
	match_assert_valid_real_vector3d(THIS_FILE, 1975, &aim_vector);

	return aim_unit_index;
}

bool actor_combat_find_grenade_target(long actor_index, real_point3d const *grenade_target, long grenade_target_prop_index, long *grenade_ignore_object_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);

	if (!grenade_properties)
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
				prop_ref_datum *target_prop = prop_ref_get(grenade_target_prop_index);
				prop_state *state = prop_state_get(target_prop);

				if (prop_get(target_prop->prop_index)->enemy &&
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

bool actor_combat_check_collateral_damage(long actor_index, real enemy_radius, real collateral_damage_radius, real_point3d const *target_point, short *enemy_count_reference)
{
	actor_datum *actor = actor_get(actor_index);
	bool safe_target = true;
	short enemy_count = 0;
	long enemy_actor_indices[MAXIMUM_COLLATERAL_DAMAGE_ENEMY_ACTORS];
	short enemy_actor_count = 0;

	{
		actor_prop_ref_iterator iterator;
		prop_ref_datum *prop_ref;

		actor_prop_ref_iterator_new(&iterator, actor_index);

		while ((prop_ref = actor_prop_ref_iterator_next(&iterator)) != NULL)
		{
			prop_state *state = prop_state_get(prop_ref);

			if (prop_acknowledged(prop_ref) && !state->dead)
			{
				if (prop_get(prop_ref->prop_index)->enemy)
				{
					if (distance_squared3d(&state->body_position, target_point) < enemy_radius * enemy_radius)
					{
						if (prop_get(prop_ref->prop_index)->player)
						{
							enemy_count += 10;
						}
						else if (state->vehicle_index != NONE)
						{
							enemy_count += 5;
						}
						else if (prop_get(prop_ref->prop_index)->actor_index != NONE)
						{
							long prop_actor_index = prop_get(prop_ref->prop_index)->actor_index;

							if ((unsigned long)enemy_actor_count < MAXIMUM_COLLATERAL_DAMAGE_ENEMY_ACTORS)
							{
								enemy_actor_indices[enemy_actor_count++] = prop_actor_index;
							}

							if (prop_get(prop_ref->prop_index)->swarm)
							{
								actor_datum *prop_actor = actor_get(prop_actor_index);

								enemy_count += prop_actor->meta.swarm_unit_count;
							}
							else
							{
								enemy_count += 1;
							}
						}
					}
				}
				else if (collateral_damage_radius > 0.0f &&
					distance_squared3d(&state->body_position, target_point) < collateral_damage_radius * collateral_damage_radius)
				{
					safe_target = false;
					break;
				}
			}
		}
	}

	if (enemy_radius > 0.0f && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
		long target_actor_index = prop_get(target_prop->prop_index)->actor_index;

		if (target_actor_index != NONE && true)
		{
			actor_nearby_actors_iterator iterator;
			actor_datum *enemy_actor;

			actor_nearby_actors_iterator_new(target_prop->actor_index, &iterator, _actor_nearby_actors_friends);

			while ((enemy_actor = actor_nearby_actors_iterator_next(&iterator)) != NULL)
			{
				bool already_counted = false;
				short index;

				for (index = 0; index < enemy_actor_count; index++)
				{
					if (enemy_actor_indices[index] == iterator.index)
					{
						already_counted = true;
						break;
					}
				}

				if (!already_counted &&
					distance_squared3d(&enemy_actor->input.position.body_position, target_point) < enemy_radius * enemy_radius)
				{
					if (enemy_actor->meta.swarm)
					{
						enemy_count += enemy_actor->meta.swarm_unit_count;
					}
					else
					{
						enemy_count += 1;
					}
				}
			}
		}
	}

	if (safe_target && collateral_damage_radius > 0.0f)
	{
		actor_nearby_actors_iterator iterator;
		actor_datum *friend_actor;

		actor_nearby_actors_iterator_new(actor_index, &iterator, _actor_nearby_actors_friends);

		while ((friend_actor = actor_nearby_actors_iterator_next(&iterator)) != NULL)
		{
			if (distance_squared3d(&friend_actor->input.position.body_position, target_point) < collateral_damage_radius * collateral_damage_radius)
			{
				safe_target = false;
				break;
			}
		}
	}

	if (enemy_count_reference)
	{
		*enemy_count_reference = enemy_count;
	}

	return safe_target;
}

bool actor_combat_plan_grenade_trajectory(long actor_index, short trajectory_type, real_point3d const *grenade_target, long grenade_target_prop_index, long grenade_ignore_object_index)
{
	actor_datum *actor = actor_get(actor_index);
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
	bool success; // an original bug: not initialized without grenade properties
	real_point3d origin;
	real_vector3d to_target;

	if (!grenade_properties)
	{
		goto exit;
	}

	success = false;

	vector_from_points3d(&actor->input.position.body_position, grenade_target, &to_target);
	if (normalize2d((real_vector2d *)&to_target) == 0.0f)
	{
		*(real_vector2d *)&to_target = *(real_vector2d *)&actor->input.facing_vector;
	}
	to_target.k = 0.0f;

	origin = actor->input.position.head_position;

	{
		real_vector3d aim_vector;
		real aim_speed;
		real arc_time;
		real_vector3d arc_initial_velocity;
		real arc_acceleration;

		if (actor_combat_build_grenade_trajectory(
				grenade_properties->grenade_type,
				&origin,
				grenade_properties->grenade_maximum_velocity,
				grenade_target,
				NULL,
				false,
				&aim_vector,
				&aim_speed,
				&arc_time,
				&arc_initial_velocity,
				&arc_acceleration) &&
			ai_test_ballistic_line_of_fire(
				actor_index,
				&origin,
				arc_time,
				&arc_initial_velocity,
				arc_acceleration,
				grenade_ignore_object_index,
				actor->input.vehicle_index != NONE))
		{
			actor->control.grenade_current_target = *grenade_target;
			actor->control.grenade_current_prop_index = grenade_target_prop_index;
			actor->control.grenade_current_ignore_object_index = grenade_ignore_object_index;
			actor->control.grenade_current_aim_vector = aim_vector;
			actor->control.grenade_current_aim_speed = aim_speed;
			actor->control.grenade_current_lob = false;
			success = true;
		}
	}

exit:
	return success;
}
