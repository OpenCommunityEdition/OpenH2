/* ---------- headers */

#include "animations/animation_definitions.h"
#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/ai.h"
#include "ai/event_handling.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "items/equipment.h"
#include "items/items.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapon_scenario_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\items\\weapons.cpp"

enum
{
	/* everything but the user's busy flag */
	k_weapon_control_waking_flags = MASK(k_weapon_control_flags_count) & ~FLAG(_weapon_control_user_busy_bit)
};

static real const k_weapon_locking_time = 0.5f;

/* ---------- prototypes */

static bool weapon_magazine_update(long weapon_index, long magazine_index);
static bool weapon_owner_submit_reload_action(long weapon_index, short magazine_index);
static string_id weapon_barrel_get_marker_name(long weapon_index, long barrel_index);
static void weapon_age(long weapon_index, real delta_age);
#ifdef DEBUG
static weapon_barrel *weapon_barrel_get(weapon_datum *weapon, short barrel_index);
static weapon_trigger *weapon_trigger_get(weapon_datum *weapon, short trigger_index);
static weapon_magazine *weapon_magazine_get(weapon_datum *weapon, short magazine_index);
#else
#define weapon_barrel_get(w, barrel_index) (&(w)->weapon.barrels[barrel_index])
#define weapon_trigger_get(w, trigger_index) (&(w)->weapon.triggers[trigger_index])
#define weapon_magazine_get(w, magazine_index) (&(w)->weapon.magazines[magazine_index])
#endif
static long weapon_get_effect_object_index(long weapon_index);
static long weapon_get_projectile_owner_unit_index(long weapon_index);
static real weapon_trigger_get_charged_fraction(long weapon_index, short trigger_index);
static bool weapon_barrel_can_fire_this_tick(long weapon_index, short barrel_index, bool *can_start_recovering, bool *must_start_recovering);
static bool weapon_barrel_check_for_reload(long weapon_index, long barrel_index);
static bool weapon_barrel_can_fire(long weapon_index, short barrel_index, bool fire_during_reloading);
static void weapon_trigger_determine_analog_autofire_behavior(long weapon_index, long trigger_index, bool *fire, bool *alternate_effect, bool *clear);
static bool weapon_magazine_start_or_continue_reload(long weapon_index, short magazine_index);
static bool weapon_magazine_state_change_ok(long weapon_index);
static void weapon_magazine_update_reload(long weapon_index, short magazine_index);
static void weapon_magazine_finish_reload(long weapon_index, short magazine_index, bool interrupted);
static void weapon_magazine_start_chamber(long weapon_index, short magazine_index);
static bool weapon_magazine_is_reloading(long weapon_index, short magazine_index);
static void weapon_trigger_fully_charged(long weapon_index, short trigger_index);
static void weapon_trigger_release_charge(long weapon_index, short trigger_index);
static void weapon_trigger_overcharged(long weapon_index, short trigger_index);
static void weapon_barrel_set_fire_bit(long weapon_index, short barrel_index, bool fire);
static void weapon_barrel_clear_empty_click_bit(long weapon_index, short barrel_index);
static long weapon_effect_new(long weapon_index, long effect_index, long effect_definition_index, real effect_scale, real effect_error);
static long weapon_effect_looping_new(long weapon_index, long effect_definition_index);
static void weapon_trigger_recover(long weapon_index, short trigger_index, bool clear_firing_flags);
static void weapon_trigger_idle(long weapon_index, short trigger_index);
static bool weapon_trigger_can_begin_charging(long weapon_index, short trigger_index);
static void weapon_trigger_begin_tracking(long weapon_index, short trigger_index);
static void weapon_trigger_begin_safe_tracking(long weapon_index, short trigger_index);
static void weapon_trigger_begin_locked(long weapon_index, short trigger_index);
static void weapon_trigger_begin_locking(long weapon_index, short trigger_index);
static void weapon_trigger_begin_charging(long weapon_index, short trigger_index);
static void weapon_barrel_idle(long weapon_index, short barrel_index);
static void weapon_barrel_finish_recover(long weapon_index, short barrel_index);
static void weapon_detonate(long weapon_index);
static void weapon_trigger_change_state(long weapon_index, short trigger_index, short new_state, short new_state_timer);
static void weapon_reset(long weapon_index);
static void weapon_barrel_create_projectiles(long weapon_index, short barrel_index);
static void projectile_distribute(real_vector3d *forward, real_vector3d *up, short distribution_function, real distribution_angle, short index, short count);
static void weapon_barrel_start_ejection_port(long weapon_index, short barrel_index, bool chamber);
static void weapon_state_key_frame(long weapon_index);
static void weapon_state_next(long weapon_index);
static bool weapon_magazine_state_interruptable(short old_state, short new_state);
static void weapon_effect_fire_empty_click(long weapon_index);
static bool weapon_set_state(long weapon_index, long new_state, bool immediate);
static bool weapon_state_interruptable(long old_state, long new_state);
static void weapon_magazine_set_state(long weapon_index, short magazine_index, short magazine_state);
static e_unit_messages weapon_magazine_get_reload_unit_message(long weapon_index, short magazine_state, bool magazine_empty);
static void weapon_reset_first_person_emulation(long weapon_index);
static bool weapon_update_first_person_emulation(long weapon_index);
static bool weapon_has_infinite_ammo(long weapon_index);
static bool weapon_owner_autoaimed_on_lockable_target(long owner_unit_index, long *lockable_object_index, char *lockable_model_target_index);
static bool weapon_tracked_on_something_trackable(long weapon_index, long *lockable_object_index, char *lockable_model_target_index);
static bool weapon_is_charged_plasma_pistol(long weapon_index, bool ignore_state);

/* ---------- globals */

static profile_section weapon_update_section = { "weapon_update", NONE, true };

/* ---------- code */

void weapons_fire_barrels(void)
{
	c_object_iterator<weapon_datum> object_iterator;

	object_iterator.begin(_object_mask_weapon, FLAG(_object_header_awake_bit));
	while (object_iterator.next())
	{
		if (object_iterator.get_datum()->weapon.flags.test(_weapon_create_projectiles_bit))
		{
			weapon_fire_barrels(object_iterator.get_index());
		}
	}
}

void weapon_fire_barrels(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 196, weapon_definition);

	for (long barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
	{
		weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);

		if (TEST_BIT(barrel->flags, _weapon_barrel_create_projectiles_bit))
		{
			weapon_barrel_create_projectiles(weapon_index, barrel_index);
			SET_BIT(barrel->flags, _weapon_barrel_create_projectiles_bit, false);
		}
	}

	weapon->weapon.flags.set(_weapon_create_projectiles_bit, false);
}

long weapon_place(long weapon_index, s_scenario_weapon *scenario_weapon)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 221, weapon_definition);

	if (weapon_definition->weapon.magazines.count > 0)
	{
		short rounds_loaded = scenario_weapon->weapon.rounds_loaded;
		short rounds_total = scenario_weapon->weapon.rounds_total;

		if (ice_cream_flavor_available(_ice_cream_flavor_famine))
		{
			rounds_loaded /= 2;
			rounds_total /= 2;
		}

		weapon_set_initial_rounds(weapon_index, _weapon_magazine_primary, rounds_loaded, rounds_total);
	}

	object_set_at_rest(weapon_index, scenario_weapon->weapon.flags.test(_weapon_created_at_rest_bit));
	weapon->object.flags.set(_object_cannot_be_garbage_bit, true);
	weapon->item.flags.set(_item_does_not_accelerate_bit, !scenario_weapon->weapon.flags.test(_weapon_does_accelerate_bit));

	if (!scenario_weapon->weapon.flags.test(_weapon_created_at_rest_bit))
	{
		weapon->object.relative_position.z += 0.05f;
	}

	return weapon_index;
}

bool weapon_new(long weapon_index, object_placement_data *data, bool *out_of_memory)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 253, weapon_definition);

	weapon->weapon.state = _weapon_state_idle;
	weapon->weapon.tracked_object_index = NONE;
	weapon->weapon.overheated_effect_index = NONE;
	weapon->weapon.desired_power = 0.0f;
	weapon->weapon.current_power = 0.0f;

	weapon_set_state(weapon_index, _weapon_state_idle, true);

	weapon->weapon.tracked_object_index = NONE;
	weapon->weapon.tracked_model_target_index = NONE;
	weapon->weapon.tracked_object_last_target_acquisition_time = 0;
	weapon->weapon.primary_trigger_direction = 0;
	weapon->weapon.primary_trigger_down_ticks = 0;
	weapon->weapon.last_hill_or_valley = 0;
	weapon->weapon.last_primary_trigger = 0;

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 278, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);

		magazine->rounds_loaded = MIN(magazine_definition->rounds_total_initial, magazine_definition->rounds_loaded_maximum);
		magazine->rounds_inventory = MIN(magazine_definition->rounds_total_initial - magazine->rounds_loaded, magazine_definition->rounds_inventory_maximum);
	}

	for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

		trigger->charging_effect_index = NONE;
	}

	for (short barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
	{
		weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);

		barrel->firing_idle_ticks = CHAR_MAX;
		barrel->effect_index = NONE;
	}

	weapon->weapon.multiplayer_weapon_identifier = NONE;
	weapon_reset_first_person_emulation(weapon_index);

	return true;
}

static bool weapon_magazine_update(long weapon_index, long magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 355, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);
	bool awake = false;
	match_assert(THIS_FILE, 358, magazine_definition);

	if (magazine_definition->rounds_recharged_per_second > 0 && magazine->rounds_loaded < magazine_definition->rounds_loaded_maximum)
	{
		short integer_recharge_per_tick = magazine_definition->rounds_recharged_per_second / game_tick_rate();
		short fractional_recharge_per_tick = magazine_definition->rounds_recharged_per_second % game_tick_rate();

		magazine->rounds_loaded += integer_recharge_per_tick;
		magazine->rounds_fractional_recharged += fractional_recharge_per_tick;

		if (magazine->rounds_fractional_recharged >= game_tick_rate())
		{
			magazine->rounds_loaded += 1;
			magazine->rounds_fractional_recharged -= game_tick_rate();
		}

		if (magazine->rounds_loaded > magazine_definition->rounds_loaded_maximum)
		{
			magazine->rounds_loaded = magazine_definition->rounds_loaded_maximum;
		}

		simulation_action_weapon_state_update(weapon_index);

		awake = true;
	}

	if (magazine->state_timer > 0)
	{
		magazine->state_timer -= 1;
		awake = true;
	}

	if (magazine->reload_timer > 0)
	{
		magazine->reload_timer -= 1;
		awake = true;
	}

	if (magazine->state != _magazine_idle)
	{
		awake = true;
	}

	switch (magazine->state)
	{
	case _magazine_reloading_single:
	case _magazine_reloading_continuous_starting:
	case _magazine_reloading_continuous_underway:
		if (magazine->reload_timer > magazine->state_timer)
		{
			magazine->reload_timer = magazine->state_timer;
		}

		if (magazine->reload_timer == 0)
		{
			weapon_magazine_update_reload(weapon_index, magazine_index);
		}

		if (magazine->state_timer == 0)
		{
			long rounds_inventory = weapon_get_rounds_inventory(weapon_index, magazine_index, false);
			bool reloading = false;

			if (magazine->state == _magazine_reloading_single)
			{
				weapon_magazine_set_state(weapon_index, magazine_index, _magazine_idle);
			}
			else
			{
				weapon_magazine_set_state(weapon_index, magazine_index, _magazine_reloading_continuous_ending);
			}

			bool primary_firing_desired = weapon->weapon.control_flags.test(_weapon_control_primary_trigger_bit) && weapon_barrel_can_fire(weapon_index, _weapon_barrel_primary, true);
			bool secondary_firing_desired = weapon->weapon.control_flags.test(_weapon_control_secondary_trigger_bit) && weapon_barrel_can_fire(weapon_index, _weapon_barrel_secondary, true);

			if ((rounds_inventory > 0 || cheat.infinite_ammo) &&
				magazine->rounds_loaded < magazine_definition->rounds_loaded_maximum &&
				!TEST_BIT(magazine_definition->flags, _weapon_magazine_wastes_rounds_when_reloaded_bit) &&
				!primary_firing_desired &&
				!secondary_firing_desired)
			{
				reloading = weapon_owner_submit_reload_action(weapon_index, magazine_index);
			}

			if (!reloading)
			{
				weapon_magazine_finish_reload(weapon_index, magazine_index, primary_firing_desired | secondary_firing_desired);
			}
		}
		break;

	case _magazine_unchambered:
		weapon_magazine_start_chamber(weapon_index, magazine_index);
		break;

	case _magazine_chambering:
		if (magazine->state_timer == 0)
		{
			weapon_magazine_set_state(weapon_index, magazine_index, _magazine_idle);
		}
		break;
	}

	return awake;
}

static bool weapon_owner_submit_reload_action(long weapon_index, short magazine_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	bool reloading = false;

	if (owner_unit_index != NONE)
	{
		bool primary_weapon = weapon_index == unit_get_current_primary_weapon(owner_unit_index);
		bool secondary_weapon = weapon_index == unit_get_current_secondary_weapon(owner_unit_index);

		if (primary_weapon || secondary_weapon)
		{
			if (magazine_index == _weapon_magazine_primary)
			{
				reloading = unit_action_submit(owner_unit_index, primary_weapon ? _unit_action_primary_weapon_primary_reload : _unit_action_secondary_weapon_primary_reload);
			}
			else if (magazine_index == _weapon_magazine_secondary)
			{
				reloading = unit_action_submit(owner_unit_index, primary_weapon ? _unit_action_primary_weapon_secondary_reload : _unit_action_secondary_weapon_secondary_reload);
			}
		}
	}

	return reloading;
}

void weapon_barrel_increase_error(long weapon_index, long barrel_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 482, weapon_definition);

	if (weapon_definition->weapon.barrels.count > barrel_index)
	{
		weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 487, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
		bool dual_wielded = weapon_is_dual_wielded(weapon_index);
		real dual_error_theta = unit_get_weapon_dual_error_theta(weapon_get_owner_unit_index(weapon_index), weapon_index);
		real error_rate;

		if (weapon_definition->weapon.flags.test(_weapon_uses_old_dual_weapon_error_bit))
		{
			dual_error_theta = dual_wielded ? 1.0f : 0.0f;
		}

		barrel->angle_change_scale += barrel_definition->runtime_angle_change_acceleration_rate * game_tick_length();
		barrel->angle_change_scale = MIN(barrel->angle_change_scale, 1.0);

		error_rate = dual_error_theta * barrel_definition->runtime_dual_error_acceleration_rate + (1.0f - dual_error_theta) * barrel_definition->runtime_error_acceleration_rate;
		barrel->current_error += error_rate * game_tick_length();
		barrel->current_error = MIN(barrel->current_error, 1.0f);
	}
}

bool weapon_update(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 514, weapon_definition);
	bool trigger_down[k_weapon_trigger_input_count];
	bool predicted_trigger_down[k_weapon_trigger_input_count];
	bool dual_wielded = weapon_is_dual_wielded(weapon_index);
	real dual_error_theta = unit_get_weapon_dual_error_theta(weapon_get_owner_unit_index(weapon_index), weapon_index);
	bool weapon_disabled = false;
	long owner_player_index = NONE;
	bool awake = false;

	if (weapon_definition->weapon.flags.test(_weapon_uses_old_dual_weapon_error_bit))
	{
		dual_error_theta = dual_wielded ? 1.0f : 0.0f;
	}

	{
		long owner_unit_index = weapon_get_projectile_owner_unit_index(weapon_index);

		if (owner_unit_index != NONE)
		{
			unit_datum *owner_unit = unit_get(owner_unit_index);

			if (owner_unit->unit.player_index != NONE)
			{
				owner_player_index = owner_unit->unit.player_index;
			}
		}
	}

	profile_enter(weapon_update_section);

	if (weapon->weapon.tracked_object_index != NONE && !object_try_and_get(weapon->weapon.tracked_object_index))
	{
		weapon->weapon.tracked_object_index = NONE;
	}

	awake |= weapon_update_first_person_emulation(weapon_index);

	if (object_has_animation_manager(weapon_index))
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(weapon_index, weapon, &match_assert_return(THIS_FILE, 559, weapon)->object.animation_manager);
		c_model_animation const *animation = animation_manager->get_current_state_animation();
		c_animation_channel const *animation_channel = animation_manager->get_animation_channel();
		unsigned long event_flags;
		unsigned long state_flags;

		animation_manager->update_state_animation(object_animation_callback, weapon_index, 0, NULL, NULL);
		event_flags = animation_channel->event_flags();
		state_flags = animation_channel->state_flags();

		if (TEST_BIT(event_flags, _animation_frame_event_primary_key_frame_bit))
		{
			weapon_state_key_frame(weapon_index);
		}
		else if (TEST_BIT(state_flags, _animation_state_reached_last_frame_bit) || (animation && animation->get_frame_count() == 1))
		{
			weapon_state_next(weapon_index);
		}

		if (animation_channel->valid() && animation_channel->playing() && animation->get_frame_count() > 1)
		{
			awake = true;
		}
	}

	if (!weapon->weapon.flags.test(_weapon_turned_on_bit))
	{
		weapon->weapon.turn_on_timer -= 1;
		if (weapon->weapon.turn_on_timer <= 0)
		{
			weapon->weapon.flags.set(_weapon_turned_on_bit, true);
		}

		awake = true;
	}

	if (weapon_definition->weapon.flags.test(_weapon_detonates_when_dropped_bit)
		&& weapon->object.parent_object_index == NONE
		&& weapon->object.flags.test(_object_connected_to_map_bit))
	{
		item_detonate(weapon_index);
	}

	if (weapon->weapon.control_flags.test(_weapon_control_empty_click_bit))
	{
		weapon_effect_fire_empty_click(weapon_index);
	}

	if (weapon->weapon.control_flags.test(_weapon_control_power_toggle_bit))
	{
		if (weapon->weapon.desired_power == 0.0f)
		{
			weapon->weapon.flags.set(_weapon_power_changing_bit, false);
			weapon->weapon.desired_power = 1.0f;
		}
		else
		{
			weapon->weapon.flags.set(_weapon_power_changing_bit, false);
			weapon->weapon.desired_power = 0.0f;
		}
	}

	if (weapon->weapon.current_power != weapon->weapon.desired_power)
	{
		bool powering_up = weapon->weapon.current_power < weapon->weapon.desired_power;

		if (!weapon->weapon.flags.test(_weapon_power_changing_bit))
		{
			long effect_index = powering_up ? weapon_definition->weapon.weapon_power_on_effect.index : weapon_definition->weapon.weapon_power_off_effect.index;

			if (effect_index != NONE)
			{
				weapon_effect_new(weapon_index, NONE, effect_index, 0.0f, 0.0f);
			}

			weapon->weapon.flags.set(_weapon_power_changing_bit, true);
		}

		if (powering_up)
		{
			weapon->weapon.current_power += weapon_definition->weapon.runtime_weapon_power_on_velocity * game_tick_length();
			weapon->weapon.current_power = MIN(weapon->weapon.current_power, weapon->weapon.desired_power);
		}
		else
		{
			weapon->weapon.current_power -= weapon_definition->weapon.runtime_weapon_power_off_velocity * game_tick_length();
			weapon->weapon.current_power = MAX(weapon->weapon.current_power, weapon->weapon.desired_power);
		}

		awake = true;
	}

	if (weapon->weapon.heat > 0.0f)
	{
		if (weapon->weapon.heat >= weapon_definition->weapon.heat_overheated_threshold && !weapon->weapon.flags.test(_weapon_overheated_bit))
		{
			weapon->weapon.flags.set(_weapon_overheated_bit, true);

			{
				long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

				if (owner_unit_index != NONE)
				{
					unit_unzoom(owner_unit_index, false);
				}
			}

			if (weapon_definition->weapon.weapon_type == _weapon_type_plasma_pistol && weapon->weapon.flags.test(_weapon_overheat_recoil_bit))
			{
				weapon->weapon.flags.set(_weapon_overheat_recoil_bit, false);
			}
			else
			{
				weapon_send_message_to_unit(weapon_index, _unit_message_weapon_overheating);
			}

			damage_effect_new_on_object(weapon_index, weapon_definition->weapon.overheated_damage_effect.index);
		}

		if (weapon->weapon.overcharged == 0.0f)
		{
			real heat_loss;

			if (weapon->weapon.flags.test(_weapon_overheated_bit) && weapon_definition->weapon.overheated_heat_loss_per_second > 0.0f)
			{
				heat_loss = weapon_definition->weapon.overheated_heat_loss_per_second;
			}
			else
			{
				heat_loss = weapon_definition->weapon.heat_loss_per_second;
			}

			heat_loss *= game_tick_length();

			if (weapon_definition->weapon.age_heat_recovery_penalty > 0.0f)
			{
				heat_loss *= 1.0f - weapon->weapon.age * weapon_definition->weapon.age_heat_recovery_penalty;
			}

			weapon->weapon.heat -= heat_loss;

			if (weapon->weapon.heat < 0.0f)
			{
				weapon->weapon.heat = 0.0f;
			}

#ifndef TAG_BUILD
			if (weapon->weapon.flags.test(_weapon_overheated_bit) && !weapon->weapon.flags.test(_weapon_overheated_exit_bit))
			{
				short overheat_exit_length = weapon_get_deterministic_first_person_animation_duration_ticks(weapon_index, _string_id_o_h_exit, _first_person_animation_time_interruptable);
				real heat_loss_per_tick;

				overheat_exit_length = MAX(overheat_exit_length, 1);
				heat_loss_per_tick = heat_loss;

				if ((weapon->weapon.heat - weapon_definition->weapon.heat_recovery_threshold) / heat_loss_per_tick <= overheat_exit_length)
				{
					weapon->weapon.flags.set(_weapon_overheated_exit_bit, true);
					weapon_send_message_to_unit(weapon_index, _unit_message_weapon_overheated_exit);
				}
			}
#endif
		}

		if (weapon->weapon.flags.test(_weapon_overheated_bit) && weapon->weapon.heat < weapon_definition->weapon.heat_recovery_threshold)
		{
			weapon->weapon.flags.set(_weapon_overheated_bit, false);
			weapon->weapon.flags.set(_weapon_overheated_exit_bit, false);
		}

		awake = true;
	}

	if (weapon_definition->weapon.overheated_effect.index != NONE)
	{
		bool object_hidden = weapon->item.flags.test(_item_hidden_in_unit_inventory_bit);
		bool weapon_overheating = weapon->weapon.flags.test(_weapon_overheated_bit);
		bool desire_overheat_effect = weapon_overheating && !object_hidden;
		bool have_overheat_effect = weapon->weapon.overheated_effect_index != NONE;

		if (desire_overheat_effect != have_overheat_effect)
		{
			if (desire_overheat_effect)
			{
				weapon->weapon.overheated_effect_index = weapon_effect_looping_new(weapon_index, weapon_definition->weapon.overheated_effect.index);
			}
			else
			{
				if (object_hidden)
				{
					effect_delete(weapon->weapon.overheated_effect_index);
				}
				else
				{
					effect_stop(weapon->weapon.overheated_effect_index, true);
				}

				weapon->weapon.overheated_effect_index = NONE;
			}
		}
	}

	weapon->weapon.overcharged = 0.0f;

	if (weapon->weapon.state_timer > 0)
	{
		weapon->weapon.state_timer -= 1;
		awake = true;
	}

	predicted_trigger_down[_weapon_trigger_input_right_trigger] = weapon->weapon.control_flags.test(_weapon_control_primary_predicted_trigger_bit);
	predicted_trigger_down[_weapon_trigger_input_left_trigger] = weapon->weapon.control_flags.test(_weapon_control_secondary_predicted_trigger_bit);
	predicted_trigger_down[_weapon_trigger_input_melee_attack] = false;
	trigger_down[_weapon_trigger_input_right_trigger] = weapon->weapon.control_flags.test(_weapon_control_primary_trigger_bit);
	trigger_down[_weapon_trigger_input_left_trigger] = weapon->weapon.control_flags.test(_weapon_control_secondary_trigger_bit);
	trigger_down[_weapon_trigger_input_melee_attack] = weapon->weapon.control_flags.test(_weapon_control_tertiary_trigger_bit);

	if (weapon_is_busy(weapon_index))
	{
		weapon->weapon.primary_trigger_down_ticks = 0;
		weapon_disabled = true;
		awake = true;
	}

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		awake |= weapon_magazine_update(weapon_index, magazine_index);
	}

	for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
		weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 848, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);
		bool input_trigger_is_down = false;
		bool input_predicted_trigger_is_down = false;

		if (trigger->state_timer > 0)
		{
			trigger->state_timer -= 1;
			awake = true;
		}

		if (!weapon_disabled)
		{
			input_trigger_is_down = trigger_down[trigger_definition->input];
			input_predicted_trigger_is_down = predicted_trigger_down[trigger_definition->input];

			if (TEST_BIT(trigger->flags, _weapon_trigger_held_from_script_bit))
			{
				input_trigger_is_down = true;
			}
		}

		switch (trigger->state)
		{
		case _trigger_state_idle:
			switch (trigger_definition->behavior)
			{
			case _weapon_trigger_behavior_spew:
				if ((input_trigger_is_down || input_predicted_trigger_is_down)
					&& trigger_definition->primary_barrel_index != NONE
					&& weapon_barrel_can_fire(weapon_index, trigger_definition->primary_barrel_index, false))
				{
					SET_BIT(trigger->flags, _weapon_trigger_spewing_bit, true);
					weapon_barrel_set_fire_bit(weapon_index, trigger_definition->primary_barrel_index, true);
				}
				else
				{
					SET_BIT(trigger->flags, _weapon_trigger_spewing_bit, false);
				}

				if (!input_trigger_is_down || input_predicted_trigger_is_down)
				{
					weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->primary_barrel_index);
				}
				break;

			case _weapon_trigger_behavior_latch:
				if (input_trigger_is_down && TEST_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit))
				{
					if (trigger_definition->primary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->primary_barrel_index, false))
					{
						weapon_barrel_set_fire_bit(weapon_index, trigger_definition->primary_barrel_index, true);
						SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, false);
					}
				}
				else if (input_trigger_is_down)
				{
					/* waiting for the trigger to be released */
				}
				else
				{
					SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, true);
					weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->primary_barrel_index);
				}
				break;

			case _weapon_trigger_behavior_latch_zoom:
				if (input_trigger_is_down && TEST_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit))
				{
					bool zoomed = weapon->weapon.control_flags.test(_weapon_control_zoomed_bit);

					if (!zoomed && trigger_definition->primary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->primary_barrel_index, false))
					{
						weapon_barrel_set_fire_bit(weapon_index, trigger_definition->primary_barrel_index, true);
						SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, false);
					}

					if (zoomed && trigger_definition->secondary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->secondary_barrel_index, false))
					{
						weapon_barrel_set_fire_bit(weapon_index, trigger_definition->secondary_barrel_index, true);
						SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, false);
					}
				}
				else if (input_trigger_is_down)
				{
					/* waiting for the trigger to be released */
				}
				else
				{
					SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, true);
					weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->primary_barrel_index);
					weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->secondary_barrel_index);
				}
				break;

			case _weapon_trigger_behavior_latch_rocket_launcher:
				if (input_trigger_is_down
					&& TEST_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit)
					&& weapon_barrel_can_fire(weapon_index, _weapon_barrel_primary, false))
				{
					long lockable_object_index;
					char lockable_model_target_index;

					if (owner_player_index != NONE && weapon_tracked_on_something_trackable(weapon_index, &lockable_object_index, &lockable_model_target_index))
					{
						weapon_trigger_begin_locking(weapon_index, trigger_index);
					}
					else if (owner_player_index != NONE)
					{
						if (trigger_definition->primary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->primary_barrel_index, false))
						{
							weapon_barrel_set_fire_bit(weapon_index, trigger_definition->primary_barrel_index, true);
							SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, false);
						}
					}
					else
					{
						if (trigger_definition->secondary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->secondary_barrel_index, false))
						{
							weapon_barrel_set_fire_bit(weapon_index, trigger_definition->secondary_barrel_index, true);
							SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, false);
						}
					}
				}
				else if (input_trigger_is_down)
				{
					/* waiting for the trigger to be released */
				}
				else
				{
					SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, true);
					weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->primary_barrel_index);
					weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->secondary_barrel_index);
				}
				break;

			case _weapon_trigger_behavior_latch_autofire:
				if (!weapon_disabled)
				{
					if (weapon->weapon.primary_trigger > 0 || weapon->weapon.last_primary_trigger > 0)
					{
						bool fire;
						bool alternate_effect;
						bool clear;

						weapon_trigger_determine_analog_autofire_behavior(weapon_index, trigger_index, &fire, &alternate_effect, &clear);

						if (fire)
						{
							SET_BIT(trigger->flags, _weapon_trigger_did_primary_autofire_action_bit, true);

							switch (trigger_definition->autofire.primary_action)
							{
							case _weapon_trigger_autofire_action_fire:
								if (trigger_definition->primary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->primary_barrel_index, false))
								{
									weapon_barrel_set_fire_bit(weapon_index, trigger_definition->primary_barrel_index, true);
								}
								break;

							case _weapon_trigger_autofire_action_fire_other:
								if (trigger_definition->secondary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->secondary_barrel_index, false))
								{
									weapon_barrel_set_fire_bit(weapon_index, trigger_definition->secondary_barrel_index, true);
								}
								break;

							case _weapon_trigger_autofire_action_charge:
								if (weapon_trigger_can_begin_charging(weapon_index, trigger_index))
								{
									weapon_trigger_begin_charging(weapon_index, trigger_index);
								}
								break;

							case _weapon_trigger_autofire_action_track:
								weapon_trigger_begin_tracking(weapon_index, trigger_index);
								break;
							}
						}

						if (alternate_effect)
						{
							SET_BIT(trigger->flags, _weapon_trigger_did_secondary_autofire_action_bit, true);

							switch (trigger_definition->autofire.secondary_action)
							{
							case _weapon_trigger_autofire_action_fire:
								if (trigger_definition->secondary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->secondary_barrel_index, false))
								{
									weapon_barrel_set_fire_bit(weapon_index, trigger_definition->secondary_barrel_index, true);
								}
								break;

							case _weapon_trigger_autofire_action_fire_other:
								if (trigger_definition->primary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->primary_barrel_index, false))
								{
									weapon_barrel_set_fire_bit(weapon_index, trigger_definition->primary_barrel_index, true);
								}
								break;

							case _weapon_trigger_autofire_action_charge:
								if (weapon_trigger_can_begin_charging(weapon_index, trigger_index))
								{
									weapon_trigger_begin_charging(weapon_index, trigger_index);
								}
								break;

							case _weapon_trigger_autofire_action_track:
								if (owner_player_index != NONE)
								{
									weapon_trigger_begin_tracking(weapon_index, trigger_index);
								}
								else
								{
									weapon_trigger_begin_locked(weapon_index, trigger_index);
								}
								break;
							}
						}

						if (clear)
						{
							SET_BIT(trigger->flags, _weapon_trigger_did_primary_autofire_action_bit, false);
							SET_BIT(trigger->flags, _weapon_trigger_did_secondary_autofire_action_bit, false);
							weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->primary_barrel_index);
							weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->secondary_barrel_index);
						}
					}
					else if (input_predicted_trigger_is_down)
					{
						if (trigger_definition->autofire.secondary_action == _weapon_trigger_autofire_action_charge)
						{
							if (weapon_trigger_can_begin_charging(weapon_index, trigger_index))
							{
								weapon_trigger_begin_charging(weapon_index, trigger_index);
								SET_BIT(trigger->flags, _weapon_trigger_charge_from_predicted_trigger_bit, true);
							}
						}
					}
					else
					{
						SET_BIT(trigger->flags, _weapon_trigger_did_primary_autofire_action_bit, false);
						SET_BIT(trigger->flags, _weapon_trigger_did_secondary_autofire_action_bit, false);
						weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->primary_barrel_index);
						weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->secondary_barrel_index);
					}
				}
				else
				{
					weapon->weapon.last_primary_trigger = 0;
					weapon->weapon.primary_trigger = 0;
					weapon->weapon.primary_trigger_direction = 0;
				}
				break;

			case _weapon_trigger_behavior_charge:
				if ((input_trigger_is_down || input_predicted_trigger_is_down) && weapon_trigger_can_begin_charging(weapon_index, trigger_index))
				{
					if (input_predicted_trigger_is_down)
					{
						SET_BIT(trigger->flags, _weapon_trigger_charge_from_predicted_trigger_bit, true);
					}

					weapon_trigger_begin_charging(weapon_index, trigger_index);
				}
				else
				{
					weapon_barrel_clear_empty_click_bit(weapon_index, trigger_definition->primary_barrel_index);
				}
				break;
			}
			break;

		case _trigger_state_charging:
			if (trigger->state_timer != 0)
			{
				if (input_trigger_is_down || input_predicted_trigger_is_down)
				{
					/* still charging */
				}
				else
				{
					if (TEST_BIT(trigger->flags, _weapon_trigger_charge_from_predicted_trigger_bit))
					{
						SET_BIT(trigger->flags, _weapon_trigger_charge_from_predicted_trigger_bit, false);
					}
					else if (trigger_definition->primary_barrel_index != NONE)
					{
						weapon_barrel_set_fire_bit(weapon_index, trigger_definition->primary_barrel_index, true);
					}

					weapon_trigger_recover(weapon_index, trigger_index, false);

					if (trigger->charging_effect_index != NONE)
					{
						effect_stop(trigger->charging_effect_index, true);
						trigger->charging_effect_index = NONE;
					}
				}
			}
			else
			{
				weapon_trigger_fully_charged(weapon_index, trigger_index);
			}
			break;

		case _trigger_state_charged:
			if (!TEST_BIT(trigger->flags, _weapon_trigger_charge_from_predicted_trigger_bit))
			{
				if (!input_trigger_is_down && !weapon_disabled)
				{
					weapon_trigger_release_charge(weapon_index, trigger_index);
				}

				if (trigger->state_timer == 0)
				{
					weapon_trigger_overcharged(weapon_index, trigger_index);
				}
			}
			else if (!input_predicted_trigger_is_down)
			{
				weapon_trigger_recover(weapon_index, trigger_index, false);

				if (trigger->charging_effect_index != NONE)
				{
					effect_stop(trigger->charging_effect_index, true);
					trigger->charging_effect_index = NONE;
				}

				SET_BIT(trigger->flags, _weapon_trigger_charge_from_predicted_trigger_bit, false);
			}
			break;

		case _trigger_state_tracking:
		case _trigger_state_safe_tracking:
			if (!input_trigger_is_down && !weapon_disabled)
			{
				if (trigger->state != _trigger_state_safe_tracking
					&& trigger_definition->primary_barrel_index != NONE
					&& weapon_barrel_can_fire(weapon_index, trigger_definition->primary_barrel_index, false))
				{
					weapon_barrel_set_fire_bit(weapon_index, trigger_definition->primary_barrel_index, true);
					SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, false);
				}

				weapon_trigger_recover(weapon_index, trigger_index, false);
			}
			else
			{
				long lockable_object_index;
				char lockable_model_target_index;

				if (weapon_tracked_on_something_trackable(weapon_index, &lockable_object_index, &lockable_model_target_index))
				{
					weapon_trigger_begin_locking(weapon_index, trigger_index);
				}
			}
			break;

		case _trigger_state_locking:
			if (!input_trigger_is_down && !weapon_disabled)
			{
				if (trigger_definition->primary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->primary_barrel_index, false))
				{
					weapon_barrel_set_fire_bit(weapon_index, trigger_definition->primary_barrel_index, true);
					SET_BIT(trigger->flags, _weapon_trigger_released_since_last_shot_bit, false);
				}

				weapon_trigger_recover(weapon_index, trigger_index, false);
			}
			else
			{
				long lockable_object_index;
				char lockable_model_target_index;

				if (weapon_tracked_on_something_trackable(weapon_index, &lockable_object_index, &lockable_model_target_index))
				{
					if (weapon->weapon.tracked_object_index == lockable_object_index)
					{
						weapon->weapon.tracked_model_target_index = lockable_model_target_index;

						if (trigger->state_timer == 0)
						{
							weapon_trigger_begin_locked(weapon_index, trigger_index);
						}
					}
					else
					{
						weapon_trigger_begin_locking(weapon_index, trigger_index);
						weapon->weapon.tracked_object_index = lockable_object_index;
						weapon->weapon.tracked_model_target_index = lockable_model_target_index;
					}
				}
				else
				{
					weapon_trigger_begin_safe_tracking(weapon_index, trigger_index);
				}
			}
			break;

		case _trigger_state_locked:
			if (!input_trigger_is_down && !weapon_disabled)
			{
				if (trigger_definition->secondary_barrel_index != NONE && weapon_barrel_can_fire(weapon_index, trigger_definition->secondary_barrel_index, false))
				{
					weapon_barrel_set_fire_bit(weapon_index, trigger_definition->secondary_barrel_index, true);
				}

				weapon_trigger_recover(weapon_index, trigger_index, false);
			}
			else
			{
				long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
				long lockable_object_index;
				char lockable_model_target_index;

				if (weapon_owner_autoaimed_on_lockable_target(owner_unit_index, &lockable_object_index, &lockable_model_target_index)
					&& weapon->weapon.tracked_object_index == lockable_object_index)
				{
					weapon_trigger_begin_locked(weapon_index, trigger_index);
				}

				if (trigger->state_timer == 0 && owner_player_index != NONE)
				{
					weapon_trigger_begin_safe_tracking(weapon_index, trigger_index);
				}
			}
			break;
		}

		if (trigger->state != _trigger_state_idle || input_trigger_is_down || input_predicted_trigger_is_down)
		{
			awake = true;
		}
	}

	for (short barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
	{
		weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1348, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
		bool this_barrel_is_firing = false;

		if (barrel->ejection_port_position > 0.0f)
		{
			if ((barrel->ejection_port_position -= barrel_definition->runtime_ejection_port_recovery_rate * game_tick_length()) <= 0.0f)
			{
				barrel->ejection_port_position = 0.0f;
			}

			awake = true;
		}

		if (barrel->illumination > 0.0f)
		{
			if ((barrel->illumination -= barrel_definition->runtime_illumination_recovery_rate * game_tick_length()) <= 0.0f)
			{
				barrel->illumination = 0.0f;
			}

			awake = true;
		}

		if (barrel->state_timer > 0)
		{
			barrel->state_timer -= 1;
			awake = true;
		}

		switch (barrel->state)
		{
		case _barrel_state_idle:
			if (weapon_disabled)
			{
				SET_BIT(barrel->flags, _weapon_barrel_fire_bit, false);
			}
			else if (TEST_BIT(barrel->flags, _weapon_barrel_fire_bit))
			{
				bool waiting_for_other_barrel = false;

				if ((barrel_definition->flags.test(_weapon_barrel_cannot_fire_while_others_firing_bit) || barrel_definition->flags.test(_weapon_barrel_cannot_fire_while_others_recovering_bit))
					&& weapon_definition->weapon.barrels.count > 1)
				{
					weapon_barrel *other_barrel = weapon_barrel_get(weapon, !barrel_index);

					if (other_barrel->state == _barrel_state_firing && barrel_definition->flags.test(_weapon_barrel_cannot_fire_while_others_firing_bit))
					{
						waiting_for_other_barrel = true;
					}

					if (other_barrel->state == _barrel_state_recovering && barrel_definition->flags.test(_weapon_barrel_cannot_fire_while_others_recovering_bit))
					{
						waiting_for_other_barrel = true;
					}
				}

				if (!waiting_for_other_barrel)
				{
					barrel->state = _barrel_state_firing;
				}

				awake = true;
			}
			else if (weapon_barrel_check_for_reload(weapon_index, barrel_index))
			{
				awake = true;
			}

			if (barrel->state == _barrel_state_firing)
			{
				/* falls through, so that the barrel fires in the tick it starts (the original has an empty statement macro here) */
				do {} while (0);
			}
			else
			{
				break;
			}

		case _barrel_state_firing:
		{
			bool can_start_recovering = false;
			bool must_start_recovering = false;

			if (weapon_disabled)
			{
				weapon_barrel_recover(weapon_index, barrel_index);
			}
			else if (weapon_barrel_can_fire_this_tick(weapon_index, barrel_index, &can_start_recovering, &must_start_recovering))
			{
				if (can_start_recovering && !TEST_BIT(barrel->flags, _weapon_barrel_fire_bit))
				{
					weapon_barrel_recover(weapon_index, barrel_index);
				}
				else
				{
					this_barrel_is_firing = true;
					SET_BIT(barrel->flags, _weapon_barrel_fire_bit, false);
					weapon_barrel_fire(weapon_index, barrel_index);
				}
			}
			else if (must_start_recovering)
			{
				weapon_barrel_recover(weapon_index, barrel_index);
			}
			else if (can_start_recovering && !TEST_BIT(barrel->flags, _weapon_barrel_fire_bit))
			{
				weapon_barrel_recover(weapon_index, barrel_index);
			}
			else
			{
				this_barrel_is_firing = true;
				barrel->firing_idle_ticks = MIN(barrel->firing_idle_ticks + 1, CHAR_MAX);
			}
			break;
		}

		case _barrel_state_locked_recovering:
			if (barrel->state_timer == 0)
			{
				weapon_barrel_finish_recover(weapon_index, barrel_index);
			}
			break;

		case _barrel_state_recovering:
			if (barrel->state_timer == 0)
			{
				weapon_barrel_idle(weapon_index, barrel_index);
			}
			break;
		}

		if (barrel->state != _barrel_state_idle || barrel->state_timer > 0)
		{
			awake = true;
		}

		if (this_barrel_is_firing)
		{
			match_assert(THIS_FILE, 1513, !weapon_disabled);

			if ((barrel->rate_of_fire += barrel_definition->runtime_rate_of_fire_acceleration_rate * game_tick_length()) > 1.0f)
			{
				barrel->rate_of_fire = 1.0f;
			}

			if (barrel_definition->blurred_rate_of_fire != 0.0f
				&& !TEST_BIT(barrel->flags, _weapon_barrel_blurred_bit)
				&& barrel->rate_of_fire > barrel_definition->blurred_rate_of_fire)
			{
				object_set_model_state_property(weapon_get_effect_object_index(weapon_index), NONE, _model_state_property_blurred_bit, true);
				SET_BIT(barrel->flags, _weapon_barrel_blurred_bit, true);
			}
		}
		else
		{
			if (barrel->rate_of_fire > 0.0f)
			{
				if ((barrel->rate_of_fire -= barrel_definition->runtime_rate_of_fire_deceleration_rate * game_tick_length()) < 0.0f)
				{
					barrel->rate_of_fire = 0.0f;
				}

				awake = true;
			}

			if (TEST_BIT(barrel->flags, _weapon_barrel_blurred_bit) && barrel->rate_of_fire < barrel_definition->blurred_rate_of_fire)
			{
				object_set_model_state_property(weapon_get_effect_object_index(weapon_index), NONE, _model_state_property_blurred_bit, false);
				SET_BIT(barrel->flags, _weapon_barrel_blurred_bit, false);
			}
		}

		if (barrel->rate_of_fire > 0.0f)
		{
			real real_barrel_spin = weapon->weapon.barrel_spin / 255.0f;
			real real_barrel_delta = barrel->rate_of_fire / 7.0f;
			unsigned long barrel_spin;

			if (barrel_definition->barrel_spin_scale > 0.0f)
			{
				real_barrel_delta *= barrel_definition->barrel_spin_scale;
			}

			real_barrel_spin += real_barrel_delta;
			barrel_spin = real_barrel_spin * 255.0f;
			weapon->weapon.barrel_spin = (byte)(barrel_spin & 0xff);
		}

		if (this_barrel_is_firing)
		{
			weapon_barrel_increase_error(weapon_index, barrel_index);
			awake = true;
		}
		else
		{
			if (barrel->current_error > 0.0f)
			{
				real error_rate;

				barrel->angle_change_scale -= barrel_definition->runtime_angle_change_deceleration_rate * game_tick_length();
				barrel->angle_change_scale = MAX(barrel->angle_change_scale, 0.0);

				error_rate = dual_error_theta * barrel_definition->runtime_dual_error_deceleration_rate + (1.0f - dual_error_theta) * barrel_definition->runtime_error_deceleration_rate;
				barrel->current_error -= error_rate * game_tick_length();
				barrel->current_error = MAX(barrel->current_error, 0.0f);
				awake = true;
			}
		}
	}

	profile_exit(weapon_update_section);

	return awake;
}

bool weapon_compute_function_value(long weapon_index, string_id function, real *value, bool *active)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
	real magnitude = 0.0f;
	bool exists = true;

	switch (function)
	{
	case _string_id_ready:
		if (item_in_hand(weapon_index))
		{
			magnitude = 1.0f;
		}
		break;

	case _string_id_turned_on:
		if ((!item_in_hand(weapon_index) || weapon->weapon.flags.test(_weapon_turned_on_bit)) && weapon->weapon.age < 1.0f)
		{
			magnitude = 1.0f;
		}
		break;

	case _string_id_heat:
		magnitude = weapon->weapon.heat;
		break;

	case _string_id_overheated:
		if (weapon->weapon.flags.test(_weapon_overheated_bit) && match_assert_return(THIS_FILE, 1637, weapon_definition)->weapon.heat_recovery_threshold != 1.0f)
		{
			magnitude = (weapon->weapon.heat - weapon_definition->weapon.heat_recovery_threshold) / (1.0f - weapon_definition->weapon.heat_recovery_threshold);
		}
		break;

	case _string_id_illumination:
	{
		match_assert(THIS_FILE, 1645, weapon_definition);

		for (long barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
		{
			weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);

			magnitude = MAX(magnitude, barrel->illumination);
		}

		for (long trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
		{
			weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1657, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);
			weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

			if (trigger_definition->charging.charging_time > 0.0f)
			{
				real charged_illumination = weapon_trigger_get_charged_fraction(weapon_index, trigger_index) * trigger_definition->charging.charged_illumination;

				magnitude = MAX(magnitude, charged_illumination);
			}

			if (trigger->state == _trigger_state_charged)
			{
				real overcharged_illumination = (1.0f - trigger_definition->charging.charged_illumination) * weapon->weapon.overcharged + trigger_definition->charging.charged_illumination;

				magnitude = MAX(magnitude, overcharged_illumination);
			}
		}

		{
			real heat_illumination = weapon->weapon.heat * weapon_definition->weapon.heat_illumination;

			magnitude = MAX(magnitude, heat_illumination);
		}
		break;
	}

	case _string_id_warthog_chaingun_illumination:
		if (objects_is_warthog_chaingun_light_enabled())
		{
			return weapon_compute_function_value(weapon_index, _string_id_illumination, value, active);
		}
		else
		{
			magnitude = 0.0f;
		}
		break;

	case _string_id_primary_ammunition:
	case _string_id_secondary_ammunition:
	{
		long magazine_index = function == _string_id_primary_ammunition ? _weapon_magazine_primary : _weapon_magazine_secondary;
		match_assert(THIS_FILE, 1701, weapon_definition);

		if (magazine_index < weapon_definition->weapon.magazines.count)
		{
			weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1705, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);

			if (magazine_definition->rounds_loaded_maximum != 0)
			{
				magnitude = (real)weapon->weapon.magazines[magazine_index].rounds_loaded / (real)magazine_definition->rounds_loaded_maximum;
			}
		}
		break;
	}

	case _string_id_primary_ammunition_ones:
		match_assert(THIS_FILE, 1716, weapon_definition);
		if (weapon_definition->weapon.magazines.count > 0)
		{
			magnitude = (real)(weapon->weapon.magazines[_weapon_magazine_primary].rounds_loaded % 10);
			magnitude /= 10.0f;
		}
		break;

	case _string_id_primary_ammunition_tens:
		match_assert(THIS_FILE, 1725, weapon_definition);
		if (weapon_definition->weapon.magazines.count > 0)
		{
			magnitude = (real)(weapon->weapon.magazines[_weapon_magazine_primary].rounds_loaded / 10 % 10);
			magnitude /= 10.0f;
		}
		break;

	case _string_id_primary_ejection_port:
	case _string_id_secondary_ejection_port:
	{
		long barrel_index = function == _string_id_primary_ejection_port ? _weapon_barrel_primary : _weapon_barrel_secondary;
		match_assert(THIS_FILE, 1737, weapon_definition);

		if (barrel_index < weapon_definition->weapon.barrels.count)
		{
			magnitude = weapon->weapon.barrels[barrel_index].ejection_port_position;
		}
		break;
	}

	case _string_id_primary_rate_of_fire:
	case _string_id_secondary_rate_of_fire:
	{
		long barrel_index = function == _string_id_primary_rate_of_fire ? _weapon_barrel_primary : _weapon_barrel_secondary;
		match_assert(THIS_FILE, 1751, weapon_definition);

		if (barrel_index < weapon_definition->weapon.barrels.count)
		{
			magnitude = weapon->weapon.barrels[barrel_index].rate_of_fire;
		}
		break;
	}

	case _string_id_primary_firing:
	case _string_id_secondary_firing:
	{
		long barrel_index = function == _string_id_primary_firing ? _weapon_barrel_primary : _weapon_barrel_secondary;
		match_assert(THIS_FILE, 1765, weapon_definition);

		if (barrel_index < weapon_definition->weapon.barrels.count)
		{
			magnitude = weapon->weapon.barrels[barrel_index].rate_of_fire;

			if (game_time_get() - weapon->weapon.game_time_last_fired > 1)
			{
				magnitude = 0.0f;
			}
		}
		break;
	}

	case _string_id_primary_charged:
	case _string_id_secondary_charged:
	{
		long trigger_index = function == _string_id_primary_charged ? _weapon_trigger_primary : _weapon_trigger_secondary;
		match_assert(THIS_FILE, 1780, weapon_definition);

		if (trigger_index < weapon_definition->weapon.triggers.count)
		{
			magnitude = weapon_trigger_get_charged_fraction(weapon_index, trigger_index);
		}
		break;
	}

	case _string_id_power:
		magnitude = weapon->weapon.current_power;
		break;

	case _string_id_age:
		magnitude = weapon->weapon.age;
		break;

	case _string_id_primary_trigger_down:
		if (weapon->weapon.control_flags.test(_weapon_control_primary_trigger_bit))
		{
			magnitude = 1.0f;
		}
		break;

	case _string_id_secondary_trigger_down:
		if (weapon->weapon.control_flags.test(_weapon_control_secondary_trigger_bit))
		{
			magnitude = 1.0f;
		}
		break;

	case _string_id_barrel_spin:
		magnitude = weapon->weapon.barrel_spin * (1.0f / UNSIGNED_CHAR_MAX);
		break;

	case _string_id_bomb_arming_amount:
		magnitude = 0.0f;

		if (game_is_multiplayer() && weapon->weapon.multiplayer_weapon_identifier != NONE && game_engine_weapon_is_bomb(weapon_index))
		{
			magnitude = game_engine_bomb_get_arming_theta(weapon_index);
		}
		break;

	case _string_id_bomb_is_unarmed:
	case _string_id_bomb_is_arming:
	case _string_id_bomb_is_armed:
		magnitude = 0.0f;

		if (game_is_multiplayer() && weapon->weapon.multiplayer_weapon_identifier != NONE && game_engine_weapon_is_bomb(weapon_index))
		{
			real theta = game_engine_bomb_get_arming_theta(weapon_index);

			if (function == _string_id_bomb_is_unarmed && theta == 0.0f)
			{
				magnitude = 1.0f;
			}
			else if (function == _string_id_bomb_is_arming && theta > 0.0f && theta < 1.0f)
			{
				magnitude = 1.0f;
			}
			else if (function == _string_id_bomb_is_armed && theta == 1.0f)
			{
				magnitude = 1.0f;
			}
		}
		break;

	default:
		exists = false;
		break;
	}

	if (exists)
	{
		magnitude = PIN(magnitude, 0.0f, 1.0f);
		*value = magnitude;
		*active = magnitude > 0.0f;
	}

	return exists;
}

string_id weapon_get_label(long weapon_index)
{
	string_id label = _string_id_invalid;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 1877, weapon_definition);

		label = weapon_definition->weapon.weapon_name;
	}

	return label;
}

bool weapon_handle_potential_inventory_item(long weapon_index, long item_index, long unit_index, long user_index, short *rounds_picked_up)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 1894, weapon_definition);
	item_datum *item = item_get(item_index);
	item_definition *item_definition = item_definition_get(item->definition_index);
	bool item_retains_ammo = false;
	bool item_used = false;
	short magazine_index;

	match_assert(THIS_FILE, 1903, rounds_picked_up);

	*rounds_picked_up = 0;

	for (magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1910, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);
		short rounds_needed = magazine_definition->rounds_inventory_maximum - magazine->rounds_inventory;

		if (rounds_needed > 0)
		{
			weapon_magazine *pickup_magazine = NULL;
			short rounds_available = 0;

			if (weapon->definition_index == item->definition_index)
			{
				weapon_datum *pickup_weapon = (weapon_datum *)item;

				pickup_magazine = weapon_magazine_get(pickup_weapon, magazine_index);
				rounds_available = MIN(pickup_magazine->rounds_inventory + pickup_magazine->rounds_loaded, rounds_needed);
				item_used = rounds_available > 0;
			}
			else
			{
				for (short ammunition_object_index = 0; ammunition_object_index < magazine_definition->ammunition_objects.count; ammunition_object_index++)
				{
					weapon_ammunition_object *ammunition_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1936, magazine_definition)->ammunition_objects, ammunition_object_index, weapon_ammunition_object);

					if (ammunition_object->object.index == item->definition_index)
					{
						rounds_available = MIN(ammunition_object->rounds, rounds_needed);
						item_used = true;
						break;
					}
				}
			}

			if (rounds_available > 0 && !game_is_predicted())
			{
				if (pickup_magazine)
				{
					short pickup_inventory_rounds = MIN(pickup_magazine->rounds_inventory, rounds_available);
					short pickup_loaded_rounds = MIN(pickup_magazine->rounds_loaded, rounds_available - pickup_inventory_rounds);

					match_assert(THIS_FILE, 1958, pickup_inventory_rounds+pickup_loaded_rounds==rounds_available);

					pickup_magazine->rounds_inventory -= pickup_inventory_rounds;
					pickup_magazine->rounds_loaded -= pickup_loaded_rounds;

					if (pickup_magazine->rounds_inventory > 0 || pickup_magazine->rounds_loaded > 0)
					{
						item_retains_ammo = true;
					}
				}

				magazine->rounds_inventory += rounds_available;
				*rounds_picked_up += rounds_available;
			}
		}
	}

	if (item_used)
	{
		object_wake(weapon_index);
		object_wake(item_index);

		if (game_is_predicted())
		{
			match_assert(THIS_FILE, 1991, (*rounds_picked_up)==0);

#ifndef TAG_BUILD
			simulation_request_pickup_ammo(weapon->item.inventory_unit_index, weapon_index, item_index);
#endif
			item_used = false;
		}
		else
		{
			bool item_is_weapon = (FLAG(item_definition->object.type) & _object_mask_weapon) != 0;
			bool dual_wieldable_weapon = item_is_weapon ? weapon_can_be_dual_wielded(item_index) : false;

			if (!item_retains_ammo && !dual_wieldable_weapon)
			{
				object_delete(item_index);
			}

			if (user_index != NONE)
			{
				if (FLAG(item_definition->object.type) & _object_mask_weapon)
				{
					if (weapon_definition->weapon.pickup_sound.index != NONE)
					{
						unspatialized_impulse_sound_new(weapon_definition->weapon.pickup_sound.index, 1.0f);
					}
				}
				else
				{
					equipment_definition_handle_pickup(item->definition_index);
				}
			}

			simulation_action_pickup_ammo(unit_index, item->definition_index, weapon->definition_index, *rounds_picked_up);
			simulation_action_weapon_state_update(weapon_index);

#ifndef TAG_BUILD
			if (FLAG(item_definition->object.type) & _object_mask_weapon)
			{
				simulation_action_object_update(item_index, FLAG(_simulation_weapon_update_ammo_bit));
			}
#endif
		}
	}

	return item_used;
}

void weapon_ready(long weapon_index, bool silent, bool immediate)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	weapon_reset(weapon_index);
	weapon_set_state(weapon_index, _weapon_state_ready, true);

	if (!silent)
	{
		weapon_effect_new(weapon_index, NONE, weapon_definition->weapon.ready_effect.index, 0.0f, 0.0f);
		damage_effect_new_on_object(weapon_index, weapon_definition->weapon.ready_damage_effect.index);
	}

	if (immediate)
	{
		weapon->weapon.state_timer = 0;
	}
	else
	{
		weapon->weapon.flags.set(_weapon_turned_on_bit, false);
		weapon->weapon.turn_on_timer = (short)game_seconds_to_ticks_round(weapon_definition->weapon.turn_on_time);
#ifndef TAG_BUILD
		weapon->weapon.state_timer = weapon_get_deterministic_first_person_animation_duration_ticks(weapon_index, _string_id_ready, _first_person_animation_time_interruptable);
#endif
	}
}

void weapon_unready(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	weapon->weapon.control_flags.clear();
	weapon_reset(weapon_index);
}

bool weapon_put_away(long weapon_index, bool silent, bool immediate)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool put_away = false;

	{
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 2107, weapon_definition);
		long trigger_index;
		long barrel_index;

		for (trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
		{
			weapon_trigger_recover(weapon_index, (short)trigger_index, false);
		}

		for (barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
		{
			weapon_barrel_recover(weapon_index, (short)barrel_index);
		}
	}

	if (weapon_set_state(weapon_index, _weapon_state_put_away, immediate))
	{
#ifndef TAG_BUILD
		weapon->weapon.state_timer = weapon_get_deterministic_first_person_animation_duration_ticks(weapon_index, _string_id_put_away, _first_person_animation_time_interruptable);
#endif
		put_away = true;
	}

	if (immediate)
	{
		match_assert(THIS_FILE, 2134, put_away);
	}

	return put_away;
}

bool weapon_stop_put_away(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool stopped_put_away = false;

	if (weapon->weapon.state == _weapon_state_put_away)
	{
		weapon_set_state(weapon_index, _weapon_state_idle, true);
		stopped_put_away = true;
	}

	return stopped_put_away;
}

bool weapon_destroy_barrel(long weapon_index, long barrel_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2161, weapon_definition);
	bool barrel_successfully_destroyed = false;

	if (weapon_definition->weapon.barrels.count > barrel_index)
	{
		weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);

		SET_FLAG(barrel->flags, _weapon_barrel_destroyed_bit, true);
		barrel_successfully_destroyed = true;
	}

	return barrel_successfully_destroyed;
}

bool weapon_damage_barrel(long weapon_index, long barrel_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2182, weapon_definition);
	bool barrel_successfully_damaged = false;

	if (weapon_definition->weapon.barrels.count > barrel_index)
	{
		weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);

		SET_FLAG(barrel->flags, _weapon_barrel_damaged_bit, true);
		barrel_successfully_damaged = true;
	}

	return barrel_successfully_damaged;
}

void weapon_owner_update(long weapon_index, c_weapon_control_flags control_flags, real primary_trigger)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2207, weapon_definition);

	weapon->weapon.control_flags = control_flags;
	weapon->weapon.primary_trigger = (byte)(255.0f * primary_trigger);

	if (weapon_definition->weapon.triggers.count > 0)
	{
		weapon_trigger_definition *trigger_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2215, weapon_definition)->weapon.triggers, _weapon_trigger_primary, weapon_trigger_definition);
		weapon_trigger *trigger = weapon_trigger_get(weapon, _weapon_trigger_primary);

		if (trigger_def->behavior == _weapon_trigger_behavior_latch_rocket_launcher && trigger->state != _trigger_state_locked)
		{
			long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

			if (owner_unit_index != NONE)
			{
				unit_datum *owner_unit = unit_get(owner_unit_index);

				if (owner_unit->unit.player_index != NONE)
				{
					long lockable_object_index;
					char lockable_model_target_index;

					if (weapon_owner_autoaimed_on_lockable_target(owner_unit_index, &lockable_object_index, &lockable_model_target_index))
					{
						weapon->weapon.tracked_object_index = lockable_object_index;
						weapon->weapon.tracked_model_target_index = lockable_model_target_index;
						weapon->weapon.tracked_object_last_target_acquisition_time = game_time_get();
					}
				}
			}
		}
	}

	if (control_flags.get_unsafe() & k_weapon_control_waking_flags)
	{
		object_wake(weapon_index);
	}

	match_assert_valid_real(THIS_FILE, 2251, weapon->weapon.primary_trigger);
}

void weapon_build_weapon_interface_state(long weapon_index, weapon_interface_state *state)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	csmemset(state, 0, sizeof(*state));

	state->heat = weapon->weapon.heat;
	state->age = weapon->weapon.age;
	state->barrel_spin = weapon->weapon.barrel_spin / 255.0f;
	state->overheated = weapon->weapon.flags.test(_weapon_overheated_bit);
	state->fired = weapon->weapon.control_flags.test(_weapon_control_primary_trigger_bit);
	state->magazine_count = (short)weapon_definition->weapon.magazines.count;

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2281, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);

		state->magazines[magazine_index].reloading = weapon_magazine_is_reloading(weapon_index, magazine_index);
		state->magazines[magazine_index].can_fire = magazine->state == _magazine_idle;
		state->magazines[magazine_index].rounds_loaded = (short)weapon_get_rounds_loaded(weapon_index, magazine_index);
		state->magazines[magazine_index].rounds_loaded_maximum = magazine_definition->rounds_loaded_maximum;
		state->magazines[magazine_index].rounds_inventory = (short)weapon_get_rounds_inventory(weapon_index, magazine_index, false);
		state->magazines[magazine_index].rounds_inventory_maximum = magazine_definition->rounds_inventory_maximum;
	}

	if (weapon_definition->weapon.triggers.count > 0)
	{
		weapon_trigger_definition *trigger_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2295, weapon_definition)->weapon.triggers, _weapon_trigger_primary, weapon_trigger_definition);
		weapon_trigger *trigger = weapon_trigger_get(weapon, _weapon_trigger_primary);

		if (trigger_def->behavior == _weapon_trigger_behavior_latch_rocket_launcher && weapon->weapon.magazines[_weapon_magazine_primary].rounds_loaded > 0)
		{
			if (trigger->state == _trigger_state_idle)
			{
				long lockable_object_index;
				char lockable_model_target_index;

				if (weapon_tracked_on_something_trackable(weapon_index, &lockable_object_index, &lockable_model_target_index))
				{
					state->lock_available = true;
				}
			}
			else if (trigger->state == _trigger_state_locking || trigger->state == _trigger_state_locked)
			{
				if (weapon->weapon.tracked_object_index != NONE)
				{
					object_datum *object = object_try_and_get(weapon->weapon.tracked_object_index);

					if (object && weapon->weapon.tracked_model_target_index != NONE)
					{
						object_definition *object_definition = object_definition_get(object->definition_index);
						long model_definition_index = object_definition->object.model.index;

						if (model_definition_index != NONE)
						{
							s_model_definition *model_definition = model_definition_get(model_definition_index);

							if (weapon->weapon.tracked_model_target_index >= 0 && weapon->weapon.tracked_model_target_index < model_definition->targets.count)
							{
								s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, weapon->weapon.tracked_model_target_index, s_model_target);
								object_marker marker;

								if (object_get_markers_by_string_id(weapon->weapon.tracked_object_index, target->marker_name, &marker, 1) == 1)
								{
									state->lock_point = marker.matrix.position;
								}
							}
						}
					}
				}

				if (trigger->state == _trigger_state_locking)
				{
					long locking_time = game_seconds_to_ticks_round(k_weapon_locking_time);

					state->locking = true;
					state->locking_theta = 1.0f - (real)trigger->state_timer / (real)locking_time;
				}
				else
				{
					state->locked = true;
				}
			}
		}
	}

	if (weapon_is_charged_plasma_pistol(weapon_index, false))
	{
		state->charged_plasma_pistol = true;
	}
}

bool weapon_reloading(long weapon_index, long magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2380, weapon_definition);
	bool reloading = false;
	long test_magazine_index;

	for (test_magazine_index = 0; test_magazine_index < weapon_definition->weapon.magazines.count; test_magazine_index++)
	{
		if (magazine_index == NONE || magazine_index == test_magazine_index)
		{
			if (weapon_magazine_is_reloading(weapon_index, (short)test_magazine_index))
			{
				reloading = true;
				break;
			}
		}
	}

	return reloading;
}

long weapon_get_rounds_loaded(long weapon_index, long magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);

	return magazine->rounds_loaded;
}

long weapon_get_rounds_inventory(long weapon_index, long magazine_index, bool this_weapon_only)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	long total_rounds = 0;
	bool has_infinite_ammo = weapon_has_infinite_ammo(weapon_index);

	if (has_infinite_ammo)
	{
		weapon_definition *weapon_def = weapon_definition_get(weapon->definition_index);

		if (weapon_def->weapon.magazines.count > magazine_index)
		{
			weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2427, weapon_def)->weapon.magazines, magazine_index, weapon_magazine_definition);

			total_rounds = magazine_definition->rounds_inventory_maximum;
		}
	}
	else
	{
		total_rounds = magazine->rounds_inventory;
	}

	if (weapon->item.inventory_unit_index != NONE && !this_weapon_only)
	{
		unit_datum *parent_unit = unit_get(weapon->item.inventory_unit_index);
		long inventory_index;

		for (inventory_index = 0; inventory_index < MAXIMUM_WEAPONS_PER_UNIT; inventory_index++)
		{
			long other_weapon_index = parent_unit->unit.weapon_object_indices[inventory_index];

			if (other_weapon_index != NONE && other_weapon_index != weapon_index)
			{
				weapon_datum *other_weapon = weapon_get(other_weapon_index);

				if (other_weapon->definition_index == weapon->definition_index)
				{
					if (has_infinite_ammo)
					{
						weapon_definition *other_weapon_def = weapon_definition_get(other_weapon->definition_index);

						if (other_weapon_def->weapon.magazines.count > magazine_index)
						{
							weapon_magazine_definition *other_magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2463, other_weapon_def)->weapon.magazines, magazine_index, weapon_magazine_definition);

							total_rounds += other_magazine_definition->rounds_inventory_maximum;
						}
					}
					else
					{
						weapon_magazine *other_magazine = weapon_magazine_get(other_weapon, magazine_index);

						total_rounds += other_magazine->rounds_inventory;
					}
				}
			}
		}
	}

	return total_rounds;
}

long weapon_get_rounds_total(long weapon_index, long magazine_index, bool this_weapon_only)
{
	return weapon_get_rounds_loaded(weapon_index, magazine_index) + weapon_get_rounds_inventory(weapon_index, magazine_index, this_weapon_only);
}

bool weapon_take_inventory_rounds(long weapon_index, long magazine_index, long round_count)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	long rounds_available = weapon_get_rounds_inventory(weapon_index, magazine_index, false);
	bool valid = false;
	bool has_infinite_ammo = weapon_has_infinite_ammo(weapon_index);

	if (rounds_available >= round_count)
	{
		long rounds_taken_from_weapon = NONE;
		long rounds_taken_from_unit_weapons[MAXIMUM_WEAPONS_PER_UNIT];
		long taken_from_unit_weapon_indices[MAXIMUM_WEAPONS_PER_UNIT];
		long total_rounds_taken = 0;

		csmemset(taken_from_unit_weapon_indices, NONE, sizeof(taken_from_unit_weapon_indices));
		csmemset(rounds_taken_from_unit_weapons, 0, sizeof(rounds_taken_from_unit_weapons));

		if (magazine_index >= 0 && magazine_index < weapon_definition->weapon.magazines.count)
		{
			weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);

			rounds_taken_from_weapon = MIN(round_count, magazine->rounds_inventory);
			magazine->rounds_inventory -= rounds_taken_from_weapon;
			total_rounds_taken += rounds_taken_from_weapon;
		}

		if (total_rounds_taken > 0)
		{
			object_wake(weapon_index);
		}

		if (weapon->item.inventory_unit_index != NONE && total_rounds_taken < round_count)
		{
			unit_datum *parent_unit = unit_get(weapon->item.inventory_unit_index);
			long inventory_index;

			for (inventory_index = 0; inventory_index < MAXIMUM_WEAPONS_PER_UNIT; inventory_index++)
			{
				long other_weapon_index = parent_unit->unit.weapon_object_indices[inventory_index];

				if (other_weapon_index != NONE && other_weapon_index != weapon_index)
				{
					weapon_datum *other_weapon = weapon_get(other_weapon_index);

					if (other_weapon->definition_index == weapon->definition_index)
					{
						weapon_magazine *other_magazine = weapon_magazine_get(other_weapon, magazine_index);
						long rounds_taken = MIN(round_count - total_rounds_taken, other_magazine->rounds_inventory);

						if (rounds_taken > 0)
						{
							other_magazine->rounds_inventory -= rounds_taken;
							total_rounds_taken += rounds_taken;
							taken_from_unit_weapon_indices[inventory_index] = other_weapon_index;
							rounds_taken_from_unit_weapons[inventory_index] = rounds_taken;
						}
					}
				}
			}
		}

		if (!has_infinite_ammo)
		{
			match_assert(THIS_FILE, 2566, total_rounds_taken==round_count);
		}

		valid = true;
	}
	else
	{
		error(_error_silent, "weapon 0x%08X '%s' tried to take %d rounds from magazine %d inventory but only %d are available",
			weapon_index, tag_name_strip_path(tag_get_name(weapon->definition_index)), round_count, magazine_index, rounds_available);
	}

	return valid;
}

bool weapon_is_controlled_by_player(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool controlled_by_player = false;

	if (weapon->item.flags.test(_item_belongs_to_player_bit))
	{
		controlled_by_player = true;
	}
	else if (weapon->object.parent_object_index != NONE)
	{
		object_datum *parent = object_get(weapon->object.parent_object_index);

		if (parent->object.object_identifier.get_type() == _object_type_vehicle)
		{
			unit_datum *vehicle = (unit_datum *)parent;

			if (vehicle->unit.weapon_control_unit_index != NONE)
			{
				unit_datum *gunner = unit_get(vehicle->unit.weapon_control_unit_index);

				if (gunner->unit.player_index != NONE)
				{
					controlled_by_player = true;
				}
			}
		}
	}

	return controlled_by_player;
}

void weapon_set_power(long weapon_index, real power)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	if (power != weapon->weapon.desired_power)
	{
		weapon->weapon.flags.set(_weapon_power_changing_bit, false);
	}

	weapon->weapon.desired_power = power;
	object_wake(weapon_index);
}

bool weapon_aim(long weapon_index, short barrel_index, real_point3d const *origin, real_point3d const *target_point, real *ballistic_arcing_fraction, bool lob, real_vector3d *result_aim_vector, real *result_ticks, real *result_distance, real *result_velocity, bool *result_linear)
{
	bool success = false;
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	if (barrel_index >= 0 && barrel_index < match_assert_return(THIS_FILE, 2653, weapon_definition)->weapon.barrels.count)
	{
		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2655, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);

		if (barrel_definition->projectile.index != NONE)
		{
			match_assert_valid_real_point3d(THIS_FILE, 2661, origin);
			match_assert_valid_real_point3d(THIS_FILE, 2662, target_point);

			projectile_aim(barrel_definition->projectile.index, origin, target_point, NULL, NULL, ballistic_arcing_fraction, NULL, lob, result_aim_vector, result_velocity, result_ticks, result_distance, result_linear);
			success = true;
		}
		else
		{
			success = projectile_aim_linear(1.0f, origin, target_point, result_aim_vector, result_velocity, result_ticks, result_distance);

			if (result_linear)
			{
				*result_linear = true;
			}
		}
	}

	if (success && result_aim_vector)
	{
		match_assert_valid_real_normal3d(THIS_FILE, 2697, result_aim_vector);
	}

	return success;
}

real weapon_estimate_time_to_target(long weapon_index, short barrel_index, real target_distance)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	real time = 0.0f;

	if (barrel_index >= 0 && barrel_index < match_assert_return(THIS_FILE, 2713, weapon_definition)->weapon.barrels.count)
	{
		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2715, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);

		if (barrel_definition->projectile.index != NONE)
		{
			time = projectile_estimate_time_to_target(barrel_definition->projectile.index, target_distance);
		}
	}

	return time;
}

bool weapon_can_be_fired(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2730, weapon_definition);
	bool can_be_fired = true;

	if (weapon->weapon.age >= 1.0f)
	{
		can_be_fired = false;
	}
	else if (weapon_definition->weapon.magazines.count > 0)
	{
		if (TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2739, weapon_definition)->weapon.magazines, _weapon_magazine_primary, weapon_magazine_definition)->rounds_loaded_maximum > 0
			&& weapon->weapon.magazines[_weapon_magazine_primary].rounds_loaded == 0
			&& weapon->weapon.magazines[_weapon_magazine_primary].rounds_inventory == 0)
		{
			can_be_fired = false;
		}
	}

	return can_be_fired;
}

bool weapon_useful(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool useful = true;

	if (weapon->weapon.age >= 1.0f)
	{
		useful = false;
	}

	return useful;
}

real weapon_compute_movement_penalty(long weapon_index, bool forward, bool zoomed)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2770, weapon_definition);
	real movement_penalty = forward ? weapon_definition->weapon.forward_movement_penalty : weapon_definition->weapon.sideways_movement_penalty;

	switch (weapon_definition->weapon.movement_penalty_mode)
	{
	case _weapon_movement_penalty_when_zoomed_or_reloading:
		if (weapon_reloading(weapon_index, NONE) && !zoomed)
		{
			movement_penalty = 0.0f;
		}
		break;
	case _weapon_movement_penalty_when_zoomed:
		if (!zoomed)
		{
			movement_penalty = 0.0f;
		}
		break;
	}

	return movement_penalty;
}

bool weapon_can_zoom(long weapon_index)
{
	return weapon_rotate_zoom_level(weapon_index, NONE) != NONE;
}

bool weapon_is_zoomable(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2806, weapon_definition);

	return weapon_definition->weapon.zoom_level_count > 0;
}

short weapon_rotate_zoom_level(long weapon_index, short zoom_level)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	if (!weapon_reloading(weapon_index, NONE))
	{
		if (zoom_level >= 0 && zoom_level < weapon_definition->weapon.zoom_level_count - 1)
		{
			zoom_level += 1;
		}
		else if (zoom_level == weapon_definition->weapon.zoom_level_count - 1)
		{
			zoom_level = NONE;
		}
		else
		{
			zoom_level = 0;
		}
	}

	return zoom_level;
}

real weapon_get_zoom_magnification(long weapon_index, short zoom_level)
{
	real magnification = 1.0f;
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	if (zoom_level >= 0 && zoom_level < match_assert_return(THIS_FILE, 2846, weapon_definition)->weapon.zoom_level_count)
	{
		real exponent = weapon_definition->weapon.zoom_level_count > 1 ? (real)zoom_level / (real)(weapon_definition->weapon.zoom_level_count - 1) : 0.0f;
		real minimum = weapon_definition->weapon.zoom_magnification_minimum > 0.0f ? weapon_definition->weapon.zoom_magnification_minimum : 1.0f;
		real maximum = weapon_definition->weapon.zoom_magnification_maximum > 0.0f ? weapon_definition->weapon.zoom_magnification_maximum : 1.0f;

		magnification = power(maximum / minimum, exponent) * minimum;
		match_assert_valid_real(THIS_FILE, 2854, magnification);
		match_assert(THIS_FILE, 2855, magnification>0.0f);
	}

	return magnification;
}

bool weapon_is_tracking(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2866, weapon_definition);
	long trigger_index;
	bool is_tracking = false;

	for (trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		if (weapon->weapon.triggers[trigger_index].state == _trigger_state_tracking
			|| weapon->weapon.triggers[trigger_index].state == _trigger_state_safe_tracking
			|| weapon->weapon.triggers[trigger_index].state == _trigger_state_locking
			|| weapon->weapon.triggers[trigger_index].state == _trigger_state_locked)
		{
			is_tracking = true;
		}
		else if (weapon->weapon.triggers[trigger_index].state == _trigger_state_charged && weapon_definition->weapon.weapon_tracking_type != _weapon_tracking_type_none)
		{
			is_tracking = true;
		}
	}

	return is_tracking;
}

bool weapon_is_looking_for_tracking_target(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2895, weapon_definition);
	long trigger_index;
	bool is_looking_for_tracking_target = false;

	for (trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2902, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);

		if (weapon->weapon.triggers[trigger_index].state == _trigger_state_idle && trigger_definition->behavior == _weapon_trigger_behavior_latch_rocket_launcher)
		{
			is_looking_for_tracking_target = true;
		}
	}

	return is_looking_for_tracking_target;
}

bool weapon_must_be_readied(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2919, weapon_definition);

	return weapon_definition->weapon.flags.test(_weapon_must_be_readied_bit);
}

bool weapon_counts_towards_inventory_limit(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2929, weapon_definition);

	return !weapon_definition->weapon.flags.test(_weapon_doesnt_count_toward_maximum_bit);
}

short weapon_get_multiplayer_type(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2939, weapon_definition);

	return weapon_definition->weapon.multiplayer_weapon_type;
}

bool weapon_prevents_melee_attack(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2949, weapon_definition);

	return weapon_definition->weapon.flags.test(_weapon_prevents_melee_attack_bit);
}

bool weapon_is_melee_only(long weapon_index)
{
	bool melee_only = false;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 2963, weapon_definition);

		melee_only = weapon_definition->weapon.flags.test(_weapon_melee_only_bit);
	}

	return melee_only;
}

bool weapon_melee_attacks_with_primary_trigger(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2976, weapon_definition);

	return weapon_definition->weapon.flags.test(_weapon_melee_attacks_with_primary_trigger_bit);
}

bool weapon_prevents_sprinting(long weapon_index)
{
	bool prevents_sprinting = false;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 2990, weapon_definition);

		prevents_sprinting = weapon_definition->weapon.flags.test(_weapon_prevents_sprinting_bit);
	}

	return prevents_sprinting;
}

bool weapon_prevents_driving(long weapon_index)
{
	bool prevents_driving = false;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 3007, weapon_definition);

		prevents_driving = weapon_definition->weapon.flags.test(_weapon_prevents_driving_bit);

		if (game_is_multiplayer() && !game_engine_allows_weapons_disabling_vehicle_usage())
		{
			prevents_driving = false;
		}
	}

	return prevents_driving;
}

bool weapon_prevents_gunning(long weapon_index)
{
	bool prevents_gunning = false;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 3030, weapon_definition);

		prevents_gunning = weapon_definition->weapon.flags.test(_weapon_prevents_gunning_bit);

		if (game_is_multiplayer() && !game_engine_allows_weapons_disabling_vehicle_usage())
		{
			prevents_gunning = false;
		}
	}

	return prevents_gunning;
}

bool weapon_prevents_grenade_throwing(long weapon_index)
{
	bool prevents_throwing = false;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 3053, weapon_definition);

		prevents_throwing = weapon_definition->weapon.flags.test(_weapon_prevents_grenade_throwing_bit);

		switch (weapon->weapon.state)
		{
		case _weapon_state_primary_reload:
		case _weapon_state_secondary_reload:
		case _weapon_state_primary_charged:
		case _weapon_state_secondary_charged:
		case _weapon_state_ready:
		case _weapon_state_put_away:
			prevents_throwing = true;
			break;
		}
	}

	return prevents_throwing;
}

bool weapon_reload(long weapon_index, long magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3079, weapon_definition);
	bool reload_started = false;

	if (magazine_index >= 0 && magazine_index < weapon_definition->weapon.magazines.count)
	{
		if (weapon_magazine_start_or_continue_reload(weapon_index, (short)magazine_index))
		{
			reload_started = true;
		}
	}

	if (reload_started)
	{
		long trigger_index;
		long barrel_index;

		object_wake(weapon_index);

		for (trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
		{
			weapon_trigger_recover(weapon_index, (short)trigger_index, false);
		}

		for (barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
		{
			weapon_barrel_clear_empty_click_bit(weapon_index, (short)barrel_index);

			if (weapon_definition->weapon.weapon_type != _weapon_type_shotgun)
			{
				weapon_barrel_idle(weapon_index, (short)barrel_index);
			}
		}
	}

	return reload_started;
}

void weapon_stop_reload(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3129, weapon_definition);

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);

		/* a reload that is more than half done counts */
		if (magazine->state == _magazine_reloading_single && magazine->reload_timer * 2 < magazine->reload_duration)
		{
			weapon_magazine_update_reload(weapon_index, magazine_index);
			weapon_magazine_finish_reload(weapon_index, magazine_index, true);
		}
	}

	weapon_reset(weapon_index);
}

bool weapon_overcharged(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	return weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_state_charging
		|| weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_state_charged;
}

bool weapon_can_be_dual_wielded(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3169, weapon_definition);
	bool can_be_dual_wielded = weapon_definition->weapon.flags.test(_weapon_can_be_dual_wielded_bit)
		|| weapon_definition->weapon.flags.test(_weapon_can_only_be_dual_wielded_bit);

	return can_be_dual_wielded;
}

bool weapon_can_only_be_dual_wielded(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3183, weapon_definition);
	bool can_only_be_dual_wielded = weapon_definition->weapon.flags.test(_weapon_can_only_be_dual_wielded_bit);

	return can_only_be_dual_wielded;
}

bool weapon_is_dual_wielded(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool dual_wielded = false;

	if (weapon->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(weapon->object.parent_object_index);

		if (FLAG(parent_object->object.object_identifier.get_type()) & _object_mask_unit)
		{
			dual_wielded = unit_is_dual_wielding(weapon->object.parent_object_index)
				&& (weapon_index == unit_get_current_primary_weapon(weapon->object.parent_object_index)
					|| weapon_index == unit_get_current_secondary_weapon(weapon->object.parent_object_index));
		}
	}

	return dual_wielded;
}

void weapon_steal_goodies(long weapon_index, long victim_weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_datum *victim_weapon = weapon_get(victim_weapon_index);

	object_wake(weapon_index);
	object_wake(victim_weapon_index);

	if (weapon->definition_index == victim_weapon->definition_index)
	{
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 3228, weapon_definition);

		for (long magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
		{
			weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3235, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);
			weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
			weapon_magazine *victim_magazine = weapon_magazine_get(victim_weapon, magazine_index);

			if (magazine->rounds_inventory < magazine_definition->rounds_inventory_maximum && victim_magazine->rounds_inventory > 0)
			{
				long available_space = magazine_definition->rounds_inventory_maximum - magazine->rounds_inventory;
				long rounds_taken = MIN(victim_magazine->rounds_inventory, available_space);

				magazine->rounds_inventory += rounds_taken;
				victim_magazine->rounds_inventory -= rounds_taken;
			}

			if (magazine->rounds_inventory < magazine_definition->rounds_inventory_maximum && victim_magazine->rounds_loaded > 0)
			{
				long available_space = magazine_definition->rounds_inventory_maximum - magazine->rounds_inventory;
				long rounds_taken = MIN(victim_magazine->rounds_loaded, available_space);

				magazine->rounds_inventory += rounds_taken;
				victim_magazine->rounds_loaded -= rounds_taken;
			}
		}

		if (weapon->weapon.age > victim_weapon->weapon.age)
		{
			real temp = weapon->weapon.age;

			weapon->weapon.age = victim_weapon->weapon.age;
			victim_weapon->weapon.age = temp;
		}
	}
}

void weapon_set_total_rounds(long weapon_index, short *rounds_array)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3285, weapon_definition);

	match_assert(THIS_FILE, 3289, rounds_array);

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3293, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);

		magazine->rounds_loaded = MIN(magazine->rounds_loaded, rounds_array[magazine_index]);
		magazine->rounds_inventory = MIN(rounds_array[magazine_index] - magazine->rounds_loaded, magazine_definition->rounds_inventory_maximum);
	}

	simulation_action_weapon_state_update(weapon_index);
	object_wake(weapon_index);
}

void weapon_set_initial_rounds(long weapon_index, short magazine_index, short rounds_loaded, short rounds_total)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3320, weapon_definition);
	weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3322, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);
	short actual_rounds_loaded = FLOOR(rounds_loaded, 0);
	short actual_rounds_inventory = FLOOR(rounds_total - actual_rounds_loaded, 0);
	match_assert(THIS_FILE, 3326, magazine_definition);

	weapon->weapon.magazines[magazine_index].rounds_loaded = MIN(actual_rounds_loaded, magazine_definition->rounds_loaded_maximum);
	weapon->weapon.magazines[magazine_index].rounds_inventory = actual_rounds_inventory;
}

void weapon_set_current_amount(long weapon_index, real current_amount)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	bool age_based_weapon = weapon_is_age_based(weapon_index);

	current_amount = PIN(current_amount, 0.0f, 1.0f);

	if (age_based_weapon)
	{
		weapon->weapon.age = 1.0f - current_amount;
	}
	else if (weapon_definition->weapon.magazines.count > 0)
	{
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3350, weapon_definition)->weapon.magazines, _weapon_magazine_primary, weapon_magazine_definition);
		weapon_magazine *magazine = weapon_magazine_get(weapon, _weapon_magazine_primary);
		short new_rounds_loaded = (short)real_to_long_round(magazine_definition->rounds_loaded_maximum * current_amount);
		short new_rounds_inventory = magazine->rounds_inventory + (magazine->rounds_loaded - new_rounds_loaded);

		magazine->rounds_inventory = PIN(new_rounds_inventory, 0, magazine_definition->rounds_inventory_maximum);
		magazine->rounds_loaded = new_rounds_loaded;
	}

	object_wake(weapon_index);
	simulation_action_weapon_state_update(weapon_index);
}

static string_id weapon_barrel_get_marker_name(long weapon_index, long barrel_index)
{
	string_id barrel_marker_name = _string_id_empty_string;

	if (barrel_index >= 0 && barrel_index < k_barrels_per_weapon_datum)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 3389, weapon_definition);

		barrel_marker_name = barrel_index == _weapon_barrel_primary ? _string_id_primary_trigger : _string_id_secondary_trigger;

		if (barrel_index < weapon_definition->weapon.barrels.count)
		{
			weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3395, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);

			if (barrel_definition->barrel_marker_name != _string_id_empty_string && barrel_definition->barrel_marker_name != NONE)
			{
				barrel_marker_name = barrel_definition->barrel_marker_name;
			}
		}
	}

	return barrel_marker_name;
}

bool weapon_get_trigger_position(long weapon_index, short barrel_index, real_point3d *gun_position)
{
	bool result = false;
	long weapon_object_index = weapon_get_effect_object_index(weapon_index);
	object_marker markers[MAXIMUM_MARKERS_PER_OBJECT];
	short marker_count;
	string_id barrel_marker_name = weapon_barrel_get_marker_name(weapon_index, barrel_index);

	match_assert(THIS_FILE, 3419, (barrel_index >= 0) && (barrel_index < k_weapon_barrel_count));
	match_assert(THIS_FILE, 3420, gun_position);

	marker_count = object_get_markers_by_string_id(weapon_object_index, barrel_marker_name, markers, NUMBEROF(markers));

	if (marker_count > 0)
	{
		*gun_position = *global_origin3d;

		for (short index = 0; index < marker_count; index++)
		{
			add_vectors3d((real_vector3d const *)&markers[index].matrix.position, (real_vector3d const *)gun_position, (real_vector3d *)gun_position);
		}

		scale_vector3d((real_vector3d const *)gun_position, 1.0f / marker_count, (real_vector3d *)gun_position);
		result = true;
	}

	return result;
}

bool weapon_action_can_be_interrupted(long weapon_index)
{
	match_assert(THIS_FILE, 3447, weapon_index!=NONE);

	weapon_datum *weapon = weapon_get(weapon_index);

	return weapon->weapon.state_timer <= 0;
}

void weapon_report_kill(long weapon_index, long object_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3459, weapon_definition);

	if (weapon_definition->weapon.flags.test(_weapon_ages_with_each_kill_bit) && game_is_campaign())
	{
		unit_datum *target_unit = unit_try_and_get(object_index);

		if (target_unit)
		{
			unit_definition *target_unit_definition = unit_definition_get(target_unit->definition_index);
			real multiplier = 1.0f;

			switch (target_unit_definition->unit.default_team)
			{
			case _campaign_team_flood:
			case _campaign_team_sentinel:
				multiplier = 0.25f;
				break;
			}

			weapon_age(weapon_index, multiplier / 10.0f);
		}
	}
}

bool weapon_is_busy(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool busy = false;

	if (weapon->weapon.control_flags.test(_weapon_control_user_busy_bit)
		|| weapon->weapon.state_timer > 0
		|| weapon->weapon.flags.test(_weapon_overheated_bit))
	{
		busy = true;
	}

	return busy;
}

bool weapon_is_age_based(long weapon_index)
{
	bool age_based_weapon = false;

	match_assert(THIS_FILE, 3508, weapon_index != NONE);

	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3512, weapon_definition);

	if (weapon_definition->weapon.magazines.count == 0)
	{
		age_based_weapon = true;
	}
	else
	{
		for (short barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
		{
			weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3524, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);

			if (barrel_definition->age_generated_per_round > 0.0f)
			{
				age_based_weapon = true;
				break;
			}
		}
	}

	return age_based_weapon;
}

static void weapon_age(long weapon_index, real delta_age)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
	bool infinite_ammo = false;
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

	if (owner_unit_index != NONE)
	{
		unit_datum const *unit = unit_get(owner_unit_index);

		if (unit->unit.player_index != NONE)
		{
			infinite_ammo = game_engine_player_has_infinite_ammo(unit->unit.player_index);
		}
	}

	if (weapon->item.flags.test(_item_belongs_to_player_bit) && weapon->weapon.age < 1.0f && !infinite_ammo)
	{
		weapon->weapon.age += delta_age;
		if (weapon->weapon.age >= 1.0f)
		{
			weapon->weapon.age = 1.0f;
			weapon_effect_new(weapon_index, NONE, weapon_definition->weapon.aged_effect.index, 0.0f, 0.0f);
			if (weapon_definition->weapon.aged_weapon.index != NONE)
			{
				weapon->definition_index = weapon_definition->weapon.aged_weapon.index;
			}
		}
	}
}

#ifdef DEBUG
static weapon_barrel *weapon_barrel_get(weapon_datum *weapon, short barrel_index)
{
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_vassert(THIS_FILE, 3589, barrel_index>=0 && barrel_index<match_assert_return(THIS_FILE, 3589, weapon_definition)->weapon.barrels.count,
		"barrel_index>=0 && barrel_index<assert_return(weapon_definition)->weapon.barrels.count");

	return &weapon->weapon.barrels[barrel_index];
}

static weapon_trigger *weapon_trigger_get(weapon_datum *weapon, short trigger_index)
{
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_vassert(THIS_FILE, 3600, trigger_index>=0 && trigger_index<match_assert_return(THIS_FILE, 3600, weapon_definition)->weapon.triggers.count,
		"trigger_index>=0 && trigger_index<assert_return(weapon_definition)->weapon.triggers.count");

	return &weapon->weapon.triggers[trigger_index];
}

static weapon_magazine *weapon_magazine_get(weapon_datum *weapon, short magazine_index)
{
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_vassert(THIS_FILE, 3611, magazine_index>=0 && magazine_index<match_assert_return(THIS_FILE, 3611, weapon_definition)->weapon.magazines.count,
		"magazine_index>=0 && magazine_index<assert_return(weapon_definition)->weapon.magazines.count");

	return &weapon->weapon.magazines[magazine_index];
}
#endif

long weapon_get_owner_unit_index(long weapon_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	long owner_unit_index = NONE;

	if (weapon->item.flags.test(_item_in_unit_inventory_bit))
	{
		owner_unit_index = weapon->item.inventory_unit_index;
	}

	return owner_unit_index;
}

static long weapon_get_effect_object_index(long weapon_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	struct weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
	long effect_object_index = weapon_index;

	if ((object_is_hidden_non_recursive(weapon_index) || match_assert_return(THIS_FILE, 3652, weapon_definition)->object.model.index == NONE)
		&& weapon->object.parent_object_index != NONE)
	{
		effect_object_index = weapon->object.parent_object_index;
	}

	return effect_object_index;
}

long weapon_get_owner_unit_inventory_index(long weapon_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long owner_unit_inventory_index = NONE;

	if (owner_unit_index != NONE)
	{
		unit_datum const *unit = unit_get(owner_unit_index);
		long test_inventory_index;

		for (test_inventory_index = 0; test_inventory_index < MAXIMUM_WEAPONS_PER_UNIT; test_inventory_index++)
		{
			if (unit->unit.weapon_object_indices[test_inventory_index] == weapon_index)
			{
				owner_unit_inventory_index = test_inventory_index;
				break;
			}
		}

		match_assert(THIS_FILE, 3696, owner_unit_inventory_index!=NONE);
	}

	return owner_unit_inventory_index;
}

static long weapon_get_projectile_owner_unit_index(long weapon_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	long owner_unit_index = NONE;

	if (weapon->object.parent_object_index != NONE)
	{
		unit_datum const *parent_unit = unit_try_and_get(weapon->object.parent_object_index);

		if (parent_unit)
		{
			struct unit_definition const *parent_unit_def = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 3716, parent_unit_def);

			if (parent_unit_def->unit.flags.test(_unit_turret_receives_parent_gunner_bit)
				&& parent_unit->object.parent_object_index != NONE
				&& TEST_MASK(FLAG(object_get_type(parent_unit->object.parent_object_index)), _object_mask_unit))
			{
				unit_datum const *parent_parent_unit = unit_get(parent_unit->object.parent_object_index);

				owner_unit_index = parent_unit->object.parent_object_index;
				if (parent_parent_unit->unit.weapon_control_unit_index != NONE)
				{
					owner_unit_index = parent_parent_unit->unit.weapon_control_unit_index;
				}
			}
			else
			{
				owner_unit_index = weapon->object.parent_object_index;
				if (parent_unit->unit.weapon_control_unit_index != NONE)
				{
					owner_unit_index = parent_unit->unit.weapon_control_unit_index;
				}
			}
		}
	}

	return owner_unit_index;
}

static real weapon_trigger_get_charged_fraction(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3752, weapon_definition);
	real charged_fraction = 0.0f;

	if (weapon_definition->weapon.triggers.count > trigger_index)
	{
		weapon_trigger const *trigger = weapon_trigger_get(weapon, trigger_index);
		weapon_trigger_definition const *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3759, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);

		switch (trigger->state)
		{
		case _trigger_state_charged:
			charged_fraction = 1.0f;
			break;
		case _trigger_state_charging:
			charged_fraction = 1.0f - game_ticks_to_seconds(trigger->state_timer) / trigger_definition->charging.charging_time;
			break;
		default:
			charged_fraction = 0.0f;
			break;
		}
	}

	return charged_fraction;
}

static bool weapon_barrel_can_fire_this_tick(long weapon_index, short barrel_index, bool *can_start_recovering, bool *must_start_recovering)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_barrel_definition const *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3786, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	real ticks_per_round = 0.0f;
	bool can_fire = false;
	bool waiting_for_other_barrel = false;

	{
		real scale = barrel->rate_of_fire;
		match_assert(THIS_FILE, 3795, barrel_definition);
		real rate_of_fire = barrel_definition->initial_rate_of_fire + (barrel_definition->final_rate_of_fire - barrel_definition->initial_rate_of_fire) * scale;

		ticks_per_round = rate_of_fire > _real_epsilon ? game_tick_rate() / rate_of_fire : 0.0f;
	}

	if (weapon_definition->weapon.age_rate_of_fire_penalty > 0.0f)
	{
		ticks_per_round += ticks_per_round * weapon->weapon.age * weapon_definition->weapon.age_rate_of_fire_penalty;
	}

	if ((barrel_definition->flags.test(_weapon_barrel_cannot_fire_while_others_firing_bit) || barrel_definition->flags.test(_weapon_barrel_cannot_fire_while_others_recovering_bit))
		&& weapon_definition->weapon.barrels.count > 1)
	{
		weapon_barrel const *other_barrel = weapon_barrel_get(weapon, barrel_index == _weapon_barrel_primary ? _weapon_barrel_secondary : _weapon_barrel_primary);

		if (other_barrel->state == _barrel_state_firing && barrel_definition->flags.test(_weapon_barrel_cannot_fire_while_others_firing_bit))
		{
			waiting_for_other_barrel = true;
		}

		if ((other_barrel->state == _barrel_state_recovering || other_barrel->state == _barrel_state_locked_recovering)
			&& barrel_definition->flags.test(_weapon_barrel_cannot_fire_while_others_recovering_bit))
		{
			waiting_for_other_barrel = true;
		}
	}

	if (!waiting_for_other_barrel && (barrel->fire_count == 0 || barrel->firing_idle_ticks + 1.0f >= ticks_per_round))
	{
		can_fire = true;
	}

	if (barrel_definition->minimum_shots_per_fire != 0 && barrel->fire_count < barrel_definition->minimum_shots_per_fire)
	{
		*can_start_recovering = false;
		*must_start_recovering = false;
	}
	else if (barrel_definition->maximum_shots_per_fire != 0 && barrel->fire_count >= barrel_definition->maximum_shots_per_fire)
	{
		*can_start_recovering = false;
		*must_start_recovering = true;
		can_fire = false;
	}
	else
	{
		*can_start_recovering = true;
		*must_start_recovering = false;
	}

	if (TEST_BIT(barrel->flags, _weapon_barrel_did_empty_click_bit))
	{
		can_fire = false;
		*must_start_recovering = true;
	}

	if (can_fire)
	{
		long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

		if (owner_unit_index != NONE)
		{
			long primary_weapon_index = unit_get_current_primary_weapon(owner_unit_index);
			long secondary_weapon_index = unit_get_current_secondary_weapon(owner_unit_index);
			long other_weapon_index = NONE;

			if (weapon_index == primary_weapon_index)
			{
				other_weapon_index = secondary_weapon_index;
			}

			if (weapon_index == secondary_weapon_index)
			{
				other_weapon_index = primary_weapon_index;
			}

			if (other_weapon_index != NONE)
			{
				weapon_datum *other_weapon = weapon_get(other_weapon_index);

				if (other_weapon->definition_index == weapon->definition_index)
				{
					weapon_barrel const *other_barrel = weapon_barrel_get(other_weapon, barrel_index);

					if (other_barrel->state == _barrel_state_firing && other_barrel->firing_idle_ticks == 0)
					{
						can_fire = false;
					}
				}
			}
		}
	}

	if (can_fire && ticks_per_round < 1.0f && ticks_per_round > _real_epsilon)
	{
		barrel->bonus_shot_fraction += 1.0f / ticks_per_round;
	}

	return can_fire;
}

static bool weapon_barrel_check_for_reload(long weapon_index, long barrel_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3911, weapon_definition);
	weapon_barrel_definition const *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3912, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	match_assert(THIS_FILE, 3913, barrel_definition);
	bool require_reload = false;

	if (barrel_definition->magazine_index != NONE)
	{
		weapon_magazine_definition const *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3918, weapon_definition)->weapon.magazines, barrel_definition->magazine_index, weapon_magazine_definition);
		weapon_magazine const *magazine = weapon_magazine_get(weapon, barrel_definition->magazine_index);

		if ((magazine->rounds_loaded < barrel_definition->rounds_per_shot && !barrel_definition->flags.test(_weapon_barrel_can_fire_with_partial_ammunition_bit))
			|| magazine->rounds_loaded < barrel_definition->minimum_rounds_loaded_per_shot
			|| magazine->rounds_loaded == 0)
		{
			long rounds_inventory = weapon_get_rounds_inventory(weapon_index, barrel_definition->magazine_index, false);

			if ((rounds_inventory > 0 || cheat.infinite_ammo) && magazine->rounds_loaded < match_assert_return(THIS_FILE, 3929, magazine_definition)->rounds_loaded_maximum)
			{
				if (!weapon->weapon.control_flags.test(_weapon_control_user_busy_bit) && weapon->object.parent_object_index != NONE)
				{
					weapon_owner_submit_reload_action(weapon_index, barrel_definition->magazine_index);
				}
				require_reload = true;
			}
			else
			{
				long trigger_index;
				long index;

				for (trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
				{
					weapon_trigger_recover(weapon_index, (short)trigger_index, false);
				}

				for (index = 0; index < weapon_definition->weapon.barrels.count; index++)
				{
					weapon_barrel const *barrel = weapon_barrel_get(weapon, index);

					if (barrel->state == _barrel_state_firing)
					{
						weapon_barrel_recover(weapon_index, (short)index);
					}
				}
			}
		}
	}

	return require_reload;
}

static bool weapon_barrel_can_fire(long weapon_index, short barrel_index, bool fire_during_reloading)
{
	bool can_begin_firing = false;
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	if (barrel_index >= 0 && barrel_index < match_assert_return(THIS_FILE, 3987, weapon_definition)->weapon.barrels.count)
	{
		weapon_barrel const *barrel = weapon_barrel_get(weapon, barrel_index);
		weapon_barrel_definition const *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3990, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
		long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

		if (weapon_definition->weapon.flags.test(_weapon_cannot_fire_at_maximum_age_bit)
			&& weapon->weapon.age >= 1.0f
			&& TEST_BIT(barrel->flags, _weapon_barrel_did_empty_click_bit)
			&& !weapon_has_infinite_ammo(weapon_index))
		{
		}
		else if (weapon_definition->weapon.flags.test(_weapon_cannot_fire_if_parent_dead_bit)
			&& weapon->object.parent_object_index != NONE
			&& object_get(weapon->object.parent_object_index)->object.damage_flags.test(_object_dead_bit))
		{
		}
		else if (TEST_BIT(barrel->flags, _weapon_barrel_destroyed_bit))
		{
		}
		else if (barrel->state == _barrel_state_locked_recovering)
		{
		}
		else if (weapon_definition->weapon.flags.test(_weapon_cannot_fire_while_boosting_bit)
			&& owner_unit_index != NONE
			&& TEST_MASK(FLAG(object_get_type(owner_unit_index)), _object_mask_vehicle)
			&& unit_is_boosting(owner_unit_index))
		{
		}
		else if (weapon->weapon.flags.test(_weapon_overheated_bit))
		{
		}
		else if (weapon_definition->weapon.triggers.count == 1
			&& weapon_definition->weapon.barrels.count == 2
			&& TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4028, weapon_definition)->weapon.triggers, _weapon_trigger_primary, weapon_trigger_definition)->behavior == _weapon_trigger_behavior_latch_rocket_launcher
			&& weapon_barrel_get(weapon, barrel_index == _weapon_barrel_primary ? _weapon_barrel_secondary : _weapon_barrel_primary)->state == _barrel_state_locked_recovering)
		{
		}
		else if (barrel_definition->magazine_index != NONE)
		{
			weapon_magazine const *magazine = weapon_magazine_get(weapon, barrel_definition->magazine_index);

			if (magazine->rounds_loaded < barrel_definition->rounds_per_shot
				&& !barrel_definition->flags.test(_weapon_barrel_can_fire_with_partial_ammunition_bit)
				&& (weapon_definition->weapon.weapon_type == _weapon_type_shotgun || TEST_BIT(barrel->flags, _weapon_barrel_did_empty_click_bit)))
			{
			}
			else if (magazine->rounds_loaded < barrel_definition->minimum_rounds_loaded_per_shot
				&& TEST_BIT(barrel->flags, _weapon_barrel_did_empty_click_bit))
			{
			}
			else if (magazine->state != _magazine_idle && !fire_during_reloading)
			{
				if (weapon_definition->weapon.weapon_type == _weapon_type_shotgun)
				{
					weapon_magazine_finish_reload(weapon_index, barrel_definition->magazine_index, true);
					can_begin_firing = true;
				}
			}
			else
			{
				can_begin_firing = true;
			}
		}
		else
		{
			can_begin_firing = true;
		}

		if (can_begin_firing)
		{
			real_point3d weapon_origin;

			if (scenario_location_underwater(&weapon->object.location, object_get_origin(weapon_index, &weapon_origin), NULL))
			{
				can_begin_firing = false;
			}
		}
	}

	return can_begin_firing;
}

static void weapon_trigger_determine_analog_autofire_behavior(long weapon_index, long trigger_index, bool *fire, bool *alternate_effect, bool *clear)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger const *trigger = weapon_trigger_get(weapon, trigger_index);
	weapon_trigger_definition const *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4097, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);
	match_assert(THIS_FILE, 4099, trigger_definition);
	long analog_fire_down_ticks = game_seconds_to_ticks_round(trigger_definition->autofire.autofire_time);
	long analog_fire_cutoff = (byte)(UNSIGNED_CHAR_MAX * trigger_definition->autofire.autofire_throw);
	byte const k_minimum_depression_for_fire = 20;
	byte const k_minimum_release_for_clear = 20;
	byte const k_autofire_gimme = 250;

	*fire = false;
	*alternate_effect = false;
	*clear = false;

	if (weapon->weapon.primary_trigger < weapon->weapon.last_primary_trigger)
	{
		if (weapon->weapon.primary_trigger_direction == 1)
		{
			long total_depression = weapon->weapon.last_primary_trigger - weapon->weapon.last_hill_or_valley;

			if (total_depression > k_minimum_depression_for_fire)
			{
				*fire = true;
			}

			weapon->weapon.primary_trigger_direction = -1;
			weapon->weapon.last_hill_or_valley = weapon->weapon.last_primary_trigger;
			weapon->weapon.primary_trigger_down_ticks = 0;
		}
	}
	else if (weapon->weapon.primary_trigger == weapon->weapon.last_primary_trigger)
	{
		if (weapon->weapon.primary_trigger_direction == 1)
		{
			long current_depression = weapon->weapon.primary_trigger - weapon->weapon.last_hill_or_valley;

			weapon->weapon.primary_trigger_down_ticks = MIN(weapon->weapon.primary_trigger_down_ticks + 1, UNSIGNED_CHAR_MAX);
			if (weapon->weapon.primary_trigger_down_ticks >= analog_fire_down_ticks)
			{
				if (current_depression < analog_fire_cutoff && weapon->weapon.primary_trigger < k_autofire_gimme)
				{
					*fire = true;
				}
				else
				{
					*alternate_effect = true;
				}
			}
		}
	}
	else
	{
		if (weapon->weapon.primary_trigger_direction == -1)
		{
			long total_release = weapon->weapon.last_hill_or_valley - weapon->weapon.last_primary_trigger;

			if (total_release > k_minimum_release_for_clear)
			{
				*clear = true;
			}

			weapon->weapon.last_hill_or_valley = weapon->weapon.last_primary_trigger;
			weapon->weapon.primary_trigger_direction = 1;
			weapon->weapon.primary_trigger_down_ticks = 0;
		}
		else if (weapon->weapon.primary_trigger_direction == 0)
		{
			weapon->weapon.last_hill_or_valley = 0;
			weapon->weapon.primary_trigger_direction = 1;
			weapon->weapon.primary_trigger_down_ticks = 0;
		}
		else
		{
			long current_depression = weapon->weapon.primary_trigger - weapon->weapon.last_hill_or_valley;

			weapon->weapon.primary_trigger_down_ticks = MIN(weapon->weapon.primary_trigger_down_ticks + 1, UNSIGNED_CHAR_MAX);
			if (weapon->weapon.primary_trigger_down_ticks >= analog_fire_down_ticks)
			{
				if (current_depression < analog_fire_cutoff && weapon->weapon.primary_trigger < k_autofire_gimme)
				{
					*fire = true;
				}
				else
				{
					*alternate_effect = true;
				}
			}
		}
	}

	if (weapon->weapon.primary_trigger == 0 && !*fire && !*alternate_effect)
	{
		*clear = true;
	}

	if (!*clear && *fire
		&& (TEST_BIT(trigger->flags, _weapon_trigger_did_primary_autofire_action_bit) || TEST_BIT(trigger->flags, _weapon_trigger_did_secondary_autofire_action_bit)))
	{
		*fire = false;
	}

	if (!*clear && *alternate_effect
		&& (TEST_BIT(trigger->flags, _weapon_trigger_did_secondary_autofire_action_bit)
			|| (TEST_BIT(trigger_definition->flags, _weapon_trigger_autofire_single_action_bit) && TEST_BIT(trigger->flags, _weapon_trigger_did_primary_autofire_action_bit))))
	{
		*alternate_effect = false;
	}

	bool const k_debug_autofire = false;

	if (k_debug_autofire)
	{
		char status[80];

		csmemset(status, '_', 32);
		status[32] = '\0';
		for (long i = 0; i < 32; i++)
		{
			if (weapon->weapon.primary_trigger / 8 > i)
			{
				status[i] = '-';
			}
		}
		status[weapon->weapon.last_hill_or_valley / 8] = '#';

		console_printf("%s:%s%s%s", status, *fire ? "[fire]" : "", *clear ? "[clear]" : "", *alternate_effect ? "[alt]" : "");
	}

	weapon->weapon.last_primary_trigger = weapon->weapon.primary_trigger;
	weapon->weapon.primary_trigger = 0;
}

bool weapon_magazine_starting_continuous_reload(long weapon_index, short magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine const *magazine = weapon_magazine_get(weapon, magazine_index);

	return magazine->state == _magazine_reloading_continuous_starting;
}

void weapon_hold_trigger_hs(long weapon_index, long trigger_index, bool hold)
{
	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		if (trigger_index >= 0 && trigger_index < match_assert_return(THIS_FILE, 4280, weapon_definition)->weapon.triggers.count)
		{
			weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

			SET_BIT(trigger->flags, _weapon_trigger_held_from_script_bit, hold);
			object_wake(weapon_index);
		}
	}
}

static bool weapon_magazine_start_or_continue_reload(long weapon_index, short magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine const *magazine = weapon_magazine_get(weapon, magazine_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4301, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);
	bool reload_started = false;
	long reload_state;

	if (weapon_definition->weapon.weapon_type == _weapon_type_shotgun)
	{
		if (magazine->state == _magazine_reloading_continuous_underway || magazine->state == _magazine_reloading_continuous_ending)
		{
			reload_state = _magazine_reloading_continuous_underway;
		}
		else
		{
			reload_state = _magazine_reloading_continuous_starting;
		}
	}
	else
	{
		reload_state = _magazine_reloading_single;
	}

	if (weapon_magazine_state_interruptable(magazine->state, (short)reload_state) && weapon_magazine_state_change_ok(weapon_index))
	{
		long available_rounds = weapon_get_rounds_inventory(weapon_index, magazine_index, false);

		if ((available_rounds > 0 || cheat.infinite_ammo) && magazine->rounds_loaded < match_assert_return(THIS_FILE, 4334, magazine_definition)->rounds_loaded_maximum)
		{
			weapon_set_state(weapon_index, magazine_index + _weapon_state_primary_reload, false);
			weapon_magazine_set_state(weapon_index, magazine_index, (short)reload_state);
			weapon_effect_new(weapon_index, NONE, magazine_definition->reloading_effect.index, 0.0f, 0.0f);
			reload_started = true;
		}
	}

	return reload_started;
}

static bool weapon_magazine_state_change_ok(long weapon_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);

	return weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_state_idle
		&& weapon->weapon.triggers[_weapon_trigger_secondary].state == _trigger_state_idle
		&& weapon->weapon.state == _weapon_state_idle;
}

static void weapon_magazine_update_reload(long weapon_index, short magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_magazine_definition const *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4357, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);
	match_assert(THIS_FILE, 4359, magazine_definition);
	short new_rounds_loaded;

	if (TEST_BIT(magazine_definition->flags, _weapon_magazine_wastes_rounds_when_reloaded_bit))
	{
		magazine->rounds_loaded = 0;
	}

	if (cheat.infinite_ammo)
	{
		new_rounds_loaded = magazine->rounds_loaded + magazine_definition->rounds_reloaded;
	}
	else
	{
		long rounds_inventory = weapon_get_rounds_inventory(weapon_index, magazine_index, false);

		new_rounds_loaded = magazine->rounds_loaded + MIN(magazine_definition->rounds_reloaded, rounds_inventory);
	}

	new_rounds_loaded = MIN(new_rounds_loaded, magazine_definition->rounds_loaded_maximum);

	if (!cheat.infinite_ammo && weapon->item.flags.test(_item_belongs_to_player_bit))
	{
		weapon_take_inventory_rounds(weapon_index, magazine_index, new_rounds_loaded - magazine->rounds_loaded);
	}

	magazine->rounds_loaded = new_rounds_loaded;
	magazine->reload_timer = NONE;
	magazine->reload_duration = NONE;
	simulation_action_weapon_state_update(weapon_index);
}

static void weapon_magazine_finish_reload(long weapon_index, short magazine_index, bool interrupted)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine const *magazine = weapon_magazine_get(weapon, magazine_index);

	if (!interrupted && magazine->state == _magazine_reloading_continuous_underway)
	{
		weapon_send_message_to_unit(weapon_index, _unit_message_weapon_reload_continuous_exit);
	}
	else if (interrupted || magazine->state != _magazine_reloading_continuous_ending)
	{
		weapon_send_message_to_unit(weapon_index, _unit_message_weapon_idle);
	}

	weapon_magazine_set_state(weapon_index, magazine_index, _magazine_unchambered);
}

static void weapon_magazine_start_chamber(long weapon_index, short magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine const *magazine = weapon_magazine_get(weapon, magazine_index);

	if (weapon_magazine_state_interruptable(magazine->state, _magazine_chambering) && weapon_magazine_state_change_ok(weapon_index))
	{
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		weapon_magazine_definition const *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4441, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);
		match_assert(THIS_FILE, 4443, magazine_definition);

		weapon_effect_new(weapon_index, NONE, magazine_definition->chambering_effect.index, 0.0f, 0.0f);
		weapon_set_state(weapon_index, magazine_index + _weapon_state_primary_chamber, false);
		weapon_magazine_set_state(weapon_index, magazine_index, _magazine_chambering);
	}
}

static bool weapon_magazine_is_reloading(long weapon_index, short magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine const *magazine = weapon_magazine_get(weapon, magazine_index);
	bool reloading = false;

	switch (magazine->state)
	{
	case _magazine_reloading_single:
	case _magazine_reloading_continuous_starting:
	case _magazine_reloading_continuous_underway:
	case _magazine_reloading_continuous_ending:
	case _magazine_unchambered:
	case _magazine_chambering:
		reloading = true;
		break;
	}

	return reloading;
}

static void weapon_trigger_fully_charged(long weapon_index, short trigger_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition const *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4484, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);
	match_assert(THIS_FILE, 4486, trigger_definition);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_charged, (short)game_seconds_to_ticks_round(trigger_definition->charging.charged_time));
	weapon_set_state(weapon_index, trigger_index + _weapon_state_primary_charged, true);
	weapon_send_message_to_unit(weapon_index, _unit_message_weapon_charged);
}

static void weapon_trigger_release_charge(long weapon_index, short trigger_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition const *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4505, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);
	match_assert(THIS_FILE, 4507, trigger_definition);

	if (trigger_definition->charging.spew_time > 0.0f)
	{
		weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_spewing, (short)game_seconds_to_ticks_round(trigger_definition->charging.spew_time));
	}
	else
	{
		if (trigger_definition->secondary_barrel_index != NONE)
		{
			weapon_barrel_set_fire_bit(weapon_index, trigger_definition->secondary_barrel_index, true);
		}
		weapon_trigger_recover(weapon_index, trigger_index, true);
	}
}

static void weapon_trigger_overcharged(long weapon_index, short trigger_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition const *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4534, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);
	match_assert(THIS_FILE, 4536, trigger_definition);

	switch (trigger_definition->charging.overcharged_action)
	{
	case _weapon_trigger_overcharged_action_explodes:
		weapon_detonate(weapon_index);
		break;
	case _weapon_trigger_overcharged_action_fire:
		weapon_trigger_release_charge(weapon_index, trigger_index);
		break;
	}
}

static void weapon_trigger_idle(long weapon_index, short trigger_index)
{
	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_idle, 0);
}

static void weapon_barrel_set_fire_bit(long weapon_index, short barrel_index, bool fire)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);

	SET_BIT(barrel->flags, _weapon_barrel_fire_bit, fire);
}

static void weapon_barrel_clear_empty_click_bit(long weapon_index, short barrel_index)
{
	if (barrel_index >= 0 && barrel_index < k_barrels_per_weapon_datum)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);

		if (barrel->state != _barrel_state_firing)
		{
			SET_BIT(barrel->flags, _weapon_barrel_did_empty_click_bit, false);
		}
	}
}

void weapon_barrel_fire(long weapon_index, short barrel_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4605, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long damage_effect_index = NONE;
	long effect_definition_index = NONE;
	real effect_error = 0.0f;
	real effect_scale = 0.0f;
	bool fired = false;
	bool misfire = false;
	match_assert(THIS_FILE, 4616, barrel_definition);
	long rounds_this_shot = barrel_definition->rounds_per_shot;
	long bonus_shots = 0;

	object_wake(weapon_index);

	if (barrel->bonus_shot_fraction >= 1.0f)
	{
		bonus_shots = (long)floor(barrel->bonus_shot_fraction);
		rounds_this_shot *= bonus_shots + 1;
	}

	if (barrel_definition->magazine_index != NONE)
	{
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4634, weapon_definition)->weapon.magazines, barrel_definition->magazine_index, weapon_magazine_definition);
		weapon_magazine *magazine = weapon_magazine_get(weapon, barrel_definition->magazine_index);

		if (magazine->rounds_loaded < rounds_this_shot && magazine->rounds_loaded >= barrel_definition->rounds_per_shot)
		{
			bonus_shots = 0;
			rounds_this_shot = barrel_definition->rounds_per_shot;
		}

		if (magazine->rounds_loaded < rounds_this_shot && !barrel_definition->flags.test(_weapon_barrel_can_fire_with_partial_ammunition_bit))
		{
		}
		else if (weapon_definition->weapon.flags.test(_weapon_cannot_fire_at_maximum_age_bit)
			&& weapon->weapon.age >= 1.0f
			&& !weapon_has_infinite_ammo(weapon_index))
		{
		}
		else if (magazine->rounds_loaded < barrel_definition->minimum_rounds_loaded_per_shot)
		{
		}
		else if (weapon_definition->weapon.flags.test(_weapon_cannot_fire_while_boosting_bit)
			&& owner_unit_index != NONE
			&& TEST_BIT(_object_mask_vehicle, object_get_type(owner_unit_index))
			&& unit_is_boosting(owner_unit_index))
		{
		}
		else if (TEST_BIT(barrel->flags, _weapon_barrel_destroyed_bit))
		{
		}
		else
		{
			if (!cheat.bottomless_clip && weapon->item.flags.test(_item_belongs_to_player_bit))
			{
				magazine->rounds_loaded -= rounds_this_shot;
			}

			match_assert(THIS_FILE, 4680, magazine_definition);

			if (magazine->rounds_loaded <= 0)
			{
				magazine->rounds_loaded = 0;
			}
			else if (TEST_BIT(magazine_definition->flags, _weapon_magazine_must_be_chambered_every_shot_bit))
			{
				weapon_magazine_set_state(weapon_index, barrel_definition->magazine_index, _magazine_unchambered);
			}

			fired = true;
		}
	}
	else if (weapon_definition->weapon.flags.test(_weapon_cannot_fire_at_maximum_age_bit) && weapon->weapon.age >= 1.0f)
	{
	}
	else
	{
		fired = true;
	}

#ifndef TAG_BUILD
	if (fired)
	{
		simulation_action_weapon_state_update(weapon_index);
	}
#endif

	if (cheat.bottomless_clip)
	{
		fired = true;
	}

	if (barrel_definition->firing_effects.count > 0)
	{
		if (barrel->firing_effect_shots_remaining <= 0)
		{
			short original_firing_effect_index = barrel->firing_effect_index;
			short firing_effect_index = barrel_definition->flags.test(_weapon_barrel_random_firing_effects_bit)
				? _random(get_random_seed_address(), "weapon-firing-effect", THIS_FILE, 4722) % barrel_definition->firing_effects.count
				: barrel->firing_effect_index;

			do
			{
				if (barrel->firing_effects_used_flags == MASK(barrel_definition->firing_effects.count))
				{
					barrel->firing_effects_used_flags = 0;
				}

				do
				{
					firing_effect_index += 1;
					if (firing_effect_index >= barrel_definition->firing_effects.count)
					{
						firing_effect_index = 0;
					}
				}
				while (TEST_BIT(barrel->firing_effects_used_flags, firing_effect_index));

				barrel_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4741, barrel_definition)->firing_effects, firing_effect_index, barrel_firing_effect);
				barrel->firing_effect_index = firing_effect_index;
				barrel->firing_effects_used_flags |= FLAG(firing_effect_index);

				if (firing_effect->shots_lower_bound == firing_effect->shots_upper_bound)
				{
					barrel->firing_effect_shots_remaining = firing_effect->shots_lower_bound;
				}
				else
				{
					barrel->firing_effect_shots_remaining = _random_range(get_random_seed_address(), "weapon-fire-shots", THIS_FILE, 4751, firing_effect->shots_lower_bound, firing_effect->shots_upper_bound);
				}
			}
			while (barrel->firing_effect_shots_remaining <= 0 && firing_effect_index != original_firing_effect_index);
		}

		barrel->firing_effect_shots_remaining -= 1;

		{
			barrel_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4764, barrel_definition)->firing_effects, barrel->firing_effect_index, barrel_firing_effect);
			short index;

			if (weapon_definition->weapon.age_misfire_start > 0.0f
				&& weapon_definition->weapon.age_misfire_start < 1.0f
				&& weapon->weapon.age > weapon_definition->weapon.age_misfire_start)
			{
				real misfire_chance = (weapon->weapon.age - weapon_definition->weapon.age_misfire_start) * weapon_definition->weapon.age_misfire_chance
					/ (1.0f - weapon_definition->weapon.age_misfire_start);

				if (_real_random(get_random_seed_address(), "weapon-misfire", THIS_FILE, 4776) < misfire_chance)
				{
					misfire = true;
				}
			}

			if (!fired)
			{
				index = _weapon_barrel_effect_empty_effect;
				effect_scale = 1.0f;
				effect_error = 0.0f;

				SET_BIT(barrel->flags, _weapon_barrel_did_empty_click_bit, true);
				SET_BIT(barrel->flags, _weapon_barrel_did_firing_effect_this_burst_bit, true);
			}
			else if (misfire)
			{
				index = _weapon_barrel_effect_overheated_effect;
				effect_scale = barrel->rate_of_fire;
				effect_error = 0.0f;
			}
			else
			{
				index = _weapon_barrel_effect_firing_effect;
				effect_scale = barrel->rate_of_fire;
				effect_error = weapon_definition->weapon.heat_overheated_threshold == 0.0f
					? 0.0f
					: weapon->weapon.heat / weapon_definition->weapon.heat_overheated_threshold;
			}

			match_assert(THIS_FILE, 4808, index>=0 && index<k_weapon_barrel_effect_count);

			effect_definition_index = firing_effect->effects[index].index;
			damage_effect_index = firing_effect->damage_effects[index].index;
		}
	}

	if (fired)
	{
		if (bonus_shots != 0)
		{
			barrel->bonus_shot_fraction -= bonus_shots;
		}

		barrel->fire_count += bonus_shots + 1;
		barrel->bonus_shot_count = (unsigned short)bonus_shots;
		barrel->staggered_marker_offset++;
		weapon->weapon.game_time_last_fired = game_time_get();

		weapon_send_message_to_unit(weapon_index, misfire
			? (barrel_index == _weapon_barrel_primary ? _unit_message_weapon_primary_misfire : _unit_message_weapon_secondary_misfire)
			: (barrel_index == _weapon_barrel_primary ? _unit_message_weapon_primary_fire : _unit_message_weapon_secondary_fire));
		weapon_barrel_start_ejection_port(weapon_index, barrel_index, false);

		if (barrel_definition->illumination_recovery_time > 0.0f)
		{
			barrel->illumination = 1.0f;
		}

		if (game_is_multiplayer())
		{
			long projectile_owner_unit_index = weapon_get_projectile_owner_unit_index(weapon_index);

			if (projectile_owner_unit_index != NONE)
			{
				unit_datum *unit = unit_get(projectile_owner_unit_index);

				if (unit->unit.player_index != NONE)
				{
					game_engine_player_fired_weapon(unit->unit.player_index);
				}
			}
		}

		if (owner_unit_index != NONE && unit_get(owner_unit_index)->unit.player_index != NONE)
		{
			unit_active_camouflage_ding(owner_unit_index, weapon_definition->weapon.active_camo_ding, weapon_definition->weapon.active_camo_regrowth_rate);
		}

		if (!cheat.bottomless_clip)
		{
			weapon->weapon.heat += barrel_definition->heat_generated_per_round;
		}

		if (!weapon->item.flags.test(_item_belongs_to_player_bit) && weapon->weapon.heat > weapon_definition->weapon.heat_overheated_threshold)
		{
			weapon->weapon.heat = weapon_definition->weapon.heat_overheated_threshold;
		}
		else if (weapon->weapon.heat > 1.0f)
		{
			weapon->weapon.heat = 1.0f;
		}

		if (!weapon_definition->weapon.flags.test(_weapon_ages_with_each_kill_bit))
		{
			weapon_age(weapon_index, barrel_definition->age_generated_per_round);
		}

		weapon_set_state(weapon_index, barrel_index == _weapon_barrel_primary ? _weapon_state_primary_recoil : _weapon_state_secondary_recoil, false);

		if (!misfire)
		{
			SET_BIT(barrel->flags, _weapon_barrel_create_projectiles_bit, true);
			weapon->weapon.flags.set(_weapon_create_projectiles_bit, true);
#ifndef TAG_BUILD
			object_make_noise(owner_unit_index, _sound_type_shooting, (e_ai_sound_volume)barrel_definition->firing_noise);
#endif
		}

		if (owner_unit_index != NONE && damage_effect_index != NONE)
		{
			long ultimate_weapon_control_unit_index = unit_get_ultimate_weapon_control_unit_index(owner_unit_index);
			long reflexive_damage_unit_index = ultimate_weapon_control_unit_index == NONE ? owner_unit_index : ultimate_weapon_control_unit_index;

			unit_create_reflexive_damage(reflexive_damage_unit_index, damage_effect_index);
		}

		if (weapon_definition->weapon.weapon_type == _weapon_type_plasma_pistol && barrel_index == _weapon_barrel_secondary)
		{
			weapon->weapon.flags.set(_weapon_overheat_recoil_bit, true);
		}

		if (owner_unit_index != NONE)
		{
			long user_index = user_index_from_unit_index(owner_unit_index);

			if (user_index != NONE)
			{
				real_euler_angles2d permanent_impulse;
				real angle_change_scale = transition_function_evaluate(barrel_definition->angle_change_function, barrel->angle_change_scale);
				real angle_change = (barrel_definition->final_angle_change_per_shot - barrel_definition->initial_angle_change_per_shot) * angle_change_scale + barrel_definition->initial_angle_change_per_shot;

				permanent_impulse.yaw = 0.0f;
				permanent_impulse.pitch = angle_change;
				player_control_permanent_impulse(user_index, &permanent_impulse);
			}

			unit_unzoom(owner_unit_index, true);
		}
	}

	if (weapon->weapon.heat > weapon_definition->weapon.heat_detonation_threshold
		&& _real_random(get_random_seed_address(), "weapon-overheated-detonate", THIS_FILE, 4951) < weapon_definition->weapon.overheated_explosion_fraction)
	{
		weapon_detonate(weapon_index);
	}

	barrel->firing_idle_ticks = 0;

	if (barrel_definition->flags.test(_weapon_barrel_stagger_across_multiple_markers_bit))
	{
		string_id marker_name = weapon_barrel_get_marker_name(weapon_index, barrel_index);
		object_marker markers[MAXIMUM_MARKERS_PER_OBJECT];
		long marker_count = object_get_markers_by_string_id(weapon_get_effect_object_index(weapon_index), marker_name, markers, NUMBEROF(markers));

		if (marker_count >= 1)
		{
			long marker_index = barrel->staggered_marker_offset % marker_count;
			long effect_object_index = weapon_get_effect_object_index(weapon_index);
			long effect_node_index = markers[marker_index].node_index;
			s_effect_vector effect_vector;

			effect_vector.name = marker_name;
			effect_vector.position = markers[marker_index].matrix.position;
			effect_vector.forward = markers[marker_index].matrix.forward;

			effect_new_attached_from_markers(effect_definition_index, NULL, effect_object_index, (short)effect_node_index, 1, &effect_vector, effect_scale, effect_error, NULL, NULL, false);
		}
	}
	else
	{
		barrel->effect_index = weapon_effect_new(weapon_index, barrel->effect_index, effect_definition_index, effect_scale, effect_error);
	}
}

static long weapon_effect_new(long weapon_index, long effect_index, long effect_definition_index, real effect_scale, real effect_error)
{
	long result_index = NONE;

	if (effect_definition_index != NONE)
	{
		long effect_object_index = weapon_get_effect_object_index(weapon_index);
		long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

		switch (tag_get_group_tag(effect_definition_index))
		{
		case EFFECT_DEFINITION_TAG:
			result_index = effect_index;
			if (!effect_ping(effect_index, effect_definition_index))
			{
				result_index = effect_new_from_object(effect_definition_index, NULL, effect_object_index, effect_scale, effect_error, NULL, NULL);
			}
			break;

		case SOUND_DEFINITION_TAG:
			object_impulse_sound_new(owner_unit_index, effect_definition_index, NONE, global_origin3d, global_forward3d, effect_scale);
			break;

		default:
			match_halt(THIS_FILE, 5035);
		}
	}

	return result_index;
}

static long weapon_effect_looping_new(long weapon_index, long effect_definition_index)
{
	long new_effect_index = NONE;

	if (effect_definition_index != NONE)
	{
		long object_index = weapon_get_effect_object_index(weapon_index);

		if (object_index != NONE)
		{
			new_effect_index = effect_new_looping(effect_definition_index, object_index, _string_id_empty_string, _string_id_empty_string, 0);
		}
	}

	return new_effect_index;
}

static void weapon_trigger_recover(long weapon_index, short trigger_index, bool clear_firing_flags)
{
	weapon_trigger_idle(weapon_index, trigger_index);

	if (clear_firing_flags)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

		SET_BIT(trigger->flags, _weapon_trigger_did_primary_autofire_action_bit, false);
		SET_BIT(trigger->flags, _weapon_trigger_did_secondary_autofire_action_bit, false);
	}
}

static bool weapon_trigger_can_begin_charging(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5086, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);
	bool can_start_charging = true;
	match_assert(THIS_FILE, 5089, trigger_definition);

	if (trigger_definition->secondary_barrel_index != NONE && trigger_definition->secondary_barrel_index < weapon_definition->weapon.barrels.count)
	{
		weapon_barrel *barrel = weapon_barrel_get(weapon, trigger_definition->secondary_barrel_index);

		if (barrel->state != _barrel_state_idle)
		{
			can_start_charging = false;
		}
	}

	if (weapon->weapon.age >= 1.0f)
	{
		can_start_charging = false;
	}

	return can_start_charging;
}

static void weapon_trigger_begin_tracking(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_tracking, 0);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

static void weapon_trigger_begin_safe_tracking(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_safe_tracking, 0);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

static void weapon_trigger_begin_locked(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long locked_ticks = game_tick_rate();

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_locked, (short)locked_ticks);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

static void weapon_trigger_begin_locking(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long locking_ticks = game_seconds_to_ticks_round(k_weapon_locking_time);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_locking, (short)locking_ticks);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

static void weapon_trigger_begin_charging(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5181, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	match_assert(THIS_FILE, 5185, trigger_definition);

	trigger->charging_effect_index = weapon_effect_new(weapon_index, NONE, trigger_definition->charging.charging_effect.index, 0.0f, 0.0f);
	damage_effect_new_on_object(weapon_index, trigger_definition->charging.charging_damage_effect.index);
	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_charging, (short)game_seconds_to_ticks_round(trigger_definition->charging.charging_time));

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

static void weapon_barrel_idle(long weapon_index, short barrel_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 5209, weapon_definition);
	weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5211, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);

	barrel->firing_idle_ticks = 0;
	barrel->fire_count = 0;
	barrel->state = _barrel_state_idle;
	match_assert(THIS_FILE, 5218, barrel_definition);

	if (!barrel_definition->flags.test(_weapon_barrel_dont_clear_fire_after_recovering_bit))
	{
		weapon_barrel_set_fire_bit(weapon_index, barrel_index, false);
	}
}

void weapon_barrel_recover(long weapon_index, short barrel_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5235, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
	match_assert(THIS_FILE, 5237, barrel_definition);
	real total_recovery_ticks_real = game_seconds_to_ticks_real(barrel_definition->fire_recovery_time);
	real locked_recovery_ticks_real = (1.0f - barrel_definition->soft_recovery_fraction) * total_recovery_ticks_real;
	long locked_recovery_ticks = (long)floor(locked_recovery_ticks_real);
	real leftover_recovery_ticks = total_recovery_ticks_real - floor(total_recovery_ticks_real);

	barrel->recovery_overflow += leftover_recovery_ticks;

	if (barrel->recovery_overflow >= 1.0f)
	{
		real extra_recovery_ticks_real = floor(barrel->recovery_overflow);

		barrel->recovery_overflow -= extra_recovery_ticks_real;
		locked_recovery_ticks += (long)extra_recovery_ticks_real;
	}

	barrel->state = _barrel_state_locked_recovering;
	barrel->state_timer = (short)locked_recovery_ticks;
}

static void weapon_barrel_finish_recover(long weapon_index, short barrel_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5269, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
	match_assert(THIS_FILE, 5271, barrel_definition);
	real total_recovery_ticks_real = game_seconds_to_ticks_real(barrel_definition->fire_recovery_time);
	long total_runtime_recovery_ticks = (long)floor(total_recovery_ticks_real);
	real locked_recovery_ticks_real = game_seconds_to_ticks_real((1.0f - barrel_definition->soft_recovery_fraction) * barrel_definition->fire_recovery_time);
	long locked_recovery_ticks = (long)floor(locked_recovery_ticks_real);
	long unlocked_recovery_ticks = total_runtime_recovery_ticks - locked_recovery_ticks;

	barrel->state = _barrel_state_recovering;
	barrel->state_timer = (short)unlocked_recovery_ticks;

	if (unlocked_recovery_ticks == 0)
	{
		weapon_barrel_idle(weapon_index, barrel_index);
	}
}

static void weapon_detonate(long weapon_index)
{
	if (game_is_predicted())
	{
		return;
	}

	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	weapon_effect_new(weapon_index, NONE, weapon_definition->weapon.detonation_effect.index, 0.0f, 0.0f);
	damage_effect_new_on_object(weapon_index, weapon_definition->weapon.detonation_damage_effect.index);
	object_delete(weapon_index);
}

static void weapon_trigger_change_state(long weapon_index, short trigger_index, short new_state, short new_state_timer)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 5320, trigger_index>=0 && trigger_index<k_triggers_per_weapon_datum);
	match_assert(THIS_FILE, 5321, new_state>=0 && new_state<k_trigger_state_count);

	weapon->weapon.triggers[trigger_index].state = (char)new_state;
	weapon->weapon.triggers[trigger_index].state_timer = new_state_timer;
}

static void weapon_reset(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 5334, weapon_definition);

	for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

		trigger->state = _trigger_state_idle;
		trigger->state_timer = 0;
	}

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine_set_state(weapon_index, magazine_index, _magazine_idle);
	}

	weapon_reset_first_person_emulation(weapon_index);
	object_wake(weapon_index);
}

static void weapon_barrel_create_projectiles(long weapon_index, short barrel_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5376, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long projectile_owner_unit_index = weapon_get_projectile_owner_unit_index(weapon_index);
	object_marker markers[MAXIMUM_MARKERS_PER_OBJECT];
	short marker_index;
	short marker_count;
	real_point3d common_origin;
	unsigned long skew_seed = weapon_index;
	long skewed_marker_index = NONE;
	bool projectiles_are_created = true;
	bool projectiles_are_simulation_entities = false;
	bool projectiles_are_simulation_events = false;
	short projectile_shot_id = NONE;
	bool dual_wielded = weapon_is_dual_wielded(weapon_index);
	real dual_error_theta = unit_get_weapon_dual_error_theta(owner_unit_index, weapon_index);
	long predicted_impact_object_index = NONE;
	short predicted_impact_node_index = NONE;
	real_point3d predicted_impact_position = { 0.0f };

	if (weapon_definition->weapon.flags.test(_weapon_uses_old_dual_weapon_error_bit))
	{
		dual_error_theta = dual_wielded ? 1.0f : 0.0f;
	}

	if (game_is_distributed())
	{
		match_assert(THIS_FILE, 5409, barrel_definition);

		switch (barrel_definition->barrel_prediction_type)
		{
		case _barrel_prediction_type_instant:
			projectiles_are_simulation_events = true;
			break;

		case _barrel_prediction_type_continuous:
			break;

		default:
			projectiles_are_simulation_events = true;
			projectiles_are_simulation_entities = true;
			projectiles_are_created = !game_is_predicted();
			break;
		}
	}

	{
		string_id barrel_marker_name = weapon_barrel_get_marker_name(weapon_index, barrel_index);

		marker_count = object_get_markers_by_string_id(weapon_get_effect_object_index(weapon_index), barrel_marker_name, markers, MAXIMUM_MARKERS_PER_OBJECT);
	}

	if (marker_count == 0)
	{
		marker_count = 1;
	}

	if (!barrel_definition->flags.test(_weapon_barrel_uses_weapon_origin_bit))
	{
		marker_count = 1;
	}

	if (barrel_definition->flags.test(_weapon_barrel_projectiles_fire_parallel_bit))
	{
		common_origin = *global_origin3d;

		for (short index = 0; index < marker_count; index++)
		{
			add_vectors3d((real_vector3d *)&markers[index].matrix.position, (real_vector3d *)&common_origin, (real_vector3d *)&common_origin);
		}

		scale_vector3d((real_vector3d *)&common_origin, 1.0f / marker_count, (real_vector3d *)&common_origin);
	}

	if (TEST_BIT(barrel->flags, _weapon_barrel_damaged_bit))
	{
		skewed_marker_index = _random(&skew_seed, NULL, THIS_FILE, 5458) % marker_count;
	}

	if (barrel_definition->projectile.index != NONE && projectile_owner_unit_index != NONE)
	{
		unit_datum const *projectile_owner_unit = unit_get(projectile_owner_unit_index);

		if (projectile_owner_unit->unit.player_index != NONE)
		{
			projectile_definition const *projectile_definition = projectile_definition_get(barrel_definition->projectile.index);
			byte damage_reporting_info = damage_reporting_info_build(projectile_definition->projectile.damage_reporting_type, _damage_reporting_modifier_none);

			projectile_shot_id = game_engine_notify_shot_fired(projectile_owner_unit->unit.player_index, damage_reporting_info);
		}
	}

	for (marker_index = 0; marker_index < marker_count; marker_index++)
	{
		real_point3d origin;
		real_vector3d forward;
		real_vector3d inherited_velocity = *global_zero_vector3d;
		bool has_local_velocity_frame = false;
		real_vector3d local_velocity_frame;
		real inherited_velocity_magnitude = 0.0f;
		real desired_error_angle = 0.0f;
		real suggested_velocity = 0.0f;
		s_projectile_targeting_data targeting_data;
		long projectile_definition_index;
		short projectile_count;
		bool player_first_person_projectile = false;
		bool fire_from_this_marker = true;

		if (marker_count > 1 && barrel_definition->flags.test(_weapon_barrel_stagger_across_multiple_markers_bit))
		{
			fire_from_this_marker = barrel->staggered_marker_offset % marker_count == marker_index;
		}

		if (!fire_from_this_marker)
		{
			continue;
		}

		projectile_targeting_data_new(&targeting_data);
		origin = markers[marker_index].matrix.position;
		forward = markers[marker_index].matrix.forward;

		if (!barrel_definition->flags.test(_weapon_barrel_projectiles_cannot_be_aimed_bit) && owner_unit_index != NONE)
		{
			unit_datum *owner_unit = unit_get(owner_unit_index);
			unit_definition const *owner_unit_definition = unit_definition_get(owner_unit->definition_index);

			if (!owner_unit->object.damage_flags.test(_object_dead_bit))
			{
				long owner_player_index = owner_unit->unit.player_index;
				long owner_actor_index = owner_unit->unit.actor_index;
				s_aim_assist_targeting_result const *owner_aim_assist_targeting = &owner_unit->unit.aim_assist_data;
				bool offset_origin = owner_unit_definition->unit.flags.test(_unit_fires_from_camera_bit);
				bool offset_aim = true;
				long gunner_unit_index = owner_unit_index;

				if (owner_player_index != NONE)
				{
					player_first_person_projectile = true;
				}

				{
					unit_datum const *gunner_unit = owner_unit;

					while (gunner_unit->unit.weapon_control_unit_index != NONE)
					{
						gunner_unit_index = gunner_unit->unit.weapon_control_unit_index;
						gunner_unit = unit_get(gunner_unit->unit.weapon_control_unit_index);
						owner_player_index = gunner_unit->unit.player_index;
						owner_actor_index = gunner_unit->unit.actor_index;
						owner_aim_assist_targeting = &gunner_unit->unit.aim_assist_data;
					}
				}

#ifndef TAG_BUILD
				if (owner_actor_index != NONE && actor_firing_blindly(owner_actor_index))
				{
					offset_aim = false;
				}
#endif

				if (owner_unit->unit.weapon_control_unit_index != NONE)
				{
					offset_aim = false;
				}

				unit_adjust_projectile_ray(
					gunner_unit_index,
					&origin,
					&forward,
					&inherited_velocity,
					owner_player_index != NONE ? &barrel_definition->first_person_weapon_offset : NULL,
					offset_origin,
					offset_aim,
					true);

				has_local_velocity_frame = object_get_early_mover_local_space_velcotiy(gunner_unit_index, &local_velocity_frame, true);

				inherited_velocity_magnitude = dot_product3d(&inherited_velocity, &forward);

				if (inherited_velocity_magnitude < 0.0f)
				{
					inherited_velocity_magnitude = 0.0f;
				}

				if (barrel_definition->flags.test(_weapon_barrel_uses_weapon_origin_bit) && owner_unit_index != NONE)
				{
					real_point3d camera_position;
					real_point3d good_position;

					origin = markers[marker_index].matrix.position;
					unit_get_camera_position(owner_unit_index, &camera_position);

					if (collision_find_good_projectile_point(&camera_position, &origin, &good_position, object_get_root_object(owner_unit_index), NONE))
					{
						origin = good_position;
					}
				}

				if (owner_player_index != NONE)
				{
					bool primary_weapon = unit_get_current_primary_weapon(owner_unit_index) == weapon_index;

					if (barrel_definition->flags.test(_weapon_barrel_tracks_projectile_bit)
						&& owner_aim_assist_targeting->object_index != NONE
						&& owner_aim_assist_targeting->primary_autoaim_level > 0.0f)
					{
						long const k_barrel_that_fires_charged_plasma_bolts_index = _weapon_barrel_secondary;
						bool targeting_valid = true;

						if (weapon_is_charged_plasma_pistol(weapon_index, true)
							&& barrel_index == k_barrel_that_fires_charged_plasma_bolts_index
							&& !weapons_aim_assist_targeting_is_valid_for_plasma_pistol_lock(owner_aim_assist_targeting))
						{
							targeting_valid = false;
						}

						if (targeting_valid)
						{
							targeting_data.object_index = owner_aim_assist_targeting->object_index;
							targeting_data.model_target_index = (short)owner_aim_assist_targeting->model_target_index;
						}
					}
					else if (barrel_definition->flags.test(_weapon_barrel_fires_locked_projectiles_bit) && weapon->weapon.tracked_object_index != NONE)
					{
						targeting_data.object_index = weapon->weapon.tracked_object_index;
						targeting_data.model_target_index = weapon->weapon.tracked_model_target_index;
					}
					else
					{
						if (player_aim_projectile(owner_player_index, owner_aim_assist_targeting, primary_weapon, &origin, &forward))
						{
						}
					}
				}
				else if (owner_actor_index != NONE)
				{
					bool ai_aim_success;

#ifndef TAG_BUILD
					if (barrel_definition->flags.test(_weapon_barrel_projectiles_fire_parallel_bit))
					{
						ai_aim_success = actor_aim_projectile(owner_actor_index, &common_origin, &forward, &suggested_velocity, &desired_error_angle, &targeting_data.object_index);
					}
					else
					{
						ai_aim_success = actor_aim_projectile(owner_actor_index, &origin, &forward, &suggested_velocity, &desired_error_angle, &targeting_data.object_index);
					}
#endif

					if (barrel_definition->flags.test(_weapon_barrel_fires_locked_projectiles_bit) && targeting_data.object_index != NONE)
					{
						e_object_type object_type = object_get_type(targeting_data.object_index);
						bool disable_tracking = false;

						if (object_type == _object_type_biped)
						{
							unit_datum const *unit = unit_get(targeting_data.object_index);

							if (unit->unit.parent_seat_index == NONE)
							{
								disable_tracking = true;
							}
						}
						else if (object_type != _object_type_vehicle)
						{
							disable_tracking = true;
						}

						if (disable_tracking)
						{
							targeting_data.object_index = NONE;
							targeting_data.model_target_index = NONE;
							console_printf("AI removing tracking from rocket");
						}
						else
						{
							console_printf("AI firing tracked rocket");
						}
					}

#ifdef TAG_BUILD
					ai_aim_success = true;
#endif

					if (!ai_aim_success)
					{
						continue;
					}
				}
			}
		}

		if (TEST_BIT(barrel->flags, _weapon_barrel_damaged_bit) && marker_index == skewed_marker_index)
		{
			real skew_min = k_degrees_to_radians * barrel_definition->damage_error_lower_bound;
			real skew_max = k_degrees_to_radians * barrel_definition->damage_error_upper_bound;
			real_vector3d rotation_vector = markers[marker_index].matrix.up;
			real skew_distance = _real_random_range(&skew_seed, NULL, THIS_FILE, 5716, skew_min, skew_max);
			real skew_rotation = _real_random_range(&skew_seed, NULL, THIS_FILE, 5717, 0.0f, 2.0f * _pi);

			rotate_vector_about_axis(&rotation_vector, &forward, sine(skew_rotation), cosine(skew_rotation));
			rotate_vector_about_axis(&forward, &rotation_vector, sine(skew_distance), cosine(skew_distance));
		}

		if (barrel_index == _weapon_barrel_primary && weapon->weapon.alternate_shots_loaded > 0)
		{
			weapon_barrel_definition const *secondary_barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5730, weapon_definition)->weapon.barrels, _weapon_barrel_secondary, weapon_barrel_definition);

			projectile_definition_index = secondary_barrel_definition->projectile.index;
			projectile_count = weapon->weapon.alternate_shots_loaded;
			projectile_count *= barrel_definition->projectiles_per_shot;
			weapon->weapon.alternate_shots_loaded = 0;
		}
		else
		{
			projectile_definition_index = barrel_definition->projectile.index;
			projectile_count = barrel_definition->projectiles_per_shot;
		}

		if (barrel->bonus_shot_count > 0)
		{
			projectile_count = projectile_count * (barrel->bonus_shot_count + 1);
			barrel->bonus_shot_count = 0;
		}

		if (projectile_definition_index != NONE)
		{
			long projectile_owner_unit_index = weapon_get_projectile_owner_unit_index(weapon_index);
			short projectile_index;
			real_vector3d first_forward;

			for (projectile_index = 0; projectile_index < projectile_count; projectile_index++)
			{
				object_placement_data data;
				s_damage_owner damage_owner;
				bool tracer = false;

				if (projectile_owner_unit_index != NONE)
				{
					unit_datum const *projectile_owner_unit = unit_get(projectile_owner_unit_index);

					damage_owner.damage_owner_object_index = projectile_owner_unit_index;
					damage_owner.damage_owner_player_index = projectile_owner_unit->unit.player_index;
					damage_owner.damage_owner_team_index = projectile_owner_unit->unit.team_index;
				}
				else
				{
					damage_owner.damage_owner_object_index = NONE;
					damage_owner.damage_owner_player_index = NONE;
					damage_owner.damage_owner_team_index = NONE;
				}

				object_placement_data_new(&data, projectile_definition_index, projectile_owner_unit_index, &damage_owner);
				data.position = origin;
				data.forward = forward;

				if (player_first_person_projectile)
				{
					SET_BIT(data.flags, _new_object_disable_automatic_deletion_outside_map_bit, true);
				}

				if (barrel->rate_of_fire == 0.0f || barrel->sequential_non_tracer_rounds++ >= barrel_definition->rounds_between_tracers)
				{
					tracer = true;
					barrel->sequential_non_tracer_rounds = 0;
				}

				if (desired_error_angle == 0.0f)
				{
					real current_error = barrel->current_error;
					real dual_lower_bound = barrel_definition->projectile_dual_error_angle_lower_bound == 0.0f ? barrel_definition->projectile_error_angle_lower_bound : barrel_definition->projectile_dual_error_angle_lower_bound;
					real dual_upper_bound = barrel_definition->projectile_dual_error_angle_upper_bound == 0.0f ? barrel_definition->projectile_error_angle_upper_bound : barrel_definition->projectile_dual_error_angle_upper_bound;
					real lower_bound = dual_error_theta * dual_lower_bound + (1.0f - dual_error_theta) * barrel_definition->projectile_error_angle_lower_bound;
					real upper_bound = dual_error_theta * dual_upper_bound + (1.0f - dual_error_theta) * barrel_definition->projectile_error_angle_upper_bound;

					desired_error_angle = interpolate_linear(lower_bound, upper_bound, current_error);
				}

				if (!barrel_definition->flags.test(_weapon_barrel_use_error_when_unzoomed_bit) || !weapon->weapon.control_flags.test(_weapon_control_zoomed_bit))
				{
					real cone_angle = dual_error_theta * barrel_definition->projectile_dual_error_inner_cone_angle + (1.0f - dual_error_theta) * barrel_definition->projectile_error_inner_cone_angle;

					_random_vector_in_cone3d(get_random_seed_address(), "weapon-random-error", THIS_FILE, 5819, &data.forward, cone_angle, desired_error_angle, &data.forward);
				}

				if (barrel_definition->flags.test(_weapon_barrel_projectiles_have_identical_error_bit))
				{
					if (projectile_index == 0)
					{
						first_forward = data.forward;
					}
					else
					{
						data.forward = first_forward;
					}
				}

				normalize3d(perpendicular3d(&data.forward, &data.up));
				projectile_distribute(
					&data.forward,
					&data.up,
					barrel_definition->projectile_distribution_function,
					barrel_definition->projectile_distribution_angle,
					projectile_index,
					projectile_count);
				scale_vector3d(&data.forward, inherited_velocity_magnitude, &data.translational_velocity);

				if (has_local_velocity_frame)
				{
					real_vector3d forward_component;
					real_vector3d lateral_local_frame_component;

					scale_vector3d(&data.forward, dot_product3d(&data.forward, &local_velocity_frame), &forward_component);
					subtract_vectors3d(&local_velocity_frame, &forward_component, &lateral_local_frame_component);
					add_vectors3d(&data.translational_velocity, &lateral_local_frame_component, &data.translational_velocity);
				}

				if (suggested_velocity > 0.0f)
				{
					projectile_definition const *projectile_definition = projectile_definition_get(barrel_definition->projectile.index);

					if (suggested_velocity < projectile_definition->projectile.initial_velocity)
					{
						point_from_line3d(
							(real_point3d *)&data.translational_velocity,
							&data.forward,
							suggested_velocity - projectile_definition->projectile.initial_velocity,
							(real_point3d *)&data.translational_velocity);
					}
				}

				if (projectiles_are_created)
				{
					long projectile_object_index = object_new(&data);

					if (projectile_object_index != NONE)
					{
						projectile_datum *projectile = projectile_get(projectile_object_index);
						real damage_scale = dual_error_theta * barrel_definition->dual_weapon_damage_scale + (1.0f - dual_error_theta) * 1.0f;

						projectile->projectile.damage_scale = damage_scale;
						projectile->projectile.shot_id = projectile_shot_id;

						if (suggested_velocity > 0.0f)
						{
							projectile->projectile.flags.set(_projectile_disable_deceleration_bit, true);
						}

						projectile_set_targeting_data(projectile_object_index, &targeting_data);

						if (!tracer)
						{
							projectile_kill_tracer(projectile_object_index);
						}

#ifndef TAG_BUILD
						if (projectiles_are_simulation_entities)
						{
							simulation_action_object_create(projectile_object_index);
						}
#endif

						projectile->projectile.weapon_definition_index = weapon->definition_index;
						projectile_initial_update(projectile_object_index);

						if (projectiles_are_simulation_events
							&& barrel_definition->barrel_prediction_type == _barrel_prediction_type_instant
							&& projectile->projectile.flags.test(_projectile_collided_once_anywhere_bit)
							&& projectile_definition_get(projectile->definition_index)->projectile.flags.test(_projectile_instantaneous_update_bit)
							&& projectile->projectile.flags.test(_projectile_collided_with_simulation_object_bit))
						{
							long hit_object_index = projectile->projectile.simulation_collision_object_index;
							object_datum const *hit_object = NULL;

							match_assert(THIS_FILE, 5920, hit_object_index != NONE);
							hit_object = object_get(hit_object_index);

							if (hit_object->object.simulation_entity_index != NONE)
							{
								long object_node_matrices_count = 0;
								real_matrix4x3 *object_node_matrices = object_get_node_matrices(hit_object_index, &object_node_matrices_count);

								if (projectile->projectile.simulation_collision_object_node_index >= 0
									&& projectile->projectile.simulation_collision_object_node_index < object_node_matrices_count)
								{
									real_matrix4x3 const *node_matrix = &object_node_matrices[projectile->projectile.simulation_collision_object_node_index];
									real_matrix4x3 hit_node_space_transform;
									real_point3d projectile_world_position;

									object_get_origin(projectile_object_index, &projectile_world_position);
									matrix4x3_inverse(node_matrix, &hit_node_space_transform);
									matrix4x3_transform_point(&hit_node_space_transform, &projectile_world_position, &predicted_impact_position);
									predicted_impact_node_index = projectile->projectile.simulation_collision_object_node_index;
									predicted_impact_object_index = hit_object_index;
								}
							}
						}
					}
				}
			}
		}

		if (!game_is_predicted() && barrel_definition->damage_effect.index != NONE)
		{
			s_damage_data damage_data;

			damage_data_new(&damage_data, barrel_definition->damage_effect.index);
			damage_data.scale = 1.0f;
			SET_BIT(damage_data.flags, _damage_from_weapon_bit, true);
			damage_data.origin = origin;
			damage_data.epicenter = damage_data.origin;
			damage_data.area_of_effect_forward = forward;
			damage_data.damage_creating_object_index = owner_unit_index;
			damage_data.damage_reporting_info = damage_reporting_info_build(barrel_definition->damage_effect_reporting_type, _damage_reporting_modifier_none);
			object_get_location(weapon_index, &damage_data.location);

			if (owner_unit_index != NONE)
			{
				damage_compute_damage_owner_from_object_index(owner_unit_index, &damage_data.damage_owner);
			}

			area_of_effect_cause_damage(&damage_data, owner_unit_index);
		}
	}

#ifndef TAG_BUILD
	if (projectiles_are_simulation_events)
	{
		simulation_action_weapon_fire(weapon_index, barrel_index, predicted_impact_object_index, predicted_impact_node_index, &predicted_impact_position);
	}
#endif
}

static void projectile_distribute(real_vector3d *forward, real_vector3d *up, short distribution_function, real distribution_angle, short index, short count)
{
	real phase;
	real cosine_phase;
	real sine_phase;

	if (TEST_BIT(count, 0))
	{
		if (index == 0)
		{
			phase = 0.0f;
		}
		else
		{
			short integer_phase = index - 1;

			integer_phase = TEST_BIT(integer_phase, 0) ? integer_phase >> 1 : -(integer_phase >> 1);
			phase = integer_phase;
		}
	}
	else
	{
		phase = (index >> 1) - 0.5f;

		if (TEST_BIT(index, 0))
		{
			phase = -phase;
		}
	}

	phase *= distribution_angle;
	cosine_phase = cosine(phase);
	sine_phase = sine(phase);

	switch (distribution_function)
	{
	case _weapon_barrel_distribution_point:
		break;
	case _weapon_barrel_distribution_horizontal_fan:
		rotate_vector_about_axis(forward, up, sine_phase, cosine_phase);
		break;
	}
}

static void weapon_barrel_start_ejection_port(long weapon_index, short barrel_index, bool chamber)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
	weapon_barrel_definition const *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6058, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	match_assert(THIS_FILE, 6060, barrel_definition);

	if (barrel_definition->ejection_port_recovery_time > 0.0f
		&& ((barrel_definition->flags.test(_weapon_barrel_ejection_port_during_chamber_animation_bit) && chamber)
			|| (!barrel_definition->flags.test(_weapon_barrel_ejection_port_during_chamber_animation_bit) && !chamber)))
	{
		barrel->ejection_port_position = 1.0f;
	}
}

static void weapon_state_key_frame(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	switch (weapon->weapon.state)
	{
	case _weapon_state_primary_chamber:
		weapon_barrel_start_ejection_port(weapon_index, _weapon_barrel_primary, true);
		break;
	case _weapon_state_secondary_chamber:
		weapon_barrel_start_ejection_port(weapon_index, _weapon_barrel_secondary, true);
		break;
	}
}

static void weapon_state_next(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	switch (weapon->weapon.state)
	{
	case _weapon_state_primary_charged:
	case _weapon_state_secondary_charged:
	case _weapon_state_put_away:
		break;
	default:
		weapon_set_state(weapon_index, _weapon_state_idle, true);
		break;
	}
}

static bool weapon_magazine_state_interruptable(short old_state, short new_state)
{
	bool interruptable = false;

	switch (old_state)
	{
	case _magazine_idle:
	case _magazine_unchambered:
		interruptable = true;
		break;
	case _magazine_reloading_continuous_ending:
		if (new_state == _magazine_reloading_continuous_underway)
		{
			interruptable = true;
		}
		break;
	}

	return interruptable;
}

static void weapon_effect_fire_empty_click(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	if (weapon_definition->weapon.barrels.count > 0)
	{
		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6171, weapon_definition)->weapon.barrels, _weapon_barrel_primary, weapon_barrel_definition);

		if (barrel_definition->firing_effects.count > 0)
		{
			barrel_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6175, barrel_definition)->firing_effects, 0, barrel_firing_effect);
			long fire_empty_effect_index = firing_effect->effects[_weapon_barrel_effect_empty_effect].index;

			if (fire_empty_effect_index != NONE)
			{
				weapon_effect_new(weapon_index, NONE, fire_empty_effect_index, 1.0f, 0.0f);
			}
		}
	}
}

static bool weapon_set_state(long weapon_index, long new_state, bool immediate)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool success = false;

	object_wake(weapon_index);

	if (immediate || weapon_state_interruptable(weapon->weapon.state, new_state))
	{
		if (object_has_animation_manager(weapon_index))
		{
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(weapon_index, weapon, &match_assert_return(THIS_FILE, 6203, weapon)->object.animation_manager);
			string_id animation_identifier = _string_id_invalid;

			switch (new_state)
			{
			case _weapon_state_idle:
				animation_identifier = _string_id_idle;
				break;
			case _weapon_state_primary_recoil:
				animation_identifier = _string_id_fire_1;
				break;
			case _weapon_state_secondary_recoil:
				animation_identifier = _string_id_fire_2;
				break;
			case _weapon_state_primary_chamber:
				animation_identifier = _string_id_chamber_1;
				break;
			case _weapon_state_secondary_chamber:
				animation_identifier = _string_id_chamber_2;
				break;
			case _weapon_state_primary_reload:
				animation_identifier = _string_id_reload_1;
				break;
			case _weapon_state_secondary_reload:
				animation_identifier = _string_id_reload_1;
				break;
			case _weapon_state_primary_charged:
				animation_identifier = _string_id_charged_2;
				break;
			case _weapon_state_secondary_charged:
				animation_identifier = _string_id_charged_2;
				break;
			case _weapon_state_ready:
				animation_identifier = _string_id_ready;
				break;
			case _weapon_state_put_away:
				animation_identifier = _string_id_put_away;
				break;
			default:
				match_unreachable(THIS_FILE, 6219);
				break;
			}

			if (animation_identifier != _string_id_invalid)
			{
				long flags = FLAG(_allow_default_state_bit) | FLAG(_ignore_weapon_bit);

				if (animation_identifier == _string_id_idle)
				{
					flags |= FLAG(_animation_not_required_bit) | FLAG(_stop_current_animation_bit);
				}

				string_id weapon_class = _string_id_default;
				long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

				if (owner_unit_index != NONE && unit_is_dual_wielding(owner_unit_index))
				{
					weapon_class = _string_id_dual;
				}

				if (animation_manager->set_goal(_string_id_current, weapon_class, _string_id_default, animation_identifier, flags, k_animation_playback_default_flags))
				{
					weapon->weapon.state = new_state;
				}
				else if (weapon_class == _string_id_dual)
				{
					if (animation_manager->set_goal(_string_id_current, _string_id_default, _string_id_default, animation_identifier, flags, k_animation_playback_default_flags))
					{
						weapon->weapon.state = new_state;
					}
				}
			}
		}

		{
			long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

			if (owner_unit_index != NONE)
			{
				unit_handle_weapon_state_change(owner_unit_index, weapon_index, new_state);
			}
		}

		success = true;
	}

	if (immediate)
	{
		match_assert(THIS_FILE, 6277, success);
	}

	return success;
}

static bool weapon_state_interruptable(long old_state, long new_state)
{
	bool interruptable = false;

	switch (old_state)
	{
	case _weapon_state_idle:
		interruptable = true;
		break;
	case _weapon_state_primary_recoil:
	case _weapon_state_secondary_recoil:
		interruptable = new_state >= old_state;
		break;
	}

	return interruptable;
}

static void weapon_magazine_set_state(long weapon_index, short magazine_index, short magazine_state)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6291, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);
	bool magazine_empty = magazine->rounds_loaded == 0;
	short reload_timer = NONE;
	short state_timer = NONE;
	e_unit_messages unit_message = _unit_message_none;

	switch (magazine_state)
	{
	case _magazine_idle:
	case _magazine_unchambered:
		break;
	case _magazine_chambering:
		match_assert(THIS_FILE, 6306, magazine_definition);
		state_timer = (short)game_seconds_to_ticks_round(magazine_definition->chamber_time);
		break;
	case _magazine_reloading_single:
	case _magazine_reloading_continuous_starting:
	case _magazine_reloading_continuous_underway:
	case _magazine_reloading_continuous_ending:
		unit_message = weapon_magazine_get_reload_unit_message(weapon_index, magazine_state, magazine_empty);

#ifndef TAG_BUILD
		if (unit_message != _unit_message_none)
		{
			string_id reload_animation = weapon_get_deterministic_first_person_animation_from_message(weapon_index, (short)unit_message);

			state_timer = weapon_get_deterministic_first_person_animation_duration_ticks(weapon_index, reload_animation, _first_person_animation_time_end);

			if (magazine_state == _magazine_reloading_continuous_starting)
			{
				reload_timer = NONE;
			}
			else
			{
				reload_timer = weapon_get_deterministic_first_person_animation_duration_ticks(weapon_index, reload_animation, _first_person_animation_time_key_or_end);
			}
		}
		break;
#else
		/* the tools have no first person animations and no break here */
#endif
	default:
		match_unreachable(THIS_FILE, 6342);
		break;
	}

	magazine->state = magazine_state;
	magazine->state_timer = state_timer;
	magazine->reload_timer = reload_timer;
	magazine->reload_duration = reload_timer;

	if (unit_message != _unit_message_none)
	{
		weapon_send_message_to_unit(weapon_index, unit_message);
	}
}

static e_unit_messages weapon_magazine_get_reload_unit_message(long weapon_index, short magazine_state, bool magazine_empty)
{
	e_unit_messages unit_message = _unit_message_none;

	switch (magazine_state)
	{
	case _magazine_reloading_single:
		unit_message = magazine_empty ? _unit_message_weapon_reload_while_empty : _unit_message_weapon_reload_while_full;
		break;
	case _magazine_reloading_continuous_starting:
		unit_message = _unit_message_weapon_reload_continuous_enter;
		break;
	case _magazine_reloading_continuous_underway:
		unit_message = magazine_empty ? _unit_message_weapon_reload_continuous_while_empty : _unit_message_weapon_reload_continuous_while_full;
		break;
	case _magazine_reloading_continuous_ending:
		break;
	default:
		match_unreachable(THIS_FILE, 6389);
		break;
	}

	return unit_message;
}

bool weapon_setup_first_person_emulation(long weapon_index, string_id state_name)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	long player_character_type = NONE;
	bool result = false;

	weapon_reset_first_person_emulation(weapon_index);

	if (weapon->item.inventory_unit_index != NONE)
	{
		unit_datum *unit = unit_get(weapon->item.inventory_unit_index);

		if (unit->unit.player_index != NONE)
		{
			player_datum *player = player_get(unit->unit.player_index);

			player_character_type = player->configuration.appearance.player_character_type;
		}
	}

	if (player_character_type != NONE)
	{
		weapon_first_person_interface_definition const *first_person_weapon_interface = weapon_definition_get_first_person_interface(weapon_definition, player_character_type);

		if (first_person_weapon_interface && first_person_weapon_interface->animations.index != NONE)
		{
			c_animation_manager animation_manager;

			if (animation_manager.reset_graph(first_person_weapon_interface->animations.index, NONE, true))
			{
				c_animation_id animation_id = animation_manager.find_impulse_or_state_animation_id(_string_id_current, _string_id_current, state_name);

				if (animation_id.valid())
				{
					weapon->weapon.first_person_emulation.graph_index = first_person_weapon_interface->animations.index;
					weapon->weapon.first_person_emulation.animation_id = animation_id;
					weapon->weapon.first_person_emulation.animation_time = 0.0f;
					object_wake(weapon_index);
					result = true;
				}
			}
		}
	}

	return result;
}

static void weapon_reset_first_person_emulation(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	weapon->weapon.first_person_emulation.animation_id.clear();
	weapon->weapon.first_person_emulation.animation_time = 0.0f;
	weapon->weapon.first_person_emulation.graph_index = NONE;
}

void emulated_first_person_animation_callback(long user_param, real frame, s_animation_key_event const *key_event)
{
	match_assert(THIS_FILE, 6469, key_event);
	match_assert(THIS_FILE, 6470, user_param!= NONE);

	long weapon_index = user_param;

	if (key_event->type == _animation_event_sound_trigger && key_event->sound_or_effect_index != NONE)
	{
		object_marker marker;

		if (key_event->marker_name == _string_id_invalid ||
			key_event->marker_name == _string_id_unused ||
			object_get_markers_by_string_id(weapon_index, key_event->marker_name, &marker, 1) < 1)
		{
			marker.node_index = 0;
			marker.node_matrix.position = *global_origin3d;
			marker.node_matrix.forward = *global_forward3d;
		}

		object_impulse_sound_new(weapon_index, key_event->sound_or_effect_index, marker.node_index, &marker.node_matrix.position, &marker.node_matrix.forward, 1.0f);
	}
}

static bool weapon_update_first_person_emulation(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool playing = false;

	if (weapon->weapon.first_person_emulation.graph_index != NONE && weapon->weapon.first_person_emulation.animation_id.valid())
	{
		c_animation_manager animation_manager;

		if (animation_manager.reset_graph(weapon->weapon.first_person_emulation.graph_index, NONE, true))
		{
			c_animation_channel animation_channel;

			if (animation_manager.setup_animation_channel_by_index(&animation_channel, weapon->weapon.first_person_emulation.animation_id, FLAG(_animation_playback_autoplay_bit) | FLAG(_animation_playback_ignore_effect_events_bit) | FLAG(_animation_playback_custom_animation_bit)))
			{
				animation_channel.set_animation_time(weapon->weapon.first_person_emulation.animation_time);
				animation_manager.update_animation_channel(&animation_channel, emulated_first_person_animation_callback, weapon_index);
				weapon->weapon.first_person_emulation.animation_time = animation_channel.get_animation_time();

				unsigned long playback_flags = animation_channel.state_flags();

				playing = !TEST_BIT(playback_flags, _animation_state_change_requested_bit);
			}
		}

		if (!playing)
		{
			weapon_reset_first_person_emulation(weapon_index);
		}
	}

	return playing;
}

void weapon_send_message_to_unit(long weapon_index, e_unit_messages unit_message)
{
#ifndef TAG_BUILD
	long user_index = first_person_weapon_get_user_index(weapon_index);
	long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;
	long weapon_slot = 0;

	if (unit_index != NONE)
	{
		weapon_slot = unit_get_current_primary_weapon(unit_index) != weapon_index;
	}

	unit_handle_message_from_weapon(user_index, weapon_index, unit_message, weapon_slot);
#endif
}

static bool weapon_has_infinite_ammo(long weapon_index)
{
	bool has_infinite_ammo = false;

	if (game_is_multiplayer())
	{
		long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

		if (owner_unit_index != NONE)
		{
			unit_datum *unit = unit_get(owner_unit_index);

			if (unit->unit.player_index != NONE && game_engine_player_has_infinite_ammo(unit->unit.player_index))
			{
				has_infinite_ammo = true;
			}
		}
	}

	return has_infinite_ammo;
}

static bool weapon_owner_autoaimed_on_lockable_target(long owner_unit_index, long *lockable_object_index, char *lockable_model_target_index)
{
	unit_datum *unit = unit_get(owner_unit_index);
	s_aim_assist_targeting_result const *targeting_result = &unit->unit.aim_assist_data;
	bool autoaimed_on_lockable_target = false;

	*lockable_object_index = NONE;
	*lockable_model_target_index = NONE;

	if (targeting_result->object_index != NONE && targeting_result->primary_autoaim_level >= 1.0f)
	{
		object_datum *object = (object_datum *)object_try_and_get_unsafe_and_verify_type(targeting_result->object_index, _object_mask_all);

		if (object && targeting_result->model_target_index != NONE)
		{
			object_definition *object_definition = object_definition_get(object->definition_index);
			match_assert(THIS_FILE, 6657, object_definition);
			long model_definition_index = object_definition->object.model.index;

			if (model_definition_index != NONE)
			{
				s_model_definition *model_definition = model_definition_get(model_definition_index);

				if (targeting_result->model_target_index >= 0 && targeting_result->model_target_index < model_definition->targets.count)
				{
					s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, targeting_result->model_target_index, s_model_target);

					if (TEST_BIT(target->lock_on_data.flags, _model_target_lock_on_human_bit))
					{
						autoaimed_on_lockable_target = true;
						*lockable_object_index = targeting_result->object_index;
						*lockable_model_target_index = (char)targeting_result->model_target_index;
					}
				}
			}
		}
	}

	return autoaimed_on_lockable_target;
}

static bool weapon_tracked_on_something_trackable(long weapon_index, long *lockable_object_index, char *lockable_model_target_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	real k_lock_gimme_time = 1.0f;
	bool result = false;

	match_assert(THIS_FILE, 6693, lockable_object_index);
	match_assert(THIS_FILE, 6694, lockable_model_target_index);

	if (game_time_get() - weapon->weapon.tracked_object_last_target_acquisition_time < game_seconds_to_ticks_round(k_lock_gimme_time) &&
		weapon->weapon.tracked_object_index != NONE)
	{
		object_datum *object = (object_datum *)object_try_and_get_unsafe_and_verify_type(weapon->weapon.tracked_object_index, _object_mask_all);

		if (object)
		{
			*lockable_object_index = weapon->weapon.tracked_object_index;
			*lockable_model_target_index = weapon->weapon.tracked_model_target_index;
			result = true;
		}
	}

	return result;
}

bool weapons_aim_assist_targeting_is_valid_for_plasma_pistol_lock(s_aim_assist_targeting_result const *aim_assist_targeting)
{
	bool valid_for_plasma_pistol_lock = false;

	if (aim_assist_targeting->object_index != NONE)
	{
		object_datum *targeted_object = object_try_and_get(aim_assist_targeting->object_index);

		if (targeted_object)
		{
			bool has_shield = targeted_object->object.shield_vitality > 0.0f && targeted_object->object.maximum_shield_vitality > 0.0f;

			match_assert(THIS_FILE, 6724, targeted_object);

			object_definition *object_def = object_definition_get(targeted_object->definition_index);
			match_assert(THIS_FILE, 6726, object_def);

			if (FLAG(targeted_object->object.object_identifier.get_type()) & _object_mask_biped)
			{
				biped_definition *biped_def = (biped_definition *)object_def;
				match_assert(THIS_FILE, 6732, biped_def);

				if ((TEST_BIT(biped_def->biped.lock_on_flags, _biped_lock_on_plasma_bit) && has_shield) ||
					TEST_BIT(biped_def->biped.lock_on_flags, _biped_lock_on_plasma_always_bit))
				{
					valid_for_plasma_pistol_lock = true;
				}
			}

			if (object_def->object.model.index != NONE && aim_assist_targeting->model_target_index != NONE)
			{
				s_model_definition *model_def = model_definition_get(object_def->object.model.index);

				if (aim_assist_targeting->model_target_index < model_def->targets.count)
				{
					s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_def->targets, aim_assist_targeting->model_target_index, s_model_target);

					if ((TEST_BIT(target->lock_on_data.flags, _model_target_lock_on_plasma_bit) && has_shield) ||
						TEST_BIT(target->lock_on_data.flags, _model_target_lock_on_plasma_always_bit))
					{
						valid_for_plasma_pistol_lock = true;
					}
				}
			}
		}
	}

	return valid_for_plasma_pistol_lock;
}

static bool weapon_is_charged_plasma_pistol(long weapon_index, bool ignore_state)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	bool charged_plasma_pistol = false;
	match_assert(THIS_FILE, 6771, weapon_definition);

	if (weapon_definition->weapon.triggers.count > 0)
	{
		weapon_trigger_definition *trigger_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6775, weapon_definition)->weapon.triggers, _weapon_trigger_primary, weapon_trigger_definition);
		weapon_trigger *trigger = weapon_trigger_get(weapon, _weapon_trigger_primary);

		if (ignore_state || trigger->state == _trigger_state_charged)
		{
			if (trigger_def->behavior == _weapon_trigger_behavior_latch_autofire &&
				trigger_def->autofire.secondary_action == _weapon_trigger_autofire_action_charge)
			{
				charged_plasma_pistol = true;
			}
		}
	}

	return charged_plasma_pistol;
}
