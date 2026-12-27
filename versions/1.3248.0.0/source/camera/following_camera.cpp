/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/following_camera.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\camera\\following_camera.cpp"

#define CAMERA_TRACK_TAG 'trak'
#define UNIT_DEFINITION_TAG 'unit'
#define VEHICLE_DEFINITION_TAG 'vehi'

#define FLAG(bit) (1 << (bit))
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define TEST_BIT_64(flags, bit) ((((unsigned long long)(flags)) & (1ULL << (bit))) != 0)

#define match_assert_return(file, line, pointer) _assert_return(pointer, #pointer, file, line)

#define TAG_BLOCK_GET_ELEMENT(block, index, type) \
	((type *)tag_block_get_element_with_size(block, index, sizeof(type)))

#define game_globals_get_camera(globals) \
	TAG_BLOCK_GET_ELEMENT(&(globals)->camera, 0, s_game_globals_camera)

#define unit_definition_get(index) ((struct unit_definition *)tag_get(UNIT_DEFINITION_TAG, index))
#define vehicle_definition_get(index) ((struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, index))
#define unit_get(index) ((struct unit_datum *)object_get_and_verify_type(index, _object_mask_unit))
#define player_get(index) ((struct player_datum *)datum_get(player_data, index))
#define object_header_get(index) ((struct object_header_datum *)datum_get(object_header_data, index))

enum
{
	_object_type_biped = 0,
	_object_type_vehicle = 1,
	_object_mask_vehicle = FLAG(_object_type_vehicle),
	_object_mask_unit = FLAG(_object_type_biped) | FLAG(_object_type_vehicle)
};

enum e_unit_seat_flags
{
	_unit_seat_invisible_bit = 0,
	_unit_seat_locked_bit,
	_unit_seat_driver_bit,
	_unit_seat_gunner_bit,
	_unit_seat_third_person_camera_bit,
	NUMBER_OF_UNIT_SEAT_FLAGS = 20
};

enum e_vehicle_type
{
	_vehicle_type_human_tank = 0,
	_vehicle_type_human_jeep,
	_vehicle_type_human_boat,
	_vehicle_type_human_plane,
	_vehicle_type_alien_scout,
	_vehicle_type_alien_fighter,
	_vehicle_type_turret,
	k_vehicle_type_count
};

enum
{
	_unit_control_crouch_modifier_bit = 0,
	_unit_control_jump_bit
};

enum
{
	_observer_command_valid_bit = 0,
	_observer_command_force_under_media_bit,
	_observer_command_force_above_media_bit,
	_observer_command_force_time_bit,
	_observer_command_ignore_obstructions_bit,
	_observer_command_freeze_camera_bit,
	_observer_command_relative_bit,
	_observer_command_field_of_view_override_bit,
	k_observer_command_flags_count
};

enum
{
	_observer_time_valid_bit = 0,
	_observer_time_force_bit,
	k_observer_time_flags_count
};

enum
{
	_observer_focus_position = 0,
	_observer_focus_offset,
	_observer_view_offset,
	_observer_focus_distance,
	_observer_field_of_view,
	_observer_orientation,
	k_observer_parameters_count,

	k_observer_cartesian_reals_count = 10,
	k_observer_polar_reals_count = 6,
	k_observer_real_parameters_count = k_observer_cartesian_reals_count + k_observer_polar_reals_count
};

enum
{
	_unit_camera_track_loose = 0,
	_unit_camera_track_tight
};

enum
{
	k_camera_track_spline_point_count = 4
};

/* ---------- helpers */

template<typename t_type>
__forceinline t_type *_assert_return(t_type *pointer, char const *string, char const *file, long line)
{
	if (!pointer)
	{
		display_assert(string, file, line, true);
		if (is_debugger_present() || !g_catch_exceptions)
		{
			__debugbreak();
		}
		else
		{
			system_exit(NONE);
		}
	}

	return pointer;
}

template<typename t_type, typename t_storage_type, long k_maximum_count>
class c_flags_no_init
{
public:
	bool test(t_type bit) const
	{
		return (m_flags >> bit) & 1;
	}

private:
	t_storage_type m_flags;
};

/* ---------- types */

typedef unsigned char byte;

struct tag_block
{
	long count;
	long address;
};

struct tag_reference
{
	unsigned long group_tag;
	long index;
};

struct s_data_array;

struct object_header_datum
{
	short identifier;
	byte flags;
	byte type;
};

struct s_game_globals_camera
{
	tag_reference default_unit_camera_track;
	real default_change_pause;
	real first_person_change_pause;
	real following_camera_change_pause;
};

struct s_game_globals
{
	byte pad0[0xe8];
	tag_block camera;
};

struct s_unit_camera_track
{
	tag_reference track;
};

struct s_unit_camera
{
	long marker_name;
	long submerged_marker_name;
	real pitch_autolevel;
	real pitch_minimum;
	real pitch_maximum;
	tag_block unit_camera_tracks;
};

struct unit_seat
{
	c_flags_no_init<e_unit_seat_flags, unsigned long, NUMBER_OF_UNIT_SEAT_FLAGS> flags;
	byte pad0[0x5c];
	s_unit_camera camera;
	byte pad1[0x34];
};

struct unit_definition
{
	byte pad0[0xd4];
	struct
	{
		s_unit_camera camera;
		byte pad1[0xd8];
		tag_block seats;
	} unit;
};

struct vehicle_definition
{
	byte pad0[0x1c8];
	struct
	{
		tag_block seats;
	} unit;
	byte pad1[0x20];
	struct
	{
		short type;
	} vehicle;
};

struct unit_datum
{
	long definition_index;
	struct
	{
		byte pad0[0x10];
		long parent_object_index;
	} object;
	struct
	{
		byte pad0[0x138];
		unsigned long long control_flags;
		byte pad1[0x1c];
		real_vector3d aiming_vector;
		byte pad2[0x90];
		short parent_seat_index;
	} unit;
};

struct player_datum
{
	byte pad0[0x2c];
	long unit_index;
};

struct s_unit_camera_info
{
	long unit_index;
	short seat_index;
	s_unit_camera *unit_camera;
	real_point3d unit_origin;
};

struct s_camera_control
{
	long user_index;
	bool active;
	real seconds_elapsed;
	real_euler_angles3d facing_delta;
	real_vector3d position_delta;
	real wheel_delta;
	bool button_a_pressed;
	bool button_b_pressed;
	bool button_x_pressed;
	bool button_y_pressed;
};

struct s_observer_command
{
	long flags;
	union
	{
		struct
		{
			real_point3d focus_position;
			real_vector3d focus_offset;
			real_point2d view_offset;
			real focus_distance;
			real horizontal_field_of_view;
			real_vector3d forward;
			real_vector3d up;
		};
		real parameters[k_observer_real_parameters_count];
	};
	real_vector3d focus_velocity;
	byte focus_space[0x34];
	long relative_space_identifier;
	real field_of_view_override;
	real timer;
	union
	{
		struct
		{
			byte position_flags;
			byte focus_offset_flags;
			byte view_offset_flags;
			byte distance_flags;
			byte field_of_view_flags;
			byte orientation_flags;
		};
		byte parameter_flags[k_observer_parameters_count];
	};
	union
	{
		struct
		{
			real position_timer;
			real focus_offset_timer;
			real view_offset_timer;
			real distance_timer;
			real field_of_view_timer;
			real orientation_timer;
		};
		real parameter_timers[k_observer_parameters_count];
	};
};

struct s_camera_track_control_point
{
	real_vector3d position;
	real_quaternion orientation;
};

struct s_camera_track_definition
{
	unsigned long flags;
	tag_block control_points;
};

/* ---------- globals */

extern s_data_array *object_header_data;
extern s_data_array *player_data;

/* ---------- externals */

void *tag_get(unsigned long group_tag, long index);
void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size);
s_game_globals *scenario_get_game_globals(void);
void *datum_get(s_data_array *data, long index);
void *object_get_and_verify_type(long object_index, unsigned long valid_type_flags);
void *object_try_and_get_and_verify_type(long object_index, unsigned long valid_type_flags);
void object_get_velocities(long object_index, real_vector3d *linear_velocity, real_vector3d *angular_velocity);
void unit_get_camera_position(long unit_index, real_point3d *position);
bool unit_desires_tight_camera_track(long unit_index);
bool players_user_is_active(long user_index);
long player_index_from_user_index(long user_index);
void player_control_get_unit_camera_info(long user_index, s_unit_camera_info *camera_info);
real_euler_angles2d const *player_control_get_facing_angles(long user_index);
real observer_suggested_field_of_view(void);
void observer_validate_camera_command(s_observer_command *command);
bool external_get_vehicle_field_of_view(long user_index, real *field_of_view);
real_euler_angles2d *euler_angles2d_from_vector3d(real_euler_angles2d *result, real_vector3d const *v);
real_vector3d *vector3d_from_euler_angles2d(real_vector3d *result, real_euler_angles2d const *angles);
real_vector3d *generate_up_vector3d(real_vector3d const *forward, real_vector3d *up);
void quaternion_transform_point(real_quaternion const *q, real_point3d const *p, real_point3d *result);
real uniform_cubic_spline(real f0, real f1, real f2, real f3, real t0, real h, real t);

/* ---------- prototypes */

static s_unit_camera *unit_camera_get(long unit_index);
static void camera_track_splut(s_unit_camera const *camera, real t, real_vector3d *orientation_vector, real_vector3d *offset, bool use_secondary_camera_track);
static real compute_t_from_pitch(s_unit_camera const *camera, real desired_pitch, bool use_secondary_camera_track);

/* ---------- inline */

inline float fabs(float x)
{
	return (float)fabs((double)x);
}

/* ---------- code */

void following_camera_new(s_following_camera *camera)
{
	match_assert(THIS_FILE, 28, camera);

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
		object_header_datum const *parent_header = object_header_get(unit->object.parent_object_index);

		if (parent_header->type == _object_type_biped || parent_header->type == _object_type_vehicle)
		{
			unit_datum const *parent_unit = unit_get(unit->object.parent_object_index);
			unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 57, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (seat->flags.test(_unit_seat_driver_bit))
			{
				camera = &seat->camera;
			}
			else if (seat->flags.test(_unit_seat_invisible_bit))
			{
				camera = &seat->camera;
			}
			else if (seat->flags.test(_unit_seat_third_person_camera_bit))
			{
				camera = &seat->camera;
			}
		}
	}

	if (!camera)
	{
		camera = &match_assert_return(THIS_FILE, 70, unit_definition_get(unit->definition_index))->unit.camera;
	}

	return camera;
}

static void camera_track_splut(s_unit_camera const *camera, real t, real_vector3d *orientation_vector, real_vector3d *offset, bool use_secondary_camera_track)
{
	long desired_index = use_secondary_camera_track ? _unit_camera_track_tight : _unit_camera_track_loose;
	s_unit_camera_track *unit_camera_track = camera->unit_camera_tracks.count != 0
		? TAG_BLOCK_GET_ELEMENT(&camera->unit_camera_tracks, MIN(desired_index, camera->unit_camera_tracks.count - 1), s_unit_camera_track)
		: NULL;
	long camera_track_index = unit_camera_track && unit_camera_track->track.index != NONE
		? unit_camera_track->track.index
		: match_assert_return(THIS_FILE, 86, game_globals_get_camera(scenario_get_game_globals()))->default_unit_camera_track.index;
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
	real const min_delta = 0.0001f;

	match_assert(THIS_FILE, 158, (upper_t - lower_t) > min_delta);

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

	if (camera->initialized && (camera_info.unit_index != camera->unit_index || camera_info.seat_index != camera->seat_index))
	{
		result->timer = MAX(0.5f, result->timer);
	}

	camera->unit_index = camera_info.unit_index;
	camera->seat_index = camera_info.seat_index;

	long const user_index = controls->user_index;
	if (players_user_is_active(user_index))
	{
		player_datum const *player = player_get(player_index_from_user_index(user_index));

		if (player->unit_index != NONE)
		{
			unit_datum const *unit = unit_get(player->unit_index);

			if (unit->object.parent_object_index != NONE)
			{
				unit_datum const *parent_unit = (unit_datum *)object_try_and_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);

				if (parent_unit)
				{
					vehicle_definition *vehicle_definition = vehicle_definition_get(parent_unit->definition_index);
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 258, vehicle_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

					if (vehicle_definition->vehicle.type == _vehicle_type_turret || seat->flags.test(_unit_seat_third_person_camera_bit))
					{
						if (external_get_vehicle_field_of_view(0, &result->horizontal_field_of_view))
						{
							result->horizontal_field_of_view = PIN(result->horizontal_field_of_view, k_degrees_to_radians, 120.0f * k_degrees_to_radians);
						}
					}
				}
			}
		}
	}

	SET_FLAG(result->flags, _observer_command_field_of_view_override_bit, true);
	result->field_of_view_override = result->horizontal_field_of_view;
	if (camera->field_of_view != result->horizontal_field_of_view)
	{
		result->field_of_view_timer = 0.18f;
		result->field_of_view_flags = FLAG(_observer_time_valid_bit);
		camera->field_of_view = result->horizontal_field_of_view;
	}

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

		camera->distance_scale = PIN(controls->wheel_delta * wheel_scale + camera->distance_scale, 0.0f, 5.0f);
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
			match_assert(THIS_FILE, 359, fabs(magnitude3d(&result->forward)-1.0f) < 0.0001f);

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
