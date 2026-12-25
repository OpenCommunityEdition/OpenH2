#ifndef __DIRECTOR_H__
#define __DIRECTOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_director_perspective
{
	_director_perspective_first_person = 0,
	_director_perspective_third_person,
	_director_perspective_scripted,
	_director_perspective_neutral,
	k_number_of_director_perspectives
};

enum e_director_mode
{
	_director_mode_game = 0,
	_director_mode_netgame,
	_director_mode_editor,
	_director_mode_scripted,
	_director_mode_script_camera_record,
	k_director_game_modes_count
};

enum e_seat_state
{
	_not_in_seat = 0,
	_entering_seat,
	_seat_idle,
	_exiting_seat
};

enum e_camera_control_flags
{
	_camera_control_forward_bit = 0,
	_camera_control_reverse_bit,
	_camera_control_left_bit,
	_camera_control_right_bit,
	_camera_control_up_bit,
	_camera_control_down_bit,
	_camera_control_roll_left_bit,
	_camera_control_roll_right_bit,
	k_number_of_camera_control_flags
};

enum
{
	k_director_camera_data_size = 64
};

/* ---------- forward declarations */

struct s_observer_command;
struct s_observer_result;

/* ---------- types */

typedef c_flags<e_camera_control_flags, unsigned short, k_number_of_camera_control_flags> c_camera_control_flags;

struct s_camera_control
{
	long user_index;
	bool active;
	real seconds_elapsed;
	real_euler_angles3d facing_delta;
	real_vector3d position_delta;
	real wheel_delta;

	/* true in the frame the button of the debug gamepad goes down */
	bool button_a_pressed;
	bool button_b_pressed;
	bool button_x_pressed;
	bool button_y_pressed;
};

typedef void (*camera_update_proc)(void *camera, s_camera_control const *controls, s_observer_command *result);

/* ---------- prototypes */

void director_initialize(void);
void director_initialize_for_saved_game(long game_state_proc_flags);
void director_initialize_for_new_map(void);
void director_dispose_from_old_map(void);
void director_dispose(void);
void director_game_tick(void);
void director_inhibit_facing(long user_index);
void director_inhibit_input(long user_index);
bool director_inhibited_facing(long user_index);
bool director_inhibited_input(long user_index);
void director_update(real dt);
void director_reset_user_game_camera(long user_index);
void director_debug_camera(bool enable);
s_observer_result const *director_get_debug_camera_observer(void);
void director_set_mode(e_director_mode mode);
e_director_mode director_get_mode(void);
void director_save_camera(void);
void director_load_camera_named(char const *name);
void director_load_camera(void);
void director_synchronize_with_remote_camera(s_observer_result const *remote_camera);
short director_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward);
short director_desired_perspective(long unit_index, short *seat_state);
void director_script_camera(bool enabled);
void director_set_quick_death_camera(long unit_index);
bool director_in_dead_cam(long user_index);
bool director_in_scripted_camera(void);
long director_get_deterministic_scripted_camera_cluster_index(void);
void director_notify_map_reset(void);
void director_save_camera_named(char const *name);
e_director_perspective director_get_perspective(long user_index);

/* ---------- globals */

extern bool *director_camera_scripted;
extern bool debug_camera_director;
extern bool g_director_persist_camera;
extern bool director_camera_switch_fast;
extern s_observer_result g_debug_camera_director_observer;
extern char const *k_camera_save_filename;
extern char const *k_xsync_camera_save_filename;

#endif // __DIRECTOR_H__
