#ifndef __UNITS_H__
#define __UNITS_H__
#pragma once

/* ---------- headers */

#include "game/aim_assist.h"
#include "objects/objects.h"
#include "units/unit_control.h"

/* ---------- constants */

enum e_unit_messages
{
	_unit_message_none = NONE,
	_unit_message_weapon_idle = 0,
	_unit_message_weapon_primary_fire,
	_unit_message_weapon_secondary_fire,
	_unit_message_weapon_primary_misfire,
	_unit_message_weapon_secondary_misfire,
	_unit_message_weapon_light_on,
	_unit_message_weapon_light_off,
	_unit_message_weapon_reload_while_empty,
	_unit_message_weapon_reload_while_full,
	_unit_message_weapon_reload_continuous_enter,
	_unit_message_weapon_reload_continuous_while_empty,
	_unit_message_weapon_reload_continuous_while_full,
	_unit_message_weapon_reload_continuous_exit,
	_unit_message_weapon_charged,
	_unit_message_weapon_overheating,
	_unit_message_weapon_overheated_exit,
	_unit_message_weapon_overheating_super_recoil,
	_unit_message_melee,
	_unit_message_put_away_primary,
	_unit_message_put_away_secondary,
	_unit_message_ready_primary,
	_unit_message_ready_secondary,
	_unit_message_ready_primary_overheated,
	_unit_message_ready_secondary_overheated,
	_unit_message_unready_primary,
	_unit_message_unready_secondary,
	_unit_message_throw_grenade,
	_unit_message_throw_grenade_overheated,
	_unit_message_melee_1sthit,
	_unit_message_melee_1sthit2idle,
	_unit_message_melee_2ndhit,
	_unit_message_melee_2ndhit2idle,
	_unit_message_melee_3rdhit,
	_unit_message_melee_strike_1,
	_unit_message_melee_strike_2,
	_unit_message_melee_strike_3,
	_unit_message_melee_strike_4,
	_unit_message_melee_dash,
	_unit_message_melee_lunge,
	_unit_message_melee_dash_airborne,
	_unit_message_melee_lunge_airborne
};

enum
{
	k_maximum_weapons_per_unit = 4,
	MAXIMUM_WEAPONS_PER_UNIT = k_maximum_weapons_per_unit,
	k_maximum_unit_attackers = 4
};

enum
{
	_powered_seat_driver = 0,
	_powered_seat_gunner,
	k_powered_seats_count
};

enum
{
	_unit_grenade_human_fragmentation = 0,
	_unit_grenade_covenant_plasma,
	k_unit_grenade_types_count
};

/* 14 is not known. */
enum e_unit_flags
{
	_unit_controllable_bit = 0,
	_unit_actively_controlled_bit,
	_unit_exact_facing_bit,
	_unit_active_camouflaged_bit,
	_unit_super_camouflaged_bit,
	_unit_ignore_hard_pings_bit,
	_unit_placed_here_dead_bit,
	_unit_ignored_by_actors_bit,
	_unit_preferred_target_bit,
	_unit_no_falling_damage_bit,
	_unit_active_camo_cheat_enabled_bit,
	_unit_aim_without_turning_bit,
	_unit_not_enterable_by_player_bit,
	_unit_spawned_actors_bit,
	_unit_vision_mode_on_bit = 15,
	_unit_doesnt_drop_items_bit,
	_unit_desires_tight_camera_track_bit,
	_unit_cannot_blink_bit,
	_unit_impervious_bit,
	_unit_suspended_bit,
	_unit_running_blindly_bit,
	_unit_possessed_by_recording_bit,
	_unit_crouching_bit,
	_unit_enable_eye_tracking_bit,
	_unit_acceleration_prevent_actions_bit,
	_unit_acceleration_detach_unit_bit,
	_unit_ragdoll_bit,                               /* set by biped_ragdoll, delays its relaxation */
	_unit_acceleration_clear_bit,
	_unit_integrated_light_on_bit,
	_unit_velocity_exceeds_motion_sensor_threshold_bit = 30,
	_unit_only_takes_damage_from_players_team_bit,
	k_unit_datum_flags_count
};

enum
{
	_unit_ping_none = 0,
	_unit_ping_soft,
	_unit_ping_hard,
	_unit_ping_death_soft,
	_unit_ping_death_feigned,
	_unit_ping_death_airborne,
	_unit_ping_death_flying,
	_unit_ping_death_hard,
	k_unit_ping_count,

	_unit_ping_death = _unit_ping_death_soft
};

/* unit_datum.arbiter_active_camouflage_state */
enum
{
	_arbiter_active_camouflage_ready = 0,
	_arbiter_active_camouflage_active,
	_arbiter_active_camouflage_recharging
};

/* mode of unit_add_weapon_to_inventory */
enum e_weapon_addition_method
{
	_unit_add_weapon_normally = 0,
	_unit_add_weapon_silently,
	_unit_add_weapon_as_only_weapon,
	_unit_add_weapon_as_primary_weapon,
	_unit_add_weapon_swap_for_primary_weapon,
	_unit_add_weapon_as_secondary_weapon,
	_unit_add_weapon_swap_for_secondary_weapon,
	_unit_add_weapon_as_secondary_weapon_silently,
	k_unit_add_weapon_modes_count
};

enum
{
	_unit_estimate_none = 0,
	_unit_estimate_head_standing,
	_unit_estimate_head_crouching,
	_unit_estimate_gun_position,
	k_unit_estimate_position_modes_count
};

enum
{
	_unit_nearby_seat_result_none = 0,
	_unit_nearby_seat_result_occupied_by_friend,
	_unit_nearby_seat_result_empty,
	_unit_nearby_seat_result_boarding,
	k_unit_nearby_seat_results_count
};

enum e_unit_drop_type
{
	_unit_drop_type_default = 0,
	_unit_drop_type_delete,
	_unit_drop_type_dual_primary,
	_unit_drop_type_dual_secondary,
	_unit_drop_type_response_to_deletion,
	k_unit_drop_type_count
};

enum e_unit_hand
{
	_unit_hand_primary = 0,
	_unit_hand_secondary
};

enum
{
	_scenario_unit_dead_bit = 0,
	_scenario_unit_closed_bit,
	_scenario_unit_not_enterable_by_player_bit
};

/* melee_type of unit_cause_ai_melee_attack */
enum
{
	_unit_melee_default = 0,
	_unit_melee_landing,
	_unit_melee_flurry,
	k_unit_melee_type_count
};

/* ---------- forward declarations */

enum e_weapon_flags;
enum string_id;
struct unit_control_data;

/* ---------- types */

struct unit_attacker
{
	unsigned long game_time_stamp;
	real damage_inflicted;
	long damage_owner_object_index;
	long damage_owner_player_index;
};

/* What follows the object in bipeds and vehicles. */
struct _unit_datum
{
	long actor_index;
	long simulation_actor_index;
	c_flags_no_init<e_unit_flags, unsigned long, k_unit_datum_flags_count> flags;
	short team_index;
	short last_unit_effect_type;
	long player_index;
	long last_player_index;
	long game_time_at_last_unit_effect;
	unsigned __int64 control_flags;                  /* e_unit_control_flags */
	string_id desired_animation_seat;
	real_vector3d desired_facing_vector;
	real_vector3d desired_aiming_vector;
	real_vector3d aiming_vector;
	real_vector3d aiming_velocity;
	real_vector3d desired_looking_vector;
	real_vector3d looking_vector;
	real_vector3d looking_velocity;
	real_point3d gaze_position;
	real_vector3d throttle;
	char aiming_speed;
	byte unknown1a9[3];
	real primary_trigger;
	real secondary_trigger;
	s_aim_assist_targeting_result aim_assist_data;
	long persistent_control_timer;
	unsigned __int64 persistent_control_flags;       /* e_unit_control_flags */
	unsigned char flaming_death_delay;
	char weapon_drop_delay_ticks;
	char left_eye_node;
	char right_eye_node;
	unsigned char horizontal_aiming_change;
	byte unknown1e5[1];
	unsigned char primary_fire_timer;
	unsigned char secondary_fire_timer;
	short parent_seat_index;
	real ambient_illumination;
	real self_illumination;
	real mouth_aperture;
	real mouth_time;
	s_unit_weapon_set current_weapon_set;
	s_unit_weapon_set desired_weapon_set;
	long weapon_object_indices[k_maximum_weapons_per_unit];
	long weapon_last_used_at_game_time[k_maximum_weapons_per_unit];
	long equipment_object_index;
	char current_grenade_index;
	char desired_grenade_index;
	char grenade_counts[k_unit_grenade_types_count];
	char current_zoom_level;
	char desired_zoom_level;
	char seat_acceleration_update_countdown;
	unsigned char aiming_change;
	long weapon_control_last_active_time;
	long motion_control_unit_index;
	long weapon_control_unit_index;
	long last_vehicle_index;
	long game_time_at_last_vehicle_exit;
	char impulse_vehicle_from_seat_ticks;
	short fake_squad_index;
	real seat_power[k_powered_seats_count];
	real integrated_light_power;
	real integrated_light_battery;
	real integrated_night_vision_power;
	real_point3d seat_last_position;
	real_vector3d seat_last_velocity;
	real_vector3d seat_acceleration;
	real_vector3d seat_desired_acceleration;
	long predicted_vehicle_index;
	short predicted_seat_index;
	long predicted_player_index;
	long predicted_simulation_actor_index;
	real active_camouflage;
	real active_camouflage_super_amount;
	real active_camouflage_regrowth;
	char arbiter_active_camouflage_state;
	short arbiter_active_camouflage_timer;
	byte unknown2ac[4];
	real crouch;                                     /* from 0, standing, to 1 */
	short delayed_damage_category;
	short delayed_damage_timer;
	real delayed_damage_peak;
	long delayed_damage_owner_object_index;
	long flaming_death_attacker_object_index;
	real run_blindly_angle;
	real run_blindly_angular_velocity;
	long time_of_death;
	real movement_stun;
	short movement_stun_ticks;
	short killing_spree_count;
	long killing_spree_last_time;
	unit_attacker attackers[k_maximum_unit_attackers];
	byte attacker_damage_reporting_infos[k_maximum_unit_attackers];
	real boost_time;
	real boost_dead_time;
	object_header_block_reference animation_storage; /* s_unit_animation */
	object_header_block_reference speech_storage;    /* s_unit_speech */
	object_header_block_reference action_storage;    /* the state of the unit_action_system */
};

struct unit_datum
{
	long definition_index;
	_object_datum object;
	_unit_datum unit;
};

struct unit_weapon_pickup_result
{
	bool can_pick_up[k_unit_weapon_set_count];
	bool can_swap_for_current[k_unit_weapon_set_count];
};

struct unit_interface_state
{
	real shield_vitality;
	real body_vitality;
	bool is_single_wielding;
	bool is_dual_wielding;
	bool grenades_disabled;
};

struct unit_seat_source
{
	long unit_index;
	short seat_index;
	struct unit_seat const *seat;
};

struct unit_passenger_iterator
{
	long unit_index;
	long passenger_unit_index;
	short passenger_seat_index;
	long next_child_index;
};

struct s_scenario_unit_datum
{
	real body_vitality;
	unsigned long flags;
};

/* ---------- macros */

#ifndef DEBUG
#define unit_verify_inventory(unit_index) ((void)0)
#define unit_control_verify(control_data) ((void)0)
#define unit_verify_vectors(unit_index, debugstring) ((void)0)
#endif

#define unit_get(index) ((unit_datum *)object_get_and_verify_type(index, _object_mask_unit))
#define unit_try_and_get(index) ((unit_datum *)object_try_and_get_and_verify_type(index, _object_mask_unit))
#define unit_get_current_primary_weapon(unit_index) unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary])
#define unit_get_current_secondary_weapon(unit_index) unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary])

/* ---------- forward declarations */

struct object_placement_data;
union real_argb_color;
struct real_matrix4x3;
union real_point3d;
union real_rectangle2d;
union real_vector3d;
struct s_damage_aftermath_result_data;
struct s_damage_data;
struct s_scenario_unit_datum;
struct s_unit_player_melee_damage_target;
struct s_unit_weapon_set;
struct unit_animation_control_data;
struct unit_passenger_iterator;
struct unit_seat;
struct unit_seat_source;

/* ---------- classes */

class c_multi_unit_passenger_iterator
{
private:
	long m_primary_unit_index;
	long m_current_unit_index;
	long m_next_child_index;

public:
	void begin(long unit_index);
	bool next();

	long m_passenger_parent_unit_index;
	long m_passenger_unit_index;
	short m_passenger_seat_index;
};

/* ---------- prototypes */

void unit_place(long unit_index, s_scenario_unit_datum *scenario_unit);
bool unit_new(long unit_index, object_placement_data *data, bool *out_of_memory);
void unit_create_children(long unit_index);
void unit_kill(long unit_index);
void unit_kill_silent(long unit_index);
void unit_kill_no_statistics(long unit_index);
void unit_delete(long unit_index);
bool unit_can_access_object(long unit_index, long object_index);
real unit_arbiter_active_camouflage_meter(long unit_index);
bool unit_fix_position(long unit_index, long line_of_site_object_index, real_point3d const *new_position, real_point3d *final_position, real minimum_xy_radius, real max_radius_fudge_factor, bool fix_below_new_position);
bool unit_update(long unit_index);
bool unit_post_update(long unit_index, unit_animation_control_data const *control_data);
bool unit_compute_function_value(long unit_index, string_id function, real *value, bool *active);
void unit_control_clear(unit_control_data *data);
void unit_persistent_control(long unit_index, long persistent_control_timer, unsigned __int64 persistent_control_flags);
bool unit_is_in_seat_transition(long unit_index);
long unit_get_ultimate_motion_control_unit_index(long unit_index);
string_id unit_get_best_seat_entrance_animation(long unit_index, long parent_unit_index, short seat_index, real_point3d *seat_marker_pos, real_point3d *animation_start_pos);
void unit_euler_aiming_update(real_matrix4x3 const *orientation, real_vector3d *aiming_vector, real_vector3d const *desired_aiming_vector, real dt, real_vector3d *aiming_velocity, real_rectangle2d const *aiming_bounds, real angular_velocity_limit, real angular_acceleration_limit);
bool unit_has_animation_to_enter_seat(long unit_index, long vehicle_index, short seat_index);
bool unit_can_zoom(long unit_index);
short unit_get_zoom_level(long unit_index);
real unit_get_zoom_magnification(long unit_index, short zoom_level);
short unit_rotate_zoom_level(long unit_index, short zoom_level);
real unit_get_field_of_view(long unit_index, real default_field_of_view, short zoom_level);
bool unit_is_sprinting(long unit_index);
void unit_render_debug(long unit_index);
void unit_render_debug_indicator(long unit_index, real_argb_color const *color);
void unit_get_all_seats_internal(long unit_index, unit_seat_source *seat_array, short *seat_count, short max_number_of_seats);
short unit_get_all_seats(long unit_index, unit_seat_source *seat_array, short max_number_of_seats);
short unit_find_nearby_seat(long unit_index, long parent_unit_index, long *found_unit_index, short *found_seat_index);
long unit_seat_get_occupant(long unit_index, short seat_index);
unit_seat *unit_get_current_seat(long unit_index);
bool unit_can_enter_seat(long unit_index, long parent_unit_index, short seat_index, long *occupant_unit_index_reference, bool *boarding_seat_reference);
bool unit_set_seat(long unit_index, string_id name);
void unit_check_ping_thresholds(long unit_index, real shield_damage, real body_damage, long *ping_type);
void unit_damage_aftermath_compute(long unit_index, long being_damaged_flags, s_damage_data const *damage_data, s_damage_aftermath_result_data *result_data);
void unit_damage_aftermath_apply(long unit_index, s_damage_aftermath_result_data const *result_data);
void unit_record_damage(long unit_index, real damage, short damage_category, bool died, long damage_owner_player_index, short damage_owner_team_index, long damage_owner_object_index, unsigned char damage_reporting_info);
void unit_resurrect(long unit_index);
bool unit_get_gun_position(long unit_index, bool primary_trigger, real_point3d *gun_position);
void unit_build_unit_interface_state(long unit_index, unit_interface_state *state);
void unit_estimate_position(long unit_index, short estimate_mode, real_point3d const *body_position, real_vector3d const *desired_facing, real_vector3d const *desired_gun_offset, real_point3d *estimated_position);
long unit_get_aiming_unit_index(long unit_index);
void unit_get_aiming_vector(long unit_index, real_vector3d *aiming_vector);
void unit_get_looking_vector(long unit_index, real_vector3d *looking_vector);
void unit_get_facing_vector(long unit_index, real_vector3d *facing_vector);
bool unit_adjust_first_person_camera(long unit_index, real_vector3d *aiming_vector);
bool unit_clip_vector_to_aiming_screen_bounds(long unit_index, real_vector3d *vector, bool use_looking_screen);
long unit_get_active_primary_weapon(long unit_index, long *gunner_unit_index_ref);
short unit_inventory_next_grenade(long unit_index, short current_index, short delta);
short unit_inventory_next_weapon(long unit_index, short current_index, short delta);
bool unit_is_busy(long unit_index);
bool unit_unsuspecting(long unit_index, real_vector3d const *attacker_direction);
bool unit_is_overcharging_weapon(long unit_index);
long units_debug_get_next_unit(long unit_index);
long units_debug_get_closest_unit(long unit_index);
void unit_debug_ninja_rope(long unit_index);
bool any_unit_is_dangerous(long *dangerous_object_index);
bool unit_can_see_point(long unit_index, real_point3d const *point, real theta);
bool unit_driven_by_ai(long unit_index);
bool unit_gunned_by_ai(long unit_index);
bool unit_is_hard_pinging(long unit_index);
bool unit_is_soft_pinging(long unit_index);
bool unit_is_dying(long unit_index);
bool unit_calculate_is_in_illegal_position(long unit_index);
void unit_detach_from_parent(long object_index);
bool unit_seat_filled(long parent_object_index, short seat_index);
bool unit_seat_is_driver(long vehicle_index, short seat_index);
bool unit_seat_is_gunner(long vehicle_index, short seat_index);
bool unit_seat_allows_noncombatants(long vehicle_index, short seat_index);
bool unit_is_in_vehicle(long unit_index);
bool unit_is_in_flying_vehicle(long unit_index);
bool unit_can_reach_item(long unit_index, long item_index);
bool unit_seat_allow_noncombatants(long vehicle_index, short seat_index);
void unit_update_driver_and_gunner(long parent_object_index);
long unit_get_current_equipment(long unit_index);
bool unit_add_grenade_to_inventory(long unit_index, long equipment_index);
void unit_set_desired_grenade_type(long unit_index, short grenade_type);
short unit_add_grenade_type_to_inventory(long unit_index, short grenade_type, short grenade_count);
bool unit_add_equipment_to_inventory(long unit_index, long equipment_index, short mode);
void unit_drop_current_equipment(long unit_index);
void unit_delete_current_equipment(long unit_index);
void unit_add_starting_profile_equipment(long unit_index, short starting_profile_index, bool reset, bool infinite_supply);
void unit_delete_all_weapons(long unit_index);
bool unit_add_weapon_to_inventory(long unit_index, long weapon_index, short mode);
bool unit_put_away_weapon(long unit_index, short weapon_set_index, bool immediate);
bool unit_has_weapon_definition_index(long unit_index, long weapon_definition_index);
bool unit_can_use_weapon(long unit_index, long weapon_index);
bool unit_can_use_weapon_in_seat(long unit_index, long desired_seat, long weapon_index);
bool unit_can_pickup_weapon(long unit_index, long weapon_index, unit_weapon_pickup_result *result);
short unit_weapon_next_index(long unit_index, long desired_seat, short current_index, short delta);
short unit_get_grenade_count(long unit_index, short grenade_type);
short unit_get_current_grenade_type(long unit_index);
void unit_prepare_to_change_seats(long unit_index);
void unit_force_drop_weapon(long unit_index, long weapon_index, bool desire_new_weapon);
void unit_toss_item(long unit_index, long item_index, string_id drop_marker, real toss_scale);
void unit_inventory_drop_weapon(long unit_index, short inventory_index, e_unit_drop_type drop_type, bool desire_new_weapon);
void unit_inventory_cycle_weapon_set_identifier(long unit_index);
void unit_handle_deleted_object(long unit_index, long deleted_object_index);
void unit_handle_deleted_player(long unit_index, long deleted_player_index);
void unit_handle_region_destroyed(long unit_index, short region_index, unsigned long region_damage_flags);
void unit_cause_ai_melee_attack(long unit_index, short melee_type);
void unit_cause_player_melee_attack(long unit_index, long unit_action, bool melee_prediction_type, real scale);
void unit_cause_player_melee_damage(long unit_index, long damage_definition_index, s_unit_player_melee_damage_target const *damage_target);
short unit_get_team_index(long unit_index);
void unit_set_mouth_aperture(long unit_index, real aperture);
short unit_inventory_get_must_be_readied_weapon(long unit_index);
bool unit_has_weapon_with_flag(long unit_index, e_weapon_flags flag);
void unit_start_flaming_to_death(long unit_index, long attacker_object_index);
void unit_start_running_blindly(long unit_index);
void unit_stop_running_blindly(long unit_index);
bool unit_is_flying_through_air(long unit_index);
void unit_set_prefer_tight_camera_track(long unit_index, bool setting);
void unit_passenger_iterator_new(long unit_index, unit_passenger_iterator *iterator);
unit_datum *unit_passenger_iterator_next(unit_passenger_iterator *iterator);
void unit_show_weapon_from_inventory(long weapon_index, long unit_index, e_unit_hand hand);
void unit_set_aiming_vector(long unit_index, real_vector3d const *aiming_vector);
void unit_set_desired_weapon_set(long unit_index, s_unit_weapon_set const *weapon_set);
void unit_set_predicted_vehicle(long unit_index, long vehicle_index, short seat_index);
void unit_set_predicted_controller(long unit_index, long player_index, long simulation_actor_index);
void unit_detach_simulation_entity(long unit_index);
void unit_set_weapon_type(long unit_index, long inventory_index, long weapon_definition_index, short multiplayer_weapon_identifier, s_unit_weapon_set const *desired_weapon_set);
void unit_set_weapon_state(long unit_index, long inventory_index, long rounds_loaded, long rounds_inventory, real age);
void unit_set_grenade_counts(long unit_index, char const *grenade_counts);
void unit_notify_sound_ending(long unit_index, long sound_index);
void unit_active_camouflage_enable(long unit_index, real transition_time, bool super_camouflage);
void unit_active_camouflage_disable(long unit_index, real transition_time);
bool unit_evict_parent_seat_occupant(long unit_index, bool kill_occupant, bool immediate);
void unit_reset_seat_acceleration_data(long unit_index);
bool unit_acceleration_prevent_action(long unit_index);
real unit_compute_boost_fraction(long unit_index);
void unit_seat_try_opening(long unit_index, long seat_index, bool immediate, bool start_only);
void unit_seat_try_closing(long unit_index, long seat_index, bool immediate, bool start_only);
real unit_get_open_amount(long unit_index);
void unit_get_camera_position(long unit_index, real_point3d *camera_position);
void unit_control(long unit_index, unit_control_data const *control_data);
bool unit_controllable(long unit_index);
void unit_set_controllable(long unit_index, bool controllable);
void unit_set_possessed(long unit_index, bool possessed);
void unit_set_actively_controlled(long unit_index, bool actively_controlled);
void unit_get_head_position(long unit_index, real_point3d *head_position);
void unit_get_body_position(long unit_index, real_point3d *body_position);
long unit_inventory_get_weapon(long unit_index, short inventory_index);
long unit_get_current_backpack_weapon(long unit_index);
bool unit_is_in_entering_state(long unit_index);
bool unit_desires_tight_camera_track(long unit_index);
bool unit_does_not_show_readied_weapon(long unit_index);
bool unit_is_dual_wielding(long unit_index);
void unit_handle_weapon_state_change(long unit_index, long weapon_index, long new_weapon_state);
real unit_get_weapon_dual_error_theta(long unit_index, long weapon_index);
void unit_unzoom(long unit_index, bool unzoom_binoculars_only);
bool unit_is_boosting(long unit_index);
void unit_create_reflexive_damage(long unit_index, long damage_effect_index);
long unit_get_ultimate_weapon_control_unit_index(long unit_index);
void unit_active_camouflage_ding(long unit_index, real ding_amount, real transition_time);
void unit_adjust_projectile_ray(long unit_index, real_point3d *origin, real_vector3d *forward, real_vector3d *inherited_velocity, real_point3d *first_person_weapon_offset, bool offset_origin, bool offset_aim, bool verify_origin);

#ifdef DEBUG
void unit_verify_inventory(long unit_index);
void unit_control_verify(unit_control_data const *control_data);
void unit_verify_vectors(long unit_index, char const *debugstring);
#endif

/* ---------- globals */

extern bool debug_player_melee_attack;
extern bool debug_objects_unit_vectors;
extern bool debug_boarding_force_enemy;
extern bool debug_objects_unit_acceleration;
extern bool debug_objects_unit_camera;
extern bool debug_objects_unit_emotion;
extern bool debug_objects_unit_firing;
extern bool debug_objects_unit_lipsync;
extern bool debug_objects_unit_lipsync_verbose;
extern bool debug_objects_unit_mouth_apeture;
extern bool debug_objects_unit_seats;
extern bool debug_objects_unit_state;
extern real debug_unit_active_camo_frequency_modulator;
extern real debug_unit_active_camo_frequency_modulator_bias;
extern bool debug_unit_all_animations;
extern bool debug_unit_animations;
extern bool debug_unit_illumination;

#endif // __UNITS_H__
