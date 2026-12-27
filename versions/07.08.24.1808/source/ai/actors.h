#ifndef __ACTORS_H__
#define __ACTORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_structures.h"
#include "ai/ai_information.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior_structures.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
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
	MAXIMUM_TRACKED_PROPS_PER_ACTOR = 8,
	MAX_BEHAVIOR_LAYERS = 4,
	MAXIMUM_ACTOR_INVITATIONS = 4,
	MAXIMUM_BEHAVIOR_STIMULI = 3
};

enum e_behavior_check_timer
{
	_vehicle_impulse_check_timer = 0,
	_charge_execute_timer = 3,
	_leap_charge_execute_timer,
	_self_preserve_vehicle_exit_timer,
	_vehicle_pickup_timer,
	_grenade_uncover_check_timer,
	_cover_check_timer = 9,
	_evasion_check_timer,
	_coordinated_ambush_check_timer,
	_vehicle_board_timer = 13,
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

enum
{
	_actor_weapon_overheated_bit = 0,
	k_actor_weapon_flags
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
	_postcombat_flags_approached_bit = 0,
	_postcombat_flags_approach_target_bit
};

/* ---------- macros */

#define actor_get(index) (DATUM_GET(actor_data, index, actor_datum))
#define actor_try_and_get(index) ((actor_datum *)datum_try_and_get(actor_data, index))

/* ---------- forward declarations */

struct actor_starting_location_definition;
struct orders_definition;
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
	bool disposable;
	bool erase_next_tick;
	long last_active_time;
	long last_in_pvs_time;
	long unit_index;
	long swarm_index;
	long next_actor_index;
	short team_index;
	long prevehicle_squad_index;
	short squad_adoption_timeout;
	long squad_index;
	long target_squad_index;
	string_id starting_location_name;
	bool squad_limbo;
	short structure_bsp_index;
	bool pathfinding_timeslice;
	short pathfinding_service_timer;
	bool perception_timeslice;
	short perception_service_timer;
	bool allowed_to_refresh_status;
	long spawn_time;
	short highest_prop_status_timer;
	long character_definition_index;
	long first_prop_ref_index;
	long tracks[MAXIMUM_TRACKED_PROPS_PER_ACTOR];
	long clump_index;
	long clump_next_actor_index;
};

struct behavior_stimulus
{
	short behavior_index;
	short insertion_type;
	short parent_index;
	short target_behavior_index;
	short ticks;
	short desire;
};

struct actor_state_data
{
	short mode;
	short combat_status;
	long combat_status_timer;
	bool had_visible_enemy;
	behavior_state behavior_states[MAX_BEHAVIOR_LAYERS];
	short leaf_layer;
	invitation_data invitation[MAXIMUM_ACTOR_INVITATIONS];
	behavior_stimulus stimuli[MAXIMUM_BEHAVIOR_STIMULI];
	long behavior_check_timer[NUMBER_OF_BEHAVIOR_CHECK_TIMERS];
	bool searching;
	bool group_searching;
	bool disallow_retreating;
	bool suppress_combat;
	bool disallow_vehicle_use;
	bool berserk;
	bool played_berserk_animation;
	bool arrived;
	bool blind;
	bool flying;
	bool carrying_turret;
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
	bool in_midair;
	bool underwater;
	bool driver;
	bool passenger;
	bool gunner;
	bool boarding;
	long root_vehicle_index;
	short vehicle_driver_type;
	long gunning_unit_index;
	bool pathfinding_location_valid;
	ai_point3d pathfinding_point;
	long pathfinding_sector_index;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
	real_vector3d looking_left_vector;
	real_vector3d looking_up_vector;
	real scariness;
	real body_vitality;
	real shield_vitality;
	real recent_body_damage;
	real recent_shield_damage;
	bool player_weighting_valid;
	real player_weighting;
};

struct actor_memory_data
{
	long recent_vehicle_index;
	short recent_seat_index;
	short recent_vehicle_exit_ticks;
	bool recent_vehicle_flipped;
	short recent_vehicle_disallow_ticks;
	short disallow_vehicle_exit_ticks;
	long vehicle_turtling_time;
	long recent_dead_peer_time;
	long ignored_obstacle_object_index;
	short ignored_obstacle_ticks;
	short ticks_since_enemy_engaged;
	long last_damage_vocalization_time;
	bool player_looking_at_me;
	short player_looking_ticks;
	short player_looking_index;
	unsigned long postcombat_flags;
	real flurry_damage;
	short player_index_interested;
	short player_interested_ticks;
	short player_uninterested_ticks;
};

struct actor_situation
{
	char known_enemies;
	char visible_enemies;
	char area_friends;
	char close_friends;
	short highest_prop_class;
	long highest_prop_class_prop_index;
	byte unknownC[0x4];
};

struct actor_target_data
{
	byte unknown0[0x4];
	long target_prop_index;
	string_id target_marker;
	bool target_region_chosen_this_tick;
	long retreat_target_prop_index;
	long target_occluding_object_index;
	bool any_target_ever;
	long since_any_target_visible_timer;
	bool loose_target_selection;
};

struct actor_danger_zone
{
	short danger_type;
	short hostility;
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
	short surprise_level;
	long surprise_prop_index;
	bool stunned;
	real stun_level;
	real_vector3d stunned_vector;
	long cover_friend_actor_index;
	short cover_friend_behavior_index;
	short cover_friend_dialogue_type;
};

struct actor_emotion_data
{
	real instantaneous_danger;
	real perceived_danger;
	bool crouch_blocking_player_line_of_fire;
	bool moving_into_player_line_of_fire;
	bool crouch_blocking_line_of_fire;
	bool crouch_friends_in_line_of_fire;
	short crouch_timer;
	short moving_into_player_line_of_fire_timer;
	bool ignorant_of_broken_surfaces;
	long last_vehicle_charge_time;
	byte unknown18[0x4];
};

struct actor_firing_position_data
{
	bool current_position_found_outside_range;
	bool moved_away_from_firing_position;
	bool search_areas_available;
	long dynamic_firing_set_index;
	long dynamic_firing_set_support_object_index;
	short dynamic_firing_set_support_object_inaccessible_ticks;
	short current_discarded_firing_positions_entry;
	actor_discarded_firing_position discarded_firing_positions[NUMBER_OF_DISCARDED_FIRING_POSITIONS_PER_ACTOR];
	firing_position_ref current_position_index;
};

struct actor_look_orders
{
	short aim_type;
	direction_specification aim_direction;
	short look_type;
	direction_specification look_direction;
	short idle_look_type;
};

struct actor_move_orders
{
	bool dive_into_cover;
	bool stationary_crouch;
	bool moving_crouch;
	bool panicked;
	bool flaming;
	bool move_face_exactly;
	string_id override_movement_type;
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
	bool zig_zag;
	bool smart_boost;
	bool walk;
	bool allow_poses;
	bool allow_moving_poses;
};

struct actor_combat_orders
{
	bool shoot_at_target;
	bool bombard_target;
	bool abort_burst;
	bool override_firing_restrictions;
	bool use_manual_target_point;
	ai_point3d target_point;
	bool disregard_visibility;
	bool lower_weapon;
	bool raise_weapon;
};

struct actor_swarm_orders
{
	char action;
	char target_type;
	long target_index;
};

struct actor_orders
{
	actor_look_orders look;
	actor_move_orders move;
	actor_combat_orders combat;
	actor_swarm_orders swarm;
};

struct actor_path_control_data
{
	actor_destination_orders destination_orders;
	path_destination destination;
	short status;
	bool refreshed_this_tick;
	short failure_count;
	path_result path;
};

struct turn_info
{
	bool left;
	bool rev;
	real angle;
	real rating;
	real_vector2d expected_facing;
	real world_orientation;
	short turn_index;
	real current_throttle;
	real last_throttle;
	bool valid;
};

struct flying_turn_info
{
	bool servo_to_target;
	bool finished_turn;
	short movement_mode;
	real last_yaw_angle;
	real current_yaw_angle;
	real last_pitch_angle;
	real current_pitch_angle;
	real urgency;
	real_vector3d current_throttle;
	real_vector3d last_throttle;
};

struct hovering_turn_info
{
	real last_yaw_angle;
	real last_throttle_scale;
	real current_yaw_angle;
	real current_throttle_scale;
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
	bool stuck;
	short stuck_ticks;
	real_point3d stuck_point;
	short isolation_count;
	real_vector3d moving_towards_vector;
	real_vector3d moving_forced_aim_direction;
	bool exact_movement;
	bool persistent_movement_override_valid;
	real_plane3d persistent_movement_plane;
	real persistent_movement_distance;
	short persistent_movement_ticks;
	short freeze_ticks;
	short suppress_shooting_ticks;
	bool overcomes_oversteer;                        /* new in 2007, set by ai_scripting_overcomes_oversteer */
	bool jumping_targeted;
	real_vector2d jump_alignment_vector;
	real jump_target_horizontal_vel;
	real jump_target_vertical_vel;
	long perch_attach_time;
	ai_point3d perch_attach_point;
	real_vector3d perch_attach_normal;
	union
	{
		turn_info turn;
		flying_turn_info flying_turn;
		hovering_turn_info hovering_turn;
	};
	short glance_priority;
	short glance_timer;
	direction_specification glance_direction;
	long idle_major_timer;
	long idle_minor_timer;
	direction_specification idle_major_direction;
	direction_specification idle_minor_direction;
	bool posing;
	long pose_timer;
	long pending_impulse;
	bool pending_impulse_turn;
	short emotion_ticks;
	bool weapon_lowered;
	bool free_facing_vector;
	bool face_exactly;
	real_vector3d desired_facing_vector;
	real_vector3d desired_aiming_vector;
	real_vector3d desired_looking_vector;
	bool aiming_succeeded;
	short zig_zag_ticks;
	short weapon_flags;
	short fire_state;
	short fire_state_timer;
	short burst_disable_timer;
	short trigger_delay_timer;
	short blocked_timer;
	short special_fire_delay;
	short special_fire_deny_attempts;
	bool overcharging_weapon;
	bool fire_burst_secondary;
	bool next_burst_secondary;
	real accuracy;
	bool moved_since_last_burst;
	long last_burst_start_time;
	real burst_distance;
	short blocked_projectiles_count;
	short current_fire_target_type;
	union
	{
		ai_point3d current_fire_target_manual_point;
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
	ai_point3d current_fire_target_position;
	real current_fire_target_range;
	real_vector3d current_fire_target_aim_vector;
	real current_fire_target_distance;
	ai_point3d burst_initial_position;
	real_point3d burst_origin;
	real_vector3d burst_relative_position;
	real_vector3d burst_adjustment;
	real_point3d burst_target;
	bool burst_aim_by_vector;
	real burst_aim_by_vector_velocity;
	real_vector3d burst_aim_vector;
	real burst_error;
	real burst_damage_modifier;
	short grenade_request_ticks;
	bool grenade_current_lob;
	long grenade_last_throw_time;
	bool grenade_aim_at_prop;
	ai_point3d grenade_current_target;
	long grenade_current_prop_index;
	long grenade_current_ignore_object_index;
	real_vector3d grenade_current_aim_vector;
	real grenade_current_aim_speed;
	long last_hop_time;
};

struct actor_animation_orders
{
	long impulse;
	real_vector2d alignment_vector;
};

struct actor_output_data
{
	long movement_type;
	actor_animation_orders animation;
	short aiming_speed;
#ifdef TAG_BUILD
	unsigned long control_flags;
#else
	unsigned __int64 control_flags;                  /* e_unit_control_flags */
#endif
	real_vector3d throttle;
	real analog_primary_trigger;
	real analog_secondary_trigger;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
	real_point3d gaze_position;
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
	short status;
	union
	{
		obey_individual_directmovement_control directmovement;
		obey_individual_jump_control jump;
		ai_point3d destination;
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
	actor_memory_data memory;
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

struct actor_iterator
{
	c_data_iterator<actor_datum> iterator;
	bool active_only;
	long index;
};

struct actor_nearby_actors_iterator
{
	c_data_iterator<actor_datum> iterator;
	clump_iterator clump_iterator;
	clump_actor_iterator clump_actor_iterator;
	short type;
	short team_index;
	real distance;
	real distance_squared;
	long clump_index;
	real_point3d origin;
	long actor_index;
	real actor_distance_squared;
};

/* ---------- prototypes */

void actor_died(long actor_index);
bool actor_get_running_blind_vector(long actor_index, real_vector3d *run_vector);
real actor_get_maximum_damage_velocity(long actor_index);
bool actor_has_unlimited_grenades(long actor_index);
long actor_handle_berserk_weapon_change(long character_definition_index);
long actor_spawn_death_character(long unit_index, long character_definition_index, short spawn_count, real_point3d *position);
bool actor_get_crouch_velocity(long actor_index, real *velocity);
long actor_get_weapon(long actor_index);
long actor_get_secondary_weapon(long actor_index);
bool actor_has_ranged_weapon(long actor_index);
void actor_unit_control_lower_weapon(long actor_index, bool lower);
bool actor_unit_control_throw_grenade(long actor_index);
void actor_nearby_actors_iterator_new(actor_nearby_actors_iterator *iterator, real_point3d const *origin, real distance, short team_index, short search_type);
actor_datum *actor_nearby_actors_iterator_next(actor_nearby_actors_iterator *iterator);
void actor_flush_position_indices(long actor_index, bool dynamic_only);
void actor_estimate_position(long object_index, short estimate_mode, real_point3d const *body_position, real_vector3d const *desired_facing_vector, real_vector3d const *desired_gun_offset, real_point3d *estimated_position);
bool actor_attacking_target(long actor_index, real_vector3d *attack_vector);
void actor_unit_control_exact_facing(long actor_index, bool exact_facing);
real actor_destination_tolerance(long actor_index);
void actor_unit_control_crouch(long actor_index, bool crouch);
void actor_unit_control_jump(long actor_index);
void actor_unit_control_boost(long actor_index, bool boost);
void actor_flush_prop(long actor_index, long prop_index);
void actor_iterator_new(actor_iterator *iterator, bool active_only);
actor_datum *actor_iterator_next(actor_iterator *iterator);
void actor_force_combat_status(long actor_index, short status);
void actor_kill(long actor_index, bool silent, bool delayed);
long actor_place(long character_definition_index, long squad_index, actor_starting_location_definition *starting_location, bool allow_major_upgrade);
bool actor_set_active(long actor_index, bool active);
bool actor_uses_gravemind(long actor_index);
void actor_delete(long actor_index, bool died);
bool actor_runtime_within_structure_bsp(long actor_index);
long actor_create(long unit_index, long character_definition_index, long squad_index, bool initially_braindead);
long actor_resurrect(long biped_index, short team_index, short resurrection_type, short squad_index);
void actor_set_team(long actor_index, short team_index);
real_argb_color const *actor_activation_debug_color(long actor_index);
bool actor_test_activation_cluster_bit_vector(long actor_index, long bit_vector_size, unsigned long const *active_area);
bool actor_switch_bsp(long actor_index);
void actor_handle_deleted_object(long actor_index, long deleted_object_index);
void actor_handle_weapon_trade(long actor_index, long player_index, long old_weapon_index, long new_weapon_index);
bool actor_is_noncombat(long actor_index);
bool actor_in_combat(long actor_index);
bool actor_is_fighting(long actor_index);
void actor_handle_damage(long actor_index, short damage_category, long aggressor_unit_index, real damage_fraction, real_vector3d const *damage_velocity);
void actor_handle_stun(long actor_index, real stun, real_vector3d const *damage_velocity);
void actor_handle_projectile_attach(long actor_index, long projectile_index);
void actor_erase(long actor_index, bool immediate);
void actors_update(void);
void actors_freeze(void);
bool actor_set_active_camo(long actor_index, bool enable);
void actors_move_randomly(void);
void actor_braindead(long actor_index, bool braindead);
void actor_change_squad(long actor_index, short squad_index);
long actor_index_from_object(long object_index);
void actor_relinquish_pathfinding_timeslice(long actor_index);
void actor_input_sample_position(long actor_index, long object_index, actor_position_data *position);
void actor_unit_control_force_field(long actor_index, bool force);
void actor_handle_order_change(long actor_index, orders_definition *orders);
void actor_berserk(long actor_index, bool berserk);
void actors_initialize(void);
void actors_dispose(void);
void actors_initialize_for_new_map(void);
void actors_dispose_from_old_map(void);
string_id actor_select_character_variant(long character_definition_index);

/* ---------- globals */

extern s_data_array *actor_data;
extern c_hash_table<long, long> g_actor_firing_position_hash;
extern long global_updating_actor_index;
extern long g_movement_mode_names[k_actor_movement_mode_count];
extern short g_combat_status_values[NUMBER_OF_ACTOR_COMBAT_STATUS_LEVELS];
extern short g_movement_mode_numbers[k_actor_movement_mode_count];

#endif // __ACTORS_H__
