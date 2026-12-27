#ifndef __INPUT_ABSTRACTION_H__
#define __INPUT_ABSTRACTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_controller_index;
union real_euler_angles2d;

/* ---------- constants */

enum
{
	_button_jump = 0,
	_button_switch_grenade,
	_button_action_reload,
	_button_switch_weapon,
	_button_melee_attack,
	_button_flashlight,
	_button_throw_grenade,
	_button_fire,
	_button_start,
	_button_back,
	_button_crouch,
	_button_scope_zoom,
	_button_lean_left,
	_button_lean_right,
	_button_accept,
	_button_cancel,
	NUMBER_OF_CONTROL_BUTTONS
};

enum e_button_preset
{
	_button_preset_standard = 0,
	_button_preset_south_paw,
	_button_preset_boxer,
	_button_preset_green_thumb,
	k_number_of_button_presets
};

enum e_joystick_preset
{
	_joystick_preset_standard = 0,
	_joystick_preset_south_paw,
	_joystick_preset_legacy,
	_joystick_preset_legacy_south_paw,
	k_number_of_joystick_presets
};

/* input_abstraction_update_device_changes flags */
enum
{
	_device_change_controller0_removed_bit = 0,
	_device_change_controller1_removed_bit,
	_device_change_controller2_removed_bit,
	_device_change_controller3_removed_bit,
	_device_change_mutop0_removed_bit,
	_device_change_mubottom0_removed_bit,
	_device_change_mutop1_removed_bit,
	_device_change_mubottom1_removed_bit,
	_device_change_mutop2_removed_bit,
	_device_change_mubottom2_removed_bit,
	_device_change_mutop3_removed_bit,
	_device_change_mubottom3_removed_bit,
	_device_change_controller0_inserted_bit,
	_device_change_controller1_inserted_bit,
	_device_change_controller2_inserted_bit,
	_device_change_controller3_inserted_bit,
	_device_change_mutop0_inserted_bit,
	_device_change_mubottom0_inserted_bit,
	_device_change_mutop1_inserted_bit,
	_device_change_mubottom1_inserted_bit,
	_device_change_mutop2_inserted_bit,
	_device_change_mubottom2_inserted_bit,
	_device_change_mutop3_inserted_bit,
	_device_change_mubottom3_inserted_bit,
	NUMBER_OF_DEVICE_CHANGE_FLAGS,

	DEVICES_REMOVED = FLAG_RANGE(_device_change_controller0_removed_bit, _device_change_mubottom3_removed_bit),
	DEVICES_INSERTED = FLAG_RANGE(_device_change_controller0_inserted_bit, _device_change_mubottom3_inserted_bit)
};

/* ---------- types */

struct gamepad_input_preferences
{
	real yaw_rate;
	real pitch_rate;
	byte control_to_gamepad_button_mapping[NUMBER_OF_CONTROL_BUTTONS];
	short joystick_controls;
	bool invert_look;
	bool invert_aircraft_control;
};

struct game_input_state
{
	byte button_frames[NUMBER_OF_CONTROL_BUTTONS];
	word button_msec[NUMBER_OF_CONTROL_BUTTONS];
	real left_trigger;
	real right_trigger;
	real forward_movement;
	real strafe;
	real yaw;
	real pitch;
	real lookstick_pitch; /* never inverted */
	byte secondary_fire_button; /* the control on the trigger that does not fire */
	byte tertiary_fire_button; /* the control on the B button */
	bool triggers_swapped;
};

/* ---------- prototypes */

void input_abstraction_initialize(void);
void input_abstraction_dispose(void);
void input_abstraction_reset_controller_detection_timer(void);
void input_abstraction_update(void);
void input_abstraction_get_default_preferences(gamepad_input_preferences *preferences);
void input_abstraction_get_controller_preferences(e_controller_index controller_index, gamepad_input_preferences *preferences);
void input_abstraction_set_controller_preferences(e_controller_index controller_index, gamepad_input_preferences const *preferences);
void input_abstraction_get_input_state(e_controller_index controller_index, game_input_state *input_state);
void input_abstraction_update_device_changes(unsigned long device_change_flags);
void input_abstraction_get_player_look_angular_velocity(e_controller_index controller_index, real_euler_angles2d *angular_velocity);

/* ---------- globals */

static real const k_player_default_look_yaw_rate = 120.0f;
static real const k_player_default_look_pitch_rate = 60.0f;

#endif // __INPUT_ABSTRACTION_H__
