/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_structures.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_orders.h"
#include "ai/ai_profile.h"
#include "ai/ai_reference_frame.h"
#ifdef TAG_BUILD
#include "ai/ai_scenario_definitions.h"
#endif
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/gravemind.h"
#include "ai/joint_behavior.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/static_arrays.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_owner.h"
#include "objects/object_early_movers.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/simulation.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\actors.cpp"

enum
{
	k_actor_firing_position_hash_buckets = 1024,
	k_actor_firing_position_hash_maximum_elements = 256,
	k_maximum_character_variants = 64
};

/* ---------- prototypes */

long actor_new(long character_definition_index);
long swarm_actor_create(long swarm_index, long character_definition_index, long squad_index, bool initially_braindead);
long actor_create_internal(long unit_index, long swarm_index, long character_definition_index, long squad_index, bool initially_braindead);
static void actor_customize_unit(long character_definition_index, long unit_index, long primary_weapon_index, long secondary_weapon_index, short grenade_type);
static void actor_attach_unit(long actor_index, long unit_index);
static void actor_detach_from_unit(long actor_index);
static void actor_handle_deleted_actor(long actor_index, long deleted_actor_index);
bool actor_is_leaping(long actor_index);
long actor_target_unit_index(long actor_index);
void actor_flush_structure_indices(long actor_index);
static void actor_freeze(long actor_index);
static void actor_freeze_unit(long actor_index, long unit_index);
static void actor_randomly_control_unit(long actor_index, long unit_index);
static void actor_preupdate(long actor_index);
static void actor_update(long actor_index);
#ifdef DEBUG
static void actor_debug_preupdate(long actor_index);
#endif
static bool actor_general_update(long actor_index);
static void actor_memory_update(long actor_index);
static void actor_get_timeslices(long actor_index);
static void actor_clear_output(long actor_index);
static void actor_input_update(long actor_index);
static void actor_clear_orders(long actor_index);
static void actor_unit_control(long actor_index);
bool actor_is_active(actor_datum *actor);

/* ---------- globals */

long global_updating_actor_index = NONE;
short g_combat_status_values[NUMBER_OF_ACTOR_COMBAT_STATUS_LEVELS] =
{
	_actor_combat_status_asleep,
	_actor_combat_status_idle,
	_actor_combat_status_alert,
	_actor_combat_status_active,
	_actor_combat_status_uninspected,
	_actor_combat_status_definite,
	_actor_combat_status_certain,
	_actor_combat_status_visible,
	_actor_combat_status_clear_los,
	_actor_combat_status_dangerous
};
short g_movement_mode_numbers[k_actor_movement_mode_count] =
{
	_actor_movement_mode_patrol,
	_actor_movement_mode_asleep,
	_actor_movement_mode_combat,
	_actor_movement_mode_flee,
	_actor_movement_mode_flaming,
	_actor_movement_mode_stunned,
	_actor_movement_mode_berserk
};
long g_movement_mode_names[k_actor_movement_mode_count] =
{
	_string_id_patrol,
	_string_id_asleep,
	_string_id_combat,
	_string_id_flee,
	_string_id_flaming,
	_string_id_stunned,
	_string_id_berserk
};

static profile_section g_profile_actor_delete = { "actor_delete", NONE, true };
static profile_section g_profile_actor_died = { "actor_died", NONE, true };
static profile_section g_profile_ai_general_output = { "ai_general_output", NONE, true };
static profile_section g_profile_ai_general_behavior = { "ai_general_behavior", NONE, true };
static profile_section g_profile_ai_general_processing = { "ai_general_processing", NONE, true };
static profile_section g_profile_ai_general_input = { "ai_general_input", NONE, true };
static profile_section g_profile_ai_general_actor_update = { "ai_general_actor_update", NONE, true };

s_data_array *actor_data;
c_hash_table<long, long> g_actor_firing_position_hash;

/* ---------- code */

void actors_initialize(
	void)
{
	actor_data = data_new("actor", MAXIMUM_ACTORS_PER_MAP, sizeof(actor_datum), 0, THIS_FILE, 181, g_gamestate_allocation);
	match_assert(THIS_FILE, 182, actor_data);
	g_ai_reference_frame_data = (ai_reference_frame *)game_state_malloc("ai_reference_frame", NULL, k_maximum_reference_frames_per_map * sizeof(ai_reference_frame));
	match_assert(THIS_FILE, 185, g_ai_reference_frame_data);
	g_actor_firing_position_hash.create(
		"actor firing-position owners",
		k_actor_firing_position_hash_buckets,
		k_actor_firing_position_hash_maximum_elements,
		firing_position_ref_hash_function,
		firing_position_ref_hash_compare,
		THIS_FILE,
		195,
		g_gamestate_allocation);
}

void actors_dispose(
	void)
{
	g_actor_firing_position_hash.dispose(THIS_FILE, 204);
}

void actors_initialize_for_new_map(
	void)
{
	data_make_valid(actor_data);
	g_actor_firing_position_hash.reset();
}

void actors_dispose_from_old_map(
	void)
{
	data_make_invalid(actor_data);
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
			actor->meta.swarm = TEST_BIT(general_properties->flags, _character_general_swarm_bit);
			actor->meta.type = general_properties->type;
			actor->meta.unit_index = NONE;
			actor->meta.swarm_index = NONE;
			actor->meta.squadless = false;
			actor->meta.squad_index = NONE;
			actor->meta.prevehicle_squad_index = NONE;
			actor->meta.target_squad_index = NONE;
			actor->meta.squad_adoption_timeout = NONE;
			actor->meta.squad_limbo = false;
			actor->meta.frozen = true;
			actor->meta.active = false;
			actor->meta.disposable = false;
			actor->meta.last_active_time = NONE;
			actor->meta.last_in_pvs_time = NONE;
			actor->meta.spawn_time = game_time_get();
			actor->meta.pathfinding_service_timer = 0;
			actor->meta.perception_service_timer = 0;
			actor->meta.first_prop_ref_index = NONE;
			for (short c = 0; c < MAXIMUM_TRACKED_PROPS_PER_ACTOR; c++)
			{
				actor->meta.tracks[c] = NONE;
			}
			actor->meta.clump_index = NONE;
			actor->meta.structure_bsp_index = global_structure_bsp_index_get();
			actor->situation.highest_prop_class_prop_index = NONE;
			actor->firing_positions.current_position_index = FP_REF_NONE;
			actor->firing_positions.search_areas_available = false;
			actor->firing_positions.dynamic_firing_set_index = NONE;
			actor->firing_positions.dynamic_firing_set_support_object_index = NONE;
			actor->firing_positions.dynamic_firing_set_support_object_inaccessible_ticks = NONE;
			actor_clear_discarded_firing_positions(actor_index, false);
			actor->state.mode = _actor_mode_alert;
			actor->state.combat_status = _actor_combat_status_idle;
			actor->state.combat_status_timer = 0;
			actor->state.searching = false;
			actor->state.group_searching = false;
			actor->state.flying = TEST_BIT(general_properties->flags, _character_general_flying_bit);
			actor->state.arrived = false;
			actor->state.blind = false;
			actor->state.disallow_retreating = false;
			actor->state.carrying_turret = false;
			actor->state.suppress_combat = false;
			actor->state.berserk = false;
			actor->state.played_berserk_animation = false;
			actor->state.disallow_vehicle_use = false;
			csmemset(actor->state.behavior_states, 0, sizeof(actor->state.behavior_states));
			for (short c = 0; c < MAX_BEHAVIOR_LAYERS; c++)
			{
				actor->state.behavior_states[c].behavior_index = NONE;
				actor->state.behavior_states[c].activation_time = NONE;
			}
			actor->state.leaf_layer = NONE;
			if (!actor->meta.swarm)
			{
				behavior_change(actor_index, 0, _root_behavior, NULL);
			}
			else
			{
				behavior_change(actor_index, 0, _swarm_root_behavior, NULL);
			}
			for (short c = 0; c < NUMBER_OF_BEHAVIOR_CHECK_TIMERS; c++)
			{
				actor->state.behavior_check_timer[c] = NONE;
			}
			for (short c = 0; c < MAXIMUM_BEHAVIOR_STIMULI; c++)
			{
				behavior_stimulus *stimulus = &actor->state.stimuli[c];
				stimulus->behavior_index = NONE;
			}
			for (short invitation_index = 0; invitation_index < MAXIMUM_ACTOR_INVITATIONS; invitation_index++)
			{
				actor->state.invitation[invitation_index].invited_to_join = NONE;
			}
			actor->commands.first_command_script_index = NONE;
			actor->commands.active_list = NONE;
			actor->input.pathfinding_sector_index = NONE;
			actor->input.root_vehicle_index = NONE;
			actor->input.gunning_unit_index = NONE;
			actor->input.player_weighting_valid = false;
			actor->input.driver = false;
			actor->input.gunner = false;
			actor->input.passenger = false;
			actor->input.vehicle_driver_type = 0;
			csmemset(&actor->emotions, 0, sizeof(actor->emotions));
			actor->emotions.last_vehicle_charge_time = NONE;
			actor->emotions.ignorant_of_broken_surfaces = false;
			actor_path_clear(actor_index);
			actor->control.moving = false;
			actor->control.moving_forced_by_aiming = false;
			actor->control.perch_attach_time = NONE;
			actor->control.weapon_flags = 0;
			actor->control.fire_state = _actor_fire_state_holding;
			actor->control.fire_state_timer = 0;
			actor->control.moved_since_last_burst = true;
			actor->control.last_burst_start_time = NONE;
			actor->control.burst_distance = 0.0f;
			actor->control.blocked_projectiles_count = 0;
			actor->control.burst_disable_timer = 0;
			actor->control.trigger_delay_timer = 0;
			actor->control.blocked_timer = 0;
			actor->control.current_fire_target_timer = 0;
			actor->control.current_fire_target_prop_index = NONE;
			actor->control.grenade_request_ticks = 0;
			actor->control.grenade_last_throw_time = NONE;
			actor->control.grenade_current_prop_index = NONE;
			actor->control.grenade_aim_at_prop = false;
			actor->control.burst_aim_by_vector_velocity = 0.0f;
			actor->control.accuracy = 1.0f;
			actor->control.weapon_lowered = false;
			actor->control.glance_timer = 0;
			actor->control.posing = false;
			actor->control.pose_timer = NONE;
			actor->control.desired_aiming_vector = *global_forward3d;
			actor->control.desired_facing_vector = *global_forward3d;
			actor->control.desired_looking_vector = *global_forward3d;
			actor->control.aiming_succeeded = true;
			actor->control.zig_zag_ticks = 0;
			actor->control.persistent_movement_override_valid = false;
			actor->control.freeze_ticks = 0;
			actor->control.pending_impulse = 0;
			actor->control.pending_impulse_turn = false;
			csmemset(&actor->control.turn, 0, sizeof(actor->control.turn));
			actor->control.stuck = false;
			actor->control.stuck_ticks = 0;
			actor->control.stuck_point = *global_origin3d;
			actor->control.last_hop_time = NONE;
			actor->control.isolation_count = 0;
			actor->control.exact_movement = false;
			actor->control.overcomes_oversteer = false;
			actor->target.target_prop_index = NONE;
			actor->target.target_marker = _string_id_empty_string;
			actor->target.target_region_chosen_this_tick = false;
			actor->target.since_any_target_visible_timer = NONE;
			actor->target.retreat_target_prop_index = NONE;
			actor->target.target_occluding_object_index = NONE;
			actor->target.loose_target_selection = false;
			actor->memory.recent_vehicle_index = NONE;
			actor->memory.recent_seat_index = NONE;
			actor->memory.recent_vehicle_exit_ticks = NONE;
			actor->memory.recent_vehicle_flipped = false;
			actor->memory.disallow_vehicle_exit_ticks = (short)game_seconds_integer_to_ticks(10);
			actor->memory.recent_vehicle_disallow_ticks = NONE;
			actor->memory.vehicle_turtling_time = 0;
			actor->memory.recent_dead_peer_time = NONE;
			actor->memory.ignored_obstacle_object_index = NONE;
			actor->memory.ignored_obstacle_ticks = 0;
			actor->memory.ticks_since_enemy_engaged = 0;
			actor->memory.last_damage_vocalization_time = NONE;
			actor->memory.player_looking_at_me = false;
			actor->memory.player_looking_ticks = 0;
			actor->memory.player_looking_index = NONE;
			actor->memory.flurry_damage = 0.0f;
			actor->memory.player_index_interested = NONE;
			actor->memory.player_interested_ticks = 0;
			actor->memory.player_uninterested_ticks = 0;
#ifdef DEBUG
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
#endif
			if (actor_uses_gravemind(actor_index))
			{
				gravemind_register_actor(actor_index);
			}
		}
	}
	return actor_index;
}

long actor_create(
	long unit_index,
	long character_definition_index,
	long squad_index,
	bool initially_braindead)
{
	return actor_create_internal(unit_index, NONE, character_definition_index, squad_index, initially_braindead);
}

long swarm_actor_create(
	long swarm_index,
	long character_definition_index,
	long squad_index,
	bool initially_braindead)
{
	return actor_create_internal(NONE, swarm_index, character_definition_index, squad_index, initially_braindead);
}

long actor_create_internal(
	long unit_index,
	long swarm_index,
	long character_definition_index,
	long squad_index,
	bool initially_braindead)
{
	long actor_index = NONE;
	squad_datum *squad = NULL;
	if (squad_index != NONE)
	{
		squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_datum);
	}
	if ((unit_index != NONE || swarm_index != NONE) && character_definition_index != NONE)
	{
		actor_index = actor_new(character_definition_index);
		if (actor_index != NONE)
		{
			actor_datum *actor = actor_get(actor_index);
			unit_datum *unit = NULL;
			squad_definition *sdef = NULL;
			if (unit_index != NONE)
			{
				actor_attach_unit(actor_index, unit_index);
			}
			else if (swarm_index != NONE)
			{
				actor_attach_swarm(actor_index, swarm_index);
			}
			if (squad_index == NONE)
			{
				squadless_attach_actor(actor_index);
			}
			else
			{
				if (DATUM_INDEX_TO_IDENTIFIER(squad_index) == 0)
				{
					squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index) | (squad->identifier << 16);
				}
				squad_attach_actor(actor_index, (short)squad_index, false);
			}
			unit = unit_index != NONE ? unit_get(unit_index) : NULL;
			if (squad_index != NONE)
			{
				sdef = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			}
			if (sdef && sdef->team_index != _campaign_team_default)
			{
				actor_set_team(actor_index, sdef->team_index);
			}
			else if (unit && unit->unit.team_index != _game_team_none && unit->unit.team_index != _campaign_team_default)
			{
				actor_set_team(actor_index, unit->unit.team_index);
			}
			else
			{
				actor_set_team(actor_index, g_actor_type_default_team[actor->meta.type]);
			}
			if (squad && squad->team_index == _campaign_team_default && actor->meta.team_index != _campaign_team_default)
			{
				squad->team_index = (char)actor->meta.team_index;
			}
			if (initially_braindead)
			{
				actor->state.mode = _actor_mode_braindead;
			}
			else
			{
				actor->state.mode = _actor_mode_alert;
			}
			actor_input_update(actor_index);
			if (actor->input.position.body_location.cluster_index == NONE)
			{
				if (actor->meta.squad_index != NONE)
				{
					struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), struct squad_definition);
					error(_error_silent, "AI WARNING: Actor spawned outside the BSP in squad %s!", squad_definition->name);
				}
				else
				{
					error(_error_silent, "AI WARNING: Squadless actor spawned outside the BSP!");
				}
				if (actor->meta.swarm_index != NONE)
				{
					actor_detach_swarm(actor_index);
				}
				actor_delete(actor_index, false);
				actor_index = NONE;
			}
		}
	}
	return actor_index;
}

string_id actor_select_character_variant(
	long character_definition_index)
{
	struct character_definition *character = character_definition_get(character_definition_index);
	match_assert(THIS_FILE, 740, character);
	string_id result = _string_id_empty_string;
	if (character->variants.count == 1)
	{
		character_variant *variant = TAG_BLOCK_GET_ELEMENT(&character->variants, 0, character_variant);
		result = variant->variant_name;
	}
	else if (character->variants.count > 1)
	{
		char variant_count[k_maximum_character_variants];
		actor_iterator iterator;
		actor_datum const *actor;

		csmemset(variant_count, 0, sizeof(variant_count));
		actor_iterator_new(&iterator, false);
		while ((actor = actor_iterator_next(&iterator)) != NULL)
		{
			if (actor->meta.character_definition_index == character_definition_index && actor->meta.unit_index != NONE)
			{
				unit_datum const *unit = unit_get(actor->meta.unit_index);
				if (unit->object.model_variant_index >= 0 && unit->object.model_variant_index < k_maximum_character_variants)
				{
					variant_count[unit->object.model_variant_index] += 1;
				}
			}
		}

		{
			short num_possibilities = 0;
			short min_placed = SHORT_MAX;
			char possibilities[k_maximum_character_variants];
			for (short variant_index = 0; variant_index < character->variants.count; variant_index++)
			{
				character_variant *variant = TAG_BLOCK_GET_ELEMENT(&character->variants, variant_index, character_variant);
				if (variant->variant_name != _string_id_empty_string && variant->variant_index >= 0 && variant->variant_index < k_maximum_character_variants)
				{
					short count = variant_count[variant->variant_index];
					if (count < min_placed)
					{
						possibilities[0] = (char)variant_index;
						num_possibilities = 1;
						min_placed = count;
					}
					else if (count == min_placed)
					{
						possibilities[num_possibilities++] = (char)variant_index;
					}
				}
			}
			if (num_possibilities > 0)
			{
				short picked = _random_range(get_random_seed_address(), "selecting-model-variant-actor-placement", THIS_FILE, 804, 0, num_possibilities);
				match_assert(THIS_FILE, 807, (picked >= 0) && (picked < character->variants.count));
				character_variant *variant = TAG_BLOCK_GET_ELEMENT(&character->variants, possibilities[picked], character_variant);
				result = variant->variant_name;
			}
		}
	}
	return result;
}

long actor_place(
	long character_definition_index,
	long squad_index,
	actor_starting_location_definition *starting_location,
	bool allow_major_upgrade)
{
	long actor_index = NONE;
	long unit_index = NONE;
	long swarm_index = NONE;
	struct character_definition *character_definition = character_definition_get(character_definition_index);
	character_general_properties *general_properties = character_definition_general_properties_get(character_definition_index);
	struct squad_definition *squad_definition = squad_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
	if (allow_major_upgrade && squad_definition && squad_index != NONE)
	{
		bool upgrade = true;
		while (upgrade && character_definition->major_character_reference.index != NONE)
		{
			bool random_major = false;
			real random_upgrade_chance = 0.0f;
			upgrade = false;
			major_upgrade_chance(character_definition_index, squad_definition->major_upgrade, &upgrade, &random_major, &random_upgrade_chance);
			if (random_major)
			{
				upgrade = squad_consider_major_upgrade((short)squad_index, random_upgrade_chance);
			}
			if (upgrade)
			{
				character_definition_index = character_definition->major_character_reference.index;
				character_definition = character_definition_get(character_definition_index);
				general_properties = character_definition_general_properties_get(character_definition_index);
			}
		}
	}
	if (general_properties)
	{
		bool initially_braindead = false;
		match_assert(THIS_FILE, 866, starting_location);
		if (squad_definition)
		{
			initially_braindead = TEST_BIT(squad_definition->flags, _squad_braindead_bit);
		}
		if (TEST_BIT(general_properties->flags, _character_general_swarm_bit))
		{
			swarm_index = swarm_place(character_definition_index, starting_location);
		}
		else
		{
			object_placement_data placement_data;
			object_placement_data_new(&placement_data, character_definition->unit_reference.index, NONE, NULL);
			ai_point_get_position(&starting_location->position, &placement_data.position);
			if (starting_location->variant_name == _string_id_empty_string)
			{
				placement_data.variant_name = actor_select_character_variant(character_definition_index);
			}
			else
			{
				placement_data.variant_name = starting_location->variant_name;
			}
			vectors3d_from_euler_angles2d(&placement_data.forward, &placement_data.up, &starting_location->facing_angles);
			unit_index = object_new(&placement_data);
			if (unit_index != NONE)
			{
				scenario *scenario = global_scenario_get();
				long weapon_palette_index = NONE;
				long weapon_index = NONE;
				long secondary_weapon_palette_index = NONE;
				long secondary_weapon_index = NONE;
				short grenade_type = NONE;
				if (starting_location->weapon_palette_index != NONE)
				{
					weapon_palette_index = starting_location->weapon_palette_index;
				}
				else if (squad_definition && squad_definition->weapon_palette_index != NONE)
				{
					weapon_palette_index = squad_definition->weapon_palette_index;
				}
				if (weapon_palette_index >= 0 && weapon_palette_index < scenario->weapon_palette.count)
				{
					scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->weapon_palette, weapon_palette_index, scenario_object_palette_entry);
					weapon_index = palette_entry->reference.index;
				}
				if (starting_location->secondary_weapon_palette_index != NONE)
				{
					secondary_weapon_palette_index = starting_location->secondary_weapon_palette_index;
				}
				else if (squad_definition && squad_definition->secondary_weapon_palette_index != NONE)
				{
					secondary_weapon_palette_index = squad_definition->secondary_weapon_palette_index;
				}
				if (secondary_weapon_palette_index >= 0 && secondary_weapon_palette_index < scenario->weapon_palette.count)
				{
					scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->weapon_palette, secondary_weapon_palette_index, scenario_object_palette_entry);
					secondary_weapon_index = palette_entry->reference.index;
				}
				if (starting_location->grenade_type - 1 != NONE)
				{
					grenade_type = starting_location->grenade_type - 1;
				}
				else if (squad_definition && squad_definition->grenade_type - 1 != NONE)
				{
					grenade_type = squad_definition->grenade_type - 1;
				}
				actor_customize_unit(character_definition_index, unit_index, weapon_index, secondary_weapon_index, grenade_type);
			}
			else if (squad_definition)
			{
				error(_error_silent, "AI WARNING: cannot create unit for actor %s %s", tag_name_strip_path(tag_get_name(character_definition_index)), squad_definition->name);
			}
			else
			{
				error(_error_silent, "AI WARNING: cannot create unit for actor %s", tag_name_strip_path(tag_get_name(character_definition_index)));
			}
		}
		if (unit_index != NONE)
		{
			actor_index = actor_create(unit_index, character_definition_index, squad_index, initially_braindead);
		}
		else if (swarm_index != NONE)
		{
			actor_index = swarm_actor_create(swarm_index, character_definition_index, squad_index, initially_braindead);
		}
		if (actor_index != NONE)
		{
			actor_datum *actor = actor_get(actor_index);
			if (TEST_BIT(starting_location->flags, _actor_starting_location_initially_asleep_bit))
			{
				actor->state.combat_status = _actor_combat_status_asleep;
			}
			if (starting_location->initial_movement_distance > 0.0f)
			{
				real_point3d position;
				real_vector3d direction;
				ai_point_get_position(&starting_location->position, &position);
				vector3d_from_euler_angles2d(&direction, &starting_location->facing_angles);
				actor_set_persistent_movement_override(actor_index, &position, &direction, starting_location->initial_movement_distance, NONE);
			}
			if (actor->meta.unit_index != NONE)
			{
				switch (starting_location->initial_movement_mode)
				{
				case _actor_starting_movement_climb:
					{
						real_vector3d forward;
						object_get_orientation(actor->meta.unit_index, &forward, NULL);
						forward.k = 0.0f;
						if (normalize3d(&forward) > 0.0f)
						{
							unit_action_request request;
							request.type = _unit_action_climb_attach;
							object_get_origin(actor->meta.unit_index, &request.climb_attach.position);
							scale_vector2d((real_vector2d const *)&forward, -1.0f, &request.climb_attach.alignment);
							request.climb_attach.immediate = true;
							unit_action_submit(actor->meta.unit_index, &request);
						}
					}
					break;
				case _actor_starting_movement_flying:
					{
						character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
						if (movement_properties && TEST_BIT(movement_properties->flags, _character_movement_has_flying_mode_bit))
						{
							unit_action_request request;
							request.type = _unit_action_takeoff;
							request.takeoff.immediate = true;
							unit_action_submit(actor->meta.unit_index, &request);
						}
					}
					break;
				}
			}
			if (actor->meta.unit_index != NONE)
			{
				long weapon_index = unit_get_current_primary_weapon(actor->meta.unit_index);
				if (weapon_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_index);
					struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
					if (weapon_definition->weapon.deployed_vehicle.index != NONE)
					{
						actor->state.carrying_turret = true;
					}
				}
			}
			if (actor->meta.unit_index != NONE && TEST_BIT(starting_location->flags, _actor_starting_location_initially_hidden_bit))
			{
				object_set_hidden(actor->meta.unit_index, true);
			}
			simulation_action_actor_create(unit_index);
		}
		else
		{
			if (squad_definition)
			{
				error(_error_silent, "AI WARNING: cannot create actor %s %s", tag_name_strip_path(tag_get_name(character_definition_index)), squad_definition->name);
			}
			else
			{
				error(_error_silent, "AI WARNING: cannot create actor %s", tag_name_strip_path(tag_get_name(character_definition_index)));
			}
		}
		if (actor_index == NONE)
		{
			if (unit_index != NONE)
			{
				object_delete(unit_index);
				unit_index = NONE;
			}
			else if (swarm_index != NONE)
			{
				swarm_delete(swarm_index);
			}
		}
	}
	else
	{
		error(_error_category_ai, _error_silent, "AI WARNING: character %s has no general properties (in .character tag)", tag_get_name(character_definition_index));
	}
	return actor_index;
}

static void actor_customize_unit(
	long character_definition_index,
	long unit_index,
	long primary_weapon_index,
	long secondary_weapon_index,
	short grenade_type)
{
	character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(character_definition_index);
	if (vitality_properties)
	{
		real body_vitality = 0.0f;
		real shield_vitality = 0.0f;
		short difficulty = game_difficulty_level_get();
		switch (difficulty)
		{
		case _campaign_difficulty_level_impossible:
			body_vitality = vitality_properties->body_vitality_legendary;
			shield_vitality = vitality_properties->shield_vitality_legendary;
			if (body_vitality <= 0.0f && shield_vitality <= 0.0f)
			{
				body_vitality = vitality_properties->body_vitality;
				shield_vitality = vitality_properties->shield_vitality;
			}
			break;
		case _campaign_difficulty_level_hard:
			if (vitality_properties->body_vitality_legendary <= 0.0f && vitality_properties->shield_vitality_legendary <= 0.0f)
			{
				body_vitality = vitality_properties->body_vitality;
				shield_vitality = vitality_properties->shield_vitality;
			}
			else
			{
				body_vitality = (vitality_properties->body_vitality + vitality_properties->body_vitality_legendary) * 0.5f;
				shield_vitality = (vitality_properties->shield_vitality + vitality_properties->shield_vitality_legendary) * 0.5f;
			}
			break;
		default:
			body_vitality = vitality_properties->body_vitality;
			shield_vitality = vitality_properties->shield_vitality;
			break;
		}
		if (ice_cream_flavor_available(_ice_cream_flavor_mythic))
		{
			body_vitality *= 2.0f;
			shield_vitality *= 2.0f;
		}
		if (body_vitality > 0.0f || shield_vitality > 0.0f)
		{
			object_initialize_vitality(unit_index, &body_vitality, &shield_vitality);
		}
	}
	if (primary_weapon_index != NONE)
	{
		object_placement_data placement_data;
		unit_delete_all_weapons(unit_index);
		object_placement_data_new(&placement_data, primary_weapon_index, unit_index, NULL);
		long weapon_index = object_new(&placement_data);
		if (weapon_index != NONE && !unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_silently))
		{
			object_delete(weapon_index);
			error(_error_silent, "AI WARNING: Unable to add weapon to inventory of spawned actor");
		}
	}
	if (secondary_weapon_index != NONE)
	{
		object_placement_data placement_data;
		object_placement_data_new(&placement_data, secondary_weapon_index, unit_index, NULL);
		long weapon_index = object_new(&placement_data);
		if (weapon_index != NONE)
		{
			character_general_properties *general_properties = character_definition_general_properties_get(character_definition_index);
			if (!(TEST_BIT(general_properties->flags, _character_general_dual_wields_bit) && unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_as_secondary_weapon)) &&
				!unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_silently))
			{
				object_delete(weapon_index);
				error(_error_silent, "AI WARNING: Unable to add secondary weapon to inventory of spawned actor");
			}
		}
	}
	if (grenade_type != NONE)
	{
		character_grenade_properties *grenade_properties = character_grenade_properties_get(character_definition_index, grenade_type);
		if (grenade_properties)
		{
			short grenade_count = _random_range(get_random_seed_address(), "ai-grenade-count", THIS_FILE, 728, grenade_properties->grenades_lower_bound, grenade_properties->grenades_upper_bound + 1);
			unit_add_grenade_type_to_inventory(unit_index, grenade_type, grenade_count);
		}
	}
}

static void actor_attach_unit(
	long actor_index,
	long unit_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 1121, !actor->meta.swarm);
	if (unit->unit.actor_index == actor_index)
	{
		return;
	}
	if (unit->unit.actor_index != NONE)
	{
		actor_delete(unit->unit.actor_index, false);
	}
	if (actor->meta.unit_index != NONE)
	{
		actor_detach_from_unit(actor_index);
	}
	match_assert(THIS_FILE, 1140, actor->meta.unit_index == NONE);
	match_assert(THIS_FILE, 1141, unit->unit.actor_index == NONE);
	actor->meta.unit_index = unit_index;
	unit->unit.actor_index = actor_index;
	unit_set_actively_controlled(unit_index, true);
}

long actor_resurrect(
	long biped_index,
	short team_index,
	short resurrection_type,
	short squad_index)
{
	long actor_index = NONE;
	biped_datum *biped = biped_get(biped_index);
	unit_resurrect(biped_index);
	actor_customize_unit(biped->biped.character_definition_index, biped_index, NONE, NONE, NONE);
	long character_definition_index;
	if (biped->biped.character_definition_index != NONE && (biped->unit.team_index == team_index || game_team_is_ally(biped->unit.team_index, team_index)))
	{
		character_definition_index = biped->biped.character_definition_index;
	}
	else
	{
		struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
		match_assert(THIS_FILE, 1177, biped_definition);
		character_definition_index = biped_definition->biped.reanimation_character.index;
	}
	if (character_definition_index != NONE)
	{
		actor_index = actor_create(biped_index, character_definition_index, squad_index, false);
		if (actor_index != NONE)
		{
			if (squad_index == NONE)
			{
				actor_set_active(actor_index, true);
			}
			unit_action_request request;
			request.type = _unit_action_resurrect;
			request.resurrect.thrash_ticks = (short)game_seconds_integer_to_ticks(3);
			request.resurrect.type = resurrection_type;
			if (unit_action_submit(biped_index, &request))
			{
				actor_datum *actor = actor_get(actor_index);
				unit_scream(actor->meta.unit_index, _vocalization_scream_reanimate, NONE, NULL);
			}
		}
	}
	return actor_index;
}

long actor_spawn_death_character(
	long unit_index,
	long character_definition_index,
	short spawn_count,
	real_point3d *position)
{
	long actor_index = NONE;
	long squad_index = NONE;
	unit_datum *unit = unit_get(unit_index);
	bool disposable = false;
	actor_starting_location_definition starting_location;
	starting_location_new(&starting_location);
	starting_location.position.point = *position;
	starting_location.position.reference_frame = NONE;
	starting_location.facing_angles.yaw = 0.0f;
	starting_location.facing_angles.pitch = 0.0f;
	starting_location.flags = FLAG(_actor_infection_form_explode_bit);
	starting_location.swarm_count = spawn_count > 0 ? spawn_count : 3;
	if (unit->unit.actor_index != NONE)
	{
		actor_datum *old_actor = actor_get(unit->unit.actor_index);
		squad_index = old_actor->meta.squad_index;
		disposable = old_actor->meta.disposable;
	}
	actor_index = actor_place(character_definition_index, squad_index, &starting_location, false);
	if (actor_index != NONE)
	{
		actor_datum *new_actor = actor_get(actor_index);
		if (new_actor->meta.squad_index == NONE)
		{
			new_actor->meta.squad_adoption_timeout = (short)game_seconds_integer_to_ticks(1);
			new_actor->meta.squad_limbo = true;
			actor_set_active(actor_index, true);
		}
		new_actor->meta.disposable = disposable;
		if (new_actor->meta.swarm && new_actor->meta.swarm_index != NONE && TEST_BIT(_object_mask_biped, unit->object.object_identifier.get_type()))
		{
			real_vector3d velocity;
			if (biped_physics_are_localized(unit_index) && object_get_early_mover_local_space_velcotiy(unit_index, &velocity, true))
			{
				swarm_accelerate(new_actor->meta.swarm_index, &velocity);
			}
		}
	}
	return actor_index;
}

void actor_set_team(
	long actor_index,
	short team_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->meta.team_index = team_index;
	if (actor->meta.swarm)
	{
		swarm_set_team(actor->meta.swarm_index, team_index);
	}
	else if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		unit->unit.team_index = team_index;
	}
}

bool actor_set_active(
	long actor_index,
	bool active)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;
	if (actor->meta.active != active)
	{
		if (active)
		{
			if (actor_runtime_within_structure_bsp(actor_index))
			{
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
				success = false;
			}
		}
		if (success)
		{
			if (active)
			{
				actor->meta.active = true;
				ai_globals->active_ai_count++;
			}
			else
			{
				actor->meta.active = false;
				actor->meta.last_active_time = game_time_get();
				ai_globals->active_ai_count--;
			}
		}
	}
	return success;
}

real_argb_color const *actor_activation_debug_color(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	real_argb_color const *color = global_real_argb_white;
	if (actor->meta.active)
	{
		color = global_real_argb_white;
	}
	else
	{
		color = global_real_argb_purple;
	}
	return color;
}

static void actor_detach_from_unit(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		long unit_index = actor->meta.unit_index;
		match_assert(THIS_FILE, 1381, unit->unit.actor_index == actor_index);
		unit->unit.actor_index = NONE;
		actor->meta.unit_index = NONE;
		unit_set_actively_controlled(unit_index, false);
	}
}

bool actor_test_activation_cluster_bit_vector(
	long actor_index,
	long bit_vector_size,
	unsigned long const *active_area)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (actor_runtime_within_structure_bsp(actor_index))
	{
		long cluster_index;
		if (actor->meta.swarm)
		{
			if (actor->meta.swarm_index != NONE)
			{
				swarm_creature_iterator iterator;
				swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
				creature_datum *creature;
				while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
				{
					long parent_object_index = object_get_ultimate_parent(iterator.creature_index);
					object_datum *parent_object = object_get(parent_object_index);
					cluster_index = parent_object->object.location.cluster_index;
					if (cluster_index != NONE)
					{
						match_assert(THIS_FILE, 1423, (cluster_index >= 0) && (cluster_index < bit_vector_size));
						match_assert(THIS_FILE, 1424, active_area);
						result = BIT_VECTOR_TEST_FLAG(active_area, cluster_index);
						if (result)
						{
							break;
						}
					}
				}
			}
		}
		else
		{
			long parent_object_index = object_get_ultimate_parent(actor->meta.unit_index);
			object_datum *parent_object = object_get(parent_object_index);
			cluster_index = parent_object->object.location.cluster_index;
			if (cluster_index != NONE)
			{
				match_assert(THIS_FILE, 1443, (cluster_index >= 0) && (cluster_index < bit_vector_size));
				match_assert(THIS_FILE, 1444, active_area);
				result = BIT_VECTOR_TEST_FLAG(active_area, cluster_index);
			}
		}
	}
	return result;
}

bool actor_runtime_within_structure_bsp(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	if (actor->meta.unit_index != NONE)
	{
		long object_index = object_get_ultimate_parent(actor->meta.unit_index);
		object_datum *object = object_get(object_index);
		if (!object->object.flags.test(_object_outside_of_map_bit) && !object->object.flags.test(_object_in_limbo_bit))
		{
			success = true;
		}
	}
	else if (actor->meta.swarm_index != NONE)
	{
		swarm_creature_iterator iterator;
		swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
		creature_datum *creature;
		while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
		{
			long object_index = object_get_ultimate_parent(iterator.creature_index);
			object_datum *object = object_get(object_index);
			if (!object->object.flags.test(_object_outside_of_map_bit) && !object->object.flags.test(_object_in_limbo_bit))
			{
				success = true;
				break;
			}
		}
	}
	return success;
}

bool actor_switch_bsp(
	long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	actor_flush_structure_indices(actor_index);
	actor_flush_position_indices(actor_index, false);
	actor_dynamic_firing_set_support_object(actor_index, NONE);
	result = actor_runtime_within_structure_bsp(actor_index);
	if (result)
	{
		actor->meta.structure_bsp_index = global_structure_bsp_index_get();
		ai_find_location(&actor->input.position.body_position, &actor->input.position.body_location);
		actor_prop_ref_iterator iterator;
		actor_prop_ref_iterator_new(&iterator, actor_index);
		prop_ref_datum *pref;
		while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
		{
			prop_state *state = prop_state_get(pref);
			prop_view *view = prop_view_get(pref);
			ai_find_location(&state->body_position, &state->body_location);
			state->pathfinding_sector_index = NONE;
			if (view && view->pursuit_location.type == _pursuit_location_position)
			{
				prop_view_reset_search(view);
			}
		}
	}
	return result;
}

void actor_handle_deleted_object(
	long actor_index,
	long deleted_object_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->input.root_vehicle_index == deleted_object_index)
	{
		actor->input.root_vehicle_index = NONE;
		actor->input.driver = false;
		actor->input.passenger = false;
		actor->input.vehicle_driver_type = 0;
	}
	if (actor->input.gunning_unit_index == deleted_object_index)
	{
		actor->input.gunning_unit_index = NONE;
		actor->input.gunner = false;
	}
	if (actor->control.path.path.ignorable_object_index == deleted_object_index)
	{
		actor->control.path.path.ignorable_object_index = NONE;
		actor->control.path.path.ignorable_object_type = NONE;
	}
	if (actor->target.target_occluding_object_index == deleted_object_index)
	{
		actor->target.target_occluding_object_index = NONE;
	}
	if (actor->memory.ignored_obstacle_object_index == deleted_object_index)
	{
		actor->memory.ignored_obstacle_object_index = NONE;
		actor->memory.ignored_obstacle_ticks = 0;
	}
	if (actor->memory.recent_vehicle_index == deleted_object_index)
	{
		actor->memory.recent_vehicle_index = NONE;
	}
	if (actor->control.grenade_current_ignore_object_index == deleted_object_index)
	{
		actor->control.grenade_current_ignore_object_index = NONE;
	}
	if (actor->firing_positions.dynamic_firing_set_support_object_index == deleted_object_index)
	{
		actor_dynamic_firing_set_support_object(actor_index, NONE);
	}
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->flush_object)
		{
			behavior->flush_object(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL, deleted_object_index);
		}
	}
	cs_handle_deleted_object(actor_index, deleted_object_index);
}

void actor_handle_weapon_trade(
	long actor_index,
	long player_index,
	long old_weapon_index,
	long new_weapon_index)
{
	weapon_datum *old_weapon = NULL;
	weapon_datum *new_weapon = NULL;
	player_datum *player = player_get(player_index);
	weapon_definition *old_weapon_definition = NULL;
	weapon_definition *new_weapon_definition = NULL;
	real new_scariness = 0.0f;
	real old_scariness = 0.0f;
	if (old_weapon_index != NONE)
	{
		old_weapon = weapon_get(old_weapon_index);
		old_weapon_definition = weapon_definition_get(old_weapon->definition_index);
		match_assert(THIS_FILE, 1648, old_weapon_definition);
		old_scariness = old_weapon_definition->weapon.scariness;
	}
	if (new_weapon_index != NONE)
	{
		new_weapon = weapon_get(new_weapon_index);
		new_weapon_definition = weapon_definition_get(new_weapon->definition_index);
		match_assert(THIS_FILE, 1655, new_weapon_definition);
		new_scariness = new_weapon_definition->weapon.scariness;
	}
	if (new_scariness > old_scariness)
	{
		actor_say(_dialogue_weapon_trade_better, actor_index, player->unit_index, NONE, NULL);
	}
	else if (new_scariness < old_scariness)
	{
		actor_say(_dialogue_weapon_trade_worse, actor_index, player->unit_index, NONE, NULL);
	}
	else
	{
		actor_say(_dialogue_weapon_trade_equal, actor_index, player->unit_index, NONE, NULL);
	}
}

void actor_delete(
	long actor_index,
	bool died)
{
	profile_enter(g_profile_actor_delete);
	actor_datum *actor = actor_get(actor_index);
	match_assert(THIS_FILE, 1685, actor_index != global_updating_actor_index);
#ifdef DEBUG
	if (ai_debug.selected_actor_index == actor_index)
	{
		ai_debug.selected_actor_index = NONE;
	}
	if (ai_debug.aiming_validity_actor_index == actor_index)
	{
		ai_debug.aiming_validity_actor_index = NONE;
	}
#endif
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->deactivate)
		{
			behavior->deactivate(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL);
		}
	}
	actor->state.leaf_layer = NONE;
	cs_remove_all(actor_index);
	for (short invitation_index = 0; invitation_index < MAXIMUM_ACTOR_INVITATIONS; invitation_index++)
	{
		if (actor->state.invitation[invitation_index].invited_to_join != NONE)
		{
			joint_decline(actor_index, invitation_index);
		}
	}
	if (actor->meta.squadless)
	{
		squadless_detach_actor(actor_index);
	}
	else
	{
		squad_detach_actor(actor_index, died);
	}
	if (actor->meta.clump_index != NONE)
	{
		clump_remove_actor(actor->meta.clump_index, actor_index);
	}
	{
		actor_prop_ref_iterator iterator;
		prop_ref_datum const *pref;

		actor_prop_ref_iterator_new(&iterator, actor_index);
		while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
		{
			actor_flush_prop(actor_index, iterator.index);
			prop_ref_delete(NONE, NONE, iterator.index);
		}
	}
	actor->meta.first_prop_ref_index = NONE;
	{
		c_data_iterator<prop_datum> prop_iterator;

		prop_iterator.begin(prop_data);
		while (prop_iterator.next())
		{
			prop_datum *prop = prop_iterator.get_datum();
			if (prop->actor_index == actor_index)
			{
				prop->actor_index = NONE;
			}
		}
	}
	{
		actor_iterator iterator;
		actor_datum const *other;

		actor_iterator_new(&iterator, false);
		while ((other = actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other)
			{
				actor_handle_deleted_actor(iterator.index, actor_index);
			}
		}
	}
	actor_set_current_firing_position(actor_index, FP_REF_NONE);
	if (actor->firing_positions.dynamic_firing_set_index != NONE)
	{
		dynamic_firing_set_discard(actor_index);
	}
	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_index != NONE)
		{
			actor_detach_swarm(actor_index);
		}
	}
	else
	{
		if (actor->meta.unit_index != NONE)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			if (unit->object.object_identifier.get_type() == _object_type_biped)
			{
				biped_datum *biped = (biped_datum *)unit;
				biped->biped.character_definition_index = actor->meta.character_definition_index;
			}
		}
		actor_detach_from_unit(actor_index);
	}
	if (actor_uses_gravemind(actor_index))
	{
		gravemind_handle_death(actor_index, died);
	}
	actor_set_active(actor_index, false);
	ai_debug_actor_deleted(actor_index);
	datum_delete(actor_data, actor_index);
	profile_exit(g_profile_actor_delete);
}

static void actor_handle_deleted_actor(
	long actor_index,
	long deleted_actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->stimuli.cover_friend_actor_index == deleted_actor_index)
	{
		actor->stimuli.cover_friend_actor_index = NONE;
	}
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->flush_actor)
		{
			behavior->flush_actor(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL, deleted_actor_index);
		}
	}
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
	bool in_combat = true;
	if (!actor->meta.active)
	{
		in_combat = false;
	}
	else if (actor->situation.highest_prop_class <= _prop_class_disregarded_orphan)
	{
		in_combat = false;
	}
	else if (actor->memory.ticks_since_enemy_engaged > game_seconds_integer_to_ticks(20))
	{
		in_combat = false;
	}
	else if (actor_executing(actor_index, _retreat_behavior))
	{
		in_combat = false;
	}
	return in_combat;
}

bool actor_is_fighting(
	long actor_index)
{
	return actor_executing(actor_index, _engage_behavior);
}

bool actor_is_leaping(
	long actor_index)
{
	return actor_executing(actor_index, _melee_leaping_charge_behavior);
}

bool actor_attacking_target(
	long actor_index,
	real_vector3d *attack_vector)
{
	actor_datum *actor = actor_get(actor_index);
	bool attacking = false;
	match_assert(THIS_FILE, 1883, attack_vector);
	if (target_get_prop_class(actor) > _prop_class_visible_enemy && actor_executing(actor_index, _engage_behavior) && actor->control.current_fire_target_type > _actor_fire_target_none)
	{
		*attack_vector = actor->control.current_fire_target_aim_vector;
		attacking = magnitude_squared3d(attack_vector) > 0.0f;
	}
	return attacking;
}

bool actor_uses_gravemind(
	long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
	if (general_properties)
	{
		result = TEST_BIT(general_properties->flags, _character_general_gravemind_bit);
	}
	return result;
}

long actor_get_weapon(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long weapon_index = NONE;
	if (actor->input.gunner && actor->input.gunning_unit_index != NONE)
	{
		weapon_index = unit_get_current_primary_weapon(actor->input.gunning_unit_index);
	}
	if (weapon_index == NONE && actor->meta.unit_index != NONE)
	{
		weapon_index = unit_get_current_primary_weapon(actor->meta.unit_index);
	}
	return weapon_index;
}

long actor_get_secondary_weapon(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long secondary_weapon_index = NONE;
	if (actor->meta.unit_index != NONE)
	{
		secondary_weapon_index = unit_get_current_secondary_weapon(actor->meta.unit_index);
	}
	return secondary_weapon_index;
}

bool actor_has_ranged_weapon(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long weapon_index = actor_get_weapon(actor_index);
	bool result = false;
	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		match_assert(THIS_FILE, 1956, weapon_definition);
		result = !weapon_definition->weapon.flags.test(_weapon_melee_only_bit);
	}
	if (result && actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (unit->object.inhibited_flags.test(_object_ranged_attack_inhibited_bit))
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
		prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
		target_unit_index = target_prop->object_index;
	}
	return target_unit_index;
}

bool actor_get_crouch_velocity(
	long actor_index,
	real *velocity)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (actor->commands.first_command_script_index != NONE)
	{
		result = cs_get_crouch_modifier(actor_index, velocity);
	}
	return result;
}

real actor_get_maximum_damage_velocity(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	real result;
	match_assert(THIS_FILE, 2007, movement_properties);
	if (movement_properties->jump_height == _character_jump_infinite)
	{
		result = 100000.0f;
	}
	else
	{
		real distance = ai_hint_get_max_jump_down_height((movement_properties->jump_height < _character_jump_tower ? movement_properties->jump_height : _character_jump_tower) - 1) * 2.0f;
		result = square_root(6.4173226f * distance);
	}
	return result;
}

void actor_flush_prop(
	long actor_index,
	long prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index == prop_index)
	{
		actor->target.target_prop_index = NONE;
	}
	if (actor->situation.highest_prop_class_prop_index == prop_index)
	{
		actor->situation.highest_prop_class_prop_index = NONE;
	}
	if (actor->target.retreat_target_prop_index == prop_index)
	{
		actor->target.retreat_target_prop_index = NONE;
	}
	if (actor->danger_zone.pref_index == prop_index)
	{
		actor->danger_zone.pref_index = NONE;
		actor->danger_zone.danger_type = _actor_danger_zone_none;
	}
	if (actor->control.current_fire_target_type == _actor_fire_target_prop && actor->control.current_fire_target_prop_index == prop_index)
	{
		actor->control.current_fire_target_prop_index = NONE;
		actor->control.current_fire_target_type = _actor_fire_target_none;
	}
	if (actor->control.grenade_current_prop_index == prop_index)
	{
		actor->control.grenade_current_prop_index = NONE;
	}
	if (actor->stimuli.surprise_prop_index == prop_index)
	{
		actor->stimuli.surprise_prop_index = NONE;
	}
	if (actor->control.path.destination_orders.destination_type == _destination_prop && actor->control.path.destination_orders.prop.prop_index == prop_index)
	{
		actor->control.path.destination_orders.destination_type = _destination_none;
		actor->control.path.destination_orders.ignore_target_object_index = NONE;
	}
	if (actor->control.glance_direction.type == _direction_specification_prop && actor->control.glance_direction.prop_index == prop_index)
	{
		actor->control.glance_direction.prop_index = NONE;
	}
	if (actor->control.idle_major_direction.type == _direction_specification_prop && actor->control.idle_major_direction.prop_index == prop_index)
	{
		actor->control.idle_major_direction.prop_index = NONE;
	}
	if (actor->control.idle_minor_direction.type == _direction_specification_prop && actor->control.idle_minor_direction.prop_index == prop_index)
	{
		actor->control.idle_minor_direction.prop_index = NONE;
	}
	if (actor->meta.swarm && actor->meta.swarm_index != NONE)
	{
		swarm_flush_prop(actor->meta.swarm_index, prop_index);
	}
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->flush_prop)
		{
			behavior->flush_prop(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL, prop_index);
		}
	}
}

void actor_flush_position_indices(
	long actor_index,
	bool dynamic_only)
{
	actor_datum *actor = actor_get(actor_index);
	actor_set_current_firing_position(actor_index, FP_REF_NONE);
	if (actor->control.path.destination_orders.destination_type == _destination_firing_position || actor->control.path.destination_orders.destination_type == _destination_airborne_firing_position || actor->control.path.destination_orders.destination_type == _destination_perch)
	{
		if (!dynamic_only || FIRING_POSITION_REF_DYNAMIC(actor->control.path.destination_orders.firing_position.firing_position_index))
		{
			actor_path_clear(actor_index);
		}
	}
	for (short discarded_index = 0; discarded_index < NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR; discarded_index++)
	{
		if (!dynamic_only || FIRING_POSITION_REF_DYNAMIC(actor->firing_positions.discarded_firing_positions[discarded_index].index))
		{
			actor->firing_positions.discarded_firing_positions[discarded_index].index = FP_REF_NONE;
		}
	}
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->flush_firing_position_indices)
		{
			behavior->flush_firing_position_indices(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL, dynamic_only);
		}
	}
}

void actor_flush_structure_indices(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	scenario_location_clear(&actor->input.position.body_location);
	actor->input.pathfinding_location_valid = false;
	actor->input.pathfinding_sector_index = NONE;
	actor_path_clear(actor_index);
	if (actor->control.path.destination_orders.destination_type == _destination_raw_location)
	{
		actor->control.path.destination_orders.raw.sector_index = NONE;
	}
	actor->control.path.destination.sector_index = NONE;
	if (actor->meta.swarm && actor->meta.swarm_index != NONE)
	{
		swarm_flush_structure_indices(actor->meta.swarm_index);
	}
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->flush_structure_indices)
		{
			behavior->flush_structure_indices(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL);
		}
	}
	{
		actor_prop_ref_iterator iterator;
		actor_prop_ref_iterator_new(&iterator, actor_index);
		prop_ref_datum *pref;
		while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
		{
			prop_state *state = prop_state_get(pref);
			prop_view *view = prop_view_get(pref);
			scenario_location_clear(&state->body_location);
			state->pathfinding_sector_index = NONE;
			if (view && view->pursuit_location.type == _pursuit_location_position)
			{
				prop_view_reset_search(view);
			}
		}
	}
}

void actor_handle_damage(
	long actor_index,
	short damage_category,
	long aggressor_unit_index,
	real damage_fraction,
	real_vector3d const *damage_velocity)
{
	if (aggressor_unit_index != NONE)
	{
		long aggressor_prop_index = prop_ref_get_by_object_index(actor_index, aggressor_unit_index, true);
		if (aggressor_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(aggressor_prop_index);
			if (pref->tracking_index == NONE && track_prop_ref(pref))
			{
				track_prop_ref(actor_index, aggressor_prop_index, 3);
			}
			force_prop_position_refresh(actor_index, aggressor_prop_index);
			prop_view *view = prop_view_get(pref);
			prop_datum *cprop = prop_get(pref->prop_index);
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
			cprop->damage_inflicted += MIN(damage_fraction, 1.0f);
			if (pref->status < _prop_status_acknowledged)
			{
				aggressor_prop_index = NONE;
			}
			if (cprop->player && !cprop->enemy)
			{
				actor_datum *actor = actor_get(actor_index);
				if (actor->input.root_vehicle_index != NONE)
				{
					unit_datum *player_unit = unit_get(aggressor_unit_index);
					long player_index = player_unit->unit.player_index;
					if (player_index != NONE)
					{
						short player_state_index = ai_player_index_get(player_index);
						if (player_state_index == actor->memory.player_index_interested || player_state_index == NONE)
						{
							actor->memory.player_index_interested = player_state_index;
							actor->memory.player_interested_ticks += game_seconds_to_ticks_round(0.6f);
						}
					}
				}
			}
		}
		actor_stimulus_damage(actor_index, damage_category, aggressor_prop_index, damage_fraction, damage_velocity);
	}
	{
		actor_datum *actor = actor_get(actor_index);
		if (damage_fraction > 0.0f)
		{
			long time = game_time_get();
			if (actor->memory.last_damage_vocalization_time == NONE || time - actor->memory.last_damage_vocalization_time > game_seconds_integer_to_ticks(1))
			{
				actor_say(_dialogue_damage, actor_index, aggressor_unit_index, damage_category, NULL);
				actor->memory.last_damage_vocalization_time = time;
			}
			actor->memory.flurry_damage += damage_fraction;
			if (actor->meta.unit_index != NONE)
			{
				dialogue_emotion(actor_index, _emotion_state_pain, (short)game_seconds_integer_to_ticks(2));
			}
		}
	}
	if (damage_category == _damage_category_needle)
	{
		actor_datum *actor = actor_get(actor_index);
		if (actor->meta.unit_index != NONE)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			long child_object_index = unit->object.first_child_object_index;
			projectile_definition *overall_projectile_definition = NULL;
			short projectile_count = 0;
			short projectile_threshold = 50;
			while (child_object_index != NONE)
			{
				object_datum *child = object_get(child_object_index);
				if (child->object.object_identifier.get_type() == _object_type_projectile)
				{
					object_datum *projectile = child;
					struct projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
					match_assert(THIS_FILE, 2307, projectile_definition);
					if (projectile_definition->projectile.flags.test(_projectile_super_combining_explosion_bit))
					{
						if (!overall_projectile_definition)
						{
							overall_projectile_definition = projectile_definition;
							projectile_threshold = projectile_definition->projectile.super_detonation_projectile_count;
						}
						projectile_count++;
					}
				}
				child_object_index = child->object.next_object_index;
			}
			if (projectile_count >= projectile_threshold)
			{
				behavior_stimulus_register(actor_index, _blind_panic_behavior, 1, _desire_important, _root_behavior, NONE, _child_entry_pre);
			}
		}
	}
}

void actor_handle_stun(
	long actor_index,
	real stun,
	real_vector3d const *damage_velocity)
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

void actor_handle_projectile_attach(
	long actor_index,
	long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	match_assert(THIS_FILE, 2369, projectile);
	struct projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 2371, projectile_definition);
	if (projectile_definition->projectile.danger_radius > 0.0f)
	{
		prop_perceive(actor_index, projectile_index, _perception_modality_bump, NONE, NONE, NONE);
	}
}

void actor_erase(
	long actor_index,
	bool immediate)
{
	actor_datum *actor = actor_get(actor_index);
	long unit_index = actor->meta.unit_index;
	long swarm_index = actor->meta.swarm_index;
	actor_died(actor_index);
	if (unit_index != NONE)
	{
		if (immediate)
		{
			object_delete_immediately(unit_index);
		}
		else
		{
			object_delete(unit_index);
		}
	}
	else if (swarm_index != NONE)
	{
		swarm_delete(swarm_index);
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
		if (actor->meta.swarm_index != NONE)
		{
			swarm_kill(actor->meta.swarm_index, silent);
		}
	}
	else
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (silent)
		{
			unit->object.damage_flags.set(_object_die_act_of_god_silent_bit, true);
		}
		else
		{
			unit->object.damage_flags.set(_object_die_act_of_god_bit, true);
		}
		object_wake(actor->meta.unit_index);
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
	profile_enter(g_profile_actor_died);
	actor_datum *actor = actor_get(actor_index);
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
	if (actor->state.mode == _actor_mode_combat && actor->state.combat_status >= _actor_combat_status_active && actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (unit_controllable(actor->meta.unit_index) && unit->unit.weapon_drop_delay_ticks > 0)
		{
			if (unit_get_current_primary_weapon(actor->meta.unit_index) != NONE ||
				unit_get_current_secondary_weapon(actor->meta.unit_index) != NONE)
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
				if (actor->state.berserk || (actor->control.current_fire_target_type > _actor_fire_target_none && actor->control.current_fire_target_distance < 3.0f))
				{
					real new_chance = MIN(4.0f * chance, 0.6f);
					chance = MAX(chance, new_chance);
				}
				if (_real_random(get_random_seed_address(), "ai-wildfire-chance", THIS_FILE, 2492) < chance)
				{
					real wildfire_time;
					if (!weapon_properties || weapon_properties->death_wildfire_time == 0.0f)
					{
						wildfire_time = _real_random_range(get_random_seed_address(), "ai-wildfire-time", THIS_FILE, 2500, 0.8f, 1.3f);
					}
					else
					{
						wildfire_time = PIN(weapon_properties->death_wildfire_time, 0.8f, 1.3f);
					}
					short drop_ticks = (short)game_seconds_to_ticks_round(wildfire_time);
					unit_persistent_control(actor->meta.unit_index, drop_ticks, FLAG(_unit_control_primary_weapon_primary_trigger_bit) | FLAG(_unit_control_secondary_weapon_primary_trigger_bit));
					unit->unit.weapon_drop_delay_ticks = (char)drop_ticks;
				}
			}
		}
	}
	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		short grenade_type = unit_get_current_grenade_type(actor->meta.unit_index);
		character_grenade_properties *grenade_properties = character_grenade_properties_get(actor->meta.character_definition_index, grenade_type);
		long weapon_indices[k_unit_weapon_set_count];
		weapon_indices[_unit_weapon_set_primary] = unit_get_current_primary_weapon(actor->meta.unit_index);
		weapon_indices[_unit_weapon_set_secondary] = unit_get_current_secondary_weapon(actor->meta.unit_index);
		if (!ice_cream_flavor_available(_ice_cream_flavor_catch))
		{
			if (!ai_globals->grenades_enabled || (grenade_properties && _real_random(get_random_seed_address(), "ai-drop-grenades", THIS_FILE, 2528) < grenade_properties->dont_drop_grenades_chance))
			{
				csmemset(unit->unit.grenade_counts, 0, sizeof(unit->unit.grenade_counts));
			}
		}
		if (weapon_properties)
		{
			for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
			{
				if (weapon_indices[weapon_set_index] != NONE)
				{
					if (weapon_properties->weapon_loaded_lower_bound > 0.0f || weapon_properties->weapon_loaded_upper_bound > 0.0f)
					{
						real weapon_amount = _real_random_range(get_random_seed_address(), "ai-drop-loaded-ammo", THIS_FILE, 2546, weapon_properties->weapon_loaded_lower_bound, weapon_properties->weapon_loaded_upper_bound);
						if (ice_cream_flavor_available(_ice_cream_flavor_famine))
						{
							weapon_amount /= 2.0f;
						}
						weapon_set_current_amount(weapon_indices[weapon_set_index], weapon_amount);
					}
					if (weapon_properties->weapon_ammo_lower_bound > 0 || weapon_properties->weapon_ammo_upper_bound > 0)
					{
						short ammo_counts[MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON];
						csmemset(ammo_counts, 0, sizeof(ammo_counts));
						ammo_counts[0] = _random_range(get_random_seed_address(), "ai-drop-ammo", THIS_FILE, 2559, weapon_properties->weapon_ammo_lower_bound, weapon_properties->weapon_ammo_upper_bound + 1);
						if (ice_cream_flavor_available(_ice_cream_flavor_famine))
						{
							ammo_counts[0] /= 2.0f;
						}
						weapon_set_total_rounds(weapon_indices[weapon_set_index], ammo_counts);
					}
				}
			}
		}
	}
	if (actor->meta.clump_index != NONE)
	{
		clump_notify_death(actor->meta.clump_index);
	}
	actor_delete(actor_index, true);
	profile_exit(g_profile_actor_died);
}

void actors_update(
	void)
{
	ai_globals->selected_firing_position_this_tick = false;
	ai_globals->built_path_this_tick = false;
	ai_globals->pathfinding_time_given_this_frame = false;
	ai_globals->perception_time_given_this_frame = false;
	ai_globals->last_highest_pathfinding_service_timer = ai_globals->current_highest_pathfinding_service_timer;
	ai_globals->current_highest_pathfinding_service_timer = 0;
	ai_globals->last_highest_perception_service_timer = ai_globals->current_highest_perception_service_timer;
	ai_globals->current_highest_perception_service_timer = 0;
#ifdef DEBUG
	{
		c_data_iterator<actor_datum> iterator;
		iterator.begin(actor_data);
		while (iterator.next())
		{
			actor_datum *actor = iterator.get_datum();
			long list_actor_index;
			if (actor->meta.squad_index == NONE)
			{
				match_assert(THIS_FILE, 2612, actor->meta.squadless);
				list_actor_index = ai_globals->first_squadless_actor_index;
			}
			else
			{
				squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
				match_assert(THIS_FILE, 2618, actor->meta.active == TEST_BIT(squad->flags, _squad_runtime_active_bit));
				match_assert(THIS_FILE, 2619, !actor->meta.force_active);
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
				match_assert(THIS_FILE, 2637, found);
			}
		}
	}
#endif
	{
		short tokens = 5;
		short new_last_index = 0;
		actor_iterator iterator;
		actor_datum *actor;
		actor_iterator_new(&iterator, true);
		while ((actor = actor_iterator_next(&iterator)) != NULL)
		{
			actor->meta.allowed_to_refresh_status = false;
		}
		actor_iterator_new(&iterator, true);
		while ((actor = actor_iterator_next(&iterator)) != NULL && tokens > 0)
		{
			short abs_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index);
			if (abs_index > ai_globals->perception_refresh_last_index)
			{
				actor->meta.allowed_to_refresh_status = true;
				tokens--;
			}
			new_last_index = abs_index;
		}
		if (tokens > 0)
		{
			actor_iterator_new(&iterator, true);
			while ((actor = actor_iterator_next(&iterator)) != NULL && tokens > 0)
			{
				short abs_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index);
				if (abs_index <= ai_globals->perception_refresh_last_index)
				{
					actor->meta.allowed_to_refresh_status = true;
					tokens--;
				}
				else
				{
					break;
				}
				new_last_index = abs_index;
			}
			if (tokens > 0)
			{
				new_last_index = NONE;
			}
		}
		ai_globals->perception_refresh_last_index = new_last_index;
	}
	gravemind_update();
	{
		actor_iterator iterator;
		actor_iterator_new(&iterator, true);
		actor_datum *actor;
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
	if (actor->meta.swarm && actor->meta.swarm_index != NONE)
	{
		swarm_freeze(actor->meta.swarm_index);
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
	unit_control_clear(&control_data);
	control_data.animation_seat = _string_id_patrol;
	control_data.aiming_speed = _unit_aiming_speed_casual;
	unit_get_facing_vector(unit_index, &control_data.facing_vector);
	unit_get_aiming_vector(unit_index, &control_data.aiming_vector);
	unit_get_looking_vector(unit_index, &control_data.looking_vector);
	unit_control(unit_index, &control_data);
	unit_set_actively_controlled(unit_index, false);
}

bool actor_has_unlimited_grenades(
	long actor_index)
{
	return true;
}

bool actor_set_active_camo(
	long actor_index,
	bool enable)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (actor->meta.unit_index != NONE)
	{
		if (enable)
		{
			unit_active_camouflage_enable(actor->meta.unit_index, 1.0f, false);
		}
		else
		{
			unit_active_camouflage_disable(actor->meta.unit_index, 1.0f);
		}
		result = true;
	}
	return result;
}

bool actor_get_running_blind_vector(
	long actor_index,
	real_vector3d *run_vector)
{
	actor_datum *actor = actor_get(actor_index);
	bool found_vector = false;
	match_assert(THIS_FILE, 2819, run_vector);
	if (actor->meta.swarm)
	{
	}
	else if (actor->control.moving)
	{
		*run_vector = actor->control.moving_towards_vector;
		found_vector = true;
	}
	else if (actor->control.path.path.valid)
	{
		ai_vector_from_points3d(&actor->input.position.body_position, &actor->control.path.destination.point, run_vector);
		found_vector = true;
	}
	if (found_vector)
	{
		if (normalize3d(run_vector) == 0.0f)
		{
			found_vector = false;
		}
	}
	return found_vector;
}

void actors_move_randomly(
	void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.swarm)
		{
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
	unit_control_clear(&control_data);
	control_data.animation_seat = _string_id_combat;
	control_data.aiming_speed = _unit_aiming_speed_casual;
	unit_get_facing_vector(unit_index, &control_data.facing_vector);
	rotate_vector_about_axis(&control_data.facing_vector, global_up3d, 0.5f, 0.8660254f);
	control_data.aiming_vector = control_data.facing_vector;
	control_data.looking_vector = control_data.facing_vector;
	if ((game_time_get() + unit_index) % game_seconds_to_ticks_round(0.2f) == 0)
	{
		SET_BIT_64(control_data.control_flags, _unit_control_primary_weapon_primary_trigger_bit, true);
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
	actor_flush_position_indices(actor_index, false);
	if (actor->meta.squadless)
	{
		squadless_detach_actor(actor_index);
	}
	else if (actor->meta.squad_index != NONE)
	{
		squad_detach_actor(actor_index, false);
	}
	if (actor_runtime_within_structure_bsp(actor_index))
	{
		if (squad_index == NONE)
		{
			squadless_attach_actor(actor_index);
		}
		else
		{
			squad_attach_actor(actor_index, squad_index, true);
		}
	}
	else
	{
		actor->meta.target_squad_index = squad_index;
		squadless_attach_actor(actor_index);
	}
}

long actor_index_from_object(
	long object_index)
{
	long actor_index = NONE;
	object_datum *object = object_get(object_index);
	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		actor_index = ((unit_datum *)object)->unit.actor_index;
	}
	else if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_datum *creature = (creature_datum *)object;
		swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm ? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(object_index, creature, &creature->creature.ai_state_storage) : NULL;
		if (creature_state)
		{
			actor_index = creature_state->actor_index;
		}
	}
	return actor_index;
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

static void actor_update(
	long actor_index)
{
	profile_enter(g_profile_ai_general_actor_update);
	actor_datum *actor = actor_get(actor_index);
	global_updating_actor_index = actor_index;
#ifdef DEBUG
	actor_debug_preupdate(actor_index);
#endif
	if (actor->meta.general_update)
	{
		mark_executing_behaviors(actor_index);
		profile_enter(g_profile_ai_general_input);
		actor_get_timeslices(actor_index);
		actor_perception_update(actor_index);
		actor_update_squad_status(actor_index);
		actor_dynamic_firing_positions_update(actor_index);
		profile_exit(g_profile_ai_general_input);
		profile_enter(g_profile_ai_general_processing);
		actor_situation_update(actor_index);
		actor_emotion_update(actor_index);
		actor_memory_update(actor_index);
		profile_exit(g_profile_ai_general_processing);
		profile_enter(g_profile_ai_general_behavior);
		actor_clear_orders(actor_index);
		cs_actor_update(actor_index);
		action_selection(actor_index);
		behavior_update(actor_index);
		actor_clear_output(actor_index);
		behavior_control(actor_index);
		profile_exit(g_profile_ai_general_behavior);
		profile_enter(g_profile_ai_general_output);
		if (actor->meta.swarm)
		{
			/* an original bug: this should be NONE, but a swarm actor without a swarm is erased before it gets here */
			if (actor->meta.swarm_index != 0)
			{
				swarm_update(actor_index);
			}
		}
		else
		{
			cs_apply_persistent_state(actor_index);
			actor_destination_update(actor_index);
			actor_move_update(actor_index);
			actor_look_update(actor_index);
			actor_combat_update(actor_index);
			actor_unit_control(actor_index);
		}
		profile_exit(g_profile_ai_general_output);
	}
	global_updating_actor_index = NONE;
	profile_exit(g_profile_ai_general_actor_update);
}

#ifdef DEBUG
static void actor_debug_preupdate(
	long actor_index)
{
	if (ai_debug.enter_debugger && ai_debug.selected_actor_index == actor_index)
	{
		__asm int 3;
		ai_debug.enter_debugger = false;
	}
}
#endif

static bool actor_general_update(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;
	ai_profile.meters[_ai_meter_actor_active].current_count += 1;
	if (!actor->meta.swarm)
	{
		ai_profile.meters[_ai_meter_unit_active].current_count += 1;
	}
	if (actor->meta.swarm && actor->meta.swarm_index == NONE)
	{
		match_vwarn(THIS_FILE, 3176, actor->meta.swarm_index != NONE, csnzprintf(temporary, sizeof(temporary), "tried to update a swarm actor without a swarm datum, erasing actor"));
		actor_erase(actor_index, false);
		success = false;
	}
	else
	{
		actor->control.path.refreshed_this_tick = false;
	}
	if (actor->meta.structure_bsp_index != global_structure_bsp_index_get())
	{
		error(_error_silent, "AI WARNING: active actor on wrong bsp ... attemping switch");
		if (!actor_switch_bsp(actor_index))
		{
			error(_error_silent, "AI WARNING: Failed switch ... removing from active squad");
			actor->meta.target_squad_index = actor->meta.squad_index;
			squad_detach_actor(actor_index, false);
			squadless_attach_actor(actor_index);
			actor_set_active(actor_index, false);
			success = false;
		}
	}
	actor->meta.general_update = success;
	return success;
}

static void actor_memory_update(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->memory.recent_vehicle_index != NONE)
	{
		actor->memory.recent_vehicle_exit_ticks--;
		if (actor->memory.recent_vehicle_exit_ticks <= 0)
		{
			actor->memory.recent_vehicle_index = NONE;
			actor->memory.recent_seat_index = NONE;
			actor->memory.recent_vehicle_exit_ticks = NONE;
			actor->memory.recent_vehicle_flipped = false;
		}
	}
	if (actor->memory.recent_vehicle_disallow_ticks > 0)
	{
		actor->memory.recent_vehicle_disallow_ticks--;
	}
	if (actor->memory.disallow_vehicle_exit_ticks > 0)
	{
		actor->memory.disallow_vehicle_exit_ticks--;
	}
	if (actor->memory.ignored_obstacle_ticks > 0)
	{
		actor->memory.ignored_obstacle_ticks--;
		if (actor->memory.ignored_obstacle_ticks == 0)
		{
			actor->memory.ignored_obstacle_object_index = NONE;
		}
	}
	if (actor->memory.ticks_since_enemy_engaged >= 0 && actor->memory.ticks_since_enemy_engaged < SHORT_MAX)
	{
		actor->memory.ticks_since_enemy_engaged++;
	}
}

static void actor_get_timeslices(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->meta.pathfinding_service_timer += 1;
	actor->meta.perception_service_timer += 1;
	{
		bool got_time = false;
		if (actor_pathfinding_available(actor_index))
		{
			if (!ai_globals->pathfinding_time_given_this_frame &&
				actor->meta.pathfinding_service_timer > ai_globals->last_highest_pathfinding_service_timer &&
				game_ticks_to_seconds((real)actor->meta.pathfinding_service_timer) > 0.5f)
			{
				actor->meta.pathfinding_service_timer = 0;
				ai_globals->pathfinding_time_given_this_frame = true;
				got_time = true;
			}
			else if (actor->meta.pathfinding_service_timer > ai_globals->current_highest_pathfinding_service_timer)
			{
				ai_globals->current_highest_pathfinding_service_timer = actor->meta.pathfinding_service_timer;
			}
		}
		actor->meta.pathfinding_timeslice = got_time;
	}
	{
		bool got_time = false;
		if (!ai_globals->perception_time_given_this_frame &&
			actor->meta.perception_service_timer > ai_globals->last_highest_perception_service_timer &&
			game_ticks_to_seconds((real)actor->meta.perception_service_timer) > 0.5f)
		{
			actor->meta.perception_service_timer = 0;
			ai_globals->perception_time_given_this_frame = true;
			got_time = true;
		}
		else if (actor->meta.perception_service_timer > ai_globals->current_highest_perception_service_timer)
		{
			ai_globals->current_highest_perception_service_timer = actor->meta.perception_service_timer;
		}
		actor->meta.perception_timeslice = got_time;
	}
}

void actor_relinquish_pathfinding_timeslice(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->meta.pathfinding_timeslice = false;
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
	actor->output.analog_secondary_trigger = 0.0f;
	actor->output.throttle = *global_zero_vector3d;
	actor->output.animation.impulse = NONE;
	actor->output.movement_type = _string_id_combat;
}

real actor_destination_tolerance(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	real tolerance = actor->control.path.destination_orders.destination_tolerance;
	if (tolerance == 0.0f)
	{
		character_vehicle_properties *vehicle_properties = NULL;
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (actor->input.root_vehicle_index != NONE)
		{
			vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
			vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
			if (vehicle_properties)
			{
				tolerance = vehicle_properties->ai_destination_radius;
			}
			if (tolerance <= 0.0f)
			{
				tolerance = 0.5f;
			}
		}
		else if (actor->state.flying && (vehicle_properties = character_vehicle_properties_get(actor_index, unit->definition_index)) != NULL)
		{
			tolerance = vehicle_properties->ai_destination_radius;
			if (tolerance <= 0.0f)
			{
				tolerance = 0.3f;
			}
		}
		else
		{
			character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
			if (movement_properties)
			{
				tolerance = movement_properties->destination_radius;
			}
			if (tolerance <= 0.0f)
			{
				tolerance = 0.3f;
			}
		}
	}
	tolerance = MAX(tolerance, 0.2f);
	return tolerance;
}

void actor_input_sample_position(
	long actor_index,
	long object_index,
	actor_position_data *position)
{
	object_datum *object = object_get(object_index);
	object_get_origin(object_index, &position->body_position);
	position->body_facing = object->object.forward;
	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_get_head_position(object_index, &position->head_position);
	}
	else
	{
		position->head_position = position->body_position;
	}
	object_get_velocities(object_index, &position->velocity, NULL);
	{
		long parent_object_index = object_get_ultimate_parent(object_index);
		object_datum *parent_object = object_get(parent_object_index);
		position->body_location = parent_object->object.location;
	}
}

void actor_estimate_position(
	long object_index,
	short estimate_mode,
	real_point3d const *body_position,
	real_vector3d const *desired_facing_vector,
	real_vector3d const *desired_gun_offset,
	real_point3d *estimated_position)
{
	object_datum *object = object_get(object_index);
	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_estimate_position(object_index, estimate_mode, body_position, desired_facing_vector, desired_gun_offset, estimated_position);
	}
	else
	{
		*estimated_position = object->object.bounding_sphere_center;
	}
}

static void actor_input_update(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm)
	{
		swarm_input_update(actor->meta.swarm_index);
	}
	else
	{
		character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
		match_assert(THIS_FILE, 3447, general_properties);
		unit_datum *actor_unit = unit_get(actor->meta.unit_index);
		long parent_object_index = actor_unit->object.parent_object_index;
		object_datum *parent_object = parent_object_index == NONE ? NULL : object_get(parent_object_index);
		short object_type = actor_unit->object.object_identifier.get_type();
		actor_input_sample_position(actor_index, actor->meta.unit_index, &actor->input.position);
		{
			real_point3d center_of_mass;
			unit_get_body_position(actor->meta.unit_index, &center_of_mass);
			actor->input.underwater = scenario_location_underwater(&actor->input.position.body_location, &center_of_mass, NULL);
		}
		actor->state.flying = TEST_BIT(general_properties->flags, _character_general_flying_bit) ||
			(object_type == _object_type_biped && biped_get_movement_type(actor->meta.unit_index) == c_character_physics_component::_mode_flying);
		{
			long vehicle_index = NONE;
			actor->input.driver = false;
			actor->input.passenger = false;
			actor->input.gunner = false;
			actor->input.boarding = false;
			actor->input.root_vehicle_index = NONE;
			actor->input.vehicle_driver_type = _actor_vehicle_driver_none;
			actor->input.gunning_unit_index = NONE;
			if (parent_object && parent_object->object.object_identifier.get_type() == _object_type_vehicle)
			{
				vehicle_index = parent_object_index;
			}
			else if (actor_unit->object.object_identifier.get_type() == _object_type_vehicle)
			{
				vehicle_index = actor->meta.unit_index;
			}
			if (vehicle_index != NONE)
			{
				long root_vehicle_index = ai_get_root_vehicle(vehicle_index);
				vehicle_datum *root_vehicle = vehicle_get(root_vehicle_index);
				actor->input.root_vehicle_index = root_vehicle_index;
				if (root_vehicle->unit.motion_control_unit_index == actor->meta.unit_index)
				{
					struct vehicle_definition *vehicle_definition = vehicle_definition_get(root_vehicle->definition_index);
					if (vehicle_definition->vehicle.type != _vehicle_type_turret)
					{
						actor->input.driver = true;
						actor->input.vehicle_driver_type = _actor_vehicle_driver_unknown;
						if (vehicle_definition->vehicle.flags.test(_vehicle_ai_driver_enable_bit))
						{
							if (vehicle_definition->vehicle.flags.test(_vehicle_ai_driver_flying_bit))
							{
								actor->state.flying = true;
								if (vehicle_definition->vehicle.flags.test(_vehicle_ai_driver_can_sidestep_bit))
								{
									actor->input.vehicle_driver_type = _actor_vehicle_driver_nondirectional_flying;
								}
								else
								{
									actor->input.vehicle_driver_type = _actor_vehicle_driver_directional_flying;
								}
							}
							else if (vehicle_definition->vehicle.flags.test(_vehicle_ai_driver_can_sidestep_bit))
							{
								actor->input.vehicle_driver_type = _actor_vehicle_driver_nondirectional_ground;
							}
							else if (vehicle_definition->vehicle.type == _vehicle_type_human_jeep || vehicle_definition->vehicle.type == _vehicle_type_human_tank || vehicle_definition->vehicle.type == _vehicle_type_human_boat)
							{
								actor->input.vehicle_driver_type = _actor_vehicle_driver_directional_ground;
							}
						}
					}
				}
			}
			if (actor_unit->object.parent_object_index != NONE && TEST_BIT(_object_mask_unit, object_get_type(actor_unit->object.parent_object_index)))
			{
				unit_datum *parent_unit = unit_get(actor_unit->object.parent_object_index);
				if (parent_unit->unit.weapon_control_unit_index == actor->meta.unit_index)
				{
					long gunned_unit_index = NONE;
					long weapon_index = unit_get_active_primary_weapon(actor_unit->object.parent_object_index, &gunned_unit_index);
					if (weapon_index != NONE)
					{
						weapon_datum *weapon = weapon_get(weapon_index);
						character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
						if (weapon_properties)
						{
							actor->input.gunner = true;
							actor->input.gunning_unit_index = gunned_unit_index;
							match_assert(THIS_FILE, 3560, gunned_unit_index != NONE);
						}
					}
				}
				if (!actor->input.gunner && !actor->input.driver && actor_unit->unit.parent_seat_index != NONE)
				{
					unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
					match_assert(THIS_FILE, 3569, parent_unit_definition);
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, actor_unit->unit.parent_seat_index, unit_seat);
					actor->input.boarding = seat->flags.test(_unit_seat_boarding_bit);
				}
			}
			if (actor_unit->object.parent_object_index != NONE)
			{
				actor->input.passenger = !actor->input.driver;
			}
		}
		if (actor_pathfinding_available(actor_index))
		{
			actor->input.pathfinding_sector_index = NONE;
			actor->input.pathfinding_location_valid = false;
		}
		actor->input.in_midair = false;
		if (actor_unit->object.object_identifier.get_type() == _object_type_biped && actor->input.root_vehicle_index == NONE)
		{
			biped_datum *biped = biped_get(actor->meta.unit_index);
			if (game_ticks_to_seconds((real)biped->biped.airborne_ticks) >= 0.2f &&
				unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_none)
			{
				actor->input.in_midair = true;
			}
		}
		if (actor->input.driver)
		{
			unit_get_facing_vector(actor->input.root_vehicle_index, &actor->input.facing_vector);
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
		if (actor->input.gunner)
		{
			unit_datum *unit = unit_get(actor->input.gunning_unit_index);
			bool fixed_gun = false;
			if (object_get_type(actor->input.gunning_unit_index) == _object_type_vehicle)
			{
				struct vehicle_definition *vehicle_definition = vehicle_definition_get(unit->definition_index);
				fixed_gun = vehicle_definition->vehicle.flags.test(_vehicle_ai_weapon_cannot_rotate_bit);
			}
			if (fixed_gun)
			{
				unit_get_facing_vector(actor->input.gunning_unit_index, &actor->input.aiming_vector);
			}
			else
			{
				actor->input.aiming_vector = unit->unit.aiming_vector;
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
		match_assert_valid_real_normal3d(THIS_FILE, 3699, &actor->input.facing_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3700, &actor->input.aiming_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3701, &actor->input.looking_vector);
		if (!actor->state.flying)
		{
			match_assert_valid_real_normal2d(THIS_FILE, 3704, (real_vector2d *) &actor->input.facing_vector);
			match_assert(THIS_FILE, 3705, realcmp(actor->input.facing_vector.k, 0.0f));
		}
		actor->input.body_vitality = actor_unit->object.body_vitality;
		actor->input.shield_vitality = actor_unit->object.shield_vitality;
		actor->input.recent_body_damage = actor_unit->object.recent_body_damage;
		actor->input.recent_shield_damage = actor_unit->object.recent_shield_damage;
	}
	actor->input.scariness = actor_get_inherent_scariness(actor->meta.unit_index);
	actor->input.player_weighting_valid = false;
}

static void actor_clear_orders(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	csmemset(&actor->orders, 0, sizeof(actor->orders));
	actor->orders.move.override_movement_type = _string_id_invalid;
	actor->orders.move.override_movement_facing = NONE;
}

void actor_unit_control_lower_weapon(
	long actor_index,
	bool lower)
{
	actor_datum *actor = actor_get(actor_index);
	actor->control.weapon_lowered = lower;
	SET_BIT_64(actor->output.control_flags, _unit_control_lower_weapon_bit, lower);
}

void actor_unit_control_crouch(
	long actor_index,
	bool crouch)
{
	actor_datum *actor = actor_get(actor_index);
	actor->control.crouching = crouch;
	SET_BIT_64(actor->output.control_flags, _unit_control_crouch_modifier_bit, crouch);
}

void actor_unit_control_jump(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	SET_BIT_64(actor->output.control_flags, _unit_control_jump_bit, true);
}

void actor_unit_control_boost(
	long actor_index,
	bool boost)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;
	if (boost && !actor->state.flying && actor->input.root_vehicle_index != NONE)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
		success = vehicle->vehicle.airborne_ticks <= 0;
	}
	if (success)
	{
		SET_BIT_64(actor->output.control_flags, _unit_control_boost_bit, boost);
	}
}

void actor_unit_control_force_field(
	long actor_index,
	bool force)
{
	actor_datum *actor = actor_get(actor_index);
	SET_BIT_64(actor->output.control_flags, _unit_control_phantoms_active_bit, force);
}

bool actor_unit_control_throw_grenade(
	long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (unit_action_submit(actor->meta.unit_index, _unit_action_grenade))
	{
		actor->control.grenade_last_throw_time = game_time_get();
		result = true;
	}
	return result;
}

void actor_unit_control_exact_facing(
	long actor_index,
	bool exact_facing)
{
	actor_datum *actor = actor_get(actor_index);
	SET_BIT_64(actor->output.control_flags, _unit_control_exact_facing_bit, exact_facing);
}

static void actor_unit_control(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	if (unit->unit.player_index != NONE && player_input_enabled())
	{
	}
	else
	{
		unit_control_data control_data;
		unit_control_clear(&control_data);
		control_data.animation_seat = actor->output.movement_type;
		control_data.control_flags = actor->output.control_flags;
		control_data.primary_trigger = actor->output.analog_primary_trigger;
		control_data.secondary_trigger = actor->output.analog_secondary_trigger;
		control_data.throttle = actor->output.throttle;
		control_data.aiming_speed = actor->output.aiming_speed;
		control_data.facing_vector = actor->output.facing_vector;
		control_data.aiming_vector = actor->output.aiming_vector;
		control_data.looking_vector = actor->output.looking_vector;
		control_data.gaze_position = actor->output.gaze_position;
		if (!actor->state.flying)
		{
			match_assert_valid_real_normal2d(THIS_FILE, 3849, (real_vector2d *) &control_data.facing_vector);
		}
		match_assert_valid_real_normal3d(THIS_FILE, 3851, &control_data.facing_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3852, &control_data.aiming_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3853, &control_data.looking_vector);
		match_assert(THIS_FILE, 3854, (fabs(control_data.throttle.i) <= 1.0f) && (fabs(control_data.throttle.j) <= 1.0f) && (fabs(control_data.throttle.k) <= 1.0f));
		if (actor->meta.frozen)
		{
			unit_set_actively_controlled(actor->meta.unit_index, true);
			actor->meta.frozen = false;
		}
		unit_control(actor->meta.unit_index, &control_data);
		if (unit->unit.simulation_actor_index != NONE)
		{
			simulation_process_actor_control(unit->unit.simulation_actor_index, &control_data);
		}
	}
}

bool actor_is_active(
	actor_datum *actor)
{
	return actor->meta.active;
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

void actor_handle_order_change(
	long actor_index,
	orders_definition *orders)
{
	actor_datum *actor = actor_get(actor_index);
	bool suppress_combat = false;
	bool active_camo = false;
	bool inhibit_vehicle_use = false;
	actor_set_current_firing_position(actor_index, FP_REF_NONE);
	actor->state.arrived = false;
	if (orders)
	{
		active_camo = TEST_BIT(orders->flags, _order_active_camo);
		suppress_combat = TEST_BIT(orders->flags, _order_suppress_combat);
		inhibit_vehicle_use = TEST_BIT(orders->flags, _order_inhibit_vehicle_use);
		if (orders->force_combat_status > 0)
		{
			actor_force_combat_status(actor_index, orders->force_combat_status - 1);
		}
	}
	actor->state.suppress_combat = suppress_combat;
	actor->state.disallow_vehicle_use = inhibit_vehicle_use;
	actor_set_active_camo(actor_index, active_camo);
	if (actor->state.disallow_vehicle_use && actor->input.root_vehicle_index != NONE && actor->meta.unit_index != NONE && actor->commands.first_command_script_index == NONE)
	{
		unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit);
	}
	if (actor->firing_positions.dynamic_firing_set_index != NONE)
	{
		actor_dynamic_firing_set_support_object(actor_index, NONE);
	}
}

void actor_berserk(
	long actor_index,
	bool berserk)
{
	actor_datum *actor = actor_get(actor_index);
	if (berserk != actor->state.berserk)
	{
		actor->state.berserk = berserk;
		if (!actor->meta.swarm)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			unit->unit.flags.set(_unit_ignore_hard_pings_bit, berserk);
			actor->state.played_berserk_animation = false;
		}
	}
}

long actor_handle_berserk_weapon_change(
	long character_definition_index)
{
	character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(character_definition_index);
	long weapon_index = NONE;
	if (charge_properties)
	{
		weapon_index = charge_properties->berserk_weapon.index;
	}
	return weapon_index;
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
	return actor;
}

void actor_nearby_actors_iterator_new(
	actor_nearby_actors_iterator *iterator,
	real_point3d const *origin,
	real distance,
	short team_index,
	short search_type)
{
	iterator->distance = distance;
	iterator->distance_squared = SQR(distance);
	iterator->team_index = team_index;
	iterator->type = search_type;
	iterator->origin = *origin;
	iterator->clump_index = NONE;
	iterator->actor_index = NONE;
	clump_iterator_new(&iterator->clump_iterator);
	iterator->clump_index = NONE;
}

actor_datum *actor_nearby_actors_iterator_next(
	actor_nearby_actors_iterator *iterator)
{
	actor_datum *result = NULL;
	if (iterator->clump_index == NONE)
	{
		bool accept = false;
		clump_datum *clump;
		while ((clump = clump_iterator_next(&iterator->clump_iterator)) != NULL)
		{
			switch (iterator->type)
			{
			case _actor_nearby_actors_all:
				accept = true;
				break;
			case _actor_nearby_actors_enemies:
				accept = game_team_is_enemy(clump->team_index, iterator->team_index);
				break;
			case _actor_nearby_actors_friends:
				accept = !game_team_is_enemy(clump->team_index, iterator->team_index);
				break;
			}
			if (accept && distance3d(&iterator->origin, &clump->position) < iterator->distance + 6.0)
			{
				iterator->clump_index = iterator->clump_iterator.index;
				clump_actor_iterator_new(&iterator->clump_actor_iterator, iterator->clump_index);
				break;
			}
		}
	}
	if (iterator->clump_index != NONE)
	{
		while ((result = clump_actor_iterator_next(&iterator->clump_actor_iterator)) != NULL)
		{
			real distance_squared = distance_squared3d(&result->input.position.body_position, &iterator->origin);
			if (distance_squared < iterator->distance_squared)
			{
				iterator->actor_index = iterator->clump_actor_iterator.index;
				iterator->actor_distance_squared = distance_squared;
				break;
			}
		}
		if (!result)
		{
			iterator->clump_index = NONE;
			return actor_nearby_actors_iterator_next(iterator);
		}
	}
	return result;
}
