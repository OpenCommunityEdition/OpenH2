#ifndef __BEHAVIOR_H__
#define __BEHAVIOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct actor_datum;
struct behavior_state;
struct custom_child_list;
struct flee_state_data;
struct formation_data;
struct vehicle_state_data;

/* ---------- constants */

enum
{
	k_behavior_names_count = 64
};

/* the index of a behavior in global_behavior_list and behavior_names */
enum e_behavior
{
	_root_behavior = 0,
	_null_behavior,
	_obey_behavior,
	_fight_behavior,
	_charge_behavior,
	_melee_charge_behavior,
	_melee_leaping_charge_behavior,
	_vehicle_charge_behavior,
	_guard_behavior,
	_engage_behavior,
	_evasion_impulse,
	_panic_impulse,
	_grenade_impulse,
	_crossfire_behavior,
	_surprise_behavior,
	_self_preservation_behavior,
	_flee_behavior,
	_cover_behavior,
	_avoid_behavior,
	_danger_avoid_impulse,
	_search_behavior,
	_uncover_behavior,
	_investigate_behavior,
	_vehicle_behavior,
	_vehicle_entry_impulse,
	_postcombat_behavior,
	_check_friend_behavior,
	_shoot_corpse_behavior,
	_alert_behavior,
	_idle_behavior,
	_self_preserve_vehicle_exit_impulse,
	_vehicle_switch_seats_impulse,
	_vehicle_pickup_behavior,
	_vehicle_fight_behavior,
	_dive_impulse,
	_grenade_uncover_impulse,
	_follow_behavior,
	_charge_when_cornered_impulse,
	_wander_behavior,
	_patrol_behavior,
	_formation_behavior,
	_danger_cover_impulse,
	_danger_crouch_impulse,
	_scared_by_leader_behavior,
	_find_pursuit_behavior,
	_presearch_behavior,
	_presearch_uncover_impulse,
	_suppress_behavior,
	_stunned_behavior,
	NUMBER_OF_BEHAVIORS
};

enum e_behavior_type
{
	_behavior_type_impulse = 0,
	_behavior_type_mutex,
	_behavior_type_primitive,
	NUMBER_OF_BEHAVIOR_TYPES
};

enum e_desire
{
	_desire_none = 0,
	_desire_possible,
	_desire_interesting,
	_desire_important,
	_desire_very_important,
	_desire_critical,
	_desire_absolutely_critical,
	_desire_always
};

/* what a behavior condition says about the vehicle of the actor */
enum
{
	_vehicle_none = 0,
	_vehicle_driver,
	_vehicle_passenger
};

/* ---------- macros */

/* a behavior has a condition flag for every combat status, then one for every vehicle status: see behavior_build_condition_flags */
#define COMBAT_STATUS_CONDITIONS(first, last) (FLAG((last) + 1) - FLAG(first))
#define VEHICLE_CONDITION(vehicle_status) (FLAG(vehicle_status) << NUMBER_OF_ACTOR_COMBAT_STATUS_LEVELS)
#define ALL_VEHICLE_CONDITIONS (VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver) | VEHICLE_CONDITION(_vehicle_passenger))

#define action_valid(index) VALID_INDEX(index, NUMBER_OF_BEHAVIORS)

#define behavior_allowed(header) \
	((header)->disallowed != action_selection_nonce && \
	 ((header)->condition_flags & global_condition_flags) == global_condition_flags)

#define BEHAVIOR_TIMER_EXPIRED(actor, index, cooldown) \
	((actor)->state.behavior_check_timer[index] == NONE || \
	 (game_time_get() - (actor)->state.behavior_check_timer[index]) > (cooldown) * TICKS_PER_SECOND)

#define BEHAVIOR_TIMER_SET(actor, index) \
	if (VALID_INDEX(index, NUMBER_OF_BEHAVIOR_CHECK_TIMERS)) \
	{ \
		(actor)->state.behavior_check_timer[index] = game_time_get(); \
	}

/* ---------- types */

class Behavior_header
{
public:
	Behavior_header(short index, short type, long condition_flags);

	short index;
	short type;
	long condition_flags;
	long disallowed;
	long executing;
};

class Behavior_impulse :
	public Behavior_header
{
public:
	Behavior_impulse(short index, long condition_flags, short (*get_impulse)(long, behavior_state *));

	short (*get_impulse)(long, behavior_state *);
};

class Behavior :
	public Behavior_header
{
public:
	Behavior(
		short index,
		short type,
		long condition_flags,
		short (*get_desire)(long),
		short (*next)(long, behavior_state *, behavior_state *),
		bool (*activate)(long, behavior_state *),
		void (*deactivate)(long, behavior_state *),
		short parent);

	short (*get_desire)(long);
	short (*next)(long, behavior_state *, behavior_state *);
	bool (*activate)(long, behavior_state *);
	void (*deactivate)(long, behavior_state *);
	short parent;
};

class Primitive_behavior :
	public Behavior
{
public:
	Primitive_behavior(
		short index,
		long condition_flags,
		short (*get_desire)(long),
		short (*next)(long, behavior_state *, behavior_state *),
		bool (*activate)(long, behavior_state *),
		void (*deactivate)(long, behavior_state *),
		short parent,
		bool (*perform)(long, behavior_state *),
		void (*update)(long, behavior_state *),
		void (*control)(long, behavior_state *));

	bool (*perform)(long, behavior_state *);
	void (*update)(long, behavior_state *);
	void (*control)(long, behavior_state *);
};

struct child_entry
{
	short behavior_index;
	bool override;
	short timer_index;
	short ticks;
};

class Mutex_group :
	public Behavior
{
public:
	Mutex_group(
		short index,
		long condition_flags,
		short (*get_desire)(long),
		short (*next)(long, behavior_state *, behavior_state *),
		bool (*activate)(long, behavior_state *),
		void (*deactivate)(long, behavior_state *),
		short parent,
		short (*decide)(long, short, behavior_state *),
		short num_children,
		child_entry *children);

	short (*decide)(long, short, behavior_state *);
	short num_children;
	child_entry *children;
};

/* ---------- prototypes */

void behaviors_initialize(void);
void mark_executing_behaviors(long actor_index);
bool actor_executing(long actor_index, short behavior_index);
short construct_child_list(child_entry **output_children, custom_child_list *custom_child_list, child_entry *default_children, short number_of_default_children);
short behavior_decide_prioritized(long actor_index, short layer, behavior_state *new_state_data);
void test_child_entry(long actor_index, child_entry *child, short *bindex, short *desire, behavior_state *new_state_data);
void action_selection(long actor_index);
short behavior_find_layer(actor_datum *actor, short cur_layer, short child);
bool behavior_change(long actor_index, short layer, short next, behavior_state *new_data);
void verify_behavior_hierarchy(void);
void behavior_log_enter(char *message, short index, bool is_error);
void behavior_log_display(void);
void behavior_log_reset(void);
short behavior_index_by_name(char *name);
short berserk_get_impulse(long actor_index, behavior_state *new_data);
bool behavior_flee_setup(flee_state_data *flee_data, long actor_index, long flee_from_actor_index, long ticks, short panic_type);
void behavior_vehicle_setup_impromptu(long vehicle_index, real attempt_distance, real continue_distance, vehicle_state_data *data);
void behavior_formation_setup(long actor_index, short type, long ai_index, long point_ref, long point_ref_destination, formation_data *formation);

/* ---------- globals */

static short k_behavior_return_none = NONE;
static short k_behavior_return_continue = -2;

extern char const *behavior_names[k_behavior_names_count];
extern Behavior_header *global_behavior_list[NUMBER_OF_BEHAVIORS + 1];
extern unsigned long *global_style_vector;
extern long action_selection_nonce;
extern long current_actions_nonce;
extern long global_condition_flags;

#endif // __BEHAVIOR_H__
