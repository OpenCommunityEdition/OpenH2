#ifndef __CLUMP_H__
#define __CLUMP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

enum e_clump_importance
{
	_clump_importance_ignore = 0,
	_clump_importance_minimal,
	_clump_importance_moderate,
	_clump_importance_extreme,
	NUMBER_OF_CLUMP_IMPORTANCES
};

enum
{
	_clump_state_idle = 0,
	_clump_state_guarding,
	_clump_state_regroup,
	_clump_state_postcombat,
	_clump_state_searching,
	_clump_state_attacking_nondefinite,
	_clump_state_attacking_definite,
	_clump_state_ambush,
	k_clump_state_count
};

enum
{
	_scared_by_leader_check_timer = 0,
	k_clump_behavior_check_timer_count
};

/* ---------- macros */

#define clump_get(index) (DATUM_GET(clump_data, index, clump_datum))

/* ---------- forward declarations */

struct actor_datum;
struct prop_datum;
struct prop_ref_datum;
struct prop_state;
struct temp_prop;

/* ---------- types */

struct clump_datum
{
	short identifier;
	real_point3d position;
	short num_members;
	short team_index;
	long first_prop_index;
	unsigned long pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	long unknown58;
	long first_actor_index;
	bool active;
	short refresh_timer;
	long last_active_time;
	short behavior_state;
	long behavior_state_timer;
	long last_grenade_throw_time;
	long grenade_throw_actor_index;
	long grenade_throw_request_time;
	long last_joint_behavior_time;
	long behavior_check_timer[k_clump_behavior_check_timer_count];
};

struct clump_iterator
{
	c_data_iterator<clump_datum> iterator;
	long index;
};

struct clump_prop_iterator
{
	clump_datum *clump;
	long index;
	long next_index;
};

struct clump_actor_iterator
{
	long index;
	long next_index;
};

struct actor_prop_ref_iterator
{
	long index;
	long next_index;
};

struct clump_prop_ref_iterator
{
	long index;
	long next_index;
};

/* ---------- prototypes/CLUMP.CPP */

void clumps_initialize(void);
void clumps_initialize_for_new_map(void);
void clumps_create_for_new_map(void);
void clumps_dispose(void);
void clumps_dispose_from_old_map(void);
void clumps_update(void);
void clump_remove_dead_references(long clump_index);
void clump_update_activation(long clump_index);
void clump_activate(long clump_index);
void clump_deactivate(long clump_index);
void clumps_update_state(void);
void clump_update_position(long clump_index);
void clumps_update_actor_membership(void);
real score_clump(actor_datum *actor, clump_datum *clump);
void cull_dead_clumps(void);
long new_clump(real_point3d *origin, short team_index);
void clump_delete(long clump_index);
void clump_add_actor(long clump_index, long actor_index);
void clump_remove_actor(long clump_index, long actor_index);
void clump_absorb_memory(long to_index, long from_index);
void clump_update_perception(long clump_index);
void recursive_clump_consider_object(long object_index, clump_datum *clump, temp_prop *prop_list, short *prop_list_count);
short clump_consider_object(long object_index, clump_datum *clump, short existing_prop_index, temp_prop *prop);
void clump_refresh_props(long clump_index);
void clump_new_prop_init(clump_datum *clump, prop_datum *prop);
long clump_new_prop(clump_datum *clump, long object_index);
long clump_new_prop(clump_datum *clump, temp_prop *tprop);
long clump_new_prop(clump_datum *clump, prop_datum *original);
long clump_new_prop_ref(long prop_index);
void clump_add_prop(clump_datum *clump, long prop_index);
void clump_add_prop_ref(long prop_index, long pref_index);
void actor_add_prop_ref(long actor_index, long prop_ref_index);
void clump_delete_prop(clump_datum *clump, long prop_index);
void actor_remove_prop_ref(prop_ref_datum *prop_ref);
void clump_remove_prop_ref(prop_ref_datum *prop_ref);
long clump_create_new_prop_ref(long actor_index, long object_index, short importance);
void clump_prop_acknowledge(prop_datum *prop, prop_state const *state);
long clump_get_prop_datum(long clump_index, long object_index);
void actor_remove_unacknowledged_prop_refs(long actor_index);
long clump_get_clump_prop(long clump_index, long object_index);
void clump_reset_state(long clump_index);
void clump_update_state(long clump_index);
short clump_state_idle_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_guarding_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_postcombat_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_regroup_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_searching_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
bool clump_state_searching_override(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_attacking_nondefinite_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_attacking_definite_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
bool clump_state_attacking_definite_override(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_ambush_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
bool clump_request_grenade_throw(long actor_index, long clump_index);
void clump_notify_grenade_throw(long actor_index, long clump_index);
void clump_actor_iterator_new(clump_actor_iterator *iterator, long clump_index);
void clump_actor_iterator_new(clump_actor_iterator *iterator, clump_datum *clump);
actor_datum *clump_actor_iterator_next(clump_actor_iterator *iterator);
void clump_prop_iterator_new(clump_prop_iterator *iterator, long clump_index);
prop_datum *clump_prop_iterator_next(clump_prop_iterator *iterator);
void clump_iterator_new(clump_iterator *iterator);
clump_datum *clump_iterator_next(clump_iterator *iterator);
void actor_prop_ref_iterator_new(actor_prop_ref_iterator *iterator, long actor_index);
prop_ref_datum *actor_prop_ref_iterator_next(actor_prop_ref_iterator *iterator);
void clump_prop_ref_iterator_new(clump_prop_ref_iterator *iterator, long prop_index);
prop_ref_datum *clump_prop_ref_iterator_next(clump_prop_ref_iterator *iterator);
short clump_num_props(long clump_index);

/* ---------- globals */

extern short global_clump_state_combat_status_mapping[k_clump_state_count];
extern s_data_array *clump_data;
extern char *clump_state_names[k_clump_state_count];

#endif // __CLUMP_H__
