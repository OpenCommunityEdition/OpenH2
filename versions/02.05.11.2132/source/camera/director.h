#ifndef __DIRECTOR_H__
#define __DIRECTOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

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
	NUMBER_OF_DIRECTOR_GAME_MODES
};

enum e_seat_state
{
	_not_in_seat = 0,
	_entering_seat,
	_seat_idle,
	_exiting_seat
};

/* control_bits of director_process_variables */
enum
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

struct observer_command;
struct observer_result;

/* ---------- types */

struct camera_control
{
	long user_index;
	bool active;
	real seconds_elapsed;
	real_euler_angles3d facing_delta;
	real_vector3d position_delta;
	real wheel_delta;
};

typedef void (*camera_update_proc)(void *camera, camera_control const *controls, observer_command *result);

/* ---------- prototypes */

void director_initialize(void);
void director_initialize_for_saved_game(void);
void director_initialize_for_new_map(void);
void director_dispose_from_old_map(void);
void director_dispose(void);
void director_inhibit_facing(long user_index);
void director_inhibit_input(long user_index);
bool director_inhibited_facing(long user_index);
bool director_inhibited_input(long user_index);
void director_update(real dt);
void director_set_mode(short mode);
void director_save_camera(void);
void director_load_camera(void);
void director_synchronize_with_remote_camera(observer_result const *remote_camera);
short director_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward);
short director_desired_perspective(long unit_index, short *seat_state);
void director_script_camera(bool enabled);
short director_get_perspective(long user_index);

/* ---------- globals */

extern bool *director_camera_scripted;
extern bool director_camera_switch_fast;

#endif // __DIRECTOR_H__
