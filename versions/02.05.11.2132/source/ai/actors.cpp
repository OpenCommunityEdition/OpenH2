/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_structures.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectiles.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\actors.cpp"

/* ---------- macros */

#define squad_get(index) (DATUM_GET(squad_data, index, squad_datum))

/* ---------- prototypes */

static void actor_verify_unit_activation(long actor_index, long unit_index, char const *description);
static void actor_swarm_component_setup(long swarm_index, long unit_index, long swarm_component_index);
static void actor_swarm_component_refresh(long unit_index, long swarm_component_index);
static void actor_freeze(long actor_index);
static void actor_freeze_unit(long actor_index, long unit_index);
static void actor_randomly_control_unit(long actor_index, long unit_index);
static void actor_preupdate(long actor_index);
static void actor_update(long actor_index);
static void actor_debug_preupdate(long actor_index);
static bool actor_general_update(long actor_index);
static bool actor_get_timeslice(long actor_index);
static void actor_clear_output(long actor_index);
static void actor_input_update(long actor_index);
static void actor_clear_orders(long actor_index);
static void actor_unit_control(long actor_index);

/* ---------- globals */

static long const global_movement_animation_states[] =
{
	_string_id_alert,
	_string_id_asleep,
	_string_id_combat,
	_string_id_flee,
	_string_id_flaming,
	_string_id_stunned
};

long global_updating_actor_index = NONE;
s_data_array *swarm_component_data;
s_data_array *swarm_data;
s_data_array *actor_data;

/* ---------- code */

void actors_initialize(
	void)
{
	actor_types_initialize();
	actor_data = game_state_data_new("actor", MAXIMUM_ACTORS_PER_MAP, sizeof(actor_datum));
	match_assert(THIS_FILE, 146, actor_data);
	swarm_data = game_state_data_new("swarm", MAXIMUM_NUMBER_OF_ACTIVE_SWARMS, sizeof(swarm_datum));
	match_assert(THIS_FILE, 149, swarm_data);
	swarm_component_data = game_state_data_new("swarm component", MAXIMUM_NUMBER_OF_SWARM_COMPONENTS, sizeof(swarm_component_datum));
	match_assert(THIS_FILE, 152, swarm_component_data);
}

void actors_dispose(
	void)
{
}

void actors_initialize_for_new_map(
	void)
{
	data_make_valid(actor_data);
	data_make_valid(swarm_data);
	data_make_valid(swarm_component_data);
}

void actors_dispose_from_old_map(
	void)
{
	data_make_invalid(actor_data);
	data_make_invalid(swarm_data);
	data_make_invalid(swarm_component_data);
}

long actor_new(
	long character_definition_index)
{
	long actor_index = NONE;
	if (character_definition_index != NONE)
	{
		actor_index = datum_new(actor_data);
		if (actor_index != NONE)
		{
			actor_datum *actor = actor_get(actor_index);
			character_general_properties *general_properties = character_definition_general_properties_get(character_definition_index);
			actor->meta.character_definition_index = character_definition_index;
			actor->meta.swarm = TEST_FLAG(general_properties->flags, _character_general_swarm_bit);
			actor->meta.type = general_properties->type;
			actor->meta.unit_index = NONE;
			actor->meta.swarm_unit_count = 0;
			actor->meta.swarm_original_unit_count = 0;
			actor->meta.swarm_unit_index = NONE;
			actor->meta.swarm_cache_index = NONE;
			actor->meta.squadless = false;
			actor->meta.squad_index = NONE;
			actor->meta.target_squad_index = NONE;
			actor->meta.frozen = true;
			actor->meta.active = false;
			actor->meta.last_active_time = NONE;
#ifdef TAG_BUILD
			actor->meta.dormant = false;
			actor->meta.dormant_desire = false;
#else
			actor->meta.dormant = true;
			actor->meta.dormant_desire = true;
#endif
			actor->meta.service_timer = 0;
			actor->meta.first_prop_ref_index = NONE;
			for (short c = 0; c < MAXIMUM_TRACKED_PROPS_PER_ACTOR; c++)
			{
				actor->meta.tracks[c] = NONE;
			}
			actor->meta.interesting_orphan_index = NONE;
			actor->meta.clump_index = NONE;
			actor->firing_positions.current_position_index = FP_REF_NONE;
			actor->state.mode = _actor_mode_alert;
			actor->state.combat_status = _actor_combat_status_idle;
			actor->state.combat_status_timer = 0;
			actor->state.searching = false;
			actor->state.flying = TEST_FLAG(general_properties->flags, _character_general_flying_bit);
			csmemset(actor->state.behavior_states, 0, sizeof(actor->state.behavior_states));
			for (short c = 0; c < MAX_BEHAVIOR_LAYERS; c++)
			{
				actor->state.behavior_states[c].behavior_index = NONE;
			}
			actor->state.leaf_layer = NONE;
			for (short c = 0; c < NUMBER_OF_BEHAVIOR_CHECK_TIMERS; c++)
			{
				actor->state.behavior_check_timer[c] = NONE;
			}
			actor->commands.first_command_script_index = NONE;
			actor->commands.active_list = NONE;
			actor->input.pathfinding_surface_index = NONE;
			actor->input.pathfinding_sector_index = NONE;
			actor->input.vehicle_index = NONE;
			csmemset(&actor->emotions, 0, sizeof(actor->emotions));
			actor->emotions.last_melee_check_time = NONE;
			actor->emotions.last_vehicle_charge_time = NONE;
			actor->emotions.last_flee_failed_time = NONE;
			actor->emotions.corpse_ignore_time = NONE;
			actor->emotions.unopposable_friend_ignore_time = NONE;
			actor->emotions.unopposable_retreat_prop_index = NONE;
			actor->emotions.unopposable_retreat_start_time = NONE;
			actor->emotions.flee_with_friends_disable_time = NONE;
			actor->emotions.ignorant_of_broken_surfaces = false;
			actor->control.path.destination_orders.destination_type = _destination_none;
			actor->control.path.destination_orders.ignore_target_object_index = NONE;
			actor->control.path.destination.sector_index = NONE;
			csmemset(&actor->control.path.path, 0, sizeof(actor->control.path.path));
			actor->control.moving = false;
			actor->control.moving_forced_by_aiming = false;
			actor->control.fire_state = _actor_fire_state_holding;
			actor->control.fire_state_timer = 0;
			actor->control.burst_disable_timer = 0;
			actor->control.trigger_delay_timer = 0;
			actor->control.blocked_timer = 0;
			actor->control.current_fire_target_timer = 0;
			actor->control.current_fire_target_prop_index = NONE;
			actor->control.grenade_last_check_time = NONE;
			actor->control.grenade_current_prop_index = NONE;
			csmemset(actor->control.vector_avoidance_clear_times, NONE, sizeof(actor->control.vector_avoidance_clear_times));
			actor->control.vector_avoidance_current_direction = NONE;
			actor->control.vector_avoidance_sharp_turn_timer = NONE;
			actor->control.glance_timer = 0;
			actor->control.desired_aiming_vector = *global_forward3d;
			actor->control.desired_facing_vector = *global_forward3d;
			actor->control.desired_looking_vector = *global_forward3d;
			actor->control.idle_vocalization_combat = false;
			actor->control.idle_vocalization_timer = TICKS_PER_SECOND;
			csmemset(&actor->control.turn, 0, sizeof(actor->control.turn));
			actor->target.target_prop_index = NONE;
			actor->target.since_any_target_visible_timer = NONE;
			actor_clear_discarded_firing_positions(actor_index, false);
			actor->firing_positions.pursuit_prop_index = NONE;
			{
				actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
				csmemset(actor_debug, 0, sizeof(actor_debug_info));
				actor_debug->last_path_refresh = NONE;
				actor_debug->aim_last_time = NONE;
				actor_debug->vehicle_avoidance_time = NONE;
				actor_debug->last_melee_time = NONE;
				actor_debug->grenade_eval_time = NONE;
				actor_debug->danger_avoidance_time = NONE;
				actor_debug->charge_last_time = NONE;
				actor_debug->vision_last_time = NONE;
				actor_debug->acknowledgement_player_current_state = NONE;
			}
		}
	}
	return actor_index;
}

long actor_create_for_unit(
	bool swarm,
	long unit_index,
	long character_definition_index,
	long squad_index,
	bool allow_addition_to_other_squads,
	long disallow_actor_index,
	bool initially_braindead)
{
	long actor_index = NONE;
	if (unit_index != NONE && character_definition_index != NONE)
	{
		squad_datum *squad = squad_get(squad_index);
		bool valid = true;
		if (swarm)
		{
			squad_actor_iterator iterator;
			actor_datum *actor;
			squad_actor_iterator_new(&iterator, squad_index);
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				if (actor->meta.swarm && iterator.index != disallow_actor_index && actor->meta.swarm_unit_count < MAXIMUM_NUMBER_OF_UNITS_PER_SWARM && actor->meta.character_definition_index == character_definition_index && (allow_addition_to_other_squads || actor->meta.squad_index == squad_index))
				{
					actor_index = iterator.index;
					break;
				}
			}
		}
		if (valid && actor_index == NONE)
		{
			actor_index = actor_new(character_definition_index);
			if (actor_index != NONE)
			{
				actor_datum *actor = actor_get(actor_index);
				if (squad_index == NONE)
				{
					squadless_attach_actor(actor_index);
				}
				else
				{
					if (!DATUM_INDEX_TO_IDENTIFIER(squad_index))
					{
						squad_index = BUILD_DATUM_INDEX(squad->identifier, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index));
					}
					squad_attach_actor(actor_index, (short)squad_index, false);
				}
				if (initially_braindead)
				{
					actor->state.mode = _actor_mode_braindead;
					if (actor->meta.active)
					{
						actor_set_dormant(actor_index, false);
					}
				}
				else
				{
					actor->state.mode = _actor_mode_alert;
				}
				if (actor->meta.swarm != actor_type_get_swarm(actor->meta.type))
				{
					actor_delete(actor_index, false);
					actor_index = NONE;
				}
			}
		}
		if (actor_index != NONE)
		{
			actor_datum *actor;
			squad_definition *squad_definition;
			if (swarm)
			{
				bool success = actor_swarm_attach_unit(actor_index, unit_index);
				if (!success)
				{
					actor_datum *actor = actor_get(actor_index);
					if (actor->meta.swarm_unit_count == 0)
					{
						actor_delete(actor_index, false);
					}
					actor_index = NONE;
				}
			}
			else
			{
				actor_attach_unit(actor_index, unit_index);
			}
			actor = actor_get(actor_index);
			squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			if (squad_definition->team_index != 0)
			{
				actor_set_team(actor_index, squad_definition->team_index);
			}
			else
			{
				actor_set_team(actor_index, g_actor_type_default_team[actor->meta.type]);
			}
			actor_verify_activation(actor_index);
		}
	}
	return actor_index;
}

void actor_customize_unit(
	long character_definition_index,
	long unit_index,
	long weapon_definition_index,
	short grenade_type)
{
	character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(character_definition_index);
	if (vitality_properties && (vitality_properties->body_vitality > 0.0f || vitality_properties->shield_vitality > 0.0f))
	{
		object_initialize_vitality(unit_index, &vitality_properties->body_vitality, &vitality_properties->shield_vitality);
	}
	if (weapon_definition_index != NONE)
	{
		object_placement_data placement_data;
		long weapon_index;
		object_placement_data_new(&placement_data, weapon_definition_index, unit_index);
		weapon_index = object_new(&placement_data);
		if (weapon_index != NONE)
		{
			if (!unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_as_only_weapon))
			{
				object_delete(weapon_index);
			}
			else
			{
				unit_action_submit(unit_index, _unit_action_weapon_switch);
			}
		}
	}
	if (grenade_type != NONE)
	{
		character_grenade_properties *grenade_properties = character_grenade_properties_get(character_definition_index, grenade_type);
		if (grenade_properties)
		{
			short grenade_count = _random_range(get_global_random_seed_address(), THIS_FILE, 605, grenade_properties->grenades_lower_bound, grenade_properties->grenades_upper_bound + 1);
			unit_add_grenade_type_to_inventory(unit_index, grenade_type, grenade_count);
		}
	}
}

long actor_place(
	long character_definition_index,
	long squad_index,
	actor_starting_location_definition *starting_location,
	bool allow_major_upgrade)
{
	struct character_definition *character_definition;
	long unit_index;
	character_general_properties *general_properties;
	long actor_index = NONE;
	match_assert(THIS_FILE, 670, starting_location);
	objects_garbage_collection();
	character_definition = character_definition_get(character_definition_index);
	general_properties = character_definition_general_properties_get(character_definition_index);
	match_assert(THIS_FILE, 677, general_properties);
	if (allow_major_upgrade && character_definition->major_character_reference.index != NONE)
	{
		character_definition_index = character_definition->major_character_reference.index;
		character_definition = character_definition_get(character_definition_index);
	}
	{
		object_placement_data placement_data;
		object_placement_data_new(&placement_data, character_definition->unit_reference.index, NONE);
		placement_data.position = starting_location->position;
		placement_data.variant_name = character_definition->variant_name;
		vector3d_from_angle(&placement_data.forward, starting_location->facing);
		unit_index = object_new(&placement_data);
	}
	if (unit_index == NONE)
	{
		squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
		error(_error_silent, "AI WARNING: cannot create unit for actor %s %s", tag_name_strip_path(tag_get_name(character_definition_index)), squad_definition->name);
	}
	if (unit_index != NONE)
	{
		squad_definition *squad_definition = squad_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
		bool swarm = TEST_FLAG(general_properties->flags, _character_general_swarm_bit);
		bool initially_braindead = false;
		long weapon_palette_index = NONE;
		long weapon_index = NONE;
		short grenade_type = NONE;
		if (starting_location->weapon_palette_index != NONE)
		{
			weapon_palette_index = starting_location->weapon_palette_index;
		}
		else if (squad_definition->weapon_palette_index != NONE)
		{
			weapon_palette_index = squad_definition->weapon_palette_index;
		}
		{
			scenario *scenario = global_scenario_get();
			if (weapon_palette_index >= 0 && weapon_palette_index < scenario->weapon_palette.count)
			{
				scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->weapon_palette, weapon_palette_index, scenario_object_palette_entry);
				weapon_index = palette_entry->reference.index;
			}
		}
		if (starting_location->grenade_type - 1 != NONE)
		{
			grenade_type = starting_location->grenade_type - 1;
		}
		else if (squad_definition->grenade_type - 1 != NONE)
		{
			grenade_type = squad_definition->grenade_type - 1;
		}
		actor_customize_unit(character_definition_index, unit_index, weapon_index, grenade_type);
		if (squad_definition)
		{
			initially_braindead = TEST_FLAG(squad_definition->flags, _squad_braindead_bit);
		}
		actor_index = actor_create_for_unit(swarm, unit_index, character_definition_index, squad_index, false, NONE, initially_braindead);
		if (actor_index == NONE)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			error(_error_silent, "AI WARNING: cannot create actor %s %s", tag_name_strip_path(tag_get_name(character_definition_index)), squad_definition->name);
		}
	}
	if (actor_index == NONE || unit_index == NONE)
	{
		if (unit_index != NONE)
		{
			object_delete(unit_index);
			unit_index = NONE;
		}
		if (actor_index != NONE)
		{
			actor_delete(actor_index, false);
			actor_index = NONE;
		}
	}
	if (actor_index != NONE)
	{
		actor_verify_activation(actor_index);
	}
	return actor_index;
}

short actors_spawn_from_unit(
	long unit_index,
	long character_definition_index,
	short count,
	real velocity)
{
	short spawn_count = 0;
	match_vassert(THIS_FILE, 808, false, "AI ERROR: actors_spawn_from_unit not implemented");
	return spawn_count;
}

void actor_attach_unit(
	long actor_index,
	long unit_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	if (unit->unit.actor_index == actor_index)
	{
	}
	else
	{
		if (unit->unit.swarm_actor_index != NONE)
		{
			actor_swarm_detach_from_unit(unit->unit.swarm_actor_index, unit_index);
		}
		if (unit->unit.actor_index != NONE)
		{
			actor_delete(unit->unit.actor_index, false);
		}
		if (actor->meta.unit_index != NONE)
		{
			actor_detach_from_unit(actor_index);
		}
		match_assert(THIS_FILE, 937, !actor->meta.swarm);
		match_assert(THIS_FILE, 938, actor->meta.unit_index == NONE);
		match_assert(THIS_FILE, 939, unit->unit.actor_index == NONE);
		match_assert(THIS_FILE, 940, unit->unit.swarm_actor_index == NONE);
		actor->meta.unit_index = unit_index;
		unit->unit.actor_index = actor_index;
		actor->meta.team_index = unit->object.owner_team_index;
		actor_input_update(actor_index);
		if (actor->input.position.body_location.cluster_index == NONE)
		{
			squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), struct squad_definition);
			error(_error_silent, "AI WARNING: Actor spawned outside the BSP in squad %s!", squad_definition->name);
			object_delete(unit_index);
		}
		object_set_automatic_deactivation(unit_index, false);
		if (actor->meta.dormant)
		{
			object_deactivate(unit_index);
		}
		else
		{
			object_activate(unit_index);
		}
		unit_set_actively_controlled(unit_index, true);
	}
	actor_verify_activation(actor_index);
}

void actor_set_team(
	long actor_index,
	short team_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_cache_index != NONE)
		{
			swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			for (short i = 0; i < swarm->unit_count; i++)
			{
				unit_datum *unit = unit_get(swarm->unit_indices[i]);
				unit->object.owner_team_index = team_index;
			}
		}
		else
		{
			long unit_index = actor->meta.swarm_unit_index;
			while (unit_index != NONE)
			{
				unit_datum *unit = unit_get(unit_index);
				unit->object.owner_team_index = team_index;
				unit_index = unit->unit.swarm_next_unit_index;
			}
		}
	}
	else if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit;
		actor->meta.team_index = team_index;
		unit = unit_get(actor->meta.unit_index);
		unit->object.owner_team_index = team_index;
	}
}

bool actor_set_active(
	long actor_index,
	bool active)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;
	actor_verify_activation(actor_index);
	if (actor->meta.active != active)
	{
		if (active)
		{
			if (actor->meta.swarm)
			{
				actor_swarm_cache_new(actor_index);
				if (actor->meta.swarm_cache_index == NONE)
				{
					error(_error_silent, "swarm tried to become active but couldn't, erasing %d units", actor->meta.swarm_unit_count);
					actor->meta.erase_next_tick = true;
					success = false;
				}
			}
			if (actor->meta.clump_index != NONE)
			{
				clump_datum *clump = clump_get(actor->meta.clump_index);
				if (!clump->active)
				{
					clump_activate(actor->meta.clump_index);
				}
			}
		}
		else
		{
			actor_swarm_cache_delete(actor_index);
		}
		if (success)
		{
			if (active)
			{
				actor->meta.active = true;
				if (actor->state.mode == _actor_mode_braindead)
				{
					actor_set_dormant(actor_index, false);
				}
			}
			else
			{
				actor_set_dormant(actor_index, true);
				actor->meta.active = false;
				actor->meta.last_active_time = game_time_get();
			}
		}
	}
	actor_verify_activation(actor_index);
	return success;
}

void actor_set_dormant(
	long actor_index,
	bool dormant)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.active && actor->meta.dormant != dormant)
	{
		if (actor->meta.swarm)
		{
			if (actor->meta.swarm_cache_index != NONE)
			{
				swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
				for (short i = 0; i < swarm->unit_count; i++)
				{
					if (dormant)
					{
						object_deactivate(swarm->unit_indices[i]);
					}
					else
					{
						object_activate(swarm->unit_indices[i]);
					}
				}
			}
			else
			{
				long unit_index = actor->meta.swarm_unit_index;
				while (unit_index != NONE)
				{
					unit_datum *unit = unit_get(unit_index);
					if (dormant)
					{
						object_deactivate(unit_index);
					}
					else
					{
						object_activate(unit_index);
					}
					unit_index = unit->unit.swarm_next_unit_index;
				}
			}
		}
		else if (actor->meta.unit_index != NONE)
		{
			if (dormant)
			{
				object_deactivate(actor->meta.unit_index);
			}
			else
			{
				object_activate(actor->meta.unit_index);
			}
		}
		actor->meta.dormant = dormant;
		if (!dormant)
		{
			actor->meta.become_dormant_timer = 0;
		}
	}
	actor_verify_activation(actor_index);
}

real_argb_color const *actor_activation_debug_color(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	real_argb_color const *color = global_real_argb_white;
	if (actor->meta.active)
	{
		if (actor->meta.dormant)
		{
			color = global_real_argb_blue;
		}
		else if (actor->meta.dormant_desire)
		{
			if (actor->meta.become_dormant_timer > 0)
			{
				color = global_real_argb_green;
			}
			else
			{
				color = global_real_argb_yellow;
			}
		}
		else
		{
			color = global_real_argb_white;
		}
	}
	else
	{
		bool wrong_structure_bsp = false;
		if (wrong_structure_bsp)
		{
			color = global_real_argb_red;
		}
		else
		{
			color = global_real_argb_purple;
		}
	}
	return color;
}

void actor_verify_activation(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (!actor->meta.active && !actor->meta.dormant)
	{
	}
	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_cache_index != NONE)
		{
			swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			for (short i = 0; i < swarm->unit_count; i++)
			{
				actor_verify_unit_activation(actor_index, swarm->unit_indices[i], "active swarm");
			}
		}
		else
		{
			long unit_index = actor->meta.swarm_unit_index;
			while (unit_index != NONE)
			{
				unit_datum *unit = unit_get(unit_index);
				actor_verify_unit_activation(actor_index, unit_index, "inactive swarm");
				unit_index = unit->unit.swarm_next_unit_index;
			}
		}
	}
	else if (actor->meta.unit_index != NONE)
	{
		actor_verify_unit_activation(actor_index, actor->meta.unit_index, "individual");
	}
}

static void actor_verify_unit_activation(
	long actor_index,
	long unit_index,
	char const *description)
{
	object_header_datum *object_header = object_header_get(unit_index);
	unit_datum *unit = unit_get(unit_index);
	actor_datum *actor = actor_get(actor_index);
	if (unit->object.parent_object_index != NONE)
	{
	}
	else if (unit->unit.last_vehicle_index + TICKS_PER_SECOND >= game_time_get())
	{
	}
	else if (actor->meta.dormant != !TEST_FLAG(object_header->flags, _object_header_active_bit))
	{
		error(_error_silent, "%s unit activation logic error", description);
	}
}

bool actor_swarm_attach_unit(
	long actor_index,
	long unit_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	bool success = true;
	if (unit->unit.swarm_actor_index == actor_index)
	{
	}
	else
	{
		long swarm_component_index = NONE;
		if (actor->meta.swarm_cache_index != NONE)
		{
			swarm_component_index = datum_new(swarm_component_data);
			success = swarm_component_index != NONE;
		}
		if (!success)
		{
			error(_error_silent, "unable to create any more swarm components (max %d)", MAXIMUM_NUMBER_OF_SWARM_COMPONENTS);
		}
		else
		{
			if (unit->unit.swarm_actor_index != NONE)
			{
				actor_swarm_detach_from_unit(unit->unit.swarm_actor_index, unit_index);
			}
			if (unit->unit.actor_index != NONE)
			{
				actor_delete(unit->unit.actor_index, false);
			}
			if (actor->meta.unit_index != NONE)
			{
				actor_detach_from_unit(actor_index);
			}
			match_assert(THIS_FILE, 1353, actor->meta.swarm);
			match_assert(THIS_FILE, 1354, actor->meta.unit_index == NONE);
			match_assert(THIS_FILE, 1355, unit->unit.actor_index == NONE);
			match_assert(THIS_FILE, 1356, unit->unit.swarm_actor_index == NONE);
			match_assert(THIS_FILE, 1359, actor->meta.swarm_unit_count < MAXIMUM_NUMBER_OF_UNITS_PER_SWARM);
			unit->unit.swarm_actor_index = actor_index;
			unit->unit.swarm_next_unit_index = actor->meta.swarm_unit_index;
			unit->unit.swarm_prev_unit_index = NONE;
			if (actor->meta.swarm_unit_index != NONE)
			{
				unit_datum *swarm_first_unit = unit_get(actor->meta.swarm_unit_index);
				match_assert(THIS_FILE, 1370, swarm_first_unit->unit.swarm_prev_unit_index == NONE);
				swarm_first_unit->unit.swarm_prev_unit_index = unit_index;
			}
			actor->meta.swarm_unit_index = unit_index;
			if (actor->meta.swarm_cache_index != NONE)
			{
				actor_swarm_component_setup(actor->meta.swarm_cache_index, unit_index, swarm_component_index);
			}
			actor->meta.swarm_unit_count += 1;
			actor->meta.swarm_original_unit_count += 1;
			actor->meta.team_index = unit->object.owner_team_index;
			object_set_automatic_deactivation(unit_index, false);
			if (actor->meta.dormant)
			{
				object_deactivate(unit_index);
			}
			else
			{
				object_activate(unit_index);
			}
			unit_set_actively_controlled(unit_index, true);
		}
	}
	return success;
}

static void actor_swarm_component_setup(
	long swarm_index,
	long unit_index,
	long swarm_component_index)
{
	swarm_datum *swarm = swarm_get(swarm_index);
	swarm_component_datum *swarm_component = swarm_component_get(swarm_component_index);
	swarm_component->combat_target_prop_index = NONE;
	match_assert(THIS_FILE, 1298, swarm->unit_count < MAXIMUM_NUMBER_OF_UNITS_PER_SWARM);
	swarm->unit_indices[swarm->unit_count] = unit_index;
	swarm->component_indices[swarm->unit_count] = swarm_component_index;
	swarm->unit_count += 1;
	actor_swarm_component_refresh(unit_index, swarm_component_index);
}

void actor_detach_from_unit(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		object_set_automatic_deactivation(actor->meta.unit_index, true);
		unit_set_actively_controlled(actor->meta.unit_index, false);
		match_assert(THIS_FILE, 1417, unit->unit.actor_index == actor_index);
		unit->unit.actor_index = NONE;
		actor->meta.unit_index = NONE;
	}
}

void actor_swarm_detach_from_unit(
	long actor_index,
	long unit_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	if (unit->unit.swarm_actor_index == actor_index)
	{
		match_assert(THIS_FILE, 1435, actor->meta.swarm_unit_count > 0);
		object_set_automatic_deactivation(unit_index, true);
		unit_set_actively_controlled(unit_index, false);
		if (actor->meta.swarm_cache_index != NONE)
		{
			swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			bool found = false;
			match_assert(THIS_FILE, 1447, swarm->actor_index == actor_index);
			match_assert(THIS_FILE, 1448, swarm->unit_count == actor->meta.swarm_unit_count);
			for (short i = 0; i < swarm->unit_count; i++)
			{
				if (swarm->unit_indices[i] == unit_index)
				{
					long swarm_component_index = swarm->component_indices[i];
					swarm->unit_count -= 1;
					if (i < swarm->unit_count)
					{
						swarm->unit_indices[i] = swarm->unit_indices[swarm->unit_count];
						swarm->component_indices[i] = swarm->component_indices[swarm->unit_count];
					}
					datum_delete(swarm_component_data, swarm_component_index);
					found = true;
					break;
				}
			}
			match_assert(THIS_FILE, 1470, found);
		}
		if (unit->unit.swarm_prev_unit_index != NONE)
		{
			unit_datum *prev_unit = unit_get(unit->unit.swarm_prev_unit_index);
			prev_unit->unit.swarm_next_unit_index = unit->unit.swarm_next_unit_index;
		}
		else
		{
			actor->meta.swarm_unit_index = unit->unit.swarm_next_unit_index;
		}
		if (unit->unit.swarm_next_unit_index != NONE)
		{
			unit_datum *next_unit = unit_get(unit->unit.swarm_next_unit_index);
			next_unit->unit.swarm_prev_unit_index = unit->unit.swarm_prev_unit_index;
		}
		unit->unit.swarm_actor_index = NONE;
		actor->meta.swarm_unit_count -= 1;
	}
}

void actor_delete_prop_refs(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		actor_switch_props(actor_index, iterator.index, NONE);
		prop_ref_delete(NONE, NONE, iterator.index);
	}
	actor->meta.first_prop_ref_index = NONE;
}

void actor_delete(
	long actor_index,
	bool died)
{
	static profile_section profile_section_actor_delete = { "actor_delete", NONE, true };

	actor_datum *actor;
	profile_enter(profile_section_actor_delete);
	actor = actor_get(actor_index);
	match_assert(THIS_FILE, 1529, actor_index != global_updating_actor_index);
	if (ai_debug.selected_actor_index == actor_index)
	{
		ai_debug.selected_actor_index = NONE;
	}
	if (ai_debug.aiming_validity_actor_index == actor_index)
	{
		ai_debug.aiming_validity_actor_index = NONE;
	}
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->deactivate)
		{
			behavior->deactivate(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL);
		}
	}
	cs_remove_all(actor_index);
	if (actor->meta.squadless)
	{
		squadless_detach_actor(actor_index);
	}
	else
	{
		squad_detach_actor(actor_index, died);
	}
	if (actor->meta.swarm)
	{
		actor_swarm_cache_delete(actor_index);
		while (actor->meta.swarm_unit_index != NONE)
		{
			actor_swarm_detach_from_unit(actor_index, actor->meta.swarm_unit_index);
		}
	}
	else
	{
		actor_detach_from_unit(actor_index);
	}
	if (actor->meta.clump_index != NONE)
	{
		clump_remove_actor(actor->meta.clump_index, actor_index);
	}
	actor_delete_prop_refs(actor_index);
	{
		c_data_iterator<prop_datum> iterator;
		iterator.begin(prop_data);
		while (iterator.next())
		{
			prop_datum *prop = iterator.get_datum();
			if (prop->actor_index == actor_index)
			{
				prop->actor_index = NONE;
			}
		}
	}
	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		firing_position_definition *firing_position = firing_position_ref_get_definition(actor->firing_positions.current_position_index);
		firing_position->owner_actor_index = NONE;
	}
	ai_debug_actor_deleted(actor_index);
	ai_conversation_actor_deleted(actor_index);
	datum_delete(actor_data, actor_index);
	profile_exit(profile_section_actor_delete);
}

long actor_swarm_cache_new(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm_cache_index == NONE)
	{
		actor->meta.swarm_cache_index = datum_new(swarm_data);
		if (actor->meta.swarm_cache_index == NONE)
		{
			error(_error_silent, "exceeded MAXIMUM_NUMBER_OF_ACTIVE_SWARMS (%d)", MAXIMUM_NUMBER_OF_ACTIVE_SWARMS);
		}
		else
		{
			swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			long unit_index = actor->meta.swarm_unit_index;
			match_assert(THIS_FILE, 1648, actor->meta.swarm_unit_count <= MAXIMUM_NUMBER_OF_UNITS_PER_SWARM);
			swarm->actor_index = actor_index;
			swarm->unit_count = 0;
			while (unit_index != NONE)
			{
				unit_datum *swarm_unit = unit_get(unit_index);
				long swarm_component_index = datum_new(swarm_component_data);
				if (swarm_component_index == NONE)
				{
					error(_error_silent, "unable to create any more swarm components (max %d)", MAXIMUM_NUMBER_OF_SWARM_COMPONENTS);
					break;
				}
				actor_swarm_component_setup(actor->meta.swarm_cache_index, unit_index, swarm_component_index);
				unit_index = swarm_unit->unit.swarm_next_unit_index;
			}
		}
	}
	return actor->meta.swarm_cache_index;
}

void actor_swarm_cache_delete(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm_cache_index != NONE)
	{
		swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		for (short i = 0; i < swarm->unit_count; i++)
		{
			datum_delete(swarm_component_data, swarm->component_indices[i]);
		}
		datum_delete(swarm_data, actor->meta.swarm_cache_index);
		actor->meta.swarm_cache_index = NONE;
	}
}

static void actor_swarm_component_refresh(
	long unit_index,
	long swarm_component_index)
{
	unit_datum *unit = unit_get(unit_index);
	swarm_component_datum *swarm_component = swarm_component_get(swarm_component_index);
	long surface_index = NONE;
	if (unit->object.type == _object_type_biped)
	{
		biped_datum *biped = (biped_datum *)unit;
		surface_index = biped->biped.support_surface_index;
	}
	object_get_origin(unit_index, &swarm_component->position);
	swarm_component->surface_index = surface_index;
}

bool actor_is_noncombat(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool noncombat = actor->state.mode < _actor_mode_combat;
	return noncombat;
}

bool actor_in_combat(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool in_combat = actor->state.combat_status >= _actor_combat_status_active;
	return in_combat;
}

bool actor_is_fighting(
	long actor_index)
{
	return actor_executing(actor_index, _engage_behavior);
}

bool actor_attacking_target(
	long actor_index,
	real_vector3d *attack_vector)
{
	actor_datum *actor = actor_get(actor_index);
	bool attacking = false;
	match_assert(THIS_FILE, 1757, attack_vector);
	if (target_get_prop_class(actor) > _prop_class_visible_enemy && actor_executing(actor_index, _engage_behavior))
	{
		if (actor->control.grenade_trying_to_throw)
		{
			attacking = true;
			*attack_vector = actor->input.aiming_vector;
		}
		else if (actor->control.current_fire_target_type > _actor_fire_target_none)
		{
			attacking = true;
			*attack_vector = actor->control.current_fire_target_aim_vector;
		}
	}
	return attacking;
}

bool actor_is_leaping(
	long actor_index)
{
	return actor_executing(actor_index, _melee_leaping_charge_behavior);
}

long actor_get_weapon(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long weapon_index = NONE;
	if (actor->input.vehicle_gunner && actor->input.vehicle_index != NONE)
	{
		weapon_index = unit_get_current_weapon(actor->input.vehicle_index);
	}
	if (weapon_index == NONE && actor->meta.unit_index != NONE)
	{
		weapon_index = unit_get_current_weapon(actor->meta.unit_index);
	}
	return weapon_index;
}

bool actor_has_ranged_weapon(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = actor_get_weapon(actor_index) != NONE;
	if (result && actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (TEST_FLAG(unit->object.damage_flags, _object_ranged_attack_inhibited_bit))
		{
			result = false;
		}
	}
	return result;
}

long actor_target_unit_index(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long target_unit_index = NONE;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		target_unit_index = pref->object_index;
	}
	return target_unit_index;
}

void actor_switch_props(
	long actor_index,
	long prop_index,
	long replacement_prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index == prop_index)
	{
		actor->target.target_prop_index = replacement_prop_index;
	}
	if (actor->control.current_fire_target_type == _actor_fire_target_prop && actor->control.current_fire_target_prop_index == prop_index)
	{
		actor->control.current_fire_target_prop_index = replacement_prop_index;
		if (replacement_prop_index == NONE)
		{
			actor->control.current_fire_target_type = _actor_fire_target_none;
		}
	}
	if (actor->control.grenade_current_prop_index == prop_index)
	{
		actor->control.grenade_current_prop_index = replacement_prop_index;
	}
	if (actor->stimuli.surprise_prop_index == prop_index)
	{
		actor->stimuli.surprise_prop_index = replacement_prop_index;
	}
	if (actor->stimuli.panic_prop_index == prop_index)
	{
		actor->stimuli.panic_prop_index = replacement_prop_index;
	}
	if (actor->emotions.unopposable_retreat_prop_index == prop_index)
	{
		if (replacement_prop_index == NONE)
		{
			actor->emotions.unopposable_retreat_timer = 0;
		}
		actor->emotions.unopposable_retreat_prop_index = replacement_prop_index;
	}
	if (actor->control.path.destination_orders.destination_type == _destination_prop && actor->control.path.destination_orders.prop.prop_index == prop_index)
	{
		if (replacement_prop_index == NONE)
		{
			actor->control.path.destination_orders.destination_type = _destination_none;
			actor->control.path.destination_orders.ignore_target_object_index = NONE;
		}
		else
		{
			actor->control.path.destination_orders.prop.prop_index = replacement_prop_index;
		}
	}
	if (actor->control.glance_direction.type == _direction_specification_prop && actor->control.glance_direction.prop_index == prop_index)
	{
		actor->control.glance_direction.prop_index = replacement_prop_index;
	}
	if (actor->control.idle_major_direction.type == _direction_specification_prop && actor->control.idle_major_direction.prop_index == prop_index)
	{
		actor->control.idle_major_direction.prop_index = replacement_prop_index;
	}
	if (actor->control.idle_minor_direction.type == _direction_specification_prop && actor->control.idle_minor_direction.prop_index == prop_index)
	{
		actor->control.idle_minor_direction.prop_index = replacement_prop_index;
	}
	if (actor->meta.swarm && actor->meta.swarm_cache_index != NONE)
	{
		swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		for (short i = 0; i < swarm->unit_count; i++)
		{
			swarm_component_datum *swarm_component = swarm_component_get(swarm->component_indices[i]);
			if (swarm_component->combat_target_prop_index == prop_index)
			{
				swarm_component->combat_target_prop_index = replacement_prop_index;
			}
		}
	}
}

void actor_flush_position_indices(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor_set_current_firing_position(actor_index, FP_REF_NONE);
	if (actor->control.path.destination_orders.destination_type == _destination_firing_position || actor->control.path.destination_orders.destination_type == _destination_move_position)
	{
		actor->control.path.destination_orders.destination_type = _destination_none;
		actor->control.path.destination_orders.ignore_target_object_index = NONE;
	}
}

void actor_flush_structure_indices(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->input.position.body_location.cluster_index = NONE;
	actor->input.position.body_location.leaf_index = NONE;
	actor->input.pathfinding_surface_index = NONE;
	actor->input.pathfinding_sector_index = NONE;
	if (actor->orders.move.destination.destination_type == _destination_raw_location)
	{
		actor->orders.move.destination.raw.sector_index = NONE;
	}
	if (actor->control.path.destination_orders.destination_type == _destination_raw_location)
	{
		actor->control.path.destination_orders.raw.sector_index = NONE;
	}
	actor->control.path.destination.sector_index = NONE;
	if (actor->meta.swarm && actor->meta.swarm_cache_index != NONE)
	{
		swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		for (short i = 0; i < swarm->unit_count; i++)
		{
			swarm_component_datum *swarm_component = swarm_component_get(swarm->component_indices[i]);
			swarm_component->surface_index = NONE;
		}
	}
}

bool actor_get_running_blind_vector(
	long actor_index,
	real_vector3d *run_vector)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	match_assert(THIS_FILE, 2031, run_vector);
	if (actor->meta.swarm)
	{
	}
	else
	{
		if (actor->control.moving)
		{
			*run_vector = actor->control.moving_towards_vector;
			success = true;
		}
		else if (actor->control.path.path.valid)
		{
			vector_from_points3d(&actor->input.position.body_position, &actor->control.path.destination.point, run_vector);
			success = true;
		}
	}
	if (success && normalize3d(run_vector) == 0.0f)
	{
		success = false;
	}
	return success;
}

bool actor_has_unlimited_grenades(
	long actor_index)
{
	bool unlimited_grenades = true;
	return unlimited_grenades;
}

void actor_handle_damage(
	long actor_index,
	short damage_category,
	long aggressor_unit_index,
	real damage_fraction,
	real_vector3d *damage_velocity)
{
	if (aggressor_unit_index != NONE)
	{
		long aggressor_prop_index = prop_ref_get_base_by_unit_index(actor_index, aggressor_unit_index, true, false);
		if (aggressor_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(aggressor_prop_index);
			actor_position_data sense_position;
			prop_view *view;
			prop_datum *cprop;
			if (!tracking_prop_ref(pref) && track_prop_ref(pref))
			{
				track_prop_ref(actor_index, aggressor_prop_index, 3);
			}
			actor_perception_find_sense_position(actor_index, &prop_state_get(pref)->body_position, &sense_position);
			actor_prop_state_refresh(actor_index, aggressor_prop_index, &sense_position, NULL, true);
			view = prop_view_get(pref);
			cprop = prop_get(pref->prop_index);
			if (view)
			{
				if (cprop->player)
				{
					view->damage_inflicted_on_me += 0.2f * damage_fraction;
				}
				else
				{
					view->damage_inflicted_on_me += damage_fraction;
				}
				view->ticks_since_damage = 0;
				view->currently_damaging_me = true;
			}
			cprop->damage_inflicted += damage_fraction;
			if (!prop_acknowledged(pref))
			{
				aggressor_prop_index = NONE;
			}
		}
		actor_stimulus_damage(actor_index, damage_category, aggressor_prop_index, damage_fraction, damage_velocity);
	}
}

void actor_handle_stun(
	long actor_index,
	real stun,
	real_vector3d *damage_velocity)
{
	actor_datum *actor = actor_get(actor_index);
	character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);
	if (vitality_properties && stun > vitality_properties->ai_stun_threshold)
	{
		actor->stimuli.stunned = true;
		actor->stimuli.stun_level = stun;
		actor->stimuli.stunned_vector = *damage_velocity;
		if (normalize3d(&actor->stimuli.stunned_vector) == 0.0f)
		{
			actor->stimuli.stunned_vector = *global_forward3d;
		}
	}
}

void actor_erase(
	long actor_index,
	bool immediate)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm)
	{
		while (actor->meta.swarm_unit_index != NONE)
		{
			long unit_index = actor->meta.swarm_unit_index;
			actor_swarm_detach_from_unit(actor_index, unit_index);
			if (immediate)
			{
				object_delete_immediately(unit_index);
			}
			else
			{
				object_delete(unit_index);
			}
		}
		actor_delete(actor_index, true);
	}
	else
	{
		long unit_index = actor->meta.unit_index;
		actor_died(actor_index);
		if (immediate)
		{
			object_delete_immediately(unit_index);
		}
		else
		{
			object_delete(unit_index);
		}
	}
}

void actor_kill(
	long actor_index,
	bool silent,
	bool delayed)
{
	actor_datum *actor = actor_get(actor_index);
	long squad_index = actor->meta.squad_index;
	if (actor->meta.swarm)
	{
		long unit_index = actor->meta.swarm_unit_index;
		while (unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);
			if (silent)
			{
				SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_silent_bit, true);
			}
			else
			{
				SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_bit, true);
			}
			if (!delayed)
			{
				actor_swarm_detach_from_unit(actor_index, unit_index);
			}
			unit_index = unit->unit.swarm_next_unit_index;
		}
	}
	else
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (silent)
		{
			SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_silent_bit, true);
		}
		else
		{
			SET_FLAG(unit->object.damage_flags, _object_die_act_of_god_bit, true);
		}
		if (!delayed)
		{
			actor_detach_from_unit(actor_index);
		}
	}
	if (!delayed)
	{
		actor_delete(actor_index, true);
		if (squad_index != NONE)
		{
			squad_update_status(squad_index);
		}
	}
}

void actor_died(
	long actor_index)
{
	static profile_section profile_section_actor_died = { "actor_died", NONE, true };

	profile_enter(profile_section_actor_died);
	actor_datum *actor = actor_get(actor_index);
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
	if (actor->state.mode == _actor_mode_combat && actor->state.combat_status >= _actor_combat_status_active)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (unit_controllable(actor->meta.unit_index) && unit_get_current_weapon(actor->meta.unit_index) != NONE && unit->unit.weapon_drop_delay_ticks > 0)
		{
			real chance;
			if (weapon_properties)
			{
				chance = PIN(weapon_properties->death_wildfire_chance, 0.1f, 0.6f);
			}
			else
			{
				chance = 0.1f;
			}
			if (actor->emotions.berserk || (actor->control.current_fire_target_type > _actor_fire_target_none && actor->control.current_fire_target_distance < 3.0f))
			{
				real new_chance = MIN(4.0f * chance, 0.6f);
				chance = MAX(chance, new_chance);
			}
			if (_real_random(get_global_random_seed_address(), THIS_FILE, 2311) < chance)
			{
				real wildfire_time;
				short drop_ticks;
				if (!weapon_properties || weapon_properties->death_wildfire_time == 0.0f)
				{
					wildfire_time = _real_random_range(get_global_random_seed_address(), THIS_FILE, 2319, 0.8f, 1.3f);
				}
				else
				{
					wildfire_time = PIN(weapon_properties->death_wildfire_time, 0.8f, 1.3f);
				}
				drop_ticks = (short)(wildfire_time * TICKS_PER_SECOND);
				unit_persistent_control(actor->meta.unit_index, drop_ticks, FLAG(_unit_control_weapon_primary_trigger_bit));
				unit->unit.weapon_drop_delay_ticks = (char)drop_ticks;
			}
		}
	}
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		real grenade_random = _real_random(get_global_random_seed_address(), THIS_FILE, 2337);
		long weapon_index = unit_get_current_weapon(actor->meta.unit_index);
		short grenade_type = unit_get_current_grenade_type(actor->meta.unit_index);
		character_grenade_properties *grenade_properties = character_grenade_properties_get(actor->meta.character_definition_index, grenade_type);
		if (!ai_globals->grenades_enabled || (grenade_properties && grenade_random < grenade_properties->dont_drop_grenades_chance))
		{
			csmemset(unit->unit.grenade_counts, 0, sizeof(unit->unit.grenade_counts));
		}
		if (weapon_properties && weapon_index != NONE)
		{
			if (weapon_properties->weapon_loaded_lower_bound > 0.0f || weapon_properties->weapon_loaded_upper_bound > 0.0f)
			{
				real weapon_loaded = _real_random_range(get_global_random_seed_address(), THIS_FILE, 2353, weapon_properties->weapon_loaded_lower_bound, weapon_properties->weapon_loaded_upper_bound);
				weapon_set_current_amount(weapon_index, weapon_loaded);
			}
			if (weapon_properties->weapon_ammo_lower_bound > 0 || weapon_properties->weapon_ammo_upper_bound > 0)
			{
				short ammo_counts[2];
				csmemset(ammo_counts, 0, sizeof(ammo_counts));
				ammo_counts[0] = _random_range(get_global_random_seed_address(), THIS_FILE, 2363, weapon_properties->weapon_ammo_lower_bound, weapon_properties->weapon_ammo_upper_bound + 1);
				weapon_set_total_rounds(weapon_index, ammo_counts);
			}
		}
	}
	actor_delete(actor_index, true);
	profile_exit(profile_section_actor_died);
}

void actor_swarm_unit_died(
	long actor_index,
	long unit_index)
{
	actor_datum *actor = actor_get(actor_index);
	match_assert(THIS_FILE, 2384, actor->meta.swarm);
	actor_swarm_detach_from_unit(actor_index, unit_index);
	if (actor->meta.swarm_unit_count == 0)
	{
		match_assert(THIS_FILE, 2389, actor->meta.swarm_unit_index == NONE);
		actor_delete(actor_index, true);
	}
}

void actors_update(
	void)
{
	ai_globals->last_highest_service_timer = ai_globals->current_highest_service_timer;
	ai_globals->current_highest_service_timer = 0;
	ai_globals->time_given_this_frame = false;
	ai_globals->selected_firing_position_this_tick = false;
	ai_globals->built_path_this_tick = false;
#ifdef _XBOX
	{
		c_data_iterator<actor_datum> iterator;
		iterator.begin(actor_data);
		while (iterator.next())
		{
			actor_datum *actor = iterator.get_datum();
			long list_actor_index;
			actor_verify_activation(iterator.get_index());
			if (actor->meta.squad_index == NONE)
			{
				match_assert(THIS_FILE, 2425, actor->meta.squadless);
				list_actor_index = ai_globals->first_squadless_actor_index;
			}
			else
			{
				squad_datum *squad = squad_get(actor->meta.squad_index);
				match_assert(THIS_FILE, 2431, actor->meta.active == squad->active);
				match_assert(THIS_FILE, 2432, !actor->meta.force_active);
				list_actor_index = squad->first_actor_index;
			}
			{
				bool found = false;
				while (list_actor_index != NONE)
				{
					actor_datum *list_actor = actor_get(list_actor_index);
					if (list_actor_index == iterator.get_index())
					{
						found = true;
						break;
					}
					list_actor_index = list_actor->meta.next_actor_index;
				}
				match_assert(THIS_FILE, 2452, found);
			}
		}
	}
#endif
	{
		actor_iterator iterator;
		actor_datum *actor;
		actor_iterator_new(&iterator, true);
		while ((actor = actor_iterator_next(&iterator)) != NULL)
		{
			if (actor->meta.erase_next_tick)
			{
				actor_erase(iterator.index, false);
			}
			else if (actor->state.mode > _actor_mode_braindead)
			{
				actor_preupdate(iterator.index);
			}
		}
		actor_iterator_new(&iterator, true);
		while ((actor = actor_iterator_next(&iterator)) != NULL)
		{
			if (actor->state.mode > _actor_mode_braindead)
			{
				actor_update(iterator.index);
			}
		}
	}
}

void actors_freeze(
	void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	while (actor_iterator_next(&iterator))
	{
		actor_freeze(iterator.index);
	}
}

static void actor_freeze(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_cache_index != NONE)
		{
			swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
			for (short i = 0; i < swarm->unit_count; i++)
			{
				actor_freeze_unit(actor_index, swarm->unit_indices[i]);
			}
		}
	}
	else
	{
		actor_freeze_unit(actor_index, actor->meta.unit_index);
	}
	actor->meta.frozen = true;
}

static void actor_freeze_unit(
	long actor_index,
	long unit_index)
{
	unit_control_data control_data;
	csmemset(&control_data, 0, sizeof(control_data));
	control_data.animation_seat = _string_id_alert;
	control_data.control_flags = 0;
	control_data.throttle = *global_zero_vector3d;
	control_data.aiming_speed = _unit_aiming_speed_casual;
	control_data.weapon_index = NONE;
	control_data.grenade_index = NONE;
	control_data.zoom_level = NONE;
	unit_get_facing_vector(unit_index, &control_data.facing_vector);
	unit_get_aiming_vector(unit_index, &control_data.aiming_vector);
	unit_get_looking_vector(unit_index, &control_data.looking_vector);
	unit_control(unit_index, &control_data);
	unit_set_actively_controlled(unit_index, false);
}

void actors_move_randomly(
	void)
{
	actor_iterator iterator;
	actor_datum *actor;
	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.swarm)
		{
			if (actor->meta.swarm_cache_index != NONE)
			{
				swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
				for (short i = 0; i < swarm->unit_count; i++)
				{
					actor_randomly_control_unit(iterator.index, swarm->unit_indices[i]);
				}
			}
		}
		else
		{
			actor_randomly_control_unit(iterator.index, actor->meta.unit_index);
		}
	}
}

static void actor_randomly_control_unit(
	long actor_index,
	long unit_index)
{
	unit_control_data control_data;
	csmemset(&control_data, 0, sizeof(control_data));
	control_data.animation_seat = _string_id_combat;
	control_data.control_flags = 0;
	control_data.throttle = *global_forward3d;
	control_data.aiming_speed = _unit_aiming_speed_casual;
	control_data.weapon_index = NONE;
	control_data.grenade_index = NONE;
	control_data.zoom_level = NONE;
	unit_get_facing_vector(unit_index, &control_data.facing_vector);
	rotate_vector_about_axis(&control_data.facing_vector, global_up3d, 0.5f, _cosine30);
	control_data.aiming_vector = control_data.facing_vector;
	control_data.looking_vector = control_data.facing_vector;
	if ((game_time_get() + unit_index) % 5 == 0)
	{
		SET_FLAG(control_data.control_flags, _unit_control_weapon_primary_trigger_bit, true);
		control_data.primary_trigger = 1.0f;
	}
	unit_control(unit_index, &control_data);
	unit_set_actively_controlled(unit_index, false);
}

void actor_braindead(
	long actor_index,
	bool braindead)
{
	actor_datum *actor = actor_get(actor_index);
	if (braindead)
	{
		actor->state.mode = _actor_mode_braindead;
		actor_freeze(actor_index);
		actor_set_dormant(actor_index, false);
	}
	else if (actor->state.mode == _actor_mode_braindead)
	{
		actor->state.mode = _actor_mode_alert;
	}
}

void actor_change_squad(
	long actor_index,
	short squad_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor_flush_position_indices(actor_index);
	if (actor->meta.squadless)
	{
		squadless_detach_actor(actor_index);
	}
	else if (actor->meta.squad_index != NONE)
	{
		squad_detach_actor(actor_index, false);
	}
	if (squad_index == NONE)
	{
		squadless_attach_actor(actor_index);
	}
	else
	{
		squad_attach_actor(actor_index, squad_index, true);
	}
}

static void actor_preupdate(
	long actor_index)
{
	global_updating_actor_index = actor_index;
	if (actor_general_update(actor_index))
	{
		actor_input_update(actor_index);
	}
}

void actor_conversation_control(
	long actor_index)
{
}

static void actor_update(
	long actor_index)
{
	static profile_section profile_section_ai_general_actor_update = { "ai_general_actor_update", NONE, true };

	actor_datum *actor;
	profile_enter(profile_section_ai_general_actor_update);
	actor = actor_get(actor_index);
	global_updating_actor_index = actor_index;
	actor_debug_preupdate(actor_index);
	if (actor->meta.general_update)
	{
		mark_executing_behaviors(actor_index);
		actor_get_timeslice(actor_index);
		actor_perception_update(actor_index);
		actor_situation_update(actor_index);
		actor_emotion_update(actor_index);
		actor_clear_orders(actor_index);
		cs_actor_update(actor_index);
		action_selection(actor_index);
		actor_behavior_update(actor_index);
		if (!actor->meta.dormant)
		{
			if (actor->meta.swarm)
			{
			}
			else
			{
				actor_clear_output(actor_index);
				actor_behavior_control(actor_index);
				actor_communication_update(actor_index);
				actor_conversation_control(actor_index);
				cs_apply_persistent_state(actor_index);
				actor_destination_update(actor_index);
				actor_look_affect_movement(actor_index);
				actor_move_update(actor_index);
				actor_look_update(actor_index);
				actor_combat_update(actor_index);
				actor_unit_control(actor_index);
			}
		}
	}
	global_updating_actor_index = NONE;
	profile_exit(profile_section_ai_general_actor_update);
}

static void actor_debug_preupdate(
	long actor_index)
{
	if (ai_debug.enter_debugger && ai_debug.selected_actor_index == actor_index)
	{
		debug_break();
		ai_debug.enter_debugger = false;
	}
}

static bool actor_general_update(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;
	ai_profile.meters[_ai_meter_actor_active].current_count += 1;
	if (!actor->meta.dormant)
	{
		ai_profile.meters[_ai_meter_actor_non_dormant].current_count += 1;
	}
	if (actor->meta.swarm)
	{
		ai_profile.meters[_ai_meter_unit_active].current_count += actor->meta.swarm_unit_count;
		if (!actor->meta.dormant)
		{
			ai_profile.meters[_ai_meter_unit_non_dormant].current_count += actor->meta.swarm_unit_count;
		}
	}
	else
	{
		ai_profile.meters[_ai_meter_unit_active].current_count += 1;
		if (!actor->meta.dormant)
		{
			ai_profile.meters[_ai_meter_unit_non_dormant].current_count += 1;
		}
	}
	if (actor->meta.swarm && actor->meta.swarm_cache_index == NONE)
	{
		match_vwarn(THIS_FILE, 2880, actor->meta.swarm_cache_index != NONE, csprintf(temporary, "tried to update a swarm actor without a swarm cache, erasing %d units", actor->meta.swarm_unit_count));
		actor_erase(actor_index, false);
		success = false;
	}
	else
	{
		squad_datum *squad;
		bool force_active;
		actor->control.path.refreshed_this_tick = false;
		squad = actor->meta.squad_index == NONE ? NULL : squad_get(actor->meta.squad_index);
		force_active = actor->meta.force_active;
		if (squad)
		{
			force_active |= squad->force_active;
		}
		if (actor->meta.dormant_desire && !force_active)
		{
			if (!actor->meta.dormant)
			{
				bool allow_dormant = true;
				if (actor_path_has_path(actor_index))
				{
					switch (actor->control.path.destination_orders.destination_type)
					{
					case _destination_prop:
					{
						prop_ref_datum *pref = prop_ref_get(actor->control.path.destination_orders.prop.prop_index);
						if (prop_get(pref->prop_index)->player)
						{
							allow_dormant = false;
						}
						break;
					}
					}
				}
				if (allow_dormant)
				{
					actor->meta.become_dormant_timer += 1;
					if (actor->meta.become_dormant_timer >= 2 * TICKS_PER_SECOND)
					{
						actor_set_dormant(actor_index, true);
					}
				}
			}
		}
		else
		{
			actor_set_dormant(actor_index, false);
		}
	}
	actor->meta.general_update = success;
	return success;
}

static bool actor_get_timeslice(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool timeslice = false;
	bool high_priority = false;
	actor->meta.service_timer += high_priority ? 3 : 1;
	if (!ai_globals->time_given_this_frame && actor->meta.service_timer > ai_globals->last_highest_service_timer && actor->meta.service_timer > 15)
	{
		actor->meta.service_timer = 0;
		ai_globals->time_given_this_frame = true;
		timeslice = true;
	}
	else if (actor->meta.service_timer > ai_globals->current_highest_service_timer)
	{
		ai_globals->current_highest_service_timer = actor->meta.service_timer;
	}
	actor->meta.timeslice = timeslice;
	return timeslice;
}

void actor_relinquish_timeslice(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->meta.timeslice = false;
}

void actor_coopt_timeslice(
	long actor_index,
	bool give_timeslice)
{
	actor_datum *actor = actor_get(actor_index);
	if (!actor->meta.timeslice)
	{
		ai_globals->time_given_this_frame = true;
		if (give_timeslice)
		{
			actor->meta.timeslice = true;
		}
	}
}

static void actor_clear_output(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->output.facing_vector = actor->input.facing_vector;
	actor->output.aiming_vector = actor->input.aiming_vector;
	actor->output.looking_vector = actor->input.looking_vector;
	actor->output.control_flags = 0;
	actor->output.analog_primary_trigger = 0.0f;
	actor->output.throttle = *global_zero_vector3d;
	actor->output.animation.impulse = NONE;
}

void actor_find_pathfinding_location(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->input.pathfinding_surface_index == NONE)
	{
		actor->input.pathfinding_point = actor->input.position.body_position;
		if (actor->state.flying)
		{
		}
		else if (actor->input.vehicle_index != NONE)
		{
			switch (actor->input.vehicle_driver_type)
			{
			case _actor_vehicle_driver_nondirectional_ground:
			case _actor_vehicle_driver_directional_ground:
				actor->input.pathfinding_surface_index = vehicle_find_pathfinding_surface_index(actor->input.vehicle_index, &actor->input.pathfinding_point);
				actor->input.pathfinding_sector_index = collision_surface_get_sector(actor->input.pathfinding_surface_index, NONE, NONE, &actor->input.pathfinding_point);
				break;
			}
		}
		else
		{
			biped_datum *biped = biped_try_and_get(actor->meta.unit_index);
			if (biped)
			{
				biped_find_pathfinding_location(actor->meta.unit_index, &actor->input.pathfinding_surface_index, &actor->input.pathfinding_sector_index, &actor->input.pathfinding_point);
			}
		}
	}
}

real actor_destination_tolerance(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	real tolerance = actor->orders.move.destination.destination_tolerance;
	if (tolerance == 0.0f)
	{
		tolerance = 0.3f;
		if (actor->input.vehicle_index != NONE)
		{
			vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			tolerance = vehicle_definition->vehicle.ai_destination_radius;
		}
	}
	tolerance = MAX(tolerance, 0.2f);
	return tolerance;
}

void actor_input_sample_position(
	long actor_index,
	long unit_index,
	actor_position_data *position)
{
	unit_datum *unit = unit_get(unit_index);
	object_get_origin(unit_index, &position->body_position);
	position->body_facing = unit->object.forward;
	unit_get_head_position(unit_index, &position->head_position);
	object_get_velocities(unit_index, &position->velocity, NULL);
	{
		long parent_object_index = object_get_ultimate_parent(unit_index);
		object_datum *parent_object = object_get(parent_object_index);
		position->body_location = parent_object->object.location;
	}
}

static void actor_input_update(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm)
	{
		swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		swarm->swarm_center = *global_origin3d;
		for (short i = 0; i < swarm->unit_count; i++)
		{
			swarm_component_datum *swarm_component = swarm_component_get(swarm->component_indices[i]);
			actor_swarm_component_refresh(swarm->unit_indices[i], swarm->component_indices[i]);
			add_vectors3d((real_vector3d *)&swarm_component->position, (real_vector3d *)&swarm->swarm_center, (real_vector3d *)&swarm->swarm_center);
		}
		if (swarm->unit_count > 0)
		{
			scale_vector3d((real_vector3d *)&swarm->swarm_center, 1.0f / swarm->unit_count, (real_vector3d *)&swarm->swarm_center);
		}
		csmemset(&actor->input, 0, sizeof(actor->input));
		actor->input.vehicle_index = NONE;
		actor->input.pathfinding_surface_index = NONE;
		actor->input.pathfinding_sector_index = NONE;
		if (actor->meta.swarm_unit_index != NONE)
		{
			actor_input_sample_position(actor_index, actor->meta.swarm_unit_index, &actor->input.position);
		}
	}
	else
	{
		character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
		unit_datum *actor_unit;
		vehicle_datum *vehicle;
		match_assert(THIS_FILE, 3185, general_properties);
		actor_unit = unit_get(actor->meta.unit_index);
		{
			real_point3d center_of_mass;
			long parent_index = actor_unit->object.parent_object_index;
			object_datum *parent = parent_index == NONE ? NULL : object_get(parent_index);
			actor_input_sample_position(actor_index, actor->meta.unit_index, &actor->input.position);
			unit_get_center_of_mass(actor->meta.unit_index, &center_of_mass);
			actor->input.underwater = scenario_location_underwater(&actor->input.position.body_location, &center_of_mass, NULL);
			actor->state.flying = TEST_FLAG(general_properties->flags, _character_general_flying_bit);
			vehicle = NULL;
			if (parent && parent->object.type == _object_type_vehicle)
			{
				vehicle = (vehicle_datum *)parent;
				actor->input.vehicle_index = parent_index;
			}
			else if (actor_unit->object.type == _object_type_vehicle)
			{
				vehicle = (vehicle_datum *)actor_unit;
				actor->input.vehicle_index = actor->meta.unit_index;
				vehicle->unit.driver_object_index = actor->meta.unit_index;
			}
		}
		if (vehicle)
		{
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			actor->input.vehicle_gunner = false;
			actor->input.vehicle_gunner_bombardment = false;
			actor->input.vehicle_driver_type = _actor_vehicle_driver_none;
			if (vehicle->unit.driver_object_index == actor->meta.unit_index && TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_ai_driver_enable_bit))
			{
				if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_ai_driver_flying_bit))
				{
					if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_ai_driver_can_sidestep_bit))
					{
						actor->input.vehicle_driver_type = _actor_vehicle_driver_nondirectional_flying;
						actor->state.flying = true;
					}
					else
					{
						actor->input.vehicle_driver_type = _actor_vehicle_driver_directional_flying;
						actor->state.flying = true;
					}
				}
				else if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_ai_driver_can_sidestep_bit))
				{
					actor->input.vehicle_driver_type = _actor_vehicle_driver_nondirectional_ground;
				}
				else if (vehicle_definition->vehicle.type == _vehicle_type_human_jeep || vehicle_definition->vehicle.type == _vehicle_type_human_tank || vehicle_definition->vehicle.type == _vehicle_type_human_boat)
				{
					actor->input.vehicle_driver_type = _actor_vehicle_driver_directional_ground;
				}
			}
			if (vehicle->unit.gunner_object_index == actor->meta.unit_index)
			{
				long weapon_index = unit_get_current_weapon(actor->input.vehicle_index);
				if (weapon_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_index);
					character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
					if (weapon_properties)
					{
						actor->input.vehicle_gunner = true;
						actor->input.vehicle_gunner_bombardment = weapon_properties->weapon_bombardment_range > 0.0f ? 1 : 0;
					}
				}
			}
			actor->input.vehicle_passenger = actor->input.vehicle_driver_type <= _actor_vehicle_driver_unknown;
		}
		else
		{
			actor->input.vehicle_index = NONE;
			actor->input.vehicle_driver_type = _actor_vehicle_driver_none;
			actor->input.vehicle_passenger = false;
			actor->input.vehicle_gunner = false;
			if (actor->meta.stored_prevehicle_squad)
			{
				actor_change_squad(actor_index, actor->meta.prevehicle_squad_index);
				actor->meta.stored_prevehicle_squad = false;
			}
		}
		actor->input.burning_to_death = actor_unit->unit.flaming_death_delay > 0;
		actor->input.attached_melee_attackers = false;
		actor->input.attached_projectile_index = NONE;
		{
			long child_index = actor_unit->object.first_child_object_index;
			while (child_index != NONE)
			{
				object_datum *child = object_get(child_index);
				if (child->object.type == _object_type_biped && game_team_is_enemy(actor->meta.team_index, child->object.owner_team_index))
				{
					actor->input.attached_melee_attackers = true;
				}
				else if (child->object.type == _object_type_projectile)
				{
					projectile_datum *projectile = (projectile_datum *)child;
					if (TEST_FLAG(projectile->projectile.flags, _projectile_will_super_explode_bit))
					{
						actor->input.attached_projectile_index = child_index;
					}
					else if (actor->danger_zone.danger_type == _actor_danger_zone_projectile && child_index == actor->danger_zone.object_index)
					{
						actor->input.attached_projectile_index = child_index;
					}
				}
				child_index = child->object.next_object_index;
			}
		}
		actor->input.in_midair = false;
		actor->input.pathfinding_surface_index = NONE;
		if (actor_unit->object.type == _object_type_biped && actor->input.vehicle_index == NONE)
		{
			biped_datum *biped = biped_get(actor->meta.unit_index);
			if (biped->biped.airborne_ticks >= 6)
			{
				actor->input.in_midair = true;
			}
			actor->input.pathfinding_point = biped->biped.pathfinding_point;
			actor->input.pathfinding_surface_index = biped->biped.pathfinding_surface_index;
			if (actor->input.pathfinding_surface_index != NONE)
			{
				actor->input.pathfinding_sector_index = collision_surface_get_sector(actor->input.pathfinding_surface_index, biped->biped.pathfinding_object_index, biped->biped.pathfinding_bsp_reference, &actor->input.pathfinding_point);
			}
			else
			{
				actor->input.pathfinding_sector_index = NONE;
			}
		}
		if (actor->input.vehicle_driver_type > _actor_vehicle_driver_none)
		{
			unit_get_facing_vector(actor->input.vehicle_index, &actor->input.facing_vector);
		}
		else
		{
			unit_get_facing_vector(actor->meta.unit_index, &actor->input.facing_vector);
		}
		if (!actor->state.flying)
		{
			if (normalize2d((real_vector2d *)&actor->input.facing_vector) > 0.0f)
			{
				actor->input.facing_vector.k = 0.0f;
			}
			else
			{
				actor->input.facing_vector = *global_forward3d;
			}
		}
		if (actor->input.vehicle_gunner)
		{
			vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_ai_weapon_cannot_rotate_bit))
			{
				unit_get_facing_vector(actor->meta.unit_index, &actor->input.aiming_vector);
			}
			else
			{
				actor->input.aiming_vector = vehicle->unit.aiming_vector;
			}
		}
		else
		{
			actor->input.aiming_vector = actor_unit->unit.aiming_vector;
		}
		actor->input.looking_vector = actor_unit->unit.looking_vector;
		cross_product3d(global_up3d, &actor->input.looking_vector, &actor->input.looking_left_vector);
		normalize3d(&actor->input.looking_left_vector);
		cross_product3d(&actor->input.looking_vector, &actor->input.looking_left_vector, &actor->input.looking_up_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3421, &actor->input.facing_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3422, &actor->input.aiming_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3423, &actor->input.looking_vector);
		if (!actor->state.flying)
		{
			match_assert_valid_real_normal2d(THIS_FILE, 3426, (real_vector2d *) &actor->input.facing_vector);
			match_assert(THIS_FILE, 3427, realcmp(actor->input.facing_vector.k, 0.0f));
		}
		actor->input.body_vitality = actor_unit->object.body_vitality;
		actor->input.shield_vitality = actor_unit->object.shield_vitality;
		actor->input.recent_body_damage = actor_unit->object.recent_body_damage;
		actor->input.recent_shield_damage = actor_unit->object.recent_shield_damage;
	}
	actor->input.scariness = actor_get_inherent_scariness(actor->meta.unit_index);
}

static void actor_clear_orders(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	csmemset(&actor->orders, 0, sizeof(actor->orders));
	actor->orders.move.animation.impulse = NONE;
	actor->orders.move.override_movement_type = NONE;
	actor->orders.move.override_movement_facing = NONE;
}

void actor_unit_control_crouch(
	long actor_index,
	bool crouch)
{
	actor_datum *actor = actor_get(actor_index);
	SET_FLAG(actor->output.control_flags, _unit_control_crouch_modifier_bit, crouch);
}

void actor_unit_control_jump(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	SET_FLAG(actor->output.control_flags, _unit_control_jump_bit, true);
}

void actor_unit_control_primary_trigger(
	long actor_index,
	bool trigger,
	real analog_value)
{
	actor_datum *actor = actor_get(actor_index);
	SET_FLAG(actor->output.control_flags, _unit_control_weapon_primary_trigger_bit, trigger);
	actor->output.analog_primary_trigger = analog_value;
}

void actor_unit_control_secondary_trigger(
	long actor_index,
	bool trigger)
{
	actor_datum *actor = actor_get(actor_index);
	SET_FLAG(actor->output.control_flags, _unit_control_weapon_secondary_trigger_bit, trigger);
}

void actor_unit_control_throw_grenade(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_action_request request;
	request.type = _unit_action_grenade;
	unit_action_submit(actor->meta.unit_index, request);
}

void actor_unit_control_exact_facing(
	long actor_index,
	bool exact_facing)
{
	actor_datum *actor = actor_get(actor_index);
	SET_FLAG(actor->output.control_flags, _unit_control_exact_facing_bit, exact_facing);
}

void actor_unit_control_stop_animation_impulse(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->output.animation.impulse = NONE;
}

static void actor_unit_control(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	if (unit->unit.player_index != NONE && player_input_enabled())
	{
		return;
	}
	{
		unit_control_data control_data;

		control_data.animation_seat = global_movement_animation_states[actor->output.movement_type];
		control_data.control_flags = actor->output.control_flags;
		control_data.primary_trigger = actor->output.analog_primary_trigger;
		control_data.throttle = actor->output.throttle;
		control_data.aiming_speed = actor->output.aiming_speed;
		control_data.facing_vector = actor->output.facing_vector;
		control_data.aiming_vector = actor->output.aiming_vector;
		control_data.looking_vector = actor->output.looking_vector;
		control_data.weapon_index = NONE;
		control_data.grenade_index = NONE;
		control_data.zoom_level = NONE;
		if (!actor->state.flying)
		{
			match_assert_valid_real_normal2d(THIS_FILE, 3574, (real_vector2d *) &control_data.facing_vector);
		}
		match_assert_valid_real_normal3d(THIS_FILE, 3576, &control_data.facing_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3577, &control_data.aiming_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3578, &control_data.looking_vector);
		match_assert(THIS_FILE, 3579, (fabs(control_data.throttle.i) <= 1.0f) && (fabs(control_data.throttle.j) <= 1.0f) && (fabs(control_data.throttle.k) <= 1.0f));
		if (actor->meta.frozen)
		{
			unit_set_actively_controlled(actor->meta.unit_index, true);
			actor->meta.frozen = false;
		}
		unit_control(actor->meta.unit_index, &control_data);
		if (actor->output.persistent_control_ticks > 0)
		{
			unit_persistent_control(actor->meta.unit_index, actor->output.persistent_control_ticks, actor->output.persistent_control_flags);
		}
	}
}

bool actor_is_active(
	actor_datum *actor)
{
	return actor->meta.active;
}

bool actor_firing_points_available(
	actor_datum *actor)
{
	return actor->meta.squad_index != NONE;
}

bool actor_mark_examined_pursuit_position(
	long actor_index,
	firing_position_ref position_index,
	long last_perceived_time)
{
	return false;
}

bool actor_pursuit_position_already_examined(
	long actor_index,
	firing_position_ref firing_position_index,
	long last_perceived_time,
	short *actor_count,
	long *position_last_examined_time)
{
	return false;
}

void actor_force_combat_status(
	long actor_index,
	short status)
{
	if (status <= _actor_combat_status_active)
	{
		actor_datum *actor = actor_get(actor_index);
		switch (status)
		{
		case _actor_combat_status_asleep:
		case _actor_combat_status_idle:
			actor_unacknowledge_orphans(actor_index);
			break;
		case _actor_combat_status_alert:
			actor_disregard_orphans(actor_index);
			break;
		}
		actor->state.combat_status = status;
		actor->state.combat_status_timer = 0;
	}
}

unsigned long *actor_calculate_pvs(
	actor_datum *actor,
	unsigned long *swarm_pvs)
{
	unsigned long *result = NULL;
	structure_bsp *structure_bsp = global_structure_bsp_get();
	if (actor->meta.swarm)
	{
		swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		bool valid = false;
		short swarm_unit_index;
		csmemset(swarm_pvs, 0, BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE) * sizeof(unsigned long));
		for (swarm_unit_index = 0; swarm_unit_index < swarm->unit_count; swarm_unit_index++)
		{
			unit_datum *swarm_unit = unit_get(swarm->unit_indices[swarm_unit_index]);
			short cluster_index = swarm_unit->object.location.cluster_index;
			if (cluster_index != NONE)
			{
				unsigned long *cluster_pvs = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index);
				bit_vector_or(structure_bsp->clusters.count, cluster_pvs, swarm_pvs, swarm_pvs);
				valid = true;
			}
		}
		if (valid)
		{
			result = swarm_pvs;
		}
	}
	else if (actor->input.position.body_location.cluster_index != NONE)
	{
		result = structure_bsp_get_cluster_pvs(structure_bsp, actor->input.position.body_location.cluster_index);
	}
	return result;
}

void actor_iterator_new(
	actor_iterator *iterator,
	bool active_only)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(actor_data);
		iterator->active_only = active_only;
	}
}

actor_datum *actor_iterator_next(
	actor_iterator *iterator)
{
	actor_datum *actor = NULL;
	if (ai_globals->ai_initialized_for_map)
	{
		while (iterator->iterator.next())
		{
			if (!iterator->active_only || actor_is_active(iterator->iterator.m_datum))
			{
				actor = iterator->iterator.m_datum;
				break;
			}
		}
		iterator->index = iterator->iterator.get_index();
	}
	match_assert(THIS_FILE, 3763, ((iterator->index == NONE) && (actor == NULL)) || ((iterator->index != NONE) && (actor != NULL)));
	return actor;
}

void actor_nearby_actors_iterator_new(
	long actor_index,
	actor_nearby_actors_iterator *iterator,
	short type)
{
}

actor_datum *actor_nearby_actors_iterator_next(
	actor_nearby_actors_iterator *iterator)
{
	return NULL;
}
