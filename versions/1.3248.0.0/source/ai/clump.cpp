#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_player.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "units/units.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\clump.cpp"

static real const k_time_between_clump_state_updates = 1.0f;
static real const k_time_between_clump_perception_updates = 0.1f;
static real const k_irrelevant_disposal_time = 10.0f;
static real const k_irrelevant_disposal_distance = 15.0f;

enum
{
	MAX_PROPS_PER_CLUMP = 50,
	k_max_low_importance_props_per_clump = 20,
	k_max_temp_props = 100,
	k_clump_perception_object_mask = _object_mask_unit | _object_mask_projectile | _object_mask_creature
};

/* ---------- types */

struct clump_state
{
	short state;
	bool (*override)(long, real *, real *);
	short (*next_state)(long, real *, real *);
};

struct temp_prop
{
	short type;
	long object_index;
	short importance;
	long existing_prop_index;
};

/* ---------- prototypes */

void clump_remove_dead_references(long clump_index);
void clump_deactivate(long clump_index);
real score_clump(actor_datum *actor, clump_datum *clump);
void cull_dead_clumps(void);
long new_clump(real_point3d *origin, short team_index);
void clump_delete(long clump_index);
int __cdecl clump_qsort_compare_temp_props(void const *p1, void const *p2);
void recursive_clump_consider_object(long object_index, clump_datum *clump, temp_prop *prop_list, short *prop_list_count);
static short clump_consider_object(long object_index, clump_datum *clump, long existing_prop_index, temp_prop *prop, bool forced);
void clump_new_prop_init(clump_datum *clump, prop_datum *prop, short type, short importance, long object_index);
long clump_new_prop(clump_datum *clump, long object_index);
long clump_new_prop(clump_datum *clump, temp_prop *tprop);
long clump_new_prop_internal(clump_datum *original_clump, short importance);
static short clump_cull_props(long clump_index, short min_importance);
long clump_new_prop(clump_datum *clump, prop_datum *original);
static void clump_new_prop_absorb(prop_datum *new_prop, prop_datum *old_prop);
long clump_new_prop_ref(long prop_index);
void clump_add_prop(clump_datum *clump, long prop_index);
void clump_add_prop_ref(long prop_index, long pref_index);
void actor_add_prop_ref(long actor_index, long prop_ref_index);
void clump_delete_prop(clump_datum *clump, long prop_index);
static bool clump_prop_acknowledged_by_someone(long prop_index);
long clump_get_prop_datum(long clump_index, long object_index);
void actor_remove_unacknowledged_prop_refs(long actor_index);
void clump_reset_combat_state(long clump_index);
short clump_state_idle_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_postcombat_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_searching_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
bool clump_state_searching_override(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_attacking_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
bool clump_state_attacking_override(long clump_index, real *member_state_array, real *cumulative_state_array);
bool clump_dialogue_team_prop_immediate(long clump_index, long prop_index, long actor_index);
static bool clump_prop_immediate(long clump_index, long prop_index, long actor_index);

/* ---------- globals */

s_data_array *clump_data;

short global_clump_state_combat_status_mapping[k_clump_state_count] =
{
	_actor_combat_status_asleep,
	_actor_combat_status_asleep,
	_actor_combat_status_alert,
	_actor_combat_status_active
};

char *clump_state_names[k_clump_state_count] =
{
	"Idle",
	"Postcombat",
	"Searching",
	"Attacking"
};

char *salience_names[NUMBER_OF_CLUMP_IMPORTANCES] =
{
	"ignore",
	"minimal",
	"moderate",
	"extreme",
	"-NO PROPS ALLOWED-"
};

clump_state global_clump_states[k_clump_state_count] =
{
	{ _clump_state_idle, NULL, clump_state_idle_next_state },
	{ _clump_state_postcombat, NULL, clump_state_postcombat_next_state },
	{ _clump_state_searching, clump_state_searching_override, clump_state_searching_next_state },
	{ _clump_state_attacking, clump_state_attacking_override, clump_state_attacking_next_state }
};

static profile_section ai_clump_update_section = { "ai_clump_update", NONE, true };
static profile_section ai_clump_update_activation_section = { "ai_clump_update_activation", NONE, true };
static profile_section ai_clumps_update_state_section = { "ai_clumps_update_state", NONE, true };
static profile_section ai_clump_update_position_section = { "ai_clump_update_position", NONE, true };
static profile_section ai_clumps_update_membership_section = { "ai_clumps_update_membership", NONE, true };
static profile_section ai_clump_update_perception_section = { "ai_clump_update_perception", NONE, true };
static profile_section ai_clump_consider_object_section = { "ai_clump_consider_object", NONE, true };
static profile_section ai_clump_refresh_props_state_refresh_section = { "ai_clump_refresh_props_state_refresh", NONE, true };
static profile_section ai_clump_refresh_props_section = { "ai_clump_refresh_props", NONE, true };
static profile_section ai_clump_update_state_section = { "ai_clump_update_state", NONE, true };

/* ---------- code */

void clumps_initialize(void)
{
	clump_data = data_new("clump", 20, sizeof(clump_datum), 0, THIS_FILE, 96, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 97, clump_data);
}

void clump_remove_dead_references(long clump_index)
{
	prop_datum *prop;
	object_datum *object;
	clump_datum *clump = clump_get(clump_index);
	clump_prop_iterator cpit;

	clump_prop_iterator_new(&cpit, clump_index);
	while ((prop = clump_prop_iterator_next(&cpit)) != NULL)
	{
		match_assert(THIS_FILE, 223, prop->object_index);
		object = object_try_and_get(prop->object_index);
		if (object == NULL)
		{
			clump_delete_prop(clump, cpit.index);
		}
	}
}

void clump_activate(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->active = true;
	clump->importance_threshold = _clump_importance_minimal;
}

void clump_deactivate(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->active = false;
	clump->last_active_time = game_time_get() - 1;
}

real score_clump(actor_datum *actor, clump_datum *clump)
{
	real dist = distance3d(&actor->input.position.body_position, &clump->position);
	short result;

	if (dist > 6.0)
	{
		return 0.0f;
	}
	if (dist < 2.5)
	{
		return 1.0f;
	}
	result = (short)(clump->num_members * 10.0 / dist);
	return (real)(result > 1.0 ? 1.0 : result);
}

void clump_mark_relevance(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	clump->last_relevance_time = game_time_get();
}

void cull_dead_clumps(void)
{
	clump_datum *clump;
	struct clump_iterator clump_iterator;

	clump_iterator_new(&clump_iterator);
	while ((clump = clump_iterator_next(&clump_iterator)) != NULL)
	{
		clump->contains_disposable |= AI_DEBUG_ENABLED(debug_all_disposable);
		if (clump->contains_disposable
			&& (clump->last_relevance_time == NONE
				|| clump->last_relevance_time + game_seconds_to_ticks_round(k_irrelevant_disposal_time) < game_time_get()))
		{
			actor_datum *actor;
			bool debug_force_dispose = false;
			if (AI_DEBUG_ENABLED(debug_all_disposable) && clump->last_relevance_time != NONE)
			{
				debug_force_dispose = true;
			}
			clump->contains_disposable = false;
			{
				clump_actor_iterator actor_iterator;

				clump_actor_iterator_new(&actor_iterator, clump);
				while ((actor = clump_actor_iterator_next(&actor_iterator)) != NULL)
				{
					if (actor->meta.disposable || debug_force_dispose)
					{
						bool dispose = true;
						if (!actor->meta.active)
						{
						}
						else
						{
							bool player_visible = false;
							c_data_iterator<player_datum> iterator;
							iterator.begin(player_data);
							while (iterator.next())
							{
								real_point3d player_position;
								player_datum const *player = iterator.get_datum();
								if (player->unit_index != NONE)
								{
									object_get_origin(player->unit_index, &player_position);
									if (distance_squared3d(&actor->input.position.body_position, &player_position) < k_irrelevant_disposal_distance * k_irrelevant_disposal_distance)
									{
										player_visible = true;
										break;
									}
								}
							}
							if (!player_visible && actor->meta.unit_index != NONE)
							{
								player_visible = object_visible_to_any_player(actor->meta.unit_index);
							}
							dispose = !player_visible;
						}
						if (dispose)
						{
							long vehicle_index = NONE;
							if (actor->input.root_vehicle_index != NONE && actor->input.root_vehicle_index != actor->meta.unit_index)
							{
								vehicle_index = actor->input.root_vehicle_index;
							}
							if (AI_DEBUG_ENABLED(print_disposal))
							{
								char aibuf[256];
								ai_describe_actor(actor_iterator.index, actor->meta.unit_index, true, aibuf, sizeof(aibuf));
								error(_error_category_ai, _error_silent, "ai: disposing %s", aibuf);
							}
							actor_erase(actor_iterator.index, true);
							if (vehicle_index != NONE && object_try_and_get(vehicle_index) != NULL)
							{
								bool empty = true;
								c_multi_unit_passenger_iterator passenger_iterator;
								passenger_iterator.begin(vehicle_index);
								while (passenger_iterator.next())
								{
									unit_datum *passenger = unit_get(passenger_iterator.m_passenger_unit_index);
									if (passenger->object.object_identifier.get_type() == _object_type_biped)
									{
										empty = false;
										break;
									}
								}
								if (empty)
								{
									if (AI_DEBUG_ENABLED(print_disposal))
									{
										error(_error_category_ai, _error_silent, "ai: disposing now empty vehicle %s", object_describe(vehicle_index));
									}
									object_delete(vehicle_index);
								}
							}
						}
						else
						{
							clump->contains_disposable = true;
						}
					}
				}
			}
		}
		if (clump->num_members == 0)
		{
			clump_delete(clump_iterator.index);
		}
	}
}

long new_clump(real_point3d *origin, short team_index)
{
	long new_clump_index = datum_new(clump_data);

	if (new_clump_index == NONE)
	{
		long old_clump_index;
		long old_time;
		clump_iterator iterator;
		clump_datum *clump;

		clump_iterator_new(&iterator);
		old_clump_index = NONE;
		old_time = LONG_MAX;
		while ((clump = clump_iterator_next(&iterator)) != NULL)
		{
			if (clump->last_active_time < old_time)
			{
				old_time = clump->last_active_time;
				old_clump_index = iterator.index;
			}
		}
		if (old_clump_index != NONE)
		{
			if (AI_DEBUG_ENABLED(naimad_spew))
			{
				error(_error_silent, "Reallocating clump memory ...");
			}
			clump_delete(old_clump_index);
			new_clump_index = datum_new(clump_data);
		}
	}

	if (new_clump_index != NONE)
	{
		clump_datum *clump = clump_get(new_clump_index);
		short c;

		set_real_point3d(&clump->position, origin->x, origin->y, origin->z);
		clump->num_members = 0;
		clump->team_index = team_index;
		clump->first_actor_index = NONE;
		clump->first_prop_index = NONE;
		clump->active = true;
		clump->refresh_timer = 0;
		clump->last_active_time = game_time_get();
		clump->behavior_state = _clump_state_idle;
		clump->behavior_state_timer = game_time_get();
		clump->enemy_sighted_vocalized = false;
		clump->last_new_enemy_sighted_time = NONE;
		clump->last_relevance_time = NONE;
		clump->contains_disposable = false;
		clump->max_clump_perception_distance = 50.0f;
		clump->importance_threshold = _clump_importance_minimal;
		clump->death_count = 0;
		for (c = 0; c < k_clump_behavior_check_timer_count; c++)
		{
			clump->behavior_check_timer[c] = NONE;
		}
	}
	return new_clump_index;
}

void clump_delete(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	prop_datum *prop;
	clump_prop_iterator prop_iterator;

	clump_prop_iterator_new(&prop_iterator, clump_index);
	while ((prop = clump_prop_iterator_next(&prop_iterator)) != NULL)
	{
		clump_delete_prop(clump, prop_iterator.index);
	}
	{
		clump_actor_iterator iterator;

		clump_actor_iterator_new(&iterator, clump_index);
		while (clump_actor_iterator_next(&iterator) != NULL)
		{
			clump_remove_actor(clump_index, iterator.index);
		}
	}
	datum_delete(clump_data, clump_index);
}

void clump_add_actor(long clump_index, long actor_index)
{
	prop_datum *prop;
	prop_ref_datum *prop_ref;
	actor_prop_ref_iterator iterator;
	clump_prop_iterator cp_iterator;
	actor_datum *actor = actor_get(actor_index);
	clump_datum *clump = clump_get(clump_index);

	clump->num_members++;
	actor_remove_unacknowledged_prop_refs(actor_index);
	actor->meta.clump_index = clump_index;
	actor->meta.clump_next_actor_index = clump->first_actor_index;
	clump->first_actor_index = actor_index;
	if (actor->meta.active && !clump->active)
	{
		clump_activate(clump_index);
	}
	if (actor->meta.disposable)
	{
		clump->contains_disposable = true;
	}
	object_marker_begin();
	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((prop_ref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		long prop_index;
		object_mark(prop_ref->object_index);
		prop_index = clump_get_prop_datum(clump_index, prop_ref->object_index);
		if (prop_index != NONE)
		{
			clump_add_prop_ref(prop_index, iterator.index);
		}
		else
		{
			error(_error_silent, "WARNING: Was unable to absorb prop for clump_add_actor()");
			actor_remove_prop_ref(prop_ref);
			if (prop_ref->tracking_index != NONE)
			{
				datum_delete(tracking_data, prop_ref->tracking_index);
			}
			datum_delete(prop_ref_data, iterator.index);
		}
	}
	clump_prop_iterator_new(&cp_iterator, clump_index);
	while ((prop = clump_prop_iterator_next(&cp_iterator)) != NULL)
	{
		if (object_mark(prop->object_index))
		{
			long pref_index = clump_new_prop_ref(cp_iterator.index);
			if (pref_index != NONE)
			{
				clump_add_prop_ref(cp_iterator.index, pref_index);
				actor_add_prop_ref(actor_index, pref_index);
			}
		}
	}
	object_marker_end();
}

__declspec(noinline) void clump_remove_actor(long clump_index, long actor_index)
{
	clump_datum *clump = clump_get(clump_index);
	long *actor_ref;

	match_assert(THIS_FILE, 793, clump);
	actor_ref = &clump->first_actor_index;
	while (*actor_ref != NONE)
	{
		actor_datum *actor = actor_get(*actor_ref);
		if (*actor_ref == actor_index)
		{
			actor_prop_ref_iterator iterator;
			prop_ref_datum *prop_ref;

			*actor_ref = actor->meta.clump_next_actor_index;
			actor->meta.clump_index = NONE;
			actor_prop_ref_iterator_new(&iterator, actor_index);
			while ((prop_ref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				clump_remove_prop_ref(prop_ref);
			}
			clump->num_members = clump->num_members - 1;
			break;
		}
		actor_ref = &actor->meta.clump_next_actor_index;
	}
}

int __cdecl clump_qsort_compare_temp_props(void const *p1, void const *p2)
{
	temp_prop const *tp1 = (temp_prop const *)p1;
	temp_prop const *tp2 = (temp_prop const *)p2;

	if (tp1->importance > tp2->importance)
	{
		return -1;
	}
	if (tp1->importance < tp2->importance)
	{
		return 1;
	}
	if (tp1->existing_prop_index != NONE && tp2->existing_prop_index == NONE)
	{
		return -1;
	}
	return 1;
}

void recursive_clump_consider_object(long object_index, clump_datum *clump, temp_prop *prop_list, short *prop_list_count)
{
	while (object_index != NONE && *prop_list_count < k_max_temp_props)
	{
		object_datum *object = object_get(object_index);
		short importance = clump_consider_object(object_index, clump, NONE, &prop_list[*prop_list_count], false);

		if (importance >= clump->importance_threshold)
		{
			(*prop_list_count)++;
		}
		if (object->object.first_child_object_index != NONE)
		{
			recursive_clump_consider_object(object->object.first_child_object_index, clump, prop_list, prop_list_count);
		}
		object_index = object->object.next_object_index;
	}
}

static short clump_consider_object(long object_index, clump_datum *clump, long existing_prop_index, temp_prop *prop, bool forced)
{
	short result = _clump_importance_ignore;
	short ptype = _prop_type_unused;
	bool unknown_prop = false;
	object_datum *object;

	profile_enter(ai_clump_consider_object_section);
	object = object_try_and_get(object_index);
	if (object != NULL && (prop == NULL || object_mark(object_index)))
	{
		real_point3d object_position;
		real distance_squared;

		if (existing_prop_index != NONE)
		{
			prop_datum *existing_prop = PROP_GET(existing_prop_index);
			forced = existing_prop->forced_retention_time > game_time_get();
		}
		object_get_origin(object_index, &object_position);
		distance_squared = distance_squared3d(&clump->position, &object_position);
		if (forced || distance_squared < 2500.0)
		{
			switch (object->object.object_identifier.get_type())
			{
			case _object_type_vehicle:
				{
					unit_datum *vehicle = (unit_datum *)object;
					if (vehicle->unit.actor_index == NONE)
					{
						result = _clump_importance_minimal;
						ptype = _prop_type_vehicle;
						break;
					}
				}
				// fall through
			case _object_type_biped:
				{
					unit_datum *unit = (unit_datum *)object;
					bool dead = unit->object.damage_flags.test(_object_dead_bit);
					actor_datum *actor = NULL;
					bool enemy = false;
					bool is_player = false;
					short team_index;

					if (unit->unit.actor_index != NONE)
					{
						actor = actor_get(unit->unit.actor_index);
						team_index = actor->meta.team_index;
					}
					else if (unit->unit.player_index != NONE)
					{
						player_datum *player = player_get(unit->unit.player_index);
						team_index = player->configuration.team_index;
						is_player = true;
					}
					else
					{
						team_index = unit->unit.team_index;
					}

					if (team_index == clump->team_index)
					{
						enemy = false;
					}
					else
					{
						enemy = game_team_is_enemy(team_index, clump->team_index);
					}

					if (dead)
					{
						if (enemy)
						{
							ptype = _prop_type_enemy_body;
						}
						else
						{
							ptype = _prop_type_friend_body;
						}
						result = _clump_importance_minimal;
					}
					else if (enemy)
					{
						result = _clump_importance_extreme;
						ptype = _prop_type_enemy;
					}
					else
					{
						ptype = _prop_type_friend;
						if (is_player)
						{
							result = _clump_importance_extreme;
						}
					}
				}
				break;
			case _object_type_creature:
				{
					creature_datum *creature = (creature_datum *)object;
					if (creature->creature.ai_state_type == _ai_creature_state_swarm)
					{
						swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm
							? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(object_index, creature, &creature->creature.ai_state_storage)
							: NULL;
						bool enemy;

						match_assert(THIS_FILE, 1342, creature_state);
						enemy = game_team_is_enemy(creature->creature.team_index, clump->team_index);
						if (enemy)
						{
							ptype = _prop_type_enemy;
							result = _clump_importance_extreme;
						}
						else
						{
							ptype = _prop_type_friend;
							result = _clump_importance_ignore;
						}
						if (creature_state->swarm_index != NONE)
						{
							swarm_creature_iterator iterator;
							creature_datum *other;

							swarm_creature_iterator_new(creature_state->swarm_index, &iterator);
							while ((other = swarm_creature_iterator_next(&iterator)) != NULL)
							{
								object_mark(iterator.creature_index);
							}
						}
					}
				}
				break;
			case _object_type_projectile:
				{
					struct projectile_definition *projectile_definition = projectile_definition_get(object->definition_index);
					if (match_assert_return(THIS_FILE, 1374, projectile_definition)->projectile.danger_radius > 0.0f)
					{
						projectile_datum *projectile = (projectile_datum *)object;
						if (projectile->object.parent_object_index == NONE || projectile->projectile.flags.test(_projectile_counting_down_bit))
						{
							result = _clump_importance_extreme;
							ptype = _prop_type_danger_zone;
						}
					}
				}
				break;
			default:
				unknown_prop = true;
				break;
			}

			if (!forced && result > 0)
			{
				real distance = square_root(distance_squared);
				if (existing_prop_index != NONE && clump_prop_acknowledged_by_someone(existing_prop_index))
				{
					result -= (short)(distance / (2.0f * clump->max_clump_perception_distance / 3.0f));
				}
				else
				{
					result -= (short)(distance / (clump->max_clump_perception_distance / 3.0f));
				}
				result = result > 0 ? result : 0;
			}
		}
	}

	if (prop != NULL && !unknown_prop)
	{
		prop->type = ptype;
		prop->existing_prop_index = existing_prop_index;
		prop->object_index = object_index;
		prop->importance = result;
	}
	profile_exit(ai_clump_consider_object_section);
	return result;
}

long clump_new_prop(clump_datum *clump, long object_index)
{
	temp_prop prop;

	object_marker_begin();
	clump_consider_object(object_index, clump, NONE, &prop, true);
	object_marker_end();
	return clump_new_prop(clump, &prop);
}

long clump_new_prop(clump_datum *clump, temp_prop *tprop)
{
	long prop_index = clump_new_prop_internal(clump, tprop->importance);

	if (prop_index != NONE)
	{
		prop_datum *prop = PROP_GET(prop_index);
		clump_new_prop_init(clump, prop, tprop->type, tprop->importance, tprop->object_index);
	}
	return prop_index;
}

long clump_new_prop_internal(clump_datum *original_clump, short importance)
{
	long result = NONE;

	if (importance >= original_clump->importance_threshold)
	{
		result = datum_new(prop_data);
		if (result == NONE)
		{
			bool finished = false;
			long current_time = game_time_get();
			short num_removed = 0;

#ifdef DEBUG
			error(_error_silent, "Reallocating clump props...");
#endif
			while (!finished)
			{
				real best_grade = 0.0f;
				long best_clump_index = NONE;
				clump_iterator iterator;
				clump_datum *clump;

				clump_iterator_new(&iterator);
				while ((clump = clump_iterator_next(&iterator)) != NULL)
				{
					if (clump->importance_threshold < _clump_importance_no_props_allowed
						&& (clump != original_clump || importance > clump->importance_threshold + 1))
					{
						real grade = 0.0f;
						if (!clump->active)
						{
							real time_ratio;
							grade += 8.0f;
							time_ratio = (real)(game_ticks_to_seconds((real)(current_time - clump->last_active_time)) / 300.0f);
							grade += 10.1f * CLAMP(time_ratio, 0.0f, 1.0f);
						}
						else
						{
							real time_ratio = (real)(_clump_state_attacking - clump->behavior_state) / 3.0f;
							grade += 2.0f * CLAMP(time_ratio, 0.0f, 1.0f);
						}
						grade += 5.0f * (_clump_importance_no_props_allowed - clump->importance_threshold - 1);
						if (grade > best_grade)
						{
							best_grade = grade;
							best_clump_index = iterator.index;
						}
					}
				}

				if (best_clump_index != NONE)
				{
					clump_datum *clump_to_cull = clump_get(best_clump_index);
					clump_to_cull->importance_threshold = clump_to_cull->importance_threshold + 1;
					num_removed = clump_cull_props(best_clump_index, clump_to_cull->importance_threshold);
					if (num_removed > 0)
					{
						finished = true;
					}
#ifdef DEBUG
					error(_error_silent, "... reclaimed %i clump props", num_removed);
#endif
				}
				else
				{
					finished = true;
				}
			}

			if (num_removed > 0)
			{
				result = datum_new(prop_data);
				match_assert(THIS_FILE, 1713, result != NONE);
			}
		}

#ifdef DEBUG
		if (result == NONE)
		{
			error(_error_silent, "AI WARNING: FAILED to allocate clump prop (tell damian!)...");
		}
#endif
	}
	return result;
}

static short clump_cull_props(long clump_index, short min_importance)
{
	clump_datum *clump = clump_get(clump_index);
	short num_removed = 0;
	prop_datum *prop;
	clump_prop_iterator iterator;

	clump_prop_iterator_new(&iterator, clump_index);
	while ((prop = clump_prop_iterator_next(&iterator)) != NULL)
	{
		if (prop->importance < min_importance)
		{
			clump_delete_prop(clump, iterator.index);
			num_removed++;
		}
	}
	return num_removed;
}

long clump_new_prop(clump_datum *clump, prop_datum *original)
{
	long prop_index = NONE;
	prop_datum prop_copy = *original;

	prop_index = clump_new_prop_internal(clump, original->importance);
	if (prop_index != NONE)
	{
		prop_datum *new_prop = PROP_GET(prop_index);
		clump_new_prop_init(clump, new_prop, prop_copy.type, prop_copy.importance, prop_copy.object_index);
		clump_new_prop_absorb(new_prop, &prop_copy);
	}
	return prop_index;
}

static void clump_new_prop_absorb(prop_datum *new_prop, prop_datum *old_prop)
{
	new_prop->status = old_prop->status;
	new_prop->damage_inflicted = old_prop->damage_inflicted;
	new_prop->damage_sustained = old_prop->damage_sustained;
	csmemcpy(&new_prop->state, &old_prop->state, sizeof(prop_state));
	new_prop->current_pursuit_index = old_prop->current_pursuit_index;
	new_prop->num_discarded_areas = old_prop->num_discarded_areas;
	new_prop->pursuit_area = old_prop->pursuit_area;
	csmemcpy(new_prop->discarded_pursuit_areas, old_prop->discarded_pursuit_areas, sizeof(new_prop->discarded_pursuit_areas));
	new_prop->sighted = old_prop->sighted;
	new_prop->vocalized_investigate = old_prop->vocalized_investigate;
	new_prop->vocalized_pursuit = old_prop->vocalized_pursuit;
	new_prop->vocalized_pursuit_failure = old_prop->vocalized_pursuit_failure;
	new_prop->vocalized_remind = old_prop->vocalized_remind;
	new_prop->greeted = old_prop->greeted;
	new_prop->resurrecting = old_prop->resurrecting;
	new_prop->last_fight_vocalize_time = old_prop->last_fight_vocalize_time;
}

long clump_new_prop_ref(long prop_index)
{
	prop_datum *prop = PROP_GET(prop_index);
	long pref_index = datum_new(prop_ref_data);

	if (pref_index != NONE)
	{
		prop_ref_datum *pref = PROP_REF_GET(pref_index);
		pref->awareness = 0.0f;
		pref->refresh_weight = 0;
		pref->tracking_index = NONE;
		pref->stimulus = NONE;
		pref->object_index = prop->object_index;
		pref->type = prop->type;
		pref->status = prop->status;
		pref->prop_index = NONE;
		pref->actor_index = NONE;
		pref->distance = k_real_max;
		pref->visibility = 0;
		pref->actor_next_prop_ref_index = NONE;
		pref->actor_prev_prop_ref_index = NONE;
		pref->clump_next_prop_ref_index = NONE;
		pref->clump_prev_prop_ref_index = NONE;
	}
	return pref_index;
}

__declspec(noinline) void clump_add_prop(clump_datum *clump, long prop_index)
{
	prop_datum *prop = PROP_GET(prop_index);
	actor_datum *actor;
	clump_actor_iterator iterator;

	prop->next_prop_index = clump->first_prop_index;
	clump->first_prop_index = prop_index;

	clump_actor_iterator_new(&iterator, clump);
	while ((actor = clump_actor_iterator_next(&iterator)) != NULL)
	{
		long new_prop_ref_index = clump_new_prop_ref(prop_index);
		if (new_prop_ref_index != NONE)
		{
			clump_add_prop_ref(prop_index, new_prop_ref_index);
			actor_add_prop_ref(iterator.index, new_prop_ref_index);
		}
	}
}

void clump_add_prop_ref(long prop_index, long pref_index)
{
	prop_datum *prop = PROP_GET(prop_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	long first_index = prop->first_prop_ref_index;

	if (first_index != NONE)
	{
		prop_ref_datum *first_pref = PROP_REF_GET(first_index);
		first_pref->clump_prev_prop_ref_index = pref_index;
	}
	pref->clump_next_prop_ref_index = first_index;
	prop->first_prop_ref_index = pref_index;
	pref->prop_index = prop_index;
	match_assert(THIS_FILE, 1885, pref->prop_index != NONE);
	if (!prop_types_compatible(prop->type, pref->type))
	{
		error(_error_silent, "AI WARNING: tried to match prop type %d and pref type %d", prop->type, pref->type);
		match_vassert(THIS_FILE, 1891, false, "AI: Tell Damian about this!");
	}
}

void actor_add_prop_ref(long actor_index, long prop_ref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *prop_ref = PROP_REF_GET(prop_ref_index);
	real_point3d object_position;

	if (actor->meta.first_prop_ref_index != NONE)
	{
		prop_ref_datum *first = PROP_REF_GET(actor->meta.first_prop_ref_index);
		first->actor_prev_prop_ref_index = prop_ref_index;
	}
	prop_ref->actor_next_prop_ref_index = actor->meta.first_prop_ref_index;
	actor->meta.first_prop_ref_index = prop_ref_index;
	prop_ref->actor_index = actor_index;
	object_get_origin(prop_ref->object_index, &object_position);
	prop_ref->distance = distance3d(&object_position, &actor->input.position.body_position);
}

void clump_delete_prop(clump_datum *clump, long prop_index)
{
	bool found = false;
	prop_datum *prop = PROP_GET(prop_index);
	long index = prop->first_prop_ref_index;
	long *pref;
	long next_index;

	while (index != NONE)
	{
		prop_ref_datum *prop_ref = PROP_REF_GET(index);
		next_index = prop_ref->clump_next_prop_ref_index;
		actor_remove_prop_ref(prop_ref);
		clump_remove_prop_ref(prop_ref);
		if (prop_ref->tracking_index != NONE)
		{
			datum_delete(tracking_data, prop_ref->tracking_index);
		}
		datum_delete(prop_ref_data, index);
		index = next_index;
	}

	pref = &clump->first_prop_index;
	while (*pref != NONE)
	{
		prop_datum *tprop = PROP_GET(*pref);
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(*pref) == DATUM_INDEX_TO_ABSOLUTE_INDEX(prop_index))
		{
			*pref = tprop->next_prop_index;
			found = true;
			break;
		}
		pref = &tprop->next_prop_index;
	}
	match_assert(THIS_FILE, 1967, found);
	datum_delete(prop_data, prop_index);
}

void actor_remove_prop_ref(prop_ref_datum *prop_ref)
{
	actor_datum *actor = actor_get(prop_ref->actor_index);
	long pref_index = NONE;

	if (prop_ref->actor_prev_prop_ref_index == NONE)
	{
		prop_ref_datum *first = PROP_REF_GET(actor->meta.first_prop_ref_index);
		match_assert(THIS_FILE, 1985, first == prop_ref);
		pref_index = actor->meta.first_prop_ref_index;
		actor->meta.first_prop_ref_index = prop_ref->actor_next_prop_ref_index;
	}
	else
	{
		prop_ref_datum *prev = PROP_REF_GET(prop_ref->actor_prev_prop_ref_index);
		pref_index = prev->actor_next_prop_ref_index;
		prev->actor_next_prop_ref_index = prop_ref->actor_next_prop_ref_index;
	}
	if (prop_ref->actor_next_prop_ref_index != NONE)
	{
		prop_ref_datum *next = PROP_REF_GET(prop_ref->actor_next_prop_ref_index);
		next->actor_prev_prop_ref_index = prop_ref->actor_prev_prop_ref_index;
	}
	match_assert(THIS_FILE, 2004, pref_index != NONE);
	actor_flush_prop(prop_ref->actor_index, pref_index);
	prop_ref->actor_index = NONE;
	prop_ref->actor_prev_prop_ref_index = NONE;
	prop_ref->actor_next_prop_ref_index = NONE;
}

void clump_remove_prop_ref(prop_ref_datum *prop_ref)
{
	prop_datum *prop = PROP_GET(prop_ref->prop_index);

	if (prop_ref->clump_prev_prop_ref_index == NONE)
	{
		prop_ref_datum *first = PROP_REF_GET(prop->first_prop_ref_index);
		match_assert(THIS_FILE, 2022, first == prop_ref);
		prop->first_prop_ref_index = prop_ref->clump_next_prop_ref_index;
	}
	else
	{
		prop_ref_datum *prev = PROP_REF_GET(prop_ref->clump_prev_prop_ref_index);
		prev->clump_next_prop_ref_index = prop_ref->clump_next_prop_ref_index;
	}
	if (prop_ref->clump_next_prop_ref_index != NONE)
	{
		prop_ref_datum *next = PROP_REF_GET(prop_ref->clump_next_prop_ref_index);
		next->clump_prev_prop_ref_index = prop_ref->clump_prev_prop_ref_index;
	}
	prop_ref->prop_index = NONE;
	prop_ref->clump_prev_prop_ref_index = NONE;
	prop_ref->clump_next_prop_ref_index = NONE;
}

long clump_create_new_prop_ref(long actor_index, long object_index, short importance)
{
	actor_datum *actor_ptr = actor_get(actor_index);
	long pref_index = NONE;

	if (actor_ptr->meta.clump_index != NONE)
	{
		long prop_index;
		prop_ref_datum *pref;
		clump_prop_ref_iterator iterator;
		clump_datum *clump = clump_get(actor_ptr->meta.clump_index);

		prop_index = clump_get_prop_datum(actor_ptr->meta.clump_index, object_index);
		if (prop_index == NONE)
		{
			prop_index = clump_new_prop(clump, object_index);
			if (prop_index != NONE)
			{
				prop_datum *prop = PROP_GET(prop_index);
				prop->importance = importance;
				clump_add_prop(clump, prop_index);
			}
			else
			{
				return NONE;
			}
		}
		match_assert(THIS_FILE, 2065, prop_index != NONE);
		clump_prop_ref_iterator_new(&iterator, prop_index);
		while ((pref = clump_prop_ref_iterator_next(&iterator)) != NULL)
		{
			if (pref->actor_index == actor_index)
			{
				pref_index = iterator.index;
				break;
			}
		}
	}
	return pref_index;
}

static bool clump_prop_acknowledged_by_someone(long prop_index)
{
	bool result = false;
	prop_datum *prop = PROP_GET(prop_index);

	if (prop->status >= _prop_status_acknowledged)
	{
		result = true;
	}
	else
	{
		prop_ref_datum *pref;
		clump_prop_ref_iterator iterator;

		clump_prop_ref_iterator_new(&iterator, prop_index);
		while ((pref = clump_prop_ref_iterator_next(&iterator)) != NULL)
		{
			if (pref->status >= _prop_status_acknowledged)
			{
				result = true;
				break;
			}
		}
	}
	return result;
}

void clump_handle_deleted_object(long deleted_object_index)
{
	bool object_is_swarm = false;
	bool object_is_unit = false;
	clump_iterator clump_iterator;
	long replacement_index = NONE;
	object_datum *object = object_get(deleted_object_index);
	short object_type = (short)object->object.object_identifier.get_type();
	clump_datum *clump;

	if (object_type == _object_type_creature)
	{
		creature_datum *creature = (creature_datum *)object;
		swarm_creature_state *swarm_state = creature->creature.ai_state_type == _ai_creature_state_swarm
			? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(deleted_object_index, creature, &creature->creature.ai_state_storage)
			: NULL;
		if (swarm_state != NULL)
		{
			long swarm_index = swarm_state->swarm_index;
			object_is_swarm = true;
			if (swarm_index != NONE)
			{
				swarm_creature_iterator swarm_iterator;
				swarm_creature_iterator_new(swarm_index, &swarm_iterator);
				while (swarm_creature_iterator_next(&swarm_iterator) != NULL)
				{
					if (swarm_iterator.creature_index != deleted_object_index)
					{
						replacement_index = swarm_iterator.creature_index;
						break;
					}
				}
			}
		}
	}
	else if (FLAG(object_type) & _object_mask_unit)
	{
		object_is_unit = true;
	}

	{
		clump_iterator_new(&clump_iterator);
		while ((clump = clump_iterator_next(&clump_iterator)) != NULL)
		{
			bool found = false;
			prop_datum *prop;
			clump_prop_iterator prop_iterator;

			clump_prop_iterator_new(&prop_iterator, clump_iterator.index);
			while ((prop = clump_prop_iterator_next(&prop_iterator)) != NULL)
			{
				bool destroy = false;
				if (prop->object_index == deleted_object_index)
				{
					found = true;
					if (replacement_index != NONE)
					{
						match_assert(THIS_FILE, 2201, replacement_index != deleted_object_index);
						prop->object_index = replacement_index;
						destroy = false;
					}
					else
					{
						clump_delete_prop(clump, prop_iterator.index);
						destroy = true;
					}
				}
				else if (prop->state.vehicle_index == deleted_object_index)
				{
					prop->state.vehicle_index = NONE;
					prop->state.dangerous_vehicle_driver = false;
					prop->state.vehicle_gunner = false;
				}
				if (!destroy && object_is_swarm && prop->swarm)
				{
					prop_ref_datum *pref;
					clump_prop_ref_iterator pref_iterator;

					clump_prop_ref_iterator_new(&pref_iterator, prop_iterator.index);
					while ((pref = clump_prop_ref_iterator_next(&pref_iterator)) != NULL)
					{
						if (pref->object_index == deleted_object_index)
						{
							match_assert(THIS_FILE, 2230, replacement_index != NONE);
							pref->object_index = replacement_index;
							found = true;
						}
					}
				}
				if (found && !object_is_unit)
				{
					break;
				}
			}
		}
	}

	if (object->object.object_identifier.get_type() == _object_type_vehicle)
	{
		tracking_datum *track;
		tracking_datum_iterator iterator;

		tracking_datum_iterator_new(&iterator);
		while ((track = tracking_datum_iterator_next(&iterator)) != NULL)
		{
			if (track->state.vehicle_index == deleted_object_index)
			{
				track->state.vehicle_index = NONE;
			}
		}
	}
}

long clump_get_prop_datum(long clump_index, long object_index)
{
	long object_actor_index;
	clump_prop_iterator iterator;
	long result;
	object_datum *object;
	prop_datum *prop;

	result = NONE;
	object = object_get(object_index);
	object_actor_index = NONE;
	if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_datum *creature = (creature_datum *)object;
		swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm
			? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(object_index, creature, &creature->creature.ai_state_storage)
			: NULL;
		if (creature_state != NULL)
		{
			object_actor_index = creature_state->actor_index;
		}
	}

	clump_prop_iterator_new(&iterator, clump_index);
	while ((prop = clump_prop_iterator_next(&iterator)) != NULL)
	{
		if (prop->object_index == object_index
			|| (prop->swarm && object_actor_index != NONE && object_actor_index == prop->actor_index))
		{
			result = iterator.index;
			break;
		}
	}
	return result;
}

void actor_remove_unacknowledged_prop_refs(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref;
	actor_prop_ref_iterator pref_iterator;

	match_assert(THIS_FILE, 2308, actor->meta.clump_index == NONE);
	actor_prop_ref_iterator_new(&pref_iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&pref_iterator)) != NULL)
	{
		if (pref->status <= _prop_status_unacknowledged)
		{
			match_assert(THIS_FILE, 2316, pref->tracking_index==NONE);
			actor_remove_prop_ref(pref);
			datum_delete(prop_ref_data, pref_iterator.index);
		}
	}
}

long clump_get_clump_prop(long clump_index, long object_index)
{
	clump_datum *clump = clump_get(clump_index);
	long result = NONE;
	long prop_index = clump->first_prop_index;

	while (prop_index != NONE)
	{
		prop_datum *prop = PROP_GET(prop_index);
		if (prop->object_index == object_index)
		{
			result = prop_index;
			break;
		}
		prop_index = prop->next_prop_index;
	}
	return result;
}

void clump_reset_state(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->behavior_state = _clump_state_idle;
	clump->behavior_state_timer = 0;
}

void clump_reset_combat_state(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->enemy_sighted_vocalized = false;
}

short clump_state_idle_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	clump_datum *clump = clump_get(clump_index);

	clump->death_count = 0;
	return NONE;
}

short clump_state_postcombat_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	clump_datum *clump = clump_get(clump_index);

	if (game_ticks_to_seconds((real)(game_time_get() - clump->behavior_state_timer)) > 30.0f)
	{
		clump_reset_combat_state(clump_index);
		return _clump_state_idle;
	}
	return NONE;
}

short clump_state_searching_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	short result = NONE;

	if (cumulative_state_array[_prop_class_disregarded_orphan] == 0.0f)
	{
		result = _clump_state_postcombat;
	}
	return result;
}

bool clump_state_searching_override(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	return cumulative_state_array[_prop_class_inspected_orphan] > 0.0;
}

short clump_state_attacking_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	short result = NONE;

	if (cumulative_state_array[_prop_class_disregarded_orphan] == 0.0)
	{
		result = _clump_state_postcombat;
	}
	else if (cumulative_state_array[_prop_class_certain_orphan] == 0.0f)
	{
		result = _clump_state_searching;
	}
	return result;
}

bool clump_state_attacking_override(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	return cumulative_state_array[_prop_class_certain_orphan] > 0.0;
}

bool clump_request_grenade_throw(long actor_index, long clump_index)
{
	bool result = false;

	if (clump_index != NONE)
	{
#ifdef DEBUG
		clump_datum *clump = clump_get(clump_index);
		clump->grenade_throw_actor_index = actor_index;
		clump->grenade_throw_request_time = game_time_get();
#endif
		result = true;
	}
	return result;
}

void clump_notify_grenade_throw(long actor_index, long clump_index)
{
	if (clump_index != NONE)
	{
		clump_datum *clump = clump_get(clump_index);
		clump->last_grenade_throw_time = game_time_get();
	}
}

void clump_notify_death(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	clump->death_count++;
}

bool clump_prop_found_allow_vocalization(long actor_index, long clump_index, long prop_index)
{
	bool result = true;

	if (clump_index != NONE)
	{
		result = !clump_dialogue_team_prop_immediate(clump_index, prop_index, actor_index);
	}
	return result;
}

bool clump_dialogue_team_prop_immediate(long clump_index, long prop_index, long actor_index)
{
	bool immediate = clump_prop_immediate(clump_index, prop_index, actor_index);

	if (!immediate)
	{
		clump_iterator iterator;
		clump_datum *clump = clump_get(clump_index);
		short dialogue_team_index = dialogue_team_get(clump->team_index);
		prop_datum *prop;

		prop = PROP_GET(prop_index);
		clump_iterator_new(&iterator);
		while ((clump = clump_iterator_next(&iterator)) != NULL)
		{
			if (clump_index != iterator.index && dialogue_team_index == dialogue_team_get(clump->team_index))
			{
				long other_prop_index = clump_get_clump_prop(iterator.index, prop->object_index);
				if (other_prop_index != NONE && clump_prop_immediate(iterator.index, other_prop_index, NONE))
				{
					immediate = true;
					break;
				}
			}
		}
	}
	return immediate;
}

static bool clump_prop_immediate(long clump_index, long prop_index, long actor_index)
{
	bool result = false;
	prop_ref_datum *pref;
	clump_prop_ref_iterator iterator;

	clump_prop_ref_iterator_new(&iterator, prop_index);
	while ((pref = clump_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->status >= _prop_status_acknowledged
			&& pref->status <= _prop_status_becoming_orphaned
			&& pref->actor_index != actor_index)
		{
			result = true;
			break;
		}
	}
	return result;
}

bool clump_prop_search_allow_vocalization(long actor_index, long clump_index, long prop_index)
{
	bool result = false;
	prop_datum *prop = PROP_GET(prop_index);

	if (!prop->vocalized_pursuit_failure)
	{
		if (object_get(prop->object_index)->object.damage_flags.test(_object_dead_bit))
		{
			result = false;
		}
		else if (clump_index != NONE)
		{
			clump_datum *clump = clump_get(clump_index);
			if (!game_team_is_enemy(clump->team_index, _campaign_team_player))
			{
				result = true;
				{
					long current_time = game_time_get();
					c_data_iterator<player_datum> player_iterator;

					player_iterator.begin(player_data);
					while (player_iterator.next())
					{
						ai_player_state *player_state = ai_player_state_get(player_iterator.get_index());
						if (player_state != NULL && current_time - player_state->last_shooting_time < game_seconds_integer_to_ticks(1))
						{
							result = false;
						}
					}
				}

				if (result)
				{
					actor_datum *actor;
					clump_actor_iterator iterator;

					clump_actor_iterator_new(&iterator, clump_index);
					while ((actor = clump_actor_iterator_next(&iterator)) != NULL)
					{
						if (actor->target.target_prop_index != NONE)
						{
							prop_ref_datum *pref = PROP_REF_GET(actor->target.target_prop_index);
							if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
							{
								result = false;
								break;
							}
						}
					}
				}
			}
			else
			{
				result = !clump_dialogue_team_prop_immediate(clump_index, prop_index, actor_index);
			}
		}
	}
	return result;
}

short clump_calculate_postombat_result(long clump_index)
{
	short clump_dialogue_team;
	real dead_count;
	real living_count;
	clump_iterator iterator;
	clump_datum *clump = clump_get(clump_index);
	short result;

	living_count = 0.0f;
	dead_count = 0.0f;
	clump_dialogue_team = dialogue_team_get(clump->team_index);
	clump_iterator_new(&iterator);
	while ((clump = clump_iterator_next(&iterator)) != NULL)
	{
		if (dialogue_team_get(clump->team_index) == clump_dialogue_team)
		{
			living_count += (real)clump->num_members;
			dead_count += (real)clump->death_count;
		}
	}
	if (dead_count < 0.2f * living_count)
	{
		result = _clump_postcombat_won;
	}
	else if (dead_count < 0.8f * living_count)
	{
		result = _clump_postcombat_neutral;
	}
	else
	{
		result = _clump_postcombat_lost;
	}
	return result;
}

void clump_actor_iterator_new(clump_actor_iterator *iterator, long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	iterator->next_index = clump->first_actor_index;
}

void clump_actor_iterator_new(clump_actor_iterator *iterator, clump_datum *clump)
{
	iterator->next_index = clump->first_actor_index;
}

actor_datum *clump_actor_iterator_next(clump_actor_iterator *iterator)
{
	actor_datum *result = NULL;

	if (iterator->next_index != NONE)
	{
		result = actor_get(iterator->next_index);
		match_assert(THIS_FILE, 2837, result);
		iterator->index = iterator->next_index;
		iterator->next_index = result->meta.clump_next_actor_index;
	}
	return result;
}

void clump_prop_iterator_new(clump_prop_iterator *iterator, long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	iterator->next_index = clump->first_prop_index;
}

prop_datum *clump_prop_iterator_next(clump_prop_iterator *iterator)
{
	prop_datum *result = NULL;

	if (iterator->next_index != NONE)
	{
		result = PROP_GET(iterator->next_index);
		match_assert(THIS_FILE, 2859, result);
		iterator->index = iterator->next_index;
		iterator->next_index = result->next_prop_index;
	}
	return result;
}

void clump_iterator_new(clump_iterator *iterator)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(clump_data);
	}
}

clump_datum *clump_iterator_next(clump_iterator *iterator)
{
	clump_datum *clump = NULL;

	if (ai_globals->ai_initialized_for_map)
	{
		if (iterator->iterator.next())
		{
			clump = iterator->iterator.get_datum();
		}
		iterator->index = iterator->iterator.get_index();
	}
	return clump;
}

void actor_prop_ref_iterator_new(actor_prop_ref_iterator *iterator, long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	iterator->next_index = actor->meta.first_prop_ref_index;
}

prop_ref_datum *actor_prop_ref_iterator_next(actor_prop_ref_iterator *iterator)
{
	prop_ref_datum *result = NULL;

	if (iterator->next_index != NONE)
	{
		result = PROP_REF_GET(iterator->next_index);
		iterator->index = iterator->next_index;
		iterator->next_index = result->actor_next_prop_ref_index;
	}
	return result;
}

void clump_prop_ref_iterator_new(clump_prop_ref_iterator *iterator, long prop_index)
{
	prop_datum *prop = PROP_GET(prop_index);
	iterator->next_index = prop->first_prop_ref_index;
}

prop_ref_datum *clump_prop_ref_iterator_next(clump_prop_ref_iterator *iterator)
{
	prop_ref_datum *result = NULL;

	if (iterator->next_index != NONE)
	{
		result = PROP_REF_GET(iterator->next_index);
		iterator->index = iterator->next_index;
		iterator->next_index = result->clump_next_prop_ref_index;
	}
	return result;
}

short clump_num_props(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	short res = 0;
	long next_index = clump->first_prop_index;

	while (next_index != NONE)
	{
		prop_datum *prop;
		res++;
		prop = PROP_GET(next_index);
		next_index = prop->next_prop_index;
	}
	return res;
}
