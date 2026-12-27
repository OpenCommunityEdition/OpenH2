#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/cseries_windows.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_preset_options.h"
#include "input/input_xbox.h"
#include "main/debug_keys.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/player_profile.h"
#include "shell/shell.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "toolbox/file_parser.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#undef memcpy
#undef memset
#undef memmove

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\input_abstraction.cpp"

#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))

enum
{
	INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS = 2000,
	INPUT_INITIAL_ELAPSED_MSEC = 16,
	INPUT_MAXIMUM_ELAPSED_MSEC = 500,
	MAXIMUM_CONTROL_FILE_FIELD_LENGTH = 128,
	NUMBER_OF_KEY_CODES = 293,
	NUMBER_OF_LOCALIZED_KEY_LOCATIONS = 16,
	NUMBER_OF_SAVED_BUTTONS_PER_CONTROL = 5,
	NUMBER_OF_MOUSE_ACCELERATION_STEPS = 7,
	MAXIMUM_MOUSE_COUNTS = 10000,

	/* those of XINPUT */
	LEFT_THUMB_DEAD_ZONE = 7849,
	RIGHT_THUMB_DEAD_ZONE = 8689
};

/* what follows the buttons of the mouse in the control file */
enum
{
	_mouse_delta_x_left = NUMBER_OF_MOUSE_BUTTONS,
	_mouse_delta_x_right,
	_mouse_delta_y_up,
	_mouse_delta_y_down,
	_mouse_delta_w_forward,
	_mouse_delta_w_back
};

/* what follows the buttons of the gamepad in the control file */
enum
{
	_gamepad_left_stick_up = NUMBER_OF_GAMEPAD_BUTTONS,
	_gamepad_left_stick_down,
	_gamepad_left_stick_left,
	_gamepad_left_stick_right,
	_gamepad_right_stick_up,
	_gamepad_right_stick_down,
	_gamepad_right_stick_left,
	_gamepad_right_stick_right
};

// MCC adds five presets to the Vista set. Their original names are unknown.
enum
{
	_button_preset_unknown4 = 4,
	_button_preset_unknown5,
	_button_preset_unknown6,
	_button_preset_unknown7,
	_button_preset_unknown8,
	k_number_of_mcc_button_presets
};

enum
{
	k_mcc_action_count = 66,
	k_gamepad_hold_msec = 233
};

/* the names are guesses after what they do */
enum
{
	_keyboard_preset_standard = 0,
	_keyboard_preset_alternate,
	_keyboard_preset_left_handed,
	_keyboard_preset_left_handed_alternate,
	k_keyboard_preset_custom
};

static real const k_mouse_yaw_rate_reduction = 30.0f;
static real const k_mouse_pitch_rate_reduction = 15.0f;
static real const k_default_mouse_acceleration = 0.7f;

#define MOUSE_ACCELERATION_PERIOD_MSEC 16.0f

/* the keys of the defaults that lie elsewhere on other keyboards; the tools only have those of the English one. The name is ours */
#define LOCALIZED_KEY(key) get_localized_key(language, (key))

/* ---------- types */

struct s_control_state
{
	real value;
	byte frames;
	word msec;
};

struct s_mouse_acceleration_step
{
	long counts;
	long unaccelerated_counts;
	real scale;
	real speed_factor;
};

struct s_input_strings
{
	char const **strings;
	long count;
};

struct _input_abstraction_globals
{
	gamepad_input_preferences player_controller_settings[k_number_of_controllers];
	s_control_state control_states[k_number_of_controllers][NUMBER_OF_EXTENDED_CONTROL_BUTTONS];
	game_input_state input_state[k_number_of_controllers];
	unsigned long device_enumeration_startup_timer;
	bool controller_available[k_number_of_controllers];
	bool initialized;
};

static_assert(sizeof(_input_abstraction_globals) == 0x69A0, "_input_abstraction_globals");

/* ---------- prototypes */

long unit_index_from_controller_index(e_controller_index controller_index);
long stick_from_gamepad_button(long button);
long get_localized_key(long language, long key_code);
bool controller_currently_used_to_pilot_aircraft(e_controller_index controller_index);

/* ---------- globals */

static char const *control_names[NUMBER_OF_EXTENDED_CONTROL_BUTTONS] =
{
	"jump",
	"trick",
	"brake",
	"switch_grenade",
	"switch_weapon",
	"melee_attack",
	"flashlight",
	"throw_grenade",
	"speed_boost",
	"e_brake",
	"fire",
	"start",
	"back",
	"crouch",
	"scope_zoom",
	"scope_zoom_in",
	"scope_zoom_out",
	"lean_left",
	"lean_right",
	"accept",
	"cancel",
	"banshee_bomb",
	"dual_wield_primary_fire",
	"dual_wield_secondary_fire",
	"vehicle_primary_fire",
	"vehicle_secondary_fire",
	"text_chat_toggle",
	"text_chat_team",
	"ui_scroll_up",
	"ui_scroll_down",
	"button team voice",
	"roster",
	"ping_navpoints",
	"show_scoreboard",
	"flip_vehicle",
	"touch_device",
	"enter_vehicle",
	"board_vehicle",
	"evict_from_vehicle",
	"trade_weapon",
	"pick_up_primary_weapon",
	"pick_up_primary_multiplayer_weapon",
	"pick_up_secondary_weapon",
	"pick_up_secondary_multiplayer_weapon",
	"put_away_secondary_weapon",
	"put_away_or_drop_secondary_weapon",
	"reload",
	"exit_vehicle",
	"move_forward",
	"move_backward",
	"strafe_left",
	"strafe_right",
	"mouse_yaw_left",
	"mouse_yaw_right",
	"mouse_pitch_forward",
	"mouse_pitch_backward",
	"gamepad_yaw_left",
	"gamepad_yaw_right",
	"gamepad_pitch_forward",
	"gamepad_pitch_backward"
};

struct s_mouse_acceleration
{
	real last_mouse_acceleration;
	s_mouse_acceleration_step mouse_acceleration_steps[2][NUMBER_OF_MOUSE_ACCELERATION_STEPS];
};

static s_mouse_acceleration mouse_acceleration =
{
	1.0f,
	{
		{
			{ 0, 0, 0.00075f, 0.4f },
			{ 2, 16, 0.001f, 0.4f },
			{ 8, 32, 0.001125f, 0.5f },
			{ 16, 64, 0.001125f, 0.6f },
			{ 32, 96, 0.00125f, 0.8f },
			{ 64, 128, 0.0015f, 1.0f },
			{ 10000, 10000, 0.0015f, 1.0f }
		},
		{
			{ 0, 0, 0.00075f, 0.4f },
			{ 2, 16, 0.001f, 0.4f },
			{ 8, 32, 0.001125f, 0.5f },
			{ 16, 64, 0.001125f, 0.6f },
			{ 32, 96, 0.00125f, 0.8f },
			{ 64, 128, 0.0015f, 1.0f },
			{ 10000, 10000, 0.0015f, 1.0f }
		}
	}
};

static real mouse_speed = 1.0f;

char const *mouse_input_strings[] =
{
	"mouse_button_left",
	"mouse_button_middle",
	"mouse_button_right",
	"mouse_button_4",
	"mouse_button_5",
	"mouse_button_6",
	"mouse_button_7",
	"mouse_button_8",
	"mouse_delta_x_left",
	"mouse_delta_x_right",
	"mouse_delta_y_up",
	"mouse_delta_y_down",
	"mouse_delta_w_forward",
	"mouse_delta_w_back"
};

static char const *gamepad_input_strings[] =
{
	"gamepad_analog_button_left_trigger",
	"gamepad_analog_button_right_trigger",
	"gamepad_binary_button_dpad_up",
	"gamepad_binary_button_dpad_down",
	"gamepad_binary_button_dpad_left",
	"gamepad_binary_button_dpad_right",
	"gamepad_binary_button_start",
	"gamepad_binary_button_back",
	"gamepad_binary_button_left_thumb",
	"gamepad_binary_button_right_thumb",
	"gamepad_binary_button_left_shoulder",
	"gamepad_binary_button_right_shoulder",
	"gamepad_binary_button_a",
	"gamepad_binary_button_b",
	"gamepad_binary_button_x",
	"gamepad_binary_button_y",
	"gamepad_analog_left_stick_up",
	"gamepad_analog_left_stick_down",
	"gamepad_analog_left_stick_left",
	"gamepad_analog_left_stick_right",
	"gamepad_analog_right_stick_up",
	"gamepad_analog_right_stick_down",
	"gamepad_analog_right_stick_left",
	"gamepad_analog_right_stick_right"
};

_input_abstraction_globals input_abstraction_globals;

/* ---------- public code */

void input_abstraction_reset_controller_detection_timer(void)
{
	input_abstraction_globals.device_enumeration_startup_timer = system_milliseconds();
}

long input_abstraction_get_primary_fire_button(long unit_index)
{
	if (unit_index != NONE && unit_is_in_vehicle(unit_index))
	{
		return _button_vehicle_primary_fire;
	}
	else if (unit_index != NONE && unit_is_dual_wielding(unit_index))
	{
		return _button_dual_wield_primary_fire;
	}
	else
	{
		return _button_fire;
	}
}

long input_abstraction_get_secondary_fire_button(long unit_index)
{
	if (unit_index != NONE && unit_is_in_vehicle(unit_index))
	{
		return _button_vehicle_secondary_fire;
	}
	else
	{
		return _button_dual_wield_secondary_fire;
	}
}

/* the faster the mouse moves, the more a count is worth */

long unit_index_from_controller_index(e_controller_index controller_index)
{
	long player_index = player_index_from_controller_index(controller_index);

	return player_index == NONE ? NONE : (DATUM_GET(player_data, player_index, player_datum))->unit_index;
}

long stick_from_gamepad_button(long button)
{
	if (button >= _gamepad_left_stick_up && button <= _gamepad_left_stick_right)
	{
		return _gamepad_stick_left;
	}
	else if (button >= _gamepad_right_stick_up && button <= _gamepad_right_stick_right)
	{
		return _gamepad_stick_right;
	}
	else
	{
		return NONE;
	}
}

/* an original bug: the strings of the gamepad stand where those of the keyboard should, and the gamepad has none */

long input_abstraction_get_localized_key(long key_code)
{
	e_language language = get_current_language();

	if (language == _language_french)
	{
		if (key_code == _key_c_cedilla)
		{
			return _key_9;
		}

		if (key_code == _key_caret)
		{
			return _key_right_bracket;
		}

		if (key_code == _key_semicolon)
		{
			return _key_period;
		}
	}

	if (language == _language_japanese && key_code == _key_semicolon)
	{
		return _key_plus;
	}

	if (language == _language_italian && key_code == _key_u_grave)
	{
		return _key_forwardslash;
	}

	return key_code;
}

bool control_is_text_chat(long game_control)
{
	bool result = false;

	result |= game_control == _button_text_chat_toggle;
	result |= game_control == _button_text_chat_team;

	return result;
}

bool control_is_reserved_for_interface(long game_control)
{
	bool result = false;

	result |= game_control == _button_ui_scroll_up;
	result |= game_control == _button_ui_scroll_down;
	result |= game_control == _button_accept;
	result |= game_control == _button_cancel;
	result |= game_control == _button_start;
	result |= game_control == _button_back;

	return result;
}

/* the key that lies on the keyboard of a language where the given one lies on the English keyboard */

void input_abstraction_update_device_changes(unsigned long device_change_flags)
{
	static unsigned long time_of_first_device_insertion = 0;

	if (input_abstraction_globals.initialized)
	{
		if (device_change_flags &&
			(system_milliseconds() - input_abstraction_globals.device_enumeration_startup_timer >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS ||
			(time_of_first_device_insertion && system_milliseconds() - time_of_first_device_insertion >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS)))
		{
			bink_playback_stop_due_to_input_device_change();
		}

		if (device_change_flags & DEVICES_REMOVED)
		{
			/* nothing happens when a device is removed */
		}

		if ((device_change_flags & DEVICES_INSERTED) && !time_of_first_device_insertion)
		{
			time_of_first_device_insertion = system_milliseconds();
		}
	}
}

/* ---------- private code */

bool controller_currently_used_to_pilot_aircraft(e_controller_index controller_index)
{
	long controlled_unit_index = unit_index_from_controller_index(controller_index);
	bool result = false;

	if (controlled_unit_index != NONE)
	{
		unit_datum const *unit = (unit_datum const *)object_get_and_verify_type(controlled_unit_index, _object_mask_unit);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum const *parent = (unit_datum const *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
			struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, parent->definition_index);

			match_assert(THIS_FILE, 2848, vehicle_definition);

			if (vehicle_definition->vehicle.type == _vehicle_type_human_plane || vehicle_definition->vehicle.type == _vehicle_type_alien_fighter)
			{
				unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2239, vehicle_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

				if (seat->flags.test(_unit_seat_driver_bit))
				{
					result = true;
				}
			}
		}
	}

	return result;
}

bool s_input_control::add_button(long device, long button, long msec_held, bool return_value_handled)
{
	if (button_count < NUMBEROF(buttons) && button_count >= 0)
	{
		buttons[button_count].device = device;
		buttons[button_count].button = button;
		buttons[button_count].msec_held = msec_held;
		button_count++;

		return true;
	}
	else
	{
		match_assert(THIS_FILE, 886, button_count >= 0);
		match_assert(THIS_FILE, 887, return_value_handled || (button_count < NUMBEROF(buttons)));

		return false;
	}
}

static __forceinline bool remove_control_button(s_input_control *control, long button_index)
{
	match_assert(THIS_FILE, 894, button_index >=0);
	match_assert(THIS_FILE, 895, button_index < MAX_BUTTONS_PER_CONTROL);

	if (control->button_count <= 0)
	{
		return false;
	}

	if (button_index != MAX_BUTTONS_PER_CONTROL - 1)
	{
		memmove(&control->buttons[button_index], &control->buttons[button_index + 1], (MAX_BUTTONS_PER_CONTROL - button_index - 1) * sizeof(control->buttons[0]));
	}

	if (button_index < control->button_count)
	{
		control->button_count--;
	}

	return true;
}

bool s_input_control::remove_button(long button_index)
{
	return remove_control_button(this, button_index);
}

/* an original bug: the strings of the gamepad stand where those of the keyboard should, and the gamepad has none */
void get_input_strings(long device, char const ***out_strings, long *out_count)
{
	static s_input_strings all_input_strings[] =
	{
		{ mouse_input_strings, NUMBEROF(mouse_input_strings) },
		{ gamepad_input_strings, NUMBEROF(gamepad_input_strings) }
	};

	if (device < NUMBEROF(all_input_strings) && device >= 0)
	{
		*out_strings = all_input_strings[device].strings;
		*out_count = all_input_strings[device].count;
	}
}

long input_type_from_device(long device)
{
	switch (device)
	{
	case _input_device_mouse:
	case _input_device_keyboard:
		return _input_type_mouse_and_keyboard;
	case _input_device_gamepad:
		return _input_type_gamepad;
	default:
		match_assert(THIS_FILE, 961, 0);
	}

	return _input_type_mouse_and_keyboard;
}

long gamepad_input_preferences::get_button_for_control(long game_control, long *out_device) const
{
	long button = NONE;

	if (game_control >= 0 && game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS)
	{
		for (long button_index = 0; button_index < controls[game_control].button_count; button_index++)
		{
			if (input_type_from_device(controls[game_control].buttons[button_index].device) == active_input)
			{
				button = controls[game_control].buttons[button_index].button;

				if (out_device)
				{
					*out_device = controls[game_control].buttons[button_index].device;
				}
				break;
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 986, 0 && "invalid game_control");
	}

	return button;
}

s_input_button_mapping input_abstraction_get_button_mapping(long game_control, long button_index, gamepad_input_preferences const *preferences_or_null)
{
	s_input_button_mapping ret_val = { 3, 0, 0 };
	gamepad_input_preferences const &preferences = preferences_or_null ? *preferences_or_null : input_abstraction_globals.player_controller_settings[_controller0];

	if (game_control >= 0 && game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS)
	{
		if (button_index == NONE)
		{
			ret_val = preferences.controls[game_control].buttons[0];
		}
		else
		{
			if (button_index >= preferences.controls[game_control].button_count || button_index < 0)
			{
				button_index = 0;
			}

			ret_val = preferences.controls[game_control].buttons[button_index];

			return ret_val;
		}

		for (long index = 0; index < preferences.controls[game_control].button_count; index++)
		{
			if (input_type_from_device(preferences.controls[game_control].buttons[index].device) == preferences.active_input)
			{
				ret_val = preferences.controls[game_control].buttons[index];
				break;
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 1025, 0 && game_control && "invalid game_control");
	}

	return ret_val;
}

bool input_abstraction_control_is_mapped(long game_control)
{
	gamepad_input_preferences const *preferences = &input_abstraction_globals.player_controller_settings[_controller0];

	if (game_control >= 0 && game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS)
	{
		for (long button_index = 0; button_index < preferences->controls[game_control].button_count; button_index++)
		{
			if (input_type_from_device(preferences->controls[game_control].buttons[button_index].device) == preferences->active_input)
			{
				return true;
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 1047, 0 && "invalid game_control");
	}

	return false;
}

char const *gamepad_input_preferences::get_button_name_for_control(long game_control) const
{
	char const *button_name = NULL;
	long device_type = _input_device_mouse;
	long button = get_button_for_control(game_control, &device_type);

	if (button != NONE)
	{
		char const **current_input_strings = NULL;
		long current_input_strings_count = 0;

		get_input_strings(device_type, &current_input_strings, &current_input_strings_count);

		if (current_input_strings && button < current_input_strings_count)
		{
			button_name = current_input_strings[button];
		}
	}

	return button_name;
}

void find_dual_wield_conflicts(gamepad_input_preferences const *preferences, e_controller_index controller_index)
{
	game_input_state *input = &input_abstraction_globals.input_state[controller_index];
	long dual_wield_buttons[] = { _button_dual_wield_primary_fire, _button_dual_wield_secondary_fire };

	input->dual_wield_conflicting_controls = 0;

	for (long dual_wield_index = 0; dual_wield_index < NUMBEROF(dual_wield_buttons); dual_wield_index++)
	{
		s_input_control const *dual_wield_control = &preferences->controls[dual_wield_buttons[dual_wield_index]];

		for (long dual_wield_button_index = 0; dual_wield_button_index < dual_wield_control->button_count; dual_wield_button_index++)
		{
			if (input_type_from_device(dual_wield_control->buttons[dual_wield_button_index].device) != preferences->active_input)
			{
				continue;
			}

			for (long game_control = 0; game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; game_control++)
			{
				bool ignore = false;

				for (long index = 0; index < NUMBEROF(dual_wield_buttons); index++)
				{
					if (game_control == dual_wield_buttons[index])
					{
						ignore = true;
						break;
					}
				}

				if (game_control == _button_fire && dual_wield_buttons[dual_wield_index] == _button_dual_wield_primary_fire)
				{
					ignore = true;
				}

				if (ignore)
				{
					continue;
				}

				long button_index = 0;
				if (preferences->controls[game_control].button_count <= button_index)
				{
					continue;
				}

				unsigned __int64 &conflicts = input->dual_wield_conflicting_controls;
				for (; button_index < preferences->controls[game_control].button_count; button_index++)
				{
					if (preferences->controls[game_control].buttons[button_index].button == dual_wield_control->buttons[dual_wield_button_index].button &&
						input_type_from_device(preferences->controls[game_control].buttons[button_index].device) == preferences->active_input)
					{
						conflicts |= 1i64 << game_control;
					}
				}
			}
		}
	}
}

void input_abstraction_preferences_to_controller_settings(gamepad_input_preferences const *preferences, s_controller_settings *controller_settings)
{
	match_assert(THIS_FILE, 2694, preferences);
	match_assert(THIS_FILE, 2695, controller_settings);

	memset(controller_settings->controls, NONE, sizeof(controller_settings->controls));

	for (long game_control = 0; game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; game_control++)
	{
		controller_settings->controls[game_control].button_count = preferences->controls[game_control].button_count;

		for (long button_index = 0; button_index < NUMBER_OF_SAVED_BUTTONS_PER_CONTROL; button_index++)
		{
			*(s_input_button_mapping *)&controller_settings->controls[game_control].buttons[button_index] = preferences->controls[game_control].buttons[button_index];
		}
	}
	controller_settings->flags.set(_controller_settings_flag_unknown14, preferences->unknown17C1);
	controller_settings->flags.set(_controller_settings_flag_unknown10, preferences->unknown18);
}

void input_abstraction_get_controller_preferences(e_controller_index controller_index, gamepad_input_preferences *preferences)
{
	match_assert(THIS_FILE, 2718, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2719, preferences);

	memcpy(preferences, &input_abstraction_globals.player_controller_settings[controller_index], sizeof(gamepad_input_preferences));
}

void input_abstraction_set_controller_preferences(e_controller_index controller_index, gamepad_input_preferences const *preferences)
{
	match_assert(THIS_FILE, 2730, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2731, preferences);

	memcpy(&input_abstraction_globals.player_controller_settings[controller_index], preferences, sizeof(gamepad_input_preferences));
}

void input_abstraction_get_input_state(e_controller_index controller_index, game_input_state *input_state)
{
	match_assert(THIS_FILE, 2742, input_state);
	match_assert(THIS_FILE, 2743, controller_index>=0 && controller_index<k_number_of_controllers);

	*input_state = input_abstraction_globals.input_state[controller_index];
}

long input_abstraction_get_button_frames(e_controller_index controller_index, long button_index)
{
	match_assert(THIS_FILE, 2752, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2753, button_index >= 0 && button_index < NUMBER_OF_EXTENDED_CONTROL_BUTTONS);

	return input_abstraction_globals.input_state[controller_index].button_frames[button_index];
}

void input_abstraction_get_player_mouse_look_angular_velocity(e_controller_index controller_index, real_euler_angles2d *angular_velocity)
{
	match_assert(THIS_FILE, 2799, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2800, angular_velocity);

	angular_velocity->yaw = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].mouse_yaw_rate);
	angular_velocity->pitch = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].mouse_pitch_rate);
}

void input_abstraction_get_player_look_angular_velocity(e_controller_index controller_index, real_euler_angles2d *angular_velocity)
{
	match_assert(THIS_FILE, 2821, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2822, angular_velocity);

	angular_velocity->yaw = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].yaw_rate);
	angular_velocity->pitch = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].pitch_rate);
}

void input_abstraction_dispose(void)
{
	memset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));
}

void input_abstraction_initialize(void)
{
	memset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));

	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		s_input_preset_options options;
		options.swap = false;
		options.mode = 0;
		input_abstraction_get_default_preferences(&input_abstraction_globals.player_controller_settings[controller_index], _joystick_preset_standard, _button_preset_standard, _keyboard_preset_standard, &options, controller_index, false);
		find_dual_wield_conflicts(&input_abstraction_globals.player_controller_settings[controller_index], controller_index);
		input_abstraction_globals.controller_available[controller_index] = input_has_gamepad((short)controller_index, NULL);

		// The original loop uses the outer array count here.
		for (long control_index = 0; control_index < NUMBEROF(input_abstraction_globals.control_states); control_index++)
		{
			input_abstraction_globals.control_states[controller_index][control_index].value = 0.0f;
			input_abstraction_globals.control_states[controller_index][control_index].frames = 0;
			input_abstraction_globals.control_states[controller_index][control_index].msec = 0;
		}
	}

	input_abstraction_reset_controller_detection_timer();
	input_abstraction_globals.initialized = true;
}

void *shell_get_game_engine(void);
long mcc_action_to_game_control(byte action);

// These flags use 64 bits for the 60 controls. The Vista test macro shifts a 32-bit value.
struct s_game_control_mask
{
	unsigned __int64 flags;

	__forceinline bool test(long bit) const
	{
		match_assert(STATIC_ARRAYS_H, 1454, valid_bit(bit));
		return (flags & FLAG_64(bit)) != 0;
	}

	bool valid_bit(long bit) const
	{
		return VALID_INDEX(bit, NUMBER_OF_EXTENDED_CONTROL_BUTTONS);
	}
};

s_game_control_mask held_controls =
{
	FLAG_64(_button_touch_device) | FLAG_64(_button_enter_vehicle) |
	FLAG_64(_button_board_vehicle) | FLAG_64(_button_evict_from_vehicle) |
	FLAG_64(_button_trade_weapon) | FLAG_64(_button_pick_up_primary_weapon) |
	FLAG_64(_button_pick_up_primary_multiplayer_weapon) |
	FLAG_64(_button_pick_up_secondary_weapon) | FLAG_64(_button_pick_up_secondary_multiplayer_weapon)
};

s_game_control_mask switch_weapon_controls =
{
	FLAG_64(_button_put_away_secondary_weapon) | FLAG_64(_button_put_away_or_drop_secondary_weapon)
};

s_game_control_mask fire_controls =
{
	FLAG_64(_button_dual_wield_primary_fire) | FLAG_64(_button_vehicle_primary_fire)
};

s_game_control_mask vehicle_secondary_fire_controls =
{
	FLAG_64(_button_speed_boost) | FLAG_64(_button_e_brake)
};

s_game_control_mask pick_up_primary_controls =
{
	FLAG_64(_button_flip_vehicle) | FLAG_64(_button_touch_device) |
	FLAG_64(_button_enter_vehicle) | FLAG_64(_button_board_vehicle) |
	FLAG_64(_button_evict_from_vehicle) | FLAG_64(_button_trade_weapon) |
	FLAG_64(_button_pick_up_primary_multiplayer_weapon) | FLAG_64(_button_exit_vehicle)
};

s_game_control_mask pick_up_secondary_controls =
{
	FLAG_64(_button_pick_up_secondary_multiplayer_weapon)
};

// Only the three input callbacks are identified. The signatures are inferred.
struct s_input_game_engine
{
#define UNKNOWN_ENGINE_SLOT(n) virtual void unknown##n() = 0
#define UNKNOWN_ENGINE_SLOTS(n) \
	UNKNOWN_ENGINE_SLOT(n##0); UNKNOWN_ENGINE_SLOT(n##1); UNKNOWN_ENGINE_SLOT(n##2); UNKNOWN_ENGINE_SLOT(n##3); \
	UNKNOWN_ENGINE_SLOT(n##4); UNKNOWN_ENGINE_SLOT(n##5); UNKNOWN_ENGINE_SLOT(n##6); UNKNOWN_ENGINE_SLOT(n##7); \
	UNKNOWN_ENGINE_SLOT(n##8); UNKNOWN_ENGINE_SLOT(n##9)

	UNKNOWN_ENGINE_SLOTS(0);
	UNKNOWN_ENGINE_SLOTS(1);
	UNKNOWN_ENGINE_SLOTS(2);
	UNKNOWN_ENGINE_SLOTS(3);
	UNKNOWN_ENGINE_SLOTS(4);
	UNKNOWN_ENGINE_SLOTS(5);
	UNKNOWN_ENGINE_SLOTS(6);
	UNKNOWN_ENGINE_SLOTS(7);
	UNKNOWN_ENGINE_SLOT(80);
	UNKNOWN_ENGINE_SLOT(81);
	UNKNOWN_ENGINE_SLOT(82);
	UNKNOWN_ENGINE_SLOT(83);
	UNKNOWN_ENGINE_SLOT(84);
	UNKNOWN_ENGINE_SLOT(85);
	UNKNOWN_ENGINE_SLOT(86);
	UNKNOWN_ENGINE_SLOT(87);
	virtual bool get_gamepad_mapping(unsigned __int64 *mapping, long, long, long controller_index) = 0;
	UNKNOWN_ENGINE_SLOT(89);
	UNKNOWN_ENGINE_SLOT(90);
	UNKNOWN_ENGINE_SLOT(91);
	UNKNOWN_ENGINE_SLOT(92);
	UNKNOWN_ENGINE_SLOT(93);
	UNKNOWN_ENGINE_SLOT(94);
	UNKNOWN_ENGINE_SLOT(95);
	UNKNOWN_ENGINE_SLOT(96);
	UNKNOWN_ENGINE_SLOT(97);
	UNKNOWN_ENGINE_SLOT(98);
	virtual bool get_unknown318() = 0;
	UNKNOWN_ENGINE_SLOTS(10);
	UNKNOWN_ENGINE_SLOT(110);
	UNKNOWN_ENGINE_SLOT(111);
	UNKNOWN_ENGINE_SLOT(112);
	UNKNOWN_ENGINE_SLOT(113);
	UNKNOWN_ENGINE_SLOT(114);
	UNKNOWN_ENGINE_SLOT(115);
	virtual signed char const *get_action_buttons(unsigned __int64 id) = 0;
#undef UNKNOWN_ENGINE_SLOT
#undef UNKNOWN_ENGINE_SLOTS
};

void input_abstraction_controller_settings_to_preferences(gamepad_input_preferences *preferences, s_controller_settings const *controller_settings)
{
	match_assert(THIS_FILE, 2674, preferences);
	match_assert(THIS_FILE, 2675, controller_settings);

	memset(preferences->controls, NONE, sizeof(preferences->controls));

	for (long game_control = 0; game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; game_control++)
	{
		preferences->controls[game_control].button_count = controller_settings->controls[game_control].button_count;

		for (long button_index = 0; button_index < NUMBER_OF_SAVED_BUTTONS_PER_CONTROL; button_index++)
		{
			preferences->controls[game_control].buttons[button_index] = *(s_input_button_mapping const *)&controller_settings->controls[game_control].buttons[button_index];
		}
	}

	preferences->unknown17C1 = controller_settings->flags.test(_controller_settings_flag_unknown14);
	if (shell_get_game_engine() && static_cast<s_input_game_engine *>(shell_get_game_engine())->get_unknown318())
	{
		preferences->unknown18 = true;
	}
	else
	{
		preferences->unknown18 = controller_settings->flags.test(_controller_settings_flag_unknown10);
	}
}

void input_abstraction_set_active_input(e_controller_index controller_index, long active_input)
{
	if (input_abstraction_globals.player_controller_settings[controller_index].active_input != active_input)
	{
		input_abstraction_globals.player_controller_settings[controller_index].active_input = active_input;
		find_dual_wield_conflicts(&input_abstraction_globals.player_controller_settings[controller_index], controller_index);
	}
}

long input_abstraction_get_active_input(e_controller_index controller_index)
{
	return input_abstraction_globals.player_controller_settings[controller_index].active_input;
}

bool input_type_is_mouse_and_keyboard(long input_type)
{
	return input_type == _input_type_mouse_and_keyboard;
}

real accelerate_mouse(real acceleration, real speed, long counts)
{
	counts = PIN(counts, 0, MAXIMUM_MOUSE_COUNTS);

	real result = 0.0f;
	long step_index;

	if (counts != 0)
	{
		if (acceleration != mouse_acceleration.last_mouse_acceleration)
		{
			acceleration = PIN(acceleration, 0.0f, 1.0f);
			memcpy(mouse_acceleration.mouse_acceleration_steps[1], mouse_acceleration.mouse_acceleration_steps[0], sizeof(mouse_acceleration.mouse_acceleration_steps[1]));
			mouse_acceleration.last_mouse_acceleration = acceleration;

			for (step_index = 0; step_index < NUMBER_OF_MOUSE_ACCELERATION_STEPS; step_index++)
			{
				mouse_acceleration.mouse_acceleration_steps[1][step_index].counts = (long)(mouse_acceleration.mouse_acceleration_steps[0][step_index].unaccelerated_counts -
					(mouse_acceleration.mouse_acceleration_steps[0][step_index].unaccelerated_counts - mouse_acceleration.mouse_acceleration_steps[0][step_index].counts) * acceleration);
			}
		}

		for (step_index = 1; step_index < NUMBER_OF_MOUSE_ACCELERATION_STEPS; step_index++)
		{
			if (counts <= mouse_acceleration.mouse_acceleration_steps[1][step_index].counts)
			{
				real fraction = (real)(counts - mouse_acceleration.mouse_acceleration_steps[1][step_index - 1].counts) /
					(mouse_acceleration.mouse_acceleration_steps[1][step_index].counts - mouse_acceleration.mouse_acceleration_steps[1][step_index - 1].counts);
				real scale = mouse_acceleration.mouse_acceleration_steps[1][step_index - 1].scale +
					(mouse_acceleration.mouse_acceleration_steps[1][step_index].scale - mouse_acceleration.mouse_acceleration_steps[1][step_index - 1].scale) * fraction;

				scale = scale + speed * scale * mouse_acceleration.mouse_acceleration_steps[1][step_index].speed_factor;
				result = counts * scale;
				break;
			}
		}
	}

	return result;
}

long get_key_at_location_of(long language, long key_code)
{
	static long const german_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_u_umlaut, _key_plus, _key_o_umlaut, _key_a_umlaut, _key_sharp_s, _key_y, _key_q, _key_a,
		_key_w, _key_m, _key_comma, _key_period, _key_dash, _key_1, _key_3, _key_9
	};
	static long const japanese_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_left_bracket, _key_right_bracket, _key_plus, _key_semicolon, _key_caret, _key_z, _key_q, _key_a,
		_key_w, _key_m, _key_comma, _key_period, _key_forwardslash, _key_1, _key_3, _key_9
	};
	static long const french_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_caret, _key_dollar, _key_m, _key_u_grave, _key_asterisk, _key_w, _key_a, _key_q,
		_key_z, _key_colon, _key_period, _key_semicolon, _key_exclamation, _key_ampersand, _key_quote, _key_9
	};
	static long const spanish_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_backquote, _key_plus, _key_n_tilde, _key_acute, _key_apostrophe, _key_z, _key_q, _key_a,
		_key_w, _key_m, _key_comma, _key_period, _key_dash, _key_1, _key_3, _key_9
	};
	static long const italian_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_e_grave, _key_plus, _key_o_grave, _key_a_grave, _key_apostrophe, _key_z, _key_q, _key_a,
		_key_w, _key_m, _key_comma, _key_period, _key_dash, _key_1, _key_3, _key_9
	};
	static long const portuguese_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_acute, _key_left_bracket, _key_c_cedilla, _key_backquote, _key_dash, _key_z, _key_q, _key_a,
		_key_w, _key_m, _key_comma, _key_period, _key_semicolon, _key_1, _key_3, _key_9
	};
	long location = 0;

	switch (key_code)
	{
	case _key_left_bracket:
		location = 0;
		break;
	case _key_right_bracket:
		location = 1;
		break;
	case _key_semicolon:
		location = 2;
		break;
	case _key_apostrophe:
		location = 3;
		break;
	case _key_dash:
		location = 4;
		break;
	case _key_z:
		location = 5;
		break;
	case _key_q:
		location = 6;
		break;
	case _key_a:
		location = 7;
		break;
	case _key_w:
		location = 8;
		break;
	case _key_m:
		location = 9;
		break;
	case _key_comma:
		location = 10;
		break;
	case _key_period:
		location = 11;
		break;
	case _key_forwardslash:
		location = 12;
		break;
	case _key_1:
		location = 13;
		break;
	case _key_3:
		location = 14;
		break;
	case _key_9:
		location = 15;
		break;
	default:
		return key_code;
	}

	switch (language)
	{
	case _language_german:
		return german_key_locations[location];
	case _language_french:
		return french_key_locations[location];
	case _language_spanish:
		return spanish_key_locations[location];
	case _language_italian:
		return italian_key_locations[location];
	case _language_portuguese:
		return portuguese_key_locations[location];
	case _language_japanese:
		return japanese_key_locations[location];
	case _language_english:
		return key_code;
	}

	return key_code;
}

bool s_controller_settings_control::add_button(long device, long button, long msec_held, bool return_value_handled)
{
	if (button_count < NUMBEROF(buttons) && button_count >= 0)
	{
		buttons[button_count].device = device;
		buttons[button_count].button = button;
		buttons[button_count].modifier = msec_held;
		button_count++;

		return true;
	}
	else
	{
		match_assert(THIS_FILE, 923, button_count >= 0);
		match_assert(THIS_FILE, 924, return_value_handled || (button_count < NUMBEROF(buttons)));

		return false;
	}
}

// The two mode flags are checked separately. The second takes priority when both are set.
void s_input_preset_options::initialize(s_controller_settings const *settings)
{
	match_assert(THIS_FILE, 1679, settings);

	if (settings->flags.test(_controller_settings_flag_unknown13))
		swap = true;
	else
		swap = false;

	mode = 0;
	if (settings->flags.test(_controller_settings_flag_unknown11))
		mode = 1;
	if (settings->flags.test(_controller_settings_flag_unknown12))
		mode = 2;
}

bool s_input_preset_options::swap_buttons() const
{
	return swap;
}

bool s_input_preset_options::use_alternate_mode() const
{
	bool alternate = false;
	if ((signed char)mode != 0 && mode <= 2)
	{
		alternate = true;
	}
	return alternate;
}

bool s_input_preset_options::use_second_mode() const
{
	return mode == 2;
}

// The semantic name of this controller preference is still unknown.
real input_abstraction_get_player_setting_10(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 2812, controller_index>=0 && controller_index<k_number_of_controllers);
	return input_abstraction_globals.player_controller_settings[controller_index].unknown10;
}

struct s_input_stick
{
	real x;
	real y;
};

void update_input_state(e_controller_index controller_index, gamepad_input_preferences *preferences, gamepad_state const *gamepad,
	s_input_stick const *left_stick, s_input_stick const *right_stick, game_input_state *input);

static inline real stick_absolute_value(real value)
{
	return (real)fabs(value);
}

void input_abstraction_update(void)
{
	static real const one_over_short_max = 1.0f / SHORT_MAX;
	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		s_input_stick left_stick;
		s_input_stick right_stick;

		left_stick.x = 0.0f;
		left_stick.y = 0.0f;
		right_stick.x = 0.0f;
		right_stick.y = 0.0f;

		gamepad_input_preferences *preferences = &input_abstraction_globals.player_controller_settings[controller_index];
		game_input_state *input = &input_abstraction_globals.input_state[controller_index];
		gamepad_state const *gamepad = input_get_gamepad_state((short)controller_index);

		if (gamepad)
		{
			if (!preferences->unknown17C0)
			{
				real left_angle;
				real right_angle;

				{
					point2d const *stick_position = &gamepad->sticks[_gamepad_stick_left];
					real y = stick_position->y;
					real x = stick_position->x;
					real ooscale;

					left_angle = arctangent(y, x);
					ooscale = 1.0f / MAX(stick_absolute_value(sine(left_angle)), stick_absolute_value(cosine(left_angle)));
					left_stick.x = PIN(x * (real)one_over_short_max * ooscale, -1.0f, 1.0f);
					left_stick.y = PIN(y * (real)one_over_short_max * ooscale, -1.0f, 1.0f);
				}

				{
					point2d const *stick_position = &gamepad->sticks[_gamepad_stick_right];
					real y = stick_position->y;
					real x = stick_position->x;
					real ooscale;

					right_angle = arctangent(y, x);
					ooscale = 1.0f / MAX(stick_absolute_value(sine(right_angle)), stick_absolute_value(cosine(right_angle)));
					right_stick.x = PIN(x * (real)one_over_short_max * ooscale, -1.0f, 1.0f);
					right_stick.y = PIN(y * (real)one_over_short_max * ooscale, -1.0f, 1.0f);
				}
			}
			else
			{
				left_stick.x = PIN(gamepad->sticks[_gamepad_stick_left].x * one_over_short_max, -1.0f, 1.0f);
				left_stick.y = PIN(gamepad->sticks[_gamepad_stick_left].y * one_over_short_max, -1.0f, 1.0f);
				right_stick.x = PIN(gamepad->sticks[_gamepad_stick_right].x * one_over_short_max, -1.0f, 1.0f);
				right_stick.y = PIN(gamepad->sticks[_gamepad_stick_right].y * one_over_short_max, -1.0f, 1.0f);
			}

			if (!input_abstraction_globals.controller_available[controller_index])
			{
				input_abstraction_globals.controller_available[controller_index] = true;
			}
		}
		else
		{
			if (input_abstraction_globals.controller_available[controller_index])
			{
				/* the controller was unplugged: nothing is displayed */
			}

			input_abstraction_globals.controller_available[controller_index] = false;
		}

		update_input_state(controller_index, preferences, gamepad, &left_stick, &right_stick, input);
	}
}

void input_abstraction_read_control_file(FILE *f, gamepad_input_preferences *preferences)
{
	match_assert(THIS_FILE, 1131, f);

	long error_code = fseek(f, 0, SEEK_END);
	match_vassert(THIS_FILE, 1133, error_code == 0, "Error seeking in file");
	long file_size = ftell(f);
	error_code = fseek(f, 0, SEEK_SET);
	match_vassert(THIS_FILE, 1136, error_code == 0, "Error seeking in file");

	char *file_data = (char *)match_malloc(THIS_FILE, 1139, file_size);
	unsigned long bytes_read = fread(file_data, 1, file_size, f);
	file_parser fp(file_data, bytes_read, "\r\n");
	long device = NONE;

	while (fp.try_to_advance_line() && !fp.end_of_line)
	{
		if (fp.get_first_character() == ';')
		{
			continue;
		}
		else if (fp.get_first_character() == '[')
		{
			char raw_heading[MAXIMUM_CONTROL_FILE_FIELD_LENGTH];

			fp.get_string(raw_heading, sizeof(raw_heading), ']');

			char const *heading = &raw_heading[1];

			if (!csstricmp("keyboard_button_map", heading))
			{
				device = _input_device_keyboard;
			}
			else if (!csstricmp("mouse_button_map", heading))
			{
				device = _input_device_mouse;
			}
			else if (!csstricmp("gamepad_button_map", heading))
			{
				device = _input_device_gamepad;
			}
			else if (!csstricmp("general", heading))
			{
				device = NONE;
			}
			else
			{
				error(_error_silent, "invalid heading: \"[%s]\"", heading);
				device = NONE;
			}
		}
		else
		{
			char var[MAXIMUM_CONTROL_FILE_FIELD_LENGTH];
			char val[MAXIMUM_CONTROL_FILE_FIELD_LENGTH];

			fp.get_string(var, sizeof(var), '=');

			if (!fp.end_of_line)
			{
				if (device == NONE)
				{
					if (!csstricmp("debug_keys_enabled", var))
					{
						short temp = 0;

						fp.get_short_integer(&temp, '\t');
						debug_keys_enable(temp != 0);
					}
					else if (!csstricmp("mouse_acceleration", var))
					{
						fp.get_real(&preferences->mouse_acceleration, '\t');
					}
					else if (!csstricmp("mouse_yaw_rate", var))
					{
						fp.get_real(&preferences->mouse_yaw_rate, '\t');
					}
					else if (!csstricmp("mouse_pitch_rate", var))
					{
						fp.get_real(&preferences->mouse_pitch_rate, '\t');
					}
					else if (!csstricmp("gamepad_yaw_rate", var))
					{
						fp.get_real(&preferences->yaw_rate, '\t');
					}
					else if (!csstricmp("gamepad_pitch_rate", var))
					{
						fp.get_real(&preferences->pitch_rate, '\t');
					}
					else if (!csstricmp("binary_yaw_rate", var))
					{
						fp.get_real(&preferences->binary_yaw_rate, '\t');
					}
					else if (!csstricmp("binary_pitch_rate", var))
					{
						fp.get_real(&preferences->binary_pitch_rate, '\t');
					}
					else if (!csstricmp("gamepad_axial_deadzone_left_x", var))
					{
						fp.get_short_integer(&preferences->dead_zone_left[0], '\t');
					}
					else if (!csstricmp("gamepad_axial_deadzone_left_y", var))
					{
						fp.get_short_integer(&preferences->dead_zone_left[1], '\t');
					}
					else if (!csstricmp("gamepad_axial_deadzone_right_x", var))
					{
						fp.get_short_integer(&preferences->dead_zone_right[0], '\t');
					}
					else if (!csstricmp("gamepad_axial_deadzone_right_y", var))
					{
						fp.get_short_integer(&preferences->dead_zone_right[1], '\t');
					}
					else if (!csstricmp("stick_threshold", var))
					{
						fp.get_real(&preferences->stick_threshold, '\t');
					}
					else if (!csstricmp("mouse_delta_threshold", var))
					{
						fp.get_real(&preferences->mouse_delta_threshold, '\t');
					}
					else if (!csstricmp("mouse_wheel_threshold", var))
					{
						fp.get_real(&preferences->mouse_wheel_threshold, '\t');
					}
					else if (!csstricmp("gamepad_invert_look", var))
					{
						short temp = 0;

						fp.get_short_integer(&temp, '\t');
						preferences->invert_look = temp ? true : false;
					}
					else if (!csstricmp("mouse_invert_look", var))
					{
						short temp = 0;

						fp.get_short_integer(&temp, '\t');
						preferences->mouse_invert_look = temp ? true : false;
					}
					else if (!csstricmp("invert_aircraft_control", var))
					{
						short temp = 0;

						fp.get_short_integer(&temp, '\t');
						preferences->invert_aircraft_control = temp ? true : false;
					}
					else if (!csstricmp("invert_dual_wield", var))
					{
						short temp = 0;

						fp.get_short_integer(&temp, '\t');
						preferences->invert_dual_wield = temp ? true : false;
					}
					else
					{
						error(_error_silent, "invalid [general] variable: \"%s\"", var);
					}
				}
				else
				{
					long game_control = NONE;

					for (long control_index = 0; control_index < NUMBEROF(control_names); control_index++)
					{
						if (!csstricmp(control_names[control_index], var))
						{
							game_control = control_index;
							break;
						}
					}

					if (game_control != NONE)
					{
						char const **current_input_strings = NULL;
						long current_input_strings_count = 0;

						get_input_strings(device, &current_input_strings, &current_input_strings_count);
						fp.get_string(val, sizeof(val), '>');

						char *space = strchr(val, ' ');

						if (space)
						{
							*space = '\0';
						}

						space = strchr(val, '\t');

						if (space)
						{
							*space = '\0';
						}

						bool found = false;

						for (long button = 0; button < current_input_strings_count; button++)
						{
							if (!csstricmp(current_input_strings[button], val))
							{
								long msec_held = 0;

								if (!fp.end_of_line)
								{
									fp.get_long_integer(&msec_held, '\t');
								}

								if (msec_held)
								{
									switch (device)
									{
									case _input_device_mouse:
										if (button >= _mouse_delta_x_left && button <= _mouse_delta_w_back)
										{
											error(_error_silent, "button \"%s\" cannot be held", val);
										}
										break;
									case _input_device_gamepad:
										if (button >= _gamepad_left_stick_up && button <= _gamepad_right_stick_right)
										{
											error(_error_silent, "button \"%s\" cannot be held", val);
										}
										break;
									}
								}

								bool added = preferences->controls[game_control].add_button(device, button, msec_held, true);

								if (!added)
								{
									error(_error_silent, "Too many buttons assigned to game function \"%s\".  Could not assign \"%s\"", var, val);
								}

								found = true;
								break;
							}
						}

						if (!found)
						{
							error(_error_silent, "bad button: \"%s\"", val);
							error(_error_silent, "perhaps this line belongs under another device heading");
						}
					}
					else
					{
						error(_error_silent, "bad game function: \"%s\"", var);
					}
				}
			}
		}
	}

	preferences->active_input = _input_type_mouse_and_keyboard;
	match_free(THIS_FILE, 1368, file_data);
}

bool shell_has_external_host(void);
bool input_host_is_using_gamepad(e_controller_index controller_index);

void update_input_state(e_controller_index controller_index, gamepad_input_preferences *preferences, gamepad_state const *gamepad,
	s_input_stick const *left_stick, s_input_stick const *right_stick, game_input_state *input)
{
	long current_time = system_milliseconds();
	static long last_update_time = current_time - INPUT_INITIAL_ELAPSED_MSEC;
	long elapsed_msec = current_time - last_update_time;

	elapsed_msec = PIN(elapsed_msec, 1, INPUT_MAXIMUM_ELAPSED_MSEC);
	last_update_time = current_time;

	s_input_control const *controls = preferences->controls;
	s_control_state *states = input_abstraction_globals.control_states[controller_index];
	bool significant_input_received[NUMBER_OF_INPUT_TYPES];

	for (long input_type = 0; input_type < NUMBER_OF_INPUT_TYPES; input_type++)
	{
		significant_input_received[input_type] = false;
	}

	if (shell_application_type() != _shell_application_editor && input_is_suspended())
	{
		unsigned __int64 dual_wield_conflicting_controls = input->dual_wield_conflicting_controls;

		memset(input, 0, sizeof(*input));
		memset((s_input_stick *)left_stick, 0, sizeof(*left_stick));
		memset((s_input_stick *)right_stick, 0, sizeof(*right_stick));
		input->dual_wield_conflicting_controls = dual_wield_conflicting_controls;

		return;
	}

	bool &significant_gamepad = significant_input_received[_input_type_gamepad];
	real mouse_scale = _pi / 1000.0f;
	if (shell_has_external_host())
		mouse_scale = 1.0f;

	for (long i = 0; i < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; i++)
	{
		real value = 0.0f;

		states[i].value = 0.0f;

		bool down = false;

		for (long button_index = 0; button_index < controls[i].button_count; button_index++)
		{
			bool binary = false;
			s_input_button_mapping const *mapping = &controls[i].buttons[button_index];

			switch (mapping->device)
			{
			case _input_device_mouse:
			{
				mouse_state const *mouse = input_get_mouse_state();
				if (!mouse || controller_index != _controller0)
					break;

				if (mapping->button >= 0 && mapping->button < NUMBER_OF_MOUSE_BUTTONS)
				{
					bool button_down = input_mouse_button_msec_down((short)mapping->button) > mapping->msec_held;

					value = button_down ? 1.0f : 0.0f;
					down |= button_down;
					binary = true;
					significant_input_received[_input_type_mouse_and_keyboard] |= button_down;
				}
				else
				{
					bool significant = false;
					static bool g_mouse_acceleration_enabled = !shell_has_external_host();

					switch (mapping->button)
					{
						case _mouse_delta_x_left:
							value = 0.0f > (real)(-mouse->dx * mouse_scale) ? 0.0f : (real)(-mouse->dx * mouse_scale);
							if (g_mouse_acceleration_enabled)
							{
								real counts_scale = MOUSE_ACCELERATION_PERIOD_MSEC / (real)elapsed_msec;

								value = accelerate_mouse(preferences->mouse_acceleration, mouse_speed, (long)MAX(0.0f, -mouse->dx * counts_scale));
								value = value / counts_scale;
							}
							significant = value > preferences->mouse_delta_threshold;
							break;
						case _mouse_delta_x_right:
							value = 0.0f > (real)(mouse->dx * mouse_scale) ? 0.0f : (real)(mouse->dx * mouse_scale);
							if (g_mouse_acceleration_enabled)
							{
								real counts_scale = MOUSE_ACCELERATION_PERIOD_MSEC / (real)elapsed_msec;

								value = accelerate_mouse(preferences->mouse_acceleration, mouse_speed, (long)MAX(0.0f, mouse->dx * counts_scale));
								value = value / counts_scale;
							}
							significant = value > preferences->mouse_delta_threshold;
							break;
						case _mouse_delta_y_up:
							value = 0.0f > (real)(-mouse->dy * mouse_scale) ? 0.0f : (real)(-mouse->dy * mouse_scale);
							if (g_mouse_acceleration_enabled)
							{
								real counts_scale = MOUSE_ACCELERATION_PERIOD_MSEC / (real)elapsed_msec;

								value = accelerate_mouse(preferences->mouse_acceleration, mouse_speed, (long)MAX(0.0f, -mouse->dy * counts_scale));
								value = value / counts_scale;
							}
							significant = value > preferences->mouse_delta_threshold;
							break;
						case _mouse_delta_y_down:
							value = 0.0f > (real)(mouse->dy * mouse_scale) ? 0.0f : (real)(mouse->dy * mouse_scale);
							if (g_mouse_acceleration_enabled)
							{
								real counts_scale = MOUSE_ACCELERATION_PERIOD_MSEC / (real)elapsed_msec;

								value = accelerate_mouse(preferences->mouse_acceleration, mouse_speed, (long)MAX(0.0f, mouse->dy * counts_scale));
								value = value / counts_scale;
							}
							significant = value > preferences->mouse_delta_threshold;
							break;
						case _mouse_delta_w_forward:
							value = MAX(0.0f, (real)mouse->dw);
							significant = value > preferences->mouse_wheel_threshold;
							break;
						case _mouse_delta_w_back:
							value = MAX(0.0f, (real)-mouse->dw);
							significant = value > preferences->mouse_wheel_threshold;
							break;
						default:
							match_assert(THIS_FILE, 516, 0 && "unexpected mouse input in button mapping");
							break;
					}

					down |= significant;
					significant_input_received[_input_type_mouse_and_keyboard] |= significant;
				}
				break;
			}
			case _input_device_keyboard:
				if (controller_index != _controller0)
					break;

				match_assert(THIS_FILE, 530, i != _extended_button_gamepad_yaw_left);
				match_assert(THIS_FILE, 531, i != _extended_button_gamepad_yaw_right);
				match_assert(THIS_FILE, 532, i != _extended_button_gamepad_pitch_forward);
				match_assert(THIS_FILE, 533, i != _extended_button_gamepad_pitch_backward);

				if (mapping->button >= 0 && mapping->button < NUMBER_OF_KEY_CODES)
				{
					bool key_down = input_key_msec_down((short)mapping->button) > mapping->msec_held;
					player_datum *player = player_data_is_valid() ? (player_datum *)datum_try_and_get(player_data, player_index_from_controller_index(controller_index)) : NULL;

					if (player && key_down)
					{
						significant_input_received[_input_type_mouse_and_keyboard] |= key_down;

						// a state of the player in which only the key for the text chat counts
						if (player->text_chat_destination == 2 && i != _button_text_chat_toggle)
						{
							break;
						}
					}

					value = key_down ? 1.0f : 0.0f;
					down |= key_down;
					binary = true;
					significant_input_received[_input_type_mouse_and_keyboard] |= key_down;
				}
				else
				{
					match_assert(THIS_FILE, 563, 0 && "unexpected key input in button mapping");
				}
				break;

			case _input_device_gamepad:
				if (!gamepad)
				{
					break;
				}

				if (!input_gamepad_is_connected(controller_index))
				{
					break;
				}

				if (mapping->button >= 0 && mapping->button < NUMBER_OF_GAMEPAD_ANALOG_BUTTONS)
				{
					bool button_down = gamepad->button_msec[mapping->button] > mapping->msec_held;

					value = gamepad->analog_buttons[mapping->button] / 255.0f;
					down |= button_down;
					significant_gamepad |= button_down;
				}
				else if (mapping->button >= 0 && mapping->button < NUMBER_OF_GAMEPAD_BUTTONS)
				{
					bool button_down = gamepad->button_msec[mapping->button] > mapping->msec_held;

					value = button_down ? 1.0f : 0.0f;
					down |= button_down;
					binary = true;
					significant_gamepad |= button_down;
				}
				else
				{
					switch (mapping->button)
					{
						case _gamepad_left_stick_up:
							value = MAX(0.0f, left_stick->y);
							break;
						case _gamepad_left_stick_down:
							value = MAX(0.0f, -left_stick->y);
							break;
						case _gamepad_left_stick_left:
							value = MAX(0.0f, -left_stick->x);
							break;
						case _gamepad_left_stick_right:
							value = MAX(0.0f, left_stick->x);
							break;
						case _gamepad_right_stick_up:
							value = MAX(0.0f, right_stick->y);
							break;
						case _gamepad_right_stick_down:
							value = MAX(0.0f, -right_stick->y);
							break;
						case _gamepad_right_stick_left:
							value = MAX(0.0f, -right_stick->x);
							break;
						case _gamepad_right_stick_right:
							value = MAX(0.0f, right_stick->x);
							break;
						default:
							match_assert(THIS_FILE, 626, 0 && "unexpected gamepad input in button mapping");
							break;
					}

					bool significant = value > preferences->stick_threshold;

					down |= significant;
					significant_gamepad |= significant;
				}
				break;

			default:
				match_assert(THIS_FILE, 637, 0 && "unexpected device type in button mapping");
				break;
			}

			if (binary)
			{
				switch (i)
				{
				case _extended_button_mouse_yaw_left:
				case _extended_button_mouse_yaw_right:
					value *= preferences->binary_yaw_rate;
					value *= preferences->mouse_delta_threshold;
					break;
				case _extended_button_mouse_pitch_forward:
				case _extended_button_mouse_pitch_backward:
					value *= preferences->binary_pitch_rate;
					value *= preferences->mouse_delta_threshold;
					break;
				}
			}

			states[i].value = MAX(value, states[i].value);
		}

		update_button(&states[i].frames, &states[i].msec, NULL, down, input_get_elapsed_msec());
	}

	if (gamepad)
	{
		significant_gamepad |= gamepad->button_msec[_gamepad_binary_button_dpad_up] > 0;
		significant_gamepad |= gamepad->button_msec[_gamepad_binary_button_dpad_down] > 0;
	}

	if (!significant_input_received[preferences->active_input])
	{
		for (long input_type = 0; input_type < NUMBER_OF_INPUT_TYPES; input_type++)
		{
			if (significant_input_received[input_type])
			{
				input_abstraction_set_active_input(controller_index, input_type);
				break;
			}
		}
	}

	if (shell_has_external_host())
	{
		input_abstraction_set_active_input(controller_index, input_host_is_using_gamepad(controller_index) ? _input_type_gamepad : _input_type_mouse_and_keyboard);
	}
	long unit_index = unit_index_from_controller_index(controller_index);

	if (unit_index != NONE && !unit_is_in_vehicle(unit_index) && unit_is_dual_wielding(unit_index))
	{
		bool invert_mouse = preferences->invert_dual_wield && preferences->active_input == _input_type_mouse_and_keyboard;
		bool invert_gamepad = preferences->gamepad_invert_dual_wield && preferences->active_input == _input_type_gamepad;
		if (invert_mouse || invert_gamepad)
		{
			s_control_state temp = states[input_abstraction_get_primary_fire_button(unit_index)];

			states[input_abstraction_get_primary_fire_button(unit_index)] = states[input_abstraction_get_secondary_fire_button(unit_index)];
			states[input_abstraction_get_secondary_fire_button(unit_index)] = temp;
		}
	}

	for (long button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
	{
		input->button_frames[button_index] = states[button_index].frames;
		input->button_msec[button_index] = states[button_index].msec;
	}

	input->primary_trigger = states[input_abstraction_get_primary_fire_button(unit_index)].value;
	input->secondary_trigger = states[input_abstraction_get_secondary_fire_button(unit_index)].value;

	bool invert_mouse = preferences->mouse_invert_look;
	bool invert_gamepad = preferences->invert_look;

	if (!invert_mouse && preferences->mouse_invert_aircraft_control)
	{
		invert_mouse = controller_currently_used_to_pilot_aircraft(controller_index);
	}

	if (!invert_gamepad && preferences->invert_aircraft_control)
	{
		invert_gamepad = controller_currently_used_to_pilot_aircraft(controller_index);
	}

	input->forward_movement = states[_extended_button_move_forward].value - states[_extended_button_move_backward].value;
	input->strafe = states[_extended_button_strafe_left].value - states[_extended_button_strafe_right].value;
	input->mouse_yaw = states[_extended_button_mouse_yaw_left].value - states[_extended_button_mouse_yaw_right].value;
	input->mouse_lookstick_pitch = states[_extended_button_mouse_pitch_forward].value - states[_extended_button_mouse_pitch_backward].value;
	input->mouse_pitch = invert_mouse ? -input->mouse_lookstick_pitch : input->mouse_lookstick_pitch;
	input->gamepad_yaw = states[_extended_button_gamepad_yaw_left].value - states[_extended_button_gamepad_yaw_right].value;
	input->gamepad_lookstick_pitch = states[_extended_button_gamepad_pitch_forward].value - states[_extended_button_gamepad_pitch_backward].value;
	input->gamepad_pitch = invert_gamepad ? -input->gamepad_lookstick_pitch : input->gamepad_lookstick_pitch;
}

long get_localized_key(long language, long key_code)
{
	if (language == _language_english)
	{
		return key_code;
	}
	else
	{
		return get_key_at_location_of(language, key_code);
	}
}

static __forceinline void add_jump_buttons(gamepad_input_preferences *preferences, long button)
{
	long const duration = 0;
	preferences->controls[_button_jump].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_trick].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_brake].add_button(_input_device_gamepad, button, duration, false);
}

static __forceinline void add_reload_buttons(gamepad_input_preferences *preferences, long button)
{
	long const duration = 0;
	preferences->controls[_button_flip_vehicle].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_reload].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_exit_vehicle].add_button(_input_device_gamepad, button, duration, false);
}

static __forceinline void add_action_buttons(gamepad_input_preferences *preferences, long button)
{
	long const duration = k_gamepad_hold_msec;
	preferences->controls[_button_touch_device].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_enter_vehicle].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_board_vehicle].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_evict_from_vehicle].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_trade_weapon].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_pick_up_primary_weapon].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_pick_up_primary_multiplayer_weapon].add_button(_input_device_gamepad, button, duration, false);
}

static __forceinline void add_put_away_buttons(gamepad_input_preferences *preferences, long button)
{
	long const duration = 0;
	preferences->controls[_button_put_away_secondary_weapon].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_put_away_or_drop_secondary_weapon].add_button(_input_device_gamepad, button, duration, false);
}

static __forceinline void add_pick_up_buttons(gamepad_input_preferences *preferences, long button)
{
	long const duration = k_gamepad_hold_msec;
	preferences->controls[_button_pick_up_secondary_weapon].add_button(_input_device_gamepad, button, duration, false);
	preferences->controls[_button_pick_up_secondary_multiplayer_weapon].add_button(_input_device_gamepad, button, duration, false);
}

bool input_abstraction_get_default_preferences(gamepad_input_preferences *preferences, short joystick_preset, byte button_preset, byte keyboard_preset, s_input_preset_options const *options, long controller_index, bool caller_handles_failures)
{
	bool success = true;

	for (long game_control = 0; game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; game_control++)
	{
		if (keyboard_preset != k_keyboard_preset_custom)
		{
			preferences->controls[game_control].button_count = 0;
		}
		else
		{
			for (long button_index = 0; button_index < MAX_BUTTONS_PER_CONTROL; button_index++)
			{
				if (preferences->controls[game_control].buttons[button_index].device == _input_device_gamepad)
				{
					remove_control_button(&preferences->controls[game_control], button_index);
				}
			}
		}
	}

	long const held_msec = k_gamepad_hold_msec;
	s_input_game_engine *engine = static_cast<s_input_game_engine *>(shell_get_game_engine());
	bool use_standard = engine && engine->get_unknown318();
	if (use_standard)
	{
		button_preset = _button_preset_standard;
	}

	if (engine)
	{
		long buttons[NUMBER_OF_GAMEPAD_BUTTONS] =
		{
			_gamepad_analog_button_left_trigger, _gamepad_analog_button_right_trigger,
			_gamepad_binary_button_dpad_up, _gamepad_binary_button_dpad_down,
			_gamepad_binary_button_dpad_left, _gamepad_binary_button_dpad_right,
			_gamepad_binary_button_start, _gamepad_binary_button_back,
			_gamepad_binary_button_left_thumb, _gamepad_binary_button_right_thumb,
			_gamepad_analog_button_white, _gamepad_analog_button_black,
			_gamepad_analog_button_a, _gamepad_analog_button_b,
			_gamepad_analog_button_x, _gamepad_analog_button_y
		};
		unsigned __int64 mapping = 0;
		if (!engine->get_gamepad_mapping(&mapping, 0, 0, controller_index))
		{
			engine->get_gamepad_mapping(&mapping, 0, 0, 0);
		}

		if (!use_standard)
		{
			if (options->swap_buttons())
			{
				buttons[_gamepad_analog_button_left_trigger] = _gamepad_analog_button_right_trigger;
				buttons[_gamepad_analog_button_right_trigger] = _gamepad_analog_button_left_trigger;
				buttons[_gamepad_analog_button_white] = _gamepad_analog_button_black;
				buttons[_gamepad_analog_button_black] = _gamepad_analog_button_white;
			}
			if (options->use_alternate_mode())
			{
				buttons[_gamepad_binary_button_dpad_up] = _gamepad_analog_button_y;
				buttons[_gamepad_analog_button_y] = _gamepad_binary_button_dpad_up;
				buttons[_gamepad_binary_button_dpad_down] = _gamepad_analog_button_a;
				buttons[_gamepad_analog_button_a] = _gamepad_binary_button_dpad_down;
				buttons[_gamepad_binary_button_dpad_left] = _gamepad_analog_button_x;
				buttons[_gamepad_analog_button_x] = _gamepad_binary_button_dpad_left;
				buttons[_gamepad_binary_button_dpad_right] = _gamepad_analog_button_b;
				buttons[_gamepad_analog_button_b] = _gamepad_binary_button_dpad_right;
			}
			if (options->use_second_mode())
			{
				long temp = buttons[_gamepad_binary_button_dpad_up];
				buttons[_gamepad_binary_button_dpad_up] = buttons[_gamepad_binary_button_dpad_down];
				buttons[_gamepad_binary_button_dpad_down] = temp;

				temp = buttons[_gamepad_analog_button_a];
				buttons[_gamepad_analog_button_a] = buttons[_gamepad_analog_button_y];
				buttons[_gamepad_analog_button_y] = temp;
			}
		}

		signed char const *actions = engine->get_action_buttons(mapping);
		long fire = NONE;
		long vehicle_secondary_fire = NONE;
		long pick_up_primary = NONE;
		long pick_up_secondary = NONE;
		long switch_weapon;

		// Match the stack slot used by the host action loop. Only its writes
		// use the volatile reference. The controls below read switch_weapon normally.
		long volatile &host_switch_weapon = switch_weapon;
		host_switch_weapon = NONE;

		if (actions)
		{
			for (byte action = 0; action < k_mcc_action_count; action++)
			{
				long control = mcc_action_to_game_control(action);
				if (VALID_INDEX(control, NUMBER_OF_CONTROL_BUTTONS) &&
					actions[action] >= 0 && (byte)actions[action] < NUMBER_OF_GAMEPAD_BUTTONS)
				{
					long button = buttons[actions[action]];
					if (VALID_INDEX(button, NUMBER_OF_GAMEPAD_BUTTONS))
					{
						long duration = held_controls.test(control) ? held_msec : 0;
						preferences->controls[control].add_button(_input_device_gamepad, button, duration, false);
						switch (control)
						{
						case _button_fire: fire = button; break;
						case _button_vehicle_secondary_fire: vehicle_secondary_fire = button; break;
						case _button_pick_up_primary_weapon: pick_up_primary = button; break;
						case _button_pick_up_secondary_weapon: pick_up_secondary = button; break;
						case _button_switch_weapon: host_switch_weapon = button; break;
						}
					}
				}
			}
		}

		// Some actions share the same binding for several controls.
		for (long control = 0; control < NUMBER_OF_CONTROL_BUTTONS; control++)
		{
			long duration = held_controls.test(control) ? held_msec : 0;
			if (fire != NONE && fire_controls.test(control))
				preferences->controls[control].add_button(_input_device_gamepad, fire, duration, false);
			if (vehicle_secondary_fire == NONE ? false : vehicle_secondary_fire_controls.test(control))
				preferences->controls[control].add_button(_input_device_gamepad, vehicle_secondary_fire, duration, false);
			if (pick_up_primary != NONE && pick_up_primary_controls.test(control))
				preferences->controls[control].add_button(_input_device_gamepad, pick_up_primary, duration, false);
			if (pick_up_secondary != NONE && pick_up_secondary_controls.test(control))
				preferences->controls[control].add_button(_input_device_gamepad, pick_up_secondary, duration, false);
			if (switch_weapon != NONE && switch_weapon_controls.test(control))
				preferences->controls[control].add_button(_input_device_gamepad, switch_weapon, duration, false);
		}

		preferences->controls[_button_start].add_button(_input_device_gamepad, _gamepad_binary_button_start, 0, false);
		preferences->controls[_button_back].add_button(_input_device_gamepad, _gamepad_binary_button_back, 0, false);
		preferences->controls[_button_accept].add_button(_input_device_gamepad, _gamepad_analog_button_a, 0, false);
		preferences->controls[_button_cancel].add_button(_input_device_gamepad, _gamepad_analog_button_b, 0, false);
		preferences->controls[_button_roster].add_button(_input_device_gamepad, _gamepad_analog_button_x, 0, false);
		preferences->controls[_button_lean_left].add_button(_input_device_gamepad, _gamepad_binary_button_dpad_left, 0, false);
		preferences->controls[_button_lean_right].add_button(_input_device_gamepad, _gamepad_binary_button_dpad_right, 0, false);
		preferences->gamepad_invert_dual_wield = false;
	}
	else if (joystick_preset != k_number_of_joystick_presets && button_preset != k_number_of_mcc_button_presets)
	{
		long button_dpad_up = _gamepad_binary_button_dpad_up;
		long button_white = _gamepad_analog_button_white;
		long button_black = _gamepad_analog_button_black;
		long button_dpad_left = _gamepad_binary_button_dpad_left;
		long button_dpad_right = _gamepad_binary_button_dpad_right;
		long button_left_trigger = _gamepad_analog_button_left_trigger;
		long button_right_trigger = _gamepad_analog_button_right_trigger;
		long button_dpad_down = _gamepad_binary_button_dpad_down;
		long button_a = _gamepad_analog_button_a;
		long button_b = _gamepad_analog_button_b;
		long button_x = _gamepad_analog_button_x;
		long button_y = _gamepad_analog_button_y;

		if (!use_standard)
		{
			if (options->swap_buttons())
			{
				button_left_trigger = _gamepad_analog_button_right_trigger;
				button_right_trigger = _gamepad_analog_button_left_trigger;
				button_white = _gamepad_analog_button_black;
				button_black = _gamepad_analog_button_white;
			}
			// Same test as use_alternate_mode. The direct test keeps the inlining of this switch.
			if ((signed char)options->mode != 0 && (unsigned)options->mode <= 2)
			{
				button_dpad_up = _gamepad_analog_button_y;
				button_y = _gamepad_binary_button_dpad_up;
				button_dpad_down = _gamepad_analog_button_a;
				button_a = _gamepad_binary_button_dpad_down;
				button_dpad_left = _gamepad_analog_button_x;
				button_x = _gamepad_binary_button_dpad_left;
				button_dpad_right = _gamepad_analog_button_b;
				button_b = _gamepad_binary_button_dpad_right;
			}
			if (options->use_second_mode())
			{
				long temp = button_dpad_up;
				button_dpad_up = button_dpad_down;
				button_dpad_down = temp;
				temp = button_a;
				button_a = button_y;
				button_y = temp;
			}
		}

		switch (button_preset)
		{
		case _button_preset_standard:
			add_jump_buttons(preferences, button_a);
			add_reload_buttons(preferences, button_x);
			add_action_buttons(preferences, button_x);
			add_put_away_buttons(preferences, button_y);
			add_pick_up_buttons(preferences, button_y);
			preferences->controls[_button_switch_weapon].add_button(_input_device_gamepad, button_y, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_white, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_black, 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, button_b, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_crouch].add_button(_input_device_gamepad, _gamepad_binary_button_left_thumb, 0, false);
			preferences->controls[_button_banshee_bomb].add_button(_input_device_gamepad, button_b, 0, false);
			break;

		case _button_preset_south_paw:
			match_vassert(THIS_FILE, 2066, false, "_button_preset_south_paw not supported");
			break;

		case _button_preset_boxer:
			add_jump_buttons(preferences, button_a);
			add_reload_buttons(preferences, button_x);
			add_action_buttons(preferences, button_x);
			add_put_away_buttons(preferences, button_y);
			add_pick_up_buttons(preferences, button_y);
			preferences->controls[_button_switch_weapon].add_button(_input_device_gamepad, button_y, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_white, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_black, 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, button_b, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_crouch].add_button(_input_device_gamepad, _gamepad_binary_button_left_thumb, 0, false);
			preferences->controls[_button_banshee_bomb].add_button(_input_device_gamepad, button_b, 0, false);
			break;

		case _button_preset_green_thumb:
			add_jump_buttons(preferences, button_a);
			add_reload_buttons(preferences, button_x);
			add_action_buttons(preferences, button_x);
			add_put_away_buttons(preferences, button_y);
			add_pick_up_buttons(preferences, button_y);
			preferences->controls[_button_switch_weapon].add_button(_input_device_gamepad, button_y, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_white, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_black, 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, button_b, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_crouch].add_button(_input_device_gamepad, _gamepad_binary_button_left_thumb, 0, false);
			preferences->controls[_button_banshee_bomb].add_button(_input_device_gamepad, button_b, 0, false);
			break;

		case _button_preset_unknown4:
			add_jump_buttons(preferences, button_a);
			add_reload_buttons(preferences, button_black);
			add_action_buttons(preferences, button_black);
			add_put_away_buttons(preferences, button_y);
			add_pick_up_buttons(preferences, button_white);
			add_pick_up_buttons(preferences, button_y);
			preferences->controls[_button_switch_weapon].add_button(_input_device_gamepad, button_y, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_dpad_up, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_x, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_left, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_right, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_white, 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, button_b, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_crouch].add_button(_input_device_gamepad, _gamepad_binary_button_left_thumb, 0, false);
			preferences->controls[_button_banshee_bomb].add_button(_input_device_gamepad, button_b, 0, false);
			break;

		case _button_preset_unknown5:
			add_jump_buttons(preferences, button_a);
			add_reload_buttons(preferences, button_x);
			add_action_buttons(preferences, button_x);
			add_put_away_buttons(preferences, button_y);
			add_pick_up_buttons(preferences, button_y);
			preferences->controls[_button_switch_weapon].add_button(_input_device_gamepad, button_y, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_dpad_up, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_white, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_left, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_right, 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, button_black, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_crouch].add_button(_input_device_gamepad, button_b, 0, false);
			preferences->controls[_button_banshee_bomb].add_button(_input_device_gamepad, button_black, 0, false);
			break;

		case _button_preset_unknown6:
			add_jump_buttons(preferences, button_a);
			add_reload_buttons(preferences, button_x);
			add_action_buttons(preferences, button_x);
			add_put_away_buttons(preferences, button_y);
			add_pick_up_buttons(preferences, button_y);
			preferences->controls[_button_switch_weapon].add_button(_input_device_gamepad, button_y, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_dpad_up, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_white, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_left, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_right, 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, button_black, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_crouch].add_button(_input_device_gamepad, button_b, 0, false);
			preferences->controls[_button_banshee_bomb].add_button(_input_device_gamepad, button_b, 0, false);
			break;

		case _button_preset_unknown7:
			add_jump_buttons(preferences, button_white);
			add_reload_buttons(preferences, button_b);
			add_action_buttons(preferences, button_b);
			add_put_away_buttons(preferences, button_y);
			add_pick_up_buttons(preferences, button_a);
			preferences->controls[_button_switch_weapon].add_button(_input_device_gamepad, button_y, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_dpad_up, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_left, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_right, 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, button_black, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_crouch].add_button(_input_device_gamepad, _gamepad_binary_button_left_thumb, 0, false);
			preferences->controls[_button_banshee_bomb].add_button(_input_device_gamepad, button_black, 0, false);
			break;

		case _button_preset_unknown8:
			preferences->controls[_button_jump].add_button(_input_device_gamepad, button_a, 0, false);
			preferences->controls[_button_trick].add_button(_input_device_gamepad, button_a, 0, false);
			preferences->controls[_button_brake].add_button(_input_device_gamepad, button_black, 0, false);
			add_reload_buttons(preferences, button_x);
			add_action_buttons(preferences, button_x);
			add_put_away_buttons(preferences, button_y);
			add_pick_up_buttons(preferences, button_y);
			preferences->controls[_button_switch_weapon].add_button(_input_device_gamepad, button_y, 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_gamepad, button_dpad_up, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_left, 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, button_dpad_right, 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, button_black, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, button_left_trigger, 0, false);
			preferences->controls[_button_crouch].add_button(_input_device_gamepad, button_b, 0, false);
			preferences->controls[_button_banshee_bomb].add_button(_input_device_gamepad, button_black, 0, false);
			break;
		}

		preferences->controls[_button_start].add_button(_input_device_gamepad, _gamepad_binary_button_start, 0, false);
		preferences->controls[_button_back].add_button(_input_device_gamepad, _gamepad_binary_button_back, 0, false);
		preferences->controls[_button_lean_left].add_button(_input_device_gamepad, button_dpad_left, 0, false);
		preferences->controls[_button_lean_right].add_button(_input_device_gamepad, button_dpad_right, 0, false);
		preferences->controls[_button_accept].add_button(_input_device_gamepad, _gamepad_analog_button_a, 0, false);
		preferences->controls[_button_cancel].add_button(_input_device_gamepad, _gamepad_analog_button_b, 0, false);
		preferences->controls[_button_roster].add_button(_input_device_gamepad, _gamepad_analog_button_x, 0, false);
		preferences->controls[_button_ping_navpoints].add_button(_input_device_gamepad, _gamepad_binary_button_dpad_down, 0, false);
		preferences->controls[_button_show_scoreboard].add_button(_input_device_gamepad, _gamepad_binary_button_back, 0, false);
	}

	bool left_stick_moves = joystick_preset == _joystick_preset_standard || joystick_preset == _joystick_preset_legacy;
	preferences->controls[_extended_button_move_forward].add_button(_input_device_gamepad, left_stick_moves ? _gamepad_left_stick_up : _gamepad_right_stick_up, 0, false);
	preferences->controls[_extended_button_move_backward].add_button(_input_device_gamepad, left_stick_moves ? _gamepad_left_stick_down : _gamepad_right_stick_down, 0, false);

	bool left_stick_strafes = joystick_preset == _joystick_preset_standard || joystick_preset == _joystick_preset_legacy_south_paw;
	preferences->controls[_extended_button_strafe_left].add_button(_input_device_gamepad, left_stick_strafes ? _gamepad_left_stick_left : _gamepad_right_stick_left, 0, false);
	preferences->controls[_extended_button_strafe_right].add_button(_input_device_gamepad, left_stick_strafes ? _gamepad_left_stick_right : _gamepad_right_stick_right, 0, false);

	bool right_stick_pitches = left_stick_moves;
	preferences->controls[_extended_button_gamepad_pitch_forward].add_button(_input_device_gamepad, right_stick_pitches ? _gamepad_right_stick_up : _gamepad_left_stick_up, 0, false);
	preferences->controls[_extended_button_gamepad_pitch_backward].add_button(_input_device_gamepad, right_stick_pitches ? _gamepad_right_stick_down : _gamepad_left_stick_down, 0, false);

	bool right_stick_yaws = left_stick_strafes;
	preferences->controls[_extended_button_gamepad_yaw_left].add_button(_input_device_gamepad, right_stick_yaws ? _gamepad_right_stick_left : _gamepad_left_stick_left, 0, false);
	preferences->controls[_extended_button_gamepad_yaw_right].add_button(_input_device_gamepad, right_stick_yaws ? _gamepad_right_stick_right : _gamepad_left_stick_right, 0, false);

#ifdef TAG_BUILD
	long language = _language_english;
#else
	long language = get_current_language();
#endif
	bool left_handed = (keyboard_preset == _keyboard_preset_left_handed || keyboard_preset == _keyboard_preset_left_handed_alternate) ? true : false;
	bool right_handed = left_handed ? false : true;
	bool alternate = (keyboard_preset == _keyboard_preset_alternate || keyboard_preset == _keyboard_preset_left_handed_alternate) ? true : false;

	preferences->controls[_button_start].add_button(_input_device_keyboard, _key_pause, 0, false);
	preferences->controls[_button_start].add_button(_input_device_keyboard, _key_escape, 0, false);
	preferences->controls[_button_accept].add_button(_input_device_keyboard, get_localized_key(language, _key_a), 0, false);
	preferences->controls[_button_accept].add_button(_input_device_keyboard, _key_return, 0, false);
	preferences->controls[_button_accept].add_button(_input_device_keyboard, _key_space, 0, false);
	preferences->controls[_button_roster].add_button(_input_device_keyboard, _key_r, 0, false);
	preferences->controls[_button_accept].add_button(_input_device_mouse, _mouse_button_left, 0, false);
	preferences->controls[_button_ui_scroll_up].add_button(_input_device_mouse, _mouse_delta_w_forward, 0, false);
	preferences->controls[_button_ui_scroll_down].add_button(_input_device_mouse, _mouse_delta_w_back, 0, false);
	preferences->controls[_button_ping_navpoints].add_button(_input_device_keyboard, _key_p, 0, false);

	if (keyboard_preset != k_keyboard_preset_custom)
	{
		preferences->controls[_button_back].add_button(_input_device_keyboard, right_handed ? _key_c : _key_y, 0, false);
		preferences->controls[_extended_button_mouse_pitch_forward].add_button(_input_device_mouse, _mouse_delta_y_up, 0, false);
		preferences->controls[_extended_button_mouse_pitch_backward].add_button(_input_device_mouse, _mouse_delta_y_down, 0, false);
		preferences->controls[_extended_button_mouse_yaw_left].add_button(_input_device_mouse, _mouse_delta_x_left, 0, false);
		preferences->controls[_extended_button_mouse_yaw_right].add_button(_input_device_mouse, _mouse_delta_x_right, 0, false);
		preferences->controls[_extended_button_move_forward].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_w) : _key_i, 0, false);
		preferences->controls[_extended_button_move_backward].add_button(_input_device_keyboard, right_handed ? _key_s : LOCALIZED_KEY(_key_k), 0, false);
		preferences->controls[_extended_button_strafe_left].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_a) : _key_j, 0, false);
		preferences->controls[_extended_button_strafe_right].add_button(_input_device_keyboard, right_handed ? _key_d : LOCALIZED_KEY(_key_l), 0, false);
		preferences->controls[_extended_button_move_forward].add_button(_input_device_keyboard, _key_up_arrow, 0, false);
		preferences->controls[_extended_button_move_backward].add_button(_input_device_keyboard, _key_down_arrow, 0, false);
		preferences->controls[_extended_button_strafe_left].add_button(_input_device_keyboard, _key_left_arrow, 0, false);
		preferences->controls[_extended_button_strafe_right].add_button(_input_device_keyboard, _key_right_arrow, 0, false);
		preferences->controls[_button_crouch].add_button(_input_device_keyboard, right_handed ? _key_left_shift : _key_right_shift, 0, false);
		preferences->controls[_button_jump].add_button(_input_device_keyboard, _key_space, 0, false);
		preferences->controls[_button_brake].add_button(_input_device_keyboard, _key_space, 0, false);
		preferences->controls[_button_trick].add_button(_input_device_keyboard, _key_space, 0, false);
		preferences->controls[_button_text_chat_team].add_button(_input_device_keyboard, right_handed ? _key_b : _key_v, 0, false);
		preferences->controls[_button_text_chat_toggle].add_button(_input_device_keyboard, _key_f1, 0, false);
		preferences->controls[_button_team_voice].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_n) : LOCALIZED_KEY(_key_b), 0, false);
		preferences->controls[_button_cancel].add_button(_input_device_keyboard, _key_b, 0, false);

		if (alternate)
		{
			preferences->controls[_button_reload].add_button(_input_device_keyboard, right_handed ? _key_r : _key_u, 0, false);
			preferences->controls[_button_pick_up_secondary_weapon].add_button(_input_device_keyboard, right_handed ? _key_e : _key_o, held_msec, false);
			preferences->controls[_button_pick_up_secondary_multiplayer_weapon].add_button(_input_device_keyboard, right_handed ? _key_e : _key_o, held_msec, false);
			preferences->controls[_button_put_away_secondary_weapon].add_button(_input_device_keyboard, right_handed ? _key_e : _key_o, held_msec, false);
			preferences->controls[_button_put_away_or_drop_secondary_weapon].add_button(_input_device_keyboard, right_handed ? _key_e : _key_o, held_msec, false);
			preferences->controls[_button_pick_up_primary_weapon].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_q) : LOCALIZED_KEY(_key_left_bracket), 0, false);
			preferences->controls[_button_pick_up_primary_multiplayer_weapon].add_button(_input_device_keyboard, right_handed ? _key_q : LOCALIZED_KEY(_key_left_bracket), 0, false);
			preferences->controls[_button_trade_weapon].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_q) : LOCALIZED_KEY(_key_left_bracket), 0, false);
			preferences->controls[_button_switch_weapon].add_button(_input_device_keyboard, right_handed ? _key_e : LOCALIZED_KEY(_key_right_bracket), 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_keyboard, right_handed ? _key_f : _key_backslash, 0, false);
			preferences->controls[_button_enter_vehicle].add_button(_input_device_keyboard, right_handed ? _key_t : LOCALIZED_KEY(_key_comma), 0, false);
			preferences->controls[_button_board_vehicle].add_button(_input_device_keyboard, right_handed ? _key_t : LOCALIZED_KEY(_key_comma), 0, false);
			preferences->controls[_button_evict_from_vehicle].add_button(_input_device_keyboard, right_handed ? _key_t : LOCALIZED_KEY(_key_comma), 0, false);
			preferences->controls[_button_exit_vehicle].add_button(_input_device_keyboard, right_handed ? _key_t : LOCALIZED_KEY(_key_comma), 0, false);
			preferences->controls[_button_flip_vehicle].add_button(_input_device_keyboard, right_handed ? _key_t : LOCALIZED_KEY(_key_comma), 0, false);
			preferences->controls[_button_touch_device].add_button(_input_device_keyboard, right_handed ? _key_t : LOCALIZED_KEY(_key_comma), 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_keyboard, LOCALIZED_KEY(_key_p), 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_keyboard, right_handed ? _key_g : LOCALIZED_KEY(_key_period), 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_keyboard, right_handed ? _key_x : LOCALIZED_KEY(_key_m), 0, false);
		}
		else
		{
			preferences->controls[_button_reload].add_button(_input_device_keyboard, right_handed ? _key_r : _key_u, 0, false);
			preferences->controls[_button_pick_up_secondary_weapon].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_q) : LOCALIZED_KEY(_key_o), held_msec, false);
			preferences->controls[_button_pick_up_secondary_multiplayer_weapon].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_q) : LOCALIZED_KEY(_key_o), held_msec, false);
			preferences->controls[_button_put_away_secondary_weapon].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_q) : _key_o, held_msec, false);
			preferences->controls[_button_put_away_or_drop_secondary_weapon].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_q) : _key_o, held_msec, false);
			preferences->controls[_button_pick_up_primary_weapon].add_button(_input_device_keyboard, right_handed ? _key_e : _key_u, held_msec, false);
			preferences->controls[_button_pick_up_primary_multiplayer_weapon].add_button(_input_device_keyboard, right_handed ? _key_e : _key_u, held_msec, false);
			preferences->controls[_button_trade_weapon].add_button(_input_device_keyboard, right_handed ? _key_e : _key_u, held_msec, false);
			preferences->controls[_button_switch_weapon].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_q) : _key_o, 0, false);
			preferences->controls[_button_melee_attack].add_button(_input_device_keyboard, right_handed ? _key_f : _key_h, 0, false);
			preferences->controls[_button_enter_vehicle].add_button(_input_device_keyboard, right_handed ? _key_e : _key_u, held_msec, false);
			preferences->controls[_button_board_vehicle].add_button(_input_device_keyboard, right_handed ? _key_e : _key_u, held_msec, false);
			preferences->controls[_button_evict_from_vehicle].add_button(_input_device_keyboard, right_handed ? _key_e : _key_u, held_msec, false);
			preferences->controls[_button_exit_vehicle].add_button(_input_device_keyboard, right_handed ? _key_e : _key_u, 0, false);
			preferences->controls[_button_flip_vehicle].add_button(_input_device_keyboard, right_handed ? _key_e : _key_u, 0, false);
			preferences->controls[_button_touch_device].add_button(_input_device_keyboard, right_handed ? _key_e : _key_u, held_msec, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_keyboard, LOCALIZED_KEY(_key_p), 0, false);
			preferences->controls[_button_switch_grenade].add_button(_input_device_keyboard, right_handed ? _key_g : LOCALIZED_KEY(_key_semicolon), 0, false);
			preferences->controls[_button_flashlight].add_button(_input_device_keyboard, right_handed ? _key_x : _key_right_alt, 0, false);
		}

		preferences->controls[_button_fire].add_button(_input_device_mouse, right_handed ? _mouse_button_left : _mouse_button_right, 0, false);
		preferences->controls[_button_throw_grenade].add_button(_input_device_mouse, right_handed ? _mouse_button_right : _mouse_button_left, 0, false);

		if (right_handed && !alternate)
		{
			preferences->controls[_button_scope_zoom].add_button(_input_device_mouse, _mouse_button_middle, 0, false);
		}
		else
		{
			preferences->controls[_button_switch_grenade].add_button(_input_device_mouse, _mouse_button_middle, 0, false);
		}

		preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_mouse, _mouse_button_left, 0, false);
		preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_mouse, _mouse_button_right, 0, false);
		preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_mouse, right_handed ? _mouse_button_left : _mouse_button_right, 0, false);
		preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_mouse, right_handed ? _mouse_button_right : _mouse_button_left, 0, false);
		preferences->controls[_button_speed_boost].add_button(_input_device_mouse, right_handed ? _mouse_button_right : _mouse_button_left, 0, false);
		preferences->controls[_button_e_brake].add_button(_input_device_mouse, right_handed ? _mouse_button_right : _mouse_button_left, 0, false);
		preferences->controls[_button_banshee_bomb].add_button(_input_device_mouse, _mouse_button_middle, 0, false);
		preferences->controls[_button_scope_zoom_in].add_button(_input_device_mouse, _mouse_delta_w_forward, 0, false);
		preferences->controls[_button_scope_zoom_out].add_button(_input_device_mouse, _mouse_delta_w_back, 0, false);
		preferences->controls[_button_scope_zoom].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_z) : _key_n, 0, false);
		preferences->controls[_extended_button_move_forward].add_button(_input_device_mouse, _mouse_button_5, 0, false);
		preferences->controls[_extended_button_move_backward].add_button(_input_device_mouse, _mouse_button_4, 0, false);
		preferences->controls[_extended_button_strafe_left].add_button(_input_device_mouse, _mouse_button_6, 0, false);
		preferences->controls[_extended_button_strafe_right].add_button(_input_device_mouse, _mouse_button_7, 0, false);
	}

	preferences->active_input = _input_type_mouse_and_keyboard;

	for (long game_control = 0; game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; game_control++)
	{
		bool mapping_ok = false;

		if (game_control == _button_scope_zoom || game_control == _button_scope_zoom_in || game_control == _button_scope_zoom_out)
		{
			mapping_ok = preferences->controls[_button_scope_zoom].button_count > 0 ||
				(preferences->controls[_button_scope_zoom_in].button_count > 0 && preferences->controls[_button_scope_zoom_out].button_count > 0);
		}
		else
		{
			mapping_ok = preferences->controls[game_control].button_count > 0;
		}

		success = success && mapping_ok;
		match_assert(THIS_FILE, 2637, mapping_ok || caller_handles_failures);
	}

	preferences->dead_zone_left[1] = LEFT_THUMB_DEAD_ZONE;
	preferences->dead_zone_left[0] = LEFT_THUMB_DEAD_ZONE;
	preferences->dead_zone_right[1] = RIGHT_THUMB_DEAD_ZONE;
	preferences->dead_zone_right[0] = RIGHT_THUMB_DEAD_ZONE;
	// Only the left radial dead zone is cleared here.
	preferences->dead_zone_left[2] = 0;
	preferences->unknown17C0 = true;
	preferences->yaw_rate = k_player_default_look_yaw_rate;
	preferences->mouse_yaw_rate = preferences->yaw_rate - k_mouse_yaw_rate_reduction;
	preferences->pitch_rate = k_player_default_look_pitch_rate;
	preferences->mouse_pitch_rate = preferences->pitch_rate - k_mouse_pitch_rate_reduction;
	preferences->mouse_acceleration = k_default_mouse_acceleration;
	preferences->unknown17AC = 1.0f;
	preferences->unknown17B0 = 1.0f;
	preferences->invert_look = false;
	preferences->mouse_invert_look = false;
	preferences->invert_aircraft_control = false;
	preferences->mouse_invert_aircraft_control = false;
	preferences->invert_dual_wield = true;
	preferences->unknown18 = false;
	preferences->binary_yaw_rate = 1.0f;
	preferences->binary_pitch_rate = 1.0f;
	preferences->stick_threshold = 0.25f;
	preferences->mouse_delta_threshold = 0.05f;
	preferences->mouse_wheel_threshold = 0.05f;

	return success;
}
