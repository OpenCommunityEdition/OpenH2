#ifndef __PLAYER_CONTROL_H__
#define __PLAYER_CONTROL_H__
#pragma once

/* ---------- headers */

#include "game/aim_assist.h"
#include "math/real_math_types.h"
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
	k_number_of_player_control_action_test_bits
};

/* ---------- forward declarations */

struct unit_camera;

/* ---------- types */

struct unit_camera_info
{
	long unit_index;
	short seat_index;
	unit_camera *unit_camera;
	real_point3d unit_origin;
};

struct player_action
{
	unsigned long control_flags;                     /* e_unit_control_flags */
	real_euler_angles2d desired_facing_angles;
	real_vector2d throttle;
	real primary_trigger;
	short desired_weapon_index;
	short desired_grenade_index;
	short desired_zoom_level;
	short pad;
};

/* ---------- prototypes */

void player_control_initialize(void);
void player_control_dispose(void);
void player_control_initialize_for_new_map(void);
void player_control_dispose_from_old_map(void);
bool scripted_player_control_set_camera_control(bool enabled);
void player_control_inhibit_buttons(long input_user_index, unsigned short button_flags, bool uninhibit_when_released);
real evaluate_piecewise_linear_function(short count, real *const function, real x);
long player_control_get_aiming_unit_index(long output_user_index);
void player_control_set_unit_index(long user_index, long unit_index);
long player_control_get_target_object_index(long output_user_index);
void player_control_unzoom_all(void);
void player_control_action_test_reset(void);
bool player_control_action_test_accept(void);
bool player_control_action_test_cancel(void);
bool player_control_action_test_action(void);
bool player_control_action_test_jump(void);
bool player_control_action_test_primary_trigger(void);
bool player_control_action_test_grenade_trigger(void);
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
void player_control_get_aiming_vector(long output_user_index, real_vector3d *aiming_vector);
real player_control_get_field_of_view(long output_user_index);
real_euler_angles2d const *player_control_get_facing_angles(long output_user_index);
void player_control_get_unit_camera_info(long output_user_index, unit_camera_info *camera_info);
void player_control_permanent_impulse(long input_user_index, real_euler_angles2d const *delta);
bool player_control_update(real seconds_elapsed);
short player_control_get_zoom_level(long output_user_index);
void player_control_unzoom(long input_user_index);
void player_control_set_facing(long input_user_index, real_vector3d const *forward);
long player_control_get_unit_index(long user_index);
void player_control_set_unit_index_direct(long user_index, long unit_index);
long player_control_get_desired_weapon(long user_index, long unit_index);
void player_control_set_desired_weapon(long user_index, short desired_weapon_index);
real player_control_get_autoaim_level(long user_index);

/* ---------- globals */

extern bool player_autoaim_flag;
extern bool player_magnetism_flag;
extern real player_look_zoomed_scale;

#endif // __PLAYER_CONTROL_H__
