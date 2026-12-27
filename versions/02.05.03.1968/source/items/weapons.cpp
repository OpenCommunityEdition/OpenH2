/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/ai.h"
#include "animations/animation_navigator.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "game/aim_assist.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "items/equipment.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapon_scenario_definitions.h"
#include "items/weapons.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\items\\weapons.cpp"
#define SECONDS_PER_TICK (1.0f / TICKS_PER_SECOND)

/* ---------- prototypes */

static weapon_trigger *weapon_trigger_get(weapon_datum *weapon, short trigger_index);
static weapon_magazine *weapon_magazine_get(weapon_datum *weapon, short magazine_index);
static bool weapon_busy(long weapon_index);
static bool weapon_magazine_state_change_ok(long weapon_index);
static long weapon_get_effect_object_index(long weapon_index);
static long weapon_get_owner_object_index(long weapon_index);
static real weapon_trigger_get_charged_fraction(long weapon_index, short trigger_index);
static bool weapon_trigger_can_fire_again(long weapon_index, short trigger_index);
static void weapon_trigger_begin_firing(long weapon_index, short trigger_index, bool force_firing);
static void weapon_magazine_start_reload(long weapon_index, short magazine_index, bool first_round);
static void weapon_magazine_finish_reload(long weapon_index, short magazine_index);
static void weapon_magazine_start_chamber(long weapon_index, short magazine_index);
static void weapon_magazine_finish_chamber(long weapon_index, short magazine_index);
static void weapon_magazine_idle(long weapon_index, short magazine_index);
static void weapon_trigger_fully_charged(long weapon_index, short trigger_index);
static void weapon_trigger_overload(long weapon_index, long trigger_index);
static void weapon_trigger_release_charge(long weapon_index, short trigger_index);
static void weapon_trigger_overcharged(long weapon_index, short trigger_index);
static void weapon_trigger_idle(long weapon_index, short trigger_index);
static void weapon_trigger_locked(long weapon_index, short trigger_index);
static void weapon_trigger_finish_tracking(long weapon_index, short trigger_index);
static void weapon_trigger_fire(long weapon_index, short trigger_index);
static long weapon_effect_new(long weapon_index, long effect_index, real effect_scale, real effect_error);
static long weapon_effect_looping_new(long weapon_index, long effect_index);
static void weapon_trigger_recover(long weapon_index, short trigger_index);
static void weapon_detonate(long weapon_index);
static void weapon_trigger_change_state(long weapon_index, short trigger_index, short new_state, short new_state_timer);
static void weapon_reset(long weapon_index);
static void trigger_create_projectiles(long weapon_index, short trigger_index);
static long weapon_get_projectile_owner_object_index(long weapon_index);
static void projectile_distribute(real_vector3d *forward, real_vector3d *up, short distribution_function, real distribution_angle, short index, short count);
static void weapon_trigger_start_ejection_port(long weapon_index, short trigger_index, bool chamber);
static void weapon_state_key_frame(long weapon_index);
static void weapon_state_next(long weapon_index);
static bool weapon_magazine_state_interruptable(short old_state, short new_state);
static bool weapon_state_interruptable(long old_state, long new_state);
static bool weapon_set_state(long weapon_index, long new_state, bool immediate);

/* ---------- code */

void weapons_initialize(void)
{
}

void weapons_initialize_for_new_map(void)
{
}

void weapons_dispose_from_old_map(void)
{
}

void weapons_dispose(void)
{
}

long weapon_place(long weapon_index, s_scenario_weapon *scenario_weapon)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	if (weapon_definition->weapon.magazines.count > 0)
	{
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.magazines,
			0,
			weapon_magazine_definition);

		weapon->weapon.magazines[_weapon_magazine_primary].rounds_total = MIN(scenario_weapon->weapon.rounds_total, magazine_definition->rounds_total_maximum);
		weapon->weapon.magazines[_weapon_magazine_primary].rounds_loaded = MIN(scenario_weapon->weapon.rounds_loaded, magazine_definition->rounds_loaded_maximum);
	}

	SET_FLAG(weapon->object.flags, _object_at_rest_bit, TEST_BIT(scenario_weapon->weapon.flags, _weapon_created_at_rest_bit));
	SET_FLAG(weapon->object.flags, _object_cannot_be_garbage_bit, true);
	SET_FLAG(weapon->item.flags, _item_does_not_accelerate_bit, !TEST_BIT(scenario_weapon->weapon.flags, _weapon_does_accelerate_bit));

	if (!TEST_BIT(scenario_weapon->weapon.flags, _weapon_created_at_rest_bit))
	{
		weapon->object.position.z += 0.05f;
	}

	return weapon_index;
}

bool weapon_new(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	weapon->weapon.overheated_effect_index = NONE;
	weapon->weapon.state = _weapon_state_idle;
	weapon_set_state(weapon_index, _weapon_state_idle, true);

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, magazine_index, weapon_magazine_definition);

		magazine->rounds_loaded = MIN(magazine_definition->rounds_total_initial, magazine_definition->rounds_loaded_maximum);
		magazine->rounds_total = magazine_definition->rounds_total_initial - magazine->rounds_loaded;
	}

	for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

		trigger->charging_effect_index = NONE;
		trigger->idle_ticks = CHAR_MAX;
	}

	return true;
}

void weapon_delete(long weapon_index)
{
	if (game_is_multiplayer())
	{
		match_assert(THIS_FILE, 218, !weapon_is_flag(weapon_index));
	}
}

void weapon_owner_submit_reload_action(long weapon_index, short magazine_index)
{
	long owner_object_index = weapon_get_owner_object_index(weapon_index);

	if (owner_object_index != NONE && unit_try_and_get(owner_object_index))
	{
		if (magazine_index == _weapon_magazine_primary)
		{
			unit_action_submit(owner_object_index, _unit_action_weapon_primary_reload);
		}
		else if (magazine_index == _weapon_magazine_secondary)
		{
			unit_action_submit(owner_object_index, _unit_action_weapon_secondary_reload);
		}
	}
}

bool weapon_update(long weapon_index)
{
	static profile_section profile_section_weapon_update = { "weapon_update", NONE, true };

	bool trigger_down[MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON];
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	profile_enter(profile_section_weapon_update);

	if (weapon->weapon.tracked_object_index != NONE && !object_try_and_get(weapon->weapon.tracked_object_index))
	{
		weapon->weapon.tracked_object_index = NONE;
	}

	if (weapon->object.animation.valid())
	{
		animation const *animation = weapon->object.animation.get_animation();
		long result = animation_update(&weapon->object.animation, &weapon->object.animation.m_impulse, NULL);

		if (result == _animation_key_frame)
		{
			weapon_state_key_frame(weapon_index);
		}
		else if (result == _animation_will_restart_on_next_frame || (animation && animation->frame_count == 1))
		{
			weapon_state_next(weapon_index);
		}
	}

	if (TEST_FLAG(weapon_definition->weapon.flags, _weapon_detonates_when_dropped_bit) &&
		TEST_FLAG(weapon->object.flags, _object_connected_to_map_bit) &&
		weapon->object.parent_object_index == NONE)
	{
		item_detonate(weapon_index);
	}

	if (weapon->weapon.integrated_light_power > 0.0f)
	{
		bool light_decays = true;

		if (weapon->object.parent_object_index != NONE)
		{
			unit_datum *unit = unit_try_and_get(weapon->object.parent_object_index);

			if (unit && unit->definition_index != NONE)
			{
				unit_definition *unit_definition = unit_definition_get(unit->definition_index);

				if (TEST_FLAG(unit_definition->unit.flags, _unit_integrated_light_controls_weapon_directly_bit))
				{
					light_decays = false;
				}
			}
		}

		if (light_decays)
		{
			weapon->weapon.integrated_light_power -= 1.0f / 24.0f;

			if (weapon->weapon.integrated_light_power < 0.0f)
			{
				weapon->weapon.integrated_light_power = 0.0f;
			}
		}
	}

	if (weapon->weapon.heat > 0.0f)
	{
		if (weapon->weapon.heat >= weapon_definition->weapon.heat_overheated_threshold && !TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
		{
			SET_FLAG(weapon->weapon.flags, _weapon_overheated_bit, true);

			if (weapon_definition->weapon.weapon_type == _weapon_type_plasma_pistol && TEST_FLAG(weapon->weapon.flags, _weapon_overheat_recoil_bit))
			{
				SET_FLAG(weapon->weapon.flags, _weapon_overheat_recoil_bit, false);
				first_person_weapon_message_from_weapon(weapon_index, _first_person_weapon_message_overheating_super_recoil);
			}
			else
			{
				first_person_weapon_message_from_weapon(weapon_index, _first_person_weapon_message_overheating);
			}

			weapon->weapon.overheated_effect_index = weapon_effect_looping_new(weapon_index, weapon_definition->weapon.overheated_effect.index);
		}

		if (weapon->weapon.overcharged == 0.0f)
		{
			real heat_loss;

			if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit) && weapon_definition->weapon.overheated_heat_loss_per_second > 0.0f)
			{
				heat_loss = weapon_definition->weapon.overheated_heat_loss_per_second;
			}
			else
			{
				heat_loss = weapon_definition->weapon.heat_loss_per_second;
			}

			heat_loss *= SECONDS_PER_TICK;

			if (weapon_definition->weapon.age_heat_recovery_penalty > 0.0f)
			{
				heat_loss *= 1.0f - weapon->weapon.age * weapon_definition->weapon.age_heat_recovery_penalty;
			}

			weapon->weapon.heat -= heat_loss;

			if (weapon->weapon.heat < 0.0f)
			{
				weapon->weapon.heat = 0.0f;
			}

			if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit) && !TEST_FLAG(weapon->weapon.flags, _weapon_overheated_exit_bit))
			{
				short overheat_exit_length = 1;
				real heat_loss_per_tick = heat_loss;

				if ((weapon->weapon.heat - weapon_definition->weapon.heat_recovery_threshold) / heat_loss_per_tick <= overheat_exit_length)
				{
					SET_FLAG(weapon->weapon.flags, _weapon_overheated_exit_bit, true);
				}
			}
		}

		if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit) && weapon->weapon.heat < weapon_definition->weapon.heat_recovery_threshold)
		{
			SET_FLAG(weapon->weapon.flags, _weapon_overheated_bit, false);
			SET_FLAG(weapon->weapon.flags, _weapon_overheated_exit_bit, false);

			if (weapon->weapon.overheated_effect_index != NONE)
			{
				effect_stop(weapon->weapon.overheated_effect_index, true);
			}
		}
	}

	weapon->weapon.overcharged = 0.0f;

	if (weapon->weapon.state_timer > 0)
	{
		weapon->weapon.state_timer -= 1;
	}

	if (TEST_FLAG(weapon->weapon.control_flags, _weapon_control_user_busy_bit) || weapon->weapon.state_timer > 0)
	{
		trigger_down[_weapon_trigger_primary] = false;
		trigger_down[_weapon_trigger_secondary] = false;
	}
	else
	{
		trigger_down[_weapon_trigger_primary] = TEST_FLAG(weapon->weapon.control_flags, _weapon_control_primary_trigger_bit);
		trigger_down[_weapon_trigger_secondary] = TEST_FLAG(weapon_definition->weapon.flags, _weapon_secondary_trigger_overrides_grenades_bit) && TEST_FLAG(weapon->weapon.control_flags, _weapon_control_secondary_trigger_bit);
	}

	switch (weapon_definition->weapon.secondary_trigger_mode)
	{
	case _weapon_secondary_trigger_slaved_to_primary:
		if (trigger_down[_weapon_trigger_secondary] && weapon_definition->weapon.triggers.count > 0 && weapon->weapon.triggers[_weapon_trigger_primary].rate_of_fire != 1.0f)
		{
			trigger_down[_weapon_trigger_secondary] = false;
		}

		break;

	case _weapon_secondary_trigger_inhibits_primary:
		if (trigger_down[_weapon_trigger_secondary])
		{
			trigger_down[_weapon_trigger_primary] = false;
		}

		break;
	}

	if (TEST_FLAG(weapon->weapon.control_flags, _weapon_control_reload_bit) && weapon_definition->weapon.magazines.count > 0)
	{
		weapon_magazine_start_reload(weapon_index, _weapon_magazine_primary, true);
		SET_FLAG(weapon->weapon.control_flags, _weapon_control_reload_bit, false);
	}

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.magazines,
			magazine_index,
			weapon_magazine_definition);

		if (magazine_definition->rounds_recharged_per_second > 0 && magazine->rounds_loaded < magazine_definition->rounds_loaded_maximum)
		{
			short rounds_recharged = magazine_definition->rounds_recharged_per_second / TICKS_PER_SECOND;
			short fractional_rounds_recharged = magazine_definition->rounds_recharged_per_second % TICKS_PER_SECOND;

			magazine->rounds_loaded += rounds_recharged;

			magazine->rounds_fractional_recharged += fractional_rounds_recharged;

			if (magazine->rounds_fractional_recharged >= TICKS_PER_SECOND)
			{
				magazine->rounds_loaded += 1;
				magazine->rounds_fractional_recharged -= TICKS_PER_SECOND;
			}

			if (magazine->rounds_loaded > magazine_definition->rounds_loaded_maximum)
			{
				magazine->rounds_loaded = magazine_definition->rounds_loaded_maximum;
			}
		}

		if (magazine->state_timer)
		{
			magazine->state_timer -= 1;
		}

		switch (magazine->state)
		{
		case _magazine_reloading:
			if (magazine->state_timer - 1 > 0)
			{
			}
			else
			{
				weapon_magazine_finish_reload(weapon_index, magazine_index);
			}

			break;

		case _magazine_unchambered:
			weapon_magazine_start_chamber(weapon_index, magazine_index);
			break;

		case _magazine_chambering:
			if (magazine->state_timer)
			{
			}
			else
			{
				weapon_magazine_finish_chamber(weapon_index, magazine_index);
			}

			break;
		}
	}

	for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
		weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.triggers,
			trigger_index,
			weapon_trigger_definition);

		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_analog_rate_of_fire_bit) && TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit))
		{
			trigger_down[trigger_index] = weapon->weapon.primary_trigger > 0.05f;
		}

		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_sticks_when_dropped_bit) && weapon->object.parent_object_index == NONE)
		{
			trigger_down[trigger_index] = true;
		}

		if (trigger->state_timer)
		{
			trigger->state_timer -= 1;
		}

		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_toggles_bit))
		{
			if (!TEST_FLAG(trigger->flags, _weapon_trigger_was_down_bit) && trigger_down[trigger_index])
			{
				trigger->flags ^= FLAG(_weapon_trigger_toggled_bit);
			}

			SET_FLAG(trigger->flags, _weapon_trigger_was_down_bit, trigger_down[trigger_index]);
			trigger_down[trigger_index] = TEST_FLAG(trigger->flags, _weapon_trigger_toggled_bit);
		}

		if (!trigger_down[trigger_index])
		{
			SET_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit, true);
		}

		if (trigger->ejection_port_position > 0.0f)
		{
			trigger->ejection_port_position -= trigger_definition->runtime_ejection_port_recovery_time;

			if (trigger->ejection_port_position <= 0.0f)
			{
				trigger->ejection_port_position = 0.0f;
			}
		}

		if (trigger->illumination > 0.0f)
		{
			trigger->illumination -= trigger_definition->runtime_illumination_recovery_time;

			if (trigger->illumination <= 0.0f)
			{
				trigger->illumination = 0.0f;
			}
		}

		switch (trigger->state)
		{
		case _trigger_idle:
			if (!TEST_FLAG(weapon->weapon.control_flags, _weapon_control_user_busy_bit) &&
				weapon->object.parent_object_index != NONE &&
				trigger_definition->magazine_index != NONE)
			{
				weapon_magazine *magazine = weapon_magazine_get(weapon, trigger_definition->magazine_index);

				if ((magazine->rounds_loaded < trigger_definition->rounds_per_shot && !TEST_FLAG(trigger_definition->flags, _weapon_trigger_can_fire_with_partial_ammunition_bit)) ||
					magazine->rounds_loaded < trigger_definition->minimum_rounds_loaded_per_shot ||
					magazine->rounds_loaded == 0)
				{
					weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, trigger_definition->magazine_index, weapon_magazine_definition);

					if (magazine->rounds_loaded < magazine_definition->rounds_loaded_maximum && magazine->state != _magazine_reloading)
					{
						weapon_owner_submit_reload_action(weapon_index, trigger_index);
					}
				}
			}

			if (trigger_down[trigger_index] && weapon_trigger_can_fire_again(weapon_index, trigger_index))
			{
				weapon_trigger_begin_firing(weapon_index, trigger_index, false);
			}
			else
			{
				if (trigger->idle_ticks < CHAR_MAX)
				{
					trigger->idle_ticks += 1;
				}

				weapon_set_state(weapon_index, _weapon_state_idle, true);
			}
			break;

		case _trigger_spewing:
			if (trigger->state_timer)
			{
				weapon_trigger_begin_firing(weapon_index, trigger_index, true);
			}
			else
			{
				weapon_trigger_recover(weapon_index, trigger_index);
			}

			break;

		case _trigger_overloading:
			if (!trigger_down[trigger_index])
			{
				weapon_trigger_begin_firing(weapon_index, trigger_index, true);
			}
			else if (!trigger->state_timer && weapon->weapon.alternate_shots_loaded < weapon_definition->weapon.maximum_alternate_shots_loaded)
			{
				weapon_trigger_overload(weapon_index, trigger_index);
			}

			break;

		case _trigger_charging:
			if (trigger->state_timer)
			{
				if (!trigger_down[trigger_index])
				{
					if (trigger_index == _weapon_trigger_primary &&
						weapon_definition->weapon.triggers.count > 1 &&
						!TEST_FLAG(trigger->flags, _weapon_trigger_fired_before_charging_bit))
					{
						weapon_trigger_begin_firing(weapon_index, trigger_index, true);
					}
					else
					{
						weapon_trigger_idle(weapon_index, trigger_index);
					}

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

		case _trigger_charged:
			if (trigger_down[trigger_index])
			{
				if (trigger_definition->charged_time > 0.0f)
				{
					weapon->weapon.overcharged = 1.0f - (trigger->state_timer * SECONDS_PER_TICK) / trigger_definition->charged_time;
				}
				else
				{
					weapon->weapon.overcharged = 0.0f;
				}

				if (trigger->state_timer)
				{
					weapon_magazine *magazine = weapon_magazine_get(weapon, trigger_definition->magazine_index);

					if (magazine->rounds_loaded >= trigger_definition->rounds_per_shot || TEST_FLAG(trigger_definition->flags, _weapon_trigger_can_fire_with_partial_ammunition_bit))
					{
					}
					else
					{
						weapon_trigger_release_charge(weapon_index, trigger_index);
					}
				}
				else
				{
					weapon_trigger_overcharged(weapon_index, trigger_index);
				}
			}
			else
			{
				weapon_trigger_release_charge(weapon_index, trigger_index);
			}

			break;

		case _trigger_recovering:
			if (trigger->state_timer)
			{
			}
			else if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_latched_bit) &&
				TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) &&
				!TEST_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit))
			{
				weapon_trigger_locked(weapon_index, trigger_index);
			}
			else
			{
				weapon_trigger_idle(weapon_index, trigger_index);
			}
			break;

		case _trigger_tracking:
			if (trigger_down[trigger_index] && weapon->weapon.tracked_object_index != NONE)
			{
			}
			else
			{
				weapon_trigger_finish_tracking(weapon_index, trigger_index);
			}

			break;

		case _trigger_locked:
			if (trigger_down[trigger_index])
			{
			}
			else
			{
				weapon_trigger_idle(weapon_index, trigger_index);
			}

			break;

		case _trigger_uninitialized:
			if (!trigger->state_timer)
			{
				weapon_trigger_idle(weapon_index, trigger_index);
			}

			break;

		default:
			match_halt(THIS_FILE, 843);
		}

		if (trigger_down[trigger_index])
		{
			trigger->rate_of_fire += trigger_definition->runtime_rate_of_fire_acceleration_time;

			if (trigger->rate_of_fire > 1.0f)
			{
				trigger->rate_of_fire = 1.0f;
			}

			if (trigger_definition->blurred_rate_of_fire != 0.0f &&
				!TEST_FLAG(trigger->flags, _weapon_trigger_blurred_bit) &&
				trigger->rate_of_fire > trigger_definition->blurred_rate_of_fire)
			{
				object_set_model_state(weapon_get_effect_object_index(weapon_index), NONE, 5);
				SET_FLAG(trigger->flags, _weapon_trigger_blurred_bit, true);
			}
		}
		else
		{
			trigger->rate_of_fire -= trigger_definition->runtime_rate_of_fire_deceleration_time;

			if (trigger->rate_of_fire < 0.0f)
			{
				trigger->rate_of_fire = 0.0f;
			}

			if (TEST_FLAG(trigger->flags, _weapon_trigger_blurred_bit) && trigger->rate_of_fire < trigger_definition->blurred_rate_of_fire)
			{
				object_set_model_state(weapon_get_effect_object_index(weapon_index), NONE, 0);
				SET_FLAG(trigger->flags, _weapon_trigger_blurred_bit, false);
			}
		}

		if (trigger->state == _trigger_spewing || trigger->state == _trigger_recovering || trigger_down[trigger_index])
		{
			trigger->angle_change_scale += trigger_definition->angle_change_acceleration_rate;
			trigger->angle_change_scale = MIN(trigger->error, 1.0);
			trigger->error += trigger_definition->runtime_error_acceleration_time;
			trigger->error = MIN(trigger->error, 1.0f);
		}
		else
		{
			trigger->angle_change_scale -= trigger_definition->angle_change_deceleration_rate;
			trigger->angle_change_scale = MAX(trigger->error, 0.0);
			trigger->error -= trigger_definition->runtime_error_deceleration_time;
			trigger->error = MAX(trigger->error, 0.0f);
		}
	}

	profile_exit(profile_section_weapon_update);

	return true;
}

void weapon_export_function_values(long weapon_index)
{
	short function_index;
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	object_datum *export_object = (object_datum *)weapon;

	while (TEST_FLAG(export_object->object.flags, _object_hidden_bit) && export_object->object.parent_object_index != NONE)
	{
		export_object = object_get(export_object->object.parent_object_index);
	}

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		short function_mode = weapon_definition->weapon.function_modes[function_index];

		if (function_mode != _weapon_function_none)
		{
			real magnitude = 0.0f;

			switch (function_mode)
			{
			case _weapon_function_ready:
				magnitude = 1.0f;
				break;

			case _weapon_function_heat:
				magnitude = weapon->weapon.heat;
				break;

			case _weapon_function_overheated:
				if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit) && weapon_definition->weapon.heat_recovery_threshold != 1.0f)
				{
					magnitude = (weapon->weapon.heat - weapon_definition->weapon.heat_recovery_threshold) / (1.0f - weapon_definition->weapon.heat_recovery_threshold);
				}

				break;

			case _weapon_function_illumination:
			{
				for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
				{
					weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
						&weapon_definition->weapon.triggers,
						trigger_index,
						weapon_trigger_definition);
					weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

					if (trigger_definition->charging_time > 0.0f)
					{
						real charging_illumination = weapon_trigger_get_charged_fraction(weapon_index, trigger_index) * trigger_definition->charged_illumination;

						magnitude = MAX(magnitude, charging_illumination);
					}

					if (trigger->state == _trigger_charged)
					{
						real charged_illumination = (1.0f - trigger_definition->charged_illumination) * weapon->weapon.overcharged + trigger_definition->charged_illumination;

						magnitude = MAX(magnitude, charged_illumination);
					}

					magnitude = MAX(magnitude, trigger->illumination);
					trigger->illumination = magnitude;
				}

				{
					real heat_illumination = weapon->weapon.heat * weapon_definition->weapon.heat_illumination;

					magnitude = MAX(magnitude, heat_illumination);
				}
				break;
			}

			case _weapon_function_primary_ammunition:
			case _weapon_function_secondary_ammunition:
			{
				short magazine_index = function_mode - _weapon_function_primary_ammunition;

				if (magazine_index < weapon_definition->weapon.magazines.count)
				{
					weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
						&weapon_definition->weapon.magazines,
						magazine_index,
						weapon_magazine_definition);

					if (magazine_definition->rounds_loaded_maximum)
					{
						magnitude = (real)weapon->weapon.magazines[magazine_index].rounds_loaded / magazine_definition->rounds_loaded_maximum;
					}
				}

				break;
			}

			case _weapon_function_primary_ejection_port:
			case _weapon_function_secondary_ejection_port:
			{
				short trigger_index = function_mode - _weapon_function_primary_ejection_port;

				if (trigger_index < weapon_definition->weapon.triggers.count)
				{
					magnitude = weapon->weapon.triggers[trigger_index].ejection_port_position;
				}

				break;
			}

			case _weapon_function_primary_rate_of_fire:
			case _weapon_function_secondary_rate_of_fire:
			{
				short trigger_index = function_mode - _weapon_function_primary_rate_of_fire;

				if (trigger_index < weapon_definition->weapon.triggers.count)
				{
					magnitude = weapon->weapon.triggers[trigger_index].rate_of_fire;
				}

				break;
			}

			case _weapon_function_primary_firing:
			case _weapon_function_secondary_firing:
			{
				short trigger_index = function_mode - _weapon_function_primary_firing;

				if (trigger_index < weapon_definition->weapon.triggers.count)
				{
					magnitude = weapon->weapon.triggers[trigger_index].rate_of_fire;

					if (game_time_get() - weapon->weapon.game_time_last_fired > 1)
					{
						magnitude = 0.0f;
					}
				}

				break;
			}

			case _weapon_function_primary_charged:
			case _weapon_function_secondary_charged:
			{
				short trigger_index = function_mode - _weapon_function_primary_charged;

				if (trigger_index < weapon_definition->weapon.triggers.count)
				{
					magnitude = weapon_trigger_get_charged_fraction(weapon_index, trigger_index);
				}

				break;
			}

			case _weapon_function_integrated_light:
				magnitude = weapon->weapon.integrated_light_power;
				break;

			case _weapon_function_age:
				magnitude = weapon->weapon.age;
				break;

			case _weapon_function_primary_can_fire:
			case _weapon_function_secondary_can_fire:
			{
				short trigger_index = function_mode - _weapon_function_primary_can_fire;

				if (trigger_index < weapon_definition->weapon.triggers.count)
				{
					weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.triggers, trigger_index, weapon_trigger_definition);
					weapon_magazine *magazine = weapon_magazine_get(weapon, trigger_definition->magazine_index);

					magnitude = !TEST_FLAG(weapon->weapon.triggers[trigger_index].flags, _weapon_trigger_released_since_last_shot_bit) && magazine->state == _magazine_idle;
				}
				break;
			}
			}

			export_object->object.incoming_function_values[function_index] = magnitude;
		}
	}
}

void weapon_preprocess_node_orientations(long weapon_index, real_orientation *node_orientations)
{
}

string_id weapon_get_label(long weapon_index)
{
	string_id label = _string_id_invalid;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		label = weapon_definition->weapon.label.m_id;
	}

	return label;
}

bool weapon_handle_potential_inventory_item(long weapon_index, long item_index, long local_player_parent_index, short *rounds_picked_up)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	long item_definition_index = item_get(item_index)->definition_index;
	bool handled = false;

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.magazines,
			magazine_index,
			weapon_magazine_definition);

		if (magazine->rounds_total < magazine_definition->rounds_total_maximum)
		{
			short rounds_needed = magazine_definition->rounds_total_maximum - magazine->rounds_total;
			short rounds = 0;

			if (weapon->definition_index == item_definition_index)
			{
				weapon_datum *item_weapon = weapon_get(item_index);
				weapon_magazine *item_magazine = weapon_magazine_get(item_weapon, magazine_index);

				rounds = MIN(item_magazine->rounds_total, rounds_needed);

				if (rounds > 0)
				{
					item_magazine->rounds_total -= rounds;

					if (weapon_definition->weapon.pickup_sound.index != NONE && local_player_parent_index != NONE)
					{
						unspatialized_impulse_sound_new(weapon_definition->weapon.pickup_sound.index, 1.0f);
					}

					if (!item_magazine->rounds_total)
					{
						object_delete(item_index);
					}
				}

				handled = true;
			}
			else
			{
				for (short ammunition_index = 0; ammunition_index < magazine_definition->ammunition_objects.count; ammunition_index++)
				{
					weapon_ammunition_object const *ammunition_object = TAG_BLOCK_GET_ELEMENT(
						&magazine_definition->ammunition_objects,
						ammunition_index,
						weapon_ammunition_object);

					if (ammunition_object->object.index == item_definition_index)
					{
						rounds = MIN(ammunition_object->rounds, rounds_needed);

						if (rounds > 0)
						{
							if (local_player_parent_index != NONE)
							{
								equipment_definition_handle_pickup(ammunition_object->object.index);
							}

							object_delete(item_index);
							handled = true;
							break;
						}
					}
				}
			}

			magazine->rounds_total += rounds;
			*rounds_picked_up = rounds;
		}
	}

	return handled;
}

void weapon_ready(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	weapon_reset(weapon_index);
	weapon_set_state(weapon_index, _weapon_state_ready, true);
	weapon_effect_new(weapon_index, weapon_definition->weapon.ready_effect.index, 0.0f, 0.0f);
	weapon->weapon.state_timer = weapon_get_first_person_animation_time(weapon_index, _string_id_ready, _first_person_animation_time_end, NONE);
}

bool weapon_put_away(long weapon_index, bool immediate)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool put_away = false;

	if ((immediate || !weapon_busy(weapon_index)) && weapon_set_state(weapon_index, _weapon_state_put_away, immediate))
	{
		weapon->weapon.control_flags = 0;
		weapon_reset(weapon_index);

		if (weapon->weapon.overheated_effect_index != NONE)
		{
			effect_delete(weapon->weapon.overheated_effect_index);
			weapon->weapon.overheated_effect_index = NONE;
		}

		put_away = true;
	}

	return put_away;
}

void weapon_owner_update(long weapon_index, unsigned long control_flags, real primary_trigger)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	weapon->weapon.control_flags = control_flags;
	weapon->weapon.primary_trigger = transition_function_evaluate(_transition_function_very_late, primary_trigger);
	match_assert_valid_real(THIS_FILE, 1269, weapon->weapon.primary_trigger);
}

void weapon_build_weapon_interface_state(long weapon_index, weapon_interface_state *state)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	state->heat = weapon->weapon.heat;
	state->age = weapon->weapon.age;
	state->overheated = TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit);
	state->magazine_count = (short)weapon_definition->weapon.magazines.count;

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.magazines,
			magazine_index,
			weapon_magazine_definition);

		state->magazines[magazine_index].reloading = magazine->state == _magazine_reloading || magazine->state == _magazine_chambering;
		state->magazines[magazine_index].can_fire = magazine->state == _magazine_idle;
		state->magazines[magazine_index].rounds_loaded = magazine->rounds_loaded;
		state->magazines[magazine_index].rounds_loaded_maximum = magazine_definition->rounds_loaded_maximum;
		state->magazines[magazine_index].rounds_inventory = magazine->rounds_total;
		state->magazines[magazine_index].rounds_inventory_maximum = magazine_definition->rounds_total_maximum;
	}
}

bool weapon_reloading(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	bool reloading = false;

	if (weapon_definition->weapon.magazines.count > 0)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, _weapon_magazine_primary);

		if (magazine->state == _magazine_reloading)
		{
			reloading = true;
		}
	}

	return reloading;
}

void weapon_set_integrated_light_power(long weapon_index, real light_power)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	weapon->weapon.integrated_light_power = light_power;
}

bool weapon_aim(long weapon_index, short trigger_index, real_point3d const *origin, real_point3d const *target_point, bool lob, real_vector3d *result_aim_vector, real *result_ticks, real *result_distance, bool *result_linear)
{
	bool success = false;
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	if (trigger_index >= 0 && trigger_index < weapon_definition->weapon.triggers.count)
	{
		weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.triggers,
			trigger_index,
			weapon_trigger_definition);

		if (trigger_definition->projectile.index != NONE)
		{
			projectile_aim(
				projectile_definition_get(trigger_definition->projectile.index),
				origin,
				target_point,
				NULL,
				NULL,
				NULL,
				NULL,
				lob,
				result_aim_vector,
				NULL,
				result_ticks,
				result_distance,
				result_linear);
			match_assert_valid_real_normal3d(THIS_FILE, 1371, result_aim_vector);
			success = true;
		}
	}

	return success;
}

real weapon_estimate_time_to_target(long weapon_index, short trigger_index, real target_distance)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	real time = 0.0f;

	if (trigger_index >= 0 && trigger_index < weapon_definition->weapon.triggers.count)
	{
		weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.triggers,
			trigger_index,
			weapon_trigger_definition);

		time = projectile_estimate_time_to_target(projectile_definition_get(trigger_definition->projectile.index), target_distance);
	}

	return time;
}

/* Used to determine if a weapon can ever be fired again. Used to determine if a weapon should be deleted in multiplayer */
bool weapon_can_be_fired(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	// Weapons that use battery/age can't be refilled so they cannot be fired again
	if (weapon->weapon.age >= 1.0f)
	{
		return false;
	}
	// If not in multiplayer a player might pick up new ammo for a weapon. So it can technically be fired
	// Weapons that can't have ammo can still be "fired"
	else if (game_is_multiplayer() &&
		weapon_definition->weapon.magazines.count > 0 &&
		TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, 0, weapon_magazine_definition)->rounds_loaded_maximum > 0 &&
		!weapon->weapon.magazines[_weapon_magazine_primary].rounds_loaded &&
		!weapon->weapon.magazines[_weapon_magazine_primary].rounds_total)
	{
		return false;
	}
	else
	{
		return true;
	}
}

bool weapon_useful(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	if (weapon->weapon.age >= 1.0f)
	{
		return false;
	}
	else
	{
		return true;
	}
}

real weapon_compute_movement_penalty(long weapon_index, bool forward, bool zoomed)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	real penalty = forward ? weapon_definition->weapon.forward_movement_penalty : weapon_definition->weapon.sideways_movement_penalty;

	switch (weapon_definition->weapon.movement_penalty_mode)
	{
	case _weapon_movement_penalty_when_zoomed_or_reloading:
		if ((weapon->weapon.magazines[_weapon_magazine_primary].state == _magazine_reloading || weapon->weapon.magazines[_weapon_magazine_secondary].state == _magazine_reloading) && !zoomed)
		{
			penalty = 0.0f;
		}

		break;

	case _weapon_movement_penalty_when_zoomed:
		if (!zoomed)
		{
			penalty = 0.0f;
		}

		break;
	}

	return penalty;
}

short weapon_rotate_zoom_level(long weapon_index, short zoom_level)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	if (!weapon_reloading(weapon_index))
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

	if (zoom_level >= 0 && zoom_level < weapon_definition->weapon.zoom_level_count)
	{
		real exponent = weapon_definition->weapon.zoom_level_count > 1 ? (real)zoom_level / (weapon_definition->weapon.zoom_level_count - 1) : 0.0f;
		real minimum = weapon_definition->weapon.zoom_magnification_minimum > 0.0f ? weapon_definition->weapon.zoom_magnification_minimum : 1.0f;
		real maximum = weapon_definition->weapon.zoom_magnification_maximum > 0.0f ? weapon_definition->weapon.zoom_magnification_maximum : 1.0f;

		magnification = power(maximum / minimum, exponent) * minimum;
		match_assert_valid_real(THIS_FILE, 1513, magnification);
		match_assert(THIS_FILE, 1514, magnification>0.0f);
	}

	return magnification;
}

real weapon_get_field_of_view(long weapon_index, real default_field_of_view, short zoom_level)
{
	real field_of_view = default_field_of_view;
	real magnification = weapon_get_zoom_magnification(weapon_index, zoom_level);

	if (magnification != 1.0f)
	{
		real zoomed_field_of_view = default_field_of_view / magnification;

		if (zoomed_field_of_view > _pi / 100.0f && zoomed_field_of_view < _pi - _pi / 100.0f)
		{
			field_of_view = zoomed_field_of_view;
		}
	}

	return field_of_view;
}

void weapon_melee_attack(long weapon_index)
{
}

bool weapon_must_be_readied(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	return TEST_FLAG(weapon_definition->weapon.flags, _weapon_must_be_readied_bit);
}

bool weapon_is_flag(long weapon_index)
{
	return weapon_must_be_readied(weapon_index);
}

bool weapon_prevents_melee_attack(long weapon_index)
{
	bool prevents_melee_attack = true;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		prevents_melee_attack = TEST_FLAG(weapon_definition->weapon.flags, _weapon_prevents_melee_attack_bit);

		if (weapon_overcharged(weapon_index))
		{
			prevents_melee_attack = true;
		}
	}

	return prevents_melee_attack;
}

bool weapon_prevents_grenade_throwing(long weapon_index)
{
	bool prevents_grenade_throwing = true;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		prevents_grenade_throwing = TEST_FLAG(weapon_definition->weapon.flags, _weapon_prevents_grenade_throwing_bit);

		switch (weapon->weapon.state)
		{
		case _weapon_state_primary_reload:
		case _weapon_state_secondary_reload:
		case _weapon_state_primary_charged:
		case _weapon_state_secondary_charged:
		case _weapon_state_ready:
		case _weapon_state_put_away:
			prevents_grenade_throwing = true;
			break;
		}
	}

	return prevents_grenade_throwing;
}

void weapon_stop_reload(long weapon_index)
{
	weapon_reset(weapon_index);
}

bool weapon_overcharged(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	return weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_charging || weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_charged;
}

static weapon_trigger *weapon_trigger_get(weapon_datum *weapon, short trigger_index)
{
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_assert(THIS_FILE, 1643, trigger_index>=0 && trigger_index<weapon_definition->weapon.triggers.count);

	return &weapon->weapon.triggers[trigger_index];
}

static weapon_magazine *weapon_magazine_get(weapon_datum *weapon, short magazine_index)
{
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_assert(THIS_FILE, 1654, magazine_index>=0 && magazine_index<weapon_definition->weapon.magazines.count);

	return &weapon->weapon.magazines[magazine_index];
}

static bool weapon_busy(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	return
		weapon->weapon.triggers[_weapon_trigger_primary].state != _trigger_idle ||
		weapon->weapon.triggers[_weapon_trigger_secondary].state != _trigger_idle ||
		weapon->weapon.magazines[_weapon_magazine_primary].state != _magazine_idle ||
		weapon->weapon.magazines[_weapon_magazine_secondary].state != _magazine_idle ||
		weapon->weapon.state != _weapon_state_idle;
}

static bool weapon_magazine_state_change_ok(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	return
		weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_idle &&
		weapon->weapon.triggers[_weapon_trigger_secondary].state == _trigger_idle &&
		weapon->weapon.state == _weapon_state_idle;
}

static long weapon_get_effect_object_index(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	long effect_object_index = weapon_index;

	if ((TEST_FLAG(weapon->object.flags, _object_hidden_bit) || weapon_definition->object.model.index == NONE) &&
		weapon->object.parent_object_index != NONE)
	{
		effect_object_index = weapon->object.parent_object_index;
	}

	return effect_object_index;
}

static long weapon_get_owner_object_index(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	long owner_object_index = NONE;

	if (weapon->object.parent_object_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(weapon->object.parent_object_index);

		if (unit)
		{
			owner_object_index = weapon->object.parent_object_index;
		}
	}

	return owner_object_index;
}

static real weapon_trigger_get_charged_fraction(long weapon_index, short trigger_index)
{
	real charged_fraction;
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.triggers,
		trigger_index,
		weapon_trigger_definition);

	switch (trigger->state)
	{
	case _trigger_charged:
		charged_fraction = 1.0f;
		break;

	case _trigger_charging:
		charged_fraction = 1.0f - (trigger->state_timer * SECONDS_PER_TICK) / trigger_definition->charging_time;
		break;

	default:
		charged_fraction = 0.0f;
		break;
	}

	return charged_fraction;
}

static bool weapon_trigger_can_fire_again(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.triggers, trigger_index, weapon_trigger_definition);
	real ticks_per_round = 0.0f;
	bool can_fire = false;

	{
		real rate_of_fire_fraction = TEST_FLAG(trigger_definition->flags, _weapon_trigger_analog_rate_of_fire_bit) ? weapon->weapon.primary_trigger : trigger->rate_of_fire;
		real rate_of_fire = (trigger_definition->final_rate_of_fire - trigger_definition->initial_rate_of_fire) * rate_of_fire_fraction + trigger_definition->initial_rate_of_fire;

		ticks_per_round = rate_of_fire > _real_epsilon ? TICKS_PER_SECOND / rate_of_fire : 0.0f;
	}

	if (weapon_definition->weapon.age_rate_of_fire_penalty > 0.0f)
	{
		ticks_per_round += ticks_per_round * weapon->weapon.age * weapon_definition->weapon.age_rate_of_fire_penalty;
	}

	if (trigger->idle_ticks + 1.0f >= ticks_per_round)
	{
		can_fire = true;
	}

	if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_latched_bit) &&
		TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) &&
		!TEST_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit))
	{
		can_fire = false;
	}

	return can_fire;
}

static void weapon_trigger_begin_firing(long weapon_index, short trigger_index, bool force_firing)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.triggers,
		trigger_index,
		weapon_trigger_definition);
	bool can_begin_firing = true;

	if (trigger_definition->magazine_index != NONE)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, trigger_definition->magazine_index);

		if (magazine->state != _magazine_idle)
		{
			can_begin_firing = false;
		}
	}

	if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
	{
		can_begin_firing = false;
	}

	if (scenario_location_underwater(&weapon->object.location, &weapon->object.position, NULL))
	{
		can_begin_firing = false;
	}

	if (can_begin_firing)
	{
		if (!force_firing && trigger_definition->charging_time > 0.0f)
		{
			if (TEST_FLAG(weapon_definition->weapon.flags, _weapon_cannot_fire_at_maximum_age_bit) && weapon->weapon.age >= 1.0f)
			{
				weapon_trigger_fire(weapon_index, trigger_index);
			}
			else
			{
				if (weapon_definition->weapon.triggers.count > 1)
				{
					trigger->charging_effect_index = weapon_effect_new(weapon_index, trigger_definition->charging_effect.index, 0.0f, 0.0f);
				}
				else if (trigger->rate_of_fire > 0.0f)
				{
					SET_FLAG(trigger->flags, _weapon_trigger_fired_before_charging_bit, true);
					weapon_trigger_fire(weapon_index, trigger_index);
				}
				else
				{
					SET_FLAG(trigger->flags, _weapon_trigger_fired_before_charging_bit, false);
					trigger->charging_effect_index = weapon_effect_new(weapon_index, trigger_definition->charging_effect.index, 0.0f, 0.0f);
				}

				weapon_trigger_change_state(weapon_index, trigger_index, _trigger_charging, (short)(trigger_definition->charging_time * TICKS_PER_SECOND));
			}
		}
		else if (!force_firing && trigger_definition->overloading_time > 0.0f)
		{
			weapon_trigger_change_state(weapon_index, trigger_index, _trigger_overloading, (short)(trigger_definition->overloading_time * TICKS_PER_SECOND));
		}
		else
		{
			weapon_trigger_fire(weapon_index, trigger_index);
		}
	}
}

static void weapon_magazine_start_reload(long weapon_index, short magazine_index, bool first_round)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, magazine_index, weapon_magazine_definition);

	if (weapon_magazine_state_interruptable(magazine->state, _magazine_reloading) && weapon_magazine_state_change_ok(weapon_index))
	{
		if ((cheat.infinite_ammo || magazine->rounds_total > 0) && magazine->rounds_loaded < magazine_definition->rounds_loaded_maximum)
		{
			short shotgun_reload_type = NONE;

			weapon_set_state(weapon_index, _weapon_state_primary_reload + magazine_index, false);
			weapon_effect_new(weapon_index, magazine_definition->reloading_effect.index, 0.0f, 0.0f);
			first_person_weapon_message_from_weapon(
				weapon_index,
				magazine->rounds_loaded ? _first_person_weapon_message_reload_while_full : _first_person_weapon_message_reload_while_empty);

			if (weapon_definition->weapon.weapon_type == _weapon_type_shotgun)
			{
				if (first_round)
				{
					shotgun_reload_type = magazine_definition->rounds_loaded_maximum - magazine->rounds_loaded == 1 ? _shotgun_reload_type_first_and_last_round : _shotgun_reload_type_first_round;
				}
				else
				{
					shotgun_reload_type = magazine_definition->rounds_loaded_maximum - magazine->rounds_loaded == 1 ? _shotgun_reload_type_last_round : NONE;
				}
			}

			magazine->state = _magazine_reloading;
			magazine->state_timer = weapon_get_first_person_animation_time(weapon_index, _string_id_reload_empty, _first_person_animation_time_end, shotgun_reload_type);
			magazine->original_time = magazine->state_timer;
		}
	}
}

static void weapon_magazine_finish_reload(long weapon_index, short magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.magazines,
		magazine_index,
		weapon_magazine_definition);
	short new_rounds_loaded;

	if (TEST_FLAG(magazine_definition->flags, _weapon_magazine_wastes_rounds_when_reloaded_bit))
	{
		magazine->rounds_loaded = 0;
	}

	new_rounds_loaded = magazine->rounds_loaded + MIN(magazine_definition->rounds_reloaded, magazine->rounds_total);

	if (new_rounds_loaded > magazine_definition->rounds_loaded_maximum)
	{
		new_rounds_loaded = magazine_definition->rounds_loaded_maximum;
	}

	if (!cheat.infinite_ammo && TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit))
	{
		magazine->rounds_total -= new_rounds_loaded - magazine->rounds_loaded;
	}

	magazine->rounds_loaded = new_rounds_loaded;
	magazine->state = _magazine_unchambered;
	magazine->state_timer = 0;

	if (magazine->rounds_total > 0 &&
		magazine->rounds_loaded < magazine_definition->rounds_loaded_maximum &&
		!TEST_FLAG(magazine_definition->flags, _weapon_magazine_wastes_rounds_when_reloaded_bit) &&
		!(weapon->weapon.control_flags & (FLAG(_weapon_control_primary_trigger_bit) | FLAG(_weapon_control_secondary_trigger_bit) | FLAG(_weapon_control_user_switching_weapons_bit))))
	{
		weapon_owner_submit_reload_action(weapon_index, magazine_index);
	}
}

static void weapon_magazine_start_chamber(long weapon_index, short magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);

	if (weapon_magazine_state_interruptable(magazine->state, _magazine_chambering) && weapon_magazine_state_change_ok(weapon_index))
	{
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.magazines,
			magazine_index,
			weapon_magazine_definition);

		weapon_set_state(weapon_index, _weapon_state_primary_chamber + magazine_index, false);
		weapon_effect_new(weapon_index, magazine_definition->chambering_effect.index, 0.0f, 0.0f);
		magazine->state = _magazine_chambering;
		magazine->state_timer = (short)(magazine_definition->chamber_time * TICKS_PER_SECOND);
	}
}

static void weapon_magazine_finish_chamber(long weapon_index, short magazine_index)
{
	weapon_magazine_idle(weapon_index, magazine_index);
}

static void weapon_magazine_idle(long weapon_index, short magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);

	magazine->state = _magazine_idle;
	magazine->state_timer = 0;
}

static void weapon_trigger_fully_charged(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.triggers,
		trigger_index,
		weapon_trigger_definition);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_charged, (short)(trigger_definition->charged_time * TICKS_PER_SECOND));
	weapon_set_state(weapon_index, _weapon_state_primary_charged + trigger_index, true);
	first_person_weapon_message_from_weapon(weapon_index, _first_person_weapon_message_charged);
}

static void weapon_trigger_overload(long weapon_index, long trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.triggers,
		trigger_index,
		weapon_trigger_definition);

	if (trigger_index + 1 < weapon_definition->weapon.triggers.count)
	{
		weapon_trigger_fire(weapon_index, (short)(trigger_index + 1));
	}

	weapon_trigger_change_state(weapon_index, (short)trigger_index, _trigger_overloading, (short)(trigger_definition->overloading_time * TICKS_PER_SECOND));
}

static void weapon_trigger_release_charge(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.triggers,
		trigger_index,
		weapon_trigger_definition);

	if (trigger_definition->spew_time > 0.0f)
	{
		weapon_trigger_change_state(weapon_index, trigger_index, _trigger_spewing, (short)(trigger_definition->spew_time * TICKS_PER_SECOND));
	}
	else
	{
		if (weapon_definition->weapon.triggers.count > 1)
		{
			weapon_trigger_fire(weapon_index, _weapon_trigger_secondary);
		}

		weapon_trigger_recover(weapon_index, trigger_index);
	}

	trigger->rate_of_fire = 0.0f;
}

static void weapon_trigger_overcharged(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.triggers,
		trigger_index,
		weapon_trigger_definition);

	switch (trigger_definition->overcharged_action)
	{
	case _trigger_overcharged_explodes:
		weapon_detonate(weapon_index);
		break;

	case _trigger_overcharged_fire:
		weapon_trigger_release_charge(weapon_index, trigger_index);
		break;
	}
}

static void weapon_trigger_idle(long weapon_index, short trigger_index)
{
	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_idle, 0);
}

static void weapon_trigger_locked(long weapon_index, short trigger_index)
{
	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_locked, NONE);
}

static void weapon_trigger_finish_tracking(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	weapon->weapon.tracked_object_index = NONE;
	weapon_trigger_recover(weapon_index, trigger_index);
}

static void weapon_trigger_fire(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.triggers,
		trigger_index,
		weapon_trigger_definition);
	long owner_object_index = weapon_get_owner_object_index(weapon_index);
	long damage_effect_index = NONE;
	long effect_index = NONE;
	real effect_error = 0.0f;
	real effect_scale = 0.0f;
	bool fired = false;
	bool misfire = false;
	bool loads_alternate_ammunition = false;

	if (trigger_index == _weapon_trigger_secondary &&
		(weapon_definition->weapon.secondary_trigger_mode == _weapon_secondary_trigger_loads_alternate_ammunition ||
		weapon_definition->weapon.secondary_trigger_mode == _weapon_secondary_trigger_loads_multiple_primary_ammunition))
	{
		loads_alternate_ammunition = true;
	}

	if (trigger_definition->magazine_index != NONE)
	{
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.magazines,
			trigger_definition->magazine_index,
			weapon_magazine_definition);
		weapon_magazine *magazine = weapon_magazine_get(weapon, trigger_definition->magazine_index);

		if (loads_alternate_ammunition && weapon->weapon.alternate_shots_loaded >= weapon_definition->weapon.maximum_alternate_shots_loaded)
		{
		}
		else if (magazine->rounds_loaded < trigger_definition->rounds_per_shot && !TEST_FLAG(trigger_definition->flags, _weapon_trigger_can_fire_with_partial_ammunition_bit))
		{
		}
		else if (TEST_FLAG(weapon_definition->weapon.flags, _weapon_cannot_fire_at_maximum_age_bit) && weapon->weapon.age >= 1.0f)
		{
		}
		else if (magazine->rounds_loaded < trigger_definition->minimum_rounds_loaded_per_shot && TEST_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit))
		{
		}
		else
		{
			if (!cheat.bottomless_clip && (magazine->rounds_loaded -= trigger_definition->rounds_per_shot) <= 0)
			{
				magazine->rounds_loaded = 0;
			}
			else if (TEST_FLAG(magazine_definition->flags, _weapon_magazine_must_be_chambered_every_shot_bit))
			{
				magazine->state = _magazine_unchambered;
				magazine->state_timer = 0;
			}

			fired = true;
		}
	}
	else
	{
		fired = true;
	}

	if (cheat.bottomless_clip)
	{
		fired = true;
	}

	if (trigger_definition->firing_effects.count > 0)
	{
		if (trigger->firing_effect_shots_remaining <= 0)
		{
			short starting_firing_effect_index = trigger->firing_effect_index;
			short firing_effect_index = TEST_FLAG(trigger_definition->flags, _weapon_trigger_random_firing_effects_bit) ?
				_random(get_global_random_seed_address(), THIS_FILE, 2283) % trigger_definition->firing_effects.count :
				trigger->firing_effect_index;

			do
			{
				if (trigger->firing_effects_used_flags == MASK(trigger_definition->firing_effects.count))
				{
					trigger->firing_effects_used_flags = 0;
				}

				do
				{
					firing_effect_index += 1;

					if (firing_effect_index >= trigger_definition->firing_effects.count)
					{
						firing_effect_index = 0;
					}
				}
				while (TEST_FLAG(trigger->firing_effects_used_flags, firing_effect_index));

				{
					trigger_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&trigger_definition->firing_effects, firing_effect_index, trigger_firing_effect);

					trigger->firing_effect_index = firing_effect_index;
					trigger->firing_effects_used_flags |= FLAG(firing_effect_index);
					trigger->firing_effect_shots_remaining = _random_range(get_global_random_seed_address(), THIS_FILE, 2306, firing_effect->shots_lower_bound, firing_effect->shots_upper_bound);
				}
			}
			while (trigger->firing_effect_shots_remaining <= 0 && firing_effect_index != starting_firing_effect_index);
		}

		trigger->firing_effect_shots_remaining -= 1;

		{
			trigger_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&trigger_definition->firing_effects, trigger->firing_effect_index, trigger_firing_effect);
			short index;

			if (weapon_definition->weapon.age_misfire_start > 0.0f &&
				weapon_definition->weapon.age_misfire_start < 1.0f &&
				weapon->weapon.age > weapon_definition->weapon.age_misfire_start)
			{
				real misfire_chance = (weapon->weapon.age - weapon_definition->weapon.age_misfire_start) * weapon_definition->weapon.age_misfire_chance / (1.0f - weapon_definition->weapon.age_misfire_start);

				if (trigger->state == _trigger_spewing)
				{
					misfire_chance *= 2.0f;
				}

				if (_real_random(get_global_random_seed_address(), THIS_FILE, 2329) < misfire_chance)
				{
					misfire = true;
				}
			}

			if (!fired)
			{
				index = _trigger_empty_effect;
				effect_scale = 1.0f;
				effect_error = 0.0f;
			}
			else if (misfire)
			{
				index = _trigger_overheated_effect;
				effect_scale = trigger->rate_of_fire;
				effect_error = 0.0f;
			}
			else
			{
				index = _trigger_firing_effect;
				effect_scale = trigger->rate_of_fire;
				effect_error = weapon_definition->weapon.heat_overheated_threshold == 0.0f ? 0.0f : weapon->weapon.heat / weapon_definition->weapon.heat_overheated_threshold;
			}

			match_assert(THIS_FILE, 2355, index>=0 && index<NUMBER_OF_TRIGGER_FIRING_EFFECTS);
			effect_index = firing_effect->effects[index].index;
			damage_effect_index = firing_effect->damage_effects[index].index;
		}
	}

	if (fired)
	{
		if (TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) && game_engine_running())
		{
			long player_index = player_index_from_unit_index(owner_object_index);

			if (player_index != NONE)
			{
				game_engine_weapon_fired(player_index);
			}
		}

		weapon->weapon.game_time_last_fired = game_time_get();
		first_person_weapon_message_from_weapon(
			weapon_index,
			misfire ?
			(trigger_index ? _first_person_weapon_message_secondary_misfire : _first_person_weapon_message_primary_misfire) :
			(trigger_index ? _first_person_weapon_message_secondary_fire : _first_person_weapon_message_primary_fire));
		weapon_trigger_start_ejection_port(weapon_index, trigger_index, false);

		if (trigger_definition->illumination_recovery_time > 0.0f)
		{
			trigger->illumination = 1.0f;
		}

		if (!cheat.bottomless_clip)
		{
			weapon->weapon.heat += trigger_definition->heat_generated_per_round;
		}

		if (!TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) && weapon->weapon.heat > weapon_definition->weapon.heat_overheated_threshold)
		{
			weapon->weapon.heat = weapon_definition->weapon.heat_overheated_threshold;
		}
		else if (weapon->weapon.heat > 1.0f)
		{
			weapon->weapon.heat = 1.0f;
		}

		if (TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) && !cheat.infinite_ammo)
		{
			weapon->weapon.age += trigger_definition->age_generated_per_round;

			if (weapon->weapon.age > 1.0f)
			{
				weapon->weapon.age = 1.0f;
			}
		}

		weapon_set_state(weapon_index, trigger_index ? _weapon_state_secondary_recoil : _weapon_state_primary_recoil, false);

		if (!misfire)
		{
			if (loads_alternate_ammunition)
			{
				weapon->weapon.alternate_shots_loaded += 1;
			}
			else
			{
				trigger_create_projectiles(weapon_index, trigger_index);
				ai_handle_unit_effect(owner_object_index, _ai_unit_effect_shooting, trigger_definition->firing_noise);
			}
		}

		if (owner_object_index != NONE && damage_effect_index != NONE)
		{
			unit_create_reflexive_damage(owner_object_index, damage_effect_index);
		}

		if (weapon_definition->weapon.weapon_type == _weapon_type_plasma_pistol && trigger_index == _weapon_trigger_secondary)
		{
			SET_FLAG(weapon->weapon.flags, _weapon_overheat_recoil_bit, true);
		}

		if (owner_object_index != NONE)
		{
			long user_index = USER_INDEX_FROM_UNIT_INDEX(owner_object_index);

			if (user_index != NONE)
			{
				real angle_change = transition_function_evaluate(trigger_definition->angle_change_function, trigger->angle_change_scale);
				real_euler_angles2d permanent_impulse;

				angle_change *= trigger_definition->final_angle_change_per_shot - trigger_definition->initial_angle_change_per_shot;
				angle_change += trigger_definition->initial_angle_change_per_shot;
				permanent_impulse.yaw = 0.0f;
				permanent_impulse.pitch = angle_change;
				player_control_permanent_impulse(user_index, &permanent_impulse);
			}
		}
	}

	if (weapon->weapon.heat > weapon_definition->weapon.heat_detonation_threshold && _real_random(get_global_random_seed_address(), THIS_FILE, 2467) < weapon_definition->weapon.overheated_explosion_fraction)
	{
		weapon_detonate(weapon_index);
	}

	if (!fired)
	{
		weapon_trigger_change_state(weapon_index, trigger_index, _trigger_locked, NONE);
	}
	else if (trigger->state != _trigger_spewing || misfire)
	{
		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_tracks_projectile_bit))
		{
			weapon_trigger_change_state(weapon_index, trigger_index, _trigger_tracking, NONE);
		}
		else
		{
			weapon_trigger_recover(weapon_index, trigger_index);
		}
	}

	SET_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit, false);
	weapon_effect_new(weapon_index, effect_index, effect_scale, effect_error);
}

static long weapon_effect_new(long weapon_index, long effect_index, real effect_scale, real effect_error)
{
	long new_effect_index = NONE;

	if (effect_index != NONE)
	{
		long effect_object_index = weapon_get_effect_object_index(weapon_index);
		long owner_object_index = weapon_get_owner_object_index(weapon_index);

		switch (tag_get_group_tag(effect_index))
		{
		case EFFECT_DEFINITION_TAG:
			new_effect_index = effect_new_from_object(effect_index, owner_object_index, effect_object_index, effect_scale,
				effect_error,
				NULL,
				NULL);
			break;

		case SOUND_DEFINITION_TAG:
			object_impulse_sound_new(owner_object_index, effect_index, NONE, global_origin3d, global_forward3d, effect_scale);
			break;

		default:
			match_halt(THIS_FILE, 2523);
			break;
		}
	}

	return new_effect_index;
}

static long weapon_effect_looping_new(long weapon_index, long effect_index)
{
	long new_effect_index = NONE;

	if (effect_index != NONE)
	{
		long effect_object_index = weapon_get_effect_object_index(weapon_index);

		if (effect_object_index != NONE)
		{
			new_effect_index = effect_new_looping(effect_index, effect_object_index, NONE, NONE, NONE);
		}
	}

	return new_effect_index;
}

static void weapon_trigger_recover(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

	trigger->idle_ticks = 0;
	weapon_trigger_idle(weapon_index, trigger_index);
}

static void weapon_detonate(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	weapon_effect_new(weapon_index, weapon_definition->weapon.detonation_effect.index, 0.0f, 0.0f);
	object_delete(weapon_index);
}

static void weapon_trigger_change_state(long weapon_index, short trigger_index, short new_state, short new_state_timer)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 2582, trigger_index>=0 && trigger_index<MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON);
	match_assert(THIS_FILE, 2583, new_state>=0 && new_state<NUMBER_OF_TRIGGER_STATES);

	weapon->weapon.triggers[trigger_index].state = (char)new_state;
	weapon->weapon.triggers[trigger_index].state_timer = new_state_timer;
}

static void weapon_reset(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

		trigger->state = _trigger_uninitialized;
		trigger->state_timer = 0;
	}

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);

		if (magazine->state == _magazine_reloading &&
			2 * magazine->state_timer < weapon_get_first_person_animation_time(weapon_index, _string_id_reload_empty, _first_person_animation_time_end, NONE))
		{
			weapon_magazine_finish_reload(weapon_index, magazine_index);
		}

		magazine->state = _magazine_idle;
		magazine->state_timer = 0;
	}
}

static void trigger_create_projectiles(long weapon_index, short trigger_index)
{
	char const *trigger_marker_name[MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON];
	object_marker markers[MAXIMUM_MARKERS_PER_OBJECT];
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.triggers,
		trigger_index,
		weapon_trigger_definition);
	long owner_object_index = weapon_get_owner_object_index(weapon_index);
	short marker_count;
	short marker_index;

	trigger_marker_name[_weapon_trigger_primary] = "primary trigger";
	trigger_marker_name[_weapon_trigger_secondary] = "secondary trigger";
	marker_count = object_get_markers_by_name(weapon_get_effect_object_index(weapon_index), trigger_marker_name[trigger_index], markers, MAXIMUM_MARKERS_PER_OBJECT);

	if (!marker_count)
	{
		marker_count = 1;
	}

	if (!TEST_FLAG(trigger_definition->flags, _weapon_trigger_uses_weapon_origin_bit))
	{
		marker_count = 1;
	}

	for (marker_index = 0; marker_index < marker_count; marker_index++)
	{
		long projectile_definition_index;
		short projectile_count;
		real_point3d origin = markers[marker_index].matrix.position;
		real_vector3d forward = markers[marker_index].matrix.forward;
		real inherited_velocity_magnitude = 0.0f;
		real desired_error_angle = 0.0f;
		unit_datum *owner_unit = unit_try_and_get(owner_object_index);
		long target_object_index = NONE;

		if (!TEST_FLAG(trigger_definition->flags, _weapon_trigger_projectiles_cannot_be_aimed_bit) &&
			owner_unit &&
			!TEST_FLAG(owner_unit->object.damage_flags, _object_dead_bit))
		{
			unit_definition *unit_definition = unit_definition_get(owner_unit->definition_index);
			long player_index = owner_unit->unit.player_index;
			long owner_actor_index = owner_unit->unit.actor_index;

			if (owner_unit->unit.gunner_object_index != NONE)
			{
				unit_datum *gunner = unit_get(owner_unit->unit.gunner_object_index);

				player_index = gunner->unit.player_index;
				owner_actor_index = gunner->unit.actor_index;
			}

			{
				bool offset_origin = TEST_FLAG(unit_definition->unit.flags, _unit_fires_from_camera_bit);
				bool offset_aim = true;

				if (owner_actor_index != NONE && actor_firing_blindly(owner_actor_index))
				{
					offset_aim = false;
				}

				if (owner_unit->unit.gunner_object_index != NONE)
				{
					offset_aim = false;
				}

				unit_adjust_projectile_ray(owner_object_index, &origin, &forward, &inherited_velocity_magnitude, offset_origin, offset_aim);
			}

			if (player_index != NONE)
			{
				real_vector3d left;
				real_vector3d up;

				cross_product3d(global_up3d, &forward, &left);

				if (normalize3d(&left) == 0.0f)
				{
					left = *global_left3d;
				}

				cross_product3d(&forward, &left, &up);
				normalize3d(&up);
				point_from_line3d(&origin, &forward, trigger_definition->first_person_weapon_offset.x, &origin);
				point_from_line3d(&origin, &left, trigger_definition->first_person_weapon_offset.y, &origin);
				point_from_line3d(&origin, &up, trigger_definition->first_person_weapon_offset.z, &origin);
				target_object_index = player_aim_projectile(player_index, &origin, &forward);
			}
			else if (owner_actor_index != NONE)
			{
				target_object_index = actor_aim_projectile(owner_actor_index, &origin, &forward, &desired_error_angle);
			}
		}

		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_uses_weapon_origin_bit))
		{
			origin = markers[marker_index].matrix.position;
		}

		if (trigger_index == _weapon_trigger_primary && weapon->weapon.alternate_shots_loaded > 0)
		{
			weapon_trigger_definition *secondary_trigger_definition = TAG_BLOCK_GET_ELEMENT(
				&weapon_definition->weapon.triggers,
				_weapon_trigger_secondary,
				weapon_trigger_definition);

			projectile_definition_index = secondary_trigger_definition->projectile.index;
			projectile_count = weapon->weapon.alternate_shots_loaded;

			if (weapon_definition->weapon.secondary_trigger_mode == _weapon_secondary_trigger_loads_multiple_primary_ammunition)
			{
				projectile_count += 1;
			}

			projectile_count *= trigger_definition->projectiles_per_shot;
			weapon->weapon.alternate_shots_loaded = 0;
		}
		else
		{
			projectile_definition_index = trigger_definition->projectile.index;
			projectile_count = trigger_definition->projectiles_per_shot;
		}

		if (projectile_definition_index != NONE)
		{
			real_vector3d first_forward;
			long projectile_owner_object_index = weapon_get_projectile_owner_object_index(weapon_index);

			for (short projectile_index = 0; projectile_index < projectile_count; projectile_index++)
			{
				object_placement_data data;
				long projectile_object_index;
				bool tracer = false;

				object_placement_data_new(&data, trigger_definition->projectile.index, projectile_owner_object_index);
				data.position = origin;
				data.forward = forward;

				if (trigger->rate_of_fire == 0.0f || trigger->sequential_non_tracer_rounds++ >= trigger_definition->rounds_between_tracers)
				{
					tracer = true;
					trigger->sequential_non_tracer_rounds = 0;
				}

				if (desired_error_angle == 0.0f)
				{
					real error = TEST_FLAG(trigger_definition->flags, _weapon_trigger_analog_rate_of_fire_bit) ? weapon->weapon.primary_trigger : trigger->error;

					desired_error_angle = (1.0f - error) * trigger_definition->projectile_error_angle_lower_bound + error * trigger_definition->projectile_error_angle_upper_bound;
				}

				if (!TEST_FLAG(trigger_definition->flags, _weapon_trigger_use_error_when_unzoomed_bit) || !TEST_FLAG(weapon->weapon.control_flags, _weapon_control_zoomed_bit))
				{
					_random_vector_in_cone3d(get_global_random_seed_address(), THIS_FILE, 2803, &data.forward,
						trigger_definition->projectile_error_inner_cone_angle,
						desired_error_angle,
						&data.forward);
				}

				if (!projectile_index)
				{
					first_forward = data.forward;
				}

				if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_projectiles_have_identical_error_bit))
				{
					data.forward = first_forward;
				}

				normalize3d(perpendicular3d(&data.forward, &data.up));
				projectile_distribute(
					&data.forward,
					&data.up,
					trigger_definition->projectile_distribution_function,
					trigger_definition->projectile_distribution_angle,
					projectile_index,
					projectile_count);
				scale_vector3d(&data.forward, inherited_velocity_magnitude, &data.translational_velocity);

				{
					bool force_inside_bsp = owner_unit && owner_unit->unit.player_index != NONE;

					if (force_inside_bsp)
					{
						SET_FLAG(data.flags, _new_object_never_automatically_delete_bit, true);
					}

					projectile_object_index = object_new(&data);

					if (projectile_object_index != NONE)
					{
						if (force_inside_bsp)
						{
							real_point3d camera_position;

							unit_get_camera_position(owner_object_index, &camera_position);
							object_force_inside_bsp(projectile_object_index, &camera_position);
						}

						if (target_object_index != NONE)
						{
							projectile_set_target_object_index(projectile_object_index, target_object_index);
						}

						if (!tracer)
						{
							projectile_kill_tracer(projectile_object_index);
						}
					}
				}
			}
		}
	}
}

static long weapon_get_projectile_owner_object_index(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	long owner_object_index = NONE;

	if (weapon->object.parent_object_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(weapon->object.parent_object_index);

		if (unit)
		{
			owner_object_index = weapon->object.parent_object_index;

			if (unit->unit.gunner_object_index != NONE)
			{
				owner_object_index = unit->unit.gunner_object_index;
			}
		}
	}

	return owner_object_index;
}

static void projectile_distribute(real_vector3d *forward, real_vector3d *up, short distribution_function, real distribution_angle, short index, short count)
{
	real phase;
	real sine_phase;
	real cosine_phase;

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
	case _trigger_distribution_horizontal_fan:
		rotate_vector_about_axis(forward, up, sine_phase, cosine_phase);
		break;
	}
}

static void weapon_trigger_start_ejection_port(long weapon_index, short trigger_index, bool chamber)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
		&weapon_definition->weapon.triggers,
		trigger_index,
		weapon_trigger_definition);

	if (trigger_definition->ejection_port_recovery_time > 0.0f &&
		(TEST_FLAG(trigger_definition->flags, _weapon_trigger_ejection_port_during_chamber_animation_bit) && chamber ||
		!TEST_FLAG(trigger_definition->flags, _weapon_trigger_ejection_port_during_chamber_animation_bit) && !chamber))
	{
		trigger->ejection_port_position = 1.0f;
	}
}

static void weapon_state_key_frame(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	switch (weapon->weapon.state)
	{
	case _weapon_state_primary_chamber:
		weapon_trigger_start_ejection_port(weapon_index, _weapon_trigger_primary, true);
		break;

	case _weapon_state_secondary_chamber:
		weapon_trigger_start_ejection_port(weapon_index, _weapon_trigger_secondary, true);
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
	}

	return interruptable;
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

static bool weapon_set_state(long weapon_index, long new_state, bool immediate)
{
	bool state_set = false;
	weapon_datum *weapon = weapon_get(weapon_index);

	if (weapon && (immediate || weapon_state_interruptable(weapon->weapon.state, new_state)))
	{
		bool notify_unit = true;

		if (weapon->object.animation.valid_graph())
		{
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
				notify_unit = false;
				animation_identifier = _string_id_reload_1;
				break;
			case _weapon_state_secondary_reload:
				notify_unit = false;
				animation_identifier = _string_id_reload_1;
				break;
			case _weapon_state_primary_charged:
				animation_identifier = _string_id_charged_2;
				break;
			case _weapon_state_secondary_charged:
				animation_identifier = _string_id_charged_2;
				break;
			case _weapon_state_ready:
				notify_unit = false;
				animation_identifier = _string_id_ready;
				break;
			case _weapon_state_put_away:
				notify_unit = false;
				animation_identifier = _string_id_put_away;
				break;
			default:
				match_unreachable(THIS_FILE, 3067);
				break;
			}

			if (animation_identifier != _string_id_invalid)
			{
				if (weapon->object.animation.set_goal_state(animation_identifier, true))
				{
					weapon->object.animation.jump_to_goal();
					weapon->object.animation.next_impulse(NULL, _string_id_default, NULL);
				}

				weapon->object.animation.set_frame_time(0.0f);
				weapon->weapon.state = new_state;
			}
		}

		if (notify_unit)
		{
			long owner_object_index = weapon_get_owner_object_index(weapon_index);

			if (unit_try_and_get(owner_object_index))
			{
				unit_handle_weapon_state_change(owner_object_index, new_state);
			}
		}

		state_set = true;
	}

	return state_set;
}

void weapon_set_total_rounds(long weapon_index, short *rounds_array)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_assert(THIS_FILE, 3109, rounds_array);

	for (short magazine_index = 0; magazine_index < weapon_definition->weapon.magazines.count; magazine_index++)
	{
		weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.magazines,
			magazine_index,
			weapon_magazine_definition);

		magazine->rounds_total = MIN(magazine_definition->rounds_total_maximum, rounds_array[magazine_index]);
		magazine->rounds_loaded = MIN(magazine->rounds_loaded, magazine->rounds_total);
	}
}

void weapon_set_current_amount(long weapon_index, real current_amount)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	bool age_based_weapon = false;

	if (weapon_definition->weapon.magazines.count == 0)
	{
		age_based_weapon = true;
	}
	else
	{
		for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
		{
			weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(
				&weapon_definition->weapon.triggers,
				trigger_index,
				weapon_trigger_definition);

			if (trigger_definition->age_generated_per_round > 0.0f)
			{
				age_based_weapon = true;
				break;
			}
		}
	}

	current_amount = PIN(current_amount, 0.0f, 1.0f);

	if (age_based_weapon)
	{
		weapon->weapon.age = 1.0f - current_amount;
	}
	else if (weapon_definition->weapon.magazines.count > 0)
	{
		weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
			&weapon_definition->weapon.magazines,
			0,
			weapon_magazine_definition);
		weapon_magazine *magazine = weapon_magazine_get(weapon, _weapon_magazine_primary);
		short rounds_loaded = real_to_long_round(magazine_definition->rounds_loaded_maximum * current_amount);

		magazine->rounds_total += rounds_loaded - magazine->rounds_loaded;
		magazine->rounds_loaded = rounds_loaded;
	}
}
