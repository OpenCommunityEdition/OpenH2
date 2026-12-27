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
#include "input/input_xbox.h"
#include "main/debug_keys.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/player_profile.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "toolbox/file_parser.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "..\\input\\input_abstraction.cpp"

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
#ifdef TAG_BUILD
#define LOCALIZED_KEY(key) (key)
#else
#define LOCALIZED_KEY(key) get_localized_key(language, (key))
#endif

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
	s_control_state control_states[NUMBER_OF_EXTENDED_CONTROL_BUTTONS];
	game_input_state input_state[k_number_of_controllers];
	unsigned long device_enumeration_startup_timer;
	bool controller_available[k_number_of_controllers];
	bool initialized;
};

/* ---------- prototypes */

real accelerate_mouse(real acceleration, real speed, long counts);
void update_input_state(e_controller_index controller_index, gamepad_input_preferences *preferences, gamepad_state const *gamepad, real_point2d const *left_stick, real_point2d const *right_stick, game_input_state *input);
long unit_index_from_controller_index(e_controller_index controller_index);
long stick_from_gamepad_button(long button);
void get_input_strings(long device, char const ***out_strings, long *out_count);
long input_type_from_device(long device);
void find_dual_wield_conflicts(gamepad_input_preferences const *preferences, e_controller_index controller_index);
static long get_localized_key(long language, long key_code);
static long get_key_at_location_of(long language, long key_code);
static bool controller_currently_used_to_pilot_aircraft(e_controller_index controller_index);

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

static real last_mouse_acceleration = 1.0f;

/* the steps as they are and with the acceleration of the player: one array, the code reaches both from one pointer */
static s_mouse_acceleration_step mouse_acceleration_steps[2][NUMBER_OF_MOUSE_ACCELERATION_STEPS] =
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
};

static real mouse_speed = 1.0f;
static bool g_mouse_acceleration_enabled = true;

#ifdef TAG_BUILD
static
#endif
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

void input_abstraction_initialize(void)
{
	csmemset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));

	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		input_abstraction_get_default_preferences(&input_abstraction_globals.player_controller_settings[controller_index], _joystick_preset_standard, _button_preset_standard, _keyboard_preset_standard, false);
		find_dual_wield_conflicts(&input_abstraction_globals.player_controller_settings[controller_index], controller_index);
		input_abstraction_globals.controller_available[controller_index] = input_has_gamepad((short)controller_index, NULL);
	}

	for (long control_index = 0; control_index < NUMBEROF(input_abstraction_globals.control_states); control_index++)
	{
		input_abstraction_globals.control_states[control_index].value = 0.0f;
		input_abstraction_globals.control_states[control_index].frames = 0;
		input_abstraction_globals.control_states[control_index].msec = 0;
	}

	input_abstraction_reset_controller_detection_timer();
	input_abstraction_globals.initialized = true;
}

void input_abstraction_dispose(void)
{
	csmemset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));
}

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

/* the faster the mouse moves, the more a count is worth */
real accelerate_mouse(real acceleration, real speed, long counts)
{
	counts = PIN(counts, 0, MAXIMUM_MOUSE_COUNTS);

	real result = 0.0f;
	long step_index;

	if (counts != 0)
	{
		if (acceleration != last_mouse_acceleration)
		{
			acceleration = PIN(acceleration, 0.0f, 1.0f);
			csmemcpy(mouse_acceleration_steps[1], mouse_acceleration_steps[0], sizeof(mouse_acceleration_steps[1]));
			last_mouse_acceleration = acceleration;

			for (step_index = 0; step_index < NUMBER_OF_MOUSE_ACCELERATION_STEPS; step_index++)
			{
				mouse_acceleration_steps[1][step_index].counts = (long)(mouse_acceleration_steps[0][step_index].unaccelerated_counts -
					(mouse_acceleration_steps[0][step_index].unaccelerated_counts - mouse_acceleration_steps[0][step_index].counts) * acceleration);
			}
		}

		for (step_index = 1; step_index < NUMBER_OF_MOUSE_ACCELERATION_STEPS; step_index++)
		{
			if (counts <= mouse_acceleration_steps[1][step_index].counts)
			{
				real fraction = (real)(counts - mouse_acceleration_steps[1][step_index - 1].counts) /
					(mouse_acceleration_steps[1][step_index].counts - mouse_acceleration_steps[1][step_index - 1].counts);
				real scale = mouse_acceleration_steps[1][step_index - 1].scale +
					(mouse_acceleration_steps[1][step_index].scale - mouse_acceleration_steps[1][step_index - 1].scale) * fraction;

				scale = scale + speed * scale * mouse_acceleration_steps[1][step_index].speed_factor;
				result = counts * scale;
				break;
			}
		}
	}

	return result;
}

void update_input_state(e_controller_index controller_index, gamepad_input_preferences *preferences, gamepad_state const *gamepad, real_point2d const *left_stick, real_point2d const *right_stick, game_input_state *input)
{
	long current_time = system_milliseconds();
	static long last_update_time = current_time - INPUT_INITIAL_ELAPSED_MSEC;
	long elapsed_msec = current_time - last_update_time;

	elapsed_msec = PIN(elapsed_msec, 1, INPUT_MAXIMUM_ELAPSED_MSEC);
	last_update_time = current_time;

	s_input_control const *controls = preferences->controls;
	s_control_state *states = input_abstraction_globals.control_states;
	bool significant_input_received[NUMBER_OF_INPUT_TYPES];

	for (long input_type = 0; input_type < NUMBER_OF_INPUT_TYPES; input_type++)
	{
		significant_input_received[input_type] = false;
	}

#ifndef TAG_BUILD
	if (input_is_suspended())
	{
		unsigned __int64 dual_wield_conflicting_controls = input->dual_wield_conflicting_controls;

		csmemset(input, 0, sizeof(*input));
		csmemset((real_point2d *)left_stick, 0, sizeof(*left_stick));
		csmemset((real_point2d *)right_stick, 0, sizeof(*right_stick));
		input->dual_wield_conflicting_controls = dual_wield_conflicting_controls;

		return;
	}
#endif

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
					match_assert(THIS_FILE, 386, mouse);

					real mouse_scale = _pi / 1000.0f;
					bool significant = false;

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
							match_assert(THIS_FILE, 453, 0 && "unexpected mouse input in button mapping");
							break;
					}

					down |= significant;
					significant_input_received[_input_type_mouse_and_keyboard] |= significant;
				}
				break;
			}
			case _input_device_keyboard:
				match_assert(THIS_FILE, 463, i != _extended_button_gamepad_yaw_left);
				match_assert(THIS_FILE, 464, i != _extended_button_gamepad_yaw_right);
				match_assert(THIS_FILE, 465, i != _extended_button_gamepad_pitch_forward);
				match_assert(THIS_FILE, 466, i != _extended_button_gamepad_pitch_backward);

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
					match_assert(THIS_FILE, 496, 0 && "unexpected key input in button mapping");
				}
				break;

			case _input_device_gamepad:
				if (!gamepad)
				{
					break;
				}

				if (!input_gamepad_is_connected(_controller0))
				{
					break;
				}

				if (mapping->button >= 0 && mapping->button < NUMBER_OF_GAMEPAD_ANALOG_BUTTONS)
				{
					bool button_down = gamepad->button_msec[mapping->button] > mapping->msec_held;

					value = gamepad->analog_buttons[mapping->button] / 255.0f;
					down |= button_down;
					significant_input_received[_input_type_gamepad] |= button_down;
				}
				else if (mapping->button >= 0 && mapping->button < NUMBER_OF_GAMEPAD_BUTTONS)
				{
					bool button_down = gamepad->button_msec[mapping->button] > mapping->msec_held;

					value = button_down ? 1.0f : 0.0f;
					down |= button_down;
					binary = true;
					significant_input_received[_input_type_gamepad] |= button_down;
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
							match_assert(THIS_FILE, 559, 0 && "unexpected gamepad input in button mapping");
							break;
					}

					bool significant = value > preferences->stick_threshold;

					down |= significant;
					significant_input_received[_input_type_gamepad] |= significant;
				}
				break;

			default:
				match_assert(THIS_FILE, 570, 0 && "unexpected device type in button mapping");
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
		significant_input_received[_input_type_gamepad] |= gamepad->button_msec[_gamepad_binary_button_dpad_up] > 0;
		significant_input_received[_input_type_gamepad] |= gamepad->button_msec[_gamepad_binary_button_dpad_down] > 0;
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

	long unit_index = unit_index_from_controller_index(controller_index);

	if (preferences->invert_dual_wield &&
		preferences->active_input == _input_type_mouse_and_keyboard &&
		unit_index != NONE &&
		!unit_is_in_vehicle(unit_index) &&
		unit_is_dual_wielding(unit_index))
	{
		s_control_state temp = states[input_abstraction_get_primary_fire_button(unit_index)];

		states[input_abstraction_get_primary_fire_button(unit_index)] = states[input_abstraction_get_secondary_fire_button(unit_index)];
		states[input_abstraction_get_secondary_fire_button(unit_index)] = temp;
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

	if (!invert_mouse && preferences->invert_aircraft_control)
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

long unit_index_from_controller_index(e_controller_index controller_index)
{
	long player_index = player_index_from_controller_index(controller_index);

	return player_index == NONE ? NONE : (DATUM_GET(player_data, player_index, player_datum))->unit_index;
}

bool input_type_is_mouse_and_keyboard(long input_type)
{
	return input_type == _input_type_mouse_and_keyboard;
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

void input_abstraction_update(void)
{
	static real const one_over_short_max = 1.0f / SHORT_MAX;
	static real const reference_values[4] = { _pi / 4.0f, 3.0f * _pi / 4.0f, -_pi / 4.0f, -3.0f * _pi / 4.0f };
	e_controller_index controller_index = first_controller();
	real_point2d left_stick;
	real_point2d right_stick;

	left_stick.x = 0.0f;
	left_stick.y = 0.0f;
	right_stick.x = 0.0f;
	right_stick.y = 0.0f;

	gamepad_input_preferences *preferences = &input_abstraction_globals.player_controller_settings[controller_index];
	game_input_state *input = &input_abstraction_globals.input_state[controller_index];
	gamepad_state const *gamepad = input_get_gamepad_state((short)controller_index);

	if (gamepad)
	{
		real left_angle;
		real right_angle;

		{
			point2d const *stick_position = &gamepad->sticks[_gamepad_stick_left];
			real ooscale;

			left_angle = arctangent(stick_position->y, stick_position->x);
			ooscale = 1.0f / MAX(fabs(sine(left_angle)), fabs(cosine(left_angle)));
			left_stick.x = PIN(stick_position->x * (real)one_over_short_max * ooscale, -1.0f, 1.0f);
			left_stick.y = PIN(stick_position->y * (real)one_over_short_max * ooscale, -1.0f, 1.0f);
		}

		{
			point2d const *stick_position = &gamepad->sticks[_gamepad_stick_right];
			real ooscale;

			right_angle = arctangent(stick_position->y, stick_position->x);
			ooscale = 1.0f / MAX(fabs(sine(right_angle)), fabs(cosine(right_angle)));
			right_stick.x = PIN(stick_position->x * (real)one_over_short_max * ooscale, -1.0f, 1.0f);
			right_stick.y = PIN(stick_position->y * (real)one_over_short_max * ooscale, -1.0f, 1.0f);
		}

		/* a stick that both moves and turns has the legacy layout */
		bool left_stick_is_legacy = false;
		bool right_stick_is_legacy = false;
		long forward_stick = stick_from_gamepad_button(preferences->get_button_for_control(_extended_button_move_forward, NULL));
		long yaw_stick = stick_from_gamepad_button(preferences->get_button_for_control(_extended_button_gamepad_yaw_left, NULL));
		long strafe_stick = stick_from_gamepad_button(preferences->get_button_for_control(_extended_button_strafe_left, NULL));
		long pitch_stick = stick_from_gamepad_button(preferences->get_button_for_control(_extended_button_gamepad_pitch_forward, NULL));

		if (forward_stick == yaw_stick && forward_stick != NONE)
		{
			if (forward_stick == _gamepad_stick_left)
			{
				left_stick_is_legacy = true;
			}
			else if (forward_stick == _gamepad_stick_right)
			{
				right_stick_is_legacy = true;
			}
		}

		if (strafe_stick == pitch_stick && strafe_stick != NONE)
		{
			if (strafe_stick == _gamepad_stick_left)
			{
				left_stick_is_legacy = true;
			}
			else if (strafe_stick == _gamepad_stick_right)
			{
				right_stick_is_legacy = true;
			}
		}

		if (left_stick_is_legacy || right_stick_is_legacy)
		{
			real dead_zone_angle = 10.0f * k_degrees_to_radians;
			real live_zone_angle = _pi / 4.0f - dead_zone_angle;

			if (left_stick_is_legacy)
			{
				short quadrant = (left_stick.x < 0.0f ? 1 : 0) | (left_stick.y < 0.0f ? 2 : 0);
				real error = left_angle - reference_values[quadrant];
				real scale = magnitude2d((real_vector2d const *)&left_stick);

				if (fabs(error) < live_zone_angle)
				{
					real abs_angle = fabs(left_angle);

					if (abs_angle < _pi / 4.0f || abs_angle > 3.0f * _pi / 4.0f)
					{
						left_stick.x = (left_stick.x < 0.0f ? -1 : 1) * scale;
						left_stick.y = (left_stick.y < 0.0f ? -1 : 1) * scale * (1.0f - fabs(error) / live_zone_angle);
					}
					else
					{
						left_stick.y = (left_stick.y < 0.0f ? -1 : 1) * scale;
						left_stick.x = (left_stick.x < 0.0f ? -1 : 1) * scale * (1.0f - fabs(error) / live_zone_angle);
					}
				}
				else if (fabs(left_stick.x) > fabs(left_stick.y))
				{
					left_stick.x = (left_stick.x < 0.0f ? -1 : 1) * scale;
					left_stick.y = 0.0f;
				}
				else
				{
					left_stick.y = (left_stick.y < 0.0f ? -1 : 1) * scale;
					left_stick.x = 0.0f;
				}

				left_stick.x = PIN(left_stick.x, -1.0f, 1.0f);
				left_stick.y = PIN(left_stick.y, -1.0f, 1.0f);
			}

			if (right_stick_is_legacy)
			{
				short quadrant = (right_stick.x < 0.0f ? 1 : 0) | (right_stick.y < 0.0f ? 2 : 0);
				real error = right_angle - reference_values[quadrant];
				real scale = magnitude2d((real_vector2d const *)&right_stick);

				if (fabs(error) < dead_zone_angle)
				{
					real abs_angle = fabs(right_angle);

					if (abs_angle < _pi / 4.0f || abs_angle > 3.0f * _pi / 4.0f)
					{
						right_stick.x = (right_stick.x < 0.0f ? -1 : 1) * scale;
						right_stick.y = (right_stick.y < 0.0f ? -1 : 1) * scale * (1.0f - fabs(error) / live_zone_angle);
					}
					else
					{
						right_stick.y = (right_stick.y < 0.0f ? -1 : 1) * scale;
						right_stick.x = (right_stick.x < 0.0f ? -1 : 1) * scale * (1.0f - fabs(error) / live_zone_angle);
					}
				}
				else if (fabs(right_stick.x) > fabs(right_stick.y))
				{
					right_stick.x = (right_stick.x < 0.0f ? -1 : 1) * scale;
					right_stick.y = 0.0f;
				}
				else
				{
					right_stick.y = (right_stick.y < 0.0f ? -1 : 1) * scale;
					right_stick.x = 0.0f;
				}

				right_stick.x = PIN(right_stick.x, -1.0f, 1.0f);
				right_stick.y = PIN(right_stick.y, -1.0f, 1.0f);
			}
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
		match_assert(THIS_FILE, 926, button_count >= 0);
		match_assert(THIS_FILE, 927, return_value_handled || (button_count < NUMBEROF(buttons)));

		return false;
	}
}

bool s_input_control::remove_button(long button_index)
{
	match_assert(THIS_FILE, 934, button_index >=0);
	match_assert(THIS_FILE, 935, button_index < MAX_BUTTONS_PER_CONTROL);

	if (button_count <= 0)
	{
		return false;
	}

	if (button_index != MAX_BUTTONS_PER_CONTROL - 1)
	{
		csmemmove(&buttons[button_index], &buttons[button_index + 1], (MAX_BUTTONS_PER_CONTROL - button_index - 1) * sizeof(buttons[0]));
	}

	if (button_index < button_count)
	{
		button_count--;
	}

	return true;
}

/* an original bug: the strings of the gamepad stand where those of the keyboard should, and the gamepad has none */
void get_input_strings(long device, char const ***out_strings, long *out_count)
{
	s_input_strings all_input_strings[] =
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
		match_assert(THIS_FILE, 983, 0);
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
		match_assert(THIS_FILE, 1008, 0 && "invalid game_control");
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
		match_assert(THIS_FILE, 1047, 0 && game_control && "invalid game_control");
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
		match_assert(THIS_FILE, 1069, 0 && "invalid game_control");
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

				for (long button_index = 0; button_index < preferences->controls[game_control].button_count; button_index++)
				{
					if (preferences->controls[game_control].buttons[button_index].button == dual_wield_control->buttons[dual_wield_button_index].button &&
						input_type_from_device(preferences->controls[game_control].buttons[button_index].device) == preferences->active_input)
					{
						SET_BIT_64(input->dual_wield_conflicting_controls, game_control, true);
					}
				}
			}
		}
	}
}

void input_abstraction_read_control_file(FILE *f, gamepad_input_preferences *preferences)
{
	match_assert(THIS_FILE, 1152, f);

	long error_code = fseek(f, 0, SEEK_END);
	match_vassert(THIS_FILE, 1154, error_code == 0, "Error seeking in file");
	long file_size = ftell(f);
	error_code = fseek(f, 0, SEEK_SET);
	match_vassert(THIS_FILE, 1157, error_code == 0, "Error seeking in file");

	char *file_data = (char *)match_malloc(THIS_FILE, 1160, file_size);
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
					else if (!csstricmp("gamepad_deadzone_left_x", var))
					{
						fp.get_short_integer((short *)&preferences->dead_zone_left_x, '\t');
					}
					else if (!csstricmp("gamepad_deadzone_left_y", var))
					{
						fp.get_short_integer((short *)&preferences->dead_zone_left_y, '\t');
					}
					else if (!csstricmp("gamepad_deadzone_right_x", var))
					{
						fp.get_short_integer((short *)&preferences->dead_zone_right_x, '\t');
					}
					else if (!csstricmp("gamepad_deadzone_right_y", var))
					{
						fp.get_short_integer((short *)&preferences->dead_zone_right_y, '\t');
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
	match_free(THIS_FILE, 1389, file_data);
}

char const *input_abstraction_get_language_name(void)
{
	/* spelled as in the original */
	char const *language_to_char[k_language_count] =
	{
		"english-US",
		"japanese-Japan",
		"german-Gemany",
		"french-France",
		"spanish-Mexico",
		"italian-Italy",
		"korean-korea",
		"chinese-Hong Kong",
		"portuguese-Brazil"
	};
	e_language language = get_current_language();

	return language_to_char[language];
}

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

bool input_abstraction_get_default_preferences(gamepad_input_preferences *preferences, short joystick_preset, byte button_preset, byte keyboard_preset, bool caller_handles_failures)
{
	bool success = true;

	for (long game_control = 0; game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; game_control++)
	{
		if (keyboard_preset != k_keyboard_preset_custom || control_is_reserved_for_interface(game_control))
		{
			preferences->controls[game_control].button_count = 0;
		}
		else
		{
			for (long button_index = 0; button_index < MAX_BUTTONS_PER_CONTROL; button_index++)
			{
				if (preferences->controls[game_control].buttons[button_index].device == _input_device_gamepad)
				{
					preferences->controls[game_control].remove_button(button_index);
				}
			}
		}
	}

	long const held_msec = 233;

	if (joystick_preset != k_number_of_joystick_presets && button_preset != k_number_of_button_presets)
	{
		preferences->controls[_button_jump].add_button(_input_device_gamepad, _gamepad_analog_button_a, 0, false);
		preferences->controls[_button_trick].add_button(_input_device_gamepad, _gamepad_analog_button_a, 0, false);
		preferences->controls[_button_brake].add_button(_input_device_gamepad, _gamepad_analog_button_a, 0, false);
		preferences->controls[_button_switch_grenade].add_button(_input_device_gamepad, _gamepad_analog_button_black, 0, false);
		preferences->controls[_button_flip_vehicle].add_button(_input_device_gamepad, _gamepad_analog_button_x, 0, false);
		preferences->controls[_button_reload].add_button(_input_device_gamepad, _gamepad_analog_button_x, 0, false);
		preferences->controls[_button_exit_vehicle].add_button(_input_device_gamepad, _gamepad_analog_button_x, 0, false);
		preferences->controls[_button_touch_device].add_button(_input_device_gamepad, _gamepad_analog_button_x, held_msec, false);
		preferences->controls[_button_enter_vehicle].add_button(_input_device_gamepad, _gamepad_analog_button_x, held_msec, false);
		preferences->controls[_button_board_vehicle].add_button(_input_device_gamepad, _gamepad_analog_button_x, held_msec, false);
		preferences->controls[_button_evict_from_vehicle].add_button(_input_device_gamepad, _gamepad_analog_button_x, held_msec, false);
		preferences->controls[_button_trade_weapon].add_button(_input_device_gamepad, _gamepad_analog_button_x, held_msec, false);
		preferences->controls[_button_pick_up_primary_weapon].add_button(_input_device_gamepad, _gamepad_analog_button_x, held_msec, false);
		preferences->controls[_button_pick_up_primary_multiplayer_weapon].add_button(_input_device_gamepad, _gamepad_analog_button_x, held_msec, false);
		preferences->controls[_button_put_away_secondary_weapon].add_button(_input_device_gamepad, _gamepad_analog_button_y, 0, false);
		preferences->controls[_button_put_away_or_drop_secondary_weapon].add_button(_input_device_gamepad, _gamepad_analog_button_y, 0, false);
		preferences->controls[_button_switch_weapon].add_button(_input_device_gamepad, _gamepad_analog_button_y, 0, false);
		preferences->controls[_button_pick_up_secondary_weapon].add_button(_input_device_gamepad, _gamepad_analog_button_y, held_msec, false);
		preferences->controls[_button_pick_up_secondary_multiplayer_weapon].add_button(_input_device_gamepad, _gamepad_analog_button_y, held_msec, false);
		preferences->controls[_button_team_voice].add_button(_input_device_gamepad, _gamepad_analog_button_white, 0, false);
		preferences->controls[_button_flashlight].add_button(_input_device_gamepad, _gamepad_analog_button_white, 0, false);

		switch (button_preset)
		{
		case _button_preset_standard:
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, _gamepad_analog_button_b, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			break;

		case _button_preset_south_paw:
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, _gamepad_analog_button_b, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			break;

		case _button_preset_boxer:
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, _gamepad_analog_button_b, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			break;

		case _button_preset_green_thumb:
			preferences->controls[_button_melee_attack].add_button(_input_device_gamepad, _gamepad_binary_button_right_thumb, 0, false);
			preferences->controls[_button_throw_grenade].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_speed_boost].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_e_brake].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_dual_wield_primary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_vehicle_primary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_right_trigger, 0, false);
			preferences->controls[_button_scope_zoom].add_button(_input_device_gamepad, _gamepad_analog_button_b, 0, false);
			preferences->controls[_button_vehicle_secondary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			preferences->controls[_button_dual_wield_secondary_fire].add_button(_input_device_gamepad, _gamepad_analog_button_left_trigger, 0, false);
			break;
		}

		preferences->controls[_button_start].add_button(_input_device_gamepad, _gamepad_binary_button_start, 0, false);
		preferences->controls[_button_back].add_button(_input_device_gamepad, _gamepad_binary_button_back, 0, false);
		preferences->controls[_button_crouch].add_button(_input_device_gamepad, _gamepad_binary_button_left_thumb, 0, false);
		preferences->controls[_button_lean_left].add_button(_input_device_gamepad, _gamepad_binary_button_dpad_left, 0, false);
		preferences->controls[_button_lean_right].add_button(_input_device_gamepad, _gamepad_binary_button_dpad_right, 0, false);
		preferences->controls[_button_accept].add_button(_input_device_gamepad, _gamepad_analog_button_a, 0, false);
		preferences->controls[_button_cancel].add_button(_input_device_gamepad, _gamepad_analog_button_b, 0, false);
		preferences->controls[_button_banshee_bomb].add_button(_input_device_gamepad, _gamepad_analog_button_b, 0, false);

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
		preferences->controls[_button_back].add_button(_input_device_keyboard, _key_backspace, 0, false);
		preferences->controls[_button_accept].add_button(_input_device_keyboard, get_localized_key(language, _key_a), 0, false);
		preferences->controls[_button_accept].add_button(_input_device_keyboard, _key_return, 0, false);
		preferences->controls[_button_accept].add_button(_input_device_keyboard, _key_space, 0, false);
		preferences->controls[_button_accept].add_button(_input_device_mouse, _mouse_button_left, 0, false);
		preferences->controls[_button_ui_scroll_up].add_button(_input_device_mouse, _mouse_delta_w_forward, 0, false);
		preferences->controls[_button_ui_scroll_down].add_button(_input_device_mouse, _mouse_delta_w_back, 0, false);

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
				preferences->controls[_button_throw_grenade].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_tab) : LOCALIZED_KEY(_key_p), 0, false);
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
				preferences->controls[_button_throw_grenade].add_button(_input_device_keyboard, right_handed ? LOCALIZED_KEY(_key_tab) : LOCALIZED_KEY(_key_p), 0, false);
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
			match_assert(THIS_FILE, 2043, mapping_ok || caller_handles_failures);
		}
	}

	preferences->dead_zone_left_y = LEFT_THUMB_DEAD_ZONE;
	preferences->dead_zone_left_x = LEFT_THUMB_DEAD_ZONE;
	preferences->dead_zone_right_y = RIGHT_THUMB_DEAD_ZONE;
	preferences->dead_zone_right_x = RIGHT_THUMB_DEAD_ZONE;
	preferences->yaw_rate = k_player_default_look_yaw_rate;
	preferences->mouse_yaw_rate = preferences->yaw_rate - k_mouse_yaw_rate_reduction;
	preferences->pitch_rate = k_player_default_look_pitch_rate;
	preferences->mouse_pitch_rate = preferences->pitch_rate - k_mouse_pitch_rate_reduction;
	preferences->mouse_acceleration = k_default_mouse_acceleration;
	preferences->invert_look = false;
	preferences->mouse_invert_look = false;
	preferences->invert_aircraft_control = false;
	preferences->invert_dual_wield = true;
	preferences->binary_yaw_rate = 1.0f;
	preferences->binary_pitch_rate = 1.0f;
	preferences->stick_threshold = 0.25f;
	preferences->mouse_delta_threshold = 0.05f;
	preferences->mouse_wheel_threshold = 0.05f;

	return success;
}

static long get_localized_key(long language, long key_code)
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

/* the key that lies on the keyboard of a language where the given one lies on the English keyboard */
static long get_key_at_location_of(long language, long key_code)
{
	long german_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_u_umlaut, _key_plus, _key_o_umlaut, _key_a_umlaut, _key_sharp_s, _key_y, _key_q, _key_a,
		_key_w, _key_m, _key_comma, _key_period, _key_dash, _key_1, _key_3, _key_9
	};
	long japanese_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_left_bracket, _key_right_bracket, _key_plus, _key_semicolon, _key_caret, _key_z, _key_q, _key_a,
		_key_w, _key_m, _key_comma, _key_period, _key_forwardslash, _key_1, _key_3, _key_9
	};
	long french_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_caret, _key_dollar, _key_m, _key_u_grave, _key_asterisk, _key_w, _key_a, _key_q,
		_key_z, _key_colon, _key_period, _key_semicolon, _key_exclamation, _key_ampersand, _key_quote, _key_9
	};
	long spanish_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_backquote, _key_plus, _key_n_tilde, _key_acute, _key_apostrophe, _key_z, _key_q, _key_a,
		_key_w, _key_m, _key_comma, _key_period, _key_dash, _key_1, _key_3, _key_9
	};
	long italian_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
	{
		_key_e_grave, _key_plus, _key_o_grave, _key_a_grave, _key_apostrophe, _key_z, _key_q, _key_a,
		_key_w, _key_m, _key_comma, _key_period, _key_dash, _key_1, _key_3, _key_9
	};
	long portuguese_key_locations[NUMBER_OF_LOCALIZED_KEY_LOCATIONS] =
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

void input_abstraction_controller_settings_to_preferences(gamepad_input_preferences *preferences, s_controller_settings const *controller_settings)
{
	match_assert(THIS_FILE, 2075, preferences);
	match_assert(THIS_FILE, 2076, controller_settings);

	csmemset(preferences->controls, NONE, sizeof(preferences->controls));

	for (long game_control = 0; game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; game_control++)
	{
		preferences->controls[game_control].button_count = controller_settings->controls[game_control].button_count;

		for (long button_index = 0; button_index < NUMBER_OF_SAVED_BUTTONS_PER_CONTROL; button_index++)
		{
			preferences->controls[game_control].buttons[button_index] = *(s_input_button_mapping const *)&controller_settings->controls[game_control].buttons[button_index];
		}
	}
}

void input_abstraction_preferences_to_controller_settings(gamepad_input_preferences const *preferences, s_controller_settings *controller_settings)
{
	match_assert(THIS_FILE, 2090, preferences);
	match_assert(THIS_FILE, 2091, controller_settings);

	csmemset(controller_settings->controls, NONE, sizeof(controller_settings->controls));

	for (long game_control = 0; game_control < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; game_control++)
	{
		controller_settings->controls[game_control].button_count = preferences->controls[game_control].button_count;

		for (long button_index = 0; button_index < NUMBER_OF_SAVED_BUTTONS_PER_CONTROL; button_index++)
		{
			*(s_input_button_mapping *)&controller_settings->controls[game_control].buttons[button_index] = preferences->controls[game_control].buttons[button_index];
		}
	}
}

void input_abstraction_get_controller_preferences(e_controller_index controller_index, gamepad_input_preferences *preferences)
{
	match_assert(THIS_FILE, 2112, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2113, preferences);

	csmemcpy(preferences, &input_abstraction_globals.player_controller_settings[controller_index], sizeof(gamepad_input_preferences));
}

void input_abstraction_set_controller_preferences(e_controller_index controller_index, gamepad_input_preferences const *preferences)
{
	match_assert(THIS_FILE, 2124, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2125, preferences);

	csmemcpy(&input_abstraction_globals.player_controller_settings[controller_index], preferences, sizeof(gamepad_input_preferences));
}

void input_abstraction_get_input_state(e_controller_index controller_index, game_input_state *input_state)
{
	match_assert(THIS_FILE, 2136, input_state);
	match_assert(THIS_FILE, 2137, controller_index>=0 && controller_index<k_number_of_controllers);

	*input_state = input_abstraction_globals.input_state[controller_index];
}

long input_abstraction_get_button_frames(e_controller_index controller_index, long button_index)
{
	match_assert(THIS_FILE, 2146, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2147, button_index >= 0 && button_index < NUMBER_OF_EXTENDED_CONTROL_BUTTONS);

	return input_abstraction_globals.input_state[controller_index].button_frames[button_index];
}

void input_abstraction_update_device_changes(unsigned long device_change_flags)
{
	static unsigned long time_of_first_device_insertion = 0;

	if (input_abstraction_globals.initialized)
	{
#ifndef TAG_BUILD
		if (device_change_flags &&
			(system_milliseconds() - input_abstraction_globals.device_enumeration_startup_timer >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS ||
			(time_of_first_device_insertion && system_milliseconds() - time_of_first_device_insertion >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS)))
		{
			bink_playback_stop_due_to_input_device_change();
		}
#endif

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

void input_abstraction_get_player_mouse_look_angular_velocity(e_controller_index controller_index, real_euler_angles2d *angular_velocity)
{
	match_assert(THIS_FILE, 2193, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2194, angular_velocity);

	angular_velocity->yaw = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].mouse_yaw_rate);
	angular_velocity->pitch = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].mouse_pitch_rate);
}

void input_abstraction_get_player_look_angular_velocity(e_controller_index controller_index, real_euler_angles2d *angular_velocity)
{
	match_assert(THIS_FILE, 2207, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 2208, angular_velocity);

	angular_velocity->yaw = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].yaw_rate);
	angular_velocity->pitch = DEGREES_TO_RADIANS(input_abstraction_globals.player_controller_settings[controller_index].pitch_rate);
}

/* ---------- private code */

static bool controller_currently_used_to_pilot_aircraft(e_controller_index controller_index)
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

			match_assert(THIS_FILE, 2234, vehicle_definition);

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
