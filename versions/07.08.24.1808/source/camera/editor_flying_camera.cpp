/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "camera/flying_camera.h"
#include "camera/observer.h"
#include "game/player_control.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "..\\camera\\editor_flying_camera.cpp"

#define FLYING_CAMERA_MAXIMUM_PITCH 1.5676548f
#define ORBITING_CAMERA_MAXIMUM_PITCH (72.0f * _pi / 180.0f)
#define ORBITING_CAMERA_MINIMUM_DISTANCE 0.6f

enum
{
	_translate_from = 0,
	_translate_to,
	NUMBER_OF_CAMERA_TRANSLATIONS
};

/* ---------- types */

struct s_editor_camera_focus
{
	real_point3d position;
	real_euler_angles2d angles;
};

struct s_persisted_camera_data
{
	s_flying_camera camera_data;
	bool saved;
};

/* ---------- prototypes */

static void editor_camera_flying_update(s_flying_camera *camera, s_camera_control const *controls, s_observer_command *result);
static void editor_camera_orbiting_update(s_flying_camera *camera, s_camera_control const *controls, s_observer_command *result);
/* The names are the wrong way round: the first one leaves the orbiting camera, the second one enters it. */
static void translate_flying_to_orbiting(s_flying_camera *camera);
static void translate_orbiting_to_flying(s_flying_camera *camera);

/* ---------- globals */

static byte reset_frame_count = 2;
static real speed = 1.0f;
static long unit_focus = NONE;

static long const speed_multiples[] = { 1, 5, 20, 40, 100 };

static void (*const update_funcs[NUMBER_OF_EDITOR_CAMERA_MODES])(s_flying_camera *, s_camera_control const *, s_observer_command *) =
{
	editor_camera_flying_update,
	editor_camera_orbiting_update
};

static void (*const translate_funcs[NUMBER_OF_EDITOR_CAMERA_MODES][NUMBER_OF_CAMERA_TRANSLATIONS])(s_flying_camera *) =
{
	{ NULL, NULL },
	{ translate_flying_to_orbiting, translate_orbiting_to_flying }
};

static real const orbiting_camera_latency = 0.5f;

static s_observer_result editor_camera_result = { 0 };
static bool is_scripted = false;
static byte reset_frames_remaining = 0;
static bool use_roll = false;
static bool initialized = false;
static s_editor_camera_focus editor_camera_focus = { 0 };
static s_flying_camera *editor_camera = NULL;
static bool reset_all = false;
static real_point3d unit_offset = { 0 };
static short camera_mode = _editor_camera_flying;
static bool last_scripted = false;
static s_persisted_camera_data persisted_cameras[NUMBER_OF_EDITOR_CAMERA_MODES] = { 0 };

/* ---------- code */

void editor_camera_new(s_flying_camera *camera, long local_player_index)
{
	real_vector3d forward;

	if (!initialized)
	{
		if (global_scenario_get()->players.count && global_scenario_get()->players.offset_from_base_address != NONE)
		{
			scenario_player const *player = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 118, global_scenario_get())->players, 0, scenario_player);

			scenario_player_get_position_and_facing(player, &editor_camera_focus.position, &editor_camera_focus.angles.yaw);
		}
		else
		{
			csmemset(&editor_camera_focus, 0, sizeof(editor_camera_focus));
		}
	}
	initialized = true;

	vector3d_from_euler_angles2d(&forward, &editor_camera_focus.angles);
	flying_camera_new_from_point_and_vector(camera, &editor_camera_focus.position, &forward);
	if (local_player_index == 0)
	{
		editor_camera = camera;
	}

	if (camera_mode != _editor_camera_flying)
	{
		if (VALID_INDEX(camera_mode, NUMBEROF(translate_funcs)))
		{
			translate_funcs[camera_mode][_translate_to](camera);
		}
	}

	reset_frames_remaining = reset_frame_count;
	csmemset(&editor_camera_result, 0, sizeof(editor_camera_result));
	editor_camera_result.forward = *global_forward3d;
	editor_camera_result.up = *global_up3d;
}

void editor_camera_get_focus(real_point3d *position, real_euler_angles2d *angles)
{
	match_assert(THIS_FILE, 154, position);
	match_assert(THIS_FILE, 155, angles);

	*position = editor_camera_focus.position;
	*angles = editor_camera_focus.angles;
}

void editor_camera_set_focus(real_point3d const *position, real_euler_angles2d const *angles)
{
	match_assert(THIS_FILE, 163, position);
	match_assert(THIS_FILE, 164, angles);

	editor_camera_focus.position = *position;
	editor_camera_focus.angles = *angles;
}

void editor_camera_move_to_point(real_point3d const *point)
{
	real_vector3d forward;

	match_assert(THIS_FILE, 173, point);

	vector3d_from_euler_angles2d(&forward, &editor_camera->orientation);
	point_from_line3d(point, &forward, -2.5f, &editor_camera->position);
}

void editor_camera_set_position(real_point3d const *point, real_euler_angles2d const *angles)
{
	match_assert(THIS_FILE, 182, point);
	match_assert(THIS_FILE, 183, angles);

	if (!editor_camera)
	{
		editor_camera_set_focus(point, angles);
		initialized = true;
	}
	else
	{
		editor_camera->position = *point;
		editor_camera->orientation = *angles;
	}
}

void editor_camera_set_position_and_roll(real_point3d const *point, real_euler_angles3d const *angles)
{
	match_assert(THIS_FILE, 203, point);
	match_assert(THIS_FILE, 204, angles);

	if (!editor_camera)
	{
		editor_camera_set_focus(point, (real_euler_angles2d const *)angles);
		initialized = true;
	}
	else
	{
		real_matrix4x3 matrix;
		real_vector3d forward;
		real_vector3d left;
		real_vector3d up;
		real_vector3d diff;
		real_euler_angles2d hack_angles;
		real_matrix4x3 object_relative_space;

		editor_camera->position = *point;
		matrix4x3_rotation_from_angles(&matrix, angles->yaw, angles->pitch, angles->roll);
		matrix.position = *point;
		scripted_camera_get_relative_object_space(unit_focus, &object_relative_space);
		matrix4x3_multiply(&object_relative_space, &matrix, &matrix);
		euler_angles2d_from_vector3d(&editor_camera->orientation, &matrix.forward);

		vector3d_from_euler_angles2d(&forward, &editor_camera->orientation);
		hack_angles = editor_camera->orientation;
		hack_angles.pitch += _pi / 2.0f;
		vector3d_from_euler_angles2d(&up, &hack_angles);
		normalize3d(&forward);
		normalize3d(&up);
		cross_product3d(&up, &forward, &left);
		normalize3d(&left);
		cross_product3d(&up, &matrix.up, &diff);
		normalize3d(&diff);
		editor_camera->roll = angle_between_vectors3d(&up, &matrix.up) * dot_product3d(&forward, &diff);

		if (unit_focus != NONE)
		{
			unit_offset = *point;
		}
	}

	reset_all = true;
}

void editor_camera_bump_speed(void)
{
	static unsigned long index = 0;

	index++;
	index %= NUMBEROF(speed_multiples);
	speed = (real)speed_multiples[index];
	terminal_printf(global_real_argb_white, "speed is now x%f", speed);
}

int editor_camera_get_speed(void)
{
	return (int)speed;
}

bool editor_camera_use_roll(bool new_use_roll)
{
	bool old_use_roll = use_roll;

	use_roll = new_use_roll;
	if (!use_roll && editor_camera)
	{
		editor_camera->roll = 0.0f;
	}

	return old_use_roll;
}

void editor_camera_set_unit_focus(long unit_index)
{
	unit_focus = unit_index;
	if (editor_camera)
	{
		real_matrix4x3 object_space;

		scripted_camera_get_relative_object_space(unit_focus, &object_space);
		if (unit_index != NONE)
		{
			matrix4x3_inverse_transform_point(&object_space, &editor_camera->position, &unit_offset);
		}
		else
		{
			unit_offset = *global_origin3d;
		}
	}
}

long editor_camera_get_unit_focus(void)
{
	return unit_focus;
}

void editor_camera_set_mode(short mode)
{
	static char const *mode_str[NUMBER_OF_EDITOR_CAMERA_MODES] =
	{
		"flying camera",
		"orbiting camera"
	};

	if (editor_camera && camera_mode != mode)
	{
		if (camera_mode != _editor_camera_flying)
		{
			match_assert(THIS_FILE, 334, translate_funcs[camera_mode][_translate_from]);
			translate_funcs[camera_mode][_translate_from](editor_camera);
		}

		if (mode != _editor_camera_flying)
		{
			match_assert(THIS_FILE, 340, translate_funcs[mode][_translate_to]);
			translate_funcs[mode][_translate_to](editor_camera);
		}
	}

	camera_mode = mode;
	console_printf(mode_str[mode != _editor_camera_flying]);
}

short editor_camera_get_mode(void)
{
	return camera_mode;
}

void editor_camera_update(void *camera, s_camera_control const *controls, s_observer_command *result)
{
	s_flying_camera *flying_camera = (s_flying_camera *)camera;

	match_assert(THIS_FILE, 373, update_funcs[camera_mode]);

	if (is_scripted && !controls->active)
	{
		scripted_camera_update(NULL, controls, result);
		editor_camera_result = *observer_get_camera(0);
	}
	else
	{
		if (is_scripted)
		{
			editor_camera->position = editor_camera_result.position;
			euler_angles2d_from_vector3d(&editor_camera->orientation, &editor_camera_result.forward);
			editor_camera_set_unit_focus(unit_focus);
			if (camera_mode != _editor_camera_flying)
			{
				match_assert(THIS_FILE, 391, translate_funcs[camera_mode][_translate_from]);
				translate_funcs[camera_mode][_translate_to](editor_camera);
			}
		}

		update_funcs[camera_mode](flying_camera, controls, result);
		if (is_scripted)
		{
			result->timer = 0.0f;
			result->flags |= FLAG(_observer_command_valid_bit) | FLAG(_observer_command_force_time_bit);
#ifdef TAG_BUILD
			scripted_camera_set_camera_point_absolute_adjust_to_relative(&editor_camera_result.position, &editor_camera_result.forward, &editor_camera_result.up, 0, unit_focus, false);
#endif
		}

		editor_camera_result.position = flying_camera->position;
		editor_camera_result.forward = result->forward;
		editor_camera_result.up = result->up;
		editor_camera_result.horizontal_field_of_view = result->horizontal_field_of_view;
	}

	editor_camera_focus.position = editor_camera_result.position;
	euler_angles2d_from_vector3d(&editor_camera_focus.angles, &editor_camera_result.forward);
}

#ifdef TAG_BUILD

void editor_camera_set_scripted(bool scripted)
{
}

bool editor_camera_get_scripted(void)
{
	return false;
}

#else

void editor_camera_set_scripted(bool scripted)
{
	static char const *str[2] =
	{
		"exiting",
		"entering"
	};

	if (scripted)
	{
		real_euler_angles2d angles;

		if (camera_mode != _editor_camera_flying)
		{
			if (VALID_INDEX(camera_mode, NUMBEROF(translate_funcs)))
			{
				match_assert(THIS_FILE, 431, translate_funcs[camera_mode][_translate_from]);
				translate_funcs[camera_mode][_translate_from](editor_camera);
			}
		}

		euler_angles2d_from_vector3d(&angles, &editor_camera_result.forward);
		editor_camera_set_position(&editor_camera_result.position, &angles);
	}
	else
	{
		editor_camera->position = editor_camera_result.position;
		euler_angles2d_from_vector3d(&editor_camera->orientation, &editor_camera_result.forward);
		editor_camera_set_unit_focus(unit_focus);
		if (camera_mode != _editor_camera_flying)
		{
			if (camera_mode < NUMBER_OF_EDITOR_CAMERA_MODES)
			{
				match_assert(THIS_FILE, 453, translate_funcs[camera_mode][_translate_from]);
				translate_funcs[camera_mode][_translate_to](editor_camera);
			}
		}
	}

	last_scripted = is_scripted;
	is_scripted = scripted;
	console_printf("%s scripted camera mode", str[scripted ? 1 : 0]);
}

bool editor_camera_get_scripted(void)
{
	return is_scripted;
}

#endif

static void editor_camera_flying_update(s_flying_camera *camera, s_camera_control const *controls, s_observer_command *result)
{
	match_assert(THIS_FILE, 493, camera);
	match_assert(THIS_FILE, 494, controls);
	match_assert(THIS_FILE, 495, result);

	if (controls->active)
	{
		camera->orientation.yaw += controls->facing_delta.yaw;
		camera->orientation.pitch = PIN(camera->orientation.pitch + controls->facing_delta.pitch, -FLYING_CAMERA_MAXIMUM_PITCH, FLYING_CAMERA_MAXIMUM_PITCH);
		if (use_roll)
		{
			camera->roll += controls->facing_delta.roll;
		}
		else
		{
			camera->roll = 0.0f;
		}
	}

	result->timer = 0.3f;
	vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
	{
		real_vector3d right;

		right.i = result->forward.j;
		right.j = -result->forward.i;
		right.k = 0.0f;
		if (normalize3d(&right) == 0.0f)
		{
			right.i = 1.0f;
			right.j = right.k = 0.0f;
		}
		cross_product3d(&right, &result->forward, &result->up);
		rotate_vector_about_axis(&result->up, &result->forward, sine(camera->roll), cosine(camera->roll));
	}

	{
		real facing_cos;
		real facing_sin;
		real_vector3d displacement;
		real_point3d new_position;
		real_matrix4x3 object_space;

		facing_cos = cosine(camera->orientation.yaw);
		facing_sin = sine(camera->orientation.yaw);
		displacement.i = facing_cos * controls->position_delta.i - facing_sin * controls->position_delta.j;
		displacement.j = facing_sin * controls->position_delta.i + facing_cos * controls->position_delta.j;
		displacement.k = controls->position_delta.k;

		if (unit_focus != NONE)
		{
			scripted_camera_get_relative_object_space(unit_focus, &object_space);
			matrix4x3_inverse_transform_vector(&object_space, &displacement, &displacement);
			point_from_line3d(&unit_offset, &displacement, speed, &unit_offset);
			matrix4x3_transform_point(&object_space, &unit_offset, &new_position);
		}
		else
		{
			point_from_line3d(&camera->position, &displacement, speed, &new_position);
		}

		camera->position = new_position;
	}

	result->focus_position = camera->position;
	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = 0.0f;
	result->horizontal_field_of_view = observer_suggested_field_of_view();
	result->flags = FLAG(_observer_command_valid_bit);
	if (reset_frames_remaining > 0)
	{
		result->timer = 0.0f;
		result->flags |= FLAG(_observer_command_force_time_bit);
		reset_frames_remaining--;
	}
	observer_validate_camera_command(result);
}

static void editor_camera_orbiting_update(s_flying_camera *camera, s_camera_control const *controls, s_observer_command *result)
{
	s_unit_camera_info camera_info;

	player_control_get_unit_camera_info(controls->user_index, &camera_info);
	result->focus_position = camera_info.unit_origin;
	if (controls->active)
	{
		camera->orientation.yaw += controls->facing_delta.yaw;
		camera->orientation.pitch = PIN(camera->orientation.pitch + controls->facing_delta.pitch, -ORBITING_CAMERA_MAXIMUM_PITCH, ORBITING_CAMERA_MAXIMUM_PITCH);
		director_inhibit_input(controls->user_index);
	}

	real const k_wheel_scale = -1.0f / 3.0f;
	camera->position.y = MAX(controls->wheel_delta * k_wheel_scale + camera->position.y, ORBITING_CAMERA_MINIMUM_DISTANCE);
	if (camera_info.unit_index != NONE)
	{
		vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
		generate_up_vector3d(&result->forward, &result->up);
		object_get_velocities(camera_info.unit_index, &result->focus_velocity, NULL);
		result->flags = FLAG(_observer_command_valid_bit);
	}

	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = camera->position.y;
	result->horizontal_field_of_view = observer_suggested_field_of_view();
	result->timer = orbiting_camera_latency;
	observer_validate_camera_command(result);
}

static void translate_flying_to_orbiting(s_flying_camera *camera)
{
	persisted_cameras[_editor_camera_orbiting].camera_data = *camera;
	persisted_cameras[_editor_camera_orbiting].saved = true;
	camera->position = editor_camera_result.position;
	euler_angles2d_from_vector3d(&camera->orientation, &editor_camera_result.forward);
	editor_camera_set_unit_focus(unit_focus);
}

static void translate_orbiting_to_flying(s_flying_camera *camera)
{
	static real const default_distance = 1.0f;

	persisted_cameras[_editor_camera_flying].camera_data = *camera;
	if (persisted_cameras[_editor_camera_orbiting].saved)
	{
		*camera = persisted_cameras[_editor_camera_orbiting].camera_data;
	}
	else
	{
		camera->position.x = 0.0f;
		camera->position.y = default_distance;
		camera->position.z = 0.0f;
		euler_angles2d_from_vector3d(&camera->orientation, &editor_camera_result.forward);
	}
}

real editor_camera_get_field_of_view(void)
{
	return observer_suggested_field_of_view();
}
