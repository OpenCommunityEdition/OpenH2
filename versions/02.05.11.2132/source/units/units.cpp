/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "animations/animation_graph_definitions.h"
#include "animations/animation_navigator.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "devices/device_machines.h"
#include "effects/effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "interface/terminal.h"
#include "items/equipment.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_resistances.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics_definitions.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\units\\units.cpp"

#define MAXIMUM_RUN_BLINDLY_ANGLE DEGREES_TO_RADIANS(45.0f)
#define MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY DEGREES_TO_RADIANS(12.0f)
#define MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION (MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY / 10.0f)
#define RUN_BLINDLY_BOUNDS_FRACTION 0.3f

enum
{
	_unit_animation_result_none = 0,
	_unit_animation_result_jump,
	NUMBER_OF_UNIT_ANIMATION_RESULTS
};

/* seat_desire_type of vehicle_scripting_find_available_seats */
enum
{
	_vehicle_seat_desire_any_non_driver = 0,
	_vehicle_seat_desire_gunner,
	_vehicle_seat_desire_passenger,
	_vehicle_seat_desire_driver,
	_vehicle_seat_desire_any,
	NUMBER_OF_VEHICLE_SEAT_DESIRE_TYPES
};

/* _unit_datum.melee_attack_state */
enum
{
	_unit_melee_attack_state_none = 0,
	_unit_melee_attack_state_single,
	_unit_melee_attack_state_continuous = 4
};

/* ---------- macros */

#define DEGREES_TO_RADIANS(angle) ((real)((angle) * 3.14159265358979323846 / 180.0f))

/* ---------- types */

struct s_unit_globals
{
	short next_timer;
	short highest_timer;
	bool used_time;
	char pad[3];
};

struct euler_axis_plan
{
	bool stopped;
	real initial_p;
	real initial_v;
	real accel_a;
	real accel_t;
	real coast_t;
	real decel_a;
	real decel_t;
};

/* ---------- prototypes */

static void unit_verify_vectors(long unit_index, char const *debugstring);
static bool unit_vectors_are_valid(long unit_index);
static bool unit_should_clip_to_aiming_bounds(long unit_index);
static bool unit_in_third_person_seat(long unit_index);
static void unit_euler_axis_buildplan(real current_location, real current_velocity, real velocity_limit, real acceleration_limit, euler_axis_plan *plan);
static void unit_euler_axis_couple(euler_axis_plan *plan1, euler_axis_plan *plan2, real velocity_limit, real acceleration_limit);
static bool unit_test_seat(long unit_index, string_id mode_name);
static bool unit_integrated_night_vision_is_active(long unit_index);
static void unit_animation_ping_or_kill(long unit_index, bool died, bool feign_death, bool died_flying, bool ignore_hard_pings, bool force_hard_pings, real angle, short damage_part, real_vector2d *alignment_vector);
static void unit_set_ping_or_kill_impulse(long unit_index, string_id mode_name, long damage_type, long damage_direction, long damage_part);
static string_id unit_get_seat_label(long unit_index);
static void unit_add_initial_weapons(long unit_index);
static long unit_create_starting_weapon(long unit_index, starting_weapon_info const *weapon_info);
static short unit_first_free_weapon_index(long unit_index);
static void unit_seat_update(long object_index);
static short unit_animation_update(long unit_index, c_animation2_impulse_navigator *impulse_navigator);
static void unit_refresh_illumination(long unit_index);
static long unit_get_weapon(unit_datum *unit, short index);
static void unit_drop_grenades(long unit_index);
static void unit_drop_inventory_weapons(long unit_index);
static void unit_melee_sound(long unit_index, long damage_definition_index, s_global_material_index material_index);
static void unit_cause_continuous_melee_damage(long unit_index);
static void unit_align_facing(long unit_index, real_vector2d const *alignment_vector);
static void unit_running_blind(long unit_index, real_vector3d *run_vector);
static bool unit_euler_axis_doplan(euler_axis_plan *plan, real delta_t, real current_location, real *out_location, real current_velocity, real *out_velocity);

/* ---------- globals */

short magic_base_animation_seat_index = NONE;

bool debug_objects_unit_state;
bool debug_objects_unit_firing;
bool debug_objects_unit_mouth_apeture;
bool debug_objects_unit_seats;
bool debug_objects_unit_vectors;
bool debug_player_melee_attack;
bool stun_enable;
bool debug_damage_taken;
bool debug_unit_illumination;
bool debug_unit_animations;
bool debug_unit_all_animations;

static s_unit_globals *unit_globals;

/* ---------- public code */

void units_initialize(void)
{
	unit_globals = (s_unit_globals *)game_state_malloc("unit globals", NULL, sizeof(*unit_globals));
	match_assert(THIS_FILE, 278, unit_globals);
}

void units_initialize_for_new_map(void)
{
	csmemset(unit_globals, 0, sizeof(unit_globals));
}

void units_dispose_from_old_map(void)
{
}

void units_dispose(void)
{
}

void unit_place(long unit_index, s_scenario_unit_datum *scenario_unit)
{
	unit_datum *unit = unit_get(unit_index);

	if (scenario_unit->body_vitality > 0.0f)
	{
		unit->object.body_vitality = scenario_unit->body_vitality;
	}

	if (TEST_BIT(scenario_unit->flags, _scenario_unit_dead_bit))
	{
		unit_animation_ping_or_kill(unit_index, true, false, false, false, false, 0.0f, NONE, NULL);

		if (unit->object.animation.valid() && unit->object.animation.get_state_name() == _string_id_landing_dead)
		{
			animation const *animation;

			unit_delete_all_weapons(unit_index);
			csmemset(unit->unit.grenade_counts, 0, sizeof(unit->unit.grenade_counts));

			if (unit->unit.equipment_object_index != NONE)
			{
				object_delete(unit->unit.equipment_object_index);
				unit->unit.equipment_object_index = NONE;
			}

			animation = unit->object.animation.get_animation();
			unit->object.animation.set_frame_time(FLOOR(animation->frame_count - 4, 0));
			SET_FLAG(unit->unit.flags, _unit_placed_here_dead_bit, true);
			SET_FLAG(unit->object.flags, _object_cannot_be_garbage_bit, true);
			SET_FLAG(unit->object.damage_flags, _object_dead_bit, true);
			unit->unit.time_of_death = game_time_get();
			unit->object.body_vitality = 0.0f;
			unit->object.shield_vitality = 0.0f;
			object_deplete_shield(unit_index);
			object_compute_node_matrices_recursive(unit_index);
		}
	}
}

bool unit_new(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	bool success = false;

	if (unit_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(unit_definition->object.model.index);

		if (model_definition->animation_graph.index != NONE)
		{
			success = true;
		}
	}

	if (success)
	{
		unit->unit.equipment_object_index = NONE;
		csmemset(unit->unit.weapon_object_indices, NONE, sizeof(unit->unit.weapon_object_indices));
		unit->unit.current_weapon_index = NONE;
		unit->unit.desired_weapon_index = NONE;
		unit->unit.current_grenade_index = NONE;
		unit->unit.desired_grenade_index = NONE;
		unit->unit.current_zoom_level = NONE;
		unit->unit.desired_zoom_level = NONE;
		unit->unit.player_index = NONE;
		unit->unit.actor_index = NONE;
		unit->unit.swarm_actor_index = NONE;
		unit->unit.swarm_next_unit_index = NONE;
		unit->unit.swarm_prev_unit_index = NONE;
		unit->unit.parent_seat_index = NONE;
		unit->unit.driver_object_index = NONE;
		unit->unit.gunner_object_index = NONE;
		unit->unit.animation.flags = 0;
		unit->unit.animation.desired_seat = _string_id_stand;
		unit->unit.animation.weapon.reset();
		unit->unit.animation.action.reset();
		unit->unit.animation.aiming_screen.reset();
		unit->unit.animation.emotion.reset();
		unit->unit.animation.overlay_action.reset();
		unit->unit.animation.last_ping_animation_index = NONE;
		unit->unit.animation.emotion.set_frame_time(-1.0f);
		unit->unit.magic_seat_index = NONE;
		unit->unit.animation.looking_screen.reset();
		unit->unit.animation.soft_ping.reset();
		unit_animation_reset_aiming_screen(unit_index);
		unit_animation_reset_looking_screen(unit_index);
		unit->unit.animation.aiming_with_euler_screen = false;
		csmemset(&unit->unit.animation.aiming_screen_bounds, 0, sizeof(unit->unit.animation.aiming_screen_bounds));
		unit->unit.animation.looking_with_euler_screen = false;
		csmemset(&unit->unit.animation.looking_screen_bounds, 0, sizeof(unit->unit.animation.looking_screen_bounds));
		match_assert_valid_real_normal3d(THIS_FILE, 421, &unit->object.forward);
		unit->unit.looking_vector = unit->object.forward;
		unit->unit.desired_looking_vector = unit->unit.looking_vector;
		unit->unit.aiming_vector = unit->object.forward;
		unit->unit.desired_aiming_vector = unit->unit.aiming_vector;
		unit->unit.desired_facing_vector = unit->object.forward;
		unit->unit.persistent_control_timer = 0;
		unit->unit.dialogue_index = NONE;
		SET_FLAG(unit->unit.flags, _unit_must_set_up_dialogue_bit, true);
		csmemset(&unit->unit.speech, 0, sizeof(unit->unit.speech));
		unit->unit.speech.last_speech_finished_time = NONE;
		unit_dialogue_determine_variant(unit_index);
		csmemset(unit->unit.attackers, NONE, sizeof(unit->unit.attackers));
		unit->unit.last_damage_category = 0;
		unit->unit.delayed_damage_timer = 0;
		unit->unit.delayed_damage_peak = 0.0f;
		unit->unit.delayed_damage_attacker_object_index = NONE;
		unit->unit.time_of_death = NONE;
		unit->unit.fake_encounter_index = NONE;
		unit->unit.fake_squad_index = NONE;
		unit->unit.integrated_light_battery = 1.0f;
		unit->unit.flaming_death_delay = 0;
		unit->unit.flaming_death_attacker_object_index = NONE;
		unit->unit.killing_spree_count = 0;
		unit->unit.killing_spree_last_time = NONE;

		if (unit_definition->unit.grenade_type >= 0 &&
			unit_definition->unit.grenade_type < NUMBER_OF_UNIT_GRENADE_TYPES &&
			unit_definition->unit.grenade_count >= 0)
		{
			unit->unit.grenade_counts[unit_definition->unit.grenade_type] = (char)unit_definition->unit.grenade_count;
		}

		SET_FLAG(unit->object.flags, _object_static_lighting_recompute_bit, true);

		if (unit_definition->unit.feign_death_threshold > 0.0f &&
			unit_definition->unit.feign_death_time > 0.0f &&
			unit_definition->unit.feign_death_chance > 0.0f)
		{
			bool feign_death_allowed = _real_random(get_global_random_seed_address(), THIS_FILE, 468) < unit_definition->unit.feign_death_chance;

			SET_FLAG(unit->unit.flags, _unit_feign_death_allowed_bit, feign_death_allowed);
		}

		if (game_is_campaign() &&
			(unit->object.owner_team_index == 0 || unit->object.owner_team_index == NONE))
		{
			unit->object.owner_team_index = unit_definition->unit.default_team;
		}

		if (unit->object.animation.valid_graph() || unit_animation_set_seat(unit_index, _string_id_stand, true))
		{
			short seat_index;
			bool has_mounted_weapons;

			unit_add_initial_weapons(unit_index);

			has_mounted_weapons = false;

			for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
			{
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);

				if (seat->built_in_actor_reference.index != NONE)
				{
					has_mounted_weapons = true;
					break;
				}
			}

			if (has_mounted_weapons)
			{
				ai_create_mounted_weapons_for_unit(unit_index);
			}
		}
		else
		{
			char seat_name[128];

			string_id_get_string(_string_id_stand, seat_name);
			error(_error_silent, "unit '%s' has no animation seat '%s' and cannot be created", tag_get_name(unit->definition_index), seat_name);
		}
	}
	else
	{
		error(_error_silent, "unit '%s' has no animation graph and cannot be created", tag_get_name(unit->definition_index));
		success = false;
	}

	return success;
}

void unit_kill(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_bit, true);
	}
}

void unit_kill_silent(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_silent_bit, true);
	}
}

void unit_kill_no_statistics(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_no_statistics_bit, true);
}

void unit_delete(long unit_index)
{
}

void units_update(void)
{
	unit_globals->next_timer = unit_globals->highest_timer;
	unit_globals->highest_timer = 0;
	unit_globals->used_time = 0;
}

bool unit_update(long unit_index)
{
	static profile_section profile_section_unit_update = { "unit_update", NONE, true };

	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	bool update_time = false;
	bool jetpacking = false;
	bool toggle_integrated_light = false;
	bool allow_integrated_lights = game_engine_allow_integrated_lights(unit_index);

	profile_enter(profile_section_unit_update);

	unit_verify_vectors(unit_index, "unit-update-begin");

	unit->unit.timer += 1;

	if (!unit_globals->used_time && unit->unit.timer > unit_globals->next_timer)
	{
		update_time = true;
		unit_globals->used_time = true;
		unit->unit.timer = 0;
	}
	else
	{
		unit_globals->highest_timer = MAX(unit_globals->highest_timer, unit->unit.timer);
	}

	if (TEST_FLAG(unit->unit.flags, _unit_running_blindly_bit))
	{
		unit_running_blind(unit_index, &unit->unit.desired_facing_vector);
		unit->unit.desired_aiming_vector = unit->unit.desired_facing_vector;
		unit->unit.desired_looking_vector = unit->unit.desired_facing_vector;
		unit->unit.throttle = *global_forward3d;
		unit->unit.control_flags = 0;
	}
	else if (!TEST_FLAG(unit->unit.flags, _unit_actively_controlled_bit))
	{
		unit->unit.desired_looking_vector = unit->object.forward;
		unit->unit.desired_aiming_vector = unit->object.forward;
		unit->unit.desired_facing_vector = unit->object.forward;
		unit->unit.throttle = *global_zero_vector3d;
		unit->unit.control_flags = 0;
	}

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_simple_creature_bit))
	{
		bool has_driver = false;
		bool possessed_by_recording = TEST_FLAG(unit->unit.flags, _unit_possessed_by_recording_bit);

		if (unit->unit.persistent_control_timer > 0)
		{
			unit->unit.control_flags |= unit->unit.persistent_control_flags;

			if (TEST_FLAG(unit->unit.persistent_control_flags, _unit_control_weapon_primary_trigger_bit))
			{
				SET_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit, (unit->unit.persistent_control_timer % 7) == 0);
				unit->unit.primary_trigger = 1.0f;
			}
			else
			{
				unit->unit.primary_trigger = 0.0f;
			}

			unit->unit.persistent_control_timer--;

			if (unit->unit.persistent_control_timer == 0)
			{
				unit->unit.persistent_control_flags = 0;
			}
		}

		if (!possessed_by_recording && unit->unit.driver_object_index != NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			unit_datum *driver_unit = unit_get(unit->unit.driver_object_index);

			unit->object.owner_team_index = driver_unit->object.owner_team_index;
			has_driver = true;

			if (driver_unit->unit.player_index != NONE ||
				driver_unit->object.animation.get_state_name() != _string_id_exit &&
				driver_unit->object.animation.get_state_name() != _string_id_enter)
			{
				match_assert_valid_real_normal3d(THIS_FILE, 808, &driver_unit->unit.desired_facing_vector);
				unit->unit.control_flags |= driver_unit->unit.control_flags & UNIT_CONTROL_DRIVER_MASK;
				unit->unit.desired_facing_vector = driver_unit->unit.desired_facing_vector;
				unit->unit.throttle = driver_unit->unit.throttle;
			}
		}

		if (unit->unit.gunner_object_index != NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			unit_datum *gunner_unit = unit_get(unit->unit.gunner_object_index);

			if (!has_driver)
			{
				unit->object.owner_team_index = gunner_unit->object.owner_team_index;
			}

			if (gunner_unit->unit.player_index != NONE && player_input_enabled() ||
				!possessed_by_recording &&
				gunner_unit->object.animation.get_state_name() != _string_id_exit &&
				gunner_unit->object.animation.get_state_name() != _string_id_enter)
			{
				match_assert_valid_real_normal3d(THIS_FILE, 836, &gunner_unit->unit.desired_aiming_vector);
				unit->unit.desired_aiming_vector = gunner_unit->unit.desired_aiming_vector;
				unit->unit.desired_looking_vector = unit->unit.desired_aiming_vector;
				unit->unit.control_flags |= gunner_unit->unit.control_flags & UNIT_CONTROL_GUNNER_MASK;
				unit->unit.primary_trigger = gunner_unit->unit.primary_trigger;
			}
		}

		if (!possessed_by_recording)
		{
			if (unit->unit.control_flags & UNIT_CONTROL_GUNNER_MASK)
			{
				unit->unit.gunner_inactive_ticks = 0;
			}
			else if (unit->unit.gunner_inactive_ticks < CHAR_MAX)
			{
				unit->unit.gunner_inactive_ticks += 1;
			}
		}

		if (cheat.jetpack && TEST_FLAG(unit->unit.control_flags, _unit_control_cheat_jetpack_bit))
		{
			jetpacking = true;
		}

		if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
		{
			real active_camo_change_this_tick = 1.0f / 120.0f;

			if (game_is_multiplayer() && unit->unit.cause_for_camo_regrowth == cause_for_camo_regrowth_shot_fired)
			{
				long weapon_index = unit_get_current_weapon(unit_index);

				if (weapon_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_index);
					weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

					if (weapon_definition->weapon.active_camo_regrowth_rate != 0.0f)
					{
						active_camo_change_this_tick = weapon_definition->weapon.active_camo_regrowth_rate;
					}
				}
			}

			unit->unit.active_camouflage += active_camo_change_this_tick;

			if (unit->unit.active_camouflage > 1.0f)
			{
				unit->unit.active_camouflage = 1.0f;
				unit->unit.cause_for_camo_regrowth = cause_for_camo_regrowth_default;
			}
		}
		else
		{
			unit->unit.active_camouflage -= 1.0f / 120.0f;

			if (unit->unit.active_camouflage < 0.0f)
			{
				unit->unit.active_camouflage = 0.0f;
			}
		}

		if (TEST_FLAG(unit->unit.flags, _unit_super_camouflaged_bit))
		{
			unit->unit.active_camouflage_super_amount += 1.0f / 90.0f;

			if (unit->unit.active_camouflage_super_amount > 1.0f)
			{
				unit->unit.active_camouflage_super_amount = 1.0f;
			}
		}
		else
		{
			unit->unit.active_camouflage_super_amount -= 1.0f / 90.0f;

			if (unit->unit.active_camouflage_super_amount < 0.0f)
			{
				unit->unit.active_camouflage_super_amount = 0.0f;
			}
		}

		// Update stun timer
		if (unit->unit.body_stun_ticks > 0)
		{
			unit->unit.body_stun_ticks -= 1;

			// Stop stunning when tick timer is done
			if (unit->unit.body_stun_ticks == 0)
			{
				unit->unit.body_stun = 0.0f;
			}
		}

		// Drop weapon when drop delay is done
		if (unit->unit.weapon_drop_delay_ticks > 0)
		{
			unit->unit.weapon_drop_delay_ticks -= 1;

			if (unit->unit.weapon_drop_delay_ticks == 0)
			{
				unit_action_submit(unit_index, _unit_action_weapon_drop);
			}
		}

		// Update feign death timer
		if (unit->unit.feign_death_timer > 0 &&
			TEST_FLAG(unit->object.flags, _object_at_rest_bit))
		{
			unit->unit.feign_death_timer -= 1;

			// Die when the unit has met it's end
			if (unit->unit.feign_death_timer == 0)
			{
				if (unit->object.body_vitality > 0.0f)
				{
					short new_state = TEST_FLAG(unit->unit.animation.flags, _unit_animation_fallen_on_front_bit) ? _string_id_resurrect_front : _string_id_resurrect_back;

					SET_FLAG(unit->object.damage_flags, _object_dead_bit, false);

					unit_set_actively_controlled(unit_index, true);
					unit_animation_set_seat_and_state(unit_index, _string_id_stand, (string_id)new_state, true);

					SET_FLAG(unit->unit.animation.flags, _unit_animation_ignore_translation_bit, false);

					if (unit->object.type == _object_type_biped)
					{
						biped_stop_limp_body_physics(unit_index);
					}

					unit_scream(unit_index, _unit_scream_resurrection);
				}
				else
				{
					unit_died(unit_index, false);
				}
			}
		}
	}

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_has_no_aiming_bit))
	{
		if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			if (TEST_FLAG(unit->object.damage_flags, _object_cannot_hold_weapon_bit))
			{
				unit_action_submit(unit_index, _unit_action_weapon_drop);
			}
			else if (unit->unit.desired_weapon_index != unit->unit.current_weapon_index &&
				!unit_animation_busy(unit_index))
			{
				unit_action_submit(unit_index, _unit_action_weapon_switch);
			}

			if (unit->unit.desired_grenade_index != unit->unit.current_grenade_index &&
				!unit_animation_busy(unit_index))
			{
				short grenade_index = unit_inventory_next_grenade(unit_index, unit->unit.desired_grenade_index, 0);

				if (grenade_index != NONE)
				{
					unit->unit.current_grenade_index = (char)grenade_index;
				}
			}

			if (cheat.infinite_ammo && unit->unit.player_index != NONE)
			{
				short grenade_index;

				for (grenade_index = 0; grenade_index < NUMBER_OF_UNIT_GRENADE_TYPES; grenade_index++)
				{
					unit->unit.grenade_counts[grenade_index] = MAX(unit->unit.grenade_counts[grenade_index], 1);
				}

				if (unit->unit.desired_grenade_index == NONE)
				{
					unit->unit.desired_grenade_index = 0;
				}
			}

			if (unit->unit.desired_zoom_level != unit->unit.current_zoom_level)
			{
				unit->unit.current_zoom_level = unit->unit.desired_zoom_level;

				if (unit->unit.current_zoom_level == NONE)
				{
					unit->unit.integrated_night_vision_power = 0.0f;
				}

				if (user_index_from_unit_index(unit_index) != NONE)
				{
					long weapon_index = unit_get_current_weapon(unit_index);

					if (weapon_index != NONE)
					{
						weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);
						long sound_index = unit->unit.current_zoom_level == NONE ? weapon_definition->weapon.zoom_out_sound.index : weapon_definition->weapon.zoom_in_sound.index;
						real scale = 1.0f;

						if (unit->unit.current_zoom_level != NONE && weapon_definition->weapon.zoom_level_count > 1)
						{
							scale = (real)unit->unit.current_zoom_level / (weapon_definition->weapon.zoom_level_count - 1);
						}

						if (sound_index != NONE)
						{
							unspatialized_impulse_sound_new(sound_index, scale);
						}
					}
				}
			}
		}

		unit_verify_vectors(unit_index, "unit-update-prevectors");

		{
			real casual_modifier;
			real aiming_velocity_limit;
			real angular_acceleration_limit;
			real_vector3d last_aiming_vector;
			real aiming_change;

			casual_modifier = unit->unit.aiming_speed == _unit_aiming_speed_casual ? unit_definition->unit.casual_aiming_modifier : 1.0f;
			aiming_velocity_limit = casual_modifier * unit_definition->unit.aiming_velocity_maximum / TICKS_PER_SECOND;
			angular_acceleration_limit = casual_modifier * unit_definition->unit.aiming_acceleration_maximum / (TICKS_PER_SECOND * TICKS_PER_SECOND);
			last_aiming_vector = unit->unit.aiming_vector;

			if (aiming_velocity_limit == 0.0f && angular_acceleration_limit == 0.0f)
			{
				biped_datum *biped;

				match_assert_valid_real_normal3d(THIS_FILE, 1108, &unit->unit.desired_aiming_vector);

				biped = biped_try_and_get(unit_index);

				if (biped && unit->unit.player_index != NONE)
				{
					real delta;
					real turning_angle;
					s_game_globals_player_control *player_control = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
					real_vector3d desired_aiming_vector = unit->unit.desired_aiming_vector;
					real_vector3d aiming_vector = unit->unit.aiming_vector;

					desired_aiming_vector.k = 0.0f;
					aiming_vector.k = 0.0f;
					normalize3d(&desired_aiming_vector);
					normalize3d(&aiming_vector);
					turning_angle = angle_between_vectors3d(&desired_aiming_vector, &aiming_vector) / _pi;
					delta = turning_angle * player_control->sprint_turning_loss;
					biped->biped.sprint_meter -= delta;
					biped->biped.sprint_meter = MAX(biped->biped.sprint_meter, 0.0f);
				}

				unit->unit.aiming_vector = unit->unit.desired_aiming_vector;

				if (unit_should_clip_to_aiming_bounds(unit_index))
				{
					unit_clip_to_aiming_bounds(unit_index, &unit->unit.aiming_vector, true);
				}

				unit->unit.aiming_velocity = *global_zero_vector3d;
				unit_verify_vectors(unit_index, "unit-update-aim-set");
			}
			else if (unit->unit.animation.aiming_with_euler_screen)
			{
				real_matrix4x3 object_matrix;

				object_matrix.scale = 1.0f;
				object_get_orientation(unit_index, &object_matrix.forward, &object_matrix.up);
				cross_product3d(&object_matrix.up, &object_matrix.forward, &object_matrix.left);
				object_matrix.position = *global_origin3d;

				unit_euler_aiming_update(
					&object_matrix,
					&unit->unit.aiming_vector,
					&unit->unit.desired_aiming_vector,
					&unit->unit.aiming_velocity,
					&unit->unit.animation.aiming_screen_bounds,
					aiming_velocity_limit,
					angular_acceleration_limit);

				unit_verify_vectors(unit_index, "unit-update-aim-euler");
			}
			else
			{
				angular_accelerate_to_position(
					&unit->unit.aiming_vector,
					&unit->unit.desired_aiming_vector,
					&unit->unit.aiming_velocity,
					aiming_velocity_limit,
					angular_acceleration_limit);
				unit_verify_vectors(unit_index, "unit-update-aim-3d");
			}

			if (0.0f == unit_definition->unit.aiming_velocity_maximum)
			{
				aiming_change = 0.0f;
			}
			else
			{
				aiming_change = angle_between_vectors3d(&unit->unit.aiming_vector, &last_aiming_vector) / (unit_definition->unit.aiming_velocity_maximum / TICKS_PER_SECOND);
				aiming_change = PIN(aiming_change, 0.0f, 1.0f);
			}

			unit->unit.aiming_change = (byte)(aiming_change * 255.0f);

			match_assert_valid_real_normal3d(THIS_FILE, 1188, &unit->unit.aiming_vector);

			{
				real looking_angular_velocity_limit = (casual_modifier * unit_definition->unit.looking_velocity_maximum) / TICKS_PER_SECOND;
				real looking_angular_acceleration_limit = (casual_modifier * unit_definition->unit.looking_acceleration_maximum) / (TICKS_PER_SECOND * TICKS_PER_SECOND);

				if (looking_angular_velocity_limit == 0.0f && looking_angular_acceleration_limit == 0.0f)
				{
					unit->unit.looking_vector = unit->unit.desired_looking_vector;
					unit_clip_to_aiming_bounds(unit_index, &unit->unit.looking_vector, false);
					unit->unit.looking_velocity = *global_zero_vector3d;

					unit_verify_vectors(unit_index, "unit-update-look-set");
				}
				else if (unit->unit.animation.looking_with_euler_screen)
				{
					real_matrix4x3 object_matrix;

					object_matrix.scale = 1.0f;
					object_get_orientation(unit_index, &object_matrix.forward, &object_matrix.up);
					object_matrix.forward = unit->unit.aiming_vector;
					cross_product3d(&object_matrix.up, &object_matrix.forward, &object_matrix.left);
					cross_product3d(&object_matrix.forward, &object_matrix.left, &object_matrix.up);
					object_matrix.position = *global_origin3d;

					unit_euler_aiming_update(
						&object_matrix,
						&unit->unit.looking_vector,
						&unit->unit.desired_looking_vector,
						&unit->unit.looking_velocity,
						&unit->unit.animation.looking_screen_bounds,
						looking_angular_velocity_limit,
						looking_angular_acceleration_limit);

					unit_verify_vectors(unit_index, "unit-update-look-euler");
				}
				else
				{
					angular_accelerate_to_position(
						&unit->unit.looking_vector,
						&unit->unit.desired_looking_vector,
						&unit->unit.looking_velocity,
						looking_angular_velocity_limit,
						looking_angular_acceleration_limit);
					unit_verify_vectors(unit_index, "unit-update-look-3d");
				}
			}

			match_assert_valid_real_normal3d(THIS_FILE, 1240,&unit->unit.looking_vector);

			unit_verify_vectors(unit_index, "unit-update-postvector");

			if (!jetpacking)
			{
				/* throwing grenades is an action of the unit now */
			}

			if (unit->unit.current_weapon_index != NONE)
			{
				unsigned long weapon_control_flags = 0;
				weapon_datum *weapon = weapon_get(unit_get_current_weapon(unit_index));
				bool reloading = TEST_FLAG(weapon->weapon.control_flags, _weapon_control_reload_bit);
				real primary_trigger = unit->unit.primary_trigger;
				bool persistent_control_active = unit->unit.persistent_control_timer > 0 && TEST_FLAG(unit->unit.persistent_control_flags, _unit_control_weapon_primary_trigger_bit);
				bool animation_busy;

				if (!jetpacking)
				{
					SET_FLAG(weapon_control_flags, _weapon_control_integrated_light_bit, allow_integrated_lights && TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit));
					SET_FLAG(weapon_control_flags, _weapon_control_primary_trigger_bit, TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit));
					SET_FLAG(weapon_control_flags, _weapon_control_secondary_trigger_bit, TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_secondary_trigger_bit));
				}

				if (TEST_FLAG(unit_definition_get(unit->definition_index)->unit.flags, _unit_integrated_light_controls_weapon_directly_bit))
				{
					weapon_set_integrated_light_power(unit_get_current_weapon(unit_index), unit->unit.integrated_light_power);
				}

				animation_busy = unit_animation_busy(unit_index) && !persistent_control_active ||
					unit->object.type == _object_type_biped && ((biped_datum *)unit)->biped.player_melee_ticks > 0;
				SET_FLAG(weapon_control_flags, _weapon_control_user_busy_bit, animation_busy);
				SET_FLAG(weapon_control_flags, _weapon_control_zoomed_bit, unit->unit.current_zoom_level != NONE);
				SET_FLAG(weapon_control_flags, _weapon_control_user_switching_weapons_bit, false);
				SET_FLAG(weapon_control_flags, _weapon_control_reload_bit, reloading);
				weapon_owner_update(unit_get_current_weapon(unit_index), weapon_control_flags, primary_trigger);
			}
		}
	}

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1346, &unit->object.forward, &unit->object.up);
	match_assert_valid_real_normal3d(THIS_FILE, 1347, &unit->unit.aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1348, &unit->unit.looking_vector);

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_simple_creature_bit))
	{
		short seat_index;

		if (TEST_FLAG(unit->unit.animation.flags, _unit_animation_showing_acceleration_bit))
		{
			unit_seat_update(unit_index);
			unit->unit.seat_acceleration.i = 0.7f * unit->unit.seat_acceleration.i + 0.3f * unit->unit.seat_desired_acceleration.i;
			unit->unit.seat_acceleration.j = 0.7f * unit->unit.seat_acceleration.j + 0.3f * unit->unit.seat_desired_acceleration.j;
			unit->unit.seat_acceleration.k = 0.7f * unit->unit.seat_acceleration.k + 0.3f * unit->unit.seat_desired_acceleration.k;
		}

		for (seat_index = 0; seat_index < unit_definition->unit.powered_seats.count; seat_index++)
		{
			powered_seat_definition *powered_seat_definition = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.powered_seats, seat_index, struct powered_seat_definition);
			bool seat_active = seat_index == _powered_seat_driver ?
				unit->unit.driver_object_index != NONE || TEST_FLAG(unit->unit.flags, _unit_actively_controlled_bit) :
				unit->unit.gunner_object_index != NONE && unit->unit.gunner_object_index != unit->unit.driver_object_index;

			if (TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
			{
				seat_active = false;
			}

			if (seat_active)
			{
				if (unit->unit.seat_power[seat_index] != 1.0f)
				{
					if (powered_seat_definition->powerup_time > 0.0f)
					{
						unit->unit.seat_power[seat_index] += 1.0f / (powered_seat_definition->powerup_time * TICKS_PER_SECOND);
					}
					else
					{
						unit->unit.seat_power[seat_index] = 1.0f;
					}

					if (unit->unit.seat_power[seat_index] > 1.0f)
					{
						unit->unit.seat_power[seat_index] = 1.0f;
					}
				}
			}
			else if (unit->unit.seat_power[seat_index] != 0.0f)
			{
				if (powered_seat_definition->powerup_time > 0.0f)
				{
					unit->unit.seat_power[seat_index] -= 1.0f / (powered_seat_definition->powerup_time * TICKS_PER_SECOND);
				}
				else
				{
					unit->unit.seat_power[seat_index] = 0.0f;
				}

				if (unit->unit.seat_power[seat_index] < 0.0f)
				{
					unit->unit.seat_power[seat_index] = 0.0f;
				}
			}
		}
	}

	if (unit->unit.delayed_damage_timer > 0)
	{
		unit->unit.delayed_damage_timer -= 1;

		if (unit->unit.delayed_damage_timer == 0)
		{
			ai_handle_damage(
				unit_index,
				unit->unit.delayed_damage_attacker_object_index,
				unit->unit.last_damage_category,
				unit->unit.delayed_damage_peak,
				NULL,
				true);

			unit->unit.last_damage_category = 0;
			unit->unit.delayed_damage_attacker_object_index = NONE;
			unit->unit.delayed_damage_peak = 0.0f;
		}
	}

	unit_cause_continuous_melee_damage(unit_index);
	unit_dialogue_update(unit_index);

	if (update_time || unit->unit.player_index != NONE)
	{
		unit_refresh_illumination(unit_index);

		if (debug_unit_illumination)
		{
			if (unit->unit.player_index != NONE)
			{
				long current_time = game_time_get();
				static long last_time = NONE;

				if (current_time >= last_time + TICKS_PER_SECOND)
				{
					error(
						_error_silent,
						"player illumination: self %.2f ambient %.2f",
						unit->unit.self_illumination,
						unit->unit.ambient_illumination);
					last_time = current_time;
				}
			}
		}
	}

	if (unit->unit.flaming_death_delay > 0)
	{
		unit->unit.flaming_death_delay -= 1;

		if (unit->unit.flaming_death_delay == 0)
		{
			unit_flame_to_death(unit_index);
		}
	}

	interpolate_scalar(&unit->unit.mouth_aperture, 0.0f, 0.1f);

	if (TEST_FLAG(unit->unit.flags, _unit_desired_integrated_light_on_bit))
	{
		if (!TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit))
		{
			toggle_integrated_light = true;
		}

		SET_FLAG(unit->unit.flags, _unit_desired_integrated_light_on_bit, false);
	}

	if (TEST_FLAG(unit->unit.flags, _unit_desired_integrated_light_off_bit))
	{
		if (TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit))
		{
			toggle_integrated_light = true;
		}

		SET_FLAG(unit->unit.flags, _unit_desired_integrated_light_off_bit, false);
	}

	if (allow_integrated_lights &&
		TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit) ||
		unit->unit.integrated_light_battery <= 0.0f ||
		toggle_integrated_light)
	{
		bool const active = unit_integrated_night_vision_is_active(unit_index);

		if (active && TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit))
		{
			s_game_globals *game_globals = scenario_get_game_globals();
			s_game_globals_first_person_interface *game_globals_first_person_interface;
			long toggle_effect_index = NONE;

			match_assert(THIS_FILE, 1522, game_globals);
			game_globals_first_person_interface = TAG_BLOCK_GET_ELEMENT(&game_globals->first_person_interface, 0, s_game_globals_first_person_interface);
			match_assert(THIS_FILE, 1524, game_globals_first_person_interface);

			if (TEST_FLAG(unit->unit.flags, _unit_integrated_night_vision_on_bit))
			{
				toggle_effect_index = game_globals_first_person_interface->night_vision_on_off_effect.index;
			}
			else
			{
				toggle_effect_index = game_globals_first_person_interface->night_vision_off_on_effect.index;
			}

			if (toggle_effect_index != NONE)
			{
				effect_new_from_object(toggle_effect_index, unit_index, unit_index, 0.0f, 0.0f, NULL, NULL);
			}

			unit->unit.flags ^= FLAG(_unit_integrated_night_vision_on_bit);
		}

		if (!(active && TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit)))
		{
			if ((TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit) || unit->unit.integrated_light_battery > 0.2f) && unit->object.parent_object_index == NONE)
			{
				effect_new_from_object(
					unit_definition->unit.integrated_light_toggle_effect.index,
					unit_index,
					unit_index,
					0.0f,
					0.0f,
					NULL,
					NULL);
				unit->unit.flags ^= FLAG(_unit_integrated_light_on_bit);
			}
		}
	}

	if (TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit))
	{
		if (!TEST_FLAG(unit_definition->unit.flags, _unit_integrated_light_fucking_lasts_forever_bit))
		{
			unit->unit.integrated_light_battery -= 1.0f / (TICKS_PER_SECOND * 60.0f * 60.0f);
		}

		if (unit->object.parent_object_index != NONE || TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			SET_FLAG(unit->unit.flags, _unit_integrated_light_on_bit, false);
		}

		if (unit->unit.integrated_light_power != 1.0f)
		{
			unit->unit.integrated_light_power += 1.0f / 6.0f;

			if (unit->unit.integrated_light_power > 1.0f)
			{
				unit->unit.integrated_light_power = 1.0f;
			}
		}
	}
	else
	{
		if (unit->unit.integrated_light_battery < 1.0f)
		{
			unit->unit.integrated_light_battery += 1.0f / 900.0f;
		}

		if (unit->unit.integrated_light_power != 0.0f)
		{
			unit->unit.integrated_light_power -= 1.0f / 24.0f;

			if (unit->unit.integrated_light_power < 0.0f)
			{
				unit->unit.integrated_light_power = 0.0f;
			}
		}
	}

	if (unit_integrated_night_vision_is_active(unit_index))
	{
		if (TEST_FLAG(unit->unit.flags, _unit_integrated_night_vision_on_bit))
		{
			if (unit->unit.integrated_night_vision_power != 1.0f)
			{
				unit->unit.integrated_night_vision_power += 1.0f / 12.0f;

				if (unit->unit.integrated_night_vision_power > 1.0f)
				{
					unit->unit.integrated_night_vision_power = 1.0f;
				}
			}
		}
		else if (unit->unit.integrated_night_vision_power != 0.0f)
		{
			unit->unit.integrated_night_vision_power -= 1.0f / 24.0f;

			if (unit->unit.integrated_night_vision_power < 0.0f)
			{
				unit->unit.integrated_night_vision_power = 0.0f;
			}
		}
	}

	SET_FLAG(unit->object.flags, _object_reconnect_when_moved_bit, unit_is_playing_custom_animation(unit_index));

	unit_verify_vectors(unit_index, "unit-update-end");

	profile_exit(profile_section_unit_update);

	return true;
}

static void unit_verify_vectors(long unit_index, char const *debugstring)
{
	char actorbuf[512];

	if (!unit_vectors_are_valid(unit_index))
	{
		unit_datum *unit = unit_get(unit_index);
		long actor_index = unit->unit.actor_index == NONE ? unit->unit.swarm_actor_index : unit->unit.actor_index;

		ai_debug_describe_actor(actor_index, unit_index, true, actorbuf, NUMBEROF(actorbuf));
		error(_error_silent, "**** unit_verify_vectors: problems with %s at location %s", actorbuf, debugstring);
		error(_error_silent, "  object: pos %f %f %f, fwd %f %f %f, up %f %f %f",
			unit->object.position.x, unit->object.position.y, unit->object.position.z,
			unit->object.forward.i, unit->object.forward.j, unit->object.forward.k,
			unit->object.up.i, unit->object.up.j, unit->object.up.k);
		error(_error_silent, "  desired facing %f %f %f, aiming %f %f %f, looking %f %f %f",
			unit->unit.desired_facing_vector.i, unit->unit.desired_facing_vector.j, unit->unit.desired_facing_vector.k,
			unit->unit.desired_aiming_vector.i, unit->unit.desired_aiming_vector.j, unit->unit.desired_aiming_vector.k,
			unit->unit.desired_looking_vector.i, unit->unit.desired_looking_vector.j, unit->unit.desired_looking_vector.k);
		error(_error_silent, "  aiming vector %f %f %f velocity %f %f %f",
			unit->unit.aiming_vector.i, unit->unit.aiming_vector.j, unit->unit.aiming_vector.k,
			unit->unit.aiming_velocity.i, unit->unit.aiming_velocity.j, unit->unit.aiming_velocity.k);
		error(_error_silent, "  looking vector %f %f %f velocity %f %f %f",
			unit->unit.looking_vector.i, unit->unit.looking_vector.j, unit->unit.looking_vector.k,
			unit->unit.looking_velocity.i, unit->unit.looking_velocity.j, unit->unit.looking_velocity.k);

		error(_error_silent, "  warning, hex dump follows...");

		error(_error_silent, "  object: pos %08X %08X %08X, fwd %08X %08X %08X, up %08X %08X %08X",
			*(long *)&unit->object.position.x, *(long *)&unit->object.position.y, *(long *)&unit->object.position.z,
			*(long *)&unit->object.forward.i, *(long *)&unit->object.forward.j, *(long *)&unit->object.forward.k,
			*(long *)&unit->object.up.i, *(long *)&unit->object.up.j, *(long *)&unit->object.up.k);
		error(_error_silent, "  desired facing %08X %08X %08X, aiming %08X %08X %08X, looking %08X %08X %08X",
			*(long *)&unit->unit.desired_facing_vector.i, *(long *)&unit->unit.desired_facing_vector.j, *(long *)&unit->unit.desired_facing_vector.k,
			*(long *)&unit->unit.desired_aiming_vector.i, *(long *)&unit->unit.desired_aiming_vector.j, *(long *)&unit->unit.desired_aiming_vector.k,
			*(long *)&unit->unit.desired_looking_vector.i, *(long *)&unit->unit.desired_looking_vector.j, *(long *)&unit->unit.desired_looking_vector.k);
		error(_error_silent, "  aiming vector %08X %08X %08X velocity %08X %08X %08X",
			*(long *)&unit->unit.aiming_vector.i, *(long *)&unit->unit.aiming_vector.j, *(long *)&unit->unit.aiming_vector.k,
			*(long *)&unit->unit.aiming_velocity.i, *(long *)&unit->unit.aiming_velocity.j, *(long *)&unit->unit.aiming_velocity.k);
		error(_error_silent, "  looking vector %08X %08X %08X velocity %08X %08X %08X",
			*(long *)&unit->unit.looking_vector.i, *(long *)&unit->unit.looking_vector.j, *(long *)&unit->unit.looking_vector.k,
			*(long *)&unit->unit.looking_velocity.i, *(long *)&unit->unit.looking_velocity.j, *(long *)&unit->unit.looking_velocity.k);

		match_vassert(THIS_FILE, 640, unit_vectors_are_valid(unit_index), "unit_verify_vectors FAILURE, see above for details");
	}
}

static bool unit_vectors_are_valid(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool valid = true;

	valid = valid && valid_real_normal3d(&unit->unit.desired_facing_vector);
	valid = valid && valid_real_normal3d(&unit->unit.desired_aiming_vector);
	valid = valid && valid_real_normal3d(&unit->unit.desired_looking_vector);
	valid = valid && valid_real_vector3d_axes2(&unit->object.forward, &unit->object.up);
	valid = valid && valid_real_normal3d(&unit->unit.aiming_vector);
	valid = valid && valid_real_normal3d(&unit->unit.looking_vector);

	return valid;
}

static bool unit_should_clip_to_aiming_bounds(long unit_index)
{
	bool clip = true;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.player_index != NONE)
		{
			clip = !unit_in_third_person_seat(unit_index);
		}
	}

	return clip;
}

static bool unit_in_third_person_seat(long unit_index)
{
	bool third_person_seat = false;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);

			if (TEST_MASK(FLAG(parent_object->object.type), _object_mask_unit))
			{
				unit_datum *parent_unit = (unit_datum *)parent_object;
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition_get(parent_unit->definition_index)->unit.seats, unit->unit.parent_seat_index, unit_seat);

				third_person_seat = TEST_FLAG(seat->flags, _unit_seat_third_person_on_enter_bit);
			}
		}
	}

	return third_person_seat;
}

void unit_export_function_values(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		short function_mode = unit_definition->unit.function_modes[function_index];

		if (function_mode != _unit_function_none)
		{
			real value = 0.0f;

			switch (function_mode)
			{
			case _unit_function_driver_seat_power:
				value = unit->unit.seat_power[0];
				break;
			case _unit_function_gunner_seat_power:
				value = unit->unit.seat_power[1];
				break;
			case _unit_function_aiming_change:
				value = unit->unit.aiming_change / 255.0f;
				break;
			case _unit_function_mouth_aperture:
				value = unit->unit.mouth_aperture;
				break;
			case _unit_function_integrated_light_power:
				value = unit->unit.integrated_light_power;
				break;
			case _unit_function_can_blink:
				value = (TEST_FLAG(unit->object.damage_flags, _object_dead_bit) || TEST_FLAG(unit->unit.flags, _unit_cannot_blink_bit)) ? 0.0f : 1.0f;
				break;
			case _unit_function_shield_sapping:
				{
					animation const *animation = unit->object.animation.get_animation();

					if (unit->object.animation.get_frame_time() >= animation_loop_frame_index(animation))
					{
						value = 1.0f - unit->unit.shield_sap_timeout / 90.0f;
					}
					else
					{
						value = unit->object.animation.get_frame_time() / animation_loop_frame_index(animation);
					}
				}
				break;
			case _unit_function_driven:
				value = unit->unit.driver_object_index != NONE || TEST_FLAG(unit->unit.flags, _unit_actively_controlled_bit) ? 1.0f : 0.0f;
				break;
			case _unit_function_gunned:
				value = unit->unit.gunner_object_index != NONE ? 1.0f : 0.0f;
				break;
			}

			unit->object.incoming_function_values[function_index] = value;
		}
	}
}

void unit_control(long unit_index, unit_control_data *control_data)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 1735, control_data->throttle.i>=-1.0f && control_data->throttle.i<=+1.0f);
	match_assert(THIS_FILE, 1736, control_data->throttle.j>=-1.0f && control_data->throttle.j<=+1.0f);
	match_assert(THIS_FILE, 1737, control_data->throttle.k>=-1.0f && control_data->throttle.k<=+1.0f);
	match_assert(THIS_FILE, 1738, control_data->aiming_speed>=0 && control_data->aiming_speed<NUMBER_OF_UNIT_AIMING_SPEEDS);
	match_assert(THIS_FILE, 1739, VALID_FLAGS(control_data->control_flags, NUMBER_OF_UNIT_CONTROL_FLAGS));
	match_assert_valid_real_normal3d(THIS_FILE, 1740, &control_data->facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1741, &control_data->aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1742, &control_data->looking_vector);
	match_assert(THIS_FILE, 1743, control_data->weapon_index==NONE || (control_data->weapon_index>=0 && control_data->weapon_index<MAXIMUM_WEAPONS_PER_UNIT));
	match_assert(THIS_FILE, 1744, control_data->grenade_index==NONE || (control_data->grenade_index>=0 && control_data->grenade_index<NUMBER_OF_UNIT_GRENADE_TYPES));
	match_assert(THIS_FILE, 1745, control_data->zoom_level==NONE || (control_data->zoom_level>=0));
	match_assert_valid_real(THIS_FILE, 1746, control_data->primary_trigger);

	unit->unit.throttle = control_data->throttle;
	unit->unit.primary_trigger = control_data->primary_trigger;
	unit->unit.aiming_speed = (char)control_data->aiming_speed;

	if (control_data->weapon_index != NONE)
	{
		unit->unit.desired_weapon_index = control_data->weapon_index;
	}

	if (control_data->grenade_index != NONE)
	{
		unit->unit.desired_grenade_index = (char)control_data->grenade_index;
	}

	unit->unit.desired_zoom_level = (char)control_data->zoom_level;
	unit->unit.control_flags = control_data->control_flags;
	unit->unit.desired_looking_vector = control_data->looking_vector;
	unit->unit.desired_aiming_vector = control_data->aiming_vector;
	unit->unit.desired_facing_vector = control_data->facing_vector;
	unit->unit.animation.desired_seat = (string_id)control_data->animation_seat;

	unit_verify_vectors(unit_index, "unit-control");
}

void unit_persistent_control(long unit_index, long persistent_control_timer, unsigned long persistent_control_flags)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 1772, VALID_FLAGS(persistent_control_flags, NUMBER_OF_UNIT_CONTROL_FLAGS));

	unit->unit.persistent_control_timer = persistent_control_timer;
	unit->unit.persistent_control_flags = persistent_control_flags;
}

void unit_preprocess_node_orientations(long object_index, real_orientation *node_orientations)
{
	unit_datum *unit = unit_get(object_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	s_model_definition *model_definition = model_definition_get(unit_definition->object.model.index);
	render_model_definition *render_model = render_model_definition_get(model_definition->render_model.index);

	if (unit->unit.animation.action.valid())
	{
		unit->unit.animation.action.get_node_orientations(&unit->object.animation, render_model, 1.0f, node_orientations);
	}

	unit_verify_vectors(object_index, "unit-preprocess-nodes");

	unit->unit.animation.aiming_with_euler_screen = false;
	unit->unit.animation.looking_with_euler_screen = false;

	if (!TEST_FLAG(unit_definition->unit.flags, _unit_simple_creature_bit) && unit->object.animation.valid())
	{
		c_animation2_mode_definition *mode;

		unit->object.animation.get_stage_classes(&mode, NULL, NULL);

		if (mode)
		{
			if (unit->unit.mouth_aperture > 0.0f)
			{
				long impulse_index = mode->mouth_aperature_impulse_index();

				if (impulse_index != NONE)
				{
					c_animation2_impulse_navigator impulse;
					animation const *animation;

					impulse.reset();
					impulse.set_impulse(&unit->object.animation, NULL, impulse_index);
					animation = impulse.get_animation(&unit->object.animation);

					if (animation)
					{
						impulse.set_frame_time(0.0f);
						impulse.get_node_orientations(&unit->object.animation, NULL, unit->unit.mouth_aperture, node_orientations);
					}
				}
			}

			if (TEST_FLAG(unit->unit.animation.flags, _unit_animation_showing_acceleration_bit))
			{
				c_animation2_impulse_navigator impulse;
				animation const *animation;

				for (long axis_index = 0; axis_index < 3; axis_index++)
				{
					long impulse_index = mode->acceleration_impulse_index(axis_index);

					if (impulse_index != NONE)
					{
						real acceleration = PIN(unit->unit.seat_acceleration.n[axis_index], 0.0f, 1.0f);

						impulse.reset();
						impulse.set_impulse(&unit->object.animation, NULL, impulse_index);
						animation = impulse.get_animation(&unit->object.animation);

						if (animation)
						{
							impulse.set_frame_time((animation->frame_count - 1) * acceleration);
							impulse.get_node_orientations(&unit->object.animation, render_model, 1.0f, node_orientations);
						}
					}
				}
			}
		}

		if (!TEST_FLAG(unit_definition->unit.flags, _unit_has_no_aiming_bit) && unit->object.animation.get_state_name() != _string_id_user_animation)
		{
			real_euler_angles2d relative_aiming_angles = *global_zero_angles2d;
			animation_aiming_screen_bounds *aiming_screen;
			animation_aiming_screen_bounds *looking_screen;
			real_vector3d relative_aiming_vector;
			real_vector3d relative_looking_vector;
			real_euler_angles2d relative_looking_angles;
			real_matrix4x3 unit_matrix;

			unit_matrix.scale = 1.0f;
			object_get_orientation(object_index, &unit_matrix.forward, &unit_matrix.up);
			cross_product3d(&unit_matrix.up, &unit_matrix.forward, &unit_matrix.left);
			unit_matrix.position = *global_origin3d;

			if (unit->unit.animation.aiming_screen.valid())
			{
				aiming_screen = unit->unit.animation.aiming_screen.get_blend_screen(&unit->object.animation, &unit->unit.animation.weapon);

				if (aiming_screen)
				{
					match_assert_valid_real_normal3d(THIS_FILE, 1968, &unit->unit.aiming_vector);
					matrix4x3_inverse_transform_normal(&unit_matrix, &unit->unit.aiming_vector, &relative_aiming_vector);
					match_assert_valid_real_vector3d(THIS_FILE, 1974, &relative_aiming_vector);
					euler_angles2d_from_vector3d(&relative_aiming_angles, &relative_aiming_vector);
					match_assert_valid_real(THIS_FILE, 1977, relative_aiming_angles.pitch);
					match_assert_valid_real(THIS_FILE, 1978, relative_aiming_angles.yaw);

					unit->unit.animation.aiming_with_euler_screen = true;
					unit->unit.animation.aiming_screen_bounds.x0 = -aiming_screen->negative_yaw_delta * aiming_screen->negative_yaw_frame_count;
					unit->unit.animation.aiming_screen_bounds.x1 = aiming_screen->positive_yaw_frame_count * aiming_screen->positive_yaw_delta;
					unit->unit.animation.aiming_screen_bounds.y0 = -aiming_screen->negative_pitch_delta * aiming_screen->negative_pitch_frame_count;
					unit->unit.animation.aiming_screen_bounds.y1 = aiming_screen->positive_pitch_frame_count * aiming_screen->positive_pitch_delta;
					unit->unit.animation.aiming_screen.get_blend_screen_node_orientations(&unit->object.animation, &unit->unit.animation.weapon, relative_aiming_angles.yaw, relative_aiming_angles.pitch, node_orientations);
				}
			}

			if (unit->unit.current_weapon_index == NONE && unit->unit.player_index == NONE)
			{
				return;
			}

			if (unit->unit.animation.looking_screen.valid())
			{
				looking_screen = unit->unit.animation.looking_screen.get_blend_screen(&unit->object.animation, &unit->unit.animation.weapon);

				if (looking_screen)
				{
					match_assert_valid_real_normal3d(THIS_FILE, 2015, &unit->unit.looking_vector);
					matrix4x3_inverse_transform_normal(&unit_matrix, &unit->unit.looking_vector, &relative_looking_vector);
					match_assert_valid_real_vector3d(THIS_FILE, 2019, &relative_looking_vector);
					euler_angles2d_from_vector3d(&relative_looking_angles, &relative_looking_vector);
					relative_looking_angles.yaw -= relative_aiming_angles.yaw;
					relative_looking_angles.pitch -= relative_aiming_angles.pitch;
					match_assert_valid_real(THIS_FILE, 2026, relative_looking_angles.yaw);
					match_assert_valid_real(THIS_FILE, 2027, relative_looking_angles.pitch);

					unit->unit.animation.looking_with_euler_screen = true;
					unit->unit.animation.looking_screen_bounds.x0 = -looking_screen->negative_yaw_delta * looking_screen->negative_yaw_frame_count;
					unit->unit.animation.looking_screen_bounds.x1 = looking_screen->positive_yaw_frame_count * looking_screen->positive_yaw_delta;
					unit->unit.animation.looking_screen_bounds.y0 = -looking_screen->negative_pitch_delta * looking_screen->negative_pitch_frame_count;
					unit->unit.animation.looking_screen_bounds.y1 = looking_screen->positive_pitch_frame_count * looking_screen->positive_pitch_delta;
					unit->unit.animation.looking_screen.get_blend_screen_node_orientations(&unit->object.animation, &unit->unit.animation.weapon, relative_looking_angles.yaw, relative_looking_angles.pitch, node_orientations);
				}
			}
		}
	}
}

bool unit_get_seat_entrance_point(long unit_index, long parent_unit_index, short seat_index, real_point3d *entrance_point, real_point3d *seat_point, real_point3d *hint_point)
{
	bool success = false;
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	unit_datum *parent_unit = unit_get(parent_unit_index);
	struct unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, seat_index, unit_seat);
	s_model_definition *model_definition = model_definition_get(unit_definition->object.model.index);
	render_model_definition *render_model = render_model_definition_get(model_definition->render_model.index);

	if (unit->object.animation.valid_graph())
	{
		c_animation2_graph_navigator navigator = unit->object.animation;

		if (navigator.set_goal_mode(parent_seat->label.m_id, true) && navigator.set_goal_state(_string_id_enter, false))
		{
			navigator.jump_to_goal();
			navigator.next_impulse(&unit->unit.animation.weapon, _string_id_default, NULL);

			if (navigator.valid())
			{
				real_matrix4x3 root_matrix;
				real_matrix4x3 seat_matrix;
				object_marker seat_marker;
				object_marker hint_marker;
				char hint_name[256];
				c_animation2_rig_definition *rig;

				navigator.get_graph_classes(NULL, &rig);
				object_get_markers_by_string_id(parent_unit_index, parent_seat->marker_name.m_id, &seat_marker, 1);
				rig->animation_get_root_matrix(navigator.get_animation_index(), 0.0f, render_model, &root_matrix);
				matrix4x3_multiply(&seat_marker.matrix, &root_matrix, &seat_matrix);
				strcpy(hint_name, parent_seat->marker_name.get_string());
				strcat(hint_name, " enter-hint");
				object_get_markers_by_name(parent_unit_index, hint_name, &hint_marker, 1);

				if (seat_point)
				{
					*seat_point = seat_marker.matrix.position;
				}

				if (entrance_point)
				{
					*entrance_point = seat_matrix.position;
				}

				if (hint_point)
				{
					*hint_point = hint_marker.matrix.position;
				}

				success = true;
			}
		}
	}

	return success;
}

bool unit_get_melee_range_and_ticks(long unit_index, bool airborne, short *start_tick_count, real *start_range, short *end_tick_count, real *end_range)
{
	bool success = false;
	unit_datum *unit = unit_get(unit_index);
	long impulse_name = airborne ? _string_id_melee_airborne : _string_id_melee;
	c_animation2_impulse_navigator navigator;

	if (unit->object.animation.find_parallel_impulse(&navigator, &unit->unit.animation.weapon, (string_id)impulse_name))
	{
		animation const *animation = navigator.get_animation(&unit->object.animation);

		animation_get_x_offsets(animation, start_range, end_range);

		if (start_tick_count)
		{
			*start_tick_count = animation_key_frame_index(animation);
		}

		if (end_tick_count)
		{
			*end_tick_count = animation->frame_count;
		}

		success = true;
	}

	return success;
}

short unit_get_animation_frames_remaining(long unit_index, short *animation_state)
{
	unit_datum *unit = unit_get(unit_index);
	animation const *animation = unit->object.animation.get_animation();

	match_assert(THIS_FILE, 2156, animation_state);

	*animation_state = (short)unit->object.animation.get_state_name();

	return (short)(animation->frame_count - unit->object.animation.get_frame_time());
}

void unit_postprocess_node_matrices(long object_index, real_matrix4x3 *node_matrices)
{
}

void unit_euler_aiming_update(real_matrix4x3 const *orientation, real_vector3d *aiming_vector, real_vector3d const *desired_aiming_vector, real_vector3d *aiming_velocity, real_rectangle2d const *aiming_bounds, real angular_velocity_limit, real angular_acceleration_limit)
{
	bool circular_yaw;
	bool hit_target;
	real_vector3d achievable_desired_aiming_vector;
	real_vector3d relative_aiming_vector;
	real_vector3d relative_desired_aiming_vector;
	real_vector3d relative_final_vector;
	real_euler_angles2d aiming_angles;
	real_euler_angles2d relative_angles;
	real_euler_angles2d end_aiming_angles;
	real_euler_angles2d desired_aiming_angles;
	real_euler_angles2d angular_velocity;
	real_euler_angles2d end_angular_velocity;
	euler_axis_plan yaw_plan;
	euler_axis_plan pitch_plan;
	real current_velocity_magnitude;

	match_assert(THIS_FILE, 2685, angular_velocity_limit >= 0.0f);
	match_assert(THIS_FILE, 2686, (angular_acceleration_limit > 0.0f) && (angular_acceleration_limit < 10000.0f));

	if (orientation)
	{
		matrix4x3_inverse_transform_normal(orientation, aiming_vector, &relative_aiming_vector);
		matrix4x3_inverse_transform_normal(orientation, desired_aiming_vector, &relative_desired_aiming_vector);
	}
	else
	{
		relative_aiming_vector = *aiming_vector;
		relative_desired_aiming_vector = *desired_aiming_vector;
	}

	circular_yaw = aiming_bounds->x1 - aiming_bounds->x0 - 2.0f * _pi > -_real_epsilon;
	euler_angles2d_from_vector3d(&aiming_angles, &relative_aiming_vector);
	euler_angles2d_from_vector3d(&desired_aiming_angles, &relative_desired_aiming_vector);

	{
		bool achievable = true;

		if (circular_yaw)
		{
			if (desired_aiming_angles.yaw < aiming_bounds->x0)
			{
				desired_aiming_angles.yaw += 2.0f * _pi;
				match_assert(THIS_FILE, 2716, desired_aiming_angles.yaw <= aiming_bounds->x1);
			}
			else if (desired_aiming_angles.yaw > aiming_bounds->x1)
			{
				desired_aiming_angles.yaw -= 2.0f * _pi;
				match_assert(THIS_FILE, 2721, desired_aiming_angles.yaw >= aiming_bounds->x0);
			}
		}
		else
		{
			if (desired_aiming_angles.yaw < aiming_bounds->x0)
			{
				desired_aiming_angles.yaw = aiming_bounds->x0;
				achievable = false;
			}
			else if (desired_aiming_angles.yaw > aiming_bounds->x1)
			{
				desired_aiming_angles.yaw = aiming_bounds->x1;
				achievable = false;
			}
		}

		if (desired_aiming_angles.pitch < aiming_bounds->y0)
		{
			desired_aiming_angles.pitch = aiming_bounds->y0;
			achievable = false;
		}
		else if (desired_aiming_angles.pitch > aiming_bounds->y1)
		{
			desired_aiming_angles.pitch = aiming_bounds->y1;
			achievable = false;
		}

		if (achievable)
		{
			achievable_desired_aiming_vector = *desired_aiming_vector;
		}
		else
		{
			vector3d_from_euler_angles2d(&achievable_desired_aiming_vector, &desired_aiming_angles);

			if (orientation)
			{
				matrix4x3_transform_normal(orientation, &achievable_desired_aiming_vector, &achievable_desired_aiming_vector);
				normalize3d(&achievable_desired_aiming_vector);
			}
		}
	}

	{
		real_vector3d velocity_axis = *aiming_velocity;

		current_velocity_magnitude = normalize3d(&velocity_axis);

		if (current_velocity_magnitude != 0.0f)
		{
			real_vector3d rotated_aiming_vector = relative_aiming_vector;
			real_euler_angles2d rotated_aiming_angles;

			rotate_vector_about_axis(&rotated_aiming_vector, &velocity_axis, sine(current_velocity_magnitude), cosine(current_velocity_magnitude));
			euler_angles2d_from_vector3d(&rotated_aiming_angles, &rotated_aiming_vector);
			angular_velocity.yaw = rotated_aiming_angles.yaw - aiming_angles.yaw;
			angular_velocity.pitch = rotated_aiming_angles.pitch - aiming_angles.pitch;
		}
		else
		{
			angular_velocity.yaw = 0.0f;
			angular_velocity.pitch = 0.0f;
		}
	}

	relative_angles.yaw = aiming_angles.yaw - desired_aiming_angles.yaw;
	relative_angles.pitch = aiming_angles.pitch - desired_aiming_angles.pitch;

	if (circular_yaw)
	{
		if (relative_angles.yaw > _pi)
		{
			relative_angles.yaw -= 2.0f * _pi;
		}
		else if (relative_angles.yaw < -_pi)
		{
			relative_angles.yaw += 2.0f * _pi;
		}
	}

	unit_euler_axis_buildplan(relative_angles.yaw, angular_velocity.yaw, angular_velocity_limit, angular_acceleration_limit, &yaw_plan);
	unit_euler_axis_buildplan(relative_angles.pitch, angular_velocity.pitch, angular_velocity_limit, angular_acceleration_limit, &pitch_plan);
	unit_euler_axis_couple(&yaw_plan, &pitch_plan, angular_velocity_limit, angular_acceleration_limit);

	{
		bool hit_yaw = unit_euler_axis_doplan(&yaw_plan, 1.0f, relative_angles.yaw, &relative_angles.yaw, angular_velocity.yaw, &end_angular_velocity.yaw);
		bool hit_pitch = unit_euler_axis_doplan(&pitch_plan, 1.0f, relative_angles.pitch, &relative_angles.pitch, angular_velocity.pitch, &end_angular_velocity.pitch);

		hit_target = hit_yaw && hit_pitch;
	}

	if (hit_target)
	{
		*aiming_vector = achievable_desired_aiming_vector;
		*aiming_velocity = *global_zero_vector3d;
	}
	else
	{
		end_aiming_angles.yaw = desired_aiming_angles.yaw + relative_angles.yaw;
		end_aiming_angles.pitch = desired_aiming_angles.pitch + relative_angles.pitch;

		if (circular_yaw)
		{
			if (end_aiming_angles.yaw < aiming_bounds->x0)
			{
				end_aiming_angles.yaw += 2.0f * _pi;
				match_assert(THIS_FILE, 3007, end_aiming_angles.yaw <= aiming_bounds->x1);
			}
			else if (end_aiming_angles.yaw > aiming_bounds->x1)
			{
				end_aiming_angles.yaw -= 2.0f * _pi;
				match_assert(THIS_FILE, 3012, end_aiming_angles.yaw >= aiming_bounds->x0);
			}
		}
		else
		{
			end_aiming_angles.yaw = PIN(end_aiming_angles.yaw, aiming_bounds->x0, aiming_bounds->x1);
		}

		end_aiming_angles.pitch = PIN(end_aiming_angles.pitch, aiming_bounds->y0, aiming_bounds->y1);

		match_assert(THIS_FILE, 3021, (end_aiming_angles.yaw >= aiming_bounds->x0 - _real_epsilon) && (end_aiming_angles.yaw <= aiming_bounds->x1 + _real_epsilon));
		match_assert(THIS_FILE, 3022, (end_aiming_angles.pitch >= aiming_bounds->y0 - _real_epsilon) && (end_aiming_angles.pitch <= aiming_bounds->y1 + _real_epsilon));

		vector3d_from_euler_angles2d(&relative_final_vector, &end_aiming_angles);

		{
			real dot;
			real aiming_velocity_magnitude;
			real_euler_angles2d further_angles;
			real_vector3d further_vector;

			further_angles.yaw = end_aiming_angles.yaw + end_angular_velocity.yaw;
			further_angles.pitch = end_aiming_angles.pitch + end_angular_velocity.pitch;
			vector3d_from_euler_angles2d(&further_vector, &further_angles);
			dot = dot_product3d(&relative_final_vector, &further_vector);
			dot = PIN(dot, -1.0f, 1.0f);
			cross_product3d(&relative_final_vector, &further_vector, aiming_velocity);
			normalize3d(aiming_velocity);
			aiming_velocity_magnitude = arccosine(dot);
			aiming_velocity_magnitude = MIN(aiming_velocity_magnitude, angular_velocity_limit);
			scale_vector3d(aiming_velocity, aiming_velocity_magnitude, aiming_velocity);
		}

		if (orientation)
		{
			matrix4x3_transform_normal(orientation, &relative_final_vector, aiming_vector);
			normalize3d(aiming_vector);
		}
		else
		{
			*aiming_vector = relative_final_vector;
		}
	}

	match_assert_valid_real_normal3d(THIS_FILE, 3075, aiming_vector);
}

static void unit_euler_axis_buildplan(real current_location, real current_velocity, real velocity_limit, real acceleration_limit, euler_axis_plan *plan)
{
	plan->accel_a = REAL_MAX;
	plan->accel_t = REAL_MAX;
	plan->coast_t = REAL_MAX;
	plan->decel_a = REAL_MAX;
	plan->decel_t = REAL_MAX;
	plan->initial_p = current_location;
	plan->initial_v = current_velocity;
	plan->stopped = fabs(plan->initial_p) < 1e-3f && fabs(plan->initial_v) < 1e-3f;

	if (plan->stopped)
	{
		plan->accel_a = 0.0f;
		plan->accel_t = 0.0f;
		plan->coast_t = 0.0f;
		plan->decel_a = 0.0f;
		plan->decel_t = 0.0f;
	}
	else
	{
		real stop_t = fabs(plan->initial_v) / acceleration_limit;
		bool stop_by_accelerating = plan->initial_v > 0.0f;

		if (plan->initial_v * (stop_t / 2.0f) / 2.0f + plan->initial_p < 0.0f)
		{
			if (fabs(current_location - 0.000000) < 0.001f && fabs(current_velocity + 0.063256) < _real_epsilon)
			{
			}

			unit_euler_axis_buildplan(-current_location, -current_velocity, velocity_limit, acceleration_limit, plan);
			plan->initial_p *= -1.0f;
			plan->initial_v *= -1.0f;
			plan->accel_a *= -1.0f;
			plan->decel_a *= -1.0f;
		}
		else
		{
			real estimated_p = stop_t * (plan->initial_v / 2.0f) + plan->initial_p;

			if (estimated_p < 0.0f)
			{
				match_assert(THIS_FILE, 2244, plan->initial_p > -1e-03f);
				match_assert(THIS_FILE, 2245, plan->initial_v < 0);

				plan->accel_a = 0.0f;
				plan->accel_t = 0.0f;
				plan->decel_a = plan->initial_v * plan->initial_v / (2.0f * plan->initial_p);
				plan->decel_t = -plan->initial_v / plan->decel_a;
				plan->coast_t = 0.0f;
			}
			else
			{
				real t;
				real actual_t;
				real allowed_t;

				if (stop_by_accelerating)
				{
					t = square_root(estimated_p / acceleration_limit);
				}
				else
				{
					real t0;
					real t1;
					real a = -acceleration_limit;
					real b = 2.0f * plan->initial_v;
					real c = estimated_p;
					real disc = b * b - 4.0f * a * c;

					match_assert(THIS_FILE, 2296, disc >= 0);

					t0 = (-b - square_root(disc)) / (2.0f * a);
					t1 = (-b + square_root(disc)) / (2.0f * a);

					if (t0 >= 0.0f && (t1 < 0.0f || t0 < t1))
					{
						t = t0;
					}
					else
					{
						t = MAX(0.0f, t1);
					}
				}

				match_assert(THIS_FILE, 2311, t >= 0);

				if (velocity_limit > 0.0f)
				{
					if (stop_by_accelerating)
					{
						allowed_t = velocity_limit / acceleration_limit;
					}
					else
					{
						allowed_t = (velocity_limit + plan->initial_v) / acceleration_limit;
					}

					allowed_t = MAX(0.0f, allowed_t);
					actual_t = MIN(t, allowed_t);
				}
				else
				{
					allowed_t = actual_t = t;
				}

				plan->accel_a = -acceleration_limit;
				plan->decel_a = acceleration_limit;

				if (stop_by_accelerating)
				{
					plan->accel_t = actual_t + stop_t;
					plan->decel_t = actual_t;
				}
				else
				{
					plan->accel_t = actual_t;
					plan->decel_t = actual_t + stop_t;
				}

				if (actual_t < t)
				{
					real coasting_vel = plan->accel_a * plan->accel_t + plan->initial_v;
					real extra_d = coasting_vel * 2.0f * (t - actual_t) - (t - actual_t) * acceleration_limit * (t - actual_t);

					match_assert(THIS_FILE, 2397, coasting_vel < 0);
					plan->coast_t = extra_d / coasting_vel;
					match_assert(THIS_FILE, 2399, plan->coast_t >= 0);
					match_assert(THIS_FILE, 2400, plan->coast_t + actual_t >= t);
				}
				else
				{
					plan->coast_t = 0.0f;
				}
			}
		}

		match_assert(THIS_FILE, 2409, REAL_MAX != plan->accel_a);
		match_assert(THIS_FILE, 2410, REAL_MAX != plan->accel_t);
		match_assert(THIS_FILE, 2411, REAL_MAX != plan->coast_t);
		match_assert(THIS_FILE, 2412, REAL_MAX != plan->decel_a);
		match_assert(THIS_FILE, 2413, REAL_MAX != plan->decel_t);
	}
}

static void unit_euler_axis_couple(euler_axis_plan *plan1, euler_axis_plan *plan2, real velocity_limit, real acceleration_limit)
{
	real t_extension;
	euler_axis_plan *adjust_plan = NULL;

	if (!plan1->stopped && !plan2->stopped)
	{
		real complete_t1 = plan1->accel_t + plan1->coast_t + plan1->decel_t;
		real complete_t2 = plan2->accel_t + plan2->coast_t + plan2->decel_t;

		if (plan1->accel_t > 0.0f && complete_t1 < complete_t2)
		{
			adjust_plan = plan1;
			t_extension = complete_t2 - complete_t1;
		}
		else if (plan2->accel_t > 0.0f && complete_t2 < complete_t1)
		{
			adjust_plan = plan2;
			t_extension = complete_t1 - complete_t2;
		}
	}

	if (adjust_plan)
	{
		real a;
		real b;
		real c;
		real disc;
		real t_chop;

		match_assert(THIS_FILE, 2491, t_extension > 0);

		a = acceleration_limit;
		b = (adjust_plan->coast_t + t_extension) * acceleration_limit;
		c = -t_extension * fabs(adjust_plan->accel_a * adjust_plan->accel_t + adjust_plan->initial_v);
		disc = b * b - 4.0f * a * c;
		match_assert(THIS_FILE, 2513, disc >= 0);
		t_chop = (-b + square_root(disc)) / (2.0f * a);
		t_chop = MIN(t_chop, MIN(adjust_plan->accel_t, adjust_plan->decel_t));

		if (t_chop > 0.0f)
		{
			real new_coasting_vel = (adjust_plan->accel_t - t_chop) * adjust_plan->accel_a + adjust_plan->initial_v;

			if (fabs(new_coasting_vel) < _real_epsilon)
			{
				adjust_plan->stopped = true;
				adjust_plan->accel_t = 0.0f;
				adjust_plan->decel_t = 0.0f;
				adjust_plan->coast_t = 0.0f;
			}
			else
			{
				real dist_before = 2.0f * new_coasting_vel * t_chop + t_chop * adjust_plan->accel_a * t_chop;
				real new_coast_time = dist_before / new_coasting_vel;

				adjust_plan->accel_t -= t_chop;
				adjust_plan->decel_t -= t_chop;
				adjust_plan->coast_t = new_coast_time;
				match_assert(THIS_FILE, 2545, (adjust_plan->accel_t >= 0) && (adjust_plan->decel_t >= 0));
			}
		}
	}
}

static bool unit_euler_axis_doplan(euler_axis_plan *plan, real delta_t, real current_location, real *out_location, real current_velocity, real *out_velocity)
{
	bool stopped = plan->stopped;
	real cur_location = current_location;
	real cur_velocity = current_velocity;

	if (!stopped)
	{
		real cur_t = delta_t;
		real t;

		if (cur_t > 0.0f && plan->accel_t > 0.0f)
		{
			t = MIN(cur_t, plan->accel_t);
			cur_location = cur_velocity * t + plan->accel_a * t * t / 2.0f + cur_location;
			cur_velocity = plan->accel_a * t + cur_velocity;
			cur_t -= t;
		}

		if (cur_t > 0.0f && plan->coast_t > 0.0f)
		{
			t = MIN(cur_t, plan->coast_t);
			cur_location = cur_velocity * t + cur_location;
			cur_t -= t;
		}

		if (cur_t > 0.0f && plan->decel_t > 0.0f)
		{
			t = MIN(cur_t, plan->decel_t);
			cur_location = cur_velocity * t + plan->decel_a * t * t / 2.0f + cur_location;
			cur_velocity = plan->decel_a * t + cur_velocity;
			cur_t -= t;
		}

		if (cur_t > 0.0f)
		{
			stopped = true;
		}
	}

	*out_location = cur_location;
	*out_velocity = cur_velocity;

	return stopped;
}

bool unit_has_animation_to_enter_seat(long unit_index, long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	bool success = false;

	if (seat_index >= 0 && seat_index < vehicle_definition->unit.seats.count)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.type == _object_type_vehicle)
		{
			success = true;
		}
		else
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);

			if (unit_test_seat(unit_index, seat->label.m_id))
			{
				success = true;
			}
		}
	}

	return success;
}

static bool unit_test_seat(long unit_index, string_id mode_name)
{
	unit_datum *unit = unit_get(unit_index);
	bool success = unit->object.animation.has_mode(mode_name);

	return success;
}

bool unit_set_or_test_weapon_label(long unit_index, string_id weapon_label, bool change_flag)
{
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	if (!change_flag)
	{
		success = c_animation2_weapon_navigator().set_weapon(&unit->object.animation, weapon_label);
	}
	else
	{
		success = unit->unit.animation.weapon.set_weapon(&unit->object.animation, weapon_label);

		if (!success)
		{
			c_animation2_weapon_type_definition *weapon_type = unit->object.animation.find_weapon_type(weapon_label);

			if (weapon_type)
			{
				unit_animation_set_seat(unit_index, weapon_type->m_default_mode_name, false);
				success = unit->unit.animation.weapon.set_weapon(&unit->object.animation, weapon_type->m_name);
				match_assert(THIS_FILE, 3153, success);
				unit_animation_update_impulses_on_graph_change(unit_index);
			}
		}

		unit_animation_update_impulses_on_weapon_change(unit_index);
	}

	return success;
}

short unit_animation_update_navigators(long unit_index)
{
	static profile_section profile_section_unit_update_navigators = { "unit_update_navigators", NONE, true };

	short result = _unit_animation_result_none;

	profile_enter(profile_section_unit_update_navigators);

	{
		unit_datum *unit = unit_get(unit_index);
		unit_animation_update_data *data = &unit->unit.animation_update;
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		long desired_base_seat_index = NONE;
		long new_seat = NONE;
		bool force_new_state = false;
		long desired_state_index = data->state_desired;

		if (unit->object.parent_object_index == NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			switch (unit->unit.animation.desired_seat)
			{
			case _string_id_asleep:
				desired_base_seat_index = _string_id_asleep;
				break;
			case _string_id_alert:
				desired_base_seat_index = _string_id_alert;
				break;
			case _string_id_combat:
				desired_base_seat_index = data->crouching ? _string_id_crouch : _string_id_stand;
				break;
			case _string_id_stand:
				desired_base_seat_index = _string_id_stand;
				break;
			case _string_id_flee:
				desired_base_seat_index = _string_id_flee;
				break;
			case _string_id_flaming:
				desired_base_seat_index = _string_id_flaming;
				break;
			case _string_id_stunned:
				desired_base_seat_index = _string_id_stunned;
				break;
			}

			if (unit->unit.flaming_death_delay > 0)
			{
				desired_base_seat_index = _string_id_flaming;
			}

			match_assert(THIS_FILE, 3218, desired_base_seat_index!=NONE);

			if (unit->unit.player_index != NONE && magic_base_animation_seat_index != NONE)
			{
				desired_base_seat_index = magic_base_animation_seat_index;
			}

			if (unit->unit.magic_seat_index != NONE)
			{
				desired_base_seat_index = unit->unit.magic_seat_index;
			}

			if (unit->object.animation.get_mode_name() != desired_base_seat_index && unit_animation_state_interruptable(unit_index, desired_state_index))
			{
				new_seat = desired_base_seat_index;
			}
		}

		if (unit->unit.animation.soft_ping.valid() &&
			unit_animation_update(unit_index, &unit->unit.animation.soft_ping) == _animation_will_restart_on_next_frame)
		{
			unit->unit.animation.soft_ping.reset();
		}

		if (unit->object.animation.valid())
		{
			short animation_update_result = unit_animation_update(unit_index, &unit->object.animation.m_impulse);
			animation const *animation = unit->object.animation.get_animation();

			if (animation_update_result == _animation_key_frame)
			{
			}
			else if (animation_update_result == _animation_will_restart_on_next_frame || animation && animation->frame_count == 1)
			{
				switch (unit->object.animation.get_state_name())
				{
				case _string_id_ejection:
					unit_action_finished(unit_index, _unit_action_vehicle_ejection);
					break;
				case _string_id_board:
					unit_action_finished(unit_index, _unit_action_vehicle_board);
					break;
				case _string_id_user_animation:
					unit_stop_custom_animation(unit_index, desired_base_seat_index);
					force_new_state = true;
					break;
				case _string_id_leap_start:
					result = _unit_animation_result_jump;
					desired_state_index = _string_id_leap_airborne;
					break;
				case _string_id_opening:
				case _string_id_closing:
					unit->object.animation.set_frame_time(unit->object.animation.get_frame_time() - 1.0f);
					break;
				case _string_id_landing_dead:
				{
					bool destroy = false;

					if (TEST_FLAG(unit_definition->unit.flags, _unit_is_destroyed_after_dying_bit))
					{
						if (TEST_FLAG(unit->object.flags, _object_at_rest_bit))
						{
							destroy = true;
						}
						else if (unit->object.type == _object_type_biped)
						{
							biped_datum *biped = biped_get(unit_index);
							biped_definition *biped_definition = biped_definition_get(biped->definition_index);

							if (!TEST_FLAG(biped->biped.flags, _biped_airborne_bit) || TEST_FLAG(biped_definition->biped.flags, _biped_has_no_dying_airborne_bit))
							{
								destroy = true;
							}
						}
					}

					if (destroy)
					{
						unit_destroy(unit_index);
					}
					else
					{
						if (unit->object.type == _object_type_biped)
						{
							biped_start_limp_body_physics(unit_index);
						}

						SET_FLAG(unit->unit.animation.flags, _unit_animation_ignore_translation_bit, true);
						unit->object.animation.set_frame_time(unit->object.animation.get_frame_time() - 1.0f);
					}
					break;
				}
				case _string_id_exit:
					unit_action_finished(unit_index, _unit_action_vehicle_exit);
					new_seat = _string_id_stand;
					desired_state_index = _string_id_airborne;
					break;
				case _string_id_enter:
					unit_action_finished(unit_index, _unit_action_vehicle_enter);
					break;
				}

				if (!unit_animation_state_loops(unit_index))
				{
					force_new_state = true;
				}
			}
		}

		if (unit->unit.animation.action.valid())
		{
			switch (unit_animation_update(unit_index, &unit->unit.animation.action))
			{
			case _animation_key_frame:
				switch (unit->unit.animation.action.get_impulse_name(&unit->object.animation))
				{
				case _string_id_melee:
				case _string_id_leap_melee:
				case _string_id_melee_1sthit:
				case _string_id_melee_2ndhit:
				case _string_id_melee_3rdhit:
				case _string_id_melee_airborne:
				case _string_id_melee_1sthit2idle:
				case _string_id_melee_2ndhit2idle:
					unit_cause_melee_damage(unit_index, false, NONE, NONE, NONE, NONE, NULL);
					break;
				}
				break;
			case _animation_will_restart_on_next_frame:
			case _animation_looped:
				if (!unit_animation_action_loops(unit_index))
				{
					unit->unit.animation.action.reset();
					object_start_interpolation(unit_index, 6);
				}
				break;
			}

			switch (unit->unit.animation.action.get_impulse_name(&unit->object.animation))
			{
			default:
				break;
			}
		}

		if (new_seat != unit->object.animation.get_mode_name() && new_seat != NONE)
		{
			unit_animation_set_seat(unit_index, (string_id)new_seat, true);
		}

		if (force_new_state ||
			desired_state_index != unit->object.animation.get_state_name() && unit_animation_state_interruptable(unit_index, desired_state_index))
		{
			unit_animation_set_state(unit_index, (string_id)desired_state_index);
		}
	}

	profile_exit(profile_section_unit_update_navigators);

	return result;
}

void unit_adjust_projectile_ray(long unit_index, real_point3d *origin, real_vector3d *forward, real *inherited_velocity, bool offset_origin, bool offset_aim)
{
	unit_datum *unit = unit_get(unit_index);

	if (offset_aim)
	{
		*forward = unit->unit.aiming_vector;
	}

	if (offset_origin)
	{
		real_point3d camera_position;
		real_vector3d camera_to_origin;

		unit_get_camera_position(unit_index, &camera_position);
		vector_from_points3d(&camera_position, origin, &camera_to_origin);
		point_from_line3d(&camera_position, forward, (dot_product3d(&camera_to_origin, forward)), origin);
	}

	{
		real_vector3d owner_velocity;

		object_get_velocities(unit_index, &owner_velocity, NULL);
		*inherited_velocity = dot_product3d(forward, &owner_velocity);
	}
}

void unit_unzoom(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	long user_index = user_index_from_unit_index(unit_index);

	if (user_index != NONE && unit->unit.current_zoom_level != NONE)
	{
		long current_weapon_index = unit_get_current_weapon(unit_index);

		if (current_weapon_index != NONE)
		{
			weapon_definition *weapon_definition = weapon_definition_get(weapon_get(current_weapon_index)->definition_index);

			if (weapon_definition->weapon.zoom_out_sound.index != NONE)
			{
				unspatialized_impulse_sound_new(weapon_definition->weapon.zoom_out_sound.index, 1.0f);
			}
		}
	}

	unit->unit.current_zoom_level = NONE;
	unit->unit.desired_zoom_level = NONE;
	unit->unit.integrated_night_vision_power = 0.0f;
	player_control_unzoom(user_index);
}

short unit_get_zoom_level(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.current_zoom_level;
}

real unit_get_zoom_magnification(long unit_index, short zoom_level)
{
	real magnification = 1.0f;
	long weapon_index = unit_get_current_weapon(unit_index);

	if (weapon_index != NONE)
	{
		magnification = weapon_get_zoom_magnification(weapon_index, zoom_level);
	}

	return magnification;
}

static bool unit_integrated_night_vision_is_active(long unit_index)
{
	bool active = false;
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.current_zoom_level != NONE)
	{
		long current_weapon_index = unit_get_current_weapon(unit_index);

		if (current_weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(current_weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (TEST_FLAG(weapon_definition->weapon.flags, _weapon_enables_unit_integrated_night_vision_bit))
			{
				active = true;
			}
		}
	}

	return active;
}

void unit_render_debug(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	char text[256];

	if (debug_objects_unit_vectors)
	{
		real_point3d head_position;
		real_point3d body_position;

		unit_get_camera_position(unit_index, &head_position);
		object_get_origin(unit_index, &body_position);
		body_position.z += 0.1f;
		OLD_render_debug_vector(true, &head_position, &unit->unit.looking_vector, 1.2f * unit->object.bounding_sphere_radius, global_real_argb_blue);
		OLD_render_debug_vector(true, &head_position, &unit->unit.aiming_vector, 1.1f * unit->object.bounding_sphere_radius, global_real_argb_red);
		OLD_render_debug_vector(true, &body_position, &unit->object.forward, 1.0f * unit->object.bounding_sphere_radius, global_real_argb_white);
	}

	if (debug_objects_unit_seats)
	{
		long player_unit_index = USER_GET_UNIT_INDEX(render.user_index);

		if (player_unit_index != NONE)
		{
			short seat_index;

			for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
			{
				real_point3d entrance_point;
				real_point3d seat_point;
				real_point3d hint_point;

				if (unit_get_seat_entrance_point(player_unit_index, unit_index, seat_index, &entrance_point, &seat_point, &hint_point))
				{
					OLD_render_debug_point(true, &entrance_point, 0.25f, global_real_argb_red);
					OLD_render_debug_point(true, &seat_point, 0.25f, global_real_argb_blue);
					OLD_render_debug_point(true, &hint_point, 0.25f, global_real_argb_yellow);
				}
			}
		}
	}

	if (debug_objects_unit_mouth_apeture)
	{
		real_point3d head_point;

		unit_get_head_position(unit_index, &head_point);
		OLD_render_debug_string_at_point(&head_point, csprintf(text, "%.2f", unit->unit.mouth_aperture), global_real_argb_orange);
	}

	if (debug_objects_unit_firing)
	{
		real_point3d head_point;
		long weapon_index = unit_get_current_weapon(unit_index);
		bool unit_firing = false;
		bool weapon_user_busy = false;
		bool weapon_fire = false;

		unit_get_head_position(unit_index, &head_point);
		unit_firing = TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			weapon_fire = TEST_FLAG(weapon->weapon.control_flags, _weapon_control_primary_trigger_bit);
			weapon_user_busy = TEST_FLAG(weapon->weapon.control_flags, _weapon_control_user_busy_bit);
		}

		OLD_render_debug_string_at_point(&head_point, csprintf(text, "%s %s %s", unit_firing ? "unit-fire" : "", weapon_fire ? "weapon-fire" : "", weapon_user_busy ? "weapon-user-busy" : ""), global_real_argb_blue);
	}

	if (debug_objects_unit_state)
	{
		real_point3d text_point;
		char line[256];
		animation const *animation;
		char const *mode_string;
		char const *state_string;
		char const *weapon_class_string;
		char const *weapon_type_string;
		c_animation2_weapon_class_definition *weapon_class;
		c_animation2_weapon_type_definition *weapon_type;

		unit_get_head_position(unit_index, &text_point);
		mode_string = string_id_get_string_const(unit->object.animation.get_mode_name());
		state_string = string_id_get_string_const(unit->object.animation.get_state_name());
		weapon_class_string = "~";
		weapon_type_string = "~";
		weapon_class = NULL;
		weapon_type = NULL;
		unit->unit.animation.weapon.get_classes(&unit->object.animation, &weapon_class, &weapon_type);

		if (weapon_class)
		{
			weapon_class_string = string_id_get_string_const(weapon_class->m_name);
		}

		if (weapon_type)
		{
			weapon_type_string = string_id_get_string_const(weapon_type->m_name);
		}

		string_id_get_string_const(unit->object.animation.get_state_name());
		text_point.z += 0.1f;
		csprintf(line, " mode= %s:%s:%s:%s \r\n", mode_string, weapon_class_string, weapon_type_string, state_string);
		animation = unit->object.animation.get_animation();

		if (animation)
		{
			text_point.z += 0.05f;
			csprintf(line, "%s base= %s \r\n", line, animation->name.get_string());
		}

		animation = unit->unit.animation.action.get_animation(&unit->object.animation);

		if (animation)
		{
			text_point.z += 0.05f;
			csprintf(line, "%s over= %s \r\n", line, animation->name.get_string());
		}

		animation = unit->unit.animation.soft_ping.get_animation(&unit->object.animation);

		if (animation)
		{
			text_point.z += 0.05f;
			csprintf(line, "%s ping= %s \r\n", line, animation->name.get_string());
		}

		if (TEST_FLAG(unit->unit.animation.flags, _unit_animation_showing_acceleration_bit))
		{
			csprintf(line, "%s accel= i:%.01f  j:%.01f  k:%.01f \r\n", line, unit->unit.seat_acceleration.i, unit->unit.seat_acceleration.j, unit->unit.seat_acceleration.k);
		}

		OLD_render_debug_string_at_point(&text_point, line, global_real_argb_green);
	}
}

void unit_abort_animation(long unit_index)
{
	unit_animation_set_state(unit_index, _string_id_idle);
}

short unit_find_nearby_seat(long unit_index, long parent_unit_index, short *parent_seat_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_datum *parent_unit = unit_get(parent_unit_index);
	unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	short return_seat_type = _unit_nearby_seat_result_none;
	short return_seat_index = NONE;

	if (!TEST_FLAG(parent_unit->object.damage_flags, _object_dead_bit) &&
		!TEST_FLAG(parent_unit->unit.flags, _unit_not_enterable_by_player_bit))
	{
		short seat_index;
		real best_seat_distance = REAL_MAX;
		bool best_seat_driver = false;

		for (seat_index = 0; seat_index < parent_unit_definition->unit.seats.count; seat_index++)
		{
			real_point3d entrance_point;
			real_point3d seat_point;
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, seat_index, unit_seat);

			if (unit_get_seat_entrance_point(unit_index, parent_unit_index, seat_index, &entrance_point, &seat_point, NULL))
			{
				real entrance_distance = distance3d(&entrance_point, &unit->object.bounding_sphere_center);
				real seat_distance = distance3d(&seat_point, &unit->object.bounding_sphere_center);
				real distance = MIN(entrance_distance, seat_distance);

				if (distance < 1.0f)
				{
					short this_seat_type = _unit_nearby_seat_result_none;

					if (TEST_FLAG(seat->flags, _unit_seat_not_valid_without_driver_bit) && parent_unit->unit.driver_object_index == NONE)
					{
					}
					else if (seat->label.m_id == NONE)
					{
					}
					else if (unit_test_seat(unit_index, seat->label.m_id))
					{
						long seat_occupant_unit_index = NONE;

						if (unit_can_enter_seat(unit_index, parent_unit_index, seat_index, &seat_occupant_unit_index))
						{
							this_seat_type = _unit_nearby_seat_result_empty;
						}
						else if (seat_occupant_unit_index != NONE)
						{
							unit_datum *occupant_unit = unit_get(seat_occupant_unit_index);

							if (occupant_unit->unit.actor_index != NONE && ai_try_vehicle_eviction(occupant_unit->unit.actor_index, unit_index, false))
							{
								this_seat_type = _unit_nearby_seat_result_occupied_by_friend;
							}
						}
					}

					if (this_seat_type > _unit_nearby_seat_result_none)
					{
						bool this_seat_driver = TEST_FLAG(seat->flags, _unit_seat_is_driver_bit);
						real distance_multiplier = 1.0f;
						bool replace = false;

						if (best_seat_driver && !this_seat_driver)
						{
							distance_multiplier = 1.5f;
						}

						if (return_seat_index == NONE)
						{
							replace = true;
						}
						else if (this_seat_type > return_seat_type)
						{
							replace = true;
						}
						else if (distance * distance_multiplier < best_seat_distance)
						{
							replace = true;
						}

						if (replace)
						{
							return_seat_type = this_seat_type;
							return_seat_index = seat_index;
							best_seat_driver = this_seat_driver;
							best_seat_distance = distance;
						}
					}
				}
			}
		}
	}

	match_assert(THIS_FILE, 4050, parent_seat_index != NULL);
	*parent_seat_index = return_seat_index;

	return return_seat_type;
}

long unit_seat_get_occupant(long unit_index, short seat_index)
{
	long result = NONE;
	unit_datum const *parent_unit = unit_get(unit_index);
	long child_object_index = parent_unit->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_datum const *child_object = object_get(child_object_index);

		if (TEST_MASK(FLAG(child_object->object.type), _object_mask_unit))
		{
			unit_datum const *child_unit = (unit_datum const *)child_object;

			if (child_unit->unit.parent_seat_index == seat_index)
			{
				result = child_object_index;
				break;
			}
		}

		child_object_index = child_object->object.next_object_index;
	}

	return child_object_index;
}

unit_seat *unit_get_current_seat(long unit_index)
{
	unit_seat *result = NULL;
	unit_datum const *unit = unit_get(unit_index);

	if (unit->unit.parent_seat_index != NONE)
	{
		object_datum const *parent_object = object_get(unit->object.parent_object_index);

		if (TEST_MASK(FLAG(parent_object->object.type), _object_mask_unit))
		{
			unit_datum const *parent_unit = (unit_datum const *)parent_object;
			unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);

			result = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);
		}
	}

	return result;
}

bool unit_can_enter_seat(long unit_index, long parent_unit_index, short seat_index, long *occupant_unit_index_reference)
{
	long next_object_index;
	unit_datum *parent_unit = unit_get(parent_unit_index);
	unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, seat_index, unit_seat);
	long occupant_unit_index = NONE;
	bool can_enter_seat = true;
	bool boarding_seat = TEST_FLAG(seat->flags, _unit_seat_boarding_bit);
	bool has_riders = false;

	if (unit_index == parent_unit_index)
	{
		can_enter_seat = false;
	}

	next_object_index = parent_unit->object.first_child_object_index;

	while (next_object_index != NONE)
	{
		object_datum *child_object = object_get(next_object_index);

		if (TEST_MASK(FLAG(child_object->object.type), _object_mask_unit))
		{
			unit_datum *unit = unit_get(unit_index);

			has_riders = true;

			if (unit_get(next_object_index)->unit.parent_seat_index == seat_index)
			{
				can_enter_seat = false;
				occupant_unit_index = next_object_index;
			}
			else if (unit->unit.player_index != NONE)
			{
				if (game_team_is_enemy(unit->object.owner_team_index, child_object->object.owner_team_index))
				{
					if (!boarding_seat)
					{
						can_enter_seat = false;
						break;
					}
				}
				else if (boarding_seat)
				{
					can_enter_seat = false;
					break;
				}
			}
		}

		next_object_index = child_object->object.next_object_index;
	}

	if (occupant_unit_index_reference)
	{
		*occupant_unit_index_reference = occupant_unit_index;
	}

	if (!has_riders && boarding_seat)
	{
		can_enter_seat = false;
	}

	return can_enter_seat;
}

static void unit_animation_ping_or_kill(long unit_index, bool died, bool feign_death, bool died_flying, bool ignore_hard_pings, bool force_hard_pings, real angle, short damage_part, real_vector2d *alignment_vector)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	long damage_type;
	long damage_direction;
	bool soft;
	bool hard;

	if (died)
	{
		feign_death = false;
		soft = true;
		hard = unit_definition->unit.hard_death_threshold > 0.0f && unit->object.current_body_damage > unit_definition->unit.hard_death_threshold;
	}
	else if (feign_death)
	{
		died = true;
		soft = true;
		hard = false;
	}
	else
	{
		soft = unit->object.current_body_damage > unit_definition->unit.soft_ping_threshold || unit->object.current_shield_damage > unit_definition->unit.soft_ping_threshold;
		hard = unit->object.current_body_damage > unit_definition->unit.hard_ping_threshold && !ignore_hard_pings && !TEST_FLAG(unit->unit.flags, _unit_ignore_hard_pings_bit);
	}

	if (force_hard_pings)
	{
		soft = hard = true;
	}

	damage_type = died ?
		(hard ? _animation_damage_type_hard_kill : _animation_damage_type_soft_kill) :
		(hard ? _animation_damage_type_hard_ping : _animation_damage_type_soft_ping);

	if (fabs(angle) < _pi / 4.0f)
	{
		damage_direction = _animation_damage_direction_back;
	}
	else if (fabs(angle) > _pi * 0.6875f)
	{
		damage_direction = _animation_damage_direction_front;
	}
	else if (angle > 0.0f)
	{
		damage_direction = _animation_damage_direction_left;
	}
	else
	{
		damage_direction = _animation_damage_direction_right;
	}

	if (game_is_multiplayer() && damage_part == _damage_part_head && hard && died)
	{
		damage_direction = _animation_damage_direction_left;
	}

	if (damage_part == NONE)
	{
		damage_part = 0;
	}

	if (hard || died)
	{
		long seat_name = _string_id_stand;
		long state_name = died ? _string_id_landing_dead : _string_id_h_ping;
		bool interrupt;

		if (died && unit->object.type == _object_type_biped)
		{
			biped_datum *biped = biped_get(unit_index);
			biped_definition *biped_definition = biped_definition_get(biped->definition_index);

			if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit) && !TEST_FLAG(biped_definition->biped.flags, _biped_has_no_dying_airborne_bit))
			{
				state_name = _string_id_airborne_dead;
			}
		}

		interrupt = false;

		if (!died && (TEST_FLAG(unit->object.damage_flags, _object_dead_bit) || unit->object.parent_object_index != NONE))
		{
			interrupt = false;
		}
		else if (died ||
			unit_animation_state_interruptable(unit_index, state_name) ||
			unit->object.animation.get_state_name() == _string_id_h_ping && unit->object.animation.get_frame_time() > unit_definition->unit.runtime_hard_ping_minimum_interrupt_ticks)
		{
			interrupt = true;
		}

		if (interrupt)
		{
			unit_animation_set_seat_and_state(unit_index, (string_id)seat_name, (string_id)state_name, true);

			if (state_name != _string_id_airborne_dead)
			{
				unit_set_ping_or_kill_impulse(unit_index, (string_id)seat_name, damage_type, damage_direction, damage_part);

				if (unit->object.animation.valid())
				{
					animation const *animation = unit->object.animation.get_animation();

					object_start_interpolation(unit_index, 3);
					unit->unit.animation.flags |= FLAG(_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit);

					if (died)
					{
						if (died_flying || feign_death)
						{
							unit->unit.weapon_drop_delay_ticks = 0;
						}
						else
						{
							unit->unit.weapon_drop_delay_ticks = (char)_random_range(get_global_random_seed_address(), THIS_FILE, 4491, animation->frame_count >> 2, (animation->frame_count >> 2) + (animation->frame_count >> 1));
							unit->unit.weapon_drop_delay_ticks = MAX(unit->unit.weapon_drop_delay_ticks, 1);
						}

						SET_FLAG(unit->unit.animation.flags, _unit_animation_fallen_on_front_bit, damage_direction == _animation_damage_direction_back);
					}
				}
				else if (died)
				{
					SET_FLAG(unit->unit.animation.flags, _unit_animation_ignore_translation_bit, true);
					SET_FLAG(unit->unit.animation.flags, _unit_animation_fallen_on_front_bit, false);

					if (TEST_FLAG(unit_definition->unit.flags, _unit_is_destroyed_after_dying_bit))
					{
						unit_destroy(unit_index);
					}
				}
			}

			if (alignment_vector &&
				!TEST_FLAG(unit_definition->unit.flags, _unit_does_not_reorient_during_pings_bit) &&
				unit->object.type == _object_type_biped &&
				unit->object.parent_object_index == NONE)
			{
				real_vector2d adjusted_alignment_vector;

				switch (damage_direction)
				{
				case _animation_damage_direction_back:
					adjusted_alignment_vector = *alignment_vector;
					break;
				case _animation_damage_direction_front:
					negate_vector2d(alignment_vector, &adjusted_alignment_vector);
					break;
				case _animation_damage_direction_left:
					set_real_vector2d(&adjusted_alignment_vector, -alignment_vector->j, alignment_vector->i);
					break;
				case _animation_damage_direction_right:
					set_real_vector2d(&adjusted_alignment_vector, alignment_vector->j, -alignment_vector->i);
					break;
				default:
					match_halt(THIS_FILE, 4538);
				}

				unit_align_facing(unit_index, &adjusted_alignment_vector);
			}
		}
	}
	else if (soft)
	{
		if (!unit->unit.animation.soft_ping.valid() || unit->unit.animation.soft_ping.get_frame_time() > unit_definition->unit.runtime_soft_ping_minimum_interrupt_ticks)
		{
			unit_set_ping_or_kill_impulse(unit_index, _string_id_invalid, damage_type, damage_direction, damage_part);
		}
	}
}

static void unit_set_ping_or_kill_impulse(long unit_index, string_id mode_name, long damage_type, long damage_direction, long damage_part)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation2_graph_definition *graph = unit->object.animation.get_graph();
	string_id desired_state = _string_id_invalid;
	string_id impulse_name = _string_id_default;
	c_animation2_impulse_navigator *impulse;
	long damage_impulse_index;

	if (damage_type_string_id_list[damage_type] == _string_id_s_ping)
	{
		unit_animation_find_parallel_impulse(unit_index, &unit->unit.animation.soft_ping, _string_id_s_ping);
		impulse = &unit->unit.animation.soft_ping;
	}
	else
	{
		if (damage_type == _animation_damage_type_hard_ping)
		{
			desired_state = _string_id_h_ping;
		}
		else
		{
			desired_state = _string_id_landing_dead;
			impulse_name = damage_type_string_id_list[damage_type];
		}

		unit_animation_set_seat_and_state(unit_index, mode_name, desired_state, true);

		if (impulse_name != _string_id_default)
		{
			unit->object.animation.next_impulse(&unit->unit.animation.weapon, impulse_name, NULL);
		}

		impulse = &unit->object.animation.m_impulse;
	}

	damage_impulse_index = impulse->get_impulse_index();
	damage_impulse_index = graph->impulse_find_impulse(damage_impulse_index, damage_direction_string_id_list[damage_direction]);

	if (damage_impulse_index != NONE)
	{
		damage_impulse_index = graph->impulse_find_impulse(damage_impulse_index, damage_part_string_id_list[damage_part]);

		if (damage_impulse_index != NONE)
		{
			long animation_index = graph->impulse_get_animation(damage_impulse_index, &unit->unit.animation.weapon);

			if (animation_index != NONE)
			{
				c_animation2_rig_definition *rig = NULL;

				unit->object.animation.get_graph_classes(NULL, &rig);

				if (rig)
				{
					animation_index = rig->animation_choose_random_permutation(animation_index, true);
				}
			}

			impulse->force_animation(animation_index);
		}
	}
}

void unit_impulse(long unit_index, real_point3d const *origin, real_vector3d const *velocity, real mass)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	s_model_definition *model_definition = model_definition_get(unit_definition->object.model.index);

	if (model_definition->physics.index != NONE)
	{
		physics_definition *physics = physics_definition_get(model_definition->physics.index);
		real scale = mass / physics->mass;

		unit->object.translational_velocity.i += scale * velocity->i;
		unit->object.translational_velocity.j += scale * velocity->j;
		unit->object.translational_velocity.k += scale * velocity->k;
	}
}

void unit_handle_weapon_state_change(long unit_index, long new_weapon_state)
{
	short action_index = NONE;

	switch (new_weapon_state)
	{
	case _weapon_state_idle:
		action_index = _unit_action_unused5;
		break;
	case _weapon_state_primary_reload:
		action_index = _unit_action_weapon_primary_reload;
		break;
	case _weapon_state_secondary_reload:
		action_index = _unit_action_weapon_secondary_reload;
		break;
	case _weapon_state_primary_chamber:
		action_index = _unit_action_weapon_primary_chamber;
		break;
	case _weapon_state_secondary_chamber:
		action_index = _unit_action_weapon_secondary_chamber;
		break;
	case _weapon_state_primary_recoil:
		action_index = _unit_action_weapon_primary_recoil;
		break;
	case _weapon_state_secondary_recoil:
		action_index = _unit_action_weapon_secondary_recoil;
		break;
	case _weapon_state_primary_charged:
		action_index = _unit_action_weapon_primary_charged;
		break;
	case _weapon_state_secondary_charged:
		action_index = _unit_action_weapon_secondary_charged;
		break;
	}

	if (action_index != NONE)
	{
		unit_action_submit(unit_index, action_index);
	}
}

void unit_damage_aftermath(long unit_index, damage_data *damage_data, unsigned long being_damaged_flags, real shield_damage, real body_damage, short body_part)
{
	static profile_section profile_section_unit_damage_aftermath = { "unit_damage_aftermath", NONE, true };

	profile_enter(profile_section_unit_damage_aftermath);

	{
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);
		damage_definition *damage_definition = &damage_effect_definition->damage;
		unit_datum *damage_owner_unit;
		real total_damage = shield_damage + body_damage;
		bool died = TEST_FLAG(being_damaged_flags, _object_being_damaged_body_depleted_bit);
		bool feign_death = false;
		bool died_flying = false;

		if (debug_damage_taken && unit->unit.player_index != NONE)
		{
			char const *attacker_name = "<unknown>";
			char const *effect_name = "<unknown>";

			if (damage_data->owner_object_index != NONE)
			{
				object_datum *owner_object = object_get(damage_data->owner_object_index);
				object_definition *owner_definition = object_definition_get(owner_object->definition_index);

				attacker_name = tag_name_strip_path(tag_get_name(owner_definition->object.model.index));
			}

			if (damage_data->definition_index != NONE)
			{
				effect_name = tag_name_strip_path(tag_get_name(damage_data->definition_index));
			}

			console_printf("p%d: body %.2f shld %.2f from %s %s", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index), body_damage, shield_damage, attacker_name, effect_name);
		}

		{
			real recent_damage = unit->object.recent_body_damage + unit->object.recent_shield_damage;

			if (recent_damage > 0.0f)
			{
				unit->unit.last_damage_category = damage_definition->category;
				unit->unit.delayed_damage_timer = 45;
				unit->unit.delayed_damage_peak = MAX(unit->unit.delayed_damage_peak, recent_damage);

				if (damage_data->owner_object_index != NONE)
				{
					unit->unit.delayed_damage_attacker_object_index = damage_data->owner_object_index;
				}
			}
		}

		if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
		{
			unit->unit.active_camouflage -= damage_definition->active_camouflage_damage;

			if (unit->unit.active_camouflage < 0.0f)
			{
				unit->unit.active_camouflage = 0.0f;
			}
		}

		died_flying = died && damage_definition->instantaneous_acceleration >= 2.0f;

		if (!died &&
			TEST_FLAG(unit->unit.flags, _unit_feign_death_allowed_bit) &&
			unit_definition->unit.feign_death_threshold > 0.0f &&
			unit_definition->unit.feign_death_time > 0.0f &&
			unit->object.body_vitality > 0.0f &&
			unit->object.recent_body_damage > unit_definition->unit.feign_death_threshold)
		{
			real feign_death_time = _real_random_range(get_global_random_seed_address(), THIS_FILE, 4711, 0.0f, 1.0f) + unit_definition->unit.feign_death_time;

			feign_death = true;
			SET_FLAG(unit->object.damage_flags, _object_dead_bit, true);
			unit->unit.feign_death_timer = (short)MAX(1.0f, (feign_death_time * TICKS_PER_SECOND));
			match_assert(THIS_FILE, 4718, unit->unit.feign_death_timer > 0);
		}

		if (TEST_FLAG(damage_data->flags, _damage_silent_bit) ||
			!died && !feign_death && TEST_FLAG(unit->object.damage_flags, _object_dead_bit) ||
			TEST_FLAG(unit->unit.flags, _unit_impervious_bit) ||
			TEST_FLAG(damage_definition->flags, _damage_does_not_ping_units_bit))
		{
		}
		else
		{
			real_vector2d direction;
			bool angle_valid;
			real_vector2d facing;
			bool ignore_hard_pings;
			bool force_hard_pings;
			real angle;

			direction = *(real_vector2d *)&damage_data->direction;
			facing = *(real_vector2d *)&unit->object.forward;
			ignore_hard_pings = false;
			force_hard_pings = false;
			angle_valid = false;
			angle = 0.0f;

			if (normalize2d(&direction) > 0.0f && normalize2d(&facing) > 0.0f)
			{
				angle = signed_angle_between_vectors2d(&direction, &facing);
				angle_valid = true;
			}

			if (TEST_FLAG(unit_definition->unit.flags, _unit_resists_pings_bit) && !TEST_FLAG(damage_definition->flags, _damage_pings_resistant_units_bit))
			{
				ignore_hard_pings = true;
			}

			if (unit->unit.flaming_death_delay > 0)
			{
				ignore_hard_pings = true;
			}

			if (TEST_FLAG(being_damaged_flags, _object_being_damaged_region_destroyed_bit) ||
				TEST_FLAG(being_damaged_flags, _object_being_damaged_force_hard_ping_bit))
			{
				force_hard_pings = true;
			}

			unit_animation_ping_or_kill(unit_index, died, feign_death, died_flying, ignore_hard_pings, force_hard_pings, angle, body_part, angle_valid ? &direction : NULL);
		}

		{
			long attacking_player_index = damage_data->owner_player_index;
			long damaged_player_index = unit->unit.player_index;
			bool player_damaged = damaged_player_index != NONE;
			bool player_damaged_player = attacking_player_index != NONE && damaged_player_index != NONE;

			if (player_damaged_player)
			{
				game_engine_player_damaged_player(attacking_player_index, damaged_player_index, TEST_FLAG(being_damaged_flags, _object_being_damaged_by_friendly_bit));
			}
		}

		if (damage_data->owner_player_index != NONE || damage_data->owner_object_index != NONE)
		{
			unit_record_damage(unit_index, total_damage, damage_definition->category, died, damage_data->owner_player_index, damage_data->owner_team_index, damage_data->owner_object_index);
		}

		if (!TEST_FLAG(damage_data->flags, _damage_silent_bit) &&
			(TEST_FLAG(being_damaged_flags, _object_being_damaged_body_depleted_bit) || body_damage > 0.0f || shield_damage > 0.0f))
		{
			unit_make_damage_sound(unit_index, damage_data, died | feign_death, TEST_FLAG(being_damaged_flags, _object_being_damaged_killed_instantly_bit), body_damage, shield_damage);
		}

		if (body_damage > 0.0f || shield_damage > 0.0f)
		{
			unit_unzoom(unit_index);
		}

		damage_owner_unit = unit_try_and_get(damage_data->owner_object_index);

		if (unit->unit.actor_index != NONE || damage_owner_unit && damage_owner_unit->unit.actor_index != NONE)
		{
			if (died)
			{
				ai_handle_death(unit_index, damage_data->owner_object_index, damage_definition->category);
			}
			else if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
			{
				ai_handle_damage(unit_index, damage_data->owner_object_index, damage_definition->category, total_damage, &damage_data->direction, false);
			}
		}

		if (unit->unit.player_index != NONE && damage_definition->stun > 0.0f && (game_is_multiplayer() || stun_enable))
		{
			short minimum_ticks;
			short new_stun_ticks;
			short maximum_ticks;
			s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
			real damage_stun = damage_definition->stun * damage_data->scale;
			real maximum_stun = damage_definition->maximum_stun * damage_data->scale;

			if (damage_stun < 0.0f)
			{
				damage_stun = 0.0f;
			}

			if (maximum_stun < 0.0f)
			{
				maximum_stun = 0.0f;
			}

			if (maximum_stun >= 1.0f)
			{
				maximum_stun = 1.0f;
			}

			if (unit->unit.body_stun < maximum_stun)
			{
				unit->unit.body_stun += damage_stun;

				if (unit->unit.body_stun > maximum_stun)
				{
					unit->unit.body_stun = maximum_stun;
				}
			}

			new_stun_ticks = (short)(damage_definition->stun_time * TICKS_PER_SECOND);
			minimum_ticks = (short)(player_information->minimum_stun_time * TICKS_PER_SECOND);
			maximum_ticks = (short)(player_information->maximum_stun_time * TICKS_PER_SECOND);

			if (unit->unit.body_stun_ticks < minimum_ticks)
			{
				unit->unit.body_stun_ticks = minimum_ticks;
			}

			unit->unit.body_stun_ticks += new_stun_ticks;

			if (unit->unit.body_stun_ticks > maximum_ticks)
			{
				unit->unit.body_stun_ticks = maximum_ticks;
			}
		}

		if (died || feign_death)
		{
			unit_died(unit_index, feign_death);
		}
	}

	profile_exit(profile_section_unit_damage_aftermath);
}

void unit_record_damage(long unit_index, real damage, short damage_category, bool died, long owner_player_index, short owner_team_index, long owner_object_index)
{
	short attacker_index;

	unit_datum *unit = unit_get(unit_index);
	bool attacker_exists = false;
	long timestamp = game_time_get();

	for (attacker_index = 0; attacker_index < MAXIMUM_ATTACKERS_PER_UNIT; attacker_index++)
	{
		if ((owner_player_index != NONE && unit->unit.attackers[attacker_index].damage_owner_player_index == owner_player_index) ||
			unit->unit.attackers[attacker_index].damage_owner_object_index == owner_object_index)
		{
			unit->unit.attackers[attacker_index].damage_inflicted += damage;
			unit->unit.attackers[attacker_index].game_time_stamp = timestamp;
			attacker_exists = true;
		}
	}

	if (!attacker_exists)
	{
		short best_new_attacker_index = NONE;

		for (attacker_index = 0; attacker_index < MAXIMUM_ATTACKERS_PER_UNIT; attacker_index++)
		{
			if (unit->unit.attackers[attacker_index].game_time_stamp == NONE)
			{
				best_new_attacker_index = attacker_index;
				break;
			}
		}

		if (best_new_attacker_index == NONE)
		{
			short most_important_attacker_index = 0;

			for (attacker_index = 1; attacker_index < MAXIMUM_ATTACKERS_PER_UNIT; attacker_index++)
			{
				if (unit->unit.attackers[attacker_index].damage_inflicted > unit->unit.attackers[most_important_attacker_index].damage_inflicted)
				{
					most_important_attacker_index = attacker_index;
				}
			}

			best_new_attacker_index = NONE;

			for (attacker_index = 0; attacker_index < MAXIMUM_ATTACKERS_PER_UNIT; attacker_index++)
			{
				if (attacker_index != most_important_attacker_index &&
					(best_new_attacker_index == NONE || unit->unit.attackers[attacker_index].game_time_stamp < unit->unit.attackers[best_new_attacker_index].game_time_stamp))
				{
					best_new_attacker_index = attacker_index;
				}
			}

			match_assert(THIS_FILE, 4948, best_new_attacker_index!=NONE);
		}

		unit->unit.attackers[best_new_attacker_index].damage_owner_object_index = owner_object_index;
		unit->unit.attackers[best_new_attacker_index].damage_owner_player_index = owner_player_index;
		unit->unit.attackers[best_new_attacker_index].damage_inflicted = damage;
		unit->unit.attackers[best_new_attacker_index].game_time_stamp = timestamp;
	}

	if (died && owner_team_index != NONE && game_team_is_enemy(unit->object.owner_team_index, owner_team_index))
	{
		unit_datum *enemy_unit = NULL;
		long enemy_unit_index = NONE;

		if (owner_player_index != NONE)
		{
			player_datum *player = player_get(owner_player_index);

			if (player->unit_index != NONE)
			{
				enemy_unit_index = player->unit_index;
				enemy_unit = unit_get(player->unit_index);
			}
		}

		if (!enemy_unit)
		{
			enemy_unit_index = owner_object_index;
			enemy_unit = unit_try_and_get(owner_object_index);
		}

		if (enemy_unit)
		{
			if (damage_category == _damage_category_vehicle)
			{
				if (enemy_unit->unit.driver_object_index != NONE)
				{
					enemy_unit_index = enemy_unit->unit.driver_object_index;
					enemy_unit = unit_get(enemy_unit->unit.driver_object_index);
				}
			}
			else if (enemy_unit->unit.gunner_object_index != NONE)
			{
				enemy_unit_index = enemy_unit->unit.gunner_object_index;
				enemy_unit = unit_get(enemy_unit->unit.gunner_object_index);
			}

			if (!TEST_FLAG(enemy_unit->object.damage_flags, _object_dead_bit))
			{
				long current_time = game_time_get();

				if (enemy_unit->unit.killing_spree_last_time == NONE || enemy_unit->unit.killing_spree_last_time + 120 < current_time)
				{
					enemy_unit->unit.killing_spree_count = 0;
				}

				enemy_unit->unit.killing_spree_count += 1;
				enemy_unit->unit.killing_spree_last_time = current_time;

				if (ai_handle_killing_spree(enemy_unit_index, enemy_unit->unit.killing_spree_count))
				{
					enemy_unit->unit.killing_spree_count = 0;
				}
			}
		}
	}
}

short unit_test_spawning(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	short result = 0;

	if (!TEST_FLAG(unit->unit.flags, _unit_spawned_actors_bit))
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);

		if (unit_definition->unit.spawned_actor_variant.index != NONE)
		{
			result = _random_range(get_global_random_seed_address(), THIS_FILE, 5039, unit_definition->unit.spawn_actor_lower_bound, unit_definition->unit.spawn_actor_upper_bound + 1);

			if (result > 0)
			{
				result = actors_spawn_from_unit(unit_index, unit_definition->unit.spawned_actor_variant.index, result, (unit_definition->unit.spawn_throw_velocity) * SECONDS_PER_TICK);
			}

			SET_FLAG(unit->unit.flags, _unit_spawned_actors_bit, true);
		}
	}

	return result;
}

void unit_destroy(long unit_index)
{
	object_destroy(unit_index);
	unit_test_spawning(unit_index);
}

void unit_died(long unit_index, bool feigned)
{
	static profile_section profile_section_unit_died = { "unit_died", NONE, true };

	unit_datum *unit;

	profile_enter(profile_section_unit_died);

	unit = unit_get(unit_index);

	if (!feigned)
	{
		unit->unit.feign_death_timer = 0;
	}
	else
	{
		match_assert(THIS_FILE, 5077, unit->unit.feign_death_timer > 0);
	}

	if (feigned)
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);

		bool feign_death_again = _real_random(get_global_random_seed_address(), THIS_FILE, 5090) < unit_definition->unit.feign_death_repeat_chance;

		SET_FLAG(unit->unit.flags, _unit_feign_death_allowed_bit, feign_death_again);
	}
	else
	{
		object_set_garbage(unit_index, true);

		if (unit->unit.player_index != NONE)
		{
			player_died(unit->unit.player_index);
			unit->unit.player_index = NONE;
		}

		if (unit->unit.actor_index != NONE)
		{
			actor_datum *actor = actor_get(unit->unit.actor_index);

			unit->unit.fake_squad_index = actor->meta.squad_index;
			actor_died(unit->unit.actor_index);
			unit->unit.actor_index = NONE;
		}

		if (unit->unit.swarm_actor_index != NONE)
		{
			actor_datum *actor = actor_get(unit->unit.swarm_actor_index);

			unit->unit.fake_squad_index = actor->meta.squad_index;
			actor_swarm_unit_died(unit->unit.swarm_actor_index, unit_index);
			unit->unit.swarm_actor_index = NONE;
		}

		unit->unit.time_of_death = game_time_get();
	}

	SET_FLAG(unit->unit.flags, _unit_actively_controlled_bit, false);
	SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, false);
	unit->unit.control_flags = 0;

	if (unit->unit.current_weapon_index != NONE)
	{
		weapon_owner_update(unit_get_current_weapon(unit_index), 0, 0.0f);
	}

	unit_stop_running_blindly(unit_index);

	if (unit->object.parent_object_index != NONE)
	{
		if (unit->unit.parent_seat_index != NONE)
		{
			unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
		}
		else
		{
			unit_detach_from_parent(unit_index);
		}
	}

	unit->unit.speech.queued.priority = 0;
	unit_drop_inventory_weapons(unit_index);
	unit_drop_current_equipment(unit_index);
	unit_drop_grenades(unit_index);

	if (unit->unit.weapon_drop_delay_ticks == 0)
	{
		unit_action_submit(unit_index, _unit_action_weapon_drop);
	}

	unit->unit.animation.action.reset();
	unit->unit.melee_attack_state = 0;

	if (unit_action_executing(unit_index, _unit_action_grenade))
	{
		unit_action_interrupted(unit_index, _unit_action_grenade);
	}

	profile_exit(profile_section_unit_died);
}

void unit_get_head_position(long unit_index, real_point3d *head_position)
{
	object_marker head_marker;

	object_get_markers_by_string_id(unit_index, _string_id_head, &head_marker, 1);
	*head_position = head_marker.matrix.position;
}

void unit_get_camera_position(long unit_index, real_point3d *camera_position)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit->object.parent_object_index == NONE && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit) && unit->object.type == _object_type_biped)
	{
		biped_get_sight_position(unit_index, _unit_estimate_none, NULL, NULL, NULL, camera_position);
	}
	else if (unit->object.parent_object_index == NONE)
	{
		if (unit->unit.gunner_object_index == NONE)
		{
			object_marker head_marker;

			object_get_markers_by_string_id(unit_index, _string_id_head, &head_marker, 1);
			*camera_position = head_marker.matrix.position;
		}
		else
		{
			object_marker camera_marker;
			unit_datum *gunner_unit = unit_get(unit->unit.gunner_object_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, gunner_unit->unit.parent_seat_index, unit_seat);

			object_get_markers_by_string_id(unit_index, seat->marker_name.m_id, &camera_marker, 1);
			*camera_position = camera_marker.matrix.position;
		}
	}
	else
	{
		object_datum *parent_object = object_get(unit->object.parent_object_index);

		*camera_position = parent_object->object.position;

		if (TEST_MASK(FLAG(parent_object->object.type), _object_mask_unit) && unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent_unit = (unit_datum *)parent_object;
			struct unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);
			object_marker camera_marker;

			if (parent_unit->object.type != _object_type_vehicle || seat->camera.marker_name.m_string[0])
			{
				object_get_markers_by_name(unit->object.parent_object_index, seat->camera.marker_name.m_string, &camera_marker, 1);
				*camera_position = camera_marker.matrix.position;
			}
		}
	}
}

void unit_estimate_position(long unit_index, short estimate_mode, real_point3d const *body_position, real_vector3d *desired_facing, real_vector3d *desired_gun_offset, real_point3d *estimated_position)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 5291, body_position && estimated_position);
	match_assert(THIS_FILE, 5292, (estimate_mode >= 0) && (estimate_mode < NUMBER_OF_UNIT_ESTIMATE_POSITION_MODES));

	if (unit->object.parent_object_index == NONE &&
		!TEST_FLAG(unit->object.damage_flags, _object_dead_bit) &&
		unit->object.type == _object_type_biped)
	{
		biped_get_sight_position(unit_index, estimate_mode, body_position, desired_facing, desired_gun_offset, estimated_position);
	}
	else
	{
		real_point3d current_body_position;
		real_vector3d offset_vector;
		bool found_position = false;

		if (unit->object.type == _object_type_biped && unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);

			if (parent_object->object.type == _object_type_vehicle)
			{
				long surface_index = vehicle_find_pathfinding_surface_index(unit->object.parent_object_index, &current_body_position);

				if (surface_index != NONE)
				{
					found_position = true;
				}
			}
		}

		if (!found_position)
		{
			object_get_origin(unit_index, &current_body_position);
			found_position = true;
		}

		unit_get_camera_position(unit_index, estimated_position);
		vector_from_points3d(&current_body_position, body_position, &offset_vector);
		point_from_line3d(estimated_position, &offset_vector, 1.0f, estimated_position);
	}
}

void unit_get_center_of_mass(long unit_index, real_point3d *center_of_mass)
{
	object_marker center_of_mass_marker;

	object_get_markers_by_string_id(unit_index, _string_id_body, &center_of_mass_marker, 1);
	*center_of_mass = center_of_mass_marker.matrix.position;
}

long unit_get_aiming_unit_index(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
			unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (TEST_FLAG(seat->flags, _unit_seat_is_invisible_bit) || TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit))
			{
				unit_index = unit->object.parent_object_index;
			}
		}
	}

	return unit_index;
}

void unit_get_aiming_vector(long unit_index, real_vector3d *aiming_vector)
{
	*aiming_vector = unit_get(unit_index)->unit.aiming_vector;
}

void unit_get_looking_vector(long unit_index, real_vector3d *looking_vector)
{
	*looking_vector = unit_get(unit_index)->unit.looking_vector;
}

void unit_get_facing_vector(long unit_index, real_vector3d *facing_vector)
{
	object_get_orientation(unit_index, facing_vector, NULL);
}

bool unit_adjust_first_person_camera(long unit_index, real_vector3d *aiming_vector)
{
	unit_datum *unit = unit_get(unit_index);
	bool adjusted = false;

	if (unit->unit.player_index != NONE && unit->object.parent_object_index != NONE)
	{
		vehicle_datum *parent_unit = vehicle_try_and_get(unit->object.parent_object_index);

		if (parent_unit)
		{
			vehicle_definition *parent_unit_definition = vehicle_definition_get(parent_unit->definition_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (!TEST_FLAG(seat->flags, _unit_seat_has_third_person_camera_bit))
			{
				real_matrix4x3 unit_matrix;

				cross_product3d(&parent_unit->object.up, global_right3d, &unit_matrix.forward);

				if (normalize3d(&unit_matrix.forward) == 0.0f)
				{
					cross_product3d(&parent_unit->object.up, global_down3d, &unit_matrix.forward);
					normalize3d(&unit_matrix.forward);
				}

				matrix4x3_rotation_from_vectors(&unit_matrix, &unit_matrix.forward, &parent_unit->object.up);
				matrix4x3_transform_normal(&unit_matrix, aiming_vector, aiming_vector);
				adjusted = true;
			}
		}
	}

	return adjusted;
}

bool unit_clip_to_aiming_bounds(long unit_index, real_vector3d *vector, bool use_aiming_screen)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;
	bool aiming = use_aiming_screen ? unit->unit.animation.aiming_with_euler_screen : unit->unit.animation.looking_with_euler_screen;
	real_rectangle2d *bounds = use_aiming_screen ? &unit->unit.animation.aiming_screen_bounds : &unit->unit.animation.looking_screen_bounds;

	match_assert_valid_real_normal3d(THIS_FILE, 5636, vector);

	if (aiming)
	{
		real_matrix4x3 matrix;
		real_euler_angles2d relative_aiming_angles;

		matrix.scale = 1.0f;
		object_get_orientation(unit_index, &matrix.forward, &matrix.up);
		cross_product3d(&matrix.up, &matrix.forward, &matrix.left);
		matrix.position = *global_origin3d;

		{
			real_vector3d relative_vector;

			matrix4x3_inverse_transform_normal(&matrix, vector, &relative_vector);

			match_assert_valid_real_vector3d(THIS_FILE, 5654, &relative_vector);
			euler_angles2d_from_vector3d(&relative_aiming_angles, &relative_vector);
		}

		match_assert_valid_real(THIS_FILE, 5657, relative_aiming_angles.pitch);
		match_assert_valid_real(THIS_FILE, 5658, relative_aiming_angles.yaw);

		if (relative_aiming_angles.yaw < bounds->x0)
		{
			relative_aiming_angles.yaw = bounds->x0;
			result = true;
		}
		else if (relative_aiming_angles.yaw > bounds->x1)
		{
			relative_aiming_angles.yaw = bounds->x1;
			result = true;
		}

		if (relative_aiming_angles.pitch < bounds->y0)
		{
			relative_aiming_angles.pitch = bounds->y0;
			result = true;
		}
		else if (relative_aiming_angles.pitch > bounds->y1)
		{
			relative_aiming_angles.pitch = bounds->y1;
			result = true;
		}

		if (result)
		{
			real_vector3d relative_vector;

			match_assert_valid_real(THIS_FILE, 5689, relative_aiming_angles.pitch);
			match_assert_valid_real(THIS_FILE, 5690, relative_aiming_angles.yaw);
			vector3d_from_euler_angles2d(&relative_vector, &relative_aiming_angles);

			match_assert_valid_real_vector3d(THIS_FILE, 5693, &relative_vector);
			matrix4x3_transform_normal(&matrix, &relative_vector, vector);
			match_assert_valid_real_vector3d(THIS_FILE, 5695, vector);
		}
	}

	return result;
}

long unit_inventory_get_weapon(long unit_index, short inventory_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit_get_weapon(unit, inventory_index);
}

short unit_inventory_next_grenade(long unit_index, short current_index, short delta)
{
	short index;
	unit_datum *unit = unit_get(unit_index);
	short next_index = NONE;

	if (current_index == NONE)
	{
		current_index = 0;
	}

	match_assert(THIS_FILE, 5722, current_index>=0 && current_index<NUMBER_OF_UNIT_GRENADE_TYPES);

	index = current_index;

	do
	{
		if (unit->unit.grenade_counts[index] > 0)
		{
			next_index = index;

			if (index != current_index || delta == 0)
			{
				break;
			}
		}

		if (delta < 0)
		{
			index = index == 0 ? NUMBER_OF_UNIT_GRENADE_TYPES - 1 : index - 1;
		}
		else
		{
			index = index == NUMBER_OF_UNIT_GRENADE_TYPES - 1 ? 0 : index + 1;
		}
	}
	while (index != current_index);

	return next_index;
}

short unit_inventory_next_weapon(long unit_index, short current_index, short delta)
{
	return unit_weapon_next_index(unit_index, current_index, delta);
}

bool unit_ai_melee_attack_begin(long unit_index, bool continuous, real_vector2d const *alignment_vector)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	bool airborne = false;
	bool success = false;

	if (!unit_animation_busy(unit_index))
	{
		if (unit->object.type == _object_type_biped)
		{
			biped_datum *biped = (biped_datum *)unit;

			airborne = TEST_FLAG(biped->biped.flags, _biped_airborne_bit);
		}

		if (continuous)
		{
			unit_animation_set_state(unit_index, _string_id_melee_continuous);
		}
		else
		{
			unit_action_request request;
			string_id current_state = unit->object.animation.get_state_name();
			long animation_name = NONE;

			if (current_state == _string_id_leap_airborne)
			{
				animation_name = _string_id_leap_melee;
			}
			else if (airborne || current_state == _string_id_airborne)
			{
				animation_name = _string_id_melee_airborne;
			}
			else
			{
				animation_name = _string_id_melee;
			}

			request.type = _unit_action_melee;
			request.melee.animation_name = animation_name;
			unit_action_submit(unit_index, request);
		}

		if (unit->unit.animation.action.valid() || continuous)
		{
			if (alignment_vector)
			{
				unit_align_facing(unit_index, alignment_vector);
			}

			if (continuous)
			{
				unit->unit.melee_attack_state = _unit_melee_attack_state_continuous;
				unit->unit.melee_continuous_damage_effect_timer = 0;
			}
			else
			{
				unit->unit.melee_attack_state = _unit_melee_attack_state_single;
			}

			if (TEST_FLAG(unit_definition->unit.flags, _unit_melee_attack_is_fatal_bit))
			{
				unit_animation_set_state(unit_index, _string_id_landing_dead);
			}

			success = true;
		}
	}

	return success;
}

bool unit_leap_begin(long unit_index, real_vector2d const *alignment_vector)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;

	if (!unit_animation_busy(unit_index))
	{
		bool airborne = false;

		if (unit->object.type == _object_type_biped)
		{
			biped_datum *biped = (biped_datum *)unit;

			airborne = TEST_FLAG(biped->biped.flags, _biped_airborne_bit);
		}

		if (!airborne && unit_animation_set_state(unit_index, _string_id_leap_start))
		{
			if (alignment_vector)
			{
				unit_align_facing(unit_index, alignment_vector);
			}

			result = true;
		}
	}

	return result;
}

bool unit_controllable(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return TEST_FLAG(unit->unit.flags, _unit_controllable_bit);
}

void unit_set_controllable(long unit_index, bool controllable)
{
	unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->unit.flags, _unit_controllable_bit, controllable);
}

void unit_set_possessed(long unit_index, bool possessed)
{
	unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->unit.flags, _unit_possessed_by_recording_bit, possessed);
}

void unit_set_actively_controlled(long unit_index, bool actively_controlled)
{
	short weapon_slot;
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.actor_index != NONE || unit->unit.swarm_actor_index != NONE || unit->unit.player_index != NONE)
	{
		actively_controlled = true;
	}

	if (TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
		actively_controlled = false;
	}

	SET_FLAG(unit->unit.flags, _unit_actively_controlled_bit, actively_controlled);
	SET_FLAG(unit->unit.flags, _unit_controllable_bit, actively_controlled);

	for (weapon_slot = 0; weapon_slot < MAXIMUM_WEAPONS_PER_UNIT; weapon_slot++)
	{
		if (unit->unit.weapon_object_indices[weapon_slot] != NONE)
		{
			item_in_unit_inventory(unit->unit.weapon_object_indices[weapon_slot], NONE);
			item_in_unit_inventory(unit->unit.weapon_object_indices[weapon_slot], unit_index);
		}
	}

	unit_update_driver_and_gunner(unit_index);
}

bool unit_is_busy(long unit_index)
{
	return unit_animation_busy(unit_index);
}

void unit_scripting_set_emotion_animation(long unit_index, char const *animation_name)
{
}

void unit_scripting_enter_vehicle(long unit_index, long parent_unit_index, char const *seat_name)
{
	if (unit_index != NONE && parent_unit_index != NONE && strlen(seat_name) > 0)
	{
		string_id seat_name_id = string_id_exists(seat_name);
		unit_datum *unit = unit_get(unit_index);

		if (!TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		{
			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
			}

			if (unit->object.parent_object_index == NONE)
			{
				unit_datum *parent_unit = unit_get(parent_unit_index);
				unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
				short seat_index;

				for (seat_index = 0; seat_index < parent_unit_definition->unit.seats.count; seat_index++)
				{
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, seat_index, unit_seat);

					if (seat_name_id == seat->label.m_id &&
						!unit_seat_filled(parent_unit_index, seat_index) &&
						(unit->object.type == _object_type_vehicle || unit_test_seat(unit_index, seat->label.m_id)))
					{
						unit_action_request request;

						request.type = _unit_action_vehicle_enter;
						request.vehicle_enter.vehicle_index = parent_unit_index;
						request.vehicle_enter.seat_index = seat_index;
						unit_action_submit(unit_index, request);
						break;
					}
				}
			}
		}
	}
}

void unit_scripting_board_vehicle(long unit_index, char const *seat_name)
{
	if (strlen(seat_name) > 0)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);

			if (parent_object->object.type == _object_type_vehicle)
			{
				unit_datum *parent_unit = (unit_datum *)parent_object;
				unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
				string_id seat_label_id = string_id_exists(seat_name);
				short seat_index;

				for (seat_index = 0; seat_index < parent_unit_definition->unit.seats.count; seat_index++)
				{
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, seat_index, unit_seat);

					if (seat_label_id == seat->label.m_id)
					{
						unit_action_request request;

						request.type = _unit_action_vehicle_board;
						request.vehicle_enter.vehicle_index = unit->object.parent_object_index;
						request.vehicle_enter.seat_index = seat_index;
						unit_action_submit(unit_index, request);
						break;
					}
				}
			}
		}
	}
}

void unit_scripting_suspended(long unit_index, bool suspend)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->unit.flags, _unit_suspended_bit, suspend);
		unit->object.translational_velocity = *global_zero_vector3d;

		if (unit->object.type == _object_type_biped)
		{
			biped_datum *biped = biped_get(unit_index);

			SET_FLAG(biped->biped.flags, _biped_airborne_bit, false);
		}
	}
}

void unit_scripting_can_blink(long unit_index, bool can_blink)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->unit.flags, _unit_cannot_blink_bit, !can_blink);
	}
}

short vehicle_scripting_find_available_seats(long unit_index, char const *seat_substring_name, short seat_desire_type, short *seat_indices, short seat_max_indices)
{
	bool match_all;
	short seat_index;
	unit_datum *vehicle = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(vehicle->definition_index);
	short number_of_seats = 0;

	match_assert(THIS_FILE, 6130, seat_substring_name);
	match_assert(THIS_FILE, 6131, (seat_desire_type == NONE) || ((seat_desire_type >= 0) && (seat_desire_type < NUMBER_OF_VEHICLE_SEAT_DESIRE_TYPES)));

	match_all = !seat_substring_name || strlen(seat_substring_name) == 0;
	number_of_seats = 0;

	for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
	{
		char labelname[128];
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);

		if (number_of_seats >= seat_max_indices)
		{
			break;
		}

		string_id_get_string(seat->label.m_id, labelname);

		if (match_all || strstr(labelname, seat_substring_name))
		{
			bool desired = true;

			switch (seat_desire_type)
			{
			case _vehicle_seat_desire_any_non_driver:
				desired = !TEST_FLAG(seat->flags, _unit_seat_is_driver_bit);
				break;
			case _vehicle_seat_desire_gunner:
				desired = TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit);
				break;
			case _vehicle_seat_desire_passenger:
				desired = !TEST_FLAG(seat->flags, _unit_seat_is_driver_bit) && !TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit);
				break;
			case _vehicle_seat_desire_driver:
				desired = TEST_FLAG(seat->flags, _unit_seat_is_driver_bit);
				break;
			}

			if (desired && !unit_seat_filled(unit_index, seat_index))
			{
				seat_indices[number_of_seats++] = seat_index;
			}
		}
	}

	return number_of_seats;
}

short vehicle_scripting_load_magic(long unit_index, char const *seat_substring_name, long object_list_index)
{
	short entry_count = 0;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		short seat_indices[32];
		short seat_count = 0;

		seat_count = vehicle_scripting_find_available_seats(unit_index, seat_substring_name, NONE, seat_indices, NUMBEROF(seat_indices));

		{
			long object_list_reference_index;
			long object_index = object_list_get_first(object_list_index, &object_list_reference_index);

			while (object_index != NONE)
			{
				object_datum *object = object_get(object_index);

				if (TEST_FLAG(_object_mask_unit, object->object.type) && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
				{
					unit_datum *child_unit = (unit_datum *)object;
					short index;

					for (index = 0; index < seat_count; index++)
					{
						short seat_index = seat_indices[index];

						if (seat_index != NONE)
						{
							unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);

							if (child_unit->object.type == _object_type_vehicle || unit_test_seat(object_index, seat->label.m_id))
							{
								if (child_unit->object.parent_object_index != NONE && child_unit->unit.parent_seat_index != NONE)
								{
									unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
								}

								if (child_unit->object.parent_object_index == NONE)
								{
									unit_action_request request;

									request.type = _unit_action_vehicle_enter;
									request.vehicle_enter.vehicle_index = unit_index;
									request.vehicle_enter.seat_index = seat_index;

									if (unit_action_submit(object_index, request))
									{
										seat_indices[index] = NONE;
										entry_count++;
										break;
									}
								}
							}
						}
					}
				}

				object_index = object_list_get_next(object_list_index, &object_list_reference_index);
			}
		}
	}

	return entry_count;
}

void unit_scripting_open(long unit_index)
{
	unit_action_submit(unit_index, _unit_action_open);
}

void unit_scripting_close(long unit_index)
{
	unit_action_submit(unit_index, _unit_action_close);
}

short vehicle_scripting_unload(long unit_index, char const *seat_substring_name)
{
	short exit_count = 0;

	if (unit_index != NONE)
	{
		c_object_iterator<unit_datum> iterator;
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		bool any_seat_label = !seat_substring_name || strlen(seat_substring_name) == 0;

		iterator.begin(_object_mask_unit, 0);

		while (iterator.next())
		{
			unit_datum *child_unit = iterator.get_datum();

			if (child_unit->object.parent_object_index == unit_index)
			{
				char labelname[128];
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, child_unit->unit.parent_seat_index, unit_seat);

				string_id_get_string(seat->label.m_id, labelname);

				if ((any_seat_label || strstr(labelname, seat_substring_name)) && unit_action_submit(iterator.get_index(), _unit_action_vehicle_exit))
				{
					exit_count++;
				}
			}
		}
	}

	return exit_count;
}

void unit_scripting_doesnt_drop_items(long object_list_index)
{
	long object_list_reference_index;
	long unit_index;

	for (unit_index = object_list_get_first(object_list_index, &object_list_reference_index); unit_index != NONE; unit_index = object_list_get_next(object_list_index, &object_list_reference_index))
	{
		unit_datum *unit = unit_try_and_get(unit_index);

		if (unit)
		{
			SET_FLAG(unit->unit.flags, _unit_doesnt_drop_items_bit, true);
		}
	}
}

bool unit_scripting_vehicle_test_seat_list(long unit_index, char const *seat_name, long object_list_index)
{
	bool in_seat = false;

	if (unit_index != NONE)
	{
		short seat_index;
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		string_id seat_name_id = string_id_exists(seat_name);

		for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);

			if (seat_name_id == _string_id_invalid || seat_name_id == seat->label.m_id)
			{
				c_object_iterator<unit_datum> iterator;
				bool seat_filled_flag = false;

				iterator.begin(_object_mask_unit, 0);

				while (iterator.next())
				{
					unit_datum *child_unit = iterator.get_datum();

					if (child_unit->object.parent_object_index == unit_index && child_unit->unit.parent_seat_index == seat_index)
					{
						seat_filled_flag = true;
						break;
					}
				}

				if (seat_filled_flag)
				{
					long object_list_reference_index;
					long object_index;

					object_index = object_list_get_first(object_list_index, &object_list_reference_index);

					while (object_index != NONE && iterator.get_index() != object_index)
					{
						object_index = object_list_get_next(object_list_index, &object_list_reference_index);
					}

					if (iterator.get_index() == object_index)
					{
						in_seat = true;
					}
				}
			}
		}
	}

	return in_seat;
}

bool unit_scripting_vehicle_test_seat(long unit_index, char const *seat_name, long child_index)
{
	bool in_seat = false;

	if (unit_index != NONE && child_index != NONE)
	{
		short seat_index;
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		string_id seat_name_id = string_id_exists(seat_name);

		for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);

			if (seat_name_id == _string_id_invalid || seat_name_id == seat->label.m_id)
			{
				unit_datum *child_unit = unit_get(child_index);

				if (child_unit->object.parent_object_index == unit_index && child_unit->unit.parent_seat_index == seat_index)
				{
					in_seat = true;
					break;
				}
			}
		}
	}

	return in_seat;
}

void unit_scripting_exit_vehicle(long unit_index)
{
	unit_scripting_exit_vehicle2(unit_index, 0);
}

void unit_scripting_exit_vehicle2(long unit_index, short type)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			if (type == 0)
			{
				unit_action_submit(unit_index, _unit_action_vehicle_exit);
			}
			else if (type == 1)
			{
				unit_action_request request;

				request.type = _unit_action_vehicle_ejection;
				request.vehicle_ejection.kill = false;
				unit_action_submit(unit_index, request);
			}
			else if (type == 2)
			{
				unit_action_request request;

				request.type = _unit_action_vehicle_ejection;
				request.vehicle_ejection.kill = true;
				unit_action_submit(unit_index, request);
			}
			else
			{
				error(_error_silent, "HS WARNING: unit_exit_vehicle passed invalid argument %i", type);
			}
		}
	}
}

long unit_scripting_unit_riders(long unit_index)
{
	long object_list_index = NONE;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		object_list_index = object_list_new();

		if (object_list_index != NONE)
		{
			long child_index = unit->object.first_child_object_index;

			while (child_index != NONE)
			{
				object_datum *child = object_get(child_index);

				if (TEST_MASK(FLAG(child->object.type), _object_mask_unit))
				{
					unit_datum *child_unit = (unit_datum *)child;

					if (child_unit->unit.parent_seat_index != NONE)
					{
						object_list_add(object_list_index, child_index);
					}
				}

				child_index = child->object.next_object_index;
			}
		}
	}

	return object_list_index;
}

long unit_scripting_unit_driver(long unit_index)
{
	unit_datum *unit = unit_try_and_get(unit_index);
	long driver_unit_index = NONE;

	if (unit)
	{
		driver_unit_index = unit->unit.driver_object_index;
	}

	return driver_unit_index;
}

long unit_scripting_unit_gunner(long unit_index)
{
	unit_datum *unit = unit_try_and_get(unit_index);
	long gunner_unit_index = NONE;

	if (unit)
	{
		gunner_unit_index = unit->unit.gunner_object_index;
	}

	return gunner_unit_index;
}

bool unit_unsuspecting(long unit_index, real_point3d const *attacker)
{
	unit_datum *unit = unit_try_and_get(unit_index);

	if (unit && unit->object.type == _object_type_biped)
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);

		if (!TEST_FLAG(unit_definition->unit.flags, _unit_never_unsuspecting_bit))
		{
			real_vector3d attacker_to_unit;

			vector_from_points3d(attacker, &unit->object.bounding_sphere_center, &attacker_to_unit);

			if (dot_product3d(&attacker_to_unit, &unit->unit.looking_vector) > 0.0f || unit_get_seat_label(unit_index) == _string_id_asleep)
			{
				return true;
			}
		}
	}

	return false;
}

void unit_shield_sapping_update(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit->object.animation.get_state_name() == _string_id_shield_sapping)
	{
		animation const *animation = unit->object.animation.get_animation();

		if (unit->object.animation.get_frame_time() >= animation_loop_frame_index(animation))
		{
			c_data_iterator<player_datum> iterator;
			bool damaged = false;
			real radius = 4.0f;

			iterator.begin(player_data);

			while (iterator.next())
			{
				player_datum *player = iterator.m_datum;

				if (player->unit_index != NONE)
				{
					unit_datum *player_unit = unit_get(player->unit_index);

					if (distance_squared3d(&player_unit->object.bounding_sphere_center, &unit->object.bounding_sphere_center) < radius * radius)
					{
						damage_data damage;

						damage_data_new(&damage, unit_definition->unit.melee_damage.index);
						damage.owner_object_index = unit_index;
						object_cause_damage_simple(&damage, player->unit_index);
						damaged = true;
					}
				}
			}

			if (!damaged)
			{
				unit->unit.shield_sap_timeout += 1;

				if (unit->unit.shield_sap_timeout > 0)
				{
				}
			}
			else
			{
				unit->unit.shield_sap_timeout = 0;
			}
		}
	}
}

bool unit_overcharged(long unit_index)
{
	long weapon_index = unit_get_current_weapon(unit_index);

	if (weapon_index != NONE)
	{
		return weapon_overcharged(weapon_index);
	}

	return false;
}

long units_debug_get_next_unit(long unit_index)
{
	unit_datum *unit;
	long next_unit_index = NONE;

	if (unit_index != NONE)
	{
		c_object_iterator<unit_datum> iterator;

		iterator.begin(_object_mask_unit, 0);
		while (iterator.next())
		{
			if (iterator.get_index() == unit_index)
			{
				break;
			}
		}

		while (iterator.next())
		{
			unit = iterator.get_datum();

			if (unit->unit.actor_index == NONE &&
				unit->unit.swarm_actor_index == NONE &&
				!TEST_BIT(unit->object.damage_flags, _object_dead_bit))
			{
				next_unit_index = iterator.get_index();
				break;
			}
		}
	}

	if (next_unit_index == NONE)
	{
		c_object_iterator<unit_datum> iterator;

		iterator.begin(_object_mask_unit, 0);
		while (iterator.next())
		{
			unit = iterator.get_datum();

			if (unit->unit.actor_index == NONE &&
				unit->unit.swarm_actor_index == NONE &&
				!TEST_BIT(unit->object.damage_flags, _object_dead_bit))
			{
				next_unit_index = iterator.get_index();
				break;
			}
		}
	}

	return next_unit_index;
}

long units_debug_get_closest_unit(long unit_index)
{
	long next_unit_index = NONE;
	real next_unit_distance = REAL_MAX;
	c_object_iterator<biped_datum> iterator;

	iterator.begin(_object_mask_biped, 0);
	while (iterator.next())
	{
		biped_datum *unit = iterator.get_datum();

		if (iterator.get_index() != unit_index && !TEST_BIT(unit->object.damage_flags, _object_dead_bit))
		{
			real_point3d current_origin;
			real_point3d other_origin;
			real distance;

			if (unit_index != NONE)
			{
				object_get_origin(unit_index, &current_origin);
				object_get_origin(iterator.get_index(), &other_origin);
				distance = distance3d(&current_origin, &other_origin);
			}
			else
			{
				distance = 0.0f;
			}

			if (distance < next_unit_distance)
			{
				next_unit_index = iterator.get_index();
				next_unit_distance = distance;
			}
		}
	}

	return next_unit_index;
}

void unit_debug_ninja_rope(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	real const length = 25.0f;
	collision_result collision;
	real_point3d point;
	real_vector3d vector;

	unit_get_camera_position(unit_index, &point);
	scale_vector3d(&unit->unit.aiming_vector, length, &vector);

	collision_log_begin_user(THIS_FILE, 6825, _collision_user_debugging);

	if (collision_test_vector(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_back_facing_surfaces_bit), &point, &vector, unit_index, &collision) &&
		collision.plane.n.k > 0.95f)
	{
		collision.point.z += 0.25f;
		object_translate(unit_index, &collision.point, NULL);
	}

	collision_log_end_user(THIS_FILE, 6834);
}

bool unit_set_seat(long unit_index, char const *name)
{
	bool result = false;

	if (unit_animation_set_seat(unit_index, string_id_exists(name), true))
	{
		result = true;
	}

	return result;
}

bool unit_set_user_animation(long unit_index, char const *name, short index)
{
	unit_datum *unit = unit_get(unit_index);
	short animation_index = NONE;
	bool result = false;

	match_assert(THIS_FILE, 6863, index>=0 && index<NUMBER_OF_UNIT_USER_ANIMATIONS);

	if (animation_index != NONE)
	{
		unit->unit.user_animation_indices[index] = animation_index;
		result = true;
	}

	return result;
}

bool any_unit_is_dangerous(void)
{
	c_object_iterator<unit_datum> iterator;

	iterator.begin(_object_mask_unit, FLAG(_object_header_active_bit));
	while (iterator.next())
	{
		unit_datum *unit = iterator.get_datum();

		if ((unit->object.animation.get_state_name() == _string_id_landing_dead || unit->object.animation.get_state_name() == _string_id_airborne_dead) &&
			!TEST_BIT(unit->unit.animation.flags, _unit_animation_ignore_translation_bit))
		{
			return true;
		}
	}

	return false;
}

bool unit_can_see_point(long unit_index, real_point3d const *point, real theta)
{
	bool visible = false;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		real_point3d head_position;
		real_vector3d unit_to_point;

		unit_get_head_position(unit_index, &head_position);
		vector_from_points3d(&head_position, point, &unit_to_point);
		normalize3d(&unit_to_point);

		if (dot_product3d(&unit_to_point, &unit->unit.looking_vector) > cosine(theta))
		{
			visible = true;
		}
	}

	return visible;
}

bool unit_driven_by_ai(long unit_index)
{
	unit_datum *driver_unit = unit_get(unit_index);

	if (driver_unit->unit.driver_object_index != NONE)
	{
		driver_unit = unit_get(driver_unit->unit.driver_object_index);
	}

	return driver_unit->unit.actor_index != NONE;
}

bool unit_gunned_by_ai(long unit_index)
{
	unit_datum *gunner_unit = unit_get(unit_index);

	if (gunner_unit->unit.gunner_object_index != NONE)
	{
		gunner_unit = unit_get(gunner_unit->unit.gunner_object_index);
	}

	return gunner_unit->unit.actor_index != NONE;
}

void units_set_desired_flashlight_state(long object_list_index, bool state)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		if (unit_try_and_get(object_index))
		{
			unit_set_desired_flashlight_state(object_index, state);
		}
	}
}

void unit_set_desired_flashlight_state(long unit_index, bool state)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (state)
		{
			SET_FLAG(unit->unit.flags, _unit_desired_integrated_light_on_bit, true);
		}
		else
		{
			SET_FLAG(unit->unit.flags, _unit_desired_integrated_light_off_bit, true);
		}
	}
}

bool unit_get_current_flashlight_state(long unit_index)
{
	bool result = false;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		result = TEST_BIT(unit->unit.flags, _unit_integrated_light_on_bit);
	}

	return result;
}

static string_id unit_get_seat_label(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	string_id result;

	if (unit->object.parent_object_index == NONE || unit->unit.parent_seat_index == NONE)
	{
		result = unit->object.animation.get_mode_name();
	}
	else
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

		result = seat->label.m_id;
	}

	return result;
}

void unit_detach_from_parent(long object_index)
{
	unit_datum *unit = unit_get(object_index);

	if (unit->object.parent_object_index != NONE)
	{
		real_vector3d detach_velocity;

		{
			real_point3d parent_origin;
			real_point3d unit_origin;

			object_get_origin(unit->object.parent_object_index, &parent_origin);
			object_get_origin(object_index, &unit_origin);
			vector_from_points3d(&parent_origin, &unit_origin, &detach_velocity);
		}

		if (normalize3d(&detach_velocity) == 0.0f)
		{
			detach_velocity = unit->object.forward;
		}

		scale_vector3d(&detach_velocity, 0.6f / TICKS_PER_SECOND, &detach_velocity);
		object_detach(object_index);

		{
			real_point3d new_position = unit->object.position;

			scenario_ensure_point_within_world(&new_position);
			object_set_position(object_index, &new_position, NULL, NULL);
		}

		SET_FLAG(unit->object.flags, _object_at_rest_bit, false);
		SET_FLAG(unit->unit.flags, _unit_attached_melee_attack_bit, false);
		add_vectors3d(&detach_velocity, &unit->object.translational_velocity, &unit->object.translational_velocity);
		object_set_hidden(object_index, false);
		object_compute_node_matrices(object_index);
	}
}

bool unit_seat_filled(long parent_object_index, short seat_index)
{
	return unit_seat_get_occupant(parent_object_index, seat_index) != NONE;
}

bool unit_seat_is_driver(long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	bool driver = false;

	if (seat_index >= 0 && seat_index < vehicle_definition->unit.seats.count)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);

		driver = TEST_BIT(seat->flags, _unit_seat_is_driver_bit);
	}

	return driver;
}

bool unit_seat_is_gunner(long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	bool gunner = false;

	if (seat_index >= 0 && seat_index < vehicle_definition->unit.seats.count)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);

		gunner = TEST_BIT(seat->flags, _unit_seat_is_gunner_bit);
	}

	return gunner;
}

bool unit_seat_allow_noncombatants(long vehicle_index, short seat_index)
{
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	bool allow_noncombatants = false;

	if (seat_index >= 0 && seat_index < vehicle_definition->unit.seats.count)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);

		allow_noncombatants = TEST_BIT(seat->flags, _unit_seat_allow_noncombatants_bit);
	}

	return allow_noncombatants;
}

void unit_update_driver_and_gunner(long parent_object_index)
{
	unit_datum *parent_unit = unit_get(parent_object_index);
	unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
	long child_object_index = parent_unit->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);

		if (TEST_BIT(_object_mask_unit, child_object->object.type))
		{
			unit_datum *child_unit = (unit_datum *)child_object;

			if (child_unit->unit.parent_seat_index != NONE)
			{
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, child_unit->unit.parent_seat_index, unit_seat);

				if (TEST_BIT(seat->flags, _unit_seat_is_driver_bit) &&
					!TEST_BIT(parent_unit->unit.flags, _unit_actively_controlled_bit) &&
					parent_unit->unit.driver_object_index == NONE)
				{
					parent_unit->unit.driver_object_index = child_object_index;

					if (TEST_BIT(seat->flags, _unit_seat_is_gunner_bit) && parent_unit->unit.gunner_object_index == NONE)
					{
						parent_unit->unit.gunner_object_index = child_object_index;
					}
				}
				else if (TEST_BIT(seat->flags, _unit_seat_is_gunner_bit) &&
					(parent_unit->unit.gunner_object_index == NONE || parent_unit->unit.gunner_object_index == parent_unit->unit.driver_object_index))
				{
					parent_unit->unit.gunner_object_index = child_object_index;
				}
			}
		}

		child_object_index = child_object->object.next_object_index;
	}
}

static void unit_add_initial_weapons(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	short index;

	for (index = 0; index < unit_definition->unit.initial_weapons.count; index++)
	{
		unit_initial_weapon *initial_weapon = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.initial_weapons, index, unit_initial_weapon);

		if (initial_weapon->reference.index != NONE)
		{
			object_placement_data placement_data;
			long weapon_index;

			object_placement_data_new(&placement_data, initial_weapon->reference.index, unit_index);
			weapon_index = object_new(&placement_data);

			if (weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_index);

				if (game_is_multiplayer() && unit_has_weapon_definition_index(unit_index, weapon->definition_index))
				{
					object_delete(weapon_index);
				}
				else if (unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_normally))
				{
				}
				else
				{
					object_delete(weapon_index);
				}
			}
		}
	}
}

long unit_get_current_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return unit->unit.equipment_object_index;
}

bool unit_add_grenade_to_inventory(long unit_index, long equipment_index)
{
	equipment_datum *equipment = equipment_get(equipment_index);
	equipment_definition *equipment_definition = equipment_definition_get(equipment->definition_index);
	unit_datum *unit = unit_get(unit_index);
	bool success = false;
	s_game_globals_grenade *grenade = scenario_get_game_globals()->grenades.count != 0 ?
		TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, equipment_definition->equipment.grenade_type, s_game_globals_grenade) :
		NULL;

	match_assert(THIS_FILE, 7453, equipment_definition->equipment.powerup_type==_equipment_powerup_grenade);

	if (grenade && unit->unit.grenade_counts[equipment_definition->equipment.grenade_type] < grenade->maximum_count)
	{
		unit->unit.grenade_counts[equipment_definition->equipment.grenade_type] += 1;

		if (user_index_from_unit_index(unit_index) != NONE)
		{
			equipment_handle_pickup(equipment_index);
		}

		object_delete(equipment_index);
		success = true;
	}

	return success;
}

short unit_add_grenade_type_to_inventory(long unit_index, short grenade_type, short grenade_count)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 7480, grenade_count>=0);
	match_assert(THIS_FILE, 7481, (grenade_type >= 0) && (grenade_type < NUMBER_OF_UNIT_GRENADE_TYPES));

	unit->unit.grenade_counts[grenade_type] += grenade_count;
	unit->unit.desired_grenade_index = (char)grenade_type;
	unit->unit.current_grenade_index = (char)grenade_type;

	return unit->unit.grenade_counts[grenade_type];
}

bool unit_add_equipment_to_inventory(long unit_index, long equipment_index, short mode)
{
	equipment_datum *equipment = equipment_get(equipment_index);
	equipment_definition *equipment_definition = equipment_definition_get(equipment->definition_index);
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	match_assert(THIS_FILE, 7502, equipment_definition->equipment.powerup_type!=_equipment_powerup_none);
	match_assert(THIS_FILE, 7503, equipment_definition->equipment.powerup_type!=_equipment_powerup_grenade);

	if (unit->unit.equipment_object_index != NONE && mode == _unit_add_weapon_as_current_weapon)
	{
		object_delete(unit->unit.equipment_object_index);
		unit->unit.equipment_object_index = NONE;
	}

	if (unit->unit.equipment_object_index == NONE)
	{
		if (user_index_from_unit_index(unit_index) != NONE)
		{
			equipment_handle_pickup(equipment_index);
		}

		item_in_unit_inventory(equipment_index, unit_index);
		item_hide_inventory(equipment_index);
		unit->unit.equipment_object_index = equipment_index;
		success = true;
	}

	return success;
}

void unit_drop_current_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.equipment_object_index != NONE)
	{
		unit_drop_item(unit_index, unit->unit.equipment_object_index);
		unit->unit.equipment_object_index = NONE;
	}
}

void unit_delete_current_equipment(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.equipment_object_index != NONE)
	{
		object_delete(unit->unit.equipment_object_index);
		unit->unit.equipment_object_index = NONE;
	}
}

void unit_add_starting_profile_equipment(long unit_index, short starting_profile_index, bool reset)
{
	if (unit_index != NONE && starting_profile_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		scenario_starting_profile *profile = TAG_BLOCK_GET_ELEMENT(&scenario->starting_profiles, starting_profile_index, scenario_starting_profile);
		unit_datum *unit = unit_get(unit_index);

		if (reset)
		{
			unit_delete_all_weapons(unit_index);
			unit->object.shield_vitality = 0.0f;
			unit->object.body_vitality = 0.0f;

			for (long grenade_type = 0; grenade_type < NUMBER_OF_UNIT_GRENADE_TYPES; grenade_type++)
			{
				unit->unit.grenade_counts[grenade_type] = 0;
			}
		}

		{
			long starting_weapon_index;
			bool make_current = reset;

			for (starting_weapon_index = 0; starting_weapon_index < NUMBEROF(profile->starting_weapons); starting_weapon_index++)
			{
				if (profile->starting_weapons[starting_weapon_index].weapon.index != NONE)
				{
					long weapon_index = unit_create_starting_weapon(unit_index, &profile->starting_weapons[starting_weapon_index]);

					if (weapon_index != NONE)
					{
						long mode = make_current ? _unit_add_weapon_as_current_weapon : _unit_add_weapon_normally;

						if (unit_add_weapon_to_inventory(unit_index, weapon_index, (short)mode))
						{
							make_current = false;
						}
						else
						{
							error(_error_silent, "unit_add_equipment: could not attach starting weapon to unit");
							object_delete(weapon_index);
						}
					}
					else
					{
						error(_error_silent, "unit_add_equipment: could not create starting weapon");
					}
				}
			}
		}

		unit->object.shield_vitality += profile->starting_shield_damage;
		unit->object.body_vitality += profile->starting_health_damage;

		for (long grenade_type = 0; grenade_type < NUMBER_OF_UNIT_GRENADE_TYPES; grenade_type++)
		{
			match_assert(THIS_FILE, 7658, profile->starting_grenade_counts[grenade_type]>=0);
			unit->unit.grenade_counts[grenade_type] += profile->starting_grenade_counts[grenade_type];
		}
	}
}

static long unit_create_starting_weapon(long unit_index, starting_weapon_info const *weapon_info)
{
	long weapon_index = NONE;

	if (weapon_info->weapon.index != NONE)
	{
		object_placement_data placement_data;

		object_placement_data_new(&placement_data, weapon_info->weapon.index, unit_index);
		weapon_index = object_new(&placement_data);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			weapon->weapon.magazines[0].rounds_total = weapon_info->rounds_total;
			weapon->weapon.magazines[0].rounds_loaded = weapon_info->rounds_loaded;
		}
	}

	return weapon_index;
}

void unit_delete_all_weapons(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	short index;

	for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[index];

		if (weapon_index != NONE && index != unit->unit.current_weapon_index)
		{
			object_delete(weapon_index);
			unit->unit.weapon_object_indices[index] = NONE;

			if (index == unit->unit.desired_weapon_index)
			{
				unit->unit.desired_weapon_index = NONE;
			}

			if (index == unit->unit.current_weapon_index)
			{
				unit->unit.current_weapon_index = NONE;
			}
		}
	}
}

bool unit_add_weapon_to_inventory(long unit_index, long weapon_index, short mode)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	unit_datum *unit = unit_get(unit_index);
	bool success = false;

	if (!TEST_BIT(weapon->object.flags, _object_in_limbo_bit) &&
		weapon->object.parent_object_index == NONE &&
		unit_can_use_weapon(unit_index, weapon_index))
	{
		bool can_pick_up = game_engine_picking_up(unit_index, weapon_index);

		if (can_pick_up)
		{
			short inventory_index;

			if (mode == _unit_add_weapon_as_only_weapon)
			{
				unit_delete_all_weapons(unit_index);
			}

			inventory_index = unit_first_free_weapon_index(unit_index);

			if (inventory_index != NONE)
			{
				item_in_unit_inventory(weapon_index, unit_index);
				item_hide_inventory(weapon_index);
				unit->unit.weapon_object_indices[inventory_index] = weapon_index;
				unit->unit.weapon_last_used_at_game_time[inventory_index] = 0;

				switch (mode)
				{
				case _unit_add_weapon_normally:
					unit->unit.desired_weapon_index = unit_weapon_next_index(unit_index, unit->unit.current_weapon_index, 0);
					break;
				case _unit_add_weapon_as_current_weapon:
					if (!TEST_BIT(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit))
					{
						player_control_set_desired_weapon(user_index_from_unit_index(unit_index), inventory_index);
					}
				case _unit_add_weapon_as_only_weapon:
					unit->unit.desired_weapon_index = inventory_index;
					break;
				}

				success = true;
			}
		}
	}

	return success;
}

bool unit_has_weapon_definition_index(long unit_index, long weapon_definition_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool success = false;
	short inventory_index;

	for (inventory_index = 0; inventory_index < MAXIMUM_WEAPONS_PER_UNIT; inventory_index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (weapon_index != NONE && weapon_get(weapon_index)->definition_index == weapon_definition_index)
		{
			success = true;
			break;
		}
	}

	return success;
}

static short unit_first_free_weapon_index(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	short first_free_weapon_index = NONE;
	short inventory_index;

	for (inventory_index = 0; inventory_index < MAXIMUM_WEAPONS_PER_UNIT; inventory_index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (weapon_index == NONE)
		{
			first_free_weapon_index = inventory_index;
			break;
		}
	}

	return first_free_weapon_index;
}

short unit_get_weapon_count(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	short weapon_count = 0;
	short index;

	for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
	{
		if (unit->unit.weapon_object_indices[index] != NONE)
		{
			weapon_datum *weapon = weapon_get(unit->unit.weapon_object_indices[index]);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (!TEST_BIT(weapon_definition->weapon.flags, _weapon_doesnt_count_toward_maximum_bit))
			{
				weapon_count += 1;
			}
		}
	}

	return weapon_count;
}

bool unit_can_use_weapon(long unit_index, long weapon_index)
{
	bool result = true;

	if (result)
	{
		string_id weapon_label = weapon_get_label(weapon_index);

		result = unit_set_or_test_weapon_label(unit_index, weapon_label, false);
	}

	if (result)
	{
		result = game_engine_allow_pick_up(unit_index, weapon_index);
	}

	return result;
}

bool unit_approve_weapon_pickup(long unit_index, long new_weapon_index)
{
	unit_datum *unit = unit_get(unit_index);
	weapon_datum *new_weapon = weapon_get(new_weapon_index);
	bool approved = true;

	for (short index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
	{
		if (unit->unit.weapon_object_indices[index] != NONE)
		{
			weapon_datum *weapon = weapon_get(unit->unit.weapon_object_indices[index]);

			if (new_weapon->definition_index == weapon->definition_index)
			{
				approved = false;
			}
		}
	}

	return approved;
}

bool unit_approve_weapon_swap(long unit_index, long new_weapon_index)
{
	unit_datum *unit = unit_get(unit_index);
	weapon_datum *new_weapon = weapon_get(new_weapon_index);
	long current_weapon_index = unit_get_current_weapon(unit_index);
	bool approved = true;

	if (current_weapon_index != NONE)
	{
		short index;

		for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
		{
			if (unit->unit.weapon_object_indices[index] != NONE)
			{
				weapon_datum *weapon = weapon_get(unit->unit.weapon_object_indices[index]);

				if (new_weapon->definition_index == weapon->definition_index &&
					!(index == unit->unit.current_weapon_index && weapon->weapon.age > 0.0f && new_weapon->weapon.age < weapon->weapon.age))
				{
					approved = false;
				}
			}
		}
	}
	else
	{
		approved = false;
	}

	return approved;
}

short unit_weapon_next_index(long unit_index, short current_index, short delta)
{
	unit_datum *unit = unit_get(unit_index);
	short next_index = NONE;
	short inventory_index;

	if (current_index == NONE)
	{
		current_index = 0;
	}

	match_assert(THIS_FILE, 8025, current_index>=0 && current_index<MAXIMUM_WEAPONS_PER_UNIT);

	inventory_index = current_index;
	do
	{
		if (unit->unit.weapon_object_indices[inventory_index] != NONE && unit_can_use_weapon(unit_index, unit->unit.weapon_object_indices[inventory_index]))
		{
			if (delta || next_index == NONE || unit->unit.weapon_last_used_at_game_time[next_index] < unit->unit.weapon_last_used_at_game_time[inventory_index])
			{
				next_index = inventory_index;
			}

			if (weapon_must_be_readied(unit->unit.weapon_object_indices[inventory_index]))
			{
				break;
			}

			if (inventory_index != current_index)
			{
				break;
			}
		}

		if (delta < 0)
		{
			inventory_index = inventory_index == 0 ? MAXIMUM_WEAPONS_PER_UNIT - 1 : inventory_index - 1;
		}
		else
		{
			inventory_index = inventory_index == MAXIMUM_WEAPONS_PER_UNIT - 1 ? 0 : inventory_index + 1;
		}
	}
	while (inventory_index != current_index);

	return next_index;
}

short unit_get_grenade_count(long unit_index, short grenade_type)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 8133, grenade_type==NONE || (grenade_type>=0 && grenade_type<NUMBER_OF_UNIT_GRENADE_TYPES));

	if (grenade_type != NONE)
	{
		return unit->unit.grenade_counts[grenade_type];
	}
	else
	{
		return 0;
	}
}

short unit_get_current_grenade_type(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	match_assert(THIS_FILE, 8150, unit->unit.current_grenade_index==NONE || (unit->unit.current_grenade_index>=0 && unit->unit.current_grenade_index<NUMBER_OF_UNIT_GRENADE_TYPES));

	return unit->unit.current_grenade_index;
}

void unit_prepare_to_change_seats(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit)
	{
		long weapon_index = unit_get_current_weapon(unit_index);

		if (weapon_index != NONE)
		{
			weapon_stop_reload(weapon_index);
		}

		biped_stop_melee_attack(unit_index);
		unit->unit.animation.action.reset();
	}
}

void scripting_magic_melee_attack(void)
{
	unit_ai_melee_attack_begin(player_get(0)->unit_index, false, NULL);
}

static void unit_seat_update(long object_index)
{
	unit_datum *unit = unit_get(object_index);
	real_vector3d *acceleration_scale;
	object_marker seat_marker;
	bool valid = false;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
		unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
		unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

		if (object_get_markers_by_string_id(unit->object.parent_object_index, parent_seat->marker_name.m_id, &seat_marker, 1))
		{
			object_get_origin(unit->object.parent_object_index, &seat_marker.matrix.position);
			acceleration_scale = &parent_seat->acceleration_scale;
			valid = true;
		}
	}
	else
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);

		seat_marker.matrix.position = unit->object.position;
		seat_marker.matrix.forward = unit->object.forward;
		seat_marker.matrix.up = unit->object.up;
		acceleration_scale = &unit_definition->unit.acceleration_scale;
		valid = true;
	}

	if (valid)
	{
		real_vector3d new_velocity;
		real_vector3d acceleration;
		real_vector3d left;

		new_velocity.i = seat_marker.matrix.position.x - unit->unit.seat_last_position.x;
		new_velocity.j = seat_marker.matrix.position.y - unit->unit.seat_last_position.y;
		new_velocity.k = seat_marker.matrix.position.z - unit->unit.seat_last_position.z;

		acceleration.i = new_velocity.i - unit->unit.seat_last_velocity.i;
		acceleration.j = new_velocity.j - unit->unit.seat_last_velocity.j;
		acceleration.k = new_velocity.k - unit->unit.seat_last_velocity.k;

		cross_product3d(&seat_marker.matrix.up, &seat_marker.matrix.forward, &left);

		unit->unit.seat_desired_acceleration.i = (dot_product3d(&acceleration, &seat_marker.matrix.forward) * acceleration_scale->i) + 0.5f;
		unit->unit.seat_desired_acceleration.j = (dot_product3d(&acceleration, &left) * acceleration_scale->j) + 0.5f;
		unit->unit.seat_desired_acceleration.k = (dot_product3d(&acceleration, &seat_marker.matrix.up) * acceleration_scale->k) + 0.5f;

		unit->unit.seat_desired_acceleration.i = PIN(unit->unit.seat_desired_acceleration.i, 0.0f, 1.0f);
		unit->unit.seat_desired_acceleration.j = PIN(unit->unit.seat_desired_acceleration.j, 0.0f, 1.0f);
		unit->unit.seat_desired_acceleration.k = PIN(unit->unit.seat_desired_acceleration.k, 0.0f, 1.0f);

		unit->unit.seat_last_position = seat_marker.matrix.position;
		unit->unit.seat_last_velocity = new_velocity;
	}
	else
	{
		unit->unit.seat_desired_acceleration.k = 0.5f;
		unit->unit.seat_desired_acceleration.j = 0.5f;
		unit->unit.seat_desired_acceleration.i = 0.5f;
	}
}

void scripting_set_magic_base_seat(char const *string)
{
	magic_base_animation_seat_index = (short)string_id_exists(string);
}

void unit_scripting_set_seat(long unit_index, char const *string)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.magic_seat_index = (char)string_id_exists(string);
	}
}

static short unit_animation_update(long unit_index, c_animation2_impulse_navigator *impulse_navigator)
{
	unit_datum *unit = unit_get(unit_index);
	long sound_definition_index;
	short result = animation_update(&unit->object.animation, impulse_navigator, &sound_definition_index);

	if (sound_definition_index != NONE)
	{
		object_impulse_sound_new(unit_index, sound_definition_index, 0, global_origin3d, global_forward3d, 1.0f);
	}

	return result;
}

static void unit_refresh_illumination(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_datum *parent_unit = unit_try_and_get(unit->object.parent_object_index);

	if (parent_unit == NULL)
	{
		real_rgb_color illumination_color;
		real brightness;

		lights_illumination_at_point(&unit->object.position, &unit->object.location, &illumination_color);
		brightness = real_rgb_color_brightness(&illumination_color);
		unit->unit.ambient_illumination = brightness;
		unit->unit.self_illumination = object_get_self_illumination(unit_index);
	}
	else
	{
		unit->unit.ambient_illumination = parent_unit->unit.ambient_illumination;
		unit->unit.self_illumination = parent_unit->unit.self_illumination;
	}
}

static long unit_get_weapon(unit_datum *unit, short index)
{
	long weapon_index = NONE;

	if (index != NONE)
	{
		match_assert(THIS_FILE, 8618, index>=0 && index<MAXIMUM_WEAPONS_PER_UNIT);
		weapon_index = unit->unit.weapon_object_indices[index];
	}

	return weapon_index;
}

void unit_drop_item(long unit_index, long item_index)
{
	unit_datum *unit = unit_get(unit_index);
	item_datum *item = item_get(item_index);

	item_show_inventory(item_index, unit_index, string_id_exists("left hand"), _string_id_empty_string);
	item_in_unit_inventory(item_index, NONE);
	object_detach(item_index);

	item->object.translational_velocity = *global_zero_vector3d;
	item->object.angular_velocity = *global_zero_vector3d;

	{
		real_vector3d item_velocity;

		_random_vector_in_cone3d(get_global_random_seed_address(), THIS_FILE, 8650, &unit->unit.aiming_vector, 0.0f, DEGREES_TO_RADIANS(22.5f), &item_velocity);
		scale_vector3d(&item_velocity, _real_random_range(get_global_random_seed_address(), THIS_FILE, 8652, 0.8f / TICKS_PER_SECOND, 1.2f / TICKS_PER_SECOND), &item_velocity);

		{
			real_vector3d unit_velocity;

			object_get_velocities(unit_index, &unit_velocity, NULL);
			add_vectors3d(&item_velocity, &unit_velocity, &item_velocity);
		}

		item->item.ignore_object_index = unit_index;
		item_accelerate(item_index, &item_velocity, false);
	}

	{
		real_point3d camera_position;

		unit_get_camera_position(unit_index, &camera_position);

		if (object_force_inside_bsp(item_index, &camera_position))
		{
		}
		else if (game_is_campaign())
		{
			object_delete(item_index);
		}
	}

	if (TEST_BIT(unit->unit.flags, _unit_doesnt_drop_items_bit))
	{
		object_delete(item_index);
	}
}

static void unit_drop_grenades(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	short grenade_type;

	for (grenade_type = 0; grenade_type < NUMBER_OF_UNIT_GRENADE_TYPES; grenade_type++)
	{
		s_game_globals_grenade *grenade = scenario_get_game_globals()->grenades.count != 0 ?
			TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, grenade_type, s_game_globals_grenade) :
			NULL;

		if (grenade)
		{
			while (unit->unit.grenade_counts[grenade_type] > 0)
			{
				object_placement_data placement_data;
				long item_index;

				object_placement_data_new(&placement_data, grenade->item.index, unit_index);
				item_index = object_new(&placement_data);

				if (item_index != NONE)
				{
					item_in_unit_inventory(item_index, unit_index);
					item_hide_inventory(item_index);
					unit_drop_item(unit_index, item_index);
				}

				unit->unit.grenade_counts[grenade_type] -= 1;
			}
		}
	}
}

static void unit_drop_inventory_weapons(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	short index;

	for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[index];

		if (weapon_index != NONE && index != unit->unit.current_weapon_index)
		{
			unit_drop_item(unit_index, weapon_index);

			if (index == unit->unit.desired_weapon_index)
			{
				unit->unit.desired_weapon_index = unit->unit.current_weapon_index;
			}

			unit->unit.weapon_object_indices[index] = NONE;

			if (!weapon_can_be_fired(weapon_index))
			{
				object_delete(weapon_index);
			}
		}
	}
}

void unit_handle_deleted_object(long unit_index, long deleted_object_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.action_state.throw_object_index == deleted_object_index)
	{
		unit->unit.action_state.throw_object_index = NONE;
	}

	if (unit->unit.driver_object_index == deleted_object_index)
	{
		unit->unit.driver_object_index = NONE;
	}

	if (unit->unit.gunner_object_index == deleted_object_index)
	{
		unit->unit.gunner_object_index = NONE;
	}

	for (short inventory_index = 0; inventory_index < MAXIMUM_WEAPONS_PER_UNIT; inventory_index++)
	{
		if (unit->unit.weapon_object_indices[inventory_index] == deleted_object_index)
		{
			unit->unit.weapon_object_indices[inventory_index] = NONE;

			if (inventory_index == unit->unit.desired_weapon_index)
			{
				unit->unit.desired_weapon_index = NONE;
			}

			if (inventory_index == unit->unit.current_weapon_index)
			{
				unit->unit.current_weapon_index = NONE;
			}
		}
	}

	if (unit->unit.current_weapon_index == NONE)
	{
		unit->unit.desired_weapon_index = unit_weapon_next_index(unit_index, unit->unit.current_weapon_index, 0);
	}

	if (unit->unit.equipment_object_index == deleted_object_index)
	{
		unit->unit.equipment_object_index = NONE;
	}

	if (unit->unit.delayed_damage_attacker_object_index == deleted_object_index)
	{
		unit->unit.delayed_damage_attacker_object_index = NONE;
	}
}

void unit_handle_region_destroyed(long unit_index, short region_index, unsigned long region_damage_flags)
{
	unit_datum *unit = unit_get(unit_index);

	if (!TEST_BIT(unit->object.damage_flags, _object_dead_bit))
	{
		unit_scream(unit_index, TEST_BIT(region_damage_flags, _object_region_head_destroyed_scream_bit) ? _unit_scream_destroyed_head : _unit_scream_destroyed_limb);
	}
}

void unit_cause_melee_damage(long unit_index, bool silent, long target_object_index, short target_node_index, short target_region_index, short target_material_index, real_vector3d const *target_object_normal)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit_definition->unit.melee_damage.index != NONE)
	{
		real_point3d melee_origin;

		{
			object_marker marker;

			if (object_get_markers_by_name(unit_index, "melee", &marker, 1) == 1)
			{
				collision_result collision;

				melee_origin = marker.matrix.position;

				collision_log_begin_user(THIS_FILE, 8880, _collision_user_bipeds);

				if (collision_test_line(_collision_test_for_projectiles_flags, &unit->object.bounding_sphere_center, &melee_origin, NONE, &collision))
				{
					melee_origin = unit->object.bounding_sphere_center;
				}

				collision_log_end_user(THIS_FILE, 8888);
			}
			else
			{
				melee_origin = unit->object.bounding_sphere_center;
			}
		}

		{
			long damage_definition_index = unit_definition->unit.melee_damage.index;
			long weapon_index = unit_get_current_weapon(unit_index);
			damage_data damage_data;

			if (weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_index);
				weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

				if (TEST_BIT(weapon_definition->weapon.flags, _weapon_non_players_use_melee_damage_bit))
				{
					damage_definition_index = weapon_definition->weapon.melee_attack_damage.index;
				}
			}

			damage_data_new(&damage_data, damage_definition_index);
			damage_data.location = unit->object.location;
			damage_data.owner_object_index = unit_index;
			damage_data.owner_team_index = unit->object.owner_team_index;
			damage_data.owner_player_index = unit->unit.player_index;
			damage_data.origin = melee_origin;
			damage_data.epicenter = unit->object.bounding_sphere_center;

			if (target_object_index == NONE)
			{
				area_of_effect_cause_damage(&damage_data, NONE);
			}
			else
			{
				object_cause_damage(&damage_data, target_object_index, target_node_index, target_region_index, target_material_index, target_object_normal);
			}

			if (!silent && global_get_material(damage_data.global_material_index))
			{
				unit_melee_sound(unit_index, damage_definition_index, damage_data.global_material_index);
			}
		}
	}

	unit->unit.melee_attack_state = _unit_melee_attack_state_none;
}

static void unit_melee_sound(long unit_index, long damage_definition_index, s_global_material_index material_index)
{
	s_global_material_definition *material = global_get_material(material_index);
	tag_reference *sound = &material->sound_sweeteners[_material_sound_sweetener_medium];

	if (sound->index != NONE)
	{
		object_impulse_sound_new(unit_index, sound->index, NONE, global_origin3d, global_forward3d, 1.0f);
	}

	if (damage_definition_index != NONE)
	{
		damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_definition_index);

		if (damage_effect_definition->sound.index != NONE)
		{
			object_impulse_sound_new(unit_index, damage_effect_definition->sound.index, NONE, global_origin3d, global_forward3d, 1.0f);
		}
	}
}

void unit_cause_player_melee_damage(long unit_index, long combo_index)
{
	unit_datum *unit = unit_get(unit_index);
	long weapon_index = unit_get_current_weapon(unit_index);

	if (weapon_index != NONE)
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		long target_object_index = NONE;
		short target_object_type = NONE;
		s_global_material_index target_global_material_index = k_global_material_index_none;
		short target_breakable_surface_index = NONE;
		long damage_definition_index = NONE;
		real target_t;
		long target_surface_index;
		long damage_response_definition_index = NONE;
		real_point3d head_position;

		unit_get_head_position(unit_index, &head_position);

		collision_log_begin_user(THIS_FILE, 8980, _collision_user_melee);

		{
			s_melee_damage_parameters *melee_damage_parameters = &weapon_definition->weapon.melee_damage_parameters;
			real_vector3d x_axis;
			real_vector3d y_axis;
			short dx;
			short dy;

			normalize3d(perpendicular3d(&unit->unit.aiming_vector, &x_axis));
			cross_product3d(&unit->unit.aiming_vector, &x_axis, &y_axis);
			scale_vector3d(&x_axis, melee_damage_parameters->damage_pyramid_angles.yaw / 2.0f, &x_axis);
			scale_vector3d(&y_axis, melee_damage_parameters->damage_pyramid_angles.pitch / 2.0f, &y_axis);

			for (dx = -2; dx <= 2; dx++)
			{
				for (dy = -2; dy <= 2; dy++)
				{
					collision_result collision;
					bool hit_something = false;
					real_vector3d vector;

					vector.i = melee_damage_parameters->damage_pyramid_depth * unit->unit.aiming_vector.i + (dx * x_axis.i + dy * y_axis.i);
					vector.j = melee_damage_parameters->damage_pyramid_depth * unit->unit.aiming_vector.j + (dx * x_axis.j + dy * y_axis.j);
					vector.k = melee_damage_parameters->damage_pyramid_depth * unit->unit.aiming_vector.k + (dx * x_axis.k + dy * y_axis.k);

					if (collision_test_vector(_collision_test_for_projectiles_flags, &head_position, &vector, unit_index, &collision))
					{
						switch (collision.type)
						{
						case _collision_result_structure:
							if (target_object_index == NONE)
							{
								target_global_material_index = collision.global_material_index;

								if (TEST_BIT(collision.flags, _collision_surface_breakable_bit))
								{
									target_breakable_surface_index = collision.breakable_surface_index;
									target_surface_index = collision.surface_index;
								}
							}

							if (debug_player_melee_attack)
							{
								hit_something = TEST_BIT(collision.flags, _collision_surface_breakable_bit);
							}
							break;

						case _collision_result_object:
						{
							long original_collision_object_index = collision.object_index;
							object_datum *collision_object = object_get(collision.object_index);

							if (collision_object->object.type == _object_type_weapon && collision_object->object.parent_object_index != NONE)
							{
								original_collision_object_index = collision_object->object.parent_object_index;
								collision_object = object_get(original_collision_object_index);
							}

							if (target_object_index == NONE ||
								(collision_object->object.type == _object_type_biped && target_object_type == _object_type_biped && target_t > collision.t) ||
								(collision_object->object.type == _object_type_biped && target_object_type != _object_type_biped))
							{
								target_object_index = original_collision_object_index;
								target_object_type = collision_object->object.type;
								target_global_material_index = collision.global_material_index;
								target_t = collision.t;
							}

							if (debug_player_melee_attack)
							{
								hit_something = true;
							}
							break;
						}
						}
					}

					if (debug_player_melee_attack)
					{
						OLD_render_debug_vector(false, &head_position, &vector, hit_something ? collision.t : 1.0f, hit_something ? global_real_argb_red : global_real_argb_black);
					}
				}
			}
		}

		collision_log_end_user(THIS_FILE, 9076);

		if (IN_RANGE(combo_index, 0, k_max_melee_combo_hits - 1))
		{
			damage_definition_index = weapon_definition->weapon.melee_damage_parameters.combo_damage_effects[combo_index].damage_effect.index;
			damage_response_definition_index = weapon_definition->weapon.melee_damage_parameters.combo_damage_effects[combo_index].response_effect.index;
		}

		if (damage_definition_index == NONE)
		{
			damage_definition_index = weapon_definition->weapon.melee_attack_damage.index;
		}

		if (damage_response_definition_index == NONE)
		{
			damage_response_definition_index = weapon_definition->weapon.melee_attack_response.index;
		}

		if (damage_definition_index == NONE)
		{
			damage_definition_index = unit_definition->unit.melee_damage.index;
		}

		if (target_object_index != NONE)
		{
			object_datum *target_object = object_get(target_object_index);

			if (target_object->object.type == _object_type_vehicle)
			{
				real_vector3d acceleration;
				object_definition *object_definition = object_definition_get(target_object->definition_index);

				scale_vector3d(&unit->unit.aiming_vector, 0.035f * object_definition->object.acceleration_scale, &acceleration);
				vehicle_accelerate(target_object_index, &acceleration);
			}
		}

		if (damage_definition_index != NONE)
		{
			damage_data damage_data;

			damage_data_new(&damage_data, damage_definition_index);
			damage_data.flags |= FLAG(_damage_area_of_effect_bit);
			damage_data.location = unit->object.location;
			damage_data.owner_object_index = unit_index;
			damage_data.owner_team_index = unit->object.owner_team_index;
			damage_data.owner_player_index = unit->unit.player_index;
			damage_data.origin = head_position;
			damage_data.epicenter = unit->object.bounding_sphere_center;
			damage_data.direction = unit->unit.aiming_vector;
			damage_data.global_material_index = target_global_material_index;

			if (target_object_index == NONE && target_breakable_surface_index != NONE)
			{
				breakable_surface_damage(target_breakable_surface_index, &damage_data, target_surface_index);
			}
			else if (target_object_index != NONE)
			{
				object_datum *target_object = object_get(target_object_index);
				s_game_globals_player_information *player_information;

				if (target_object->object.type == _object_type_machine)
				{
					machine_try_to_open_with_damage(target_object_index);
				}

				player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

				if (player_information->run_forward_speed > 0.0f)
				{
					real forward_speed = dot_product3d(&unit->object.forward, &unit->object.translational_velocity);

					damage_data.scale = (forward_speed * TICKS_PER_SECOND) / player_information->run_forward_speed;
					damage_data.scale = PIN(damage_data.scale, 0.0f, 1.0f);
				}

				if (unit->object.type == _object_type_biped)
				{
					biped_datum *biped = biped_get(unit_index);

					if (biped->biped.airborne_ticks > 15)
					{
						damage_data.scale = 1.5f;
					}
				}

				if (target_object->object.type == _object_type_biped)
				{
					object_cause_damage_simple(&damage_data, target_object_index);
				}
			}
		}

		if (global_get_material(target_global_material_index))
		{
			unit_melee_sound(unit_index, damage_definition_index, target_global_material_index);

			if (damage_response_definition_index != NONE)
			{
				damage_data damage_data;

				damage_data_new(&damage_data, damage_response_definition_index);
				SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
				negate_vector3d(&unit->unit.aiming_vector, &damage_data.direction);
				damage_data.epicenter = unit->object.bounding_sphere_center;
				damage_data.origin = damage_data.epicenter;
				object_cause_damage_simple(&damage_data, unit_index);
			}
		}
	}
	else
	{
		error(_error_silent, "player %x trying to melee attack without a weapon, and succeeded", unit->unit.player_index);
	}

	unit->unit.melee_attack_state = _unit_melee_attack_state_none;
}

static void unit_cause_continuous_melee_damage(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);

	if (unit->unit.melee_attack_state == _unit_melee_attack_state_continuous &&
		unit->object.parent_object_index != NONE &&
		unit_definition->unit.melee_damage.index != NONE)
	{
		bool collided = false;
		real_point3d collision_point;
		real_plane3d collision_plane;
		collision_model_test_vector_result vector_result;
		damage_data damage_data;

		if (unit->unit.melee_continuous_damage_effect_timer == 0)
		{
			collision_model_instance instance;

			collision_log_begin_user(THIS_FILE, 9219, _collision_user_melee);

			if (collision_model_instance_new(&instance, unit->object.parent_object_index))
			{
				unsigned long collision_test_flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit);
				real_point3d collision_origin;
				real_vector3d collision_vector;

				object_get_origin(unit_index, &collision_origin);
				scale_vector3d(&unit->object.forward, 0.2f, &collision_vector);
				point_from_line3d(&collision_origin, &collision_vector, -0.5f, &collision_origin);

				if (collision_model_test_vector(&instance, collision_test_flags, &collision_origin, &collision_vector, &vector_result))
				{
					point_from_line3d(&collision_origin, &collision_vector, vector_result.bsp_result.t, &collision_point);
					matrix4x3_transform_plane(&instance.matrices[vector_result.node_index], vector_result.bsp_result.plane, &collision_plane);

					if (TEST_BIT(vector_result.bsp_result.plane_designator, SHORT_BITS - 1))
					{
						plane3d_negate(&collision_plane, &collision_plane);
					}

					collided = true;
				}
			}

			collision_log_end_user(THIS_FILE, 9243);
		}

		damage_data_new(&damage_data, unit_definition->unit.melee_damage.index);
		damage_data.owner_object_index = unit_index;
		damage_data.owner_team_index = unit->object.owner_team_index;
		damage_data.owner_player_index = unit->unit.player_index;
		damage_data.scale = 1.0f / TICKS_PER_SECOND;

		if (collided)
		{
			damage_data.epicenter = collision_point;
			damage_data.origin = damage_data.epicenter;
			damage_data.direction = unit->object.forward;
			SET_FLAG(damage_data.flags, _damage_create_localized_effect_bit, true);
			unit->unit.melee_continuous_damage_effect_timer = 10;
			object_cause_damage(&damage_data, unit->object.parent_object_index, vector_result.node_index, vector_result.region_index, vector_result.bsp_result.material_index, &collision_plane.n);
		}
		else
		{
			object_cause_damage_simple(&damage_data, unit->object.parent_object_index);
		}

		unit->unit.melee_continuous_damage_effect_timer -= 1;
	}
}

void unit_impact_melee_damage(long unit_index, long impact_object_index, short impact_node_index, short impact_region_index, short impact_material_index, real_point3d const *impact_point, real_vector3d const *impact_normal, location const *impact_location)
{
	unit_datum *unit = unit_get(unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	object_datum *impact_object = object_get(impact_object_index);

	if (TEST_BIT(unit_definition->unit.flags, _unit_impact_melee_die_on_shield_bit) &&
		impact_object->object.type == _object_type_biped &&
		impact_object->object.shield_vitality > 0.0f &&
		TEST_BIT(unit_definition_get(impact_object->definition_index)->unit.flags, _unit_shields_fry_infection_forms_bit))
	{
		unit_cause_melee_damage(unit_index, true, impact_object_index, impact_node_index, impact_region_index, impact_material_index, impact_normal);
		object_deplete_body(unit_index);
		object_delete(unit_index);
	}
	else if (TEST_BIT(unit_definition->unit.flags, _unit_impact_melee_attaches_bit))
	{
		if (TEST_BIT(_object_mask_unit, impact_object->object.type) && !TEST_BIT(impact_object->object.damage_flags, _object_dead_bit))
		{
			long parent_object_index = impact_object->object.parent_object_index;
			bool attach = true;

			while (parent_object_index != NONE)
			{
				object_datum *parent_object = object_get(parent_object_index);

				if (parent_object_index == unit_index)
				{
					attach = false;
					break;
				}

				if (parent_object->object.type != _object_type_vehicle)
				{
					attach = false;
					break;
				}

				parent_object_index = parent_object->object.parent_object_index;
			}

			if (attach)
			{
				real_vector3d left_vector;

				unit->object.translational_velocity = *global_zero_vector3d;
				unit->object.angular_velocity = *global_zero_vector3d;
				unit->object.forward = *impact_normal;
				negate_vector3d(&unit->object.forward, &unit->object.forward);

				cross_product3d(&unit->object.up, &unit->object.forward, &left_vector);

				if (normalize3d(&left_vector) == 0.0f)
				{
					cross_product3d(global_up3d, &unit->object.forward, &left_vector);

					if (normalize3d(&left_vector) == 0.0f)
					{
						left_vector = *global_forward3d;
					}
				}

				cross_product3d(&unit->object.forward, &left_vector, &unit->object.up);
				object_translate(unit_index, impact_point, impact_location);
				object_attach_to_node(impact_object_index, unit_index, impact_node_index);
				SET_FLAG(unit->object.flags, _object_at_rest_bit, true);
				SET_FLAG(unit->unit.flags, _unit_attached_melee_attack_bit, true);
				unit_ai_melee_attack_begin(unit_index, true, NULL);
			}
		}
	}
}

void unit_set_enterable_by_player(long unit_index, bool enterable_by_player)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->unit.flags, _unit_not_enterable_by_player_bit, !enterable_by_player);
	}
}

void unit_set_emotion(long unit_index, short emotion_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.animation.emotion.set_frame_time(emotion_index);
		object_start_interpolation(unit_index, 6);
	}
}

void unit_aim_without_turning(long unit_index, bool aim_without_turning)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		SET_FLAG(unit->unit.flags, _unit_aim_without_turning_bit, aim_without_turning);
	}
}

short unit_get_custom_animation_time(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (unit->object.animation.get_state_name() == _string_id_user_animation)
		{
			animation const *animation = unit->object.animation.get_animation();

			return (short)MAX(animation->frame_count - unit->object.animation.get_frame_time() - 2.0f, 0.0f);
		}
	}

	return 0;
}

void unit_scripting_stop_custom_animation(long unit_index)
{
	unit_stop_custom_animation(unit_index, NONE);
}

void unit_stop_custom_animation(long unit_index, long seat_name)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		if (TEST_BIT(unit->unit.animation.flags, _unit_animation_custom_bit))
		{
			unit_definition *unit_definition;
			bool set_idle = true;

			SET_FLAG(unit->unit.animation.flags, _unit_animation_custom_bit, false);

			unit_definition = unit_definition_get(unit->definition_index);

			if (unit_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = model_definition_get(unit_definition->object.model.index);
				long unit_graph_index = unit->object.animation.get_graph_tag_index();
				animation_graph *animation_graph_definition = animation_graph_definition_get(model_definition->animation_graph.index);
				c_animation2_graph_definition *default_graph = animation2_graph_definition_get(animation_graph_definition->animation2_graph_index);
				long original_graph_index = default_graph->m_graph_index;

				if (original_graph_index != unit_graph_index)
				{
					unit->object.animation.reset_graph(animation_graph_definition->animation2_graph_index, true);
					unit->unit.animation.weapon.reset();
					unit->unit.animation.action.reset();
					unit->unit.animation.aiming_screen.reset();
					unit->unit.animation.looking_screen.reset();
					unit->unit.animation.emotion.reset();
					unit->unit.animation.overlay_action.reset();

					unit_set_or_test_weapon_label(unit_index, weapon_get_label(unit_get_current_weapon(unit_index)), true);

					if (seat_name == NONE)
					{
						seat_name = _string_id_alert;
					}

					unit_animation_set_seat_and_state(unit_index, (string_id)seat_name, _string_id_idle, true);
					unit_animation_validate_impulse(unit_index);
					set_idle = false;
				}
			}

			if (set_idle)
			{
				unit_animation_set_state(unit_index, _string_id_idle);
			}
		}
	}
}

bool unit_is_playing_custom_animation(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		return unit->object.animation.get_state_name() == _string_id_user_animation;
	}

	return false;
}

bool unit_custom_animation_at_frame(long unit_index, long animation_graph_index, char const *animation_name, bool interpolate, short frame_index)
{
	bool success = false;

	if (unit_start_user_animation(unit_index, animation_graph_index, animation_name, interpolate))
	{
		unit_datum *unit = unit_get(unit_index);
		animation const *animation = unit->object.animation.get_animation();

		if (frame_index >= 0 && frame_index < animation->frame_count)
		{
			unit->object.animation.set_frame_time(frame_index);
			success = true;
		}
	}

	return success;
}

bool unit_start_user_animation(long unit_index, long animation_graph_index, char const *animation_name, bool interpolate)
{
	bool success = false;

	if (unit_index != NONE && animation_graph_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		animation_graph *animation_graph_definition = animation_graph_definition_get(animation_graph_index);
		c_animation2_graph_definition *animation2_graph = animation2_graph_definition_get(animation_graph_definition->animation2_graph_index);
		long new_graph_index = animation2_graph->m_graph_index;
		long unit_graph_index = unit->object.animation.get_graph_tag_index();
		c_animation2_graph_definition *new_graph;
		c_animation2_rig_definition *rig;
		long animation_index;

		if (new_graph_index != unit_graph_index)
		{
			unit->object.animation.reset_graph(animation_graph_definition->animation2_graph_index, true);
			unit->unit.animation.weapon.reset();
			unit->unit.animation.action.reset();
			unit->unit.animation.aiming_screen.reset();
			unit->unit.animation.looking_screen.reset();
			unit->unit.animation.emotion.reset();
			unit->unit.animation.overlay_action.reset();
		}

		unit->object.animation.get_graph_classes(&new_graph, &rig);
		animation_index = rig->find_animation(string_id_exists(animation_name));

		if (animation_index != NONE)
		{
			animation const *new_animation = rig->get_animation(animation_index);
			animation const *current_animation = NULL;
			c_animation2_impulse_navigator *impulse_navigator;
			c_animation2_graph_navigator *graph_navigator;
			bool restart;

			match_assert(THIS_FILE, 9567, new_animation != NULL);

			graph_navigator = NULL;

			if (new_animation->type == _animation_overlay || new_animation->type == _animation_replacement)
			{
				impulse_navigator = &unit->unit.animation.action;
			}
			else
			{
				impulse_navigator = &unit->object.animation.m_impulse;
				graph_navigator = &unit->object.animation;
			}

			restart = false;
			current_animation = impulse_navigator->get_animation(&unit->object.animation);

			if (current_animation)
			{
				if (current_animation->runtime_parent_animation_index == new_animation->runtime_parent_animation_index)
				{
					if (!((impulse_navigator->get_frame_time() + 2.0f > current_animation->private_loop_frame_index + 2 &&
							impulse_navigator->get_frame_time() < current_animation->private_loop_frame_index) ||
						(impulse_navigator->get_frame_time() + 2.0f > animation_key_frame_index(current_animation) + 2 &&
							impulse_navigator->get_frame_time() < animation_key_frame_index(current_animation))))
					{
						restart = true;
					}
				}
				else
				{
					restart = true;
				}
			}
			else
			{
				restart = true;
			}

			if (restart)
			{
				if (graph_navigator)
				{
					unit_animation_set_state(unit_index, _string_id_user_animation);
				}

				impulse_navigator->reset();
				impulse_navigator->force_animation(animation_index);

				if (interpolate)
				{
					object_start_interpolation(unit_index, 6);
				}
				else
				{
					unit->object.animation.m_interpolation_time = 0.0f;
					unit->object.animation.m_interpolation_duration = 0.0f;
				}

				SET_FLAG(unit->unit.animation.flags, _unit_animation_postpone_weapon_ik_until_interpolation_ends_bit, true);
				SET_FLAG(unit->unit.animation.flags, _unit_animation_custom_bit, true);
				SET_FLAG(unit->object.flags, _object_at_rest_bit, true);
				object_compute_node_matrices_recursive(unit_index);
				success = true;
			}
		}
		else
		{
			console_warning("the animation '%s' doesn't exist in the graph '%s'", animation_name, tag_get_name(unit->object.animation.get_graph_tag_index()));
		}
	}

	return success;
}

void unit_set_mouth_aperture(long unit_index, real aperture)
{
	interpolate_scalar(&unit_get(unit_index)->unit.mouth_aperture, aperture, 0.3f);
}

short unit_inventory_get_must_be_readied_weapon(long unit_index)
{
	short readied_index = NONE;
	unit_datum *unit = unit_get(unit_index);
	short index;

	for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[index];

		if (weapon_index != NONE && weapon_must_be_readied(weapon_index))
		{
			readied_index = index;
			break;
		}
	}

	return readied_index;
}

static void unit_align_facing(long unit_index, real_vector2d const *alignment_vector)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index == NONE)
	{
		match_assert_valid_real_normal2d(THIS_FILE, 9804, alignment_vector);
		set_real_vector3d(&unit->object.forward, alignment_vector->i, alignment_vector->j, 0.0f);
		unit->object.up = *global_up3d;

		match_assert_valid_real_vector3d_axes2(THIS_FILE, 9808, &unit->object.forward, &unit->object.up);
	}
}

bool unit_has_weapon(long unit_index, long weapon_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;
	long index;

	for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
	{
		long current_weapon_index = unit->unit.weapon_object_indices[index];

		if (current_weapon_index == weapon_index)
		{
			result = true;
			break;
		}
	}

	return result;
}

bool unit_has_weapon_with_flag(long unit_index, long flag)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;
	long index;

	for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
	{
		long weapon_index = unit->unit.weapon_object_indices[index];

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			if (TEST_BIT(weapon->weapon.flags, flag))
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

void unit_start_running_blindly(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	if (!TEST_BIT(unit->unit.flags, _unit_running_blindly_bit))
	{
		real_vector3d initial_run_vector;
		real angle_deviation;

		SET_FLAG(unit->unit.flags, _unit_running_blindly_bit, true);

		if (unit->unit.actor_index != NONE && actor_get_running_blind_vector(unit->unit.actor_index, &initial_run_vector))
		{
			unit->unit.run_blindly_angle = 0.0f;
			angle_deviation = DEGREES_TO_RADIANS(25.0f);
		}
		else
		{
			real_euler_angles2d angles;

			euler_angles2d_from_vector3d(&angles, &unit->object.forward);

			if (angles.yaw > _pi)
			{
				angles.yaw -= 2.0f * _pi;
			}

			unit->unit.run_blindly_angle = angles.yaw;
			angle_deviation = DEGREES_TO_RADIANS(100.0f);
		}

		unit->unit.run_blindly_angle += (_real_random_range(get_global_random_seed_address(), THIS_FILE, 9921, -angle_deviation, angle_deviation));
	}
}

void unit_stop_running_blindly(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	SET_FLAG(unit->unit.flags, _unit_running_blindly_bit, false);
}

void unit_flame_to_death(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

	unit_stop_running_blindly(unit_index);
	SET_FLAG(unit->unit.flags, _unit_ignore_hard_pings_bit, false);
	SET_FLAG(unit->object.damage_flags, _object_cannot_take_damage_bit, false);

	if (falling_damage && falling_damage->flaming_death_damage.index != NONE)
	{
		object_datum *attacker_object = object_try_and_get(unit->unit.flaming_death_attacker_object_index);
		damage_data damage;

		damage_data_new(&damage, falling_damage->flaming_death_damage.index);

		if (attacker_object)
		{
			damage.owner_player_index = attacker_object->object.owner_player_index;
			damage.owner_object_index = attacker_object->object.owner_object_index == NONE ? unit->unit.flaming_death_attacker_object_index : attacker_object->object.owner_object_index;
			damage.owner_team_index = attacker_object->object.owner_team_index;
		}

		object_cause_damage_simple(&damage, unit_index);
	}

	if (!TEST_BIT(unit->object.damage_flags, _object_dead_bit))
	{
		error(_error_silent, "WARNING: %s tried to die from flaming to death but couldn't", tag_name_strip_path(tag_get_name(unit->definition_index)));
		SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_bit, true);
	}
}

static void unit_running_blind(long unit_index, real_vector3d *run_vector)
{
	unit_datum *unit = unit_get(unit_index);
	bool actor_controlled = false;

	if (unit->unit.actor_index != NONE && actor_get_running_blind_vector(unit->unit.actor_index, run_vector))
	{
		actor_controlled = true;
	}
	else
	{
		*run_vector = *global_forward3d;
	}

	match_assert_valid_real_normal3d(THIS_FILE, 9996, run_vector);

	{
		real angular_acceleration_this_tick;
		real positive_angle_allowed = 1.0f;
		real negative_angle_allowed = 1.0f;

		if (actor_controlled)
		{
			real positive_angle_bounds_dist = MAXIMUM_RUN_BLINDLY_ANGLE - unit->unit.run_blindly_angle;
			real negative_angle_bounds_dist = MAXIMUM_RUN_BLINDLY_ANGLE + unit->unit.run_blindly_angle;

			positive_angle_allowed = MIN(positive_angle_allowed, positive_angle_bounds_dist / (MAXIMUM_RUN_BLINDLY_ANGLE * RUN_BLINDLY_BOUNDS_FRACTION));
			negative_angle_allowed = MIN(negative_angle_allowed, negative_angle_bounds_dist / (MAXIMUM_RUN_BLINDLY_ANGLE * RUN_BLINDLY_BOUNDS_FRACTION));
		}

		{
			real positive_velocity_bounds_dist = MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY - unit->unit.run_blindly_angle_delta;
			real negative_velocity_bounds_dist = MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY + unit->unit.run_blindly_angle_delta;

			positive_angle_allowed = MIN(positive_angle_allowed, positive_velocity_bounds_dist / (MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY * RUN_BLINDLY_BOUNDS_FRACTION));
			negative_angle_allowed = MIN(negative_angle_allowed, negative_velocity_bounds_dist / (MAXIMUM_RUN_BLINDLY_ANGULAR_VELOCITY * RUN_BLINDLY_BOUNDS_FRACTION));
		}

		if (positive_angle_allowed < negative_angle_allowed)
		{
			if (positive_angle_allowed < -1.0f)
			{
				angular_acceleration_this_tick = -MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION;
			}
			else
			{
				real max_allowed = MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION * MIN(1.0f, positive_angle_allowed);

				angular_acceleration_this_tick = _real_random_range(get_global_random_seed_address(), THIS_FILE, 10033, -MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION, max_allowed);
			}
		}
		else
		{
			if (negative_angle_allowed < -1.0f)
			{
				angular_acceleration_this_tick = MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION;
			}
			else
			{
				real min_allowed = -MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION * MIN(1.0f, negative_angle_allowed);

				angular_acceleration_this_tick = _real_random_range(get_global_random_seed_address(), THIS_FILE, 10046, min_allowed, MAXIMUM_RUN_BLINDLY_ANGULAR_ACCELERATION);
			}
		}

		unit->unit.run_blindly_angle_delta += angular_acceleration_this_tick;
		unit->unit.run_blindly_angle += unit->unit.run_blindly_angle_delta;

		if (unit->unit.run_blindly_angle < -_pi)
		{
			unit->unit.run_blindly_angle += 2.0f * _pi;
		}
		else if (unit->unit.run_blindly_angle > _pi)
		{
			unit->unit.run_blindly_angle -= 2.0f * _pi;
		}

		rotate_vector_about_axis(run_vector, global_up3d, sine(unit->unit.run_blindly_angle), cosine(unit->unit.run_blindly_angle));
	}

	match_assert_valid_real_normal3d(THIS_FILE, 10065, run_vector);
}

bool unit_flying_through_air(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;

	if (unit->object.type == _object_type_biped)
	{
		result = biped_flying_through_air(unit_index);
	}

	return result;
}

void unit_create_reflexive_damage(long unit_index, long damage_effect_index)
{
	unit_datum *owner_unit = unit_get(unit_index);
	damage_data damage_data;

	damage_data_new(&damage_data, damage_effect_index);
	SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
	negate_vector3d(&owner_unit->unit.aiming_vector, &damage_data.direction);
	damage_data.epicenter = owner_unit->object.bounding_sphere_center;
	damage_data.origin = damage_data.epicenter;
	object_cause_damage_simple(&damage_data, unit_index);
}
