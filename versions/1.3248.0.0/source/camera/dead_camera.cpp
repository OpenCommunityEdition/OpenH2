#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\camera\\dead_camera.cpp"

static real const dead_timer = 3.0f;
static real const multiplayer_switch_timer = 15.0f;
static real const singleplayer_switch_timer = 3.0f;
static real const fast_switch_timer = 2.0f;
static real const falling_camera_delay = 0.33f;

/* ---------- prototypes */

bool object_get_interpolated_node_matrix(long object_index, long node_index, real_matrix4x3 *out_matrix);

static bool player_has_allies(long player_index);
static long player_get_next_player_with_a_unit(long player_index, long old_player_index, bool match_team);

/* ---------- code */

void dead_camera_new_fast_switch(s_dead_camera *camera, long user_index)
{
	dead_camera_new(camera, user_index, NONE);
	camera->switch_timer = fast_switch_timer;
}

void dead_camera_new(s_dead_camera *camera, long user_index, long unit_index)
{
	s_observer_result const *observer = observer_get_camera(user_index);

	match_assert(THIS_FILE, 53, camera);

	camera->position = observer->position;
	camera->field_of_view = observer_suggested_field_of_view();
	camera->distance = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 57, 2.0f, 6.0f);
	camera->orientation.yaw = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 58, 0.0f, 2.0f * _pi);
	camera->orientation.pitch = -(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 59, 0.15f * _pi, 0.35f * _pi));
	camera->timer = dead_timer;
	camera->switch_timer = unit_index != NONE ? k_real_max : (game_is_multiplayer() ? multiplayer_switch_timer : singleplayer_switch_timer);
	camera->player_index = player_index_from_user_index(user_index);
	camera->current_player_index = camera->player_index;
	camera->unit_index = NONE;
	camera->falling_ticks = 0;
	camera->user_index = (char)user_index;

	if (camera->player_index != NONE)
	{
		player_datum const *player = player_get(camera->player_index);

		if (player->unit_index != NONE)
		{
			camera->unit_index = player->unit_index;
		}
		else if (player->dead_unit_index != NONE)
		{
			camera->unit_index = player->dead_unit_index;
		}
		else
		{
			dead_camera_advance(camera);
		}
	}
}

long find_an_object(void)
{
	long object_index = NONE;
	c_object_iterator<object_datum> object_iterator;
	unsigned long type_mask = FLAG(_object_type_scenery);

	object_iterator.begin(type_mask, 0);
	while (object_iterator.next())
	{
		object_datum const *object = object_iterator.get_datum();

		if (object->object.parent_object_index == NONE && object->object.location.cluster_index != NONE)
		{
			object_index = object_iterator.get_index();
		}
	}

	return object_index;
}

void dead_camera_advance(s_dead_camera *camera)
{
	long unit_index = NONE;
	bool has_teams = false;

	if (game_is_multiplayer())
	{
		has_teams = game_engine_has_teams();
	}
	else
	{
		has_teams = player_has_allies(camera->player_index);
	}

	camera->current_player_index = player_get_next_player_with_a_unit(camera->player_index, camera->current_player_index, has_teams);
	if (camera->current_player_index != NONE)
	{
		unit_index = player_get(camera->current_player_index)->unit_index;
	}

	if (unit_index != camera->unit_index && unit_index != NONE)
	{
		camera->timer = dead_timer;
		camera->unit_index = unit_index;
		camera->falling_ticks = 0;
	}

	camera->switch_timer = game_is_multiplayer() ? multiplayer_switch_timer : singleplayer_switch_timer;
}

static bool player_has_allies(long player_index)
{
	long team_index = player_get(player_index)->configuration.team_index;
	bool has_allies = false;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum const *player = player_iterator.get_datum();

		if (player_iterator.get_index() != player_index && player->configuration.team_index == team_index)
		{
			has_allies = true;
			break;
		}
	}

	return has_allies;
}

static long player_get_next_player_with_a_unit(long player_index, long old_player_index, bool match_team)
{
	long team_index = match_team ? player_get(player_index)->configuration.team_index : NONE;
	long found_player_index = NONE;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum const *player = player_iterator.get_datum();

		if (player_iterator.get_index() != player_index && player->unit_index != NONE && (!match_team || player->configuration.team_index == team_index))
		{
			if (found_player_index == NONE)
			{
				found_player_index = player_iterator.get_index();
			}
			else if (DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()) > DATUM_INDEX_TO_ABSOLUTE_INDEX(old_player_index))
			{
				found_player_index = player_iterator.get_index();
				break;
			}
		}
	}

	if (found_player_index == NONE)
	{
		found_player_index = old_player_index;
	}

	return found_player_index;
}

void dead_camera_update(void *camera_data, s_camera_control const *controls, s_observer_command *result)
{
	s_dead_camera *camera = (s_dead_camera *)camera_data;
	bool advance = false;

	if (camera->unit_index != NONE && !object_try_and_get_and_verify_type(camera->unit_index, _object_mask_all))
	{
		camera->unit_index = NONE;
	}

	if (camera->unit_index == NONE)
	{
		dead_camera_advance(camera);
	}

	if (camera->unit_index == NONE)
	{
		if (game_is_multiplayer())
		{
			dead_camera_advance(camera);
		}
		else
		{
			camera->unit_index = find_an_object();
		}
	}

	if (camera->unit_index != NONE)
	{
		object_datum const *object = object_try_and_get(camera->unit_index);

		if (object)
		{
			real_matrix4x3 node_matrix;

			if (object_get_interpolated_node_matrix(camera->unit_index, 0, &node_matrix))
			{
				result->focus_position = node_matrix.origin;
			}
			else
			{
				result->focus_position = object_get_node_matrix(camera->unit_index, 0)->origin;
			}

			if (TEST_BIT(_object_mask_biped, object->object.object_identifier.get_type()))
			{
				if ((((biped_datum const *)object)->biped.flags.test(_biped_falling_to_his_death_bit) || camera->falling_ticks > 0) &&
					camera->falling_ticks < game_seconds_to_ticks_round(falling_camera_delay))
				{
					camera->falling_ticks++;
				}

				if (camera->falling_ticks == game_seconds_to_ticks_round(falling_camera_delay))
				{
					s_observer_result const *observer = observer_get_camera(camera->user_index);

					camera->falling_camera_position = observer->position;
				}
			}
		}
		else
		{
			camera->falling_ticks = 0;
			result->focus_position = camera->position;
		}
	}
	else
	{
		result->focus_position = camera->position;
	}

	if (camera->falling_ticks == game_seconds_to_ticks_round(falling_camera_delay))
	{
		real_vector3d temp;
		real_vector3d camera_to_object_normalized;
		real distance;
		real_vector3d previous_up = observer_get_camera(camera->user_index)->up;

		vector_from_points3d(&camera->falling_camera_position, &result->focus_position, &camera_to_object_normalized);
		distance = normalize3d(&camera_to_object_normalized);
		result->focus_distance = distance;
		result->forward = camera_to_object_normalized;
		cross_product3d(&previous_up, &result->forward, &temp);
		cross_product3d(&result->forward, &temp, &result->up);
		normalize3d(&result->up);
		result->horizontal_field_of_view = camera->field_of_view;
		result->focus_offset = *global_zero_vector3d;
		result->focus_velocity = *global_zero_vector3d;
		result->flags = FLAG(_observer_command_valid_bit) | FLAG(_observer_command_force_time_bit) | FLAG(_observer_command_ignore_obstructions_bit);
		result->timer = 0.0f;
		result->position_timer = 0.0f;
		result->position_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
	}
	else
	{
		result->focus_distance = camera->distance;
		vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
		generate_up_vector3d(&result->forward, &result->up);
		result->horizontal_field_of_view = camera->field_of_view;
		result->focus_offset = *global_zero_vector3d;
		result->focus_velocity = *global_zero_vector3d;
		result->flags = FLAG(_observer_command_valid_bit);
		result->timer = MAX(0.0f, camera->timer);
		result->position_timer = 0.0f;
		result->position_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
	}

	if (camera->timer == dead_timer)
	{
		result->focus_distance = 0.5f;
		result->distance_timer = 0.0f;
		result->distance_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
	}

	camera->timer -= controls->seconds_elapsed;
	camera->switch_timer = MAX(0.0f, camera->switch_timer - controls->seconds_elapsed);

	if (camera->player_index != NONE)
	{
		player_datum const *player = player_get(camera->player_index);

		if (player->controller_index != NONE)
		{
			if (input_abstraction_get_active_input((e_controller_index)player->controller_index) == _input_type_gamepad)
			{
				gamepad_state const *gamepad = input_get_gamepad_state((short)player->controller_index);

				if (gamepad && gamepad->button_frames[_gamepad_analog_button_a] == 1)
				{
					if (camera->switch_timer + 1.0f < (game_is_multiplayer() ? multiplayer_switch_timer : singleplayer_switch_timer))
					{
						advance = true;
					}
				}
			}
			else if (input_key_frames_down(_key_up_arrow) == 1)
			{
				if (camera->switch_timer + 1.0f < (game_is_multiplayer() ? multiplayer_switch_timer : singleplayer_switch_timer))
				{
					advance = true;
				}
			}
		}
	}

	if ((0.0f == camera->switch_timer && !game_time_get_paused()) || advance)
	{
		dead_camera_advance(camera);
	}

	observer_validate_camera_command(result);
}
