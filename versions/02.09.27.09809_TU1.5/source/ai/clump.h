#ifndef __CLUMP_H__
#define __CLUMP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- constants */

enum e_clump_importance
{
	_clump_importance_ignore = 0,
	_clump_importance_minimal,
	_clump_importance_moderate,
	_clump_importance_extreme,
	_clump_importance_no_props_allowed,
	NUMBER_OF_CLUMP_IMPORTANCES
};

enum
{
	_clump_state_idle = 0,
	_clump_state_postcombat,
	_clump_state_searching,
	_clump_state_attacking,
	k_clump_state_count
};

enum
{
	_scared_by_leader_check_timer = 0,
	k_clump_behavior_check_timer_count
};

enum
{
	_clump_postcombat_neutral = 0,
	_clump_postcombat_won,
	_clump_postcombat_lost,
	k_clump_postcombat_types
};

/* ---------- macros */

#define clump_get(index) (DATUM_GET(clump_data, index, clump_datum))

/* ---------- forward declarations */

struct actor_datum;
struct prop_datum;
struct prop_ref_datum;
struct prop_state;

/* ---------- types */

struct clump_datum
{
	short identifier;
	real_point3d position;
	short num_members;
	short team_index;
	long first_prop_index;
	long first_actor_index;
	bool active;
	short refresh_timer;
	long last_active_time;
	short importance_threshold;
	short behavior_state;
	long behavior_state_timer;
	real max_clump_perception_distance;
	bool enemy_sighted_vocalized;
	long last_new_enemy_sighted_time;
	long last_relevance_time;
	bool contains_disposable;
	short death_count;
	long last_grenade_throw_time;
	long grenade_throw_actor_index;
	long grenade_throw_request_time;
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

/* ---------- prototypes */

void clump_notify_grenade_throw(long actor_index, long clump_index);
void actor_prop_ref_iterator_new(actor_prop_ref_iterator *iterator, long actor_index);
prop_ref_datum *actor_prop_ref_iterator_next(actor_prop_ref_iterator *iterator);
void clump_actor_iterator_new(clump_actor_iterator *iterator, long clump_index);
void clump_actor_iterator_new(clump_actor_iterator *iterator, clump_datum *clump);
actor_datum *clump_actor_iterator_next(clump_actor_iterator *iterator);
void clump_mark_relevance(long clump_index);
void clump_notify_sighted_new_prop(long clump_index, long prop_index, bool scary, bool *enemy, bool *first_sighted_enemy, bool *allow_vocalization);
bool clump_prop_found_allow_vocalization(long actor_index, long clump_index, long prop_index);
void clump_activate(long clump_index);
void clump_remove_actor(long clump_index, long actor_index);
void clump_notify_death(long clump_index);
void clump_iterator_new(clump_iterator *iterator);
clump_datum *clump_iterator_next(clump_iterator *iterator);
void clumps_initialize(void);
void clumps_dispose(void);
void clumps_initialize_for_new_map(void);
void clumps_dispose_from_old_map(void);
void clumps_create_for_new_map(void);
void clumps_update(void);
void clump_handle_deleted_object(long deleted_object_index);
void clump_prop_iterator_new(clump_prop_iterator *iterator, long clump_index);
prop_datum *clump_prop_iterator_next(clump_prop_iterator *iterator);
void clump_prop_ref_iterator_new(clump_prop_ref_iterator *iterator, long prop_index);
prop_ref_datum *clump_prop_ref_iterator_next(clump_prop_ref_iterator *iterator);
long clump_get_clump_prop(long clump_index, long object_index);
short clump_num_props(long clump_index);
short clump_calculate_postombat_result(long clump_index);
bool clump_request_grenade_throw(long actor_index, long clump_index);
bool clump_prop_search_allow_vocalization(long actor_index, long clump_index, long prop_index);
void clumps_update_state(void);
void clump_add_actor(long clump_index, long actor_index);
void actor_remove_prop_ref(prop_ref_datum *prop_ref);
void clump_remove_prop_ref(prop_ref_datum *prop_ref);
long clump_create_new_prop_ref(long actor_index, long object_index, short importance);
void clump_prop_acknowledge(prop_datum *prop, prop_state const *state);
void clump_reset_state(long clump_index);
void clump_update_behavior_state(long clump_index);

/* ---------- globals */

extern short global_clump_state_combat_status_mapping[k_clump_state_count];
extern s_data_array *clump_data;
extern char *clump_state_names[k_clump_state_count];
extern char *salience_names[NUMBER_OF_CLUMP_IMPORTANCES];

#endif // __CLUMP_H__
