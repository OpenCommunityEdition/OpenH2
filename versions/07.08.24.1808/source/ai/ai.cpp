/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_dialogue_queue.h"
#include "ai/ai_flocks.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/ai_orders.h"
#include "ai/ai_player.h"
#include "ai/ai_profile.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/gravemind.h"
#include "ai/joint_behavior.h"
#include "ai/path.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/static_arrays.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_memory.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "shell/shell.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\ai.cpp"

enum
{
	k_maximum_line_of_fire_pills = 32,
	k_maximum_releasable_squads = 256,
	k_maximum_ai_scratch_buffers = 2
};

#ifdef TAG_BUILD
/* zone_definition.flags */
enum
{
	_zone_manual_bsp_index_bit = 0
};
#endif

/* ---------- types */

struct potentially_releasable_squad
{
	bool squadless_actor;
	long index;
	long deactivation_time;
};

struct potentially_releasable_storage
{
	short count;
	short released_count;
	potentially_releasable_squad squads[k_maximum_releasable_squads];
};

struct line_of_fire_pill
{
#ifdef DEBUG
	bool hit;
#endif
	bool sphere;
	real_point3d point;
	real_vector3d axis;
	long prop_ref_index;
	long object_index;
	real radius;
};

struct s_ai_scratch_buffer
{
	bool in_use;
	void *buffer;
	unsigned int size;
};

/* ---------- prototypes */

static void ai_globals_initialize(void);
static void ai_globals_initialize_for_new_map(void);
void ai_player_state_update(void);
void ai_player_state_handle_deleted_object(long deleted_object_index);
static void ai_globals_update(void);
static bool compare_releasable_inactive_squads(void const *p1, void const *p2, void const *compare_data);
static short ai_find_line_of_fire_friend_pills(long actor_index, short max_pill_count, line_of_fire_pill *pills);
static void ai_generate_line_of_fire_pill(long unit_index, long prop_index, line_of_fire_pill *pill);
void ai_handle_squad_editing(void);

#ifdef TAG_BUILD
void ai_scenario_attach_structure_bsp(scenario *scenario, short structure_bsp_index, structure_bsp *structure_bsp);
bool pathfinding_attach_firing_position(pathfinding_data *pf_data, short zone_index, short firing_position_index);
void user_hint_well_classify_point(user_hint_well *well, short point_index);
#endif

static long actor_endangering_player(bool must_be_attacking);
static void ai_flush_spatial_effects(void);

/* ---------- globals */

#ifdef TAG_BUILD
bool g_suppress_pathfinding_generation = false;
#else
extern bool const g_suppress_pathfinding_generation = false;
#endif
extern bool const g_xbox_enable_pathfinding_generation = true;

static s_ai_scratch_buffer g_ai_scratch_buffers[k_maximum_ai_scratch_buffers];
ai_player_state *g_ai_players;
ai_globals_type *ai_globals;
static bool g_havok_memory_was_initialized;
static bool g_ai_scratch_buffers_initialized;

static profile_section profile_section_ai_update = { "ai_update", NONE, true };
static profile_section profile_section_line_of_sight_primary_expand_target = { "game_ai_line_of_sight_primary_expand_target", NONE, true };
static profile_section profile_section_line_of_sight_primary_expand_source = { "game_ai_line_of_sight_primary_expand_source", NONE, true };
static profile_section profile_section_line_of_sight_primary = { "game_ai_line_of_sight_primary", NONE, true };
static profile_section profile_section_line_of_sight_early_out = { "game_ai_line_of_sight_early_out", NONE, true };
static profile_section profile_section_line_of_sight = { "game_ai_line_of_sight", NONE, true };
static profile_section profile_section_ai_handle_death = { "ai_handle_death", NONE, true };
static profile_section profile_section_ai_handle_damage = { "ai_handle_damage", NONE, true };
static profile_section profile_section_game_ai_unit_effects = { "game_ai_unit_effects", NONE, true };

/* ---------- code */

void ai_initialize(void)
{
	ai_globals = (ai_globals_type *)game_state_malloc("ai globals", NULL, sizeof(ai_globals_type));
	g_ai_players = (ai_player_state *)game_state_malloc("ai globals", NULL, sizeof(ai_player_state) * NUMBER_OF_AI_PLAYERS);

	match_assert(THIS_FILE, 207, ai_globals);
	match_assert(THIS_FILE, 208, g_ai_players);

	ai_globals_initialize();
	ai_debug_initialize();
	ai_profile_initialize();
	paths_initialize();
	actors_initialize();
	swarms_initialize();
	props_initialize();
	squads_initialize();
	orders_initialize();
	clumps_initialize();
	joint_behavior_initialize();
	event_handling_initialize();
	dynamic_firing_sets_initialize();
	cs_initialize();
	ai_script_initialize();
	ai_dialogue_initialize();
	mission_dialogue_initialize();
	actor_move_initialize();
	behaviors_initialize();
	flocks_initialize();
	gravemind_initialize();
}

void ai_dispose(void)
{
	ai_script_dispose();
	squads_dispose();
	clumps_dispose();
	joint_behavior_dispose();
	cs_dispose();
	props_dispose();
	actors_dispose();
	paths_dispose();
	ai_profile_dispose();
	ai_debug_dispose();
}

void ai_initialize_for_new_map(void)
{
	if (game_mode_get() == _game_mode_multiplayer)
	{
		ai_globals->ai_initialized_for_map = false;
	}
	else
	{
		ai_globals_initialize_for_new_map();
		ai_debug_initialize_for_new_map(0);
		ai_profile_initialize_for_new_map();
		paths_initialize_for_new_map();
		actors_initialize_for_new_map();
		swarms_initialize_for_new_map();
		props_initialize_for_new_map();
		zones_initialize_for_new_map();
		squads_initialize_for_new_map();
		orders_initialize_for_new_map();
		clumps_initialize_for_new_map();
		joint_behavior_initialize_for_new_map();
		dynamic_firing_sets_initialize_for_new_map();
		cs_initialize_for_new_map();
		ai_script_initialize_for_new_map();
		ai_dialogue_initialize_for_new_map();
		mission_dialogue_initialize_for_new_map();
		flocks_initialize_for_new_map();
		gravemind_initialize_for_new_map();
		ai_flush_spatial_effects();

		ai_globals->ai_initialized_for_map = true;

		ai_verify_tags();
	}
}

void ai_dispose_from_old_map(void)
{
	if (ai_globals->ai_initialized_for_map)
	{
		ai_script_dispose_from_old_map();
		squads_dispose_from_old_map();
		clumps_dispose_from_old_map();
		joint_behavior_dispose_from_old_map();
		cs_dispose_from_old_map();
		dynamic_firing_sets_dispose_from_old_map();
		props_dispose_from_old_map();
		actors_dispose_from_old_map();
		swarms_dispose_from_old_map();
		paths_dispose_from_old_map();
		ai_profile_dispose_from_old_map();
		ai_debug_dispose_from_old_map();
		ai_dialogue_dispose_from_old_map();
		flocks_dispose_from_old_map();

		ai_globals->ai_initialized_for_map = false;
	}
}

void ai_initialize_for_new_structure_bsp(void)
{
	if (ai_globals->ai_initialized_for_map)
	{
		{
			short bsp_index = global_structure_bsp_index_get();
			squad_iterator iterator;
			squad_datum *squad;

			squad_iterator_new(&iterator);
			while ((squad = squad_iterator_next(&iterator)) != NULL)
			{
				if (squad_runtime_within_structure_bsp(iterator.index))
				{
					squad_set_runtime_structure_bsp_reference_index(iterator.index, bsp_index);

					squad_actor_iterator actor_iterator;
					actor_datum *actor;
					squad_actor_iterator_new(&actor_iterator, iterator.index);
					while ((actor = squad_actor_iterator_next(&actor_iterator)) != NULL)
					{
						if (!actor_switch_bsp(actor_iterator.index))
						{
							actor->meta.target_squad_index = actor->meta.squad_index;
							squad_detach_actor(actor_iterator.index, false);
							squadless_attach_actor(actor_iterator.index);
						}
					}
				}
				else
				{
					squad_set_runtime_structure_bsp_reference_index(iterator.index, NONE);
				}
				if (TEST_FLAG(squad->flags, _squad_runtime_active_bit))
				{
					squad_force_deactivate(iterator.index);
				}
			}

			{
				long next_actor_index = ai_globals->first_squadless_actor_index;
				while (next_actor_index != NONE)
				{
					actor_datum *actor = actor_get(next_actor_index);
					long squadless_actor_index = next_actor_index;
					next_actor_index = actor->meta.next_actor_index;

					match_assert(THIS_FILE, 410, actor->meta.squadless);

					if (actor_runtime_within_structure_bsp(squadless_actor_index))
					{
						bool activated = actor_switch_bsp(squadless_actor_index);
						if (activated && actor->meta.target_squad_index != NONE &&
							squad_get_runtime_structure_bsp_reference_index(actor->meta.target_squad_index) == bsp_index)
						{
							squadless_detach_actor(squadless_actor_index);
							squad_attach_actor(squadless_actor_index, actor->meta.target_squad_index, true);
						}
					}
					actor_set_active(squadless_actor_index, false);
				}
			}

			{
				struct scenario *scenario = global_scenario_get();
				environment_objects_fix_runtime_references(scenario, bsp_index);
				ai_refresh_reference_frames();

				bool valid_pathfinding = true;
#ifdef TAG_BUILD
				ai_scenario_attach_structure_bsp(scenario, bsp_index, global_structure_bsp_get());

				if (shell_tool_type() == _shell_tool_command_line)
				{
					valid_pathfinding = false;
				}
				else
				{
					valid_pathfinding = pathfinding_data_valid(global_scenario_index, global_structure_bsp_index);
				}

				if (!valid_pathfinding && global_scenario_get()->ai_squads.count > 0 && !g_suppress_pathfinding_generation)
				{
					pathfinding_data_generate(global_scenario_index, global_structure_bsp_index);
					valid_pathfinding = true;
				}
#else
				valid_pathfinding = pathfinding_data_valid(global_scenario_index, global_structure_bsp_index);
#endif
				if (game_is_campaign() && !valid_pathfinding)
				{
					error(_error_silent, "################################################################");
					error(_error_silent, "############# ERROR: INVALID PATHFINDING DATA ##################");
					error(_error_silent, "################################################################");
				}
			}
		}

		flocks_initialize_for_new_structure_bsp();
#ifdef DEBUG
		ai_debug.path_start_valid = false;
		ai_debug.path_destination_valid = false;
#endif
	}
}

void ai_dispose_from_old_structure_bsp(void)
{
	if (ai_globals->ai_initialized_for_map)
	{
		flocks_dispose_from_old_structure_bsp();
	}
}

void ai_initialize_for_saved_game(long game_state_proc_flags)
{
	g_actor_firing_position_hash.set_functions(firing_position_ref_hash_function, firing_position_ref_hash_compare);
}

static void ai_globals_initialize(void)
{
	csmemset(ai_globals, 0, sizeof(ai_globals_type));
	ai_players_reset();
}

void ai_players_reset(void)
{
	for (short player_index = 0; player_index < NUMBER_OF_AI_PLAYERS; player_index++)
	{
		ai_player_state *ai_player = &g_ai_players[player_index];
		ai_player->player_index = NONE;
		ai_player->recent_vehicle_index = NONE;
		ai_player->recent_vehicle_ticks = 0;
	}
}

static void ai_globals_initialize_for_new_map(void)
{
	csmemset(ai_globals, 0, sizeof(ai_globals_type));

	ai_globals->ai_active = true;
	ai_globals->ai_has_control_data = true;
	ai_globals->first_squadless_actor_index = NONE;
	ai_globals->grenades_enabled = true;
	ai_globals->dialogue_enabled = true;
	ai_globals->last_squad_placed = NONE;
	ai_globals->last_player_shooting_time = NONE;
	csmemset(ai_globals->last_chatter_time, NONE, sizeof(ai_globals->last_chatter_time));
	csmemset(ai_globals->last_talk_time, NONE, sizeof(ai_globals->last_talk_time));
	csmemset(ai_globals->last_shout_time, NONE, sizeof(ai_globals->last_shout_time));

	ai_players_reset();

	c_data_iterator<player_datum> player_iterator;
	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		ai_player_state_create(player_iterator.get_index());
	}
}

void ai_player_state_create(long player_index)
{
	if (game_is_campaign())
	{
		bool created = false;
		long player_state_index;
		for (player_state_index = 0; player_state_index < NUMBER_OF_AI_PLAYERS; player_state_index++)
		{
			ai_player_state *player_state = &g_ai_players[player_state_index];
			match_assert(THIS_FILE, 628, player_state->player_index!=player_index);
			if (player_state->player_index == NONE && !created)
			{
				csmemset(player_state, 0, sizeof(ai_player_state));
				player_state->player_index = player_index;
				player_state->recent_vehicle_index = NONE;
				player_state->recent_seat_index = NONE;
				player_state->recent_vehicle_ticks = 0;
				created = true;
			}
		}

		match_vwarn(THIS_FILE, 642, created, "unable to create AI player state!");
	}
}

void ai_player_state_delete(long player_index)
{
	if (game_is_campaign())
	{
		bool found = false;
		for (long player_state_index = 0; player_state_index < NUMBER_OF_AI_PLAYERS; player_state_index++)
		{
			ai_player_state *player_state = &g_ai_players[player_state_index];
			if (player_state->player_index == player_index)
			{
				match_assert(THIS_FILE, 663, !found);
				player_state->player_index = NONE;
				found = true;
			}
		}

		match_assert(THIS_FILE, 670, found);
	}
}

short ai_player_index_get(long player_index)
{
	short result = NONE;
	long player_state_index;
	for (player_state_index = 0; player_state_index < NUMBER_OF_AI_PLAYERS; player_state_index++)
	{
		if (g_ai_players[player_state_index].player_index == player_index)
		{
			result = player_state_index;
			break;
		}
	}

	return result;
}

ai_player_state *ai_player_state_get(long player_index)
{
	ai_player_state *result = NULL;
	long player_state_index = ai_player_index_get(player_index);
	if (player_state_index != NONE)
	{
		result = &g_ai_players[player_state_index];
	}

#ifdef DEBUG
	if (game_in_progress() && game_is_campaign())
	{
		match_vassert(THIS_FILE, 709, result != NULL, "no AI player state found for player in campaign game!");
	}
#endif

	return result;
}

void ai_player_state_update(void)
{
	for (short player_state_index = 0; player_state_index < NUMBER_OF_AI_PLAYERS; player_state_index++)
	{
		ai_player_state *player_state = &g_ai_players[player_state_index];
		if (player_state->player_index != NONE)
		{
			player_datum *player = player_get(player_state->player_index);
			if (player->unit_index != NONE)
			{
				unit_datum *player_unit = unit_get(player->unit_index);
				if (player_state->recent_vehicle_ticks > 0 && player_state->recent_vehicle_index != NONE)
				{
					vehicle_datum *vehicle = vehicle_get(player_state->recent_vehicle_index);
					real distance = distance3d(&player_unit->object.bounding_sphere_center, &vehicle->object.bounding_sphere_center) - vehicle->object.bounding_sphere_radius;
					if (distance < 3.0f)
					{
					}
					else
					{
						player_state->recent_vehicle_ticks--;
						if (player_state->recent_vehicle_ticks <= 0)
						{
							player_state->recent_vehicle_index = NONE;
							player_state->recent_seat_index = NONE;
							player_state->recent_vehicle_ticks = 0;
						}
					}
				}
				else
				{
					player_state->recent_vehicle_ticks = 0;
				}

				if (player_unit->unit.parent_seat_index != NONE && object_get_type(player_unit->object.parent_object_index) == _object_type_vehicle)
				{
					vehicle_datum *vehicle = vehicle_get(player_unit->object.parent_object_index);
					real_vector3d forward;
					real_vector3d up;
					object_get_orientation(player_unit->object.parent_object_index, &forward, &up);
					if (vehicle->unit.motion_control_unit_index == player->unit_index)
					{
						if (vehicle->vehicle.on_ground_ticks > 0 &&
							player_state->last_vehicle_airborne_ticks > game_seconds_integer_to_ticks(1) &&
							up.k > 0.70710677f)
						{
							ai_dialogue_event(_dialogue_vehicle_woohoo, player->unit_index, NONE, NONE, NONE, NULL);
						}
						else if (up.k < 0.0f && !player_state->crazy_vehicle_vocalized)
						{
							player_state->crazy_vehicle_vocalized = ai_dialogue_event(_dialogue_vehicle_crazy, player->unit_index, NONE, NONE, NONE, NULL);
						}
					}
					player_state->last_vehicle_airborne_ticks = vehicle->vehicle.airborne_ticks;
				}
				else
				{
					player_state->last_vehicle_airborne_ticks = 0;
					player_state->crazy_vehicle_vocalized = false;
				}
			}
		}
	}
}

void ai_player_state_handle_deleted_object(long deleted_object_index)
{
	for (short player_state_index = 0; player_state_index < NUMBER_OF_AI_PLAYERS; player_state_index++)
	{
		ai_player_state *player_state = &g_ai_players[player_state_index];
		if (player_state->recent_vehicle_index == deleted_object_index)
		{
			player_state->recent_vehicle_index = NONE;
			player_state->recent_seat_index = NONE;
			player_state->recent_vehicle_ticks = 0;
		}
	}
}

void ai_place(long game_mode)
{
	if (game_is_predicted())
	{
		return;
	}

	if (game_mode == _game_mode_campaign || game_mode == _game_mode_multiplayer)
	{
		squads_create_for_new_map();
		clumps_create_for_new_map();
		flocks_create_for_new_map();
	}
}

void ai_update(void)
{
	bool execute_ai = ai_globals->ai_initialized_for_map && !ai_profile.disable_ai && !game_is_predicted();
	bool move_randomly = ai_profile.move_randomly;

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_ai);
	profile_enter(profile_section_ai_update);

	if (execute_ai)
	{
		ai_debug_update();
		ai_profile_update();
		if (move_randomly)
		{
			actors_move_randomly();
			ai_globals->ai_has_control_data = true;
		}
		else if (ai_globals->ai_active)
		{
			ai_player_state_update();
			ai_globals_update();
			squads_update();
			clumps_update();
			actors_update();
			ai_dialogue_queue_update();
			flocks_update();
			ai_globals->ai_has_control_data = true;
		}
		else if (ai_globals->ai_has_control_data)
		{
			actors_freeze();
			ai_globals->ai_has_control_data = false;
		}
	}

	profile_exit(profile_section_ai_update);
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_ai);
}

bool ai_globals_get_ai_active(void)
{
	match_assert(THIS_FILE, 902, ai_globals);
	return ai_globals->ai_active;
}

void ai_globals_set_ai_active(bool enable)
{
	match_assert(THIS_FILE, 909, ai_globals);
	ai_globals->ai_active = enable;
}

void ai_globals_grenades_enabled(bool enable)
{
	match_assert(THIS_FILE, 918, ai_globals);
	ai_globals->grenades_enabled = enable;
}

void ai_globals_dialogue_enable(bool enable)
{
	match_assert(THIS_FILE, 927, ai_globals);
	ai_globals->dialogue_enabled = enable;
}

bool ai_globals_dialogue_enabled(void)
{
	match_assert(THIS_FILE, 934, ai_globals);
	return ai_globals->dialogue_enabled && ai_globals->dialogue_suppression_ticks <= 0;
}

void ai_globals_dialogue_suppress(real time)
{
	short ticks = game_seconds_to_ticks_round(time);
	match_assert(THIS_FILE, 942, ai_globals);
	if (ticks > ai_globals->dialogue_suppression_ticks)
	{
		ai_globals->dialogue_suppression_ticks = ticks;
	}
}

static void ai_globals_update(void)
{
	if (ai_globals->dialogue_suppression_ticks > 0)
	{
		ai_globals->dialogue_suppression_ticks--;
	}
}

bool ai_adjust_damage(long owner_actor_index, s_damage_data *damage_data, real *damage)
{
	bool damage_modified = false;
	if (owner_actor_index != NONE)
	{
		actor_datum *actor = actor_get(owner_actor_index);
		if (TEST_FLAG(damage_data->flags, _damage_from_weapon_bit) && actor->control.burst_damage_modifier > 0.0f)
		{
			*damage *= actor->control.burst_damage_modifier;
			damage_modified = true;
		}
	}

	return damage_modified;
}

void ai_erase(long squad_index, bool immediate)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (squad_index != NONE)
		{
			squad_actor_iterator iterator;
			actor_datum *actor;
			squad_actor_iterator_new(&iterator, squad_index);
			while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
			{
				actor_erase(iterator.index, immediate);
			}
		}
		else
		{
			actor_iterator iterator;
			actor_datum *actor;
			actor_iterator_new(&iterator, false);
			while ((actor = actor_iterator_next(&iterator)) != NULL)
			{
				actor_erase(iterator.index, immediate);
			}
		}
	}
}

long ai_release_inactive_swarms(long garbage_collection_mode, byte *working_memory, long working_memory_size, bool *more_to_release, char *description, long description_length)
{
	long erased_swarm_count = 0;
	long erased_unit_count = 0;
	swarm_iterator iterator;
	swarm_datum *swarm;

	match_assert(THIS_FILE, 1025, description);
	match_assert(THIS_FILE, 1026, more_to_release);

	swarm_iterator_new(&iterator);
	while ((swarm = swarm_iterator_next(&iterator)) != NULL)
	{
		bool allow_release = true;
		if (swarm->actor_index != NONE)
		{
			actor_datum *actor = actor_get(swarm->actor_index);
			allow_release = !actor->meta.active && actor->meta.last_active_time != NONE;
		}

		if (allow_release)
		{
			erased_swarm_count++;
			erased_unit_count += swarm->member_count;
			if (swarm->actor_index != NONE)
			{
				actor_erase(swarm->actor_index, true);
			}
			else
			{
				swarm_delete(iterator.index);
			}
		}
	}

	csnzprintf(description, description_length, "%d swarms", erased_swarm_count);
	*more_to_release = false;

	return erased_unit_count;
}

void ai_find_inactive_squads(long garbage_collection_mode, byte *working_memory, long working_memory_size)
{
	match_assert(THIS_FILE, 1106, working_memory_size >= sizeof(struct potentially_releasable_storage));

	potentially_releasable_storage *storage = (potentially_releasable_storage *)working_memory;
	storage->count = 0;
	storage->released_count = 0;

	{
		squad_actor_iterator iterator;
		actor_datum *actor;
		squad_actor_iterator_new(&iterator, NONE);
		while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			if (storage->count >= NUMBEROF(storage->squads))
			{
				break;
			}

			if (!actor->meta.active && actor->meta.last_active_time != NONE)
			{
				storage->squads[storage->count].squadless_actor = true;
				storage->squads[storage->count].index = iterator.index;
				storage->squads[storage->count].deactivation_time = actor->meta.last_active_time;
				storage->count += 1;
			}
		}
	}

	{
		squad_iterator iterator;
		squad_datum *squad;
		squad_iterator_new(&iterator);
		while ((squad = squad_iterator_next(&iterator)) != NULL)
		{
			if (storage->count >= NUMBEROF(storage->squads))
			{
				break;
			}

			if (!TEST_FLAG(squad->flags, _squad_runtime_active_bit) && squad->current_count > 0 && squad->last_active_time != NONE)
			{
				storage->squads[storage->count].squadless_actor = false;
				storage->squads[storage->count].index = iterator.index;
				storage->squads[storage->count].deactivation_time = squad->last_active_time;
				storage->count += 1;
			}
		}
	}

	if (storage->count > 0)
	{
		qsort_elements(storage->squads, storage->count, sizeof(potentially_releasable_squad), compare_releasable_inactive_squads, NULL);
	}
}

static bool compare_releasable_inactive_squads(void const *p1, void const *p2, void const *compare_data)
{
	potentially_releasable_squad const *r1 = (potentially_releasable_squad const *)p1;
	potentially_releasable_squad const *r2 = (potentially_releasable_squad const *)p2;

	if (r1->deactivation_time > r2->deactivation_time)
	{
		return true;
	}
	if (r2->deactivation_time > r1->deactivation_time)
	{
		return false;
	}
	if (r1->squadless_actor < r2->squadless_actor)
	{
		return true;
	}
	return false;
}

long ai_release_inactive_squads(long garbage_collection_mode, byte *working_memory, long working_memory_size, bool *more_to_release, char *description, long description_length)
{
	potentially_releasable_storage *storage = (potentially_releasable_storage *)working_memory;
	long released_unit_count = 0;

	match_assert(THIS_FILE, 1176, more_to_release);
	match_assert(THIS_FILE, 1177, working_memory_size >= sizeof(struct potentially_releasable_storage));

	if (storage->released_count < storage->count)
	{
		potentially_releasable_squad *releasable_item = &storage->squads[storage->released_count];
		if (releasable_item->squadless_actor)
		{
			actor_datum *actor = actor_get(releasable_item->index);
			match_assert(THIS_FILE, 1189, description);
			csnzprintf(description, description_length, "squadless-actor %s", tag_name_strip_path(tag_get_name(actor->meta.character_definition_index)));
			released_unit_count++;
			actor_erase(releasable_item->index, true);
		}
		else
		{
			squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(releasable_item->index), squad_datum);
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(releasable_item->index), struct squad_definition);
			match_assert(THIS_FILE, 1203, description);
			csnzprintf(description, description_length, "squad %s", squad_definition->name);
			released_unit_count += squad->current_count;
			ai_erase(releasable_item->index, true);
		}

		storage->released_count += 1;
	}

	match_assert(THIS_FILE, 1214, more_to_release);
	*more_to_release = storage->released_count < storage->count;

	return released_unit_count;
}

bool ai_find_location(real_point3d const *position, struct location *location)
{
	real_point3d adjusted_position;
	point_from_line3d(position, global_up3d, 0.1f, &adjusted_position);
	scenario_location_from_point(location, &adjusted_position);
	return location->leaf_index != NONE;
}

bool ai_test_line_of_fire(long actor_index, long ignore_unit_index, real_point3d const *origin, real_vector3d const *vector, long *prop_index_reference)
{
	line_of_fire_pill pills[k_maximum_line_of_fire_pills];
	bool clear_line_of_fire = true;
	long intersected_prop = NONE;

	ai_profile.meters[_ai_meter_line_of_fire].current_count += 1;

	short pill_count = ai_find_line_of_fire_friend_pills(actor_index, k_maximum_line_of_fire_pills, pills);
	short pill_index;
	for (pill_index = 0; pill_index < pill_count; pill_index++)
	{
		bool intersected = false;
		if (pills[pill_index].object_index == ignore_unit_index)
		{
			continue;
		}

		if (pills[pill_index].sphere)
		{
			/* the cast and its parentheses are needed for the match */
			intersected = fast_vector_intersects_sphere(origin, vector, &pills[pill_index].point, (real)(pills[pill_index].radius));
		}
		else
		{
			intersected = vector_intersects_pill3d(origin, vector, &pills[pill_index].point, &pills[pill_index].axis, pills[pill_index].radius);
		}

		if (intersected)
		{
			clear_line_of_fire = false;
			intersected_prop = pills[pill_index].prop_ref_index;
#ifdef DEBUG
			pills[pill_index].hit = true;
#endif
			break;
		}
	}

#ifdef DEBUG
	if (ai_debug.render_lineoffire)
	{
		ai_debug_lineoffire_new((real_point3d *)origin, (real_vector3d *)vector);
		for (pill_index = 0; pill_index < pill_count; pill_index++)
		{
			ai_debug_lineoffire_addpill(&pills[pill_index].point, &pills[pill_index].axis, pills[pill_index].radius, pills[pill_index].hit);
		}
		ai_debug_lineoffire_success(clear_line_of_fire);
	}
#endif

	if (prop_index_reference != NULL)
	{
		*prop_index_reference = intersected_prop;
	}

	return clear_line_of_fire;
}

static short ai_find_line_of_fire_friend_pills(long actor_index, short max_pill_count, line_of_fire_pill *pills)
{
	actor_datum *actor = actor_get(actor_index);
	short pill_count = 0;

	if (actor->meta.clump_index != NONE)
	{
		clump_actor_iterator iterator;
		actor_datum *friend_actor;
		clump_actor_iterator_new(&iterator, actor->meta.clump_index);
		while ((friend_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (iterator.index != actor_index &&
				pill_count < max_pill_count &&
				friend_actor->meta.unit_index != NONE &&
				friend_actor->input.root_vehicle_index == NONE &&
				object_get_type(friend_actor->meta.unit_index) == _object_type_biped)
			{
				ai_generate_line_of_fire_pill(friend_actor->meta.unit_index, NONE, &pills[pill_count++]);
			}
		}
	}

	{
		actor_prop_ref_iterator prop_iterator;
		prop_ref_datum *pref;
		actor_prop_ref_iterator_new(&prop_iterator, actor_index);
		while ((pref = actor_prop_ref_iterator_next(&prop_iterator)) != NULL)
		{
			prop_state *state = prop_state_get(pref);
			if (!prop_get(pref->prop_index)->enemy &&
				!state->dead &&
				pref->status == _prop_status_acknowledged &&
				state->vehicle_index == NONE)
			{
				object_datum *object = object_get(pref->object_index);
				if ((FLAG(object->object.object_identifier.get_type()) & _object_mask_biped) != 0 &&
					pill_count < max_pill_count)
				{
					ai_generate_line_of_fire_pill(pref->object_index, prop_iterator.index, &pills[pill_count++]);
				}
			}
		}
	}

	if (!game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
	{
		c_data_iterator<player_datum> iterator;
		iterator.begin(player_data);
		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();
			if (player->unit_index != NONE && object_get_type(player->unit_index) == _object_type_biped)
			{
				unit_datum *player_unit = unit_get(player->unit_index);
				if (player_unit->object.parent_object_index != NONE &&
					ai_get_root_vehicle(player_unit->object.parent_object_index) == actor->input.root_vehicle_index)
				{
				}
				else
				{
					long pref_index = prop_ref_get_by_object_index(actor_index, player->unit_index, false);
					ai_generate_line_of_fire_pill(player->unit_index, pref_index, &pills[pill_count++]);
				}
			}
		}
	}

	return pill_count;
}

static void ai_generate_line_of_fire_pill(long unit_index, long prop_index, line_of_fire_pill *pill)
{
	real biped_height;
	real biped_width;
	biped_get_physics_pill(unit_index, &pill->point, &biped_height, &biped_width);
	pill->sphere = (biped_height == 0.0f);
	set_real_vector3d(&pill->axis, 0.0f, 0.0f, biped_height);
	pill->radius = biped_width + 0.15f;
	pill->prop_ref_index = prop_index;
	pill->object_index = unit_index;
#ifdef DEBUG
	pill->hit = false;
#endif
}

short ai_test_line_of_sight(
	real_point3d const *p0,
	short p0_cluster_index,
	real_point3d const *p1,
	short p1_cluster_index,
	short mode,
	bool ignore_breakable_surfaces,
	long ignore_object_index,
	bool ignore_vehicles,
	bool allow_early_out,
	long *blocking_object_index_reference)
{
	bool occluded = false;
	long blocking_object_index = NONE;
	short result;
	bool clear_line_of_sight;
	real collision_t;
	real fog_density;

	if (blocking_object_index_reference != NULL)
	{
		*blocking_object_index_reference = NONE;
	}

#ifdef DEBUG
	if (ai_debug.render_lineofsight)
	{
		ai_debug_lineofsight(p0, p0_cluster_index, p1, p1_cluster_index);
	}
#endif

	if (ignore_object_index != NONE && ignore_object_index != object_get_root_object(ignore_object_index))
	{
		error(_error_silent, "WARNING: ai_test_line_of_sight ignoring non-root object '%s' (this is probably a bug, tell damian)", object_describe(ignore_object_index));
	}

	profile_enter(profile_section_line_of_sight);

	if (global_collision_log_enable)
	{
		match_assert(THIS_FILE, 1453, global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
		global_current_collision_users[global_current_collision_user_depth] = _collision_user_ai_lineofsight;
		global_current_collision_user_depth++;
	}

	ai_profile.meters[_ai_meter_line_of_sight].current_count += 1;

	if (p0_cluster_index != NONE && p1_cluster_index != NONE && !scenario_test_pvs(p0_cluster_index, p1_cluster_index))
	{
		result = _ai_line_of_sight_obstructed;
		occluded = true;
		clear_line_of_sight = false;
		collision_t = 0.0f;
	}
	else
	{
		collision_result collision;
		unsigned long collision_test_flags = allow_early_out ? k_perception_early_out_collision_flags : k_perception_collision_flags;
		if (ai_behavior_modification_allowed() && ai_debug.fast_los)
		{
			collision_test_flags &= ~(FLAG(_collision_test_objects_bit) | _collision_test_objects_all_types_flags);
		}
		if (ignore_breakable_surfaces)
		{
			collision_test_flags |= FLAG(_collision_test_ignore_breakable_surfaces_bit);
		}
		if (ignore_vehicles)
		{
			collision_test_flags &= ~FLAG(_collision_test_objects_vehicles_bit);
		}

		if (allow_early_out)
		{
			profile_enter(profile_section_line_of_sight_early_out);
			profile_exit(profile_section_line_of_sight_early_out);
		}

		ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
		profile_enter(profile_section_line_of_sight_primary);
		if (!collision_test_line(collision_test_flags, p0, p1, ignore_object_index, NONE, &collision))
		{
			clear_line_of_sight = true;
		}
		else
		{
			clear_line_of_sight = false;
			collision_t = collision.t;
			blocking_object_index = collision.object_index;
		}
		profile_exit(profile_section_line_of_sight_primary);

		fog_density = scenario_get_fog_at_point(&collision.start_location, p0, &collision.point);
		if (fog_density > 0.8f)
		{
			collision_t = 0.5f;
			clear_line_of_sight = false;
		}
		else if (fog_density > 0.6f)
		{
			occluded = true;
		}
		else if (mode == _ai_line_of_sight_normal)
		{
		}
		else
		{
			real_vector3d perpendicular;
			set_real_vector3d(&perpendicular, p0->y - p1->y, p1->x - p0->x, 0.0f);
			if (normalize3d(&perpendicular) == 0.0f)
			{
				perpendicular = *global_forward3d;
			}
			collision_test_flags |= FLAG(_collision_test_allow_early_out_bit);

			if (mode == _ai_line_of_sight_expand_source)
			{
				profile_enter(profile_section_line_of_sight_primary_expand_source);
				real_point3d p0a;
				real_point3d p0b;
				point_from_line3d(p0, &perpendicular, 0.25f, &p0a);
				point_from_line3d(p0, &perpendicular, -0.25f, &p0b);

				if (clear_line_of_sight)
				{
					ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
					occluded = collision_test_line(collision_test_flags, &p0a, p1, ignore_object_index, NONE, &collision);
					if (!occluded)
					{
						ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
						occluded = collision_test_line(collision_test_flags, &p0b, p1, ignore_object_index, NONE, &collision);
					}
					if (occluded)
					{
						blocking_object_index = collision.object_index;
						collision_t = collision.t;
					}
				}
				else
				{
					ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
					occluded = !collision_test_line(collision_test_flags, &p0a, p1, ignore_object_index, NONE, &collision);
					if (!occluded)
					{
						ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
						occluded = !collision_test_line(collision_test_flags, &p0b, p1, ignore_object_index, NONE, &collision);
					}
				}
				profile_exit(profile_section_line_of_sight_primary_expand_source);
			}
			else
			{
				profile_enter(profile_section_line_of_sight_primary_expand_target);
				if (clear_line_of_sight)
				{
					real_point3d p1a;
					real_point3d p1b;
					real_point3d p1c;
					point_from_line3d(p1, &perpendicular, 0.1f, &p1a);
					point_from_line3d(p1, &perpendicular, -0.1f, &p1b);
					point_from_line3d(p1, global_down3d, 0.1f, &p1c);

					ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
					occluded = collision_test_line(collision_test_flags, &p1a, p0, ignore_object_index, NONE, &collision);
					if (!occluded)
					{
						ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
						occluded = collision_test_line(collision_test_flags, &p1b, p0, ignore_object_index, NONE, &collision);
						if (!occluded)
						{
							ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
							occluded = collision_test_line(collision_test_flags, &p1c, p0, ignore_object_index, NONE, &collision);
						}
					}
					if (occluded)
					{
						blocking_object_index = collision.object_index;
						collision_t = collision.t;
					}
				}
				profile_exit(profile_section_line_of_sight_primary_expand_target);
			}
		}

		if (occluded)
		{
			result = _ai_line_of_sight_occluded;
		}
		else if (clear_line_of_sight)
		{
			result = _ai_line_of_sight_clear;
		}
		else
		{
			real total_distance = distance3d(p0, p1);
			if (total_distance < 1.0f)
			{
				result = _ai_line_of_sight_obstructed;
			}
			else if (collision_t * total_distance < 1.0f)
			{
				result = _ai_line_of_sight_from_cover;
			}
			else if (allow_early_out)
			{
				result = _ai_line_of_sight_obstructed;
			}
			else if ((1.0f - collision_t) * total_distance < 4.0f)
			{
				result = _ai_line_of_sight_to_cover;
			}
			else
			{
				result = _ai_line_of_sight_obstructed;
			}
		}
	}

	if (blocking_object_index_reference != NULL && !allow_early_out && result >= _ai_line_of_sight_occluded)
	{
		real total_distance = distance3d(p0, p1);
		if ((1.0f - collision_t) * total_distance < 4.0f)
		{
			*blocking_object_index_reference = blocking_object_index;
		}
	}

	if (global_collision_log_enable)
	{
		match_assert(THIS_FILE, 1664, global_current_collision_user_depth > 1);
		global_current_collision_user_depth--;
	}

	profile_exit(profile_section_line_of_sight);

	return result;
}

bool ai_test_ballistic_line_of_fire(
	long actor_index,
	real_point3d const *origin,
	real arc_time,
	real_vector3d const *arc_initial_velocity,
	real arc_acceleration,
	long ignore_object_index,
	bool ignore_vehicles)
{
	line_of_fire_pill friend_pills[k_maximum_line_of_fire_pills];
	bool clear_line_of_fire = true;
	short friend_pill_count = 0;

	if (ignore_object_index != NONE && ignore_object_index != object_get_root_object(ignore_object_index))
	{
		error(_error_silent, "WARNING: ai_test_ballistic_line_of_fire ignoring non-root object '%s' (this is probably a bug, tell damian)", object_describe(ignore_object_index));
	}

	if (global_collision_log_enable)
	{
		match_assert(THIS_FILE, 1697, global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
		global_current_collision_users[global_current_collision_user_depth] = _collision_user_ai_lineoffire;
		global_current_collision_user_depth++;
	}

	friend_pill_count = ai_find_line_of_fire_friend_pills(actor_index, k_maximum_line_of_fire_pills, friend_pills);

#ifdef DEBUG
	if (!ai_debug.ballistic_lineoffire_freeze)
	{
		ai_debug.ballistic_valid = true;
		ai_debug.ballistic_origin = *origin;
		ai_debug.ballistic_initial_velocity = *arc_initial_velocity;
		ai_debug.ballistic_numpoints = 0;
		ai_debug.ballistic_numpills = MIN(friend_pill_count, MAXIMUM_BALLISTIC_PILLS);
		for (short pill_index = 0; pill_index < ai_debug.ballistic_numpills; pill_index++)
		{
			ai_debug.ballistic_pillbase[pill_index] = friend_pills[pill_index].point;
			ai_debug.ballistic_pilldirectedheight[pill_index] = friend_pills[pill_index].axis;
			ai_debug.ballistic_pillwidth[pill_index] = friend_pills[pill_index].radius;
		}
	}
#endif

	{
		unsigned long collision_test_flags = k_perception_early_out_collision_flags;
		if (ignore_vehicles)
		{
			collision_test_flags &= ~FLAG(_collision_test_objects_vehicles_bit);
		}

		arc_time *= 0.9f;
		real current_t = 0.0f;
		real_point3d current_point = *origin;
		real_vector3d current_velocity = *arc_initial_velocity;
		real end_t = MIN(0.2f, arc_time);
		real_point3d end_point;

		do
		{
#ifdef DEBUG
			if (!ai_debug.ballistic_lineoffire_freeze && ai_debug.ballistic_numpoints < MAXIMUM_BALLISTIC_POINTS)
			{
				ai_debug.ballistic_points[ai_debug.ballistic_numpoints] = current_point;
				ai_debug.ballistic_numpoints++;
			}
#endif

			real dt = end_t - current_t;
			point_from_line3d(&current_point, &current_velocity, dt, &end_point);
			end_point.z += arc_acceleration * 0.5f * SQR(end_t - current_t);

			collision_result collision;
			clear_line_of_fire = !collision_test_line(collision_test_flags, &current_point, &end_point, ignore_object_index, NONE, &collision);
			if (clear_line_of_fire)
			{
				real_vector3d current_delta;
				vector_from_points3d(&current_point, &end_point, &current_delta);
				for (short pill_index = 0; pill_index < friend_pill_count; pill_index++)
				{
					if (vector_intersects_pill3d(&current_point, &current_delta, &friend_pills[pill_index].point, &friend_pills[pill_index].axis, friend_pills[pill_index].radius))
					{
						clear_line_of_fire = false;
						break;
					}
				}

				if (clear_line_of_fire)
				{
					current_velocity.k += (end_t - current_t) * arc_acceleration;
					current_t = end_t;
					current_point = end_point;
					end_t += 0.2f;
					end_t = MIN(end_t, arc_time);
				}
			}
		} while (clear_line_of_fire && current_t < arc_time);

#ifdef DEBUG
		if (!ai_debug.ballistic_lineoffire_freeze && ai_debug.ballistic_numpoints < MAXIMUM_BALLISTIC_POINTS)
		{
			ai_debug.ballistic_points[ai_debug.ballistic_numpoints] = end_point;
			ai_debug.ballistic_numpoints++;
		}
		if (!ai_debug.ballistic_lineoffire_freeze)
		{
			ai_debug.ballistic_success = clear_line_of_fire;
		}
#endif
	}

	if (global_collision_log_enable)
	{
		match_assert(THIS_FILE, 1808, global_current_collision_user_depth > 1);
		global_current_collision_user_depth--;
	}

	return clear_line_of_fire;
}

bool ai_try_vehicle_eviction(long actor_index, long requesting_unit_index, bool actually_evict)
{
	actor_datum *actor = actor_get(actor_index);
	bool eviction = false;

	if (requesting_unit_index != NONE)
	{
		unit_datum *requesting_unit = unit_get(requesting_unit_index);
		if (requesting_unit->unit.player_index != NONE && !game_team_is_enemy(requesting_unit->unit.team_index, actor->meta.team_index))
		{
			eviction = true;
			if (actually_evict)
			{
				actor_stimulus_vehicle_eviction(actor_index, requesting_unit->unit.player_index);
			}
		}
	}

	return eviction;
}

long ai_get_unit_responsible_for_damage(long damage_owner_object_index, bool responsible_for_weapon_fire)
{
	long responsible_unit_index = NONE;

	if (damage_owner_object_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(damage_owner_object_index);
		if (unit != NULL)
		{
			if (responsible_for_weapon_fire && unit->unit.weapon_control_unit_index != NONE)
			{
				responsible_unit_index = unit->unit.weapon_control_unit_index;
			}
			else if (unit->unit.motion_control_unit_index != NONE)
			{
				responsible_unit_index = unit->unit.motion_control_unit_index;
			}
			else
			{
				responsible_unit_index = damage_owner_object_index;
			}
		}

		if (responsible_unit_index != NONE && ai_behavior_modification_allowed() && ai_debug.ignore_player)
		{
			unit_datum *responsible_unit = unit_get(responsible_unit_index);
			if (responsible_unit->unit.player_index != NONE)
			{
				responsible_unit_index = NONE;
			}
		}
	}

	return responsible_unit_index;
}

void ai_handle_death(long unit_index, long damage_owner_object_index, short damage_category, real damage_fraction)
{
	profile_enter(profile_section_ai_handle_death);

	if (ai_globals->ai_initialized_for_map)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.actor_index != NONE || unit->unit.player_index != NONE)
		{
			long killer_unit_index = ai_get_unit_responsible_for_damage(damage_owner_object_index, damage_category != _damage_category_vehicle);
			bool has_information = false;
			ai_information_data allegiance_information;

			if (unit->unit.actor_index != NONE && killer_unit_index != NONE)
			{
				unit_datum *killer = unit_get(killer_unit_index);
				if (killer && killer->unit.player_index != NONE)
				{
					actor_datum *actor = actor_get(unit->unit.actor_index);
					if (!game_team_is_ally(_campaign_team_player, actor->meta.team_index))
					{
						bool berserking_brute = false;
						if (actor->meta.type == _actor_brute)
						{
							berserking_brute = actor->state.berserk ? true : false;
						}
						s_achievement_event_enemy_killed event;
						event.type = _achievement_event_enemy_killed;
						event.unit_index = unit_index;
						event.damage_category = damage_category;
						event.berserking_brute = berserking_brute;
						achievement_manager::get()->handle_event(&event);
					}
				}
			}

			if (unit->unit.actor_index != NONE && killer_unit_index != NONE)
			{
				actor_datum *victim_actor = actor_get(unit->unit.actor_index);
				unit_datum *killer_unit = unit_get(killer_unit_index);
				if (unit->unit.team_index != killer_unit->unit.team_index && game_team_is_ally(unit->unit.team_index, killer_unit->unit.team_index))
				{
					bool betrayal = false;
					bool report = true;
					if (victim_actor->meta.clump_index != NONE)
					{
						clump_datum *clump = clump_get(victim_actor->meta.clump_index);
						betrayal = clump->behavior_state < _clump_state_attacking;
					}

					switch (damage_category)
					{
					case _damage_category_highexplosive:
					case _damage_category_vehicle:
						if (!betrayal)
						{
							report = false;
						}
						break;
					case _damage_category_grenade:
						if (!betrayal)
						{
							report = false;
						}
						betrayal = false;
						break;
					}

					if (report)
					{
						allegiance_information.information_type = _ai_information_allegiance;
						allegiance_information.pref_index = NONE;
						allegiance_information.allegiance.team1_index = killer_unit->unit.team_index;
						allegiance_information.allegiance.team2_index = unit->unit.team_index;
						allegiance_information.allegiance.type = betrayal ? _allegiance_incident_betrayal : _allegiance_incident_accident;
						has_information = true;
					}
				}
			}

			ai_dialogue_queue_handle_unit_death(unit_index);
			if (unit->unit.player_index != NONE)
			{
				ai_dialogue_queue_obsess(unit_index);
			}

			ai_dialogue_event(_dialogue_death, unit_index, killer_unit_index, NONE, damage_category, has_information ? &allegiance_information : NULL);

			if (unit->unit.actor_index != NONE)
			{
				ai_information_data scream_information = { _ai_information_death_scream, NONE };
				actor_datum *victim_actor = actor_get(unit->unit.actor_index);
				ai_sound_data sound;
				sound.type = _sound_type_speech;
				sound.volume = _ai_sound_volume_medium;
				sound.comm = scream_information;
				handle_sound(unit->unit.actor_index, unit_index, _recipients_clump, true, &sound);

				if (victim_actor->meta.clump_index != NONE)
				{
					long prop_index = clump_get_clump_prop(victim_actor->meta.clump_index, killer_unit_index);
					if (prop_index != NONE)
					{
						prop_datum *cprop = prop_get(prop_index);
						cprop->damage_inflicted += MIN(damage_fraction, 1.0f);
					}
				}
			}
		}
	}

	profile_exit(profile_section_ai_handle_death);
}

bool ai_handle_killing_spree(long unit_index, short killing_spree_count)
{
	bool communicated = false;

	if (ai_globals->ai_initialized_for_map)
	{
		unit_datum *unit = unit_get(unit_index);
		short threshold = unit->unit.player_index != NONE ? 5 : 3;

#ifdef DEBUG
		if (ai_debug.print_killing_sprees)
		{
			char unitbuf[512];
			if (unit->unit.player_index == NONE)
			{
				ai_describe_actor(unit->unit.actor_index, unit_index, true, unitbuf, sizeof(unitbuf));
			}
			else
			{
				csnzprintf(unitbuf, sizeof(unitbuf), "player%d", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index));
			}
			console_printf("%s killing spree: %d", unitbuf, killing_spree_count);
		}
#endif

		if (killing_spree_count >= threshold)
		{
			communicated = true;
		}
	}

	return communicated;
}

void ai_handle_allegiance_status_changed(short team1_index, short team2_index, bool broken, bool permanently_broken)
{
	if (ai_globals->ai_initialized_for_map)
	{
#ifdef DEBUG
		if (ai_debug.print_allegiance)
		{
			if (team1_index >= 0 && team2_index >= 0 && team1_index < NUMBEROF(global_campaign_team_names) && team2_index < NUMBEROF(global_campaign_team_names))
			{
				console_printf(
					"allegiance between teams %s and %s %s%s",
					global_campaign_team_names[team1_index],
					global_campaign_team_names[team2_index],
					broken ? "broken" : "reformed",
					permanently_broken ? " permanently" : "");
			}
			else
			{
				console_printf("problem with team1_index or team2_index in ai_handle_allegiance_status_changed");
			}
		}
#endif

		clump_iterator iterator;
		clump_datum *clump;
		clump_iterator_new(&iterator);
		while ((clump = clump_iterator_next(&iterator)) != NULL)
		{
			short other_team_index = NONE;
			if (clump->team_index == team1_index)
			{
				other_team_index = team2_index;
			}
			else if (clump->team_index == team2_index)
			{
				other_team_index = team1_index;
			}

			if (other_team_index != NONE)
			{
				clump_prop_iterator prop_iterator;
				prop_datum *cprop;
				clump_prop_iterator_new(&prop_iterator, iterator.index);
				while ((cprop = clump_prop_iterator_next(&prop_iterator)) != NULL)
				{
					if (cprop->team_index == other_team_index)
					{
						if (!permanently_broken)
						{
							cprop->ally = true;
						}
						cprop->enemy = broken;
						cprop->ally_status_changed = true;

						if (!broken && !permanently_broken)
						{
							ai_dialogue_event(_dialogue_forgive, cprop->object_index, NONE, NONE, NONE, NULL);
						}

						if (cprop->enemy)
						{
							clump_prop_ref_iterator pref_iterator;
							prop_ref_datum *pref;
							clump_prop_ref_iterator_new(&pref_iterator, prop_iterator.index);
							while ((pref = clump_prop_ref_iterator_next(&pref_iterator)) != NULL)
							{
								prop_view *view = prop_view_get(pref);
								if (view != NULL && cprop->enemy)
								{
									view->target_weight = actor_compute_prop_target_weight(pref->actor_index, pref_iterator.index);
								}
							}
						}
					}
				}
			}
		}
	}
}

void ai_update_team_status(void)
{
	actor_iterator iterator;
	actor_datum *actor;
	actor_iterator_new(&iterator, true);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		actor_prop_ref_iterator pref_iterator;
		prop_ref_datum *pref;
		actor_prop_ref_iterator_new(&pref_iterator, iterator.index);
		while ((pref = actor_prop_ref_iterator_next(&pref_iterator)) != NULL)
		{
			unit_datum *prop_unit = unit_get(pref->object_index);
			prop_datum *cprop = prop_get(pref->prop_index);
			prop_view *view = prop_view_get(pref);

			cprop->team_index = prop_unit->unit.team_index;
			cprop->enemy = game_team_is_enemy(actor->meta.team_index, cprop->team_index);
			cprop->ally = game_team_is_ally(actor->meta.team_index, cprop->team_index);

			if (view != NULL)
			{
				view->target_weight = actor_compute_prop_target_weight(iterator.index, pref_iterator.index);
			}
		}
	}
}

bool ai_get_active_clusters(unsigned long *activation_bitvector, short cluster_count)
{
	csmemset(activation_bitvector, 0, BIT_VECTOR_SIZE_IN_LONGS(cluster_count) * sizeof(unsigned long));

	if (ai_globals->ai_initialized_for_map)
	{
		actor_iterator iterator;
		actor_datum *actor;
		actor_iterator_new(&iterator, true);
		while ((actor = actor_iterator_next(&iterator)) != NULL)
		{
			match_assert(THIS_FILE, 2266, actor->meta.active);

			short cluster_index = actor->input.position.body_location.cluster_index;
			if (cluster_index >= 0 && cluster_index < cluster_count)
			{
				match_assert(THIS_FILE, 2270, activation_bitvector);
				BIT_VECTOR_SET_FLAG(activation_bitvector, actor->input.position.body_location.cluster_index, true);
			}
		}
	}

	return true;
}

void ai_handle_bump(long biped_index, long object_index, real_vector3d const *old_velocity)
{
	if (ai_globals->ai_initialized_for_map)
	{
		long bumped_unit_index = ai_get_unit_responsible_for_damage(object_index, false);
		if (bumped_unit_index != NONE)
		{
			unit_datum *bump_unit = unit_get(bumped_unit_index);
			biped_datum *biped = biped_get(biped_index);
			if (biped->unit.actor_index != NONE)
			{
				actor_handle_bump(biped->unit.actor_index, bumped_unit_index);
			}
			if (bumped_unit_index != NONE && bump_unit->unit.actor_index != NONE)
			{
				actor_handle_bump(bump_unit->unit.actor_index, biped_index);
			}
		}
	}
}

void ai_handle_damage(long unit_index, long damage_owner_object_index, short damage_category, real fraction, real_vector3d const *damage_velocity, bool delayed)
{
	profile_enter(profile_section_ai_handle_damage);

	if (ai_globals->ai_initialized_for_map && fraction >= 0.0f)
	{
		long shooter_unit_index = ai_get_unit_responsible_for_damage(damage_owner_object_index, damage_category != _damage_category_vehicle);
		unit_datum *shooter_unit = (shooter_unit_index == NONE) ? NULL : unit_get(shooter_unit_index);
		unit_datum *unit = unit_get(unit_index);

		if (shooter_unit != NULL && shooter_unit->unit.actor_index != NONE)
		{
			long pref_index = prop_ref_get_acknowledged_by_object_index(shooter_unit->unit.actor_index, unit_index);
			if (pref_index != NONE)
			{
				prop_ref_datum *pref = prop_ref_get(pref_index);
				prop_view *view = prop_view_get(pref);
				prop_datum *cprop = prop_get(pref->prop_index);
				if (view != NULL)
				{
					view->awareness_of_me += 0.2f;
				}
				cprop->damage_sustained += fraction;
			}

			if (shooter_unit->unit.player_index != NONE &&
				unit->unit.parent_seat_index != NONE &&
				!game_team_is_enemy(shooter_unit->unit.team_index, unit->unit.team_index))
			{
				ai_player_state *player_state = ai_player_state_get(shooter_unit->unit.player_index);
				if (player_state != NULL)
				{
					player_state->last_friendly_vehicle_shoot_time = game_time_get();
					player_state->last_friendly_vehicle_shoot_index = object_get_root_object(unit->object.parent_object_index);
				}
			}
		}

		if (unit->unit.actor_index != NONE)
		{
			if (!delayed && damage_category != _damage_category_falling && unit->unit.actor_index != NONE)
			{
				actor_handle_damage(unit->unit.actor_index, damage_category, shooter_unit_index, fraction, damage_velocity);
			}
			if (shooter_unit != NULL)
			{
				game_allegiance_provoke(shooter_unit->unit.team_index, unit->unit.team_index);
			}
		}
	}

	profile_exit(profile_section_ai_handle_damage);
}

void ai_handle_stun(long unit_index, real stun, real_vector3d const *damage_velocity)
{
	if (ai_globals->ai_initialized_for_map)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.actor_index != NONE)
		{
			actor_handle_stun(unit->unit.actor_index, stun, damage_velocity);
		}
	}
}

void ai_handle_projectile_attach(long actor_index, long projectile_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_handle_projectile_attach(actor_index, projectile_index);
	}
}

real ai_danger_level(short danger_level)
{
	real result = 0.0f;
	s_game_globals *game_globals = scenario_get_game_globals();
	if (game_globals != NULL && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		switch (danger_level)
		{
		case _danger_none:
			break;
		case _danger_broadly_facing:
			result = sglobals->danger_broadly_facing;
			break;
		case _danger_shooting_near:
			result = sglobals->danger_shooting_near;
			break;
		case _danger_shooting_at:
			result = sglobals->danger_shooting_at;
			break;
		case _danger_extremely_close:
			result = sglobals->danger_extremely_close;
			break;
		case _danger_shield_damage:
			result = sglobals->danger_shield_damage;
			break;
		case _danger_shield_extended_damage:
			result = sglobals->danger_shield_extended_damage;
			break;
		case _danger_body_damage:
			result = sglobals->danger_body_damage;
			break;
		case _danger_body_extended_damage:
			result = sglobals->danger_body_extended_damage;
			break;
		default:
			match_vwarn(THIS_FILE, 2455, false, "AI WARNING Invalid danger level (tell damian)");
			break;
		}
	}

	return result;
}

real ai_chance_this_tick(real chance_per_second)
{
	chance_per_second = PIN(chance_per_second, 0.0f, 1.0f);
	return 1.0f - pow(1.0f - chance_per_second, game_tick_length());
}

void ai_create_mounted_weapons_for_unit(long unit_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (ai_globals->mounted_weapon_unit_count < MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS)
		{
			ai_globals->mounted_weapon_unit_indices[ai_globals->mounted_weapon_unit_count] = unit_index;
			ai_globals->mounted_weapon_unit_count++;
		}
		else
		{
			unit_datum *unit = unit_get(unit_index);
			error(_error_silent, "WARNING: cannot create mounted weapons for %s, exceeded MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS", tag_name_strip_path(tag_get_name(unit->definition_index)));
		}
	}
}

void ai_handle_deleted_object(long deleted_object_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		object_datum *object = object_get(deleted_object_index);
		short type = (short)object->object.object_identifier.get_type();
		if ((FLAG(type) & (_object_mask_unit | _object_mask_creature)) != 0 || object->object.ai_flags.test(_object_ai_perceived_bit))
		{
			clump_handle_deleted_object(deleted_object_index);

			if ((FLAG(type) & _object_mask_unit) != 0)
			{
				unit_datum *unit = unit_get(deleted_object_index);
				if (unit->unit.simulation_actor_index != NONE)
				{
					simulation_action_actor_died(deleted_object_index);
					match_assert(THIS_FILE, 2518, unit->unit.simulation_actor_index==NONE);
				}
				if (unit->unit.actor_index != NONE)
				{
					actor_delete(unit->unit.actor_index, false);
				}

				if (unit->object.object_identifier.get_type() == _object_type_vehicle)
				{
					vehicle_datum *vehicle = (vehicle_datum *)unit;
					if (vehicle->vehicle.squad_index != NONE)
					{
						squad_remove_vehicle(vehicle->vehicle.squad_index, deleted_object_index);
					}
				}

				{
					c_data_iterator<tracking_datum> diterator;
					diterator.begin(tracking_data);
					while (diterator.next())
					{
						tracking_datum *track = diterator.get_datum();
						if (track->state.vehicle_index == deleted_object_index)
						{
							track->state.vehicle_index = NONE;
							track->state.dangerous_vehicle_driver = false;
							track->state.vehicle_gunner = false;
						}
					}
				}

				for (short index = 0; index < ai_globals->mounted_weapon_unit_count; index++)
				{
					if (ai_globals->mounted_weapon_unit_indices[index] == deleted_object_index)
					{
						ai_globals->mounted_weapon_unit_count -= 1;
						if (ai_globals->mounted_weapon_unit_count > 0)
						{
							ai_globals->mounted_weapon_unit_indices[index] = ai_globals->mounted_weapon_unit_indices[ai_globals->mounted_weapon_unit_count];
						}
					}
				}

				squads_handle_deleted_unit(deleted_object_index);
			}
			else if (type == _object_type_creature)
			{
				ai_handle_creature_delete(deleted_object_index);
			}

			ai_dialogue_queue_handle_object_deleted(deleted_object_index);
		}

		if ((FLAG(type) & (_object_mask_unit | _object_mask_scenery | _object_mask_machine | _object_mask_crate)) != 0)
		{
			ai_reference_frame_handle_deleted_object(deleted_object_index);
			dynamic_firing_set_handle_deleted_object(deleted_object_index);
		}

		if (type != _object_type_projectile || object->object.ai_flags.test(_object_ai_perceived_bit))
		{
			actor_iterator iterator;
			actor_datum *actor;
			actor_iterator_new(&iterator, false);
			while ((actor = actor_iterator_next(&iterator)) != NULL)
			{
				actor_handle_deleted_object(iterator.index, deleted_object_index);
			}
			swarm_spawners_handle_deleted_object(deleted_object_index);
		}

		ai_player_state_handle_deleted_object(deleted_object_index);
	}
}

void ai_handle_squad_editing(void)
{
	ai_reset();
}

void ai_reset(void)
{
	if (ai_globals->ai_initialized_for_map)
	{
		console_printf("*** AI Reset ***");
#ifdef DEBUG
		ai_debug.selected_squad_index = NONE;
		ai_debug.selected_actor_index = NONE;
#endif

		actor_iterator iterator;
		actor_datum *actor;
		actor_iterator_new(&iterator, false);
		while ((actor = actor_iterator_next(&iterator)) != NULL)
		{
			actor_kill(iterator.index, false, false);
		}

		ai_dialogue_handle_ai_reset();
		ai_dispose_from_old_map();
		ai_initialize_for_new_map();
		if (global_structure_bsp_index != NONE)
		{
			ai_initialize_for_new_structure_bsp();
		}
	}
}

void ai_handle_squad_addition(long squad_index)
{
	ai_handle_squad_editing();
}

void ai_handle_squad_deletion(unsigned long const *deleted_squads_bit_vector)
{
	ai_handle_squad_editing();
}

void ai_handle_squad_group_addition(long squad_group_index)
{
	ai_handle_squad_editing();
}

void ai_handle_squad_group_deletion(unsigned long const *deleted_squad_groups_bitvector)
{
	ai_handle_squad_editing();
}

void ai_handle_orders_addition(long unused, long order_index)
{
	orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, order_index, orders_definition);
	match_assert(THIS_FILE, 2679, orders);
	orders->enter_script_index = NONE;
}

void ai_handle_orders_deletion(long unused, unsigned long const *deleted_orders_bit_vector)
{
	ai_reset();
}

void ai_handle_zone_addition(long new_zone_index)
{
}

void ai_handle_zone_deletion(unsigned long const *deleted_zones_bit_vector)
{
}

bool ai_handle_script_verification(bool suppress_errors)
{
	bool success = true;

	if (ai_globals->ai_initialized_for_map)
	{
		scenario *scenario = global_scenario_get();

		for (short index = 0; index < scenario->ai_squads.count; index++)
		{
			success &= squad_verify_script_references(index, suppress_errors);
		}

		for (short index = 0; index < scenario->ai_orders.count; index++)
		{
			orders_definition *orders = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_orders, index, orders_definition);
			success &= orders_verify_script_references(orders, suppress_errors);
		}

		for (short index = 0; index < scenario->ai_triggers.count; index++)
		{
			trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_triggers, index, trigger_definition);
			success &= trigger_verify_script_references(trigger, suppress_errors);
		}

		if (ai_globals->ai_initialized_for_map)
		{
			c_data_iterator<command_script_datum> cs_iterator;
			cs_iterator.begin(command_script_data);
			while (cs_iterator.next())
			{
				command_script_datum *script = cs_iterator.get_datum();
				script->thread_index = NONE;
			}
		}
	}

	return success;
}

void ai_handle_firing_position_move(short zone_index, short firing_position_index, real_vector3d const *surface_normal)
{
#ifdef TAG_BUILD
	zone_definition *zone = zone_definition_get(zone_index);
	firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, firing_position_index, firing_position_definition);
	pathfinding_data *data = global_pathfinding_data_get();

	if (data != NULL)
	{
		if (surface_normal != NULL)
		{
			real_vector3d local_normal;

			if (!ai_reference_frame_inverse_transform_vector(firing_position->position.reference_frame, surface_normal, &local_normal))
			{
				local_normal = *surface_normal;
			}
			euler_angles2d_from_vector3d(&firing_position->normal, &local_normal);
		}
		else
		{
			firing_position->normal.pitch = _pi / 2.0f;
			firing_position->normal.yaw = 0.0f;
		}

		pathfinding_attach_firing_position(data, zone_index, firing_position_index);
	}
	else
	{
		error(_error_silent, "AI WARNING: No pathfinding data for structure bsp %d", global_structure_bsp_index);
	}

	if (!TEST_FLAG(zone->flags, _zone_manual_bsp_index_bit))
	{
		SET_FLAG(zone->flags, _zone_manual_bsp_index_bit, true);
		zone->runtime_structure_bsp_reference_index = global_structure_bsp_index;
	}
#endif
}

void ai_handle_well_point_move(short well_index, short point_index, real_vector3d const *surface_normal)
{
#ifdef TAG_BUILD
	pathfinding_data *data = global_pathfinding_data_get();

	if (data != NULL && data->user_hints.count > 0)
	{
		user_hint_data *hints = TAG_BLOCK_GET_ELEMENT(&data->user_hints, 0, user_hint_data);

		if (well_index >= 0 && well_index < hints->well_hints.count)
		{
			user_hint_well *well = TAG_BLOCK_GET_ELEMENT(&hints->well_hints, well_index, user_hint_well);

			if (point_index >= 0 && point_index < well->points.count)
			{
				user_hint_well_point *point = TAG_BLOCK_GET_ELEMENT(&well->points, point_index, user_hint_well_point);

				if (surface_normal != NULL)
				{
					real_vector3d local_normal;

					if (!ai_reference_frame_inverse_transform_vector(point->position.reference_frame, surface_normal, &local_normal))
					{
						local_normal = *surface_normal;
					}
					euler_angles2d_from_vector3d(&point->normal, &local_normal);
				}
				else
				{
					point->normal.pitch = _pi / 2.0f;
					point->normal.yaw = 0.0f;
				}

				if (point_index > 0)
				{
					user_hint_well_classify_point(well, point_index - 1);
				}
				user_hint_well_classify_point(well, point_index);
				if (point_index < well->points.count - 1)
				{
					user_hint_well_classify_point(well, point_index + 1);
				}
			}
		}
	}
#endif
}

void ai_handle_ai_point_move(real_point3d *point_in, ai_point3d *ai_point_out)
{
	if (global_structure_bsp_index >= 0 && global_structure_bsp_index < global_scenario_get()->ai_pathfinding_data.count)
	{
		long sector_index = sector_index_from_point(global_pathfinding_data_get(), point_in, ai_point_out);
		if (sector_index == NONE)
		{
			ai_point_out->point = *point_in;
			ai_point_out->reference_frame = NONE;
		}
		else if (!ai_reference_frame_inverse_transform_point(ai_point_out->reference_frame, point_in, &ai_point_out->point))
		{
			ai_point_out->reference_frame = NONE;
			ai_point_out->point = *point_in;
		}
	}
	else
	{
		error(_error_silent, "AI WARNING: No pathfinding data for structure bsp %d", global_structure_bsp_index);
	}
}

void ai_handle_cs_data_point_move(short point_set_index, short point_index)
{
#ifdef TAG_BUILD
	cs_point_set *point_set = cs_get_point_set(point_set_index);
	cs_point *point = TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point);
	real_point3d position;

	ai_point_get_position(&point->position, &position);
	if (global_structure_bsp_index >= 0 && global_structure_bsp_index < global_scenario_get()->ai_pathfinding_data.count)
	{
		point->sector_index = sector_index_from_point(global_pathfinding_data_get(), &position, NULL);
	}
	else
	{
		error(_error_silent, "AI WARNING: No pathfinding data for structure bsp %d", global_structure_bsp_index);
	}

	point_set->manual_bsp_index = global_structure_bsp_index;
#endif
}

void ai_handle_unit_effect(long owner_unit_index, e_sound_type effect_type, e_ai_sound_volume volume)
{
	if (ai_globals->ai_initialized_for_map)
	{
		match_assert(THIS_FILE, 2925, volume>=0 && volume<k_ai_sound_volumes_count);
		match_assert(THIS_FILE, 2926, effect_type>=0 && effect_type<k_sound_type_count);

		profile_enter(profile_section_game_ai_unit_effects);

		if (owner_unit_index != NONE && volume > _ai_sound_volume_silent)
		{
			unit_datum *unit = unit_get(owner_unit_index);
			long current_time = game_time_get();
			if (ai_behavior_modification_allowed() && ai_debug.ignore_player && unit->unit.player_index != NONE)
			{
			}
			else if (effect_type <= unit->unit.last_unit_effect_type && current_time <= unit->unit.game_time_at_last_unit_effect + game_seconds_to_ticks_round(1.0f))
			{
			}
			else
			{
				ai_sound_data sound = { (short)effect_type, (short)volume };
				unit->unit.last_unit_effect_type = (short)effect_type;
				unit->unit.game_time_at_last_unit_effect = current_time;

				if (unit->object.object_identifier.get_type() == _object_type_vehicle)
				{
					long rider_index = unit->object.first_child_object_index;
					while (rider_index != NONE)
					{
						object_datum *rider = object_get(rider_index);
						if (rider->object.object_identifier.get_type() == _object_type_biped)
						{
							handle_sound(((unit_datum *)rider)->unit.actor_index, rider_index, _recipients_all, true, &sound);
						}
						rider_index = rider->object.next_object_index;
					}
				}
				else if (unit->object.object_identifier.get_type() == _object_type_biped)
				{
					handle_sound(unit->unit.actor_index, owner_unit_index, _recipients_all, true, &sound);
				}
			}
		}

		profile_exit(profile_section_game_ai_unit_effects);
	}
}

void ai_handle_enter_vehicle(long unit_index, long vehicle_index)
{
}

void ai_handle_weapon_trade(long actor_index, long player_index, long old_weapon_index, long new_weapon_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_handle_weapon_trade(actor_index, player_index, old_weapon_index, new_weapon_index);
	}
}

void ai_handle_effect_creation(long character_definition_index, short ticks, long object_index, short node_index, real velocity_min, real velocity_max, real_matrix4x3 *local_transform)
{
	if (ai_globals->ai_initialized_for_map)
	{
		character_general_properties *general = character_definition_general_properties_get(character_definition_index);
		match_assert(THIS_FILE, 3016, general);
		if (TEST_BIT(general->flags, _character_general_swarm_bit))
		{
			swarm_spawner_new(character_definition_index, ticks, object_index, node_index, velocity_min, velocity_max, local_transform);
		}
	}
}

bool ai_enemies_can_see_player(long *object_index)
{
	long actor_index = actor_endangering_player(false);
	if (actor_index != NONE)
	{
		*object_index = actor_get(actor_index)->meta.unit_index;
		return true;
	}
	return false;
}

static long actor_endangering_player(bool must_be_attacking)
{
	long current_time = game_time_get();
	c_data_iterator<prop_ref_datum> prop_ref_iterator;
	prop_ref_iterator.begin(prop_ref_data);
	while (prop_ref_iterator.next())
	{
		prop_ref_datum *pref = prop_ref_iterator.get_datum();
		prop_datum *cprop = prop_get(pref->prop_index);
		if (cprop->player && cprop->enemy)
		{
			unit_datum *prop_unit = unit_get(cprop->object_index);
			if (prop_unit->unit.player_index != NONE)
			{
				long actor_index = pref->actor_index;
				actor_datum *actor = actor_get(actor_index);
				bool irrelevant = false;
				if (!actor->meta.active)
				{
					irrelevant = true;
				}
				if (!actor->meta.swarm)
				{
					unit_datum *actor_unit = unit_get(actor->meta.unit_index);
					struct unit_definition *unit_definition = unit_definition_get(actor_unit->definition_index);
					if (unit_definition->unit.flags.test(_unit_is_inconsequential_target_bit) && pref->distance > 4.0f)
					{
						irrelevant = true;
					}
				}
				if (must_be_attacking && pref->distance > 15.0f)
				{
					if (!(actor->control.fire_state != _actor_fire_state_none && actor->target.target_prop_index == prop_ref_iterator.get_index()))
					{
						irrelevant = true;
					}
				}

				if (!irrelevant)
				{
					prop_view *view = prop_view_get(pref);
					real_point3d origin;
					object_get_origin(pref->object_index, &origin);
					real distance = distance3d(&actor->input.position.body_position, &origin);

					if (view != NULL &&
						(pref->status < _prop_status_acknowledged || pref->status > _prop_status_becoming_orphaned) &&
						view->last_visible_time != NONE &&
						current_time - view->last_visible_time < game_seconds_to_ticks_round(3.0f) &&
						distance < 12.0f)
					{
						return actor_index;
					}
					if (distance < 4.0f)
					{
						return actor_index;
					}

					if (actor->target.target_prop_index == prop_ref_iterator.get_index())
					{
						real danger_range = 15.0f;
						long weapon_index = actor_get_weapon(actor_index);
						if (weapon_index != NONE)
						{
							weapon_datum *weapon = weapon_get(weapon_index);
							character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
							if (weapon_properties != NULL && TEST_BIT(weapon_properties->flags, _character_weapon_use_extended_safe_to_save_range_bit))
							{
								danger_range = MAX(danger_range, weapon_properties->maximum_firing_range + 5.0f);
							}
						}

						if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned && distance < danger_range)
						{
							return actor_index;
						}
						if (pref->status >= _prop_status_orphan)
						{
							prop_view *target_view = prop_view_get(pref);
							if (target_view != NULL && distance < 12.0f &&
								current_time - target_view->last_visible_time < game_seconds_to_ticks_round(5.0f))
							{
								return actor_index;
							}
						}
					}
				}
			}
		}
	}

	return NONE;
}

bool ai_enemies_attacking_player(void)
{
	return actor_endangering_player(true) != NONE;
}

static void ai_flush_spatial_effects(void)
{
	match_assert(THIS_FILE, 3132, NEXT_SPATIAL_EFFECT_INDEX(NUMBER_OF_CACHED_SPATIAL_EFFECTS-1)==0);
	ai_globals->spatial_effects_last_index = 0;
	ai_globals->spatial_effects_first_index = 0;
	csmemset(ai_globals->spatial_effects, 0, sizeof(ai_globals->spatial_effects));
}

/* these two functions are not optimized in the release version either */
#pragma optimize("", off)

void ai_handle_spatial_effect(long object_index, real_point3d const *position, short effect_type, short volume, short count)
{
	if (ai_globals->ai_initialized_for_map)
	{
		long current_time = game_time_get();

		match_assert(THIS_FILE, 3207, count>0);
		match_assert(THIS_FILE, 3208, volume>=0 && volume<k_ai_sound_volumes_count);
		match_assert(THIS_FILE, 3209, effect_type>=0 && effect_type<k_sound_type_count);

		if (volume > _ai_sound_volume_silent)
		{
			long resubmit_start_time = current_time - game_seconds_to_ticks_round(1.0f);
			long repeating_start_time = current_time - game_seconds_to_ticks_round(1.0f);
			long discard_start_time = repeating_start_time - game_seconds_to_ticks_round(3.0f);
			ai_sound_data *spatial_effect = NULL;
			bool submit = true;
			short empty_effect_index = NONE;
			short effect_index;

			for (effect_index = ai_globals->spatial_effects_first_index;
				effect_index != ai_globals->spatial_effects_last_index;
				effect_index = NEXT_SPATIAL_EFFECT_INDEX(effect_index))
			{
				bool redundant = false;
				if (effect_type == ai_globals->spatial_effects[effect_index].type &&
					distance_squared3d(&ai_globals->spatial_effects[effect_index].spatial.position, position) < 1.0f)
				{
					redundant = true;
				}

				if (ai_globals->spatial_effects[effect_index].spatial.last_tick <= discard_start_time)
				{
					ai_globals->spatial_effects[effect_index].type = NONE;
					if (effect_index == ai_globals->spatial_effects_first_index)
					{
						ai_globals->spatial_effects_first_index = NEXT_SPATIAL_EFFECT_INDEX(effect_index);
					}
					else
					{
						empty_effect_index = effect_index;
					}
				}
				else if (redundant)
				{
					spatial_effect = &ai_globals->spatial_effects[effect_index];
					spatial_effect->spatial.count += 1;
					submit = spatial_effect->spatial.last_tick < resubmit_start_time;
					if (spatial_effect->spatial.last_tick < repeating_start_time)
					{
						spatial_effect->spatial.position = *position;
						match_assert(THIS_FILE, 3267, submit);
					}
					else
					{
						real weight = 1.0f / (real)spatial_effect->spatial.count;
						real one_minus_weight = 1.0f - weight;
						spatial_effect->spatial.position.x = one_minus_weight * spatial_effect->spatial.position.x + weight * position->x;
						spatial_effect->spatial.position.y = one_minus_weight * spatial_effect->spatial.position.y + weight * position->y;
						spatial_effect->spatial.position.z = one_minus_weight * spatial_effect->spatial.position.z + weight * position->z;
					}
					break;
				}
			}

			if (spatial_effect == NULL)
			{
				if (empty_effect_index == NONE)
				{
					effect_index = ai_globals->spatial_effects_last_index;
					ai_globals->spatial_effects_last_index = NEXT_SPATIAL_EFFECT_INDEX(ai_globals->spatial_effects_last_index);
					if (ai_globals->spatial_effects_last_index == ai_globals->spatial_effects_first_index)
					{
						ai_globals->spatial_effects_first_index = NEXT_SPATIAL_EFFECT_INDEX(ai_globals->spatial_effects_first_index);
					}
				}
				else
				{
					effect_index = empty_effect_index;
				}

#ifdef DEBUG
				short distance_to_effect = ((effect_index - ai_globals->spatial_effects_first_index + NUMBER_OF_CACHED_SPATIAL_EFFECTS) & (NUMBER_OF_CACHED_SPATIAL_EFFECTS - 1));
				short distance_to_end_of_queue = ((ai_globals->spatial_effects_last_index - ai_globals->spatial_effects_first_index + NUMBER_OF_CACHED_SPATIAL_EFFECTS) & (NUMBER_OF_CACHED_SPATIAL_EFFECTS - 1));
				match_assert(THIS_FILE, 3309, (distance_to_effect >= 0) && (distance_to_effect < distance_to_end_of_queue));
#endif

				spatial_effect = &ai_globals->spatial_effects[effect_index];
				spatial_effect->type = effect_type;
				spatial_effect->volume = volume;
				spatial_effect->spatial.count = 1;
				spatial_effect->spatial.position = *position;
				spatial_effect->spatial.last_tick = current_time;
			}

			if (submit)
			{
				handle_sound(NONE, object_index, _recipients_all, true, spatial_effect);
			}
		}
	}
}

void ai_handle_projectile_impact(long projectile_index, long hit_object_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_handle_projectile_impact(projectile_index, hit_object_index);
	}
}

#pragma optimize("", on)

void ai_verify_tags(void)
{
	struct scenario *scenario = global_scenario_get();
	for (short zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
	{
		zone_definition *zone = zone_definition_get(zone_index);
		for (short fp_index = 0; fp_index < zone->firing_points.count; fp_index++)
		{
			verify_firing_position(zone_index, fp_index, true);
		}
	}

	verify_orders();
}

char *ai_describe_actor(long actor_index, long unit_index, bool include_squad, char *buffer, long bufsize)
{
	char squadbuf[256];
	char const *model_name;
	char objectnamebuf[256];

	csstrnzcpy(squadbuf, "", sizeof(squadbuf));

	if (actor_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);
		if (unit_index == NONE)
		{
			unit_index = actor->meta.unit_index;
		}
		if (include_squad)
		{
			if (actor->meta.squad_index == NONE)
			{
				csstrnzcpy(squadbuf, "squadless ", sizeof(squadbuf));
			}
			else
			{
				squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_definition);
				csnzprintf(squadbuf, sizeof(squadbuf), "%s ", squad->name);
			}
		}
	}

	model_name = "";
	csstrnzcpy(objectnamebuf, "", sizeof(objectnamebuf));

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		if (unit_definition->object.model.index != NONE)
		{
			model_name = tag_name_strip_path(tag_get_name(unit_definition->object.model.index));
		}
		if (unit->object.name_index != NONE)
		{
			scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3418, global_scenario_get())->object_names, unit->object.name_index, scenario_object_name);
			csnzprintf(objectnamebuf, sizeof(objectnamebuf), " (%s)", object_name->name);
		}
	}

	csnzprintf(buffer, bufsize, "%s%s%s", squadbuf, model_name, objectnamebuf);
	return buffer;
}

long ai_get_root_vehicle(long vehicle_index)
{
	long root_object_index = object_get_root_object(vehicle_index);
	if (object_get_type(root_object_index) == _object_type_vehicle)
	{
		vehicle_index = root_object_index;
	}
	return vehicle_index;
}

void ai_get_center_of_mass(long object_index, real_point3d *center_of_mass)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 3458, center_of_mass);

	if ((FLAG(object->object.object_identifier.get_type()) & _object_mask_unit) != 0)
	{
		unit_get_body_position(object_index, center_of_mass);
	}
	else if ((FLAG(object->object.object_identifier.get_type()) & _object_mask_creature) != 0)
	{
		creature_get_center_of_mass(object_index, center_of_mass);
	}
	else if (object->object.parent_object_index == NONE && object->object.havok_component_index != NONE)
	{
		object_get_center_of_mass(object_index, center_of_mass);
	}
	else
	{
		*center_of_mass = object->object.bounding_sphere_center;
	}
}

void *ai_scratch_allocate(unsigned int size)
{
	void *buffer = NULL;

	if (!g_ai_scratch_buffers_initialized)
	{
		g_havok_memory_was_initialized = is_havok_update_memory_initialized();
		if (g_havok_memory_was_initialized)
		{
			havok_memory_update_dispose();
		}

		long visibility_scratch_buffer_size = 0;
		void *scratch_buffer = visibility_collection_borrow_region_memory(&visibility_scratch_buffer_size);
		long ai_scratch_buffer_size = visibility_scratch_buffer_size / k_maximum_ai_scratch_buffers;
		for (long scratch_buffer_index = 0; scratch_buffer_index < k_maximum_ai_scratch_buffers; scratch_buffer_index++)
		{
			g_ai_scratch_buffers[scratch_buffer_index].in_use = false;
			g_ai_scratch_buffers[scratch_buffer_index].size = ai_scratch_buffer_size;
			g_ai_scratch_buffers[scratch_buffer_index].buffer = (byte *)scratch_buffer + ai_scratch_buffer_size * scratch_buffer_index;
		}
		g_ai_scratch_buffers_initialized = true;
	}

	match_assert(THIS_FILE, 3526, g_ai_scratch_buffers_initialized);

	for (long scratch_buffer_index = 0; scratch_buffer_index < k_maximum_ai_scratch_buffers; scratch_buffer_index++)
	{
		if (!g_ai_scratch_buffers[scratch_buffer_index].in_use)
		{
			match_assert(THIS_FILE, 3532, size <= g_ai_scratch_buffers[scratch_buffer_index].size);
			g_ai_scratch_buffers[scratch_buffer_index].in_use = true;
			buffer = g_ai_scratch_buffers[scratch_buffer_index].buffer;
			break;
		}
	}

	match_assert(THIS_FILE, 3539, buffer!=NULL);

	return buffer;
}

void ai_scratch_free(void *buffer)
{
	long in_use_count = 0;
	bool buffer_freed = false;

	for (long scratch_buffer_index = 0; scratch_buffer_index < k_maximum_ai_scratch_buffers; scratch_buffer_index++)
	{
		if (g_ai_scratch_buffers[scratch_buffer_index].in_use && g_ai_scratch_buffers[scratch_buffer_index].buffer == buffer)
		{
			g_ai_scratch_buffers[scratch_buffer_index].in_use = false;
			buffer_freed = true;
		}
		if (g_ai_scratch_buffers[scratch_buffer_index].in_use)
		{
			in_use_count++;
		}
	}

	match_assert(THIS_FILE, 3564, buffer_freed);

	if (in_use_count == 0)
	{
		g_ai_scratch_buffers_initialized = false;
		visibility_collection_return_region_memory();
		if (g_havok_memory_was_initialized)
		{
			havok_memory_update_initialize();
		}
	}
}

void ai_handle_player_bsp_teleport(long player_index, short structure_bsp_index)
{
	player_datum *player = player_get(player_index);
	if (player->unit_index != NONE)
	{
		unit_datum *player_unit = unit_get(player->unit_index);
		if (player_unit->unit.parent_seat_index != NONE)
		{
			long vehicle_index = object_get_ultimate_parent(player->unit_index);
			if (vehicle_index != NONE)
			{
				object_datum *vehicle = object_get(vehicle_index);
				if (TEST_BIT(_object_mask_unit, vehicle->object.object_identifier.get_type()))
				{
					c_multi_unit_passenger_iterator iterator;
					iterator.begin(vehicle_index);
					while (iterator.next())
					{
						unit_datum *passenger = unit_get(iterator.m_passenger_unit_index);
						if (passenger->unit.actor_index != NONE)
						{
							actor_datum *actor = actor_get(passenger->unit.actor_index);
							if (actor->meta.structure_bsp_index != structure_bsp_index)
							{
								unit_action_submit(iterator.m_passenger_unit_index, _unit_action_vehicle_exit_immediate);
							}
						}
					}
				}
			}
		}
	}
}
