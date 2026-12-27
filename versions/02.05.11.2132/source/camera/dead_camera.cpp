/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/objects.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\camera\\dead_camera.cpp"

static real const dead_timer = 3.0f;
static real const multiplayer_switch_timer = 15.0f;
static real const singleplayer_switch_timer = 3.0f;

/* ---------- prototypes */

static bool player_has_allies(long player_index);
static long player_get_next_player_with_a_unit(long player_index, long old_player_index, bool match_team);

/* ---------- code */

void dead_camera_new(dead_camera *camera, long user_index, long unit_index)
{
	observer_result const *observer = observer_get_camera(user_index);

	match_vassert(THIS_FILE, 23, sizeof(dead_camera) <= k_director_camera_data_size, "sizeof(struct dead_camera)<=DIRECTOR_CAMERA_DATA_SIZE");
	match_assert(THIS_FILE, 24, camera);

	camera->position = observer->position;
	camera->field_of_view = observer_default_field_of_view();
	camera->distance = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 28, 2.0f, 6.0f);
	camera->orientation.yaw = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 29, 0.0f, 2.0f * _pi);
	camera->orientation.pitch = -(_real_random_range(get_global_local_random_seed_address(), THIS_FILE, 30, 0.15f * _pi, 0.35f * _pi));
	camera->timer = dead_timer;
	camera->switch_timer = unit_index != NONE ? FLT_MAX : (game_is_multiplayer() ? multiplayer_switch_timer : singleplayer_switch_timer);
	camera->player_index = player_index_from_user_index(user_index);
	camera->unit_index = USER_GET_UNIT_INDEX(user_index);
	camera->current_player_index = camera->player_index;
}

void dead_camera_update(void *camera_data, camera_control const *controls, observer_command *result)
{
	dead_camera *camera = (dead_camera *)camera_data;
	object_datum *object = camera->unit_index != NONE ? object_try_and_get(camera->unit_index) : NULL;

	if (object)
	{
		result->focus_position = object->object.bounding_sphere_center;
	}
	else
	{
		result->focus_position = camera->position;
	}

	result->focus_distance = camera->distance;
	vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
	observer_up_from_forward(&result->forward, &result->up);
	result->horizontal_field_of_view = camera->field_of_view;
	result->focus_offset = *global_zero_vector3d;
	result->focus_velocity = *global_zero_vector3d;
	result->flags = FLAG(_observer_command_valid_bit);
	result->timer = MAX(0.0f, camera->timer);
	result->position_timer = 0.0f;
	result->position_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);

	if (camera->timer == dead_timer)
	{
		result->focus_distance = 0.5f;
		result->distance_timer = 0.0f;
		result->distance_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
	}

	camera->timer -= controls->seconds_elapsed;
	camera->switch_timer = MAX(0.0f, camera->switch_timer - controls->seconds_elapsed);

	if (0.0f == camera->switch_timer && !game_time_get_paused())
	{
		long unit_index = NONE;

		camera->current_player_index = player_get_next_player_with_a_unit(camera->player_index, camera->current_player_index, player_has_allies(camera->player_index));
		if (camera->current_player_index != NONE)
		{
			unit_index = player_get(camera->current_player_index)->unit_index;
		}

		if (unit_index != camera->unit_index && unit_index != NONE)
		{
			camera->timer = dead_timer;
			camera->unit_index = unit_index;
		}

		camera->switch_timer = game_is_multiplayer() ? multiplayer_switch_timer : singleplayer_switch_timer;
	}

	match_assert_valid_observer_command(THIS_FILE, 160, result);
}

/* ---------- private code */

static bool player_has_allies(long player_index)
{
	c_data_iterator<player_datum> player_iterator;
	long team_index = player_get(player_index)->team_index;
	bool has_allies = false;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum const *player = player_iterator.get_datum();

		if (player_iterator.get_index() != player_index && player->team_index == team_index)
		{
			has_allies = true;
			break;
		}
	}

	return has_allies;
}

static long player_get_next_player_with_a_unit(long player_index, long old_player_index, bool match_team)
{
	c_data_iterator<player_datum> player_iterator;
	long team_index = match_team ? player_get(player_index)->team_index : NONE;
	long found_player_index = NONE;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum const *player = player_iterator.get_datum();

		if (player_iterator.get_index() != player_index && player->unit_index != NONE && (!match_team || player->team_index == team_index))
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
