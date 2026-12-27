/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving_flying_vehicle_obstacle_avoidance.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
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
#include "architect/h2alang/h2alang.h"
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

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_ai.cpp"

enum
{
	k_maximum_line_of_fire_pills = 32,
	k_maximum_releasable_squads = 256,
	k_maximum_ai_scratch_buffers = 2
};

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
static bool compare_releasable_inactive_squads(void const *p1, void const *p2, void const *compare_data);
static short ai_find_line_of_fire_friend_pills(long actor_index, short max_pill_count, line_of_fire_pill *pills);
void ai_handle_squad_editing(void);

#ifdef TAG_BUILD
void user_hint_well_classify_point(user_hint_well *well, short point_index);
#endif

static long actor_endangering_player(bool must_be_attacking);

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

/* ---------- code */

/* The tools hold the AI only as far as other code needs it: 2007 left the functions here and emptied them.
The names of the empty ones follow from the order of 2004; the programs do not show them. */

void ai_initialize(void)
{
	ai_globals = (ai_globals_type *)game_state_malloc("ai globals", NULL, sizeof(ai_globals_type));
	g_ai_players = (ai_player_state *)game_state_malloc("ai globals", NULL, sizeof(ai_player_state) * NUMBER_OF_AI_PLAYERS);

	/* the text is chosen by an empty message at run time: probably a macro with a message, whose name is not known */
	match_vassert(THIS_FILE, 169, ai_globals, NULL ? NULL : "ai_globals");
	match_vassert(THIS_FILE, 170, g_ai_players, NULL ? NULL : "g_ai_players");

	ai_globals_initialize();
	ai_debug_initialize();
	ai_profile_initialize();
	actors_initialize();
	props_initialize();
}

void ai_dispose(void)
{
	props_dispose();
	actors_dispose();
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
		actors_initialize_for_new_map();
		props_initialize_for_new_map();
		zones_initialize_for_new_map();
	}
}

void ai_dispose_from_old_map(void)
{
}

void ai_initialize_for_new_structure_bsp(void)
{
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
					c_multi_unit_passenger_iterator passenger_iterator;
					long parent_unit_index = vehicle_index;
					csmemset(&passenger_iterator, 0, sizeof(passenger_iterator));
					passenger_iterator.begin(parent_unit_index);
					while (passenger_iterator.next())
					{
						unit_datum *passenger = unit_get(passenger_iterator.m_passenger_unit_index);
						if (passenger->unit.actor_index != NONE)
						{
							actor_datum *actor = actor_get(passenger->unit.actor_index);
							if (actor->meta.structure_bsp_index != structure_bsp_index)
							{
								unit_action_submit(passenger_iterator.m_passenger_unit_index, _unit_action_vehicle_exit_immediate);
							}
						}
					}
				}
			}
		}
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
		long player_state_index;
		bool created = false;
		for (player_state_index = 0; player_state_index < NUMBER_OF_AI_PLAYERS; player_state_index++)
		{
			ai_player_state *player_state = &g_ai_players[player_state_index];
			match_assert(THIS_FILE, 607, player_state->player_index!=player_index);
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

		match_vwarn(THIS_FILE, 621, created, "unable to create AI player state!");
	}
}

void ai_player_state_delete(long player_index)
{
	if (game_is_campaign())
	{
		long player_state_index;
		bool found = false;
		for (player_state_index = 0; player_state_index < NUMBER_OF_AI_PLAYERS; player_state_index++)
		{
			ai_player_state *player_state = &g_ai_players[player_state_index];
			if (player_state->player_index == player_index)
			{
				match_assert(THIS_FILE, 642, !found);
				player_state->player_index = NONE;
				found = true;
			}
		}

		match_assert(THIS_FILE, 649, found);
	}
}

short ai_player_index_get(long player_index)
{
	long player_state_index;
	short result = NONE;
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
		match_vassert(THIS_FILE, 688, result != NULL, "no AI player state found for player in campaign game!");
	}
#endif

	return result;
}

void ai_player_state_update(void)
{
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
}

void ai_update(void)
{
}

bool ai_globals_get_ai_active(void)
{
	match_assert(THIS_FILE, 891, ai_globals);
	return ai_globals->ai_active;
}

void ai_globals_set_ai_active(bool enable)
{
	match_assert(THIS_FILE, 898, ai_globals);
	ai_globals->ai_active = enable;
}

void ai_globals_grenades_enabled(bool enable)
{
	match_assert(THIS_FILE, 907, ai_globals);
	ai_globals->grenades_enabled = enable;
}

void ai_globals_dialogue_enable(bool enable)
{
	match_assert(THIS_FILE, 916, ai_globals);
	ai_globals->dialogue_enabled = enable;
}

bool ai_globals_dialogue_enabled(void)
{
	match_assert(THIS_FILE, 923, ai_globals);
	return ai_globals->dialogue_enabled && ai_globals->dialogue_suppression_ticks <= 0;
}

void ai_globals_dialogue_suppress(real time)
{
	short ticks = game_seconds_to_ticks_round(time);
	match_assert(THIS_FILE, 931, ai_globals);
	if (ticks > ai_globals->dialogue_suppression_ticks)
	{
		ai_globals->dialogue_suppression_ticks = ticks;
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
}

long ai_release_inactive_swarms(long garbage_collection_mode, byte *working_memory, long working_memory_size, bool *more_to_release, char *description, long description_length)
{
	long erased_unit_count = 0;

	return erased_unit_count;
}

void ai_find_inactive_squads(long garbage_collection_mode, byte *working_memory, long working_memory_size)
{
	match_assert(THIS_FILE, 1102, working_memory_size >= sizeof(struct potentially_releasable_storage));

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
			else if (!actor->meta.active && actor->meta.last_active_time != NONE)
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
			else if (!TEST_FLAG(squad->flags, _squad_runtime_active_bit) && squad->current_count > 0 && squad->last_active_time != NONE)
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
	else if (r2->deactivation_time > r1->deactivation_time)
	{
		return false;
	}

	if (r1->squadless_actor < r2->squadless_actor)
	{
		return true;
	}
	else
	{
		return false;
	}
}

long ai_release_inactive_squads(long garbage_collection_mode, byte *working_memory, long working_memory_size, bool *more_to_release, char *description, long description_length)
{
	long released_unit_count = 0;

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
	return true;
}

static short ai_find_line_of_fire_friend_pills(long actor_index, short max_pill_count, line_of_fire_pill *pills)
{
	short pill_count = 0;

	return pill_count;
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
	short result = _ai_line_of_sight_clear;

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
	bool clear_line_of_fire = true;
	short friend_pill_count = 0;
	line_of_fire_pill friend_pills[k_maximum_line_of_fire_pills];

	if (ignore_object_index != NONE && ignore_object_index != object_get_root_object(ignore_object_index))
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2157).c_str(), c_string_converter(object_describe(ignore_object_index)).get_wide());
#else
		error(_error_silent, "WARNING: ai_test_ballistic_line_of_fire ignoring non-root object '%s' (this is probably a bug, tell damian)", object_describe(ignore_object_index));
#endif
	}

	if (global_collision_log_enable)
	{
		match_assert(THIS_FILE, 1708, global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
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
		real current_t;
		real end_t;
		real_point3d current_point;
		real_point3d end_point;
		real_vector3d current_velocity;
		unsigned long collision_test_flags = k_perception_early_out_collision_flags;
		if (ignore_vehicles)
		{
			collision_test_flags &= ~FLAG(_collision_test_objects_vehicles_bit);
		}

		arc_time *= 0.9f;
		current_t = 0.0f;
		current_point = *origin;
		current_velocity = *arc_initial_velocity;
		end_t = MIN(0.2f, arc_time);

		do
		{
#ifdef DEBUG
			if (!ai_debug.ballistic_lineoffire_freeze && ai_debug.ballistic_numpoints < MAXIMUM_BALLISTIC_POINTS)
			{
				ai_debug.ballistic_points[ai_debug.ballistic_numpoints] = current_point;
				ai_debug.ballistic_numpoints++;
			}
#endif

			point_from_line3d(&current_point, &current_velocity, end_t - current_t, &end_point);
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
		match_assert(THIS_FILE, 1819, global_current_collision_user_depth > 1);
		global_current_collision_user_depth--;
	}

	return clear_line_of_fire;
}

bool ai_try_vehicle_eviction(long actor_index, long requesting_unit_index, bool actually_evict)
{
	return true;
}

long ai_get_unit_responsible_for_damage(long damage_owner_object_index, bool responsible_for_weapon_fire)
{
	long responsible_unit_index = NONE;

	return responsible_unit_index;
}

void ai_handle_death(long unit_index, long damage_owner_object_index, short damage_category, real damage_fraction)
{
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
				csnzprintf(unitbuf, sizeof(unitbuf), sizeof(unitbuf), "player%d", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index));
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
}

void ai_update_team_status(void)
{
}

bool ai_get_active_clusters(unsigned long *activation_bitvector, short cluster_count)
{
	return true;
}

void ai_handle_bump(long biped_index, long object_index, real_vector3d const *old_velocity)
{
}

void ai_handle_damage(long unit_index, long damage_owner_object_index, short damage_category, real fraction, real_vector3d const *damage_velocity, bool delayed)
{
}

void ai_handle_stun(long unit_index, real stun, real_vector3d const *damage_velocity)
{
}

void ai_handle_projectile_attach(long actor_index, long projectile_index)
{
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
			match_vwarn(THIS_FILE, 2460, false, "AI WARNING Invalid danger level (tell damian)");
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
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2158).c_str(), c_string_converter(tag_name_strip_path(tag_get_name(unit->definition_index))).get_wide());
#else
			error(_error_silent, "WARNING: cannot create mounted weapons for %s, exceeded MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS", tag_name_strip_path(tag_get_name(unit->definition_index)));
#endif
		}
	}
}

void ai_handle_deleted_object(long deleted_object_index)
{
}

void ai_handle_squad_editing(void)
{
	ai_reset();
}

void ai_reset(void)
{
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
			command_script_datum *script;
			c_data_iterator<command_script_datum> cs_iterator;
			cs_iterator.begin(command_script_data);
			while (cs_iterator.next())
			{
				script = cs_iterator.get_datum();
				script->thread_index = NONE;
			}
		}
	}

	return success;
}

void ai_handle_firing_position_move(short zone_index, short firing_position_index, real_vector3d const *surface_normal)
{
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
}

void ai_handle_cs_data_point_move(short point_set_index, short point_index)
{
}

void ai_handle_unit_effect(long owner_unit_index, e_sound_type effect_type, e_ai_sound_volume volume)
{
}

void ai_handle_enter_vehicle(long unit_index, long vehicle_index)
{
}

void ai_handle_weapon_trade(long actor_index, long player_index, long old_weapon_index, long new_weapon_index)
{
}

void ai_handle_effect_creation(long character_definition_index, short ticks, long object_index, short node_index, real velocity_min, real velocity_max, real_matrix4x3 *local_transform)
{
}

bool ai_enemies_can_see_player(long *object_index)
{
	long actor_index = actor_endangering_player(false);
	if (actor_index != NONE)
	{
		*object_index = actor_get(actor_index)->meta.unit_index;
		return true;
	}
	else
	{
		return false;
	}
}

static long actor_endangering_player(bool must_be_attacking)
{
	return NONE;
}

bool ai_enemies_attacking_player(void)
{
	return actor_endangering_player(true) != NONE;
}

void ai_handle_spatial_effect(long object_index, real_point3d const *position, short effect_type, short volume, short count)
{
}

void ai_handle_projectile_impact(long projectile_index, long hit_object_index)
{
}

void ai_verify_tags(void)
{
}

char *ai_describe_actor(long actor_index, long unit_index, bool include_squad, char *buffer, long bufsize)
{
	char squadbuf[256];
	char objectnamebuf[256];
	char const *model_name;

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
				csnzprintf(squadbuf, sizeof(squadbuf), sizeof(squadbuf), "%s ", squad->name);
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
			scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3458, global_scenario_get())->object_names, unit->object.name_index, scenario_object_name);
			csnzprintf(objectnamebuf, sizeof(objectnamebuf), sizeof(objectnamebuf), " (%s)", object_name->name);
		}
	}

	csnzprintf(buffer, bufsize, bufsize, "%s%s%s", squadbuf, model_name, objectnamebuf);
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

	match_assert(THIS_FILE, 3498, center_of_mass);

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

	match_assert(THIS_FILE, 3566, g_ai_scratch_buffers_initialized);

	for (long scratch_buffer_index = 0; scratch_buffer_index < k_maximum_ai_scratch_buffers; scratch_buffer_index++)
	{
		if (!g_ai_scratch_buffers[scratch_buffer_index].in_use)
		{
			match_assert(THIS_FILE, 3572, size <= g_ai_scratch_buffers[scratch_buffer_index].size);
			g_ai_scratch_buffers[scratch_buffer_index].in_use = true;
			buffer = g_ai_scratch_buffers[scratch_buffer_index].buffer;
			break;
		}
	}

	match_assert(THIS_FILE, 3579, buffer!=NULL);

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

	match_assert(THIS_FILE, 3604, buffer_freed);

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
