/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/camera_track_definitions.h"
#include "camera/director.h"
#include "camera/following_camera.h"
#include "camera/observer.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\camera\\following_camera.cpp"

/* ---------- prototypes */

static unit_camera *unit_camera_get(long unit_index);
static void camera_track_splut(bool use_secondary_camera_track, unit_camera const *camera, real pitch, real_vector3d *offset);

/* ---------- globals */

/* the default field of view in degrees, zoomed 2.5x per level */
real following_camera_zoom_levels[4] =
{
	31.29f,
	12.78f,
	5.13f,
	2.05f
};

/* ---------- code */

void following_camera_new(following_camera *camera)
{
	match_vassert(THIS_FILE, 20, sizeof(following_camera) < k_director_camera_data_size, "sizeof(struct following_camera)<DIRECTOR_CAMERA_DATA_SIZE");
	match_assert(THIS_FILE, 21, camera);

	camera->initialized = false;
	camera->confined = false;
	camera->crouched = false;
	camera->zoomed = false;
	camera->zoom_level = 0;
	camera->unit_index = NONE;
	camera->seat_index = NONE;
	camera->facing_offset.pitch = 0.0f;
	camera->facing_offset.yaw = 0.0f;
	camera->distance_scale = 1.0f;
	camera->tight_track = false;
}

void following_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward)
{
	unit_datum const *unit = unit_get(unit_index);
	unit_camera const *unit_camera = unit_camera_get(unit_index);
	real_vector3d offset;
	real_vector2d forward2d;
	bool tight_track;

	unit_get_camera_position(unit_index, position);
	*forward = unit->unit.aiming_vector;
	tight_track = unit_desires_tight_camera_track(unit_index);
	camera_track_splut(tight_track, unit_camera, arcsine(forward->k), &offset);

	forward2d.i = forward->i;
	forward2d.j = forward->j;
	normalize2d(&forward2d);
	position->x += offset.i * forward2d.i + offset.j * forward2d.j;
	position->y += offset.i * forward2d.j - offset.j * forward2d.i;
	position->z += offset.k;
}

static unit_camera *unit_camera_get(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	unit_camera *camera = NULL;

	if (unit->object.parent_object_index != NONE)
	{
		unit_datum const *parent_unit = (unit_datum *)object_try_and_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);

		if (parent_unit)
		{
			vehicle_definition *vehicle_definition = vehicle_definition_get(parent_unit->definition_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (TEST_BIT(seat->flags, _unit_seat_is_driver_bit)
				|| TEST_BIT(seat->flags, _unit_seat_is_invisible_bit)
				|| TEST_BIT(seat->flags, _unit_seat_has_third_person_camera_bit))
			{
				camera = &seat->camera;
			}
		}
	}

	if (!camera)
	{
		camera = &unit_definition_get(unit->definition_index)->unit.camera;
	}

	return camera;
}

static void camera_track_splut(bool use_secondary_camera_track, unit_camera const *camera, real pitch, real_vector3d *offset)
{
	long desired_index = use_secondary_camera_track ? _unit_camera_track_tight : _unit_camera_track_loose;
	unit_camera_track const *unit_camera_track = camera->unit_camera_tracks.count != 0
		? TAG_BLOCK_GET_ELEMENT(&camera->unit_camera_tracks, MIN(desired_index, camera->unit_camera_tracks.count - 1), struct unit_camera_track)
		: NULL;
	long camera_track_index = unit_camera_track && unit_camera_track->track.index != NONE
		? unit_camera_track->track.index
		: TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->camera, 0, s_game_globals_camera)->default_unit_camera_track.index;
	s_camera_track_definition const *camera_track = (s_camera_track_definition *)tag_get(CAMERA_TRACK_TAG, camera_track_index);
	real t = (pitch + 0.5f * _pi) / _pi;
	short t_index = (short)((camera_track->control_points.count - 1) * t);
	short start_index = t_index;
	real step_size = 1.0f / (camera_track->control_points.count - 1);

	match_assert(THIS_FILE, 87, camera_track);
	match_assert(THIS_FILE, 88, camera_track->control_points.count >= 4);

	while (start_index > 0 && (start_index + 4 > camera_track->control_points.count || start_index > t_index - 1))
	{
		start_index--;
	}

	uniform_cubic_spline_vector3d(offset,
		&TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, start_index, s_camera_track_control_point)->position,
		&TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, start_index + 1, s_camera_track_control_point)->position,
		&TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, start_index + 2, s_camera_track_control_point)->position,
		&TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, start_index + 3, s_camera_track_control_point)->position,
		start_index * step_size, step_size, t);
}

void following_camera_update(void *camera_data, camera_control const *controls, observer_command *result)
{
	following_camera *camera = (following_camera *)camera_data;
	unit_camera_info camera_info;

	match_assert(THIS_FILE, 139, camera);
	match_assert(THIS_FILE, 140, result);

	player_control_get_unit_camera_info(controls->user_index, &camera_info);

	result->focus_position = camera_info.unit_origin;
	result->timer = 0.0f;
	result->flags = 0;
	result->horizontal_field_of_view = observer_default_field_of_view();

	if (camera->initialized)
	{
		if (camera_info.unit_index != camera->unit_index || camera_info.seat_index != camera->seat_index)
		{
			result->timer = MAX(0.5f, result->timer);
		}
	}

	camera->unit_index = camera_info.unit_index;
	camera->seat_index = camera_info.seat_index;

	if (camera_info.unit_camera)
	{
		unit_datum const *unit = unit_get(camera_info.unit_index);
		bool crouched = TEST_BIT(unit->unit.control_flags, _unit_control_crouch_modifier_bit) || TEST_BIT(unit->unit.control_flags, _unit_control_jump_bit);
		real_euler_angles2d facing;
		bool tight_track;

		if (crouched != camera->crouched)
		{
			result->focus_offset_flags = FLAG(_observer_time_valid_bit);
			result->focus_offset_timer = MAX(0.5f, result->focus_offset_timer);
			camera->crouched = crouched;
		}

		tight_track = unit_desires_tight_camera_track(camera_info.unit_index);
		if (tight_track != camera->tight_track)
		{
			result->timer = MAX(0.5f, result->timer);
			camera->tight_track = tight_track;
		}

		if (controls->active)
		{
			camera->facing_offset.yaw += controls->facing_delta.yaw;
			camera->facing_offset.pitch += controls->facing_delta.pitch;
			result->orientation_flags = FLAG(_observer_time_valid_bit);
			result->orientation_timer = MAX(0.4f, result->orientation_timer);
		}
		else if (camera->facing_offset.yaw != 0.0f || camera->facing_offset.pitch != 0.0f)
		{
			camera->facing_offset.pitch = 0.0f;
			camera->facing_offset.yaw = 0.0f;
		}

#ifndef _XBOX
		camera->distance_scale = PIN(camera->distance_scale - controls->wheel_delta * 0.05f, 0.0f, 5.0f);
		if (controls->wheel_delta != 0.0f)
		{
			result->distance_flags = FLAG(_observer_time_valid_bit);
			result->distance_timer = MAX(0.4f, result->distance_timer);
			result->focus_offset_flags = FLAG(_observer_time_valid_bit);
			result->focus_offset_timer = MAX(0.4f, result->focus_offset_timer);
		}
#endif

		facing = *player_control_get_facing_angles(controls->user_index);

		{
			real_vector3d track_offset;

			facing.yaw += camera->facing_offset.yaw;
			facing.pitch = PIN(facing.pitch + camera->facing_offset.pitch, -0.5f * _pi, 0.5f * _pi);
			vector3d_from_euler_angles2d(&result->forward, &facing);
			match_assert(THIS_FILE, 216, magnitude3d(&result->forward) > 0.9999f && magnitude3d(&result->forward) < 1.0001f);

			camera_track_splut(tight_track, camera_info.unit_camera, facing.pitch, &track_offset);
			result->focus_distance = magnitude3d(&track_offset);
			result->focus_offset.i = (cosine(facing.pitch) * result->focus_distance + track_offset.i) * camera->distance_scale;
			result->focus_offset.j = -track_offset.j * camera->distance_scale;
			result->focus_offset.k = (sine(facing.pitch) * result->focus_distance + track_offset.k) * camera->distance_scale;
			result->focus_distance = MAX((result->focus_distance - 0.6f) * camera->distance_scale + 0.6f, 0.6f);
		}

		object_get_velocities(camera_info.unit_index, &result->focus_velocity, NULL);
		result->flags |= FLAG(_observer_command_valid_bit);
	}

	observer_up_from_forward(&result->forward, &result->up);
	match_assert_valid_observer_command(THIS_FILE, 243, result);
	camera->initialized = true;
}
