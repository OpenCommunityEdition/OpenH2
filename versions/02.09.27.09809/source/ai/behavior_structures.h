#ifndef __BEHAVIOR_STRUCTURES_H__
#define __BEHAVIOR_STRUCTURES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/firing_positions.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_behavior_state_data_size = 0x34,
	k_maximum_excluded_turret_points = 4
};

enum
{
	_behavior_status_executing = 0,
	_behavior_status_finished,
	_behavior_status_failed
};

enum
{
	_actor_guard_location_none = 0,
	_actor_guard_location_current,
	_actor_guard_location_point,
	_actor_guard_location_firing_position
};

enum
{
	_cure_isolation_flags_attempt_visible_enemy_bit = 0,
	_cure_isolation_flags_attempt_vehicle_bit,
	_cure_isolation_flags_attempt_undirected_bit
};

enum
{
	_vehicle_flip_has_vehicle_bit = 0,
	_vehicle_flip_in_place_bit,
	_vehicle_flip_ready_bit,
	_vehicle_flip_finished_path_bit,
	_vehicle_flip_target_valid_bit
};

enum
{
	_vehicle_state_impromptu_bit = 0,
	_vehicle_state_started_entry_bit,
	_vehicle_state_lock_facing_bit,
	_vehicle_state_find_new_seat_bit,
	_vehicle_state_initialized_bit = 5,
	_vehicle_state_scripted_bit
};

enum
{
	_formation_type_1x_column = 0,
	_formation_type_2x_column,
	_formation_type_3x_column,
	_formation_type_4x_column,
	_formation_type_wall,
	_formation_type_wedge,
	k_formation_type_count
};

/* ---------- types */

struct avoid_state_data
{
	short ticks;
};

struct blind_panic_data
{
	short ticks;
	real_vector3d direction;
};

struct charge_state_data
{
	long charge_start_time;
	short next_charge;
	bool launched_melee_attack;
	bool finished_melee_attack;
	bool aborted_melee_attack;
	char melee_direction;
	bool offhand_melee;
	bool launched_leap;
	bool leap_pending;
	short leap_airborne_timer;
	real_vector2d leap_alignment_vector;
	real leap_horizontal_velocity;
	real leap_vertical_velocity;
	bool advancing;
	bool unable_to_advance;
	bool melee_suicide;
	short melee_ticks_until_dangerous;
	short melee_tackle_ticks_until_dangerous;
	real attack_range;
	real tackle_attack_range;
};

struct cover_state_data
{
	bool initialized;
	bool find_new_firing_position;
	short cover_ticks;
	bool at_cover_point;
	byte unknown5;		/* 0x05 */
	bool finished;
	bool alignment_valid;
	real_vector3d alignment;
	short vocalization_ticks;
	short disallow_position_selection_ticks;
	bool never_finish;
	bool attach_to_cover;
	ai_point3d cover_point;
	char cornering_type;
	bool peeking;
	bool posture_submitted;
	bool reloaded_weapon;
};

struct cover_friend_data
{
	short cover_friend_behavior_index;
	long cover_friend_actor_index;
};

struct cower_data
{
	short forced_ticks;
	short timeout_ticks;
	short vocalization_ticks;
	bool has_approach_point;
	ai_point3d approach_point;
};

struct cure_isolation_data
{
	unsigned long flags;
	bool finished;
};

struct deploy_turret_data
{
	bool turret_deployed;
	long deployed_vehicle_index;
	real_vector3d alignment_vector;
	bool alignment_valid;
	bool scripted_cs_index_valid;
	long scripted_cs_index;
	long excluded_point_refs[k_maximum_excluded_turret_points];
	short excluded_point_count;
};

struct destroy_obstacle_data
{
	bool visible;
};

struct engage_state_data
{
	bool crouch_latched;
};

struct fight_state_data
{
	short firing_position_timer;
	short vocalization_ticks;
	short stop_timer;
	bool maneuver;
	bool moving_to_visible;
	bool ignore_lower_bound;
	bool disallow_crouch;
	bool attach_to_cover;
	bool attempted_cover_attach;
	ai_point3d cover_point;
	real_vector3d cover_alignment;
	char cornering_type;
};

struct flee_state_data
{
	short forced_flee_ticks;
	bool flee_from_last_visible_location;
	bool find_new_flee_position;
	firing_position_ref flee_firing_position_index;
	bool flee_firing_position_found_randomly;
	bool unable_to_flee;
	bool done_fleeing;
	long flee_ticks;
	long flee_actor_index;
	bool initialized;
	short vocalization_ticks;
};

struct flight_wander_data
{
	short position_index;
};

struct generic_data
{
	short ticks;
};

struct grapple_data
{
	bool force_field_on;
	long start_time;
	long grapple_start_time;
	bool grappling;
	long pref_index;
};

struct guard_state_data
{
	bool find_new_guard_position;
	bool pre_initialized;
	short firing_position_prefs;
	short guard_location_type;
	bool exit_on_arrival;
	firing_position_ref cached_guard_position;
};

struct infection_form_eject_data
{
	short ejection_ticks;
};

struct juggernaut_flurry_data
{
	short ticks;
};

struct leap_on_cover_data
{
	bool jumped;
	bool airborne;
	long object_index;
	long sector_index;
	ai_point3d point;
};

struct obey_state_data
{
	short pad;
	bool initiative;
	bool allow_looking;
	bool allow_communication;
	bool finished;
	bool child_running;
};

struct patrol_state_data
{
	unsigned long visited_areas;
	short zone_index;
	short area_index;
};

struct perch_data
{
	firing_position_ref perch_position;
	short perch_ticks;
	short force_ticks;
};

struct player_pickup_data
{
	long pref_index;
};

struct postcombat_approach_data
{
	bool found_actor;
	long approach_actor_index;
};

struct postcombat_state_data
{
	long look_prop_index;
	short wait_ticks;
	short timeout;
	short guard_location_type;
	bool post_combat_vocalized;
	bool path_begun;
	bool arrived;
	bool finished;
	ai_point3d point;
	long sector_index;
	real radius;
};

struct ready_data
{
	short ticks;
};

struct retreat_data
{
	bool initialized;
	long retreat_prop_index;
	short dialogue_type;
};

struct scatter_data
{
	bool safe;
	short safe_ticks;
};

struct search_state_data
{
	bool finished;
	short search_desired_time;
	short vocalization_ticks;
	long start_time;
	long cached_target_prop;
};

struct self_preservation_state_data
{
	bool started;
	bool finished;
};

struct stalk_data
{
	long pref_index;
	bool avoiding;
	bool fast;
};

struct stunned_data
{
	short ticks;
	real_vector3d direction;
};

struct suppressing_data
{
	long start_time;
	ai_point3d target_point;
	short vocalization_ticks;
	short min_presearch_time;
};

struct uncover_state_data
{
	bool finished;
	bool started;
	short line_of_sight_ticks;
	real uncover_distance_bounds;
	short failure_ticks;
	short search_ticks;
	short search_desired_time;
	bool at_destination;
	bool attach_to_cover;
	bool attempted_cover_attach;
	char cornering_type;
	ai_point3d cover_point;
	real_vector3d cover_alignment;
};

struct vehicle_board_data
{
	long prop_index;
	long vehicle_index;
	short boarded_seat_index;
	short seat_index;
	bool boarded;
	bool attempted_eviction;
	bool airborne;
	bool facing_valid;
	real_vector3d facing;
};

struct vehicle_cover_data
{
	bool path_begun;
	short safe_ticks;
};

struct vehicle_pickup_data
{
	real pickup_distance;
	long pickup_actor_index;
	bool initialized;
	bool select_new_actor;
	bool find_passenger;
	bool moving_to_actor;
};

struct vehicle_ram_data
{
	short ticks;
	real_vector3d direction;
	real d;
	short paralysis_ticks;
};

struct emerge_data
{
	short ticks;
};

struct formation_data
{
	short position_index;
	short type;
	long ai_index;
	bool valid;
	long point_ref;
	long point_ref_destination;
};

struct presearch_data
{
	real start_time;
	short vocalization_ticks;
	long cached_target_prop_index;
	short min_presearch_time;
	short max_presearch_time;
};

struct pursuit_sync_individual_data
{
	short wait_ticks;
};

struct actor_surprise_data
{
	long pref_index;
	long timer;
};

struct vehicle_flip_data
{
	short flags;
	long vehicle_index;
	short position_index;
	ai_point3d target_point;
	long target_sector_index;
};

struct vehicle_state_data
{
	long vehicle_index;
	short seat_index;
	byte flags;
	byte pathfinding_failures;
	short ticks;
	real attempt_distance;
	real continue_distance;
	short fake_entry_ticks;
	real_vector3d destination_facing;
};

struct joint_behavior_data
{
	bool initiator;
	long jindex;
	short status;
	short timer;
	short slot;
	union
	{
		emerge_data emerge;
		formation_data formation;
		presearch_data presearch;
		pursuit_sync_individual_data pursuit_sync;
		actor_surprise_data surprise;
		vehicle_state_data vehicle;
		vehicle_flip_data vehicle_flip;
	};
};

struct behavior_state
{
	short behavior_index;
	short status;
	short selected_child;
	long activation_time;
	union
	{
		byte data[k_behavior_state_data_size];
		avoid_state_data avoid;
		blind_panic_data blind_panic;
		charge_state_data charge;
		cover_state_data cover;
		cover_friend_data cover_friend;
		cower_data cower;
		cure_isolation_data cure_isolation;
		deploy_turret_data deploy_turret;
		destroy_obstacle_data destroy_obstacle;
		engage_state_data engage;
		fight_state_data fight;
		flee_state_data flee;
		flight_wander_data flight_wander;
		generic_data generic;
		grapple_data grapple;
		guard_state_data guard;
		infection_form_eject_data infection_form_eject;
		joint_behavior_data joint;
		juggernaut_flurry_data juggernaut_flurry;
		leap_on_cover_data leap_on_cover;
		obey_state_data obey;
		patrol_state_data patrol;
		perch_data perch;
		player_pickup_data player_pickup;
		postcombat_state_data postcombat;
		postcombat_approach_data postcombat_approach;
		ready_data ready;
		retreat_data retreat;
		scatter_data scatter;
		search_state_data search;
		self_preservation_state_data self_preservation;
		stalk_data stalk;
		stunned_data stunned;
		suppressing_data suppressing;
		uncover_state_data uncover;
		vehicle_board_data vehicle_board;
		vehicle_cover_data vehicle_cover;
		vehicle_pickup_data vehicle_pickup;
		vehicle_ram_data vehicle_ram;
	};
};

#endif // __BEHAVIOR_STRUCTURES_H__
