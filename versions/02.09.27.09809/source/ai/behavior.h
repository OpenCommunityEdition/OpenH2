#ifndef __BEHAVIOR_H__
#define __BEHAVIOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- forward declarations */

class Joint_primitive_behavior;

struct behavior_state;
struct flee_state_data;
struct formation_data;
struct vehicle_state_data;

/* ---------- constants */

enum
{
	k_behavior_names_count = 160
};

/* the index of a behavior in global_behavior_list; the gaps are the titles of the groups in behavior_names */
enum e_behavior
{
	_root_behavior = 1,
	_null_behavior,
	_null_discrete_behavior,
	_obey_behavior,
	_guard_behavior,
	_follow_behavior,
	_ready_behavior,
	_smash_obstacle_impulse,
	_destroy_obstacle_behavior,
	_perch_behavior,
	_coverfriend_behavior,
	_blind_panic_behavior,

	_engage_behavior = 14,
	_fight_behavior,
	_melee_charge_behavior,
	_melee_leaping_charge_behavior,
	_surprise_behavior,
	_grenade_impulse,
	_anti_vehicle_grenade_impulse,
	_stalk_behavior,
	_berserk_wander_impulse,

	_last_man_berserk_impulse = 24,
	_stuck_with_grenade_berserk_impulse,

	_presearch_behavior = 27,
	_presearch_uncover_impulse,
	_destroy_cover_behavior,
	_suppress_behavior,
	_grenade_uncover_impulse,
	_leap_on_cover_behavior,

	_search_behavior = 34,
	_uncover_behavior,
	_investigate_behavior,
	_pursuit_sync_behavior,
	_find_pursuit_behavior,
	_postsearch_behavior,
	_coverme_investigate_impulse,

	_self_preservation_behavior = 42,
	_cover_behavior,
	_cover_peek_behavior,
	_avoid_behavior,
	_evasion_impulse,
	_dive_impulse,
	_danger_cover_impulse,
	_danger_crouch_impulse,
	_proximity_melee_impulse,
	_proximity_self_preserve_impulse,
	_unreachable_enemy_self_preservation_impulse,
	_scary_target_self_preservation_impulse,
	_emerge_behavior,

	_retreat_behavior = 56,
	_retreat_grenade_impulse,
	_flee_behavior,
	_cower_behavior,
	_low_shield_retreat_impulse,
	_scary_target_retreat_impulse,
	_leader_dead_retreat_impulse,
	_peer_dead_retreat_impulse,
	_danger_retreat_impulse,
	_proximity_retreat_impulse,
	_charge_when_cornered_impulse,
	_surprise_retreat_impulse,
	_overheated_weapon_retreat_impulse,

	_ambush_behavior = 70,
	_coordinated_ambush_behavior,
	_proximity_ambush_impulse,
	_vulnerable_enemy_ambush_impulse,
	_nowhere_to_run_ambush_impulse,

	_vehicle_behavior = 76,
	_vehicle_entry_impulse,
	_vehicle_reentry_impulse,
	_vehicle_entry_engage_impulse,
	_board_behavior,
	_vehicle_fight_behavior,
	_vehicle_charge_behavior,
	_vehicle_ram_behavior,
	_vehicle_cover_behavior,
	_damage_vehicle_cover_impulse,
	_exposed_rear_cover_impulse,
	_player_endangered_cover_impulse,
	_vehicle_avoid_behavior,
	_vehicle_pickup_behavior,
	_pickup_player_behavior,
	_vehicle_exit_impulse,
	_danger_vehicle_exit_impulse,
	_vehicle_flip_behavior,
	_vehicle_turtle_impulse,
	_vehicle_engage_patrol_impulse,
	_vehicle_engage_wander_impulse,

	_postcombat_behavior = 98,
	_postpostcombat_behavior,
	_check_friend_behavior,
	_shoot_corpse_behavior,
	_postcombat_approach_behavior,

	_alert_behavior = 104,

	_idle_behavior = 106,
	_wander_behavior,
	_flight_wander_behavior,
	_patrol_behavior,
	_sleep_impulse,

	_bugger_group_uncover_behavior = 112,

	_swarm_root_behavior = 114,
	_swarm_attack_behavior,
	_support_attack_behavior,
	_infect_impulse,
	_swarm_scatter_behavior,
	_flood_eject_parasite_behavior,
	_flood_self_preservation_behavior,
	_juggernaut_flurry_behavior,

	_sentinel_enforcer_weapon_control_impulse = 123,
	_grapple_behavior,

	_formation_behavior = 126,
	_scared_by_leader_behavior,
	_stunned_behavior,
	_cure_isolation_behavior,
	_deploy_turret_behavior,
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

/* where a stimulus child goes, relative to the regular child it is attached to */
enum e_child_entry_type
{
	_child_entry_pre = 0,
	_child_entry_replace,
	_child_entry_post
};

/* child_entry.timer_index: a behavior check timer, or one of these */
enum
{
	_child_entry_timer_none = NONE,
	_child_entry_timer_once = -2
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

	Behavior(
		short index,
		short type,
		long condition_flags,
		short (*get_desire)(long),
		short (*next)(long, behavior_state *, behavior_state *),
		bool (*activate)(long, behavior_state *),
		void (*deactivate)(long, behavior_state *),
		short parent,
		void (*flush_actor)(long, behavior_state *, long),
		void (*flush_prop)(long, behavior_state *, long),
		void (*flush_object)(long, behavior_state *, long),
		void (*flush_structure_indices)(long, behavior_state *),
		void (*flush_firing_position_indices)(long, behavior_state *, bool),
		void (*behavior_debug)(long, behavior_state *));

	short (*get_desire)(long);
	short (*next)(long, behavior_state *, behavior_state *);
	bool (*activate)(long, behavior_state *);
	void (*deactivate)(long, behavior_state *);
	short parent;
	void (*flush_actor)(long, behavior_state *, long);
	void (*flush_prop)(long, behavior_state *, long);
	void (*flush_object)(long, behavior_state *, long);
	void (*flush_structure_indices)(long, behavior_state *);
	void (*flush_firing_position_indices)(long, behavior_state *, bool);
	void (*behavior_debug)(long, behavior_state *);
	bool joint;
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
		void (*control)(long, behavior_state *),
		void (*flush_actor)(long, behavior_state *, long),
		void (*flush_prop)(long, behavior_state *, long),
		void (*flush_object)(long, behavior_state *, long),
		void (*flush_structure_indices)(long, behavior_state *),
		void (*flush_firing_position_indices)(long, behavior_state *, bool),
		void (*behavior_debug)(long, behavior_state *));

	bool (*perform)(long, behavior_state *);
	void (*update)(long, behavior_state *);
	void (*control)(long, behavior_state *);
};

struct child_entry
{
	short behavior_index;
	bool override;
	short timer_index;
	real seconds;
	child_entry *next;
	short type;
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
		child_entry *children,
		void (*flush_actor)(long, behavior_state *, long),
		void (*flush_prop)(long, behavior_state *, long),
		void (*flush_object)(long, behavior_state *, long),
		void (*flush_structure_indices)(long, behavior_state *),
		void (*flush_firing_position_indices)(long, behavior_state *, bool),
		void (*behavior_debug)(long, behavior_state *));

	short (*decide)(long, short, behavior_state *);
	short num_children;
	child_entry *children;
};

/* ---------- prototypes */

void ai_vehicle_handle_driver_change(long vehicle_index);
void ai_handle_deployed_turret(long actor_index, long deployed_object_index);
void actor_handle_vehicle_entry(long actor_index, long vehicle_index);
void actor_handle_vehicle_exit_start(long actor_index);
void actor_handle_vehicle_exit(long actor_index, long vehicle_index, short seat_index, bool unused);
void ai_player_handle_vehicle_entry(long player_index, long vehicle_index);
void ai_player_handle_vehicle_exit(long player_index, long vehicle_index, short seat_index);
void actor_get_desired_follow_range(long actor_index, long follow_unit_index, real *desired_distance_sq, real *max_distance_sq);
bool pursuit_area_discarded(long prop_index, short zone_index, short area_index);
bool behavior_stimulus_register(long actor_index, short behavior_index, short ticks, short desire, short parent_index, short target_behavior_index, short insertion_type);
bool actor_executing(long actor_index, short behavior_index);
long vehicle_player_occupant(long vehicle_index, long *player_unit_index);
short actor_executing_layer(long actor_index, short behavior_index);
short berserk_get_impulse(long actor_index, behavior_state *new_data);
short behavior_decide_prioritized(long actor_index, short layer, behavior_state *new_state_data);
bool behavior_flee_setup(flee_state_data *flee_data, long actor_index, long flee_from_actor_index, long ticks);
bool behavior_change(long actor_index, short layer, short next, behavior_state *new_data);
void behavior_update(long actor_index);
void behavior_control(long actor_index);
void action_selection(long actor_index);
void mark_executing_behaviors(long actor_index);
void behaviors_initialize(void);
long behavior_build_condition_flags(long actor_index);
long vehicle_get_ultimate_parent(long vehicle_index);
void behavior_vehicle_setup_scripted(long vehicle_index, short seat_index, vehicle_state_data *data);
short behavior_index_by_name(char *name);
void behavior_vehicle_setup_impromptu(long vehicle_index, real attempt_distance, real continue_distance, vehicle_state_data *data);
void behavior_formation_setup(long actor_index, short type, long ai_index, long point_ref, long point_ref_destination, formation_data *formation);
void behavior_deploy_turret_setup(behavior_state *state, long cs_index);

/* ---------- globals */

extern char const *behavior_names[];
extern Behavior_header *global_behavior_list[NUMBER_OF_BEHAVIORS + 1];
extern c_static_flags<k_behavior_names_count> global_style_vector;
extern long g_action_selection_nonce;
extern long global_condition_flags;

extern Behavior_impulse charge_when_cornered_impulse;
extern Behavior_impulse infect_impulse;
extern Behavior_impulse sentinel_enforcer_weapon_control_impulse;
extern Behavior_impulse smash_obstacle_impulse;
extern Joint_primitive_behavior scared_by_leader_behavior;
extern Mutex_group flood_self_preservation_behavior;
extern Mutex_group swarm_root_behavior;
extern Primitive_behavior blind_panic_behavior;
extern Primitive_behavior bugger_group_uncover_behavior;
extern Primitive_behavior flood_eject_parasite_behavior;
extern Primitive_behavior juggernaut_flurry_behavior;
extern Primitive_behavior support_attack_behavior;
extern Primitive_behavior swarm_attack_behavior;
extern Primitive_behavior swarm_scatter_behavior;

#endif // __BEHAVIOR_H__
