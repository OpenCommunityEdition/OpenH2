/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "game/aim_assist.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/user_interface_controller.h"
#include "items/weapons.h"
#include "main/main.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\player_control.cpp"

/* input_blob.player_control_flags */
enum
{
	_player_control_rotate_weapons_bit = 0,
	_player_control_rotate_grenades_bit,
	_player_control_zoom_bit,
	_player_control_accept_bit,
	_player_control_cancel_bit,
	NUMBER_OF_PLAYER_CONTROL_FLAGS
};

/* s_player_control_globals.control_flags */
enum
{
	_player_control_camera_off_bit = 0,
	NUMBER_OF_GLOBAL_PLAYER_CONTROL_FLAGS
};

/* ---------- macros */

#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))
#define MAXIMUM_PLAYER_PITCH DEGREES_TO_RADIANS(85.5f)

#define valid_euler_angles2d(angles) \
	(valid_real((angles)->pitch) && (angles)->pitch <= MAXIMUM_PLAYER_PITCH && (angles)->pitch >= -MAXIMUM_PLAYER_PITCH && \
	valid_real((angles)->yaw) && (angles)->yaw <= (_pi * 2.0f) && (angles)->yaw >= 0.0f)

/* ---------- types */

struct player_control
{
	long unit_index;
	unsigned long control_flags;                     /* e_unit_control_flags */
	word inhibited_button_bit_vector;
	word reset_button_when_released_bit_vector;
	real_euler_angles2d desired_angles;
	real_vector2d throttle;
	real primary_trigger;
	short desired_weapon_index;
	short desired_grenade_index;
	short desired_zoom_level;
	bool use_autolevel;
	char autolevel_ticks;
	long target_object_index;
	real autoaim_level;
	real magnetism_level;
	real look_acceleration_time;
	real pitch_minimum;
	real pitch_maximum;
};

struct s_player_control_globals
{
	unsigned long action_test_flags;                 /* e_player_control_action_test_bit */
	unsigned long testing_for_action_flags;
	unsigned long inhibit_button_flags;
	unsigned long control_flags;
	player_control players[k_number_of_users];
};

struct input_blob
{
	real_vector2d throttle;
	real primary_trigger;
	real_euler_angles2d facing_delta;
	unsigned long unit_control_flags;
	unsigned long player_control_flags;
};

/* ---------- prototypes */

static player_control *player_control_get(long user_index);
static void player_control_update_player(long player_index, real seconds_elapsed);
static bool player_control_camera_control_is_active(void);
static void clear_input_blob(input_blob *input);
static void player_control_get_controller_input(long user_index, char controller_index, real seconds_elapsed, gamepad_state const **gamepad, input_blob *input);
static void player_control_modify_desired_angles(long user_index, real delta_yaw, real delta_pitch);
static void player_control_action_test_input(game_input_state *input_state, input_blob *input);

/* ---------- globals */

bool player_autoaim_flag = true;
bool player_magnetism_flag = true;
real player_look_zoomed_scale = 0.5f;

#ifndef _XBOX
static real const k_mouse_yaw_scale = _pi / 1000.0f;
static real const k_mouse_pitch_scale = _pi / 1000.0f;
#endif

static s_player_control_globals *player_control_globals;

/* ---------- code */

void player_control_initialize(void)
{
	player_control_globals = (s_player_control_globals *)game_state_malloc("player control globals", NULL, sizeof(s_player_control_globals));
}

void player_control_dispose(void)
{
}

void player_control_initialize_for_new_map(void)
{
	player_control_globals->testing_for_action_flags = 0;
	player_control_globals->action_test_flags = 0;
	player_control_globals->inhibit_button_flags = 0;
	player_control_globals->control_flags = 0;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		player_control_set_unit_index_direct(user_index, NONE);
	}
}

void player_control_dispose_from_old_map(void)
{
}

bool scripted_player_control_set_camera_control(bool enabled)
{
	SET_FLAG(player_control_globals->control_flags, _player_control_camera_off_bit, !enabled);

	return enabled;
}

void player_control_inhibit_buttons(long input_user_index, unsigned short button_flags, bool uninhibit_when_released)
{
	player_control *player_control = player_control_get(input_user_index);

	player_control->inhibited_button_bit_vector |= button_flags;
	if (uninhibit_when_released)
	{
		player_control->reset_button_when_released_bit_vector |= button_flags;
	}
}

static player_control *player_control_get(long user_index)
{
	match_assert(THIS_FILE, 169, user_index>=0 && user_index<k_number_of_users);

	return &player_control_globals->players[user_index];
}

real evaluate_piecewise_linear_function(short count, real *const function, real x)
{
	bool negative = x < 0.0f;
	real index = PIN(fabs(x) * (count - 1), 0.0f, (real)count - 1.0f);
	short low_index = (short)PIN((short)index, 0, count - 1);
	short high_index = (short)MIN(low_index + 1, count - 1);
	real result;

	match_assert(THIS_FILE, 267, function && low_index>=0 && low_index<=high_index && high_index<count);

	result = function[low_index] + (index - low_index) * (function[high_index] - function[low_index]);

	return negative ? -result : result;
}

bool player_control_update(real seconds_elapsed)
{
	static profile_section profile_section_player_control_update = { "player_control_update", NONE, true };

	profile_enter(profile_section_player_control_update);
	collision_log_begin_period(_collision_period_player_input);
	update_client_queue_push();

#ifndef _XBOX
	if (input_key_ticks_down(_key_f1) == 1)
	{
		g_simulated_controller_index = 0;
	}
	else if (input_key_ticks_down(_key_f2) == 1)
	{
		g_simulated_controller_index = 1;
	}
	else if (input_key_ticks_down(_key_f3) == 1)
	{
		g_simulated_controller_index = 2;
	}
	else if (input_key_ticks_down(_key_f4) == 1)
	{
		g_simulated_controller_index = 3;
	}
#endif

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			player_control_update_player(player_index, seconds_elapsed);
		}
	}

	collision_log_end_period();
	profile_exit(profile_section_player_control_update);

	return false;
}

static void player_control_update_player(long player_index, real seconds_elapsed)
{
	player_datum *player = player_get(player_index);
	player_control *player_control = player_control_get(player->user_index);
	s_game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	gamepad_state const *gamepad = NULL;
	input_blob input;
	bool input_inhibited;

	player_control_get_controller_input(player->user_index, player->controller_index, seconds_elapsed, &gamepad, &input);

	if (TEST_FLAG(input.player_control_flags, _player_control_accept_bit) && cinematic_can_be_skipped())
	{
		main_skip_cinematic();
	}

	input_inhibited = director_inhibited_input(player->user_index);
	input_inhibited |= cheats_process_gamepad(player->user_index, gamepad);

	if (input_inhibited)
	{
		gamepad = NULL;
		clear_input_blob(&input);
	}

	if (player_control->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player_control->unit_index);
		long weapon_index = unit_inventory_get_weapon(player_control->unit_index, unit->unit.current_weapon_index);

		if (player_control->desired_weapon_index == NONE || unit_inventory_get_weapon(player_control->unit_index, player_control->desired_weapon_index) == NONE)
		{
			player_control->desired_weapon_index = unit->unit.desired_weapon_index;
		}

		if (TEST_FLAG(input.player_control_flags, _player_control_rotate_weapons_bit) || unit_inventory_get_weapon(player_control->unit_index, player_control->desired_weapon_index) == NONE || player_control->desired_weapon_index == NONE)
		{
			player_control->desired_weapon_index = unit_inventory_next_weapon(player_control->unit_index, player_control->desired_weapon_index, TEST_FLAG(input.player_control_flags, _player_control_rotate_weapons_bit));
			player_control->desired_zoom_level = NONE;
		}

		{
			short must_be_readied_weapon_index = unit_inventory_get_must_be_readied_weapon(player_control->unit_index);

			if (must_be_readied_weapon_index != NONE && player_control->desired_weapon_index != must_be_readied_weapon_index)
			{
				player_control->desired_weapon_index = must_be_readied_weapon_index;
				player_control->desired_zoom_level = NONE;
			}
		}

		if (player_control->desired_grenade_index == NONE || !unit_get_grenade_count(player_control->unit_index, player_control->desired_grenade_index))
		{
			player_control->desired_grenade_index = unit->unit.desired_grenade_index;
		}

		if (TEST_FLAG(input.player_control_flags, _player_control_rotate_grenades_bit) || !unit_get_grenade_count(player_control->unit_index, player_control->desired_grenade_index) || player_control->desired_grenade_index == NONE)
		{
			player_control->desired_grenade_index = unit_inventory_next_grenade(player_control->unit_index, player_control->desired_grenade_index, 1);
		}

		if (TEST_FLAG(input.player_control_flags, _player_control_zoom_bit) && player_control_camera_control_is_active() && weapon_index != NONE && !cinematic_in_progress())
		{
			player_control->desired_zoom_level = weapon_rotate_zoom_level(weapon_index, player_control->desired_zoom_level);
		}

		if (!director_inhibited_facing(player->user_index))
		{
			player_control_modify_desired_angles(player->user_index, input.facing_delta.yaw, input.facing_delta.pitch);
		}

		if (unit->object.parent_object_index == NONE)
		{
			bool autolevel_enabled = user_interface_controller_get_autolevel_enabled(player->controller_index);

			if (autolevel_enabled && fabs(player_control->throttle.i) > 0.5f && input.facing_delta.pitch < 0.0001f && player_control->magnetism_level < 0.0001f)
			{
				player_control->autolevel_ticks = (char)PIN(player_control->autolevel_ticks + 1, 0, 127);
				player_control->use_autolevel = player_control->autolevel_ticks > constants->minimum_autolevel_enabled_ticks;
			}
			else
			{
				player_control->autolevel_ticks = 0;
				player_control->use_autolevel = false;
			}
		}
		else
		{
			player_control->use_autolevel = false;
		}
	}

	player_control->control_flags = input.unit_control_flags;
	player_control->throttle = input.throttle;
	player_control->primary_trigger = input.primary_trigger;
	match_assert_valid_real(THIS_FILE, 810, player_control->primary_trigger);

	{
		player_action action;

		match_assert_valid_real(THIS_FILE, 819, player_control->desired_angles.pitch);
		match_assert_valid_real(THIS_FILE, 820, player_control->desired_angles.yaw);
		match_assert_valid_real(THIS_FILE, 821, player_control->primary_trigger);

		action.desired_facing_angles = player_control->desired_angles;
		action.control_flags = player_control->control_flags;
		action.desired_weapon_index = player_control->desired_weapon_index;
		action.desired_grenade_index = player_control->desired_grenade_index;
		action.desired_zoom_level = player_control->desired_zoom_level;
		action.throttle = player_control->throttle;
		action.primary_trigger = player_control->primary_trigger;

		match_assert(THIS_FILE, 831, player_action_valid(&action));
		update_client_queue(player->user_index, &action);
	}
}

static bool player_control_camera_control_is_active(void)
{
	bool active = true;

	active = active && !TEST_FLAG(player_control_globals->control_flags, _player_control_camera_off_bit);
	active = active && !game_time_get_paused();

	return active;
}

static void clear_input_blob(input_blob *input)
{
	csmemset(input, 0, sizeof(input_blob));
}

static void player_control_get_controller_input(long user_index, char controller_index, real seconds_elapsed, gamepad_state const **gamepad, input_blob *input)
{
	s_game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	player_control *player_control = player_control_get(user_index);
	game_input_state input_state;
	bool found_control_input = false;
	bool aim_is_instantaneous = false;

	csmemset(&input_state, 0, sizeof(input_state));
	clear_input_blob(input);

	if (input_has_gamepad(controller_index))
	{
		*gamepad = input_get_gamepad_state(controller_index);
		input_abstraction_get_input_state(controller_index, &input_state);
		aim_is_instantaneous = false;
		found_control_input = true;
	}
#ifndef _XBOX
	else if (controller_index == (char)g_simulated_controller_index)
	{
		mouse_state const *mouse = input_get_mouse_state();

		*gamepad = NULL;
		csmemset(&input_state, 0, sizeof(input_state));
		aim_is_instantaneous = true;

		if (mouse)
		{
			input_state.yaw = -(mouse->dx * k_mouse_yaw_scale);
			input_state.pitch = -(mouse->dy * k_mouse_pitch_scale);
		}

		input_state.forward_movement = (real)(input_key_is_down(_key_w) - input_key_is_down(_key_s));
		input_state.strafe = (real)(input_key_is_down(_key_a) - input_key_is_down(_key_d));
		input_state.button_frames[_button_jump] = input_key_ticks_down(_key_space);
		input_state.button_frames[_button_switch_grenade] = input_key_ticks_down(_key_c);
		input_state.button_frames[_button_action_reload] = input_key_ticks_down(_key_f);
		input_state.button_frames[_button_switch_weapon] = input_key_ticks_down(_key_r);
		input_state.button_frames[_button_melee_attack] = input_key_ticks_down(_key_v);
		input_state.button_frames[_button_flashlight] = input_key_ticks_down(_key_x);
		input_state.button_frames[_button_throw_grenade] = input_mouse_button_ticks_down(_mouse_button_right);
		input_state.button_frames[_button_fire] = input_mouse_button_ticks_down(_mouse_button_left);
		input_state.button_frames[_button_start] = input_key_ticks_down(_key_return);
		input_state.button_frames[_button_back] = input_key_ticks_down(_key_f6);
		input_state.button_frames[_button_crouch] = input_key_ticks_down(_key_control);
		input_state.button_frames[_button_scope_zoom] = MAX(input_key_ticks_down(_key_z), input_mouse_button_ticks_down(_mouse_button_middle));
		input_state.button_frames[_button_lean_left] = input_key_ticks_down(_key_q);
		input_state.button_frames[_button_lean_right] = input_key_ticks_down(_key_e);
		input_state.button_frames[_button_accept] = input_key_ticks_down(_key_a);
		input_state.button_frames[_button_cancel] = input_key_ticks_down(_key_b);
		found_control_input = true;
	}
#endif

	if (found_control_input)
	{
		byte button_frames[NUMBER_OF_CONTROL_BUTTONS] = { 0 };
		real yaw_rate = 0.0f;
		real pitch_rate = 0.0f;

		input_abstraction_get_player_look_rate(controller_index, &yaw_rate, &pitch_rate);

		if (player_control->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player_control->unit_index);

			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
				unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
				unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

				if (parent_seat->yaw_rate > 0.0f)
				{
					yaw_rate = DEGREES_TO_RADIANS(parent_seat->yaw_rate) * SECONDS_PER_TICK;
				}

				if (parent_seat->pitch_rate > 0.0f)
				{
					pitch_rate = DEGREES_TO_RADIANS(parent_seat->pitch_rate) * SECONDS_PER_TICK;
				}
			}
		}

		input->throttle.i = input_state.forward_movement;
		input->throttle.j = input_state.strafe;

		if (player_control_camera_control_is_active())
		{
			real_euler_angles2d angular_velocity;

			match_assert(THIS_FILE, 384, constants->look_function.count>1);

			if (aim_is_instantaneous)
			{
				angular_velocity.yaw = (yaw_rate / (DEGREES_TO_RADIANS(120.0f) * SECONDS_PER_TICK)) * input_state.yaw;
				angular_velocity.pitch = (pitch_rate / (DEGREES_TO_RADIANS(60.0f) * SECONDS_PER_TICK)) * input_state.pitch;
			}
			else
			{
				real scale;
				real yaw_fraction;
				real pitch_fraction;
				real abs_pitch = fabs(input_state.pitch);
				real abs_yaw = fabs(input_state.yaw);

				if (abs_pitch > 0.1f && abs_yaw > 0.1f)
				{
					if (abs_pitch > abs_yaw)
					{
						abs_yaw /= abs_pitch;
						abs_pitch = 1.0f;
					}
					else
					{
						abs_pitch /= abs_yaw;
						abs_yaw = 1.0f;
					}

					scale = sqrt(abs_pitch * abs_pitch + abs_yaw * abs_yaw);
				}
				else
				{
					scale = 1.0f;
				}

				yaw_fraction = PIN(scale * input_state.yaw, -1.0f, 1.0f);
				pitch_fraction = PIN(scale * input_state.pitch, -1.0f, 1.0f);

				angular_velocity.yaw = evaluate_piecewise_linear_function((short)constants->look_function.count, (real *)constants->look_function.address, yaw_fraction) * yaw_rate;
				angular_velocity.pitch = evaluate_piecewise_linear_function((short)constants->look_function.count, (real *)constants->look_function.address, pitch_fraction) * pitch_rate;

				match_assert(THIS_FILE, 428, constants->look_acceleration_time>0.0f);
				if (fabs(yaw_fraction) >= constants->look_pegging_threshold)
				{
					real acceleration_time_fraction = player_control->look_acceleration_time / constants->look_acceleration_time;

					angular_velocity.yaw *= (constants->look_acceleration_scale - 1.0f) * PIN(acceleration_time_fraction, 0.0f, 1.0f) + 1.0f;
					player_control->look_acceleration_time += seconds_elapsed;
				}
				else
				{
					player_control->look_acceleration_time = 0.0f;
				}
			}

			if (player_control->unit_index != NONE && player_control->desired_zoom_level != NONE)
			{
				real magnification = unit_get_zoom_magnification(player_control->unit_index, player_control->desired_zoom_level);
				real magnification_scale = 1.0f / magnification;

				angular_velocity.yaw *= magnification_scale;
				angular_velocity.pitch *= magnification_scale;
			}

			if (player_control->unit_index != NONE)
			{
				s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
				unit_datum *unit = unit_get(player_control->unit_index);
				real stun_multiplier = 1.0f - player_information->stun_turning_penalty * unit->unit.body_stun;

				angular_velocity.yaw *= stun_multiplier;
				angular_velocity.pitch *= stun_multiplier;
			}

			{
				s_aim_assist_result aim_assist;

				player_control->target_object_index = player_aim_assist(user_index, &player_control->autoaim_level, &player_control->magnetism_level, &aim_assist);

				if (player_magnetism_flag && player_control->magnetism_level > 0.0f
					&& (!TEST_FLAG(aim_assist.flags, _aim_assist_requires_player_input_bit) || fabs(angular_velocity.yaw) > 0.0001f || fabs(angular_velocity.pitch) > 0.0001f || fabs(input->throttle.i) > 0.0001f || fabs(input->throttle.j) > 0.0001f))
				{
					if (!TEST_FLAG(aim_assist.flags, _aim_assist_turn_to_target_bit))
					{
						real time_scale = game_time_get_speed();
						real friction_fraction = 1.0f - player_control->magnetism_level * PIN(constants->magnetism_friction, 0.0f, 1.0f);
						real adhesion_fraction = player_control->magnetism_level * PIN(constants->magnetism_adhesion, 0.0f, 1.0f);

						if (game_players_are_double_speed())
						{
							time_scale *= 0.5f;
						}

						aim_assist.target_angular_velocity.yaw *= time_scale;
						aim_assist.target_angular_velocity.pitch *= time_scale;
						aim_assist.target_angular_velocity.yaw = PIN(aim_assist.target_angular_velocity.yaw, -_pi / 30.0f, _pi / 30.0f);
						aim_assist.target_angular_velocity.pitch = PIN(aim_assist.target_angular_velocity.pitch, -_pi / 60.0f, _pi / 60.0f);
						angular_velocity.yaw = friction_fraction * angular_velocity.yaw + adhesion_fraction * aim_assist.target_angular_velocity.yaw;
						angular_velocity.pitch = friction_fraction * angular_velocity.pitch + adhesion_fraction * aim_assist.target_angular_velocity.pitch;
					}
					else
					{
						angular_velocity.yaw = aim_assist.target_angular_position.yaw * aim_assist.turn_fraction;
						angular_velocity.pitch = aim_assist.target_angular_position.pitch * aim_assist.turn_fraction;

						if (!aim_is_instantaneous)
						{
							angular_velocity.yaw /= seconds_elapsed * TICKS_PER_SECOND;
							angular_velocity.pitch /= seconds_elapsed * TICKS_PER_SECOND;
						}
					}
				}
			}

			if (aim_is_instantaneous)
			{
				input->facing_delta.yaw = angular_velocity.yaw;
				input->facing_delta.pitch = angular_velocity.pitch;
			}
			else
			{
				input->facing_delta.yaw = angular_velocity.yaw * (seconds_elapsed * TICKS_PER_SECOND);
				input->facing_delta.pitch = angular_velocity.pitch * (seconds_elapsed * TICKS_PER_SECOND);
			}
		}
		else
		{
			input->facing_delta.yaw = 0.0f;
			input->facing_delta.pitch = 0.0f;
		}

		{
			long button_index;
			word reset_buttons = player_control->inhibited_button_bit_vector & player_control->reset_button_when_released_bit_vector;

			if (reset_buttons)
			{
				for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
				{
					if (TEST_FLAG(reset_buttons, button_index) && !input_state.button_frames[button_index])
					{
						SET_FLAG(player_control->inhibited_button_bit_vector, button_index, false);
						SET_FLAG(player_control->reset_button_when_released_bit_vector, button_index, false);
					}
				}
			}

			for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
			{
				if (!TEST_FLAG(player_control->inhibited_button_bit_vector, button_index))
				{
					button_frames[button_index] = input_state.button_frames[button_index];
				}
			}
		}

		input->primary_trigger = button_frames[_button_fire] / 255.0f;
		SET_FLAG(input->unit_control_flags, _unit_control_weapon_primary_trigger_bit, button_frames[_button_fire]);
		SET_FLAG(input->unit_control_flags, _unit_control_throw_grenade_bit, button_frames[_button_throw_grenade]);
		SET_FLAG(input->unit_control_flags, _unit_control_weapon_secondary_trigger_bit, button_frames[_button_throw_grenade]);
		SET_FLAG(input->unit_control_flags, _unit_control_lean_left_bit, button_frames[_button_lean_left]);
		SET_FLAG(input->unit_control_flags, _unit_control_lean_right_bit, button_frames[_button_lean_right]);
		SET_FLAG(input->unit_control_flags, _unit_control_action_bit, button_frames[_button_action_reload]);
		SET_FLAG(input->unit_control_flags, _unit_control_swap_weapons_bit, button_frames[_button_action_reload] >= constants->minimum_weapon_swap_ticks);
		SET_FLAG(input->unit_control_flags, _unit_control_jump_bit, button_frames[_button_jump]);
		SET_FLAG(input->unit_control_flags, _unit_control_use_equipment_bit, button_frames[_button_melee_attack]);
		SET_FLAG(input->unit_control_flags, _unit_control_melee_attack_bit, button_frames[_button_melee_attack]);
		SET_FLAG(input->unit_control_flags, _unit_control_crouch_modifier_bit, button_frames[_button_crouch]);
		SET_FLAG(input->player_control_flags, _player_control_zoom_bit, button_frames[_button_scope_zoom] == 1);
		SET_FLAG(input->player_control_flags, _player_control_rotate_weapons_bit, button_frames[_button_switch_weapon] == 1);
		SET_FLAG(input->player_control_flags, _player_control_rotate_grenades_bit, button_frames[_button_switch_grenade] == 1);
		SET_FLAG(input->player_control_flags, _player_control_accept_bit, button_frames[_button_accept]);
		SET_FLAG(input->player_control_flags, _player_control_cancel_bit, button_frames[_button_cancel]);
	}

	player_control_action_test_input(&input_state, input);
	match_assert_valid_real(THIS_FILE, 680, input->primary_trigger);
}

real_euler_angles2d const *player_control_get_facing_angles(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);

	match_assert(THIS_FILE, 893, valid_euler_angles2d(&player_control->desired_angles));

	return &player_control->desired_angles;
}

void player_control_get_aiming_vector(long output_user_index, real_vector3d *aiming_vector)
{
	long player_index = player_index_from_user_index(output_user_index);

	player_build_aiming_vector_from_facing(player_index, player_control_get_facing_angles(output_user_index), aiming_vector);
}

long player_control_get_aiming_unit_index(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);

	return unit_get_aiming_unit_index(player_control->unit_index);
}

long player_control_get_target_object_index(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);
	object_datum *object = object_try_and_get(player_control->target_object_index);
	long object_index = object ? player_control->target_object_index : NONE;

	return object_index;
}

real player_control_get_field_of_view(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);
	real field_of_view = observer_default_field_of_view();

	if (player_control->unit_index != NONE)
	{
		unit_datum const *unit = unit_get(player_control->unit_index);
		unit_definition const *definition = unit_definition_get(unit->definition_index);
		long weapon_index = unit_inventory_get_weapon(player_control->unit_index, unit->unit.current_weapon_index);

		if (weapon_index != NONE)
		{
			field_of_view = weapon_get_field_of_view(weapon_index, definition->unit.camera_field_of_view, player_control->desired_zoom_level);
		}
		else
		{
			field_of_view = definition->unit.camera_field_of_view;
		}
	}

	return field_of_view;
}

void player_control_get_unit_camera_info(long output_user_index, unit_camera_info *camera_info)
{
	match_assert(THIS_FILE, 959, camera_info);

	camera_info->unit_camera = NULL;
	camera_info->unit_index = player_control_get(output_user_index)->unit_index;
	camera_info->seat_index = NONE;

	if (camera_info->unit_index != NONE)
	{
		unit_datum *unit = unit_get(camera_info->unit_index);

		unit_get_camera_position(camera_info->unit_index, &camera_info->unit_origin);
		if (unit->object.parent_object_index != NONE)
		{
			vehicle_datum *vehicle = vehicle_try_and_get(unit->object.parent_object_index);

			if (vehicle)
			{
				vehicle_definition *parent_unit_definition = vehicle_definition_get(vehicle->definition_index);
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

				camera_info->unit_index = unit->object.parent_object_index;
				camera_info->unit_camera = &seat->camera;
				camera_info->seat_index = unit->unit.parent_seat_index;
				unit = unit_get(camera_info->unit_index);
			}
		}

		if (camera_info->seat_index == NONE)
		{
			camera_info->unit_camera = &unit_definition_get(unit->definition_index)->unit.camera;
		}
	}
}

long player_control_get_unit_index(long user_index)
{
	return player_control_get(user_index)->unit_index;
}

void player_control_set_unit_index(long user_index, long unit_index)
{
	long old_unit_index = player_control_get_unit_index(user_index);

	match_assert(THIS_FILE, 1015, !game_is_networked());

	if (old_unit_index != NONE)
	{
		unit_datum *old_unit = unit_get(old_unit_index);

		old_unit->unit.player_index = NONE;
		unit_set_actively_controlled(old_unit_index, false);
	}

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		unit->unit.player_index = player_index_from_user_index(user_index);
		unit_set_actively_controlled(unit_index, true);
	}

	{
		long player_index = player_index_from_user_index(user_index);
		player_datum *player = player_get(player_index);

		player->unit_index = unit_index;
		player->dead_unit_index = NONE;
	}

	player_control_set_unit_index_direct(user_index, unit_index);
}

void player_control_set_unit_index_direct(long user_index, long unit_index)
{
	player_control *player_control = player_control_get(user_index);

	csmemset(player_control, 0, sizeof(*player_control));
	player_control->unit_index = unit_index;
	player_control->desired_weapon_index = NONE;
	player_control->desired_grenade_index = NONE;
	player_control->desired_zoom_level = NONE;
	player_control->use_autolevel = false;
	player_control->target_object_index = NONE;
	player_control->pitch_maximum = MAXIMUM_PLAYER_PITCH;
	player_control->pitch_minimum = -MAXIMUM_PLAYER_PITCH;
	player_control->inhibited_button_bit_vector = 0;
	player_control->reset_button_when_released_bit_vector = 0;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		euler_angles2d_from_vector3d(&player_control->desired_angles, &unit->unit.desired_facing_vector);
		if (player_control->desired_angles.yaw < 0.0f)
		{
			player_control->desired_angles.yaw += _pi * 2.0f;
		}

		player_control->desired_weapon_index = unit->unit.desired_weapon_index;
		player_control->desired_grenade_index = unit->unit.desired_grenade_index;
		player_control->desired_zoom_level = unit->unit.desired_zoom_level;
		valid_euler_angles2d(&player_control->desired_angles);
	}
}

long player_control_get_desired_weapon(long user_index, long unit_index)
{
	long weapon_index = NONE;
	player_control *player_control = player_control_get(user_index);

	if (player_control->unit_index == unit_index)
	{
		weapon_index = unit_inventory_get_weapon(unit_index, player_control->desired_weapon_index);
	}

	if (weapon_index == NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		weapon_index = unit_inventory_get_weapon(unit_index, unit->unit.current_weapon_index);
	}

	return weapon_index;
}

void player_control_set_desired_weapon(long user_index, short desired_weapon_index)
{
	if (user_index != NONE)
	{
		player_control *player_control = player_control_get(user_index);

		player_control->desired_weapon_index = desired_weapon_index;
	}
}

real player_control_get_autoaim_level(long user_index)
{
	return player_control_get(user_index)->autoaim_level;
}

void player_control_set_facing(long input_user_index, real_vector3d const *forward)
{
	player_control *player_control = player_control_get(input_user_index);

	euler_angles2d_from_vector3d(&player_control->desired_angles, forward);
	match_assert_valid_real(THIS_FILE, 1140, player_control->desired_angles.pitch);
	match_assert_valid_real(THIS_FILE, 1141, player_control->desired_angles.yaw);

	if (player_control->desired_angles.yaw < 0.0f)
	{
		player_control->desired_angles.yaw += _pi * 2.0f;
	}
}

void player_control_permanent_impulse(long input_user_index, real_euler_angles2d const *delta)
{
	match_assert(THIS_FILE, 1152, delta);
	player_control_modify_desired_angles(input_user_index, delta->yaw, delta->pitch);
}

static void player_control_modify_desired_angles(long user_index, real delta_yaw, real delta_pitch)
{
	player_control *player_control = player_control_get(user_index);
	s_game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	real pitch_minimum = -MAXIMUM_PLAYER_PITCH;
	real pitch_maximum = MAXIMUM_PLAYER_PITCH;
	unit_camera_info camera_info;
	real const limit_interpolation_rate = 1.0f / 512.0f;

	match_assert(THIS_FILE, 1198, valid_euler_angles2d(&player_control->desired_angles));

	player_control_get_unit_camera_info(user_index, &camera_info);
	player_control->desired_angles.yaw += delta_yaw;

	if (camera_info.seat_index != NONE)
	{
		unit_datum const *unit = unit_get(camera_info.unit_index);
		unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
		unit_seat const *seat_definition = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, camera_info.seat_index, unit_seat);

		if (seat_definition->yaw_minimum != 0.0f || seat_definition->yaw_maximum != 0.0f)
		{
			object_marker seat_marker;
			real_euler_angles2d seat_facing;
			real minimum;
			real maximum;
			real range;
			real maximum_error;
			real minimum_error;

			object_get_markers_by_name(camera_info.unit_index, seat_definition->marker_name.get_string(), &seat_marker, 1);
			euler_angles2d_from_vector3d(&seat_facing, &seat_marker.matrix.forward);
			minimum = (seat_facing.yaw + seat_definition->yaw_minimum);
			maximum = (seat_facing.yaw + seat_definition->yaw_maximum);
			range = signed_angular_difference(minimum, maximum);
			maximum_error = signed_angular_difference(player_control->desired_angles.yaw, maximum);
			minimum_error = signed_angular_difference(minimum, player_control->desired_angles.yaw);

			if (range < 0.0f)
			{
				range += _pi * 2.0f;
			}

			if ((maximum_error >= 0.0f && maximum_error < range) || (minimum_error >= 0.0f && minimum_error < range))
			{
			}
			else if (fabs(minimum_error) < fabs(maximum_error))
			{
				player_control->desired_angles.yaw = minimum;
			}
			else
			{
				player_control->desired_angles.yaw = maximum;
			}
		}
	}

	while (player_control->desired_angles.yaw < 0.0f)
	{
		player_control->desired_angles.yaw += _pi * 2.0f;
	}

	while (player_control->desired_angles.yaw > _pi * 2.0f)
	{
		player_control->desired_angles.yaw -= _pi * 2.0f;
	}

	if (camera_info.unit_camera)
	{
		unit_datum *unit = unit_get(camera_info.unit_index);
		real autolevel = camera_info.unit_camera->pitch_autolevel;

		if (camera_info.unit_camera->pitch_maximum != 0.0f || camera_info.unit_camera->pitch_minimum != 0.0f)
		{
			pitch_minimum = camera_info.unit_camera->pitch_minimum;
			pitch_maximum = camera_info.unit_camera->pitch_maximum;

			if (camera_info.seat_index != NONE && unit->object.up.k > 0.2f)
			{
				real_euler_angles2d facing_angle;
				real_vector3d facing;
				real tilt;

				facing_angle.yaw = player_control->desired_angles.yaw;
				facing_angle.pitch = 0.0f;
				vector3d_from_euler_angles2d(&facing, &facing_angle);
				tilt = _pi / 2.0f - angle_between_vectors3d(&facing, &unit->object.up);
				pitch_minimum -= tilt;
				pitch_maximum -= tilt;
				autolevel -= tilt;
			}

			pitch_minimum = PIN(pitch_minimum, -MAXIMUM_PLAYER_PITCH, MAXIMUM_PLAYER_PITCH);
			pitch_maximum = PIN(pitch_maximum, -MAXIMUM_PLAYER_PITCH, MAXIMUM_PLAYER_PITCH);
		}

		if (autolevel != 0.0f || player_control->use_autolevel)
		{
			real const one_over_quarter_circle = 2.0f / _pi;
			real pitch_error = fabs(player_control->desired_angles.pitch - autolevel) * one_over_quarter_circle;

			match_assert_valid_real(THIS_FILE, 1292, player_control->desired_angles.pitch);

			if (autolevel != 0.0f)
			{
				real const autolevel_factor = 0.08f;

				interpolate_scalar(&player_control->desired_angles.pitch, autolevel, pitch_error * autolevel_factor * magnitude3d(&unit->object.translational_velocity));
			}
			else
			{
				interpolate_scalar(&player_control->desired_angles.pitch, autolevel, pitch_error * constants->look_autolevel_scale * magnitude3d(&unit->object.translational_velocity));
			}

			match_assert_valid_real(THIS_FILE, 1303, player_control->desired_angles.pitch);
		}
	}

	interpolate_scalar(&player_control->pitch_minimum, pitch_minimum, _pi * 2.0f * limit_interpolation_rate);
	interpolate_scalar(&player_control->pitch_maximum, pitch_maximum, _pi * 2.0f * limit_interpolation_rate);
	player_control->desired_angles.pitch += delta_pitch;
	player_control->desired_angles.pitch = PIN(player_control->desired_angles.pitch, player_control->pitch_minimum, player_control->pitch_maximum);
}

void player_control_unzoom_all(void)
{
	for (long input_user_index = 0; input_user_index < k_number_of_users; input_user_index++)
	{
		player_control_unzoom(input_user_index);
	}
}

void player_control_unzoom(long input_user_index)
{
	if (input_user_index != NONE)
	{
		player_control *player_control = player_control_get(input_user_index);

		player_control->desired_zoom_level = NONE;
	}
}

short player_control_get_zoom_level(long output_user_index)
{
	short zoom_level = NONE;

	if (output_user_index != NONE)
	{
		player_control *player_control = player_control_get(output_user_index);

		zoom_level = player_control->desired_zoom_level;
	}

	return zoom_level;
}

void player_control_action_test_reset(void)
{
	player_control_globals->action_test_flags = 0;
	player_control_globals->testing_for_action_flags = 0;
}

bool player_control_action_test_accept(void)
{
	SET_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_accept_bit, true);
	SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit, true);

	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_accept_bit);
}

bool player_control_action_test_cancel(void)
{
	SET_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_cancel_bit, true);
	SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_cancel_bit, true);

	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_cancel_bit);
}

bool player_control_action_test_action(void)
{
	SET_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_action_bit, true);
	SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_action_bit, true);

	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_action_bit);
}

bool player_control_action_test_jump(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_jump_bit);
}

bool player_control_action_test_primary_trigger(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_primary_trigger_bit);
}

bool player_control_action_test_grenade_trigger(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_grenade_trigger_bit);
}

bool player_control_action_test_zoom(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_zoom_bit);
}

bool player_control_action_test_rotate_weapons(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_rotate_weapons_bit);
}

bool player_control_action_test_rotate_grenades(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_rotate_grenades_bit);
}

bool player_control_action_test_move_relative_all_directions(void)
{
	return !(~player_control_globals->action_test_flags & (FLAG(_player_control_action_test_move_forward_bit) | FLAG(_player_control_action_test_move_backward_bit) | FLAG(_player_control_action_test_move_right_bit) | FLAG(_player_control_action_test_move_left_bit)));
}

bool player_control_action_test_look_relative_all_directions(void)
{
	return !(~player_control_globals->action_test_flags & (FLAG(_player_control_action_test_look_positive_pitch_bit) | FLAG(_player_control_action_test_look_negative_pitch_bit) | FLAG(_player_control_action_test_look_positive_yaw_bit) | FLAG(_player_control_action_test_look_negative_yaw_bit)));
}

bool player_control_action_test_look_relative_left(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_positive_yaw_bit);
}

bool player_control_action_test_look_relative_right(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_negative_yaw_bit);
}

bool player_control_action_test_look_relative_up(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_positive_pitch_bit);
}

bool player_control_action_test_look_relative_down(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_negative_pitch_bit);
}

bool player_control_action_test_start(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_start_bit);
}

bool player_control_action_test_back(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_back_bit);
}

static void player_control_action_test_input(game_input_state *input_state, input_blob *input)
{
	if (TEST_FLAG(input->unit_control_flags, _unit_control_action_bit))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_action_bit, true);
	}

	if (TEST_FLAG(input->unit_control_flags, _unit_control_jump_bit))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_jump_bit, true);
	}

	if (TEST_FLAG(input->unit_control_flags, _unit_control_throw_grenade_bit))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_grenade_trigger_bit, true);
	}

	if (TEST_FLAG(input->player_control_flags, _player_control_accept_bit))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_accept_bit, true);
	}

	if (TEST_FLAG(input->player_control_flags, _player_control_cancel_bit))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_cancel_bit, true);
	}

	if (TEST_FLAG(input->player_control_flags, _player_control_zoom_bit))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_zoom_bit, true);
	}

	if (TEST_FLAG(input->player_control_flags, _player_control_rotate_weapons_bit))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_rotate_weapons_bit, true);
	}

	if (TEST_FLAG(input->player_control_flags, _player_control_rotate_grenades_bit))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_rotate_grenades_bit, true);
	}

	if (input->primary_trigger > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_primary_trigger_bit, true);
	}

	if (input_state->button_frames[_button_start] > 0)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_start_bit, true);
	}

	if (input_state->button_frames[_button_back] > 0)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_back_bit, true);
	}

	if (input->facing_delta.pitch > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_positive_pitch_bit, true);
	}
	else if (input->facing_delta.pitch < 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_negative_pitch_bit, true);
	}

	if (input->facing_delta.yaw > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_positive_yaw_bit, true);
	}
	else if (input->facing_delta.yaw < 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_negative_yaw_bit, true);
	}

	if (input->throttle.i > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_move_forward_bit, true);
	}
	else if (input->throttle.i < 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_move_backward_bit, true);
	}

	if (input->throttle.j > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_move_right_bit, true);
	}
	else if (input->throttle.j < 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_move_left_bit, true);
	}

	if (TEST_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_action_bit))
	{
		SET_FLAG(input->unit_control_flags, _unit_control_action_bit, false);
	}
	else if (TEST_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_action_bit))
	{
		SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_action_bit, TEST_FLAG(input->unit_control_flags, _unit_control_action_bit));
		SET_FLAG(input->unit_control_flags, _unit_control_action_bit, false);
	}

	if (TEST_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_accept_bit))
	{
		SET_FLAG(input->player_control_flags, _player_control_accept_bit, false);
	}
	else if (TEST_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit))
	{
		SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit, TEST_FLAG(input->player_control_flags, _player_control_accept_bit));
		SET_FLAG(input->player_control_flags, _player_control_accept_bit, false);
	}

	if (TEST_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_cancel_bit))
	{
		SET_FLAG(input->player_control_flags, _player_control_cancel_bit, false);
	}
	else if (TEST_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_cancel_bit))
	{
		SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_cancel_bit, TEST_FLAG(input->player_control_flags, _player_control_cancel_bit));
		SET_FLAG(input->player_control_flags, _player_control_cancel_bit, false);
	}
}
