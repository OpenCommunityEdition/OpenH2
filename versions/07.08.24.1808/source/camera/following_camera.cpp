/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/following_camera.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "..\\camera\\following_camera.cpp"

enum
{
	_unit_camera_track_loose = 0,
	_unit_camera_track_tight
};

enum
{
	k_camera_track_spline_point_count = 4
};

/* ---------- types */

struct s_camera_track_control_point
{
	real_vector3d position;
	real_quaternion orientation;
};

struct s_camera_track_definition
{
	unsigned long flags;
	tag_block control_points;                     /* s_camera_track_control_point */
};

/* ---------- prototypes */

static s_unit_camera *unit_camera_get(long unit_index);
static void camera_track_splut(s_unit_camera const *camera, real t, real_vector3d *orientation_vector, real_vector3d *offset, bool use_secondary_camera_track);
static real compute_t_from_pitch(s_unit_camera const *camera, real desired_pitch, bool use_secondary_camera_track);

/* ---------- code */

void following_camera_new(s_following_camera *camera)
{
	match_assert(THIS_FILE, 30, camera);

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
	s_unit_camera const *unit_camera = unit_camera_get(unit_index);
	real_vector3d offset;
	real_vector3d orientation_vector;
	real_vector2d forward2d;
	bool tight_track;
	real t;

	unit_get_camera_position(unit_index, position);
	*forward = unit->unit.aiming_vector;
	tight_track = unit_desires_tight_camera_track(unit_index);
	t = compute_t_from_pitch(unit_camera, arcsine(forward->k), tight_track);
	camera_track_splut(unit_camera, t, &orientation_vector, &offset, tight_track);

	forward2d.i = forward->i;
	forward2d.j = forward->j;
	normalize2d(&forward2d);
	position->x += offset.i * forward2d.i - offset.j * forward2d.j;
	position->y += offset.i * forward2d.j + offset.j * forward2d.i;
	position->z += offset.k;
}

static s_unit_camera *unit_camera_get(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_camera *camera = NULL;

	if (unit->object.parent_object_index != NONE)
	{
		unit_datum const *parent_unit = (unit_datum *)object_try_and_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);

		if (parent_unit)
		{
			vehicle_definition *vehicle_definition = vehicle_definition_get(parent_unit->definition_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 60, vehicle_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (seat->flags.test(_unit_seat_driver_bit)
				|| seat->flags.test(_unit_seat_invisible_bit)
				|| seat->flags.test(_unit_seat_third_person_camera_bit))
			{
				camera = &seat->camera;
			}
		}
	}

	if (!camera)
	{
		camera = &match_assert_return(THIS_FILE, 73, unit_definition_get(unit->definition_index))->unit.camera;
	}

	return camera;
}

static void camera_track_splut(s_unit_camera const *camera, real t, real_vector3d *orientation_vector, real_vector3d *offset, bool use_secondary_camera_track)
{
	long desired_index = use_secondary_camera_track ? _unit_camera_track_tight : _unit_camera_track_loose;
	s_unit_camera_track *unit_camera_track = camera->unit_camera_tracks.count != 0
		? TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 88, camera)->unit_camera_tracks, MIN(desired_index, camera->unit_camera_tracks.count - 1), s_unit_camera_track)
		: NULL;
	long camera_track_index = unit_camera_track && unit_camera_track->track.index != NONE
		? unit_camera_track->track.index
		: match_assert_return(THIS_FILE, 89, game_globals_get_camera(scenario_get_game_globals()))->default_unit_camera_track.index;
	s_camera_track_definition const *camera_track = (s_camera_track_definition *)tag_get(CAMERA_TRACK_TAG, camera_track_index);

	if (camera_track && camera_track->control_points.count >= k_camera_track_spline_point_count)
	{
		short t_index = (short)((camera_track->control_points.count - 1) * t);
		short start_index = t_index;
		real step_size = 1.0f / (camera_track->control_points.count - 1);

		while (start_index > 0
			&& (start_index + k_camera_track_spline_point_count > camera_track->control_points.count || start_index > t_index - 1))
		{
			start_index--;
		}

		if (orientation_vector)
		{
			real_vector3d orientation_points[k_camera_track_spline_point_count];
			long control_point_index;

			for (control_point_index = 0; control_point_index < k_camera_track_spline_point_count; control_point_index++)
			{
				real_quaternion current_quaternion = TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, start_index + control_point_index, s_camera_track_control_point)->orientation;
				real_point3d unit_point;

				unit_point.x = 1.0f;
				unit_point.y = 0.0f;
				unit_point.z = 0.0f;
				quaternion_transform_point(&current_quaternion, &unit_point, (real_point3d *)&orientation_points[control_point_index]);
			}

			uniform_cubic_spline_vector3d(orientation_vector, &orientation_points[0], &orientation_points[1], &orientation_points[2], &orientation_points[3], start_index * step_size, step_size, t);
		}

		if (offset)
		{
			uniform_cubic_spline_vector3d(offset,
				&TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, start_index, s_camera_track_control_point)->position,
				&TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, start_index + 1, s_camera_track_control_point)->position,
				&TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, start_index + 2, s_camera_track_control_point)->position,
				&TAG_BLOCK_GET_ELEMENT(&camera_track->control_points, start_index + 3, s_camera_track_control_point)->position,
				start_index * step_size, step_size, t);
		}
	}
	else
	{
		error(_error_silent, "invalid camera track");
		/* an original bug: compute_t_from_pitch passes NULL for offset, so an invalid camera track crashes here */
		*orientation_vector = *global_forward3d;
		*offset = *global_zero_vector3d;
	}
}

static real compute_t_from_pitch(s_unit_camera const *camera, real desired_pitch, bool use_secondary_camera_track)
{
	real result;
	real lower_t = 0.0f;
	real upper_t = 1.0f;
	real const min_delta = 0.001f;

	match_assert(THIS_FILE, 161, (upper_t - lower_t) > min_delta);

	while (upper_t - lower_t > min_delta)
	{
		real_euler_angles2d angles;
		real_vector3d orientation_vector;

		result = (upper_t + lower_t) / 2.0f;
		camera_track_splut(camera, result, &orientation_vector, NULL, use_secondary_camera_track);
		euler_angles2d_from_vector3d(&angles, &orientation_vector);

		if (angles.pitch < desired_pitch)
		{
			lower_t = result;
		}
		else
		{
			upper_t = result;
		}
	}

	return result;
}

void following_camera_update(void *camera_data, s_camera_control const *controls, s_observer_command *result)
{
	s_following_camera *camera = (s_following_camera *)camera_data;
	s_unit_camera_info camera_info;

	match_assert(THIS_FILE, 225, camera);
	match_assert(THIS_FILE, 226, result);

	player_control_get_unit_camera_info(controls->user_index, &camera_info);

	result->focus_position = camera_info.unit_origin;
	result->timer = 0.0f;
	result->flags = 0;
	result->horizontal_field_of_view = observer_suggested_field_of_view();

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
		real_euler_angles2d facing;
		unit_datum const *unit = unit_get(camera_info.unit_index);
		bool tight_track;

		{
			bool crouched = TEST_BIT_64(unit->unit.control_flags, _unit_control_crouch_modifier_bit) || TEST_BIT_64(unit->unit.control_flags, _unit_control_jump_bit);

			if (crouched != camera->crouched)
			{
				result->focus_offset_flags = FLAG(_observer_time_valid_bit);
				result->focus_offset_timer = MAX(0.5f, result->focus_offset_timer);
				camera->crouched = crouched;
			}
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

		real const wheel_scale = -0.05f;

		camera->distance_scale = PIN(controls->wheel_delta * wheel_scale + camera->distance_scale, 0.0, 5.0);
		if (controls->wheel_delta != 0.0f)
		{
			result->distance_flags = FLAG(_observer_time_valid_bit);
			result->distance_timer = MAX(0.4f, result->distance_timer);
			result->focus_offset_flags = FLAG(_observer_time_valid_bit);
			result->focus_offset_timer = MAX(0.4f, result->focus_offset_timer);
		}

		facing = *player_control_get_facing_angles(controls->user_index);

		{
			real_vector3d track_offset;
			real_vector3d orientation_vector;
			real desired_pitch = PIN(facing.pitch + camera->facing_offset.pitch, -0.5f * _pi, 0.5f * _pi);
			real t = compute_t_from_pitch(camera_info.unit_camera, desired_pitch, tight_track);
			camera_track_splut(camera_info.unit_camera, t, &orientation_vector, &track_offset, tight_track);

			facing.yaw += camera->facing_offset.yaw;
			facing.pitch = desired_pitch;
			vector3d_from_euler_angles2d(&result->forward, &facing);
			match_assert(THIS_FILE, 321, fabs(magnitude3d(&result->forward)-1.0f) < 0.0001f);

			result->focus_distance = magnitude3d(&track_offset);
			result->focus_offset.i = (cosine(facing.pitch) * result->focus_distance + track_offset.i) * camera->distance_scale;
			result->focus_offset.j = -track_offset.j * camera->distance_scale;
			result->focus_offset.k = (sine(facing.pitch) * result->focus_distance + track_offset.k) * camera->distance_scale;
		}

		object_get_velocities(camera_info.unit_index, &result->focus_velocity, NULL);
		SET_FLAG(result->flags, _observer_command_valid_bit, true);
		generate_up_vector3d(&result->forward, &result->up);
	}

	observer_validate_camera_command(result);
	camera->initialized = true;
}
