#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\items\\weapons.cpp"

enum
{
	/* everything but the user's busy flag */
	k_weapon_control_waking_flags = MASK(k_weapon_control_flags_count) & ~FLAG(_weapon_control_user_busy_bit)
};

static real const k_weapon_locking_time = 0.5f;

/* ---------- prototypes */

bool weapon_owner_submit_reload_action(long weapon_index, short magazine_index);
string_id weapon_barrel_get_marker_name(long weapon_index, long barrel_index);
void weapon_age(long weapon_index, real delta_age);
#ifdef DEBUG
weapon_barrel *weapon_barrel_get(weapon_datum *weapon, short barrel_index);
weapon_trigger *weapon_trigger_get(weapon_datum *weapon, short trigger_index);
weapon_magazine *weapon_magazine_get(weapon_datum *weapon, short magazine_index);
#else
#define weapon_barrel_get(w, barrel_index) (&(w)->weapon.barrels[barrel_index])
#define weapon_trigger_get(w, trigger_index) (&(w)->weapon.triggers[trigger_index])
#define weapon_magazine_get(w, magazine_index) (&(w)->weapon.magazines[magazine_index])
#endif
long weapon_get_effect_object_index(long weapon_index);
long weapon_get_projectile_owner_unit_index(long weapon_index);
real weapon_trigger_get_charged_fraction(long weapon_index, short trigger_index);
bool weapon_magazine_start_or_continue_reload(long weapon_index, short magazine_index);
void weapon_magazine_update_reload(long weapon_index, short magazine_index);
void weapon_magazine_finish_reload(long weapon_index, short magazine_index, bool interrupted);
static bool weapon_magazine_is_reloading(long weapon_index, short magazine_index);
void weapon_barrel_clear_empty_click_bit(long weapon_index, short barrel_index);
long weapon_effect_new(long weapon_index, long effect_index, long effect_definition_index, real effect_scale, real effect_error);
void weapon_trigger_recover(long weapon_index, short trigger_index, bool clear_firing_flags);
static void weapon_trigger_idle(long weapon_index, short trigger_index);
void weapon_trigger_begin_tracking(long weapon_index, short trigger_index);
void weapon_trigger_begin_safe_tracking(long weapon_index, short trigger_index);
void weapon_trigger_begin_locked(long weapon_index, short trigger_index);
void weapon_trigger_begin_locking(long weapon_index, short trigger_index);
void weapon_trigger_begin_charging(long weapon_index, short trigger_index);
void weapon_barrel_idle(long weapon_index, short barrel_index);
void weapon_detonate(long weapon_index);
static void weapon_trigger_change_state(long weapon_index, short trigger_index, short new_state, short new_state_timer);
void weapon_reset(long weapon_index);
void weapon_barrel_start_ejection_port(long weapon_index, short barrel_index, bool chamber);
bool weapon_set_state(long weapon_index, long new_state, bool immediate);
static bool weapon_state_interruptable(long old_state, long new_state);
void weapon_magazine_set_state(long weapon_index, short magazine_index, short magazine_state);
static e_unit_messages weapon_magazine_get_reload_unit_message(long weapon_index, short magazine_state, bool magazine_empty);
static void weapon_reset_first_person_emulation(long weapon_index);
bool weapon_has_infinite_ammo(long weapon_index);
bool weapon_owner_autoaimed_on_lockable_target(long owner_unit_index, long *lockable_object_index, char *lockable_model_target_index);
__declspec(noinline) bool weapon_is_charged_plasma_pistol(long weapon_index, bool ignore_state);

/* ---------- globals */

static profile_section weapon_update_section = { "weapon_update", NONE, true };

/* ---------- code */

bool weapon_new(long weapon_index, object_placement_data *data, bool *out_of_memory)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 292, weapon_definition);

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

bool weapon_owner_submit_reload_action(long weapon_index, short magazine_index)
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

string_id weapon_get_label(long weapon_index)
{
	string_id label = _string_id_invalid;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 2120, weapon_definition);

		label = weapon_definition->weapon.weapon_name;
	}

	return label;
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
		weapon->weapon.state_timer = weapon_get_deterministic_first_person_animation_duration_ticks(weapon_index, _string_id_ready, _first_person_animation_time_interruptable);
	}
}

void weapon_unready(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	weapon->weapon.control_flags.clear();
	weapon_reset(weapon_index);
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

void weapon_owner_update(long weapon_index, c_weapon_control_flags control_flags, real primary_trigger)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2449, weapon_definition);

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

	match_assert_valid_real(THIS_FILE, 2493, weapon->weapon.primary_trigger);
}

bool weapon_reloading(long weapon_index, long magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2628, weapon_definition);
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

	if (barrel_index >= 0 && barrel_index < match_assert_return(THIS_FILE, 2901, weapon_definition)->weapon.barrels.count)
	{
		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2655, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);

		if (barrel_definition->projectile.index != NONE)
		{
			match_assert_valid_real_point3d(THIS_FILE, 2909, origin);
			match_assert_valid_real_point3d(THIS_FILE, 2910, target_point);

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
		match_assert_valid_real_normal3d(THIS_FILE, 2945, result_aim_vector);
	}

	return success;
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

bool weapon_can_zoom(long weapon_index)
{
	return weapon_rotate_zoom_level(weapon_index, NONE) != NONE;
}

bool weapon_is_zoomable(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3054, weapon_definition);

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

	if (zoom_level >= 0 && zoom_level < match_assert_return(THIS_FILE, 3094, weapon_definition)->weapon.zoom_level_count)
	{
		real exponent = weapon_definition->weapon.zoom_level_count > 1 ? (real)zoom_level / (real)(weapon_definition->weapon.zoom_level_count - 1) : 0.0f;
		real minimum = weapon_definition->weapon.zoom_magnification_minimum > 0.0f ? weapon_definition->weapon.zoom_magnification_minimum : 1.0f;
		real maximum = weapon_definition->weapon.zoom_magnification_maximum > 0.0f ? weapon_definition->weapon.zoom_magnification_maximum : 1.0f;

		magnification = power(maximum / minimum, exponent) * minimum;
		match_assert_valid_real(THIS_FILE, 3102, magnification);
		match_assert(THIS_FILE, 3103, magnification>0.0f);
	}

	return magnification;
}

bool weapon_must_be_readied(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3167, weapon_definition);

	return weapon_definition->weapon.flags.test(_weapon_must_be_readied_bit);
}

bool weapon_counts_towards_inventory_limit(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3177, weapon_definition);

	return !weapon_definition->weapon.flags.test(_weapon_doesnt_count_toward_maximum_bit);
}

short weapon_get_multiplayer_type(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3187, weapon_definition);

	return weapon_definition->weapon.multiplayer_weapon_type;
}

bool weapon_is_melee_only(long weapon_index)
{
	bool melee_only = false;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 3211, weapon_definition);

		melee_only = weapon_definition->weapon.flags.test(_weapon_melee_only_bit);
	}

	return melee_only;
}

bool weapon_reload(long weapon_index, long magazine_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3327, weapon_definition);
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
	match_assert(THIS_FILE, 3377, weapon_definition);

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
	match_assert(THIS_FILE, 3417, weapon_definition);
	bool can_be_dual_wielded = weapon_definition->weapon.flags.test(_weapon_can_be_dual_wielded_bit)
		|| weapon_definition->weapon.flags.test(_weapon_can_only_be_dual_wielded_bit);

	return can_be_dual_wielded;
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
		match_assert(THIS_FILE, 3476, weapon_definition);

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
	match_assert(THIS_FILE, 3533, weapon_definition);

	match_assert(THIS_FILE, 3537, rounds_array);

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

bool weapon_get_trigger_position(long weapon_index, short barrel_index, real_point3d *gun_position)
{
	bool result = false;
	long weapon_object_index = weapon_get_effect_object_index(weapon_index);
	object_marker markers[MAXIMUM_MARKERS_PER_OBJECT];
	short marker_count;
	string_id barrel_marker_name = weapon_barrel_get_marker_name(weapon_index, barrel_index);

	match_assert(THIS_FILE, 3751, (barrel_index >= 0) && (barrel_index < k_weapon_barrel_count));
	match_assert(THIS_FILE, 3752, gun_position);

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
	match_assert(THIS_FILE, 3779, weapon_index!=NONE);

	weapon_datum *weapon = weapon_get(weapon_index);

	return weapon->weapon.state_timer <= 0;
}

void weapon_report_kill(long weapon_index, long object_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3791, weapon_definition);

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

#ifdef DEBUG
weapon_barrel *weapon_barrel_get(weapon_datum *weapon, short barrel_index)
{
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_vassert(THIS_FILE, 3911, barrel_index>=0 && barrel_index<match_assert_return(THIS_FILE, 3911, weapon_definition)->weapon.barrels.count,
		"barrel_index>=0 && barrel_index<assert_return(weapon_definition)->weapon.barrels.count");

	return &weapon->weapon.barrels[barrel_index];
}

weapon_trigger *weapon_trigger_get(weapon_datum *weapon, short trigger_index)
{
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_vassert(THIS_FILE, 3922, trigger_index>=0 && trigger_index<match_assert_return(THIS_FILE, 3922, weapon_definition)->weapon.triggers.count,
		"trigger_index>=0 && trigger_index<assert_return(weapon_definition)->weapon.triggers.count");

	return &weapon->weapon.triggers[trigger_index];
}

weapon_magazine *weapon_magazine_get(weapon_datum *weapon, short magazine_index)
{
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_vassert(THIS_FILE, 3933, magazine_index>=0 && magazine_index<match_assert_return(THIS_FILE, 3933, weapon_definition)->weapon.magazines.count,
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

long weapon_get_effect_object_index(long weapon_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	struct weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);
	long effect_object_index = weapon_index;

	if ((object_is_hidden_non_recursive(weapon_index) || match_assert_return(THIS_FILE, 3974, weapon_definition)->object.model.index == NONE)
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

		match_assert(THIS_FILE, 4018, owner_unit_inventory_index!=NONE);
	}

	return owner_unit_inventory_index;
}

long weapon_get_projectile_owner_unit_index(long weapon_index)
{
	weapon_datum const *weapon = weapon_get(weapon_index);
	long owner_unit_index = NONE;

	if (weapon->object.parent_object_index != NONE)
	{
		unit_datum const *parent_unit = unit_try_and_get(weapon->object.parent_object_index);

		if (parent_unit)
		{
			struct unit_definition const *parent_unit_def = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 4038, parent_unit_def);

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

real weapon_trigger_get_charged_fraction(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 4074, weapon_definition);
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

		if (trigger_index >= 0 && trigger_index < match_assert_return(THIS_FILE, 4804, weapon_definition)->weapon.triggers.count)
		{
			weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

			SET_BIT(trigger->flags, _weapon_trigger_held_from_script_bit, hold);
			object_wake(weapon_index);
		}
	}
}

void weapon_magazine_finish_reload(long weapon_index, short magazine_index, bool interrupted)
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

static void weapon_trigger_idle(long weapon_index, short trigger_index)
{
	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_idle, 0);
}

void weapon_barrel_clear_empty_click_bit(long weapon_index, short barrel_index)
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

long weapon_effect_new(long weapon_index, long effect_index, long effect_definition_index, real effect_scale, real effect_error)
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
			match_halt(THIS_FILE, 5627);
		}
	}

	return result_index;
}

void weapon_trigger_recover(long weapon_index, short trigger_index, bool clear_firing_flags)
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

void weapon_trigger_begin_tracking(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_tracking, 0);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

void weapon_trigger_begin_safe_tracking(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_safe_tracking, 0);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

void weapon_trigger_begin_locked(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long locked_ticks = game_tick_rate();

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_locked, (short)locked_ticks);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

void weapon_trigger_begin_locking(long weapon_index, short trigger_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	long locking_ticks = game_seconds_to_ticks_round(k_weapon_locking_time);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_locking, (short)locking_ticks);

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

void weapon_trigger_begin_charging(long weapon_index, short trigger_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5774, weapon_definition)->weapon.triggers, trigger_index, weapon_trigger_definition);
	weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	match_assert(THIS_FILE, 5778, trigger_definition);

	trigger->charging_effect_index = weapon_effect_new(weapon_index, NONE, trigger_definition->charging.charging_effect.index, 0.0f, 0.0f);
	damage_effect_new_on_object(weapon_index, trigger_definition->charging.charging_damage_effect.index);
	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_state_charging, (short)game_seconds_to_ticks_round(trigger_definition->charging.charging_time));

	if (owner_unit_index != NONE)
	{
		unit_unzoom(owner_unit_index, true);
	}
}

void weapon_detonate(long weapon_index)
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

	match_assert(THIS_FILE, 5988, trigger_index>=0 && trigger_index<k_triggers_per_weapon_datum);
	match_assert(THIS_FILE, 5321, new_state>=0 && new_state<k_trigger_state_count);

	weapon->weapon.triggers[trigger_index].state = (char)new_state;
	weapon->weapon.triggers[trigger_index].state_timer = new_state_timer;
}

void weapon_reset(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 6002, weapon_definition);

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

void weapon_barrel_start_ejection_port(long weapon_index, short barrel_index, bool chamber)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
	weapon_barrel_definition const *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6828, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	match_assert(THIS_FILE, 6830, barrel_definition);

	if (barrel_definition->ejection_port_recovery_time > 0.0f
		&& ((barrel_definition->flags.test(_weapon_barrel_ejection_port_during_chamber_animation_bit) && chamber)
			|| (!barrel_definition->flags.test(_weapon_barrel_ejection_port_during_chamber_animation_bit) && !chamber)))
	{
		barrel->ejection_port_position = 1.0f;
	}
}

bool weapon_set_state(long weapon_index, long new_state, bool immediate)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool success = false;

	object_wake(weapon_index);

	if (immediate || weapon_state_interruptable(weapon->weapon.state, new_state))
	{
		if (object_has_animation_manager(weapon_index))
		{
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(weapon_index, weapon, &match_assert_return(THIS_FILE, 6973, weapon)->object.animation_manager);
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
				match_unreachable(THIS_FILE, 6989);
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

void weapon_magazine_set_state(long weapon_index, short magazine_index, short magazine_state)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7061, weapon_definition)->weapon.magazines, magazine_index, weapon_magazine_definition);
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
		match_assert(THIS_FILE, 7076, magazine_definition);
		state_timer = (short)game_seconds_to_ticks_round(magazine_definition->chamber_time);
		break;
	case _magazine_reloading_single:
	case _magazine_reloading_continuous_starting:
	case _magazine_reloading_continuous_underway:
	case _magazine_reloading_continuous_ending:
		unit_message = weapon_magazine_get_reload_unit_message(weapon_index, magazine_state, magazine_empty);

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
	default:
		match_unreachable(THIS_FILE, 7112);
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
		match_unreachable(THIS_FILE, 7159);
		break;
	}

	return unit_message;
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
	match_assert(THIS_FILE, 7239, key_event);
	match_assert(THIS_FILE, 7240, user_param!= NONE);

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

void weapon_send_message_to_unit(long weapon_index, e_unit_messages unit_message);

__declspec(noinline) bool weapon_owner_autoaimed_on_lockable_target(long owner_unit_index, long *lockable_object_index, char *lockable_model_target_index)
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
			match_assert(THIS_FILE, 7404, object_definition);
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
			match_assert(THIS_FILE, 7473, object_def);

			if (FLAG(targeted_object->object.object_identifier.get_type()) & _object_mask_biped)
			{
				biped_definition *biped_def = (biped_definition *)object_def;
				match_assert(THIS_FILE, 7479, biped_def);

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

bool weapon_is_charged_plasma_pistol(long weapon_index, bool ignore_state)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	bool charged_plasma_pistol = false;
	match_assert(THIS_FILE, 7518, weapon_definition);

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

bool weapon_is_tracking(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3114, weapon_definition);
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
	match_assert(THIS_FILE, 3143, weapon_definition);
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

bool weapon_prevents_melee_attack(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3197, weapon_definition);

	return weapon_definition->weapon.flags.test(_weapon_prevents_melee_attack_bit);
}

bool weapon_melee_attacks_with_primary_trigger(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3224, weapon_definition);

	return weapon_definition->weapon.flags.test(_weapon_melee_attacks_with_primary_trigger_bit);
}

bool weapon_prevents_sprinting(long weapon_index)
{
	bool prevents_sprinting = false;

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 3238, weapon_definition);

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
		match_assert(THIS_FILE, 3255, weapon_definition);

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
		match_assert(THIS_FILE, 3278, weapon_definition);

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
		match_assert(THIS_FILE, 3301, weapon_definition);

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

bool weapon_can_only_be_dual_wielded(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3431, weapon_definition);
	bool can_only_be_dual_wielded = weapon_definition->weapon.flags.test(_weapon_can_only_be_dual_wielded_bit);

	return can_only_be_dual_wielded;
}

bool weapon_is_age_based(long weapon_index)
{
	bool age_based_weapon = false;

	match_assert(THIS_FILE, 3840, weapon_index != NONE);

	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 3844, weapon_definition);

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

long game_tick_rate_scalar(void);
__declspec(noinline) void weapon_barrel_recover(long weapon_index, short barrel_index, bool soft_recovery);

bool weapon_handle_potential_inventory_item(long weapon_index, long item_index, long unit_index, long user_index, short *rounds_picked_up)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	match_assert(THIS_FILE, 2137, weapon_definition);
	item_datum *item = item_get(item_index);
	item_definition *item_definition = item_definition_get(item->definition_index);
	bool item_retains_ammo = false;
	bool item_used = false;
	short magazine_index;

	match_assert(THIS_FILE, 2146, rounds_picked_up);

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

					match_assert(THIS_FILE, 2201, pickup_inventory_rounds+pickup_loaded_rounds==rounds_available);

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
			match_assert(THIS_FILE, 2234, (*rounds_picked_up)==0);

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

			if (FLAG(item_definition->object.type) & _object_mask_weapon)
			{
				if (user_index != NONE && weapon_definition->weapon.pickup_sound.index != NONE)
				{
					unspatialized_impulse_sound_new(weapon_definition->weapon.pickup_sound.index, 1.0f);
				}
			}
			else
			{
				equipment_definition_handle_pickup(item->definition_index);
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

bool weapon_put_away(long weapon_index, bool silent, bool immediate)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	bool put_away = false;

	{
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 2349, weapon_definition);
		long trigger_index;
		long barrel_index;

		for (trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
		{
			weapon_trigger_recover(weapon_index, (short)trigger_index, false);
		}

		for (barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
		{
			weapon_barrel_recover(weapon_index, (short)barrel_index, false);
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

void weapon_barrel_recover(long weapon_index, short barrel_index, bool soft_recovery)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_barrel *barrel = weapon_barrel_get(weapon, barrel_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);
	weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5829, weapon_definition)->weapon.barrels, barrel_index, weapon_barrel_definition);
	match_assert(THIS_FILE, 5830, barrel_definition);
	real total_recovery_ticks_real = game_seconds_to_ticks_real(barrel_definition->fire_recovery_time);
	real minimum_recovery_ticks = (real)game_tick_rate_scalar();
	total_recovery_ticks_real = MAX(total_recovery_ticks_real, minimum_recovery_ticks);
	real locked_recovery_ticks_real = (1.0f - barrel_definition->soft_recovery_fraction) * total_recovery_ticks_real;
	long locked_recovery_ticks = (long)floorf(locked_recovery_ticks_real);
	real leftover_recovery_ticks = total_recovery_ticks_real - (long)floorf(total_recovery_ticks_real);

	barrel->recovery_overflow += leftover_recovery_ticks;

	if (barrel->recovery_overflow >= 1.0f)
	{
		real extra_recovery_ticks_real = floorf(barrel->recovery_overflow);

		barrel->recovery_overflow -= extra_recovery_ticks_real;
		locked_recovery_ticks += (long)extra_recovery_ticks_real;
	}

	long minimum_ticks = game_tick_rate_scalar();
	barrel->state = soft_recovery ? _barrel_state_recovering : _barrel_state_locked_recovering;
	barrel->state_timer = (short)MAX(minimum_ticks, locked_recovery_ticks);
	barrel->unknown2f = 0;
	barrel->firing_idle_ticks = 127;
}

bool player_has_bottomless_clip(long player_index);
bool unit_has_infinite_ammo_modifier(long unit_index);

__declspec(noinline) bool weapon_has_bottomless_clip(long weapon_index)
{
	bool result = false;
	if (cheat.bottomless_clip)
	{
		result = true;
	}
	else
	{
		long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
		if (owner_unit_index != NONE)
		{
			unit_datum *unit = unit_get(owner_unit_index);
			if (unit->unit.player_index != NONE)
			{
				if (player_has_bottomless_clip(unit->unit.player_index))
				{
					result = true;
				}
			}
		}
	}
	return result;
}

static bool weapon_owner_has_infinite_ammo(long weapon_index)
{
	long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
	if (owner_unit_index != NONE)
	{
		unit_datum *unit = unit_get(owner_unit_index);
		if (unit->unit.player_index != NONE)
		{
			return game_engine_player_has_infinite_ammo(unit->unit.player_index);
		}
	}
	return false;
}

bool weapon_has_infinite_ammo(long weapon_index)
{
	bool result = false;
	if (cheat.infinite_ammo || ice_cream_flavor_available(15))
	{
		result = true;
	}
	if (!result && game_is_multiplayer() && weapon_owner_has_infinite_ammo(weapon_index))
	{
		result = true;
	}
	if (!result && ice_cream_flavor_available(30))
	{
		if (unit_has_infinite_ammo_modifier(weapon_get_owner_unit_index(weapon_index)))
		{
			result = true;
		}
	}
	return result;
}

#undef memset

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

void weapon_build_weapon_interface_state(long weapon_index, weapon_interface_state *state)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	memset(state, 0, sizeof(*state));

	state->heat = weapon->weapon.heat;
	state->age = weapon_has_bottomless_clip(weapon_index) || weapon_has_infinite_ammo(weapon_index) ? 0.0f : weapon_get(weapon_index)->weapon.age;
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

								if (1 == object_get_markers_by_string_id(weapon->weapon.tracked_object_index, target->marker_name, &marker, 1))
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

	if (weapon_has_infinite_ammo(weapon_index))
	{
		state->infinite_ammo = true;
	}
}
