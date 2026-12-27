#ifndef __INPUT_ABSTRACTION_H__
#define __INPUT_ABSTRACTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#include <stdio.h>

/* ---------- forward declarations */

enum e_controller_index;
union real_euler_angles2d;
struct s_controller_settings;

/* ---------- constants */

/* 2007: the controls of gamepad, keyboard and mouse. The names are those of the control file (control_names in input_abstraction.cpp);
the assertions have NUMBER_OF_EXTENDED_CONTROL_BUTTONS and the four _extended_button_gamepad_... */
enum
{
	_button_jump = 0,
	_button_trick,
	_button_brake,
	_button_switch_grenade,
	_button_switch_weapon,
	_button_melee_attack,
	_button_flashlight,
	_button_throw_grenade,
	_button_speed_boost,
	_button_e_brake,
	_button_fire,
	_button_start,
	_button_back,
	_button_crouch,
	_button_scope_zoom,
	_button_scope_zoom_in,
	_button_scope_zoom_out,
	_button_lean_left,
	_button_lean_right,
	_button_accept,
	_button_cancel,
	_button_banshee_bomb,
	_button_dual_wield_primary_fire,
	_button_dual_wield_secondary_fire,
	_button_vehicle_primary_fire,
	_button_vehicle_secondary_fire,
	_button_text_chat_toggle,
	_button_text_chat_team,
	_button_ui_scroll_up,
	_button_ui_scroll_down,
	_button_team_voice,
	_button_flip_vehicle,
	_button_touch_device,
	_button_enter_vehicle,
	_button_board_vehicle,
	_button_evict_from_vehicle,
	_button_trade_weapon,
	_button_pick_up_primary_weapon,
	_button_pick_up_primary_multiplayer_weapon,
	_button_pick_up_secondary_weapon,
	_button_pick_up_secondary_multiplayer_weapon,
	_button_put_away_secondary_weapon,
	_button_put_away_or_drop_secondary_weapon,
	_button_reload,
	_button_exit_vehicle,
	NUMBER_OF_CONTROL_BUTTONS,

	_extended_button_move_forward = NUMBER_OF_CONTROL_BUTTONS,
	_extended_button_move_backward,
	_extended_button_strafe_left,
	_extended_button_strafe_right,
	_extended_button_mouse_yaw_left,
	_extended_button_mouse_yaw_right,
	_extended_button_mouse_pitch_forward,
	_extended_button_mouse_pitch_backward,
	_extended_button_gamepad_yaw_left,
	_extended_button_gamepad_yaw_right,
	_extended_button_gamepad_pitch_forward,
	_extended_button_gamepad_pitch_backward,
	NUMBER_OF_EXTENDED_CONTROL_BUTTONS,

	/* names of others for the same: 2004 and player_control.cpp */
	_button_action_reload = _button_reload,
	_extended_button_scoreboard = _button_back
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

/* the devices that a button of a control belongs to; the names are ours */
enum
{
	_input_device_mouse = 0,
	_input_device_keyboard,
	_input_device_gamepad
};

/* gamepad_input_preferences::active_input */
enum
{
	_input_type_mouse_and_keyboard = 0,
	_input_type_gamepad,
	NUMBER_OF_INPUT_TYPES
};

enum
{
	MAX_BUTTONS_PER_CONTROL = 8
};

/* the names of the members and methods are ours, but for button_count and buttons */
struct s_input_button_mapping
{
	long device;
	long button;
	long msec_held; /* the button counts once it is held longer than this */
};

struct s_input_control
{
	bool add_button(long device, long button, long msec_held, bool return_value_handled);
	bool remove_button(long button_index);

	long button_count;
	s_input_button_mapping buttons[MAX_BUTTONS_PER_CONTROL];
};

/* the names of most members are those of the control file */
struct gamepad_input_preferences
{
	long get_button_for_control(long game_control, long *out_device) const;
	char const *get_button_name_for_control(long game_control) const;

	real mouse_yaw_rate;
	real mouse_pitch_rate;
	real yaw_rate;
	real pitch_rate;
	bool invert_look;
	bool mouse_invert_look;
	bool invert_aircraft_control;
	union
	{
		s_input_control game_controls_to_hardware[NUMBER_OF_EXTENDED_CONTROL_BUTTONS];
		s_input_control controls[NUMBER_OF_EXTENDED_CONTROL_BUTTONS]; // the name before the assertions of the keyboard settings were seen
	};
	union
	{
		long active_input;
		long unknown1658; // the name before this file was converted
	};
	real binary_yaw_rate;
	real binary_pitch_rate;
	real stick_threshold;
	real mouse_delta_threshold;
	real mouse_wheel_threshold;
	bool invert_dual_wield;
	real mouse_acceleration;
	union
	{
		word dead_zone_left_x;
		word unknown1678; // the name before this file was converted
	};
	union
	{
		word dead_zone_left_y;
		word unknown167A; // the name before this file was converted
	};
	union
	{
		word dead_zone_right_x;
		word unknown167C; // the name before this file was converted
	};
	union
	{
		word dead_zone_right_y;
		word unknown167E; // the name before this file was converted
	};
};

/* the name that the structure had on the board before input_abstraction.cpp was converted */
#define s_input_preferences gamepad_input_preferences

/* The members marked with 2004 do not exist in 2007: player_control.cpp uses them until it is converted. Remove them then. */
struct game_input_state
{
	byte button_frames[NUMBER_OF_CONTROL_BUTTONS];
	word button_msec[NUMBER_OF_CONTROL_BUTTONS];
	union
	{
		real primary_trigger;
		real right_trigger; // 2004
	};
	union
	{
		real secondary_trigger;
		real left_trigger; // 2004
	};
	real forward_movement;
	real strafe;
	real mouse_yaw;
	real mouse_pitch;
	union
	{
		real gamepad_yaw;
		real yaw; // 2004
	};
	union
	{
		real gamepad_pitch;
		real pitch; // 2004
	};
	real mouse_lookstick_pitch; /* never inverted */
	union
	{
		real gamepad_lookstick_pitch; /* never inverted */
		real lookstick_pitch; // 2004
	};
	union
	{
		unsigned __int64 dual_wield_conflicting_controls; /* the controls that share a button with those for firing two weapons */
		struct // 2004
		{
			byte secondary_fire_button;
			byte tertiary_fire_button;
			bool triggers_swapped;
		};
	};
};

/* ---------- prototypes */

void input_abstraction_initialize(void);
void input_abstraction_dispose(void);
void input_abstraction_reset_controller_detection_timer(void);
long input_abstraction_get_primary_fire_button(long unit_index);
long input_abstraction_get_secondary_fire_button(long unit_index);
void input_abstraction_set_active_input(e_controller_index controller_index, long active_input);
long input_abstraction_get_active_input(e_controller_index controller_index);
bool input_type_is_mouse_and_keyboard(long input_type);
void input_abstraction_update(void);
s_input_button_mapping input_abstraction_get_button_mapping(long game_control, long button_index, gamepad_input_preferences const *preferences);
bool input_abstraction_control_is_mapped(long game_control);
void input_abstraction_read_control_file(FILE *f, gamepad_input_preferences *preferences);
char const *input_abstraction_get_language_name(void);
long input_abstraction_get_localized_key(long key_code);
bool control_is_text_chat(long game_control);
bool control_is_reserved_for_interface(long game_control);
bool input_abstraction_get_default_preferences(gamepad_input_preferences *preferences, short joystick_preset, byte button_preset, byte keyboard_preset, bool caller_handles_failures);
void input_abstraction_controller_settings_to_preferences(gamepad_input_preferences *preferences, s_controller_settings const *controller_settings);
void input_abstraction_preferences_to_controller_settings(gamepad_input_preferences const *preferences, s_controller_settings *controller_settings);
void input_abstraction_get_controller_preferences(e_controller_index controller_index, gamepad_input_preferences *preferences);
void input_abstraction_set_controller_preferences(e_controller_index controller_index, gamepad_input_preferences const *preferences);
void input_abstraction_get_input_state(e_controller_index controller_index, game_input_state *input_state);
long input_abstraction_get_button_frames(e_controller_index controller_index, long button_index);
void input_abstraction_update_device_changes(unsigned long device_change_flags);
void input_abstraction_get_player_mouse_look_angular_velocity(e_controller_index controller_index, real_euler_angles2d *angular_velocity);
void input_abstraction_get_player_look_angular_velocity(e_controller_index controller_index, real_euler_angles2d *angular_velocity);

/* ---------- globals */

static real const k_player_default_look_yaw_rate = 120.0f;
static real const k_player_default_look_pitch_rate = 60.0f;
#ifndef TAG_BUILD
extern char const *mouse_input_strings[];
#endif

#endif // __INPUT_ABSTRACTION_H__
