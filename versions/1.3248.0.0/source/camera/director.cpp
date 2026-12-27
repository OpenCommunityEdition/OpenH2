#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memcpy
#undef memset
#include "architect/architect_directories.h"
#include "cache/cache_files.h"
#include "camera/camera_scripting.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "camera/first_person_camera.h"
#include "camera/flying_camera.h"
#include "camera/following_camera.h"
#include "camera/observer.h"
#include "camera/orbiting_camera.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_cached_unit_data.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stdio.h>

extern "C" int fscanf_s(FILE *, const char *, ...);

struct s_shell_launch_parameters
{
	byte flags;
	byte flags_high;
};

s_shell_launch_parameters const *shell_get_launch_parameters(void);
bool shell_has_external_host(void);
void *shell_get_game_engine(void);
bool input_host_is_using_gamepad(e_controller_index controller_index);

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\camera\\director.cpp"

enum e_director_camera
{
	_camera_following = 0,
	_camera_orbiting,
	_camera_flying,
	_camera_editor,
	_camera_first_person,
	k_number_of_director_cameras
};

enum e_director_variable
{
	_variable_height = 0,
	_variable_roll,
	_variable_forward,
	_variable_right,
	k_number_of_director_variables
};

enum
{
	k_number_of_director_game_camera_modes = 3,
	k_number_of_director_script_camera_record_camera_modes = 4
};

static real const friction = 5.0f;
static real const acceleration_scale = 25.0f;

static short const director_game_camera_modes[k_number_of_director_game_camera_modes] =
{
	_camera_first_person,
	_camera_flying,
	_camera_following
};

static short const director_script_camera_record_camera_modes[k_number_of_director_script_camera_record_camera_modes] =
{
	_camera_first_person,
	_camera_flying,
	_camera_following,
	_camera_orbiting
};

#define k_camera_filename_format "%s%s_%s.txt"

/* ---------- types */

struct s_director_variable_definition
{
	e_camera_control_flags negative_bit;
	e_camera_control_flags positive_bit;
	e_camera_control_flags reset_bit;
	real scale;
	real initial_value;
	real minimum;
	real maximum;
	bool has_hyper_scale;
};

struct s_director_variable_instance
{
	real value;
	real velocity;
	real delta;
};

/* camera_data starts with the structure of the camera that camera_proc belongs to */
struct s_director
{
	bool initialized;
	short camera_mode_index;
	real camera_change_pause;
	long camera_rotate_msec;
	camera_update_proc camera_proc;
	byte camera_data[k_director_camera_data_size];
	long bored_time;
	bool bored;
	bool inhibited_facing;
	bool inhibited_input;
	short seat_state;
	s_observer_command command;
	bool debug_controls;
	real debug_input_scale;
	s_director_variable_instance debug_variables[k_number_of_director_variables];
};

static_assert(sizeof(s_director) == 0x150);

struct s_director_globals
{
	real dtime;
	e_director_mode game_mode;
	bool initialize_camera;
	s_director directors[k_number_of_users];
};

enum
{
	_third_person_weapon = 4
};

/* ---------- prototypes */

bool weapon_uses_third_person_camera(long weapon_index);

s_director *director_get(long user_index);
static void director_restore_camera(void);
static void director_choose_camera(long user_index, bool initialize, bool key);
void director_set_flying_camera_direct(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view);
static void director_choose_game_perspective(long user_index, bool force);
void director_choose_camera_game(long user_index, bool initialize, bool key);
static void director_rotate_cameras(long user_index, short const *cameras, short camera_count);
static void director_choose_camera_editor(long user_index, bool initialize, bool key);
static void director_choose_camera_script_camera_record(long user_index, bool initialize, bool key);
void director_set_camera(long user_index, camera_update_proc camera_proc, bool interpolate);
bool director_update_controls(long user_index, e_controller_index controller_index, s_camera_control *controls, real dt);
static void director_initialize_variables(long user_index);

/* ---------- globals */

bool *director_camera_scripted = NULL;
static s_director_globals persisted_director_globals = { 0 };
static s_director_globals director_globals = { 0 };
static s_flying_camera debug_flying_camera = { 0 };
s_observer_result g_debug_camera_director_observer = { 0 };
bool debug_camera_director = false;
bool g_director_persist_camera = false;
bool director_camera_switch_fast = false;

static char const *director_camera_mode_names[k_number_of_director_cameras] =
{
	"following",
	"orbiting",
	"flying",
	"editor",
	"first person"
};

char const *k_camera_save_filename = "camera";
char const *k_xsync_camera_save_filename = "xsync_camera";

static s_director_variable_definition const variables[k_number_of_director_variables] =
{
	{ _camera_control_down_bit, _camera_control_up_bit, (e_camera_control_flags)NONE, 0.15f, 0.0f, k_real_min, k_real_max, true },
	{ _camera_control_roll_left_bit, _camera_control_roll_right_bit, (e_camera_control_flags)NONE, 0.075f, 0.0f, k_real_min, k_real_max, false },
	{ _camera_control_reverse_bit, _camera_control_forward_bit, (e_camera_control_flags)NONE, 0.075f, 0.0f, k_real_min, k_real_max, true },
	{ _camera_control_right_bit, _camera_control_left_bit, (e_camera_control_flags)NONE, 0.075f, 0.0f, k_real_min, k_real_max, true }
};

/* ---------- code */

void director_initialize(void)
{
	memset(&director_globals, 0, sizeof(director_globals));

	director_camera_scripted = (bool *)game_state_malloc("director scripting", NULL, sizeof(bool));
	*director_camera_scripted = false;

	scripted_camera_initialize();
}

void director_initialize_for_saved_game(long game_state_proc_flags)
{
	director_initialize_for_new_map();
	director_script_camera(*director_camera_scripted);
}

void director_initialize_for_new_map(void)
{
	memset(&director_globals, 0, sizeof(director_globals));

	if (g_director_persist_camera)
	{
		director_restore_camera();
	}

	if (game_in_editor())
	{
		director_globals.game_mode = _director_mode_editor;
	}
	else
	{
		director_globals.game_mode = _director_mode_game;
	}

	director_globals.initialize_camera = false;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		s_director *director = director_get(user_index);

		if (!director->initialized)
		{
			director->bored = false;
			director->bored_time = 0;
			director->camera_change_pause = 0.0f;
			director_choose_camera(user_index, true, false);
			director_initialize_variables(user_index);
			director->initialized = true;
		}
	}

	scripted_camera_initialize_for_new_map();
}

s_director *director_get(long user_index)
{
	match_assert(THIS_FILE, 215, user_index>=0 && user_index<k_number_of_users);

	return &director_globals.directors[user_index];
}

static void director_restore_camera(void)
{
	director_globals = persisted_director_globals;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		s_director *director = director_get(user_index);

		if (director->camera_proc != flying_camera_update)
		{
			director->initialized = false;
			observer_obsolete_position(user_index);
			director_set_camera(user_index, NULL, false);
		}
	}

	memset(&persisted_director_globals, 0, sizeof(persisted_director_globals));
	g_director_persist_camera = false;
}

void director_dispose_from_old_map(void)
{
	if (g_director_persist_camera)
	{
		persisted_director_globals = director_globals;
	}

	memset(&director_globals, 0, sizeof(director_globals));
	*director_camera_scripted = false;
}

void director_dispose(void)
{
}

void director_game_tick(void)
{
	scripted_camera_game_tick();
}

void director_inhibit_facing(long user_index)
{
	s_director *director = director_get(user_index);

	director->inhibited_facing = true;
}

void director_inhibit_input(long user_index)
{
	s_director *director = director_get(user_index);

	director->inhibited_input = true;
}

bool director_inhibited_facing(long user_index)
{
	s_director *director = director_get(user_index);

	return director->inhibited_facing;
}

bool director_inhibited_input(long user_index)
{
	s_director *director = director_get(user_index);

	return director->inhibited_input;
}

void director_update(real dt)
{
	collision_log_begin_period(_collision_period_camera);

	director_globals.dtime = dt;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			long player_index = player_index_from_user_index(user_index);
			player_datum *player = player_get(player_index);
			s_director *director = director_get(user_index);
			s_observer_command command;
			s_camera_control controls;
			bool key;

			director->inhibited_facing = false;
			director->inhibited_input = false;

			key = director_update_controls(user_index, player->controller_index, &controls, dt);
			director_choose_camera(user_index, director_globals.initialize_camera, key);
			director_globals.initialize_camera = false;

			memset(&command, 0, sizeof(command));

			if (user_index == players_first_active_user() && debug_camera_director && controls.active)
			{
				s_observer_command debug_command;

				flying_camera_update(&debug_flying_camera, &controls, &debug_command);
				observer_build_result_from_point_and_vectors(&g_debug_camera_director_observer, &debug_command.focus_position, &debug_command.forward, &debug_command.up);
				memset(&controls, 0, sizeof(controls));
			}

			if (director->camera_proc && (director->camera_proc != scripted_camera_update || user_index == players_first_active_user()))
			{
				director->camera_proc(director->camera_data, &controls, &command);
			}

			if (TEST_FLAG(command.flags, _observer_command_valid_bit))
			{
				if (director->camera_change_pause != 0.0f)
				{
					if (director->camera_change_pause < 0.2f && director->camera_proc == first_person_camera_update)
					{
						director->camera_change_pause = 0.0f;
						command.position_timer = 0.0f;
						command.position_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
						command.distance_timer = 0.0f;
						command.distance_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
					}
					else
					{
						command.timer = MAX(command.timer, director->camera_change_pause);
					}

					director->camera_change_pause = MAX(0.0f, director->camera_change_pause - dt);
				}

				director->command = command;
			}
			else
			{
				SET_FLAG(director->command.flags, _observer_command_valid_bit, false);
			}

			observer_set_camera(user_index, &director->command);
		}
	}

	collision_log_end_period();
}

void director_reset_user_game_camera(long user_index)
{
	match_assert(THIS_FILE, 493, user_index != NONE);

	if (director_globals.game_mode == _director_mode_game)
	{
		s_director *director = director_get(user_index);

		director->seat_state = _not_in_seat;
		director_choose_camera_game(user_index, true, false);
	}
}

void director_debug_camera(bool enable)
{
	if (enable)
	{
		s_director *director = director_get(players_first_active_user());

		flying_camera_new_from_point_and_vector(&debug_flying_camera, &director->command.focus_position, &director->command.forward);

		s_camera_control controls = { 0 };
		s_observer_command debug_command;

		flying_camera_update(&debug_flying_camera, &controls, &debug_command);
		observer_build_result_from_point_and_vectors(&g_debug_camera_director_observer, &debug_command.focus_position, &debug_command.forward, &debug_command.up);
	}

	debug_camera_director = enable;
	g_debug_observer_render = enable;
}

s_observer_result const *director_get_debug_camera_observer(void)
{
	return debug_camera_director ? &g_debug_camera_director_observer : NULL;
}

void director_set_mode(e_director_mode mode)
{
	match_assert(THIS_FILE, 539, mode>=0 && mode<k_director_game_modes_count);

	if (director_globals.game_mode != mode)
	{
		director_globals.game_mode = mode;
		director_globals.initialize_camera = true;
	}
}

e_director_mode director_get_mode(void)
{
	return director_globals.game_mode;
}

static void director_choose_camera(long user_index, bool initialize, bool key)
{
	switch (director_globals.game_mode)
	{
		case _director_mode_game:
		case _director_mode_netgame:
			director_choose_camera_game(user_index, initialize, key);
			break;

		case _director_mode_editor:
			director_choose_camera_editor(user_index, initialize, key);
			break;

		case _director_mode_script_camera_record:
			director_choose_camera_script_camera_record(user_index, initialize, key);
			break;
	}
}

void director_set_flying_camera_direct(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view)
{
	if (game_in_editor())
	{
		real_matrix4x3 matrix;
		real_euler_angles3d angles;

		matrix4x3_rotation_from_vectors(&matrix, forward, up);
		matrix4x3_rotation_to_angles(&matrix, &angles);
		editor_camera_set_position_and_roll(position, &angles);
	}
	else
	{
		s_director *director = director_get(0);
		s_flying_camera *camera = (s_flying_camera *)director->camera_data;
		real_vector3d default_up;
		real_vector3d cross;

		flying_camera_new_from_point_and_vector(camera, position, forward);
		generate_up_vector3d(forward, &default_up);
		camera->roll = angle_between_vectors3d(up, &default_up);
		cross_product3d(up, &default_up, &cross);
		if (dot_product3d(&cross, forward) > 0.0f)
		{
			camera->roll = -camera->roll;
		}
		camera->field_of_view = field_of_view;

		director_set_camera(0, flying_camera_update, false);
		director->camera_mode_index = 1;
	}
}

void director_synchronize_with_remote_camera(s_observer_result const *remote_camera)
{
	match_assert(THIS_FILE, 791, remote_camera);

	director_set_flying_camera_direct(&remote_camera->position, &remote_camera->forward, &remote_camera->up, remote_camera->horizontal_field_of_view);
}

e_director_perspective director_get_perspective(long user_index)
{
	s_director *director = director_get(user_index);
	e_director_perspective perspective = _director_perspective_neutral;

	if (director->camera_proc == first_person_camera_update)
	{
		if (director->camera_change_pause == 0.0f)
		{
			perspective = _director_perspective_first_person;
		}
	}
	else if (director->camera_proc == following_camera_update)
	{
		perspective = _director_perspective_third_person;
	}
	else if (director->camera_proc == scripted_camera_update || (director->camera_proc == editor_camera_update && editor_camera_get_scripted()))
	{
		perspective = _director_perspective_scripted;
	}

	return perspective;
}

e_director_perspective director_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward)
{
	short seat_state;
	e_director_perspective perspective = director_desired_perspective(unit_index, &seat_state);
	unit_datum *unit = unit_get(unit_index);

	if (unit->unit.flags.test(_unit_exact_facing_bit))
	{
		s_cached_unit_data *cached_unit_data = player_get_cached_unit_data(unit->unit.player_index);

		match_assert(THIS_FILE, 883, cached_unit_data->valid);

		*position = cached_unit_data->camera_position;
		*forward = cached_unit_data->camera_forward;
		return perspective;
	}

	if (perspective == _director_perspective_first_person)
	{
		first_person_camera_deterministic(unit_index, position, forward);
	}
	else
	{
		following_camera_deterministic(unit_index, position, forward);
	}

	return perspective;
}

e_director_perspective director_desired_perspective(long unit_index, short *seat_state)
{
	e_director_perspective perspective = _director_perspective_first_person;
	unit_datum *unit = unit_try_and_get(unit_index);

	*seat_state = _not_in_seat;
	if (unit)
	{
		if (unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);
			string_id animation_state = unit_animation_get_state(unit_index);
			bool third_person_on_enter = false;

			if (TEST_FLAG(_object_mask_unit, parent_object->object.object_identifier.get_type()))
			{
				unit_datum *parent_unit = (unit_datum *)parent_object;
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&_assert_return(unit_definition_get(parent_unit->definition_index), "((struct unit_definition *)tag_get((UNIT_DEFINITION_TAG), ((parent_unit->definition_index))))", THIS_FILE, 924)->unit.seats, unit->unit.parent_seat_index, unit_seat);

				third_person_on_enter = seat->flags.test(_unit_seat_third_person_on_enter_bit);
				if (seat->flags.test(_unit_seat_third_person_camera_bit))
				{
					perspective = _director_perspective_third_person;
				}
			}

			if (third_person_on_enter && unit_is_in_entering_state(unit_index))
			{
				*seat_state = _entering_seat;
			}
			else if (third_person_on_enter && animation_state == _string_id_exit)
			{
				*seat_state = _exiting_seat;
			}
			else
			{
				*seat_state = _seat_idle;
			}
		}

		long weapon_index = unit_get_current_primary_weapon(unit_index);
		if (weapon_index != NONE && weapon_uses_third_person_camera(weapon_index))
		{
			*seat_state = _third_person_weapon;
		}
	}

	if (*seat_state == _entering_seat || *seat_state == _exiting_seat || *seat_state == _third_person_weapon)
	{
		perspective = _director_perspective_third_person;
	}

	return perspective;
}

void director_script_camera(bool enabled)
{
	*director_camera_scripted = enabled;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (enabled)
		{
			director_set_camera(user_index, scripted_camera_update, false);
		}
		else
		{
			director_choose_game_perspective(user_index, true);
		}

		scripted_camera_enable(enabled);
	}
}

static void director_choose_game_perspective(long user_index, bool force)
{
	s_director *director = director_get(user_index);
	long unit_index = player_get_unit_index_from_user_index(user_index);
	short seat_state;
	e_director_perspective desired_perspective = director_desired_perspective(unit_index, &seat_state);

	if (force || director->seat_state != seat_state)
	{
		if (desired_perspective == _director_perspective_third_person)
		{
			if (force || director->camera_proc == first_person_camera_update)
			{
				following_camera_new((s_following_camera *)director->camera_data);
				director_set_camera(user_index, following_camera_update, !force);
			}
		}
		else if (force || director->camera_proc == following_camera_update)
		{
			first_person_camera_new((s_first_person_camera *)director->camera_data);
			director_set_camera(user_index, first_person_camera_update, !force);
		}

		director->seat_state = seat_state;
	}
}

void director_set_quick_death_camera(long unit_index)
{
	long user_index = user_index_from_unit_index(unit_index);

	if (user_index != NONE)
	{
		s_director *director = director_get(user_index);

		dead_camera_new_fast_switch((s_dead_camera *)director->camera_data, user_index);
		director_set_camera(user_index, dead_camera_update, true);
	}
}

void director_choose_camera_game(long user_index, bool initialize, bool key)
{
	s_director *director = director_get(user_index);

	if (initialize)
	{
		first_person_camera_new((s_first_person_camera *)director->camera_data);
		director_set_camera(user_index, first_person_camera_update, false);
	}
	else
	{
		long player_index = player_index_from_user_index(user_index);
		player_datum *player = player_get(player_index);
		bool player_is_dead = player->unit_index == NONE;

		if (game_is_multiplayer())
		{
			/* a player without a unit is always dead */
		}
		else
		{
			player_is_dead = player_is_dead && !TEST_FLAG(player->flags, _player_initial_spawn_bit);
		}

		if (key)
		{
			director_rotate_cameras(user_index, director_game_camera_modes, NUMBEROF(director_game_camera_modes));
		}

		if (!*director_camera_scripted && game_time_get_speed() > 0.0f)
		{
			director_choose_game_perspective(user_index, initialize);
			if (player_is_dead)
			{
				if (director->camera_proc != dead_camera_update)
				{
					dead_camera_new((s_dead_camera *)director->camera_data, user_index, NONE);
					director_set_camera(user_index, dead_camera_update, true);
				}
			}
			else if (director->camera_proc == dead_camera_update)
			{
				director_choose_game_perspective(user_index, true);
			}
		}
	}
}

static void director_rotate_cameras(long user_index, short const *cameras, short camera_count)
{
	s_director *director = director_get(user_index);

	director->camera_mode_index = (director->camera_mode_index + 1) % camera_count;
	switch (cameras[director->camera_mode_index])
	{
		case _camera_following:
			following_camera_new((s_following_camera *)director->camera_data);
			director_set_camera(user_index, following_camera_update, true);
			break;

		case _camera_orbiting:
			orbiting_camera_new((s_orbiting_camera *)director->camera_data, director->command.focus_distance, &director->command.forward);
			director_set_camera(user_index, orbiting_camera_update, true);
			break;

		case _camera_flying:
			flying_camera_new_from_point_and_vector((s_flying_camera *)director->camera_data, &director->command.focus_position, &director->command.forward);
			director_set_camera(user_index, flying_camera_update, true);
			break;

		case _camera_editor:
			break;

		case _camera_first_person:
			first_person_camera_new((s_first_person_camera *)director->camera_data);
			director_set_camera(user_index, first_person_camera_update, true);
			break;

		default:
			match_halt(THIS_FILE, 830);
			break;
	}

	console_printf("%s camera", director_camera_mode_names[cameras[director->camera_mode_index]]);
}

bool director_in_dead_cam(long user_index)
{
	s_director *director = director_get(user_index);

	return director->camera_proc == dead_camera_update;
}

bool director_in_scripted_camera(void)
{
	return *director_camera_scripted;
}

long director_get_deterministic_scripted_camera_cluster_index(void)
{
	return director_in_scripted_camera() ? scripted_camera_get_deterministic_cluster_index() : NONE;
}

static void director_choose_camera_editor(long user_index, bool initialize, bool key)
{
	s_director *director = director_get(user_index);

	if (initialize || director->camera_proc != editor_camera_update)
	{
		editor_camera_new((s_flying_camera *)director->camera_data, user_index);
		director_set_camera(user_index, editor_camera_update, false);
	}
}

static void director_choose_camera_script_camera_record(long user_index, bool initialize, bool key)
{
	if (initialize)
	{
		s_director *director = director_get(user_index);

		first_person_camera_new((s_first_person_camera *)director->camera_data);
		director_set_camera(user_index, first_person_camera_update, false);
	}
	else if (key)
	{
		director_rotate_cameras(user_index, director_script_camera_record_camera_modes, NUMBEROF(director_script_camera_record_camera_modes));
	}
}

void director_set_camera(long user_index, camera_update_proc camera_proc, bool interpolate)
{
	real change_pause = 1.0f;
	s_director *director = director_get(user_index);

	director->camera_proc = camera_proc;
	director->debug_input_scale = 1.0f;
	director->debug_controls = false;

	if (interpolate && global_scenario_try_and_get())
	{
		s_game_globals_camera *camera_globals = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->camera, 0, s_game_globals_camera);

		match_assert(THIS_FILE, 1176, camera_globals);

		if (camera_proc == following_camera_update)
		{
			change_pause = camera_globals->following_camera_change_pause;
		}
		else if (camera_proc == first_person_camera_update)
		{
			change_pause = camera_globals->first_person_change_pause;
		}
		else
		{
			change_pause = camera_globals->default_change_pause;
		}

		if (change_pause != 0.0f)
		{
			director->camera_change_pause = change_pause;
		}
	}
}

static void director_initialize_variables(long user_index)
{
	s_director *director = director_get(user_index);
	short variable_index;

	for (variable_index = 0; variable_index < k_number_of_director_variables; variable_index++)
	{
		director->debug_variables[variable_index].value = variables[variable_index].initial_value;
		director->debug_variables[variable_index].delta = 0.0f;
		director->debug_variables[variable_index].velocity = 0.0f;
	}
}

void director_notify_map_reset(void)
{
	g_director_persist_camera = true;
}

bool director_get_flying_camera_direct(real_point3d *position, real_vector3d *forward, real_vector3d *up, real *field_of_view)
{
	bool success = false;
	s_observer_result const *observer = observer_try_and_get_camera(0);

	if (observer)
	{
		*position = observer->position;
		*forward = observer->forward;
		*up = observer->up;
		*field_of_view = observer->horizontal_field_of_view;
		success = true;
	}

	return success;
}

void director_save_camera_named(char const *name)
{
	if (global_scenario_try_and_get())
	{
		c_report_directory directory;
		char filename[256];
		FILE *camera_file;

		csnzprintf(filename, sizeof(filename), k_camera_filename_format, directory.get_path(), name, scenario_get_name());
		fopen_s(&camera_file, filename, "w");

		if (camera_file)
		{
			long user_index = 0;
			s_observer_result const *observer = NULL;

			while (!observer && user_index < k_number_of_users)
			{
				observer = observer_try_and_get_camera(user_index++);
			}

			if (observer)
			{
				fprintf(camera_file, "%f %f %f\n", observer->position.x, observer->position.y, observer->position.z);
				fprintf(camera_file, "%f %f %f\n", observer->forward.i, observer->forward.j, observer->forward.k);
				fprintf(camera_file, "%f %f %f\n", observer->up.i, observer->up.j, observer->up.k);
				fprintf(camera_file, "%f\n", observer->horizontal_field_of_view);
				console_printf("%s written successfully", filename);
			}

			fclose(camera_file);
		}
	}
}

void director_save_camera(void)
{
	director_save_camera_named(k_camera_save_filename);
}

void director_load_camera_named(char const *name)
{
	if (global_scenario_try_and_get())
	{
		c_report_directory directory;
		char filename[256];
		s_file_reference reference;

		csnzprintf(filename, sizeof(filename), k_camera_filename_format, directory.get_path(), name, scenario_get_name());
		file_reference_create_from_path(&reference, filename, false);
		if (file_exists(&reference))
		{
			FILE *camera_file = NULL;

			fopen_s(&camera_file, filename, "r");
			if (camera_file)
			{
				real_point3d position;
				real_vector3d forward;
				real_vector3d up;
				real field_of_view;

				fscanf_s(camera_file, "%f %f %f\n", &position.x, &position.y, &position.z);
				fscanf_s(camera_file, "%f %f %f\n", &forward.i, &forward.j, &forward.k);
				fscanf_s(camera_file, "%f %f %f\n", &up.i, &up.j, &up.k);
				fscanf_s(camera_file, "%f\n", &field_of_view);
				fclose(camera_file);

				if (valid_real_point3d(&position) && valid_real_vector3d_axes2(&forward, &up) && valid_real(field_of_view) && field_of_view > 0.0f)
				{
					director_set_flying_camera_direct(&position, &forward, &up, field_of_view);
				}
				else
				{
					error(_error_silent, "saved camera '%s' isn't valid", filename);
				}
			}
			else
			{
				error(_error_silent, "saved camera '%s' couldn't be opened", filename);
			}
		}
		else
		{
			error(_error_silent, "saved camera '%s' doesn't exist", filename);
		}
	}
	else
	{
		error(_error_silent, "no scenario loaded");
	}
}

void director_load_camera(void)
{
	director_load_camera_named(k_camera_save_filename);
}

void debug_camera_load_text(char const *text)
{
	if (global_scenario_try_and_get())
	{
		real_point3d position;
		real_vector3d forward;
		real_vector3d up;
		real field_of_view;

		if (sscanf(text, "%f %f %f %f %f %f %f %f %f %f", &position.x, &position.y, &position.z, &forward.i, &forward.j, &forward.k, &up.i, &up.j, &up.k, &field_of_view) == 10 &&
			valid_real_point3d(&position) && valid_real_vector3d_axes2(&forward, &up) && valid_real(field_of_view) && field_of_view > 0.0f)
		{
			director_set_flying_camera_direct(&position, &forward, &up, field_of_view);
		}
	}
}

template<>
inline bool c_flags_no_init<e_camera_control_flags, unsigned short, k_number_of_camera_control_flags>::test(e_camera_control_flags bit) const
{
	match_assert(STATIC_ARRAYS_H, 1454, valid_bit(bit));

	return (m_flags & (unsigned short)FLAG(bit)) != 0;
}

void director_process_variables(long user_index, c_camera_control_flags control_flags, real speed_delta)
{
	s_director *director = director_get(user_index);
	short variable_index;

	director->debug_input_scale *= powf(1.3f, speed_delta);
	director->debug_input_scale = PIN(director->debug_input_scale, 1.0f / 1024.0f, 256.0f);

	for (variable_index = 0; variable_index < k_number_of_director_variables; variable_index++)
	{
		bool negative;
		bool positive;
		bool reset;
		s_director_variable_definition const *variable_definition = &variables[variable_index];
		s_director_variable_instance *debug_variable = &director->debug_variables[variable_index];
		/* The first variable controls the scale for all axes. */
		real scale = variables[0].has_hyper_scale ? director->debug_input_scale : 1.0f;
		real velocity_scale = 1.0f - PIN(friction * director_globals.dtime, 0.0f, 1.0f);

		negative = variable_definition->negative_bit != NONE && control_flags.test(variable_definition->negative_bit);
		positive = variable_definition->positive_bit != NONE && control_flags.test(variable_definition->positive_bit);
		reset = variable_definition->reset_bit != NONE && control_flags.test(variable_definition->reset_bit);

		debug_variable->velocity *= velocity_scale;
		if (negative && !positive)
		{
			debug_variable->velocity += -variable_definition->scale * scale * director_globals.dtime * acceleration_scale;
		}
		else if (positive && !negative)
		{
			debug_variable->velocity += variable_definition->scale * scale * director_globals.dtime * acceleration_scale;
		}
		else if (game_in_editor())
		{
			debug_variable->velocity = 0.0f;
		}

		debug_variable->delta = debug_variable->velocity * director_globals.dtime;
		if (reset)
		{
			debug_variable->value = variable_definition->initial_value;
		}
		else
		{
			debug_variable->value = debug_variable->value + debug_variable->delta;
		}
		debug_variable->value = PIN(debug_variable->value, variable_definition->minimum, variable_definition->maximum);
	}
}

bool director_update_controls(long user_index, e_controller_index controller_index, s_camera_control *controls, real dt)
{
	bool key = false;
	s_director *director = director_get(user_index);
	c_camera_control_flags control_flags;

	control_flags.clear();
	memset(controls, 0, sizeof(s_camera_control));
	controls->user_index = user_index;
	controls->seconds_elapsed = director_globals.dtime;

	bool controls_enabled = true;
	s_shell_launch_parameters const *parameters = shell_get_launch_parameters();
	if (parameters)
	{
		controls_enabled = TEST_FLAG(parameters->flags_high, 2);
	}

	if (controls_enabled && controller_index != NONE && input_has_gamepad(controller_index))
	{
		gamepad_state const *gamepad = input_get_gamepad_state(controller_index);

		match_assert(THIS_FILE, 1234, gamepad);

		if (director_camera_switch_fast)
		{
			key = gamepad->button_frames[_gamepad_analog_button_white] == 1;
		}
		else if (gamepad->button_frames[_gamepad_analog_button_white] > 0)
		{
			if (gamepad->button_msec[_gamepad_analog_button_white] > director->camera_rotate_msec + 1000)
			{
				director->camera_rotate_msec = gamepad->button_msec[_gamepad_analog_button_white];
				key = true;
			}
		}
		else
		{
			director->camera_rotate_msec = 0;
		}

		if (director->camera_proc != first_person_camera_update && director->camera_proc != following_camera_update)
		{
			if (gamepad->button_frames[_gamepad_binary_button_right_thumb] == 1)
			{
				director->debug_controls = !director->debug_controls;
			}

			if (director->debug_controls)
			{
				if (!console_is_active())
				{
					real yaw_scale = -(_pi / 80000.0f);
					real pitch_scale = _pi / 160000.0f;
					real forward_scale = 0.00005f;
					real side_scale = -0.00005f;

					control_flags.set(_camera_control_up_bit, gamepad->button_frames[_gamepad_analog_button_right_trigger] > 0);
					control_flags.set(_camera_control_down_bit, gamepad->button_frames[_gamepad_analog_button_left_trigger] > 0);

					{
						real const default_frame_time = 1.0f / 30.0f;
						real wheel_scale = (PIN(dt, 0.0f, 0.25f) / default_frame_time) * 0.25f;

						controls->wheel_delta = ((gamepad->button_frames[_gamepad_binary_button_dpad_up] > 1) - (gamepad->button_frames[_gamepad_binary_button_dpad_down] > 1)) * wheel_scale;
					}

					director_process_variables(user_index, control_flags, controls->wheel_delta);
					controls->facing_delta.yaw = gamepad->sticks[_gamepad_stick_right].x * yaw_scale * director_globals.dtime;
					controls->facing_delta.pitch = gamepad->sticks[_gamepad_stick_right].y * pitch_scale * director_globals.dtime;
					controls->position_delta.i = gamepad->sticks[_gamepad_stick_left].y * forward_scale * director->debug_input_scale * director_globals.dtime;
					controls->position_delta.j = gamepad->sticks[_gamepad_stick_left].x * side_scale * director->debug_input_scale * director_globals.dtime;
					controls->position_delta.k = controls->position_delta.k + director->debug_variables[_variable_height].delta;
					controls->button_a_pressed = (gamepad->button_frames[_gamepad_analog_button_a] == 1) ? true : false;
					controls->button_b_pressed = (gamepad->button_frames[_gamepad_analog_button_b] == 1) ? true : false;
					controls->button_x_pressed = (gamepad->button_frames[_gamepad_analog_button_x] == 1) ? true : false;
					controls->button_y_pressed = (gamepad->button_frames[_gamepad_analog_button_y] == 1) ? true : false;
					controls->active = true;
				}

				director_inhibit_input(user_index);
				director_inhibit_facing(user_index);
			}
		}
	}

	if (controls_enabled && user_index == players_first_active_user() && input_get_mouse_state() &&
		(!shell_has_external_host() || !input_host_is_using_gamepad(controller_index)))
	{
		mouse_state const *mouse = input_get_mouse_state();

		key = input_key_frames_down(_key_backspace) == 1;
		if ((debug_camera_director || director->camera_proc != first_person_camera_update) &&
			(mouse->button_frames[_mouse_button_middle] || input_key_frames_down(_key_tab) == 0) &&
			(director->camera_proc == editor_camera_update || director->camera_proc == flying_camera_update))
		{
			real speed_scale = 5.0f;
			if (input_key_frames_down(_key_left_control))
			{
				speed_scale = 50.0f;
			}
			real facing_scale = -(_pi / 1000.0f);
			if (shell_get_game_engine())
			{
				facing_scale = -1.0f;
			}

			control_flags.set(_camera_control_forward_bit, input_key_frames_down(_key_w) > 0);
			control_flags.set(_camera_control_reverse_bit, input_key_frames_down(_key_s) > 0);
			control_flags.set(_camera_control_left_bit, input_key_frames_down(_key_a) > 0);
			control_flags.set(_camera_control_right_bit, input_key_frames_down(_key_d) > 0);
			control_flags.set(_camera_control_up_bit, input_key_frames_down(_key_r) > 0);
			control_flags.set(_camera_control_down_bit, input_key_frames_down(_key_f) > 0);
			control_flags.set(_camera_control_roll_left_bit, input_key_frames_down(_key_t) > 0);
			control_flags.set(_camera_control_roll_right_bit, input_key_frames_down(_key_g) > 0);
			director_process_variables(user_index, control_flags, mouse->dw);
			controls->facing_delta.yaw += mouse->dx * facing_scale;
			controls->facing_delta.pitch += mouse->dy * facing_scale;
			controls->facing_delta.roll = controls->facing_delta.roll + director->debug_variables[_variable_roll].delta;
			controls->wheel_delta += mouse->dw;
			controls->position_delta.i = controls->position_delta.i + director->debug_variables[_variable_forward].delta;
			controls->position_delta.j = controls->position_delta.j + director->debug_variables[_variable_right].delta;
			controls->position_delta.k = controls->position_delta.k + director->debug_variables[_variable_height].delta;
			scale_vector3d(&controls->position_delta, speed_scale, &controls->position_delta);
			controls->active = true;
			director_inhibit_input(user_index);
			director_inhibit_facing(user_index);
		}
	}

	return key;
}
