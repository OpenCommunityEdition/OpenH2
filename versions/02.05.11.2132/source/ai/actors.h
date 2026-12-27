#ifndef __ACTORS_H__
#define __ACTORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_structures.h"
#include "ai/ai_information.h"
#include "ai/behavior_structures.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum e_actor_combat_status
{
	_actor_combat_status_asleep = 0,
	_actor_combat_status_idle,
	_actor_combat_status_alert,
	_actor_combat_status_active,
	_actor_combat_status_uninspected,
	_actor_combat_status_definite,
	_actor_combat_status_certain,
	_actor_combat_status_visible,
	_actor_combat_status_clear_los,
	_actor_combat_status_dangerous,
	NUMBER_OF_ACTOR_COMBAT_STATUS_LEVELS
};

enum e_actor_movement_mode
{
	_actor_movement_mode_patrol = 0,
	_actor_movement_mode_asleep,
	_actor_movement_mode_combat,
	_actor_movement_mode_flee,
	_actor_movement_mode_flaming,
	_actor_movement_mode_stunned,
	_actor_movement_mode_berserk,
	k_actor_movement_mode_count
};

enum e_actor_vehicle_driver_type
{
	_actor_vehicle_driver_none = 0,
	_actor_vehicle_driver_unknown,
	_actor_vehicle_driver_nondirectional_flying,
	_actor_vehicle_driver_nondirectional_ground,
	_actor_vehicle_driver_directional_flying,
	_actor_vehicle_driver_directional_ground
};

enum
{
	_actor_nearby_actors_friends = 0,
	_actor_nearby_actors_enemies,
	_actor_nearby_actors_all,
	NUMBER_ACTOR_NEARBY_ACTORS_SEARCH_TYPES
};

enum
{
	MAXIMUM_ACTORS_PER_MAP = 256,
	MAXIMUM_TRACKED_PROPS_PER_ACTOR = 10,
	MAXIMUM_NUMBER_OF_UNITS_PER_SWARM = 16,
	MAXIMUM_NUMBER_OF_ACTIVE_SWARMS = 32,
	MAXIMUM_NUMBER_OF_SWARM_COMPONENTS = 256,
	MAX_BEHAVIOR_LAYERS = 4,
	MAXIMUM_ACTOR_INVITATIONS = 4
};

enum e_behavior_check_timer
{
	_vehicle_impulse_check_timer = 0,
	_charge_execute_timer = 3,
	_self_preserve_vehicle_exit_timer,
	_vehicle_switch_seats_timer,
	_vehicle_pickup_timer,
	_grenade_uncover_check_timer,
	_follow_check_timer,
	_cover_check_timer,
	_evasion_check_timer,
	NUMBER_OF_BEHAVIOR_CHECK_TIMERS
};

enum
{
	_aim_type_none = 0,
	_aim_type_idle,
	_aim_type_default,
	_aim_type_facing,
	_aim_type_facing_fixed,
	k_aim_type_count
};

enum
{
	_look_type_none = 0,
	_look_type_idle,
	_look_type_default,
	_look_type_glance,
	k_look_type_count
};

enum e_actor_danger_zone_type
{
	_actor_danger_zone_none = 0,
	_actor_danger_zone_suicide,
	_actor_danger_zone_projectile,
	_actor_danger_zone_vehicle,
	_actor_danger_vehicle_explosion,
	NUMBER_OF_ACTOR_DANGER_ZONE_TYPES
};

enum e_actor_danger_hostility
{
	_actor_danger_hostility_enemy = 0,
	_actor_danger_hostility_friend,
	_actor_danger_hostility_self
};

enum e_actor_panic
{
	_actor_panic_none = 0,
	_actor_panic_damage,
	_actor_panic_friend_fleeing,
	_actor_panic_friend_same_type_killed,
	_actor_panic_no_cover_available,
	_actor_panic_unopposable_enemy,
	_actor_panic_platoon_retreating,
	_actor_panic_surprise,
	_actor_panic_friend_leader_type_killed,
	_actor_panic_grenade_attached_to_us,
	_actor_panic_delayed_projectile_attached_to_us,
	_actor_panic_melee_attached_to_us,
	_actor_panic_burning_to_death,
	_actor_panic_scripted,
	_actor_panic_never,
	NUMBER_OF_ACTOR_PANIC_TYPES
};

enum e_actor_surprise
{
	_actor_surprise_none = 0,
	_actor_surprise_unprepared_enemy_shooting,
	_actor_surprise_unprepared_weapon_impact_close,
	_actor_surprise_unprepared_enemy_close,
	_actor_surprise_unprepared_grenade,
	_actor_surprise_unprepared_damage
};

enum
{
	_glance_priority_look = 0,
	_glance_priority_aim,
	_glance_priority_face
};

/* results of actor_perception_aiming_vector_test_blockage */
enum
{
	_actor_aiming_clear = 0,
	_actor_aiming_occluded,
	_actor_aiming_blocked,
	NUMBER_OF_ACTOR_AIMING_OBSTRUCTION_TYPES
};

enum
{
	_swarm_component_attacking_in_melee_bit = 0,
	_swarm_component_attached_to_unit_bit,
	_swarm_component_wander_bit,
	_swarm_component_obey_bit,
	_swarm_component_obey_desire_jump_bit
};

/* ---------- macros */

#define swarm_get(index) (DATUM_GET(swarm_data, index, swarm_datum))
#define swarm_try_and_get(index) ((swarm_datum *)datum_try_and_get(swarm_data, index))
#define swarm_component_get(index) (DATUM_GET(swarm_component_data, index, swarm_component_datum))

#define actor_get(index) (DATUM_GET(actor_data, index, actor_datum))
#define actor_try_and_get(index) ((actor_datum *)datum_try_and_get(actor_data, index))

/* ---------- forward declarations */

struct actor_starting_location_definition;
union real_argb_color;

/* ---------- types */

struct actor_meta_data
{
	short type;
	bool general_update;
	bool swarm;
	bool frozen;
	bool active;
	bool squadless;
	bool force_active;
	bool erase_next_tick;
	long last_active_time;
	short squadless_active_timer;
	bool dormant_desire;
	bool dormant;
	short become_dormant_timer;
	long unit_index;
	short swarm_unit_count;
	short swarm_original_unit_count;
	long swarm_unit_index;
	long swarm_cache_index;
	long next_actor_index;
	short team_index;
	bool stored_prevehicle_squad;
	short prevehicle_squad_index;
	long squad_index;
	long target_squad_index;
	string_id starting_location_name;
	short service_timer;
	bool timeslice;
	short highest_prop_timer;
	long interesting_orphan_index;
	long character_definition_index;
	long first_prop_ref_index;
	long tracks[MAXIMUM_TRACKED_PROPS_PER_ACTOR];
	long clump_index;
	long clump_next_actor_index;
};

struct actor_state_data
{
	short mode;
	short combat_status;
	long combat_status_timer;
	bool had_visible_enemy;
	bool been_in_combat;
	bool searching;
	bool flying;
	behavior_state behavior_states[MAX_BEHAVIOR_LAYERS];
	short leaf_layer;
	long behavior_check_timer[NUMBER_OF_BEHAVIOR_CHECK_TIMERS];
	invitation_data invitation[MAXIMUM_ACTOR_INVITATIONS];
};

struct actor_position_data
{
	real_point3d head_position;
	real_point3d body_position;
	real_vector3d body_facing;
	location body_location;
	real_vector3d velocity;
};

struct actor_input_data
{
	actor_position_data position;
	long vehicle_index;
	bool in_midair;
	bool underwater;
	short vehicle_driver_type;
	bool vehicle_passenger;
	bool vehicle_gunner;
	bool vehicle_gunner_bombardment;
	long pathfinding_surface_index;
	long pathfinding_sector_index;
	real_point3d pathfinding_point;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
	real_vector3d looking_left_vector;
	real_vector3d looking_up_vector;
	long attached_projectile_index;
	bool attached_melee_attackers;
	bool burning_to_death;
	real body_vitality;
	real shield_vitality;
	real recent_body_damage;
	real recent_shield_damage;
	real scariness;
};

struct actor_external_orders
{
	bool stand_down;
	bool playfighting;
};

struct actor_situation
{
	char known_enemies;
	char visible_enemies;
	char area_friends;
	char close_friends;
	short highest_prop_class;
};

struct actor_target_data
{
	byte unknown0[0x4];
	long target_prop_index;
	bool any_target_ever;
	long since_any_target_visible_timer;
	bool target_really_alive;
};

struct actor_danger_zone
{
	short danger_type;
	short hostility;
	short acknowledgement_timer;
	bool currently_perceived;
	bool noticed_danger;
	bool allow_dive_evasion;
	bool communicated;
	bool attached_to_us;
	long object_index;
	long owner_unit_index;
	long pref_index;
	real danger_radius;
	real_point3d position;
	real_vector3d velocity;
	real_point3d predict_danger_position;
	real current_distance_from_actor;
	real current_distance_from_center; /* squared, unlike current_distance_from_actor */
	real bounding_sphere_radius;
	real_point3d bounding_sphere_center;
	short time_until_explosion;
};

struct actor_stimulus_data
{
	bool was_damaged;
	bool vehicle_eviction;
	short surprise_level;
	bool was_surprised;
	long surprise_prop_index;
	short panic_type;
	long panic_prop_index;
	short suspicion_combat_status;
	long suspicion_timer;
	bool stunned;
	real stun_level;
	real_vector3d stunned_vector;
};

struct actor_emotion_data
{
	real instantaneous_danger;
	real perceived_danger;
	bool crouch_blocking_player_line_of_fire;
	bool crouch_blocking_line_of_fire;
	bool crouch_friends_in_line_of_fire;
	bool moving_into_player_line_of_fire;
	short moving_into_fire_timer;
	bool ignorant_of_broken_surfaces;
	bool sighted_friendly_player;
	bool berserk;
	bool played_berserk_animation;
	long last_melee_check_time;
	long last_vehicle_charge_time;
	bool last_vehicle_exit_forced;
	long last_flee_failed_time;
	long flee_with_friends_disable_time;
	long corpse_ignore_time;
	long unopposable_friend_ignore_time;
	short unopposable_retreat_timer;
	long unopposable_retreat_prop_index;
	long unopposable_retreat_start_time;
};

struct actor_firing_position_data
{
	bool current_position_found_outside_range;
	bool moved_away_from_firing_position;
	bool pursuit_communicated_lost_contact;
	long pursuit_prop_index;
	short pursuit_positions_count;
	short current_discarded_firing_positions_entry;
	actor_discarded_firing_position discarded_firing_positions[NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR];
	firing_position_ref current_position_index;
};

struct actor_look_orders
{
	short aim_type;
	direction_specification aim_direction;
	bool face_exactly;
	short look_type;
	direction_specification look_direction;
	short idle_look_type;
};

struct actor_animation_orders
{
	long impulse;
	real_vector2d alignment_vector;
};

struct actor_move_orders
{
	actor_destination_orders destination;
	actor_animation_orders animation;
	bool dive_into_cover;
	bool emerge_from_cover;
	bool stationary_crouch;
	bool moving_crouch;
	bool panicked;
	bool flaming;
	bool move_face_exactly;
	short override_movement_type;
	short override_movement_facing;
	bool override_movement_direction;
	real_vector3d override_movement_direction_vector;
	bool jump;
	bool jump_leap;
	bool jump_targeted;
	real_vector2d jump_alignment_vector;
	real jump_target_horizontal_vel;
	real jump_target_vertical_vel;
	bool ignore_obstacles;
	real scripted_turn_urgency;
	bool scripted_disallow_movement;
};

struct actor_combat_orders
{
	bool shoot_at_target;
	bool bombard_target;
	bool abort_burst;
	bool override_firing_restrictions;
	real override_burst_duration;
	bool throw_grenade;
	bool use_manual_target_point;
	bool disregard_visibility;
	real_point3d target_point;
};

struct actor_orders
{
	actor_look_orders look;
	actor_move_orders move;
	actor_combat_orders combat;
};

struct actor_path_control_data
{
	actor_destination_orders destination_orders;
	bool at_destination;
	path_destination destination;
	real destination_distance;
	real destination_original_distance;
	bool refreshed_this_tick;
	path_result path;
};

struct turn_info
{
	bool left;
	bool rev;
	real angle;
	real rating;
	real_vector2d expected_facing;
	real unknown14;		/* 0x14 */
	real world_orientation;
	short turn_index;
	real last_throttle;
	bool valid;
};

struct flying_turn_info
{
	bool servo_to_target;
	bool finished_turn;
	short movement_mode;
	real last_yaw_angle;
	real urgency;
};

struct hovering_turn_info
{
	real last_yaw_angle;
	real last_throttle_scale;
	short last_mode;
};

struct actor_control_data
{
	actor_path_control_data path;
	bool moving;
	bool moving_forced_by_aiming;
	bool movement_complete;
	bool movement_thwarted;
	bool crouching;
	short moving_facing_direction;
	real_vector3d moving_towards_vector;
	real_vector3d moving_forced_aim_direction;
	bool jumping_targeted;
	real_vector2d jump_alignment_vector;
	real jump_target_horizontal_vel;
	real jump_target_vertical_vel;
	union
	{
		turn_info turn;
		flying_turn_info flying_turn;
		hovering_turn_info hovering_turn;
	};
	short glance_priority;
	short glance_timer;
	direction_specification glance_direction;
	bool idle_major_active;
	bool idle_major_is_aiming;
	bool idle_major_direction_is_interesting;
	bool idle_minor_active;
	long idle_facing_timer;
	long idle_major_timer;
	long idle_minor_timer;
	direction_specification idle_major_direction;
	direction_specification idle_minor_direction;
	bool aiming_away_from_primary;
	bool free_facing_vector;
	bool face_exactly;
	real face_exactly_oversteer_angle;
	real_vector3d desired_facing_vector;
	real_vector3d desired_aiming_vector;
	real_vector3d desired_looking_vector;
	byte vector_avoidance_clear_times[8][2];
	short vector_avoidance_current_direction;
	real_vector3d vector_avoidance_rotation;
	real vector_avoidance_rotation_emergency;
	real vector_avoidance_rotation_emergency_instantaneous;
	short vector_avoidance_sharp_turn_timer;
	short fire_state;
	short fire_state_timer;
	short burst_disable_timer;
	short trigger_delay_timer;
	short blocked_timer;
	short special_fire_delay;
	short special_fire_deny_attempts;
	bool firing_at_new_target;
	bool firing_while_moving;
	bool overcharging_weapon;
	bool fire_burst_secondary;
	bool next_burst_secondary;
	real weapon_maximum_range;
	short current_fire_target_type;
	union
	{
		real_point3d current_fire_target_manual_point;
		long current_fire_target_prop_index;
	};
	long current_fire_target_timer;
	bool current_fire_target_visible;
	bool current_fire_target_underwater;
	bool current_fire_target_superballistic;
	bool current_fire_target_bombardment;
	bool current_fire_target_outside_active_area;
	short current_fire_target_line_of_sight;
	bool aiming_at_fire_target;
	real_point3d current_fire_target_position;
	real current_fire_target_range;
	real_vector3d current_fire_target_aim_vector;
	real current_fire_target_distance;
	real_point3d burst_initial_position;
	real_point3d burst_origin;
	real_vector3d burst_relative_position;
	real_vector3d burst_adjustment;
	real_point3d burst_target;
	bool burst_aim_by_vector;
	real_vector3d burst_aim_vector;
	real burst_error;
	real burst_damage_modifier;
	bool grenade_trying_to_throw;
	bool grenade_current_lob;
	long grenade_last_check_time;
	real_point3d grenade_current_target;
	long grenade_current_prop_index;
	long grenade_current_ignore_object_index;
	real_vector3d grenade_current_aim_vector;
	real grenade_current_aim_speed;
	bool idle_vocalization_combat;
	short idle_vocalization_timer;
};

struct actor_output_data
{
	short persistent_control_ticks;
	unsigned long persistent_control_flags;
	short movement_type;
	actor_animation_orders animation;
	short aiming_speed;
	unsigned long control_flags;
	real_vector3d throttle;
	real analog_primary_trigger;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
};

struct obey_individual_directmovement_control
{
	short facing;
	real_vector3d vector;
	real_point3d start_position;
};

struct obey_individual_jump_control
{
	short delay_ticks;
	real target_horizontal_vel;
	real target_vertical_vel;
};

struct obey_individual_simple_control
{
	short pause_timer;
	byte metadata_flags;
	byte simple_control_flags;
	union
	{
		obey_individual_directmovement_control directmovement;
		obey_individual_jump_control jump;
		real_point3d destination;
	};
};

struct actor_script_data
{
	long first_command_script_index;
	long active_list;
	byte unknown8[0x4];
	obey_individual_simple_control simple_control;
};

struct actor_datum
{
	short identifier;
	actor_meta_data meta;
	actor_state_data state;
	actor_input_data input;
	actor_external_orders external_orders;
	actor_situation situation;
	actor_target_data target;
	actor_danger_zone danger_zone;
	actor_stimulus_data stimuli;
	actor_emotion_data emotions;
	actor_firing_position_data firing_positions;
	actor_orders orders;
	actor_control_data control;
	actor_output_data output;
	actor_script_data commands;
};

struct swarm_datum
{
	short identifier;
	short unit_count;
	long actor_index;
	short swarm_intermittent_action_timer;
	real_point3d swarm_center;
	long unit_indices[MAXIMUM_NUMBER_OF_UNITS_PER_SWARM];
	long component_indices[MAXIMUM_NUMBER_OF_UNITS_PER_SWARM];
};

struct swarm_wander_control
{
	byte pause_ticks;
	byte move_ticks;
	real_vector3d vector;
	real angle;
};

struct swarm_component_datum
{
	short identifier;
	short flags;
	real_point3d position;
	long surface_index;
	long combat_target_prop_index;
	byte attached_to_unit_ticks;
	byte ground_ticks;
	byte attack_delay_ticks;
	byte pad;
	union
	{
		swarm_wander_control wander;
		obey_individual_simple_control obey;
	};
};

struct actor_iterator
{
	c_data_iterator<actor_datum> iterator;
	bool active_only;
	long index;
};

struct actor_nearby_actors_iterator
{
	c_data_iterator<actor_datum> iterator;
	short type;
	long index;
};

/* ---------- prototypes/ACTORS.CPP */

void actors_initialize(void);
void actors_dispose(void);
void actors_initialize_for_new_map(void);
void actors_dispose_from_old_map(void);
long actor_new(long character_definition_index);
long actor_create_for_unit(bool swarm, long unit_index, long character_definition_index, long squad_index, bool allow_addition_to_other_squads, long disallow_actor_index, bool initially_braindead);
void actor_customize_unit(long character_definition_index, long unit_index, long weapon_definition_index, short grenade_type);
long actor_place(long character_definition_index, long squad_index, actor_starting_location_definition *starting_location, bool allow_major_upgrade);
short actors_spawn_from_unit(long unit_index, long character_definition_index, short count, real velocity);
void actor_attach_unit(long actor_index, long unit_index);
void actor_set_team(long actor_index, short team_index);
bool actor_set_active(long actor_index, bool active);
void actor_set_dormant(long actor_index, bool dormant);
real_argb_color const *actor_activation_debug_color(long actor_index);
void actor_verify_activation(long actor_index);
bool actor_swarm_attach_unit(long actor_index, long unit_index);
void actor_detach_from_unit(long actor_index);
void actor_swarm_detach_from_unit(long actor_index, long unit_index);
void actor_delete_prop_refs(long actor_index);
void actor_delete(long actor_index, bool died);
long actor_swarm_cache_new(long actor_index);
void actor_swarm_cache_delete(long actor_index);
bool actor_is_noncombat(long actor_index);
bool actor_in_combat(long actor_index);
bool actor_is_fighting(long actor_index);
bool actor_attacking_target(long actor_index, real_vector3d *attack_vector);
bool actor_is_leaping(long actor_index);
long actor_get_weapon(long actor_index);
bool actor_has_ranged_weapon(long actor_index);
long actor_target_unit_index(long actor_index);
void actor_switch_props(long actor_index, long prop_index, long replacement_prop_index);
void actor_flush_position_indices(long actor_index);
void actor_flush_structure_indices(long actor_index);
bool actor_get_running_blind_vector(long actor_index, real_vector3d *run_vector);
bool actor_has_unlimited_grenades(long actor_index);
void actor_handle_damage(long actor_index, short damage_category, long aggressor_unit_index, real damage_fraction, real_vector3d *damage_velocity);
void actor_handle_stun(long actor_index, real stun, real_vector3d *damage_velocity);
void actor_erase(long actor_index, bool immediate);
void actor_kill(long actor_index, bool silent, bool delayed);
void actor_died(long actor_index);
void actor_swarm_unit_died(long actor_index, long unit_index);
void actors_update(void);
void actors_freeze(void);
void actors_move_randomly(void);
void actor_braindead(long actor_index, bool braindead);
void actor_change_squad(long actor_index, short squad_index);
void actor_conversation_control(long actor_index);
void actor_relinquish_timeslice(long actor_index);
void actor_coopt_timeslice(long actor_index, bool give_timeslice);
void actor_find_pathfinding_location(long actor_index);
real actor_destination_tolerance(long actor_index);
void actor_input_sample_position(long actor_index, long unit_index, actor_position_data *position);
void actor_unit_control_crouch(long actor_index, bool crouch);
void actor_unit_control_jump(long actor_index);
void actor_unit_control_primary_trigger(long actor_index, bool trigger, real analog_value);
void actor_unit_control_secondary_trigger(long actor_index, bool trigger);
void actor_unit_control_throw_grenade(long actor_index);
void actor_unit_control_exact_facing(long actor_index, bool exact_facing);
void actor_unit_control_stop_animation_impulse(long actor_index);
bool actor_is_active(actor_datum *actor);
bool actor_firing_points_available(actor_datum *actor);
bool actor_mark_examined_pursuit_position(long actor_index, firing_position_ref position_index, long last_perceived_time);
bool actor_pursuit_position_already_examined(long actor_index, firing_position_ref firing_position_index, long last_perceived_time, short *actor_count, long *position_last_examined_time);
void actor_force_combat_status(long actor_index, short status);
unsigned long *actor_calculate_pvs(actor_datum *actor, unsigned long *swarm_pvs);
void actor_iterator_new(actor_iterator *iterator, bool active_only);
actor_datum *actor_iterator_next(actor_iterator *iterator);
void actor_nearby_actors_iterator_new(long actor_index, actor_nearby_actors_iterator *iterator, short type);
actor_datum *actor_nearby_actors_iterator_next(actor_nearby_actors_iterator *iterator);

/* ---------- globals */

extern s_data_array *actor_data;
extern s_data_array *swarm_data;
extern s_data_array *swarm_component_data;
extern long global_updating_actor_index;

#endif // __ACTORS_H__
