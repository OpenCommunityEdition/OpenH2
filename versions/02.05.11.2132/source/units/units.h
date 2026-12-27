#ifndef __UNITS_H__
#define __UNITS_H__
#pragma once

/* ---------- headers */

#include "game/aim_assist.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"

/* ---------- constants */

enum
{
	k_maximum_weapons_per_unit = 4,
	MAXIMUM_WEAPONS_PER_UNIT = k_maximum_weapons_per_unit,
	k_maximum_unit_attackers = 4,
	MAXIMUM_ATTACKERS_PER_UNIT = k_maximum_unit_attackers,
	NUMBER_OF_UNIT_USER_ANIMATIONS = 2
};

enum
{
	_unit_grenade_human_fragmentation = 0,
	_unit_grenade_covenant_plasma,
	NUMBER_OF_UNIT_GRENADE_TYPES
};

enum e_unit_flags
{
	_unit_actively_controlled_bit = 0,
	_unit_changed_aiming_angles_bit,
	_unit_desired_weapon_invalid_bit,
	_unit_exact_facing_bit,
	_unit_active_camouflaged_bit,
	_unit_super_camouflaged_bit,
	_unit_controllable_bit,
	_unit_ignore_hard_pings_bit,
	_unit_must_set_up_dialogue_bit,
	_unit_placed_here_dead_bit,
	_unit_ignored_by_actors_bit,
	_unit_preferred_target_bit,
	_unit_no_falling_damage_bit,
	_unit_feign_death_allowed_bit,
	_unit_aim_without_turning_bit,
	_unit_attached_melee_attack_bit,
	_unit_not_enterable_by_player_bit,
	_unit_spawned_actors_bit,
	_unit_unloading_bit,
	_unit_integrated_light_on_bit,
	_unit_doesnt_drop_items_bit,
	_unit_has_already_been_hacky_hacky_hacked_bit,
	_unit_cannot_blink_bit,
	_unit_impervious_bit,
	_unit_suspended_bit,
	_unit_running_blindly_bit,
	_unit_integrated_night_vision_on_bit,
	_unit_possessed_by_recording_bit,
	_unit_desired_integrated_light_on_bit,
	_unit_desired_integrated_light_off_bit,
	k_unit_datum_flags_count
};

/* unit_animation.flags */
enum
{
	_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit = 0,
	_unit_animation_showing_acceleration_bit,
	_unit_animation_ignore_translation_bit,
	_unit_animation_fallen_on_front_bit,
	_unit_animation_custom_bit,
	NUMBER_OF_UNIT_ANIMATION_FLAGS
};

/* _unit_datum.cause_for_camo_regrowth */
enum
{
	cause_for_camo_regrowth_default = 0,
	cause_for_camo_regrowth_shot_fired
};

/* mode of unit_add_weapon_to_inventory */
enum e_weapon_addition_method
{
	_unit_add_weapon_normally = 0,
	_unit_add_weapon_as_current_weapon,
	_unit_add_weapon_as_only_weapon,
	k_unit_add_weapon_modes_count
};

enum
{
	_unit_estimate_none = 0,
	_unit_estimate_head_standing,
	_unit_estimate_head_crouching,
	_unit_estimate_gun_position,
	NUMBER_OF_UNIT_ESTIMATE_POSITION_MODES
};

enum
{
	_unit_nearby_seat_result_none = 0,
	_unit_nearby_seat_result_occupied_by_friend,
	_unit_nearby_seat_result_empty,
	_unit_nearby_seat_result_boarding,
	k_unit_nearby_seat_results_count
};

enum
{
	_scenario_unit_dead_bit = 0,
	_scenario_unit_closed_bit,
	_scenario_unit_not_enterable_by_player_bit
};

/* ---------- forward declarations */

enum string_id;
struct animation;
struct damage_data;
struct location;
struct real_matrix4x3;
struct real_orientation;
struct s_scenario_unit_datum;
struct unit_control_data;
struct unit_seat;
union real_point3d;
union real_rectangle2d;
union real_vector2d;
union real_vector3d;

/* ---------- types */

struct unit_attacker
{
	unsigned long game_time_stamp;
	real damage_inflicted;
	long damage_owner_object_index;
	long damage_owner_player_index;
};

struct unit_animation
{
	word flags;
	c_animation2_weapon_navigator weapon;
	c_animation2_impulse_navigator action;
	c_animation2_impulse_navigator aiming_screen;
	c_animation2_impulse_navigator emotion;
	c_animation2_impulse_navigator overlay_action;
	c_animation2_impulse_navigator looking_screen;
	c_animation2_impulse_navigator soft_ping;
	string_id desired_seat;
	long last_ping_animation_index;
	bool aiming_with_euler_screen;
	bool looking_with_euler_screen;
	real_rectangle2d aiming_screen_bounds;
	real_rectangle2d looking_screen_bounds;
	long external_animation_graph_index;
	long unknown_a4;
};

/* What the update of the animation wants. */
struct unit_animation_update_data
{
	string_id state_desired;
	bool crouching;
};

/* What follows the object in bipeds and vehicles. */
struct _unit_datum
{
	long actor_index;
	long swarm_actor_index;
	long swarm_next_unit_index;
	long swarm_prev_unit_index;
	unsigned long flags;                             /* e_unit_flags */
	unsigned long control_flags;                     /* e_unit_control_flags */
	short timer;
	char shield_sap_timeout;
	char magic_seat_index;
	long persistent_control_timer;
	unsigned long persistent_control_flags;
	long player_index;
	short last_unit_effect_type;
	short override_emotion_animation_index;
	long game_time_at_last_unit_effect;
	real_vector3d desired_facing_vector;
	real_vector3d desired_aiming_vector;
	real_vector3d aiming_vector;
	real_vector3d aiming_velocity;
	real_vector3d desired_looking_vector;
	real_vector3d looking_vector;
	real_vector3d looking_velocity;
	real_vector3d throttle;
	real primary_trigger;
	char aiming_speed;
	char melee_attack_state;
	char melee_continuous_damage_effect_timer;
	byte flaming_death_delay;
	char weapon_drop_delay_ticks;
	unit_animation animation;
	real ambient_illumination;
	real self_illumination;
	real mouth_aperture;
	long last_entrance_attempt;
	short parent_seat_index;
	short current_weapon_index;
	short desired_weapon_index;
	long weapon_object_indices[k_maximum_weapons_per_unit];
	long weapon_last_used_at_game_time[k_maximum_weapons_per_unit];
	long equipment_object_index;
	char current_grenade_index;
	char desired_grenade_index;
	char grenade_counts[NUMBER_OF_UNIT_GRENADE_TYPES];
	char current_zoom_level;
	char desired_zoom_level;
	char gunner_inactive_ticks;
	byte aiming_change;
	long driver_object_index;
	long gunner_object_index;
	long last_vehicle_index;
	long game_time_at_last_vehicle_exit;
	short fake_encounter_index;
	short fake_squad_index;
	real seat_power[NUMBER_OF_POWERED_SEATS];
	real integrated_light_power;
	real integrated_light_battery;
	real integrated_night_vision_power;
	real_point3d seat_last_position;
	real_vector3d seat_last_velocity;
	real_vector3d seat_acceleration;
	real_vector3d seat_desired_acceleration;
	real active_camouflage;
	real active_camouflage_super_amount;
	long dialogue_index;
	unit_speech speech;
	short last_damage_category;
	short delayed_damage_timer;
	real delayed_damage_peak;
	long delayed_damage_attacker_object_index;
	long flaming_death_attacker_object_index;
	real run_blindly_angle;
	real run_blindly_angle_delta;
	long time_of_death;
	short feign_death_timer;
	short cause_for_camo_regrowth;
	real body_stun;
	short body_stun_ticks;
	short killing_spree_count;
	long killing_spree_last_time;
	unit_attacker attackers[k_maximum_unit_attackers];
	short user_animation_indices[NUMBER_OF_UNIT_USER_ANIMATIONS];
	s_unit_action_state action_state;
	unit_animation_update_data animation_update;
};

struct unit_datum
{
	long definition_index;
	_object_datum object;
	_unit_datum unit;
};

struct s_scenario_unit_datum
{
	real body_vitality;
	unsigned long flags;
};

/* ---------- macros */

#define unit_get(index) ((unit_datum *)object_get_and_verify_type(index, _object_mask_unit))
#define unit_try_and_get(index) ((unit_datum *)object_try_and_get_and_verify_type(index, _object_mask_unit))
#define unit_get_current_weapon(unit_index) unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index)
#define unit_get_desired_weapon(unit_index) unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.desired_weapon_index)
#define user_index_from_unit_index(unit_index) (player_index_from_unit_index(unit_index) == NONE ? NONE : player_get(player_index_from_unit_index(unit_index))->user_index)

/* ---------- prototypes */

void unit_place(long unit_index, s_scenario_unit_datum *scenario_unit);
bool unit_new(long unit_index);
void unit_kill(long unit_index);
void unit_kill_silent(long unit_index);
void unit_kill_no_statistics(long unit_index);
void unit_delete(long unit_index);
bool unit_update(long unit_index);
void unit_persistent_control(long unit_index, long persistent_control_timer, unsigned long persistent_control_flags);
void unit_euler_aiming_update(real_matrix4x3 const *orientation, real_vector3d *aiming_vector, real_vector3d const *desired_aiming_vector, real_vector3d *aiming_velocity, real_rectangle2d const *aiming_bounds, real angular_velocity_limit, real angular_acceleration_limit);
bool unit_has_animation_to_enter_seat(long unit_index, long vehicle_index, short seat_index);
short unit_get_zoom_level(long unit_index);
real unit_get_zoom_magnification(long unit_index, short zoom_level);
void unit_render_debug(long unit_index);
short unit_find_nearby_seat(long unit_index, long parent_unit_index, short *parent_seat_index);
long unit_seat_get_occupant(long unit_index, short seat_index);
unit_seat *unit_get_current_seat(long unit_index);
bool unit_can_enter_seat(long unit_index, long parent_unit_index, short seat_index, long *occupant_unit_index_reference);
bool unit_set_seat(long unit_index, char const *name);
void unit_record_damage(long unit_index, real damage, short damage_category, bool died, long owner_player_index, short owner_team_index, long owner_object_index);
void unit_estimate_position(long unit_index, short estimate_mode, real_point3d const *body_position, real_vector3d *desired_facing, real_vector3d *desired_gun_offset, real_point3d *estimated_position);
long unit_get_aiming_unit_index(long unit_index);
void unit_get_aiming_vector(long unit_index, real_vector3d *aiming_vector);
void unit_get_looking_vector(long unit_index, real_vector3d *looking_vector);
void unit_get_facing_vector(long unit_index, real_vector3d *facing_vector);
bool unit_adjust_first_person_camera(long unit_index, real_vector3d *aiming_vector);
short unit_inventory_next_grenade(long unit_index, short current_index, short delta);
short unit_inventory_next_weapon(long unit_index, short current_index, short delta);
bool unit_is_busy(long unit_index);
bool unit_unsuspecting(long unit_index, real_point3d const *attacker);
long units_debug_get_next_unit(long unit_index);
long units_debug_get_closest_unit(long unit_index);
void unit_debug_ninja_rope(long unit_index);
bool any_unit_is_dangerous(void);
bool unit_can_see_point(long unit_index, real_point3d const *point, real theta);
bool unit_driven_by_ai(long unit_index);
bool unit_gunned_by_ai(long unit_index);
void unit_detach_from_parent(long object_index);
bool unit_seat_filled(long parent_object_index, short seat_index);
bool unit_seat_is_driver(long vehicle_index, short seat_index);
bool unit_seat_is_gunner(long vehicle_index, short seat_index);
bool unit_seat_allow_noncombatants(long vehicle_index, short seat_index);
void unit_update_driver_and_gunner(long parent_object_index);
long unit_get_current_equipment(long unit_index);
bool unit_add_grenade_to_inventory(long unit_index, long equipment_index);
short unit_add_grenade_type_to_inventory(long unit_index, short grenade_type, short grenade_count);
bool unit_add_equipment_to_inventory(long unit_index, long equipment_index, short mode);
void unit_drop_current_equipment(long unit_index);
void unit_delete_current_equipment(long unit_index);
void unit_add_starting_profile_equipment(long unit_index, short starting_profile_index, bool reset);
void unit_delete_all_weapons(long unit_index);
bool unit_add_weapon_to_inventory(long unit_index, long weapon_index, short mode);
bool unit_has_weapon_definition_index(long unit_index, long weapon_definition_index);
bool unit_can_use_weapon(long unit_index, long weapon_index);
short unit_weapon_next_index(long unit_index, short current_index, short delta);
short unit_get_grenade_count(long unit_index, short grenade_type);
short unit_get_current_grenade_type(long unit_index);
void unit_prepare_to_change_seats(long unit_index);
void unit_handle_deleted_object(long unit_index, long deleted_object_index);
void unit_handle_region_destroyed(long unit_index, short region_index, unsigned long region_damage_flags);
void unit_cause_player_melee_damage(long unit_index, long combo_index);
void unit_set_mouth_aperture(long unit_index, real aperture);
short unit_inventory_get_must_be_readied_weapon(long unit_index);
bool unit_has_weapon_with_flag(long unit_index, long flag);
void unit_start_running_blindly(long unit_index);
void unit_stop_running_blindly(long unit_index);
void unit_get_camera_position(long unit_index, real_point3d *camera_position);
void unit_control(long unit_index, unit_control_data *control_data);
bool unit_controllable(long unit_index);
void unit_set_controllable(long unit_index, bool controllable);
void unit_set_possessed(long unit_index, bool possessed);
void unit_set_actively_controlled(long unit_index, bool actively_controlled);
void unit_get_head_position(long unit_index, real_point3d *head_position);
long unit_inventory_get_weapon(long unit_index, short inventory_index);
void unit_handle_weapon_state_change(long unit_index, long new_weapon_state);
void unit_unzoom(long unit_index);
void unit_create_reflexive_damage(long unit_index, long damage_effect_index);
void unit_adjust_projectile_ray(long unit_index, real_point3d *origin, real_vector3d *forward, real *inherited_velocity, bool offset_origin, bool offset_aim);
void units_initialize(void);
void units_initialize_for_new_map(void);
void units_dispose_from_old_map(void);
void units_dispose(void);
void units_update(void);
void unit_export_function_values(long unit_index);
void unit_preprocess_node_orientations(long object_index, real_orientation *node_orientations);
bool unit_get_seat_entrance_point(long unit_index, long parent_unit_index, short seat_index, real_point3d *entrance_point, real_point3d *seat_point, real_point3d *hint_point);
bool unit_get_melee_range_and_ticks(long unit_index, bool airborne, short *start_tick_count, real *start_range, short *end_tick_count, real *end_range);
short unit_get_animation_frames_remaining(long unit_index, short *animation_state);
void unit_postprocess_node_matrices(long object_index, real_matrix4x3 *node_matrices);
bool unit_set_or_test_weapon_label(long unit_index, string_id weapon_label, bool change_flag);
short unit_animation_update_navigators(long unit_index);
void unit_abort_animation(long unit_index);
void unit_impulse(long unit_index, real_point3d const *origin, real_vector3d const *velocity, real mass);
void unit_damage_aftermath(long unit_index, damage_data *damage_data, unsigned long being_damaged_flags, real shield_damage, real body_damage, short body_part);
short unit_test_spawning(long unit_index);
void unit_destroy(long unit_index);
void unit_died(long unit_index, bool feigned);
void unit_get_center_of_mass(long unit_index, real_point3d *center_of_mass);
bool unit_clip_to_aiming_bounds(long unit_index, real_vector3d *vector, bool use_aiming_screen);
bool unit_ai_melee_attack_begin(long unit_index, bool continuous, real_vector2d const *alignment_vector);
bool unit_leap_begin(long unit_index, real_vector2d const *alignment_vector);
void unit_scripting_set_emotion_animation(long unit_index, char const *animation_name);
void unit_scripting_enter_vehicle(long unit_index, long parent_unit_index, char const *seat_name);
void unit_scripting_board_vehicle(long unit_index, char const *seat_name);
void unit_scripting_suspended(long unit_index, bool suspend);
void unit_scripting_can_blink(long unit_index, bool can_blink);
short vehicle_scripting_find_available_seats(long unit_index, char const *seat_substring_name, short seat_desire_type, short *seat_indices, short seat_max_indices);
short vehicle_scripting_load_magic(long unit_index, char const *seat_substring_name, long object_list_index);
void unit_scripting_open(long unit_index);
void unit_scripting_close(long unit_index);
short vehicle_scripting_unload(long unit_index, char const *seat_substring_name);
void unit_scripting_doesnt_drop_items(long object_list_index);
bool unit_scripting_vehicle_test_seat_list(long unit_index, char const *seat_name, long object_list_index);
bool unit_scripting_vehicle_test_seat(long unit_index, char const *seat_name, long child_index);
void unit_scripting_exit_vehicle(long unit_index);
void unit_scripting_exit_vehicle2(long unit_index, short type);
long unit_scripting_unit_riders(long unit_index);
long unit_scripting_unit_driver(long unit_index);
long unit_scripting_unit_gunner(long unit_index);
void unit_shield_sapping_update(long unit_index);
bool unit_overcharged(long unit_index);
bool unit_set_user_animation(long unit_index, char const *name, short index);
void units_set_desired_flashlight_state(long object_list_index, bool state);
void unit_set_desired_flashlight_state(long unit_index, bool state);
bool unit_get_current_flashlight_state(long unit_index);
short unit_get_weapon_count(long unit_index);
bool unit_approve_weapon_pickup(long unit_index, long new_weapon_index);
bool unit_approve_weapon_swap(long unit_index, long new_weapon_index);
void scripting_magic_melee_attack(void);
void scripting_set_magic_base_seat(char const *string);
void unit_scripting_set_seat(long unit_index, char const *string);
void unit_drop_item(long unit_index, long item_index);
void unit_cause_melee_damage(long unit_index, bool silent, long target_object_index, short target_node_index, short target_region_index, short target_material_index, real_vector3d const *target_object_normal);
void unit_impact_melee_damage(long unit_index, long impact_object_index, short impact_node_index, short impact_region_index, short impact_material_index, real_point3d const *impact_point, real_vector3d const *impact_normal, location const *impact_location);
void unit_set_enterable_by_player(long unit_index, bool enterable_by_player);
void unit_set_emotion(long unit_index, short emotion_index);
void unit_aim_without_turning(long unit_index, bool aim_without_turning);
short unit_get_custom_animation_time(long unit_index);
void unit_scripting_stop_custom_animation(long unit_index);
void unit_stop_custom_animation(long unit_index, long seat_name);
bool unit_is_playing_custom_animation(long unit_index);
bool unit_custom_animation_at_frame(long unit_index, long animation_graph_index, char const *animation_name, bool interpolate, short frame_index);
bool unit_start_user_animation(long unit_index, long animation_graph_index, char const *animation_name, bool interpolate);
bool unit_has_weapon(long unit_index, long weapon_index);
void unit_flame_to_death(long unit_index);
bool unit_flying_through_air(long unit_index);
bool unit_desires_tight_camera_track(long unit_index);

/* ---------- globals */

extern bool debug_player_melee_attack;
extern bool debug_objects_unit_vectors;
extern bool debug_objects_unit_firing;
extern bool debug_objects_unit_mouth_apeture;
extern bool debug_objects_unit_seats;
extern bool debug_objects_unit_state;
extern bool debug_unit_all_animations;
extern bool debug_unit_animations;
extern bool debug_unit_illumination;
extern bool stun_enable;
extern bool debug_damage_taken;
extern short magic_base_animation_seat_index;

#endif // __UNITS_H__
