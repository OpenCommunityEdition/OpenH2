#ifndef __PLAYER_CONTROL_H__
#define __PLAYER_CONTROL_H__
#pragma once

/* ---------- headers */

#include "game/aim_assist.h"
#include "math/real_math.h"
#include "units/unit_control.h"

/* ---------- constants */

enum e_player_control_action_test_bit
{
	_player_control_action_test_action_bit = 0,
	_player_control_action_test_jump_bit,
	_player_control_action_test_accept_bit,
	_player_control_action_test_cancel_bit,
	_player_control_action_test_primary_trigger_bit,
	_player_control_action_test_grenade_trigger_bit,
	_player_control_action_test_melee_bit,
	_player_control_action_test_rotate_weapons_bit,
	_player_control_action_test_rotate_grenades_bit,
	_player_control_action_test_zoom_bit,
	_player_control_action_test_look_positive_pitch_bit,
	_player_control_action_test_look_negative_pitch_bit,
	_player_control_action_test_look_positive_yaw_bit,
	_player_control_action_test_look_negative_yaw_bit,
	_player_control_action_test_move_forward_bit,
	_player_control_action_test_move_backward_bit,
	_player_control_action_test_move_right_bit,
	_player_control_action_test_move_left_bit,
	_player_control_action_test_start_bit,
	_player_control_action_test_back_bit,
	_player_control_action_test_vision_trigger_bit,
	_player_control_action_test_look_up_training_bit,
	_player_control_action_test_look_down_training_bit,
	_player_control_action_test_lookstick_forward_bit,
	_player_control_action_test_lookstick_backward_bit,
	k_number_of_player_control_action_test_bits
};

/* player_action.action_flags */
enum e_player_action_flags
{
	_player_action_primary_press_bit = 0,
	_player_action_primary_held_bit,
	_player_action_primary_initiate_bit,
	_player_action_primary_release_bit,
	_player_action_secondary_press_bit,
	_player_action_secondary_held_bit,
	_player_action_secondary_initiate_bit,
	_player_action_secondary_release_bit,
	_player_action_skip_cinematic_bit,
	_player_action_flip_vehicle_bit,                 /* from here on new in 2007, named after their use */
	_player_action_touch_device_bit,
	_player_action_enter_vehicle_bit,
	_player_action_board_vehicle_bit,
	_player_action_evict_from_vehicle_bit,
	_player_action_trade_weapon_bit,
	_player_action_pick_up_primary_weapon_bit,
	_player_action_pick_up_primary_multiplayer_weapon_bit,
	_player_action_pick_up_secondary_weapon_bit,
	_player_action_pick_up_secondary_multiplayer_weapon_bit,
	_player_action_put_away_weapon_bit,
	_player_action_drop_weapon_bit,
	_player_action_reload_bit,
	_player_action_exit_vehicle_bit,
	k_player_action_flag_count
};

enum e_player_interaction
{
	_player_interaction_none = 0,
	_player_interaction_pick_up_weapon,
	_player_interaction_trade_weapon,
	_player_interaction_touch_device,
	_player_interaction_evict_from_vehicle,
	_player_interaction_enter_vehicle,
	_player_interaction_board_vehicle,
	_player_interaction_pick_up_multiplayer_weapon,
	_player_interaction_flip_vehicle,
	k_player_interaction_count
};

/* s_player_interaction.pick_up_flags */
enum
{
	_player_pick_up_weapon_primary_add_bit = 0,
	_player_pick_up_weapon_primary_swap_bit,
	_player_pick_up_weapon_secondary_add_bit,
	_player_pick_up_weapon_secondary_swap_bit,
	k_player_pick_up_weapon_flag_count
};

/* ---------- forward declarations */

struct s_unit_camera;

/* ---------- types */

struct s_unit_camera_info
{
	long unit_index;
	short seat_index;
	s_unit_camera *unit_camera;
	real_point3d unit_origin;
};

struct s_player_interaction
{
	short type;                                      /* e_player_interaction */
	union
	{
		byte pick_up_flags;
		short seat_index;
	};
	long object_index;
};

struct s_player_action_context
{
	s_player_interaction interaction;
	long melee_target_unit_index;
};

struct player_action
{
	unsigned __int64 control_flags;                  /* e_unit_control_flags */
	real_euler_angles2d desired_facing_angles;
	real_vector2d throttle;
	real primary_trigger;
	real secondary_trigger;
	unsigned long action_flags;                      /* e_player_action_flags */
	s_unit_weapon_set desired_weapon_set;
	short desired_grenade_index;
	short desired_zoom_level;
	s_player_action_context action_context;
	s_aim_assist_targeting_result aim_assist_data;
	bool player_velocity_exceeds_motion_sensor_threshold;
};

/* ---------- prototypes */

void player_control_initialize(void);
void player_control_dispose(void);
void player_control_initialize_for_new_map(void);
void player_control_dispose_from_old_map(void);
bool scripted_player_control_set_camera_control(bool enabled);
void player_control_inhibit_buttons(long input_user_index, unsigned __int64 button_flags, bool uninhibit_when_released);
real evaluate_piecewise_linear_function(short count, real *const function, real x);
long player_control_get_aiming_unit_index(long output_user_index);
void player_control_set_unit_index(long user_index, long unit_index);
real player_control_get_target_autoaim_level(long output_user_index);
long player_control_get_target_object_index(long output_user_index);
long player_control_get_target_player_index(long output_user_index);
s_aim_assist_targeting_result const *player_control_get_targeting(long output_user_index);
s_player_action_context const *player_control_get_action_context(long output_user_index);
void player_control_set_external_action(long output_user_index, player_action const *action);
void player_control_handle_weapon_added(long input_user_index, short weapon_inventory_index);
void player_control_handle_weapon_put_away(long input_user_index, short weapon_set_index);
void player_control_suppress_rotate_weapons(long input_user_index);
void player_control_unzoom_all(void);
void player_control_handle_deleted_object(long deleted_object_index);
void player_control_action_test_reset(void);
bool player_control_action_test_accept(void);
bool player_control_action_test_cancel(void);
bool player_control_action_test_action(void);
void player_control_action_test_look_up_begin(void);
void player_control_action_test_look_down_begin(void);
void player_control_action_test_look_pitch_end(void);
bool player_control_action_test_jump(void);
bool player_control_action_test_primary_trigger(void);
bool player_control_action_test_melee(void);
bool player_control_action_test_grenade_trigger(void);
bool player_control_action_test_vision_trigger(void);
bool player_control_action_test_zoom(void);
bool player_control_action_test_rotate_weapons(void);
bool player_control_action_test_rotate_grenades(void);
bool player_control_action_test_move_relative_all_directions(void);
bool player_control_action_test_look_relative_all_directions(void);
bool player_control_action_test_look_relative_left(void);
bool player_control_action_test_look_relative_right(void);
bool player_control_action_test_look_relative_up(void);
bool player_control_action_test_look_relative_down(void);
bool player_control_action_test_start(void);
bool player_control_action_test_back(void);
bool player_control_action_test_lookstick_forward(void);
bool player_control_action_test_lookstick_backward(void);
void player0_controller_set_look_invert(bool invert);
bool player0_controller_get_look_invert(void);
bool player0_looking_up(void);
bool player0_looking_down(void);
void player_control_get_aiming_vector(long output_user_index, real_vector3d *aiming_vector);
real player_control_get_field_of_view(long output_user_index);
real_euler_angles2d const *player_control_get_facing_angles(long output_user_index);
void player_control_get_unit_camera_info(long output_user_index, s_unit_camera_info *camera_info);
void player_control_permanent_impulse(long input_user_index, real_euler_angles2d const *delta);
void player_control_update(real world_seconds_elapsed, real game_seconds_elapsed);
short player_control_get_zoom_level(long output_user_index);
void player_control_unzoom(long input_user_index);
void player_control_set_facing(long input_user_index, real_vector3d const *forward);

/* ---------- globals */

extern bool force_player_crouching;
extern bool force_player_walking;

#endif // __PLAYER_CONTROL_H__
