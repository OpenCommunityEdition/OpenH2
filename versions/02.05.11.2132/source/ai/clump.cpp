/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/clump.h"
#include "ai/joint_behavior.h"
#include "ai/props.h"
#include "cache/cache_files.h"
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
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "units/units.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\clump.cpp"

enum
{
	MAXIMUM_NUMBER_OF_CLUMPS = 20,
	MAXIMUM_NUMBER_OF_JOINT_STATES = 20,
	MAX_PROPS_PER_CLUMP = 50,
	k_max_low_importance_props_per_clump = 20,
	k_max_temp_props = 100,
	k_clump_perception_object_mask = _object_mask_unit | _object_mask_projectile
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

static int __cdecl clump_qsort_compare_temp_props(void const *p1, void const *p2);

/* ---------- globals */

s_data_array *clump_data;

clump_state global_clump_states[k_clump_state_count] =
{
	{ _clump_state_idle, NULL, clump_state_idle_next_state },
	{ _clump_state_guarding, NULL, clump_state_guarding_next_state },
	{ _clump_state_regroup, NULL, clump_state_regroup_next_state },
	{ _clump_state_postcombat, NULL, clump_state_postcombat_next_state },
	{ _clump_state_searching, clump_state_searching_override, clump_state_searching_next_state },
	{ _clump_state_attacking_nondefinite, NULL, clump_state_attacking_nondefinite_next_state },
	{ _clump_state_attacking_definite, clump_state_attacking_definite_override, clump_state_attacking_definite_next_state },
	{ _clump_state_ambush, NULL, clump_state_ambush_next_state }
};

short global_clump_state_combat_status_mapping[k_clump_state_count] =
{
	_actor_combat_status_asleep,
	_actor_combat_status_asleep,
	_actor_combat_status_asleep,
	_actor_combat_status_asleep,
	_actor_combat_status_alert,
	_actor_combat_status_active,
	_actor_combat_status_active,
	_actor_combat_status_active
};

char *clump_state_names[k_clump_state_count] =
{
	"Idle",
	"Guarding",
	"Regroup",
	"Postcombat",
	"Searching",
	"Attacking nondefinite",
	"Attacking definite",
	"Ambush"
};

/* ---------- code */

void clumps_initialize(void)
{
	clump_data = game_state_data_new("clump", MAXIMUM_NUMBER_OF_CLUMPS, sizeof(clump_datum));
	match_assert(THIS_FILE, 0x56, clump_data);

	joint_data = game_state_data_new("joint state", MAXIMUM_NUMBER_OF_JOINT_STATES, sizeof(joint_state_datum));
	match_assert(THIS_FILE, 0x59, joint_data);
}

void clumps_initialize_for_new_map(void)
{
	data_make_valid(clump_data);
	data_make_valid(joint_data);
}

void clumps_create_for_new_map(void)
{
}

void clumps_dispose(void)
{
}

void clumps_dispose_from_old_map(void)
{
	data_make_invalid(clump_data);
}

void clumps_update(void)
{
	static profile_section profile_section_ai_clump_update = { "ai_clump_update", NONE, true };

	clump_datum *clump;
	clump_iterator iterator;

	profile_enter(profile_section_ai_clump_update);
	clump_iterator_new(&iterator);
	while ((clump = clump_iterator_next(&iterator)) != NULL)
	{
		if (clump->active)
		{
			clump_remove_dead_references(iterator.index);
		}
	}

	if (game_time_get() % TICKS_PER_SECOND == 0)
	{
		clumps_update_state();
	}
	else if (game_time_get() % (TICKS_PER_SECOND / 10) == 0)
	{
		clump_iterator_new(&iterator);
		short highest_this_tick = 0;
		bool token_used_this_tick = false;

		while ((clump = clump_iterator_next(&iterator)) != NULL)
		{
			if (clump->active)
			{
				if (clump->refresh_timer == ai_globals->highest_clump_refresh_weight && !token_used_this_tick)
				{
					clump_update_perception(iterator.index);
					clump_refresh_props(iterator.index);
					clump_update_state(iterator.index);
					clump->refresh_timer = 0;
					token_used_this_tick = true;
				}
				else
				{
					clump->refresh_timer = clump->refresh_timer + 1;
					if (clump->refresh_timer > highest_this_tick)
					{
						highest_this_tick = clump->refresh_timer;
					}
				}
			}
			else
			{
				clump->refresh_timer = 0;
			}
		}
		ai_globals->highest_clump_refresh_weight = highest_this_tick;
	}
	profile_exit(profile_section_ai_clump_update);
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
		match_assert(THIS_FILE, 0xd4, prop->object_index);
		object = object_try_and_get(prop->object_index);
		if (object == NULL)
		{
			clump_delete_prop(clump, cpit.index);
		}
	}
}

void clump_update_activation(long clump_index)
{
	static profile_section profile_section_ai_clump_update_activation = { "ai_clump_update_activation", NONE, true };

	bool found;
	actor_datum *actor;
	clump_actor_iterator iterator;
	clump_datum *clump;

	profile_enter(profile_section_ai_clump_update_activation);
	clump = clump_get(clump_index);
	if (!clump->active)
	{
		goto done;
	}

	found = false;
	clump_actor_iterator_new(&iterator, clump);
	while ((actor = clump_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.active)
		{
			found = true;
			break;
		}
	}
	if (!found)
	{
		clump_deactivate(clump_index);
	}
	else
	{
		clump->last_active_time = game_time_get();
	}

done:
	profile_exit(profile_section_ai_clump_update_activation);
}

void clump_activate(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->active = true;
}

void clump_deactivate(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->active = false;
	clump->last_active_time = game_time_get() - 1;
}

void clumps_update_state(void)
{
	static profile_section profile_section_ai_clumps_update_state = { "ai_clumps_update_state", NONE, true };

	clump_datum *clump;
	clump_iterator iterator;

	profile_enter(profile_section_ai_clumps_update_state);
	clump_iterator_new(&iterator);
	while ((clump = clump_iterator_next(&iterator)) != NULL)
	{
		if (clump->active)
		{
			clump_update_activation(iterator.index);
			clump_update_position(iterator.index);
		}
	}
	clumps_update_actor_membership();
	cull_dead_clumps();
	profile_exit(profile_section_ai_clumps_update_state);
}

void clump_update_position(long clump_index)
{
	static profile_section profile_section_ai_clump_update_position = { "ai_clump_update_position", NONE, true };

	actor_datum *actor;
	clump_datum *clump;
	clump_actor_iterator a_iterator;

	profile_enter(profile_section_ai_clump_update_position);
	clump = clump_get(clump_index);
	clump->position.x = 0.0f;
	clump->position.y = 0.0f;
	clump->position.z = 0.0f;
	clump->num_members = 0;

	clump_actor_iterator_new(&a_iterator, clump_index);
	while ((actor = clump_actor_iterator_next(&a_iterator)) != NULL)
	{
		add_vectors3d((real_vector3d const *)&actor->input.position.body_position, (real_vector3d const *)&clump->position, (real_vector3d *)&clump->position);
		clump->num_members++;
	}
	if (clump->num_members > 0)
	{
		scale_vector3d((real_vector3d const *)&clump->position, (real)(1.0 / clump->num_members), (real_vector3d *)&clump->position);
	}
	profile_exit(profile_section_ai_clump_update_position);
}

void clumps_update_actor_membership(void)
{
	static profile_section profile_section_ai_clumps_update_membership = { "ai_clumps_update_membership", NONE, true };

	real best_score;
	long best_index;
	actor_datum *actor;
	actor_iterator a_iterator;
	clump_datum *clump;
	clump_iterator c_iterator;

	profile_enter(profile_section_ai_clumps_update_membership);
	actor_iterator_new(&a_iterator, true);
	while ((actor = actor_iterator_next(&a_iterator)) != NULL)
	{
		if (!actor->meta.active)
		{
			continue;
		}

		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (TEST_BIT(unit->object.damage_flags, _object_dead_bit))
		{
			continue;
		}

		clump_iterator_new(&c_iterator);
		best_score = 0.0f;
		best_index = NONE;
		while ((clump = clump_iterator_next(&c_iterator)) != NULL)
		{
			if (clump->team_index != actor->meta.team_index)
			{
				continue;
			}

			real score = score_clump(actor, clump);
			if (score > best_score)
			{
				best_score = score;
				best_index = c_iterator.index;
			}
		}

		if (best_index != NONE)
		{
			if (best_index != actor->meta.clump_index)
			{
				if (actor->meta.clump_index != NONE)
				{
					clump_absorb_memory(best_index, actor->meta.clump_index);
					clump_remove_actor(actor->meta.clump_index, a_iterator.index);
				}
				clump_add_actor(best_index, a_iterator.index);
			}
		}
		else
		{
			long nclump = new_clump(&actor->input.position.body_position, actor->meta.team_index);
			if (nclump != NONE)
			{
				if (actor->meta.clump_index != NONE)
				{
					clump_datum *newclump = clump_get(nclump);
					set_real_vector3d((real_vector3d *)&newclump->position, actor->input.position.body_position.x, actor->input.position.body_position.y, actor->input.position.body_position.z);
					clump_absorb_memory(nclump, actor->meta.clump_index);
					clump_remove_actor(actor->meta.clump_index, a_iterator.index);
				}
				clump_add_actor(nclump, a_iterator.index);
			}
		}
	}
	profile_exit(profile_section_ai_clumps_update_membership);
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

void cull_dead_clumps(void)
{
	clump_datum *clump;
	clump_iterator iterator;

	clump_iterator_new(&iterator);
	while ((clump = clump_iterator_next(&iterator)) != NULL)
	{
		if (clump->num_members == 0)
		{
			clump_delete(iterator.index);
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
			error(_error_silent, "Reallocating clump memory ...");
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
		clump->last_joint_behavior_time = NONE;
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
	match_assert(THIS_FILE, 0x257, actor);

	clump_datum *clump = clump_get(clump_index);
	match_assert(THIS_FILE, 0x25a, clump);

	clump->num_members++;
	actor_remove_unacknowledged_prop_refs(actor_index);
	actor->meta.clump_index = clump_index;
	actor->meta.clump_next_actor_index = clump->first_actor_index;
	clump->first_actor_index = actor_index;
	object_marker_begin();
	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((prop_ref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		long prop_index;
		object_mark_function(prop_ref->object_index);
		prop_index = clump_get_prop_datum(clump_index, prop_ref->object_index);
		if (prop_index != NONE)
		{
			clump_add_prop_ref(prop_index, iterator.index);
		}
		else
		{
			long new_prop_index = clump_get_prop_datum(clump_index, prop_ref->object_index);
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
		if (object_mark_function(prop->object_index))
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

void clump_remove_actor(long clump_index, long actor_index)
{
	clump_datum *clump = clump_get(clump_index);
	long *actor_ref;

	match_assert(THIS_FILE, 0x2b2, clump);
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

void clump_absorb_memory(long to_index, long from_index)
{
	clump_prop_iterator cp_iterator;
	clump_datum *to = clump_get(to_index);
	prop_datum *prop;

	object_marker_begin();
	clump_prop_iterator_new(&cp_iterator, to_index);
	while ((prop = clump_prop_iterator_next(&cp_iterator)) != NULL)
	{
		/* an original bug: this and the next object_index are too short for the salt of the datum */
		short object_index = (short)prop->object_index;
		if (object_try_and_get(object_index) != NULL)
		{
			object_mark_function(object_index);
		}
	}

	clump_prop_iterator_new(&cp_iterator, from_index);
	while ((prop = clump_prop_iterator_next(&cp_iterator)) != NULL)
	{
		short object_index = (short)prop->object_index;
		if (object_try_and_get(object_index) != NULL && object_mark_function(object_index))
		{
			long new_prop_index = clump_new_prop(to, prop);
			if (new_prop_index != NONE)
			{
				clump_add_prop(to, new_prop_index);
			}
			else
			{
				error(_error_silent, "WARNING: Ran out of Clump PROPS!");
			}
		}
	}
	object_marker_end();
}

void clump_update_perception(long clump_index)
{
	static profile_section profile_section_ai_clump_update_perception = { "ai_clump_update_perception", NONE, true };

	prop_datum *prop;
	clump_prop_iterator cp_iterator;
	short num_props;
	temp_prop temp_prop_list[k_max_temp_props];
	short temp_prop_list_size;
	short last;
	short pl_i;
	clump_datum *clump;
	structure_bsp *bsp;
	temp_prop *tp;

	profile_enter(profile_section_ai_clump_update_perception);
	bsp = global_structure_bsp_get();
	clump = clump_get(clump_index);

	csmemset(clump->pvs, 0, BIT_VECTOR_SIZE_IN_LONGS(bsp->clusters.count) * sizeof(unsigned long));
	{
		actor_datum *actor;
		clump_actor_iterator actor_iterator;

		clump_actor_iterator_new(&actor_iterator, clump_index);
		while ((actor = clump_actor_iterator_next(&actor_iterator)) != NULL)
		{
			if (actor->input.position.body_location.cluster_index != NONE)
			{
				unsigned long *cluster_pvs = structure_bsp_get_cluster_pvs(bsp, actor->input.position.body_location.cluster_index);
				bit_vector_or(bsp->clusters.count, cluster_pvs, clump->pvs, clump->pvs);
			}
		}
	}

	temp_prop_list_size = 0;
	object_marker_begin();
	clump_prop_iterator_new(&cp_iterator, clump_index);
	while ((prop = clump_prop_iterator_next(&cp_iterator)) != NULL)
	{
		long object_index = prop->object_index;
		short importance = clump_consider_object(object_index, clump, (short)cp_iterator.index, &temp_prop_list[temp_prop_list_size]);
		if (importance == _clump_importance_ignore)
		{
			clump_delete_prop(clump, cp_iterator.index);
		}
		else
		{
			temp_prop_list_size++;
		}
	}

	{
		s_object_iterator iterator;
		object_datum *object;

		object_iterator_begin(&iterator, k_clump_perception_object_mask, 0);
		while ((object = object_iterator_next(&iterator)) != NULL)
		{
			if (BIT_VECTOR_TEST_FLAG(clump->pvs, object->object.location.cluster_index))
			{
				recursive_clump_consider_object(iterator.index, clump, temp_prop_list, &temp_prop_list_size);
			}
		}
	}
	object_marker_end();

	qsort(temp_prop_list, temp_prop_list_size, sizeof(temp_prop), clump_qsort_compare_temp_props);

	pl_i = 0;
	tp = &temp_prop_list[0];
	num_props = 0;
	last = temp_prop_list_size - 1;
	while (num_props < MAX_PROPS_PER_CLUMP
		&& pl_i < temp_prop_list_size
		&& (tp->importance >= _clump_importance_extreme || num_props < k_max_low_importance_props_per_clump))
	{
		if (tp->existing_prop_index == NONE)
		{
			short prop_index = (short)clump_new_prop(clump, tp);
			if (prop_index == NONE)
			{
				while (temp_prop_list[last].importance < tp->importance)
				{
					if (temp_prop_list[last].existing_prop_index != NONE)
					{
						clump_delete_prop(clump, temp_prop_list[last].existing_prop_index);
						temp_prop_list[last].existing_prop_index = NONE;
						last--;
						prop_index = (short)clump_new_prop(clump, tp);
						match_assert(THIS_FILE, 0x39d, prop_index != NONE);
						break;
					}
					else
					{
						last--;
					}
				}
			}
			if (prop_index != NONE)
			{
				clump_add_prop(clump, prop_index);
				num_props++;
			}
		}
		else
		{
			prop_datum *prop = PROP_GET(tp->existing_prop_index);
			prop->importance = tp->importance;
			if (prop->type != tp->type)
			{
				bool acknowledge = false;
				prop_state const *state = NULL;

				if (global_prop_types[tp->type].acknowledgement_policy == _prop_acknowledge_always)
				{
					acknowledge = true;
				}
				else if (global_prop_types[tp->type].acknowledgement_policy == _prop_acknowledge_once)
				{
					prop_ref_datum *pref;
					clump_prop_ref_iterator pr_iterator;

					clump_prop_ref_iterator_new(&pr_iterator, tp->existing_prop_index);
					while ((pref = clump_prop_ref_iterator_next(&pr_iterator)) != NULL)
					{
						if (pref->status >= _prop_status_acknowledged)
						{
							acknowledge = true;
							if (pref->tracking_index != NONE)
							{
								state = prop_state_get(pref);
							}
							break;
						}
					}
				}
				if (acknowledge)
				{
					clump_prop_acknowledge(prop, state);
				}
				prop->type = tp->type;
			}
			num_props++;
		}
		pl_i++;
		tp = &temp_prop_list[pl_i];
	}

	while (pl_i < temp_prop_list_size)
	{
		if (tp->existing_prop_index != NONE)
		{
			clump_delete_prop(clump, tp->existing_prop_index);
		}
		pl_i++;
		tp = &temp_prop_list[pl_i];
	}
	profile_exit(profile_section_ai_clump_update_perception);
}

static int __cdecl clump_qsort_compare_temp_props(void const *p1, void const *p2)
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
		short importance = clump_consider_object(object_index, clump, NONE, &prop_list[*prop_list_count]);

		if (importance > _clump_importance_ignore)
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

short clump_consider_object(long object_index, clump_datum *clump, short existing_prop_index, temp_prop *prop)
{
	static profile_section profile_section_ai_clump_consider_object = { "ai_clump_consider_object", NONE, true };

	short score = _clump_importance_ignore;
	short type = _prop_type_unused;
	object_datum *object;

	profile_enter(profile_section_ai_clump_consider_object);
	object = object_try_and_get(object_index);
	if (object != NULL && (prop == NULL || object_mark_function(object_index)))
	{
		real_point3d object_position;
		real distance_squared;

		object_get_origin(object_index, &object_position);
		distance_squared = distance_squared3d(&clump->position, &object_position);
		if (distance_squared < 60.0 * 60.0)
		{
			switch (object->object.type)
			{
			case _object_type_biped:
				{
					unit_datum *unit = (unit_datum *)object;
					bool dead = TEST_BIT(unit->object.damage_flags, _object_dead_bit) && unit->unit.feign_death_timer == 0;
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
						team_index = player->team_index;
						is_player = true;
					}
					else
					{
						team_index = object->object.owner_team_index;
					}

					enemy = game_team_is_enemy(team_index, clump->team_index);
					if (dead)
					{
						if (enemy)
						{
							type = _prop_type_enemy_body;
						}
						else
						{
							type = _prop_type_friend_body;
						}
						score = _clump_importance_moderate;
					}
					else if (enemy)
					{
						score = _clump_importance_extreme;
						type = _prop_type_enemy;
					}
					else
					{
						type = _prop_type_friend;
						if (is_player)
						{
							score = _clump_importance_extreme;
						}
					}
				}
				break;
			case _object_type_vehicle:
				score = _clump_importance_minimal;
				type = _prop_type_vehicle;
				break;
			case _object_type_projectile:
				{
					projectile_definition *projectile_definition = projectile_definition_get(object->definition_index);
					if (projectile_definition->projectile.danger_radius > 0.0f)
					{
						projectile_datum *projectile = (projectile_datum *)object;
						if (projectile->object.parent_object_index == NONE || TEST_BIT(projectile->projectile.flags, _projectile_counting_down_bit))
						{
							score = _clump_importance_extreme;
							type = _prop_type_danger_zone;
						}
					}
				}
				break;
			default:
				goto done;
			}

			if (score > 0)
			{
				real distance = square_root(distance_squared);
				score -= (short)(distance / 20.0);
				score = score > 0 ? score : 0;
			}

			if (prop != NULL)
			{
				prop->type = type;
				prop->existing_prop_index = existing_prop_index;
				prop->object_index = object_index;
				prop->importance = score;
			}
		}
	}

done:
	profile_exit(profile_section_ai_clump_consider_object);
	return score;
}

void clump_refresh_props(long clump_index)
{
	static profile_section profile_section_ai_clump_refresh_props_state_refresh = { "ai_clump_refresh_props_state_refresh", NONE, true };
	static profile_section profile_section_ai_clump_refresh_props = { "ai_clump_refresh_props", NONE, true };

	prop_datum *prop;
	clump_prop_iterator cp_iterator;

	profile_enter(profile_section_ai_clump_refresh_props);
	clump_prop_iterator_new(&cp_iterator, clump_index);
	while ((prop = clump_prop_iterator_next(&cp_iterator)) != NULL)
	{
		unit_datum *prop_unit = unit_try_and_get(prop->object_index);
		if (prop_unit != NULL)
		{
			prop->ignore = TEST_BIT(prop_unit->unit.flags, _unit_ignored_by_actors_bit);
			if (prop->player && !game_is_networked() && ai_debug.ignore_player)
			{
				prop->ignore = true;
			}
			if (prop->enemy)
			{
				prop->state.preferred_target = TEST_BIT(prop_unit->unit.flags, _unit_preferred_target_bit);
			}
		}

		prop_type *ptype = &global_prop_types[prop->type];
		if (ptype->update_policy == _prop_update_always && prop->status == _prop_status_acknowledged)
		{
			profile_enter(profile_section_ai_clump_refresh_props_state_refresh);
			prop_state_refresh(&prop->state, prop->object_index, NONE, NULL);
			profile_exit(profile_section_ai_clump_refresh_props_state_refresh);
		}
	}
	profile_exit(profile_section_ai_clump_refresh_props);
}

void clump_new_prop_init(clump_datum *clump, prop_datum *prop)
{
	unit_datum *prop_unit;
	prop_type *ptype;

	prop->next_prop_index = NONE;
	ptype = &global_prop_types[prop->type];
	if (ptype->acknowledgement_policy == _prop_acknowledge_always)
	{
		prop->status = _prop_status_acknowledged;
	}
	else
	{
		prop->status = _prop_status_unacknowledged;
	}
	prop->first_prop_ref_index = NONE;

	prop_unit = unit_try_and_get(prop->object_index);
	if (prop_unit != NULL)
	{
		prop->actor_index = prop_unit->unit.actor_index;
		prop->team_index = prop_unit->object.owner_team_index;
		prop->enemy = game_team_is_enemy(clump->team_index, prop->team_index);
		prop->ally = !prop->enemy;
		prop->player = prop_unit->unit.player_index != NONE;
		prop->swarm = prop_unit->unit.swarm_actor_index != NONE;
	}
	else
	{
		prop->actor_index = NONE;
		prop->team_index = NONE;
		prop->enemy = false;
		prop->ally = false;
		prop->player = false;
		prop->swarm = false;
	}

	prop->state.ally_status_changed = false;
	prop->state.parent_object_index = NONE;
	prop->state.attached_unit_count = 0;
	prop->state.dangerous_vehicle_driver = false;
	prop->state.fighting = false;
	prop->state.dead = false;
	prop->state.flying = false;
	prop->state.in_combat = false;
	prop->state.just_died = false;
	prop->state.last_update_time = NONE;
	prop->state.noncombat = true;
	prop->state.shooting = false;
	prop->state.underwater = false;
	prop->state.vehicle_gunner = false;
	prop->state.vehicle_index = NONE;
	prop->damage_inflicted = 0.0f;
	prop->damage_sustained = 0.0f;
}

long clump_new_prop(clump_datum *clump, long object_index)
{
	temp_prop prop;

	object_marker_begin();
	clump_consider_object(object_index, clump, NONE, &prop);
	object_marker_end();
	return clump_new_prop(clump, &prop);
}

long clump_new_prop(clump_datum *clump, temp_prop *tprop)
{
	long prop_index = datum_new(prop_data);

	if (prop_index != NONE)
	{
		prop_datum *prop = PROP_GET(prop_index);
		prop->importance = tprop->importance;
		prop->type = tprop->type;
		prop->object_index = tprop->object_index;
		clump_new_prop_init(clump, prop);
	}
	return prop_index;
}

long clump_new_prop(clump_datum *clump, prop_datum *original)
{
	long prop_index = datum_new(prop_data);

	if (prop_index != NONE)
	{
		prop_datum *prop = PROP_GET(prop_index);
		prop->importance = original->importance;
		prop->type = original->type;
		prop->object_index = original->object_index;
		prop->status = original->status;
		prop->damage_inflicted = original->damage_inflicted;
		prop->damage_sustained = original->damage_sustained;
		clump_new_prop_init(clump, prop);
		csmemcpy(&prop->state, &original->state, sizeof(prop_state));
	}
	return prop_index;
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
		pref->distance = REAL_MAX;
		pref->actor_next_prop_ref_index = NONE;
		pref->actor_prev_prop_ref_index = NONE;
		pref->clump_next_prop_ref_index = NONE;
		pref->clump_prev_prop_ref_index = NONE;
	}
	return pref_index;
}

void clump_add_prop(clump_datum *clump, long prop_index)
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
	long first_index = prop->first_prop_ref_index;

	if (first_index != NONE)
	{
		prop_ref_datum *first_pref = PROP_REF_GET(first_index);
		first_pref->clump_prev_prop_ref_index = pref_index;
	}

	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	pref->clump_next_prop_ref_index = first_index;
	prop->first_prop_ref_index = pref_index;
	pref->prop_index = prop_index;
	match_assert(THIS_FILE, 0x5c0, pref->prop_index != NONE);
	match_assert(THIS_FILE, 0x5c1, prop->object_index == pref->object_index);
	match_assert(THIS_FILE, 0x5c2, prop_types_compatible(prop->type, pref->type));
}

void actor_add_prop_ref(long actor_index, long prop_ref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *prop_ref = PROP_REF_GET(prop_ref_index);
	real_point3d object_position;

	match_assert(THIS_FILE, 0x5cd, prop_ref);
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
	prop_datum *prop = PROP_GET(prop_index);
	long index = prop->first_prop_ref_index;
	long *pref;
	long next_index;
	bool found;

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

	found = false;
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
	match_assert(THIS_FILE, 0x611, found);
	datum_delete(prop_data, prop_index);
}

void actor_remove_prop_ref(prop_ref_datum *prop_ref)
{
	actor_datum *actor = actor_get(prop_ref->actor_index);
	long pref_index = NONE;

	if (prop_ref->actor_prev_prop_ref_index == NONE)
	{
		prop_ref_datum *first = PROP_REF_GET(actor->meta.first_prop_ref_index);
		match_assert(THIS_FILE, 0x626, first == prop_ref);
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
	if (pref_index != NONE)
	{
		actor_switch_props(prop_ref->actor_index, pref_index, NONE);
	}
	else
	{
		match_assert(THIS_FILE, 0x63b, FALSE);
	}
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
		match_assert(THIS_FILE, 0x64d, first == prop_ref);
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
		match_assert(THIS_FILE, 0x67d, prop_index != NONE);
		clump_prop_ref_iterator_new(&iterator, prop_index);
		while ((pref = clump_prop_ref_iterator_next(&iterator)) != NULL)
		{
			if (pref->actor_index == actor_index)
			{
				pref_index = iterator.index;
				break;
			}
		}
		match_assert(THIS_FILE, 0x68b, pref_index != NONE);
		match_assert(THIS_FILE, 0x68c, pref->prop_index != NONE);
	}
	return pref_index;
}

void clump_prop_acknowledge(prop_datum *prop, prop_state const *state)
{
	prop->status = _prop_status_acknowledged;
	if (state != NULL)
	{
		match_assert(THIS_FILE, 0x69d, &prop->state != state);
		csmemcpy(&prop->state, state, sizeof(prop_state));
	}
	else
	{
		prop_state_refresh(&prop->state, prop->object_index, NONE, NULL);
	}
}

long clump_get_prop_datum(long clump_index, long object_index)
{
	clump_prop_iterator iterator;
	long result = NONE;
	prop_datum *prop;

	clump_prop_iterator_new(&iterator, clump_index);
	while ((prop = clump_prop_iterator_next(&iterator)) != NULL)
	{
		if (prop->object_index == object_index)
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

	match_assert(THIS_FILE, 0x6c4, actor->meta.clump_index == NONE);
	actor_prop_ref_iterator_new(&pref_iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&pref_iterator)) != NULL)
	{
		if (pref->status <= _prop_status_unacknowledged)
		{
			match_assert(THIS_FILE, 0x6ce, pref->tracking_index==NONE);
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

void clump_update_state(long clump_index)
{
	static profile_section profile_section_ai_clump_update_state = { "ai_clump_update_state", NONE, true };

	long c;
	short new_state;
	actor_datum *actor;
	real marray[NUMBER_OF_PROP_CLASSES];
	clump_actor_iterator iterator;
	real carray[NUMBER_OF_PROP_CLASSES];
	clump_datum *clump;

	profile_enter(profile_section_ai_clump_update_state);
	clump = clump_get(clump_index);
	for (c = 0; c < NUMBER_OF_PROP_CLASSES; c++)
	{
		marray[c] = 0.0f;
		carray[c] = 0.0f;
	}
	clump_actor_iterator_new(&iterator, clump_index);
	while ((actor = clump_actor_iterator_next(&iterator)) != NULL)
	{
		short s = actor->situation.highest_prop_class;

		for (long state_index = 0; state_index <= s; state_index++)
		{
			carray[state_index] += 1.0;
		}
		marray[s] += 1.0;
	}
	if (clump->num_members > 0)
	{
		for (long i = 0; i < NUMBER_OF_PROP_CLASSES; i++)
		{
			marray[i] /= (real)clump->num_members;
			carray[i] /= (real)clump->num_members;
		}
	}

	new_state = NONE;
	for (c = k_clump_state_count - 1; c >= 0; c--)
	{
		if (global_clump_states[c].override != NULL
			&& global_clump_states[c].override(clump_index, marray, carray))
		{
			new_state = (short)c;
			break;
		}
	}
	if (new_state == NONE)
	{
		new_state = global_clump_states[clump->behavior_state].next_state(clump_index, marray, carray);
	}
	if (new_state != NONE && new_state != clump->behavior_state)
	{
		clump->behavior_state_timer = game_time_get();
		clump->behavior_state = new_state;
	}
	profile_exit(profile_section_ai_clump_update_state);
}

short clump_state_idle_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	return NONE;
}

short clump_state_guarding_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	return NONE;
}

short clump_state_postcombat_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	clump_datum *clump = clump_get(clump_index);

	if (game_time_get() - clump->behavior_state_timer > 4 * TICKS_PER_SECOND)
	{
		return _clump_state_idle;
	}
	return NONE;
}

short clump_state_regroup_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	clump_datum *clump = clump_get(clump_index);

	if (game_time_get() - clump->behavior_state_timer > 3 * TICKS_PER_SECOND)
	{
		return _clump_state_idle;
	}
	return NONE;
}

short clump_state_searching_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	clump_datum *clump = clump_get(clump_index);

	if (game_time_get() - clump->behavior_state_timer > 8 * TICKS_PER_SECOND)
	{
		return _clump_state_regroup;
	}
	return NONE;
}

bool clump_state_searching_override(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	clump_datum *clump = clump_get(clump_index);
	bool result = clump->behavior_state > _clump_state_searching && cumulative_state_array[_prop_class_inspected_orphan] > 0.0;

	if (result)
	{
		clump->behavior_state_timer = game_time_get();
	}
	return result;
}

short clump_state_attacking_nondefinite_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	return NONE;
}

short clump_state_attacking_definite_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	if (cumulative_state_array[_prop_class_disregarded_orphan] == 0.0)
	{
		return _clump_state_postcombat;
	}
	return NONE;
}

bool clump_state_attacking_definite_override(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	return cumulative_state_array[_prop_class_certain_orphan] > 0.0;
}

short clump_state_ambush_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	return NONE;
}

bool clump_request_grenade_throw(long actor_index, long clump_index)
{
	bool result = false;

	if (clump_index != NONE)
	{
		clump_datum *clump = clump_get(clump_index);
		clump->grenade_throw_actor_index = actor_index;
		clump->grenade_throw_request_time = game_time_get();
		result = true;
	}
	return result;
}

void clump_notify_grenade_throw(long actor_index, long clump_index)
{
	if (clump_index != NONE)
	{
		clump_datum *clump = clump_get(clump_index);
		match_assert(THIS_FILE, 0x7ec, actor_index == clump->grenade_throw_actor_index);
		match_assert(THIS_FILE, 0x7ed, game_time_get() == clump->grenade_throw_request_time);
		clump->last_grenade_throw_time = game_time_get();
	}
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
		match_assert(THIS_FILE, 0x80b, result);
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
		match_assert(THIS_FILE, 0x824, result);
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
	short next_index = (short)clump->first_prop_index;

	while (next_index != NONE)
	{
		prop_datum *prop;
		res++;
		prop = PROP_GET(next_index);
		next_index = (short)prop->next_prop_index;
	}
	return res;
}
