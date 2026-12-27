/* ---------- headers */

#include <stdio.h>
#include "cseries/cseries.h"
#include "cache/predicted_resources.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_windows.h"
#include "game/players.h"
#include "main/console.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

#define OBSERVER_SIGNATURE 'rad!'

enum
{
	_observer_line_positions = 0,
	_observer_line_velocities,
	_observer_line_accelerations,
	_observer_line_displacements,
	k_number_of_observer_lines
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\camera\\observer.cpp"

/* ---------- types */

struct observer_derivative
{
	union
	{
		struct
		{
			real_vector3d focus_position;
			real_vector3d focus_offset;
			real focus_distance;
			real field_of_view;
			real_vector3d rotation;
		};
		real n[k_observer_real_velocities_count];
	};
};

struct observer
{
	long header_signature;
	observer_command *pending_command;
	observer_command last_command;
	bool updated_for_frame;
	bool first_command;
	bool is_relative;
	observer_result result;
	union
	{
		struct
		{
			real_point3d focus_position;
			real_vector3d focus_offset;
			real focus_distance;
			real field_of_view;
			real_vector3d forward;
			real_vector3d up;
		};
		real positions[k_observer_real_parameters_count];
	};
	real_matrix4x3 focus_space;
	observer_derivative velocities;
	observer_derivative accelerations;
	real a[k_observer_real_velocities_count];
	real b[k_observer_real_velocities_count];
	real c[k_observer_real_velocities_count];
	real d[k_observer_real_velocities_count];
	real e[k_observer_real_velocities_count];
	real f[k_observer_real_velocities_count];
	observer_derivative displacements;
	long trailer_signature;
};

struct s_observer_globals
{
	real dtime;
	observer observers[k_number_of_users];
	bool first_call;
};

/* ---------- prototypes */

static observer *observer_get(long user_index);
static void observer_clear(observer *observer);
static void observer_update_command(long user_index);
static void observer_pass_time(long user_index);
static void observer_update_displacements(long user_index);
static void observer_update_polynomial(long user_index);
static void observer_update_accelerations(long user_index);
static void observer_update_velocities(long user_index);
static void observer_update_positions(long user_index);
static void observer_find_displacement(real const position0[], real const position1[], observer_derivative *displacement);
static void observer_rotational_displacement(real_vector3d const *forward0, real_vector3d const *up0, real_vector3d const *forward1, real_vector3d const *up1, real_vector3d *rotation);
static real_vector3d *vector_from_matrices4x3_internal(real_matrix4x3 const *a, real_matrix4x3 const *b, real_vector3d *rotation);
static void matrix4x3_rotation_to_quaternion_internal(real_matrix4x3 const *matrix, real_quaternion *quaternion);
static void observer_postcheck(long user_index);
static void observer_apply_rotational_displacement(real_vector3d const *rotational_displacement, real_vector3d *forward, real_vector3d *up);
static void observer_check_penetration(real_point3d *focus_position, real_vector3d const *forward, real_vector3d const *up, real *distance, real safe_distance);
static bool observer_collision_test_with_t(real_point3d const *p0, real_point3d const *p1, real *t, bool ignore_media);
static bool observer_collision_test_differential(real_point3d const *origin, real_point3d const *destination, real_vector3d const *differential_basis, real differential, real *t, bool ignore_media);

/* ---------- globals */

real g_camera_speed = 1.0f;
static short observer_parameter_real_counts[k_observer_parameters_count] = {3, 3, 1, 1, 6};
static short observer_parameter_derivative_real_counts[k_observer_parameters_count] = {3, 3, 1, 1, 3};

static real const observer_maximum_accelerations[k_observer_parameters_count] =
{
	1500.0f, 1500.0f, 100000.0f, 100000.0f, 100000.0f
};

static s_observer_globals observer_globals;

bool observer_meter_display;
status_line observer_meters[k_number_of_observer_lines];

/* ---------- code */

void observer_initialize(void)
{
	status_line_initialize(observer_meters, &observer_meter_display, NUMBEROF(observer_meters));
}

void observer_dispose(void)
{
}

void observer_initialize_for_new_map(void)
{
	observer_globals.first_call = true;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		observer *observer = observer_get(user_index);

		observer_clear(observer);
	}
}

static observer *observer_get(long user_index)
{
	match_assert(THIS_FILE, 122, user_index>=0 && user_index<k_number_of_users);

	return &observer_globals.observers[user_index];
}

void observer_dispose_from_old_map(void)
{
}

void observer_initialize_for_new_structure_bsp(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			observer *observer = observer_get(user_index);

			scenario_location_from_point(&observer->result.location, &observer->result.position);
		}
	}
}

void observer_dispose_from_old_structure_bsp(void)
{
}

void observer_set_camera(long user_index, observer_command *command)
{
	observer *observer = observer_get(user_index);

	match_assert_valid_observer_command(THIS_FILE, 262, command);

	observer->pending_command = command;
	observer->updated_for_frame = false;

	if (!observer->first_command)
	{
		observer->first_command = true;
		observer->pending_command->timer = 0.0f;
		SET_FLAG(observer->pending_command->flags, _observer_command_force_time_bit, true);
		csmemset(observer->pending_command->parameter_timers, 0, sizeof(observer->pending_command->parameter_timers));
	}
}

void observer_update(real dt)
{
	collision_log_begin_period(_collision_period_camera);

	observer_globals.dtime = dt * g_camera_speed;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			observer *observer = observer_get(user_index);

			match_assert(THIS_FILE, 295, observer->header_signature==OBSERVER_SIGNATURE && observer->trailer_signature==OBSERVER_SIGNATURE);
			match_assert(THIS_FILE, 296, !observer->updated_for_frame);

			observer->updated_for_frame = true;

			observer_update_command(user_index);

			if (observer_globals.dtime != 0.0f)
			{
				observer_pass_time(user_index);
			}

			observer_postcheck(user_index);

			if (observer_globals.first_call)
			{
				location new_location;

				scenario_location_from_point(&new_location, &observer->result.position);

				if (new_location.cluster_index != NONE)
				{
					render_visibility_predict_resources_for_pvs(new_location.cluster_index);
				}
			}

			match_assert(THIS_FILE, 310, observer->header_signature==OBSERVER_SIGNATURE && observer->trailer_signature==OBSERVER_SIGNATURE);
		}
	}

	observer_globals.first_call = false;

	collision_log_end_period();
}

observer_result const *observer_get_camera(long user_index)
{
	observer_result const *result = NULL;

	if (user_index != NONE)
	{
		observer const *observer = observer_get(user_index);

		result = &observer->result;

		match_assert(THIS_FILE, 330, observer->result.location.cluster_index>=NONE && observer->result.location.cluster_index<global_structure_bsp_get()->clusters.count);
	}

	return result;
}

bool observer_command_has_finished(long user_index)
{
	short parameter_index;
	observer const *observer = observer_get(user_index);

	if (observer->last_command.timer != 0.0f)
	{
		return false;
	}

	for (parameter_index = 0; parameter_index < k_observer_parameters_count; parameter_index++)
	{
		if (observer->last_command.parameter_timers[parameter_index] != 0.0f)
		{
			return false;
		}
	}

	return true;
}

void observer_up_from_forward(real_vector3d const *forward, real_vector3d *up)
{
	real_vector3d right;

	right.i = forward->j;
	right.j = -forward->i;
	right.k = 0.0f;

	if (normalize3d(&right) == 0.0f)
	{
		right.i = 1.0f;
		right.j = right.k = 0.0f;
	}

	cross_product3d(&right, forward, up);
}

real observer_default_field_of_view(void)
{
	return DEFAULT_HORIZONTAL_FIELD_OF_VIEW;
}

static void observer_clear(observer *observer)
{
	observer->forward = *global_forward3d;
	observer->up = *global_up3d;
	observer->field_of_view = observer_default_field_of_view();

	observer->result.position = *global_origin3d;
	observer->result.location.cluster_index = NONE;
	observer->result.location.leaf_index = NONE;
	observer->result.velocity = *global_zero_vector3d;
	observer->result.forward = *global_forward3d;
	observer->result.up = *global_up3d;
	observer->result.horizontal_field_of_view = observer_default_field_of_view();

	csmemset(&observer->last_command, 0, sizeof(observer->last_command));
	observer->last_command.forward = observer->forward;
	observer->last_command.up = observer->up;
	observer->last_command.horizontal_field_of_view = observer->field_of_view;

	observer->trailer_signature = OBSERVER_SIGNATURE;
	observer->header_signature = OBSERVER_SIGNATURE;
	observer->updated_for_frame = true;
	observer->first_command = false;
	observer->is_relative = false;
}

static void observer_update_command(long user_index)
{
	observer *observer = observer_get(user_index);
	real *pending_command_times = observer->pending_command->parameter_timers;
	real const *last_command_times = observer->last_command.parameter_timers;
	byte const *pending_command_flags = observer->pending_command->parameter_flags;

	match_assert_valid_observer_command(THIS_FILE, 418, observer->pending_command);

	if (TEST_BIT(observer->pending_command->flags, _observer_command_valid_bit))
	{
		for (short parameter_index = 0; parameter_index < k_observer_parameters_count; parameter_index++)
		{
			if (TEST_BIT(*pending_command_flags, _observer_time_valid_bit))
			{
				if (!TEST_BIT(*pending_command_flags, _observer_time_force_bit) && *pending_command_times < *last_command_times)
				{
					*pending_command_times = MIN(*last_command_times, 2.0f);
				}
			}
			else if (observer->pending_command->timer < *last_command_times && !TEST_BIT(observer->pending_command->flags, _observer_command_force_time_bit))
			{
				*pending_command_times = MIN(*last_command_times, 2.0f);
			}
			else
			{
				*pending_command_times = observer->pending_command->timer;
			}

			pending_command_times++;
			last_command_times++;
			pending_command_flags++;
		}

		if (observer->is_relative || TEST_BIT(observer->pending_command->flags, _observer_command_relative_bit))
		{
			if (TEST_BIT(observer->pending_command->flags, _observer_command_relative_bit) != observer->is_relative ||
				observer->pending_command->relative_space_identifier != observer->last_command.relative_space_identifier)
			{
				real_matrix4x3 old_to_new_transform;

				if (TEST_BIT(observer->pending_command->flags, _observer_command_relative_bit))
				{
					match_assert_valid_real_matrix4x3(THIS_FILE, 472, &observer->pending_command->focus_space);
					matrix4x3_inverse(&observer->pending_command->focus_space, &old_to_new_transform);
				}
				else
				{
					old_to_new_transform = *global_identity4x3;
				}

				if (observer->is_relative)
				{
					match_assert_valid_real_matrix4x3(THIS_FILE, 482, &observer->focus_space);
					matrix4x3_multiply(&old_to_new_transform, &observer->focus_space, &old_to_new_transform);
				}

				match_assert_valid_real_matrix4x3(THIS_FILE, 486, &old_to_new_transform);

				matrix4x3_transform_point(&old_to_new_transform, &observer->focus_position, &observer->focus_position);
				matrix4x3_transform_vector(&old_to_new_transform, &observer->forward, &observer->forward);
				matrix4x3_transform_vector(&old_to_new_transform, &observer->up, &observer->up);
				matrix4x3_transform_vector(&old_to_new_transform, &observer->velocities.focus_position, &observer->velocities.focus_position);
				matrix4x3_transform_vector(&old_to_new_transform, &observer->velocities.rotation, &observer->velocities.rotation);
				matrix4x3_transform_vector(&old_to_new_transform, &observer->accelerations.focus_position, &observer->accelerations.focus_position);
				matrix4x3_transform_vector(&old_to_new_transform, &observer->accelerations.rotation, &observer->accelerations.rotation);
				matrix4x3_transform_vector(&old_to_new_transform, &observer->displacements.focus_position, &observer->displacements.focus_position);
				matrix4x3_transform_vector(&old_to_new_transform, &observer->displacements.rotation, &observer->displacements.rotation);
			}

			observer->is_relative = TEST_BIT(observer->pending_command->flags, _observer_command_relative_bit);

			if (observer->is_relative)
			{
				observer->focus_space = observer->pending_command->focus_space;
			}
		}

		observer->last_command = *observer->pending_command;
	}
}

static void observer_pass_time(long user_index)
{
	short parameter_index;
	observer *observer = observer_get(user_index);
	real *timers = observer->last_command.parameter_timers;

	if (!TEST_BIT(observer->pending_command->flags, _observer_command_freeze_camera_bit))
	{
		observer_update_displacements(user_index);
		observer_update_polynomial(user_index);
		observer_update_accelerations(user_index);
		observer_update_velocities(user_index);
		observer_update_positions(user_index);

		for (parameter_index = 0; parameter_index < k_observer_parameters_count; parameter_index++, timers++)
		{
			*timers = MAX(*timers - observer_globals.dtime, 0.0f);
		}
	}
}

static void observer_update_displacements(long user_index)
{
	observer *observer = observer_get(user_index);

	observer_find_displacement(observer->positions, observer->last_command.parameters, &observer->displacements);
}

static void observer_update_polynomial(long user_index)
{
	short parameter_index;
	observer *observer = observer_get(user_index);

	real const *accelerations = observer->accelerations.n;
	real const *displacements = observer->displacements.n;
	real const *velocities = observer->velocities.n;
	real *a = observer->a;
	real *b = observer->b;
	real *c = observer->c;
	real *d = observer->d;
	real *e = observer->e;
	real *f = observer->f;
	real const *times = observer->last_command.parameter_timers;

	match_assert_valid_observer_command(THIS_FILE, 632, &observer->last_command);

	for (parameter_index = 0; parameter_index < k_observer_parameters_count; parameter_index++)
	{
		if (TEST_BIT(observer->last_command.flags, _observer_command_valid_bit) && *times > observer_globals.dtime)
		{
			short real_index;
			real oo_t = 1.0f / *times;
			real oo_t2 = oo_t * oo_t;
			real oo_t3 = oo_t2 * oo_t;
			real oo_t4 = oo_t3 * oo_t;
			real oo_t5 = oo_t4 * oo_t;

			for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
			{
				a[real_index] = -6.0f * oo_t5 * displacements[real_index] + -3.0f * oo_t4 * velocities[real_index] + 0.5f * oo_t3 * accelerations[real_index];
				b[real_index] = 15.0f * oo_t4 * displacements[real_index] + 7.0f * oo_t3 * velocities[real_index] + -1.0f * oo_t2 * accelerations[real_index];
				c[real_index] = -10.0f * oo_t3 * displacements[real_index] + -4.0f * oo_t2 * velocities[real_index] + 0.5f * oo_t * accelerations[real_index];
				d[real_index] = 0.0f;
				e[real_index] = 0.0f;
				f[real_index] = displacements[real_index];

				if (parameter_index == _observer_focus_position && !observer->is_relative)
				{
					real desired_velocity = observer->last_command.focus_velocity.n[real_index] * 30.0f;

					a[real_index] -= 3.0f * desired_velocity * oo_t4;
					b[real_index] += 8.0f * desired_velocity * oo_t3;
					c[real_index] -= 6.0f * desired_velocity * oo_t2;
					e[real_index] += desired_velocity;
				}
			}
		}

		accelerations += observer_parameter_derivative_real_counts[parameter_index];
		displacements += observer_parameter_derivative_real_counts[parameter_index];
		velocities += observer_parameter_derivative_real_counts[parameter_index];
		a += observer_parameter_derivative_real_counts[parameter_index];
		b += observer_parameter_derivative_real_counts[parameter_index];
		c += observer_parameter_derivative_real_counts[parameter_index];
		d += observer_parameter_derivative_real_counts[parameter_index];
		e += observer_parameter_derivative_real_counts[parameter_index];
		f += observer_parameter_derivative_real_counts[parameter_index];
		times++;
	}
}

static void observer_update_accelerations(long user_index)
{
	short parameter_index;
	observer *observer = observer_get(user_index);

	real *accelerations = observer->accelerations.n;
	real *displacements = observer->displacements.n;
	real *velocities = observer->velocities.n;
	real *a = observer->a;
	real *b = observer->b;
	real *c = observer->c;
	real *d = observer->d;
	real *e = observer->e;
	real *f = observer->f;
	real *times = observer->last_command.parameter_timers;

	for (parameter_index = 0; parameter_index < k_observer_parameters_count; parameter_index++)
	{
		real t = *times - observer_globals.dtime;

		if (t > 0.0f)
		{
			short real_index;
			real t2 = t * t;
			real t3 = t2 * t;

			for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
			{
				accelerations[real_index] = 20.0f * a[real_index] * t3 + 12.0f * b[real_index] * t2 + 6.0f * c[real_index] * t + 2.0f * d[real_index];

				if (accelerations[real_index] > observer_maximum_accelerations[parameter_index] || accelerations[real_index] < -observer_maximum_accelerations[parameter_index])
				{
					for (short other_parameter_index = 0; other_parameter_index < k_observer_parameters_count; other_parameter_index++)
					{
						if (other_parameter_index != parameter_index && observer->last_command.parameter_timers[other_parameter_index] == *times)
						{
							observer->last_command.parameter_timers[other_parameter_index] = 0.0f;
						}
					}

					*times = 0.0f;
				}
			}
		}
		else
		{
			csmemset(accelerations, 0, observer_parameter_derivative_real_counts[parameter_index] * sizeof(real));
		}

		accelerations += observer_parameter_derivative_real_counts[parameter_index];
		displacements += observer_parameter_derivative_real_counts[parameter_index];
		velocities += observer_parameter_derivative_real_counts[parameter_index];
		a += observer_parameter_derivative_real_counts[parameter_index];
		b += observer_parameter_derivative_real_counts[parameter_index];
		c += observer_parameter_derivative_real_counts[parameter_index];
		d += observer_parameter_derivative_real_counts[parameter_index];
		e += observer_parameter_derivative_real_counts[parameter_index];
		f += observer_parameter_derivative_real_counts[parameter_index];
		times++;
	}
}

static void observer_update_velocities(long user_index)
{
	short parameter_index;
	observer *observer = observer_get(user_index);

	real *velocities = observer->velocities.n;
	real const *displacements = observer->displacements.n;
	real *a = observer->a;
	real *b = observer->b;
	real *c = observer->c;
	real *d = observer->d;
	real *e = observer->e;
	real *f = observer->f;
	real *times = observer->last_command.parameter_timers;
	unsigned char const *flags = observer->last_command.parameter_flags;
	real one_over_dtime = 1.0 / observer_globals.dtime;

	for (parameter_index = 0; parameter_index < k_observer_parameters_count; parameter_index++)
	{
		real t = *times - observer_globals.dtime;

		if (t > 0.0f)
		{
			short real_index;
			real t2 = t * t;
			real t3 = t2 * t;
			real t4 = t3 * t;

			for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
			{
				velocities[real_index] = 5.0f * a[real_index] * t4 + 4.0f * b[real_index] * t3 + 3.0f * c[real_index] * t2 + 2.0f * d[real_index] * t + e[real_index];
			}
		}
		else if (TEST_BIT(observer->last_command.flags, _observer_command_valid_bit)
			&& (TEST_BIT(*flags, _observer_time_force_bit) || TEST_BIT(observer->last_command.flags, _observer_command_force_time_bit)))
		{
			csmemset(velocities, 0, observer_parameter_derivative_real_counts[parameter_index] * sizeof(real));
		}
		else if (TEST_BIT(observer->last_command.flags, _observer_command_valid_bit))
		{
			for (short real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
			{
				velocities[real_index] = -displacements[real_index] * one_over_dtime;
			}
		}

		displacements += observer_parameter_derivative_real_counts[parameter_index];
		velocities += observer_parameter_derivative_real_counts[parameter_index];
		a += observer_parameter_derivative_real_counts[parameter_index];
		b += observer_parameter_derivative_real_counts[parameter_index];
		c += observer_parameter_derivative_real_counts[parameter_index];
		d += observer_parameter_derivative_real_counts[parameter_index];
		e += observer_parameter_derivative_real_counts[parameter_index];
		f += observer_parameter_derivative_real_counts[parameter_index];
		times++;
		flags++;
	}
}

static void observer_update_positions(long user_index)
{
	short parameter_index;
	observer *observer = observer_get(user_index);
	observer_derivative new_camera_displacements;

	real *positions = observer->positions;
	real *camera_displacements = new_camera_displacements.n;
	real const *velocities = observer->velocities.n;
	real const *command_positions = observer->last_command.parameters;
	real *a = observer->a;
	real *b = observer->b;
	real *c = observer->c;
	real *d = observer->d;
	real *e = observer->e;
	real *f = observer->f;
	real *times = observer->last_command.parameter_timers;

	for (parameter_index = 0; parameter_index < k_observer_real_velocities_count; parameter_index++)
	{
		match_assert_valid_real(THIS_FILE, 887, observer->velocities.n[parameter_index]);
	}

	for (parameter_index = 0; parameter_index < k_observer_parameters_count; parameter_index++)
	{
		real t = *times - observer_globals.dtime;

		if (t > 0.0f || !TEST_BIT(observer->last_command.flags, _observer_command_valid_bit))
		{
			short real_index;

			if (t > 0.0f)
			{
				real t2 = t * t;
				real t3 = t2 * t;
				real t4 = t3 * t;
				real t5 = t4 * t;

				for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
				{
					camera_displacements[real_index] = a[real_index] * t5 + b[real_index] * t4 + c[real_index] * t3 + d[real_index] * t2 + e[real_index] * t + f[real_index];
				}
			}
			else
			{
				for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
				{
					camera_displacements[real_index] = -velocities[real_index] * observer_globals.dtime;
				}
			}

			if (parameter_index < k_observer_cartesian_parameters_count)
			{
				for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
				{
					positions[real_index] += camera_displacements[real_index];
				}
			}
			else
			{
				observer_apply_rotational_displacement(
					(real_vector3d const *)camera_displacements,
					(real_vector3d *)positions,
					(real_vector3d *)(positions + 3));
			}
		}
		else
		{
			for (short real_index = 0; real_index < observer_parameter_real_counts[parameter_index]; real_index++)
			{
				positions[real_index] = command_positions[real_index];
			}
		}

		positions += observer_parameter_real_counts[parameter_index];
		command_positions += observer_parameter_real_counts[parameter_index];
		velocities += observer_parameter_derivative_real_counts[parameter_index];
		camera_displacements += observer_parameter_derivative_real_counts[parameter_index];
		a += observer_parameter_derivative_real_counts[parameter_index];
		b += observer_parameter_derivative_real_counts[parameter_index];
		c += observer_parameter_derivative_real_counts[parameter_index];
		d += observer_parameter_derivative_real_counts[parameter_index];
		e += observer_parameter_derivative_real_counts[parameter_index];
		f += observer_parameter_derivative_real_counts[parameter_index];
		times++;
	}

	positions = &observer->positions[k_observer_cartesian_reals_count];

	for (parameter_index = k_observer_cartesian_parameters_count; parameter_index < k_observer_parameters_count; parameter_index++)
	{
		real_vector3d *forward = (real_vector3d *)positions;
		real_vector3d *up = (real_vector3d *)(positions + 3);

		if (!valid_real_vector3d_axes2(forward, up))
		{
			real_vector3d left;

			cross_product3d(up, forward, &left);
			cross_product3d(forward, &left, up);
			normalize3d(forward);
			normalize3d(up);
		}

		positions += observer_parameter_real_counts[parameter_index];
	}
}

static void observer_find_displacement(real const position0[], real const position1[], observer_derivative *displacement)
{
	real *d = displacement->n;
	short parameter_index;

	for (parameter_index = 0; parameter_index < k_observer_cartesian_reals_count; parameter_index++)
	{
		*d++ = *position1++ - *position0++;
	}

	for (; parameter_index < k_observer_real_parameters_count; parameter_index += k_observer_polar_reals_count)
	{
		observer_rotational_displacement(
			(real_vector3d const *)position0,
			(real_vector3d const *)(position0 + 3),
			(real_vector3d const *)position1,
			(real_vector3d const *)(position1 + 3),
			(real_vector3d *)d);
		position0 += k_observer_polar_reals_count;
		position1 += k_observer_polar_reals_count;
		d += k_observer_polar_velocities_count;
	}
}

static void observer_rotational_displacement(real_vector3d const *forward0, real_vector3d const *up0, real_vector3d const *forward1, real_vector3d const *up1, real_vector3d *rotation)
{
	real_matrix4x3 orientation_matrix0;
	real_matrix4x3 orientation_matrix1;

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1106, forward0, up0);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1107, forward1, up1);

	matrix4x3_rotation_from_vectors(&orientation_matrix0, forward0, up0);
	matrix4x3_rotation_from_vectors(&orientation_matrix1, forward1, up1);
	vector_from_matrices4x3_internal(&orientation_matrix0, &orientation_matrix1, rotation);
}

static real_vector3d *vector_from_matrices4x3_internal(real_matrix4x3 const *a, real_matrix4x3 const *b, real_vector3d *rotation)
{
	real_matrix4x3 b_inverse;
	real_matrix4x3 displacement_rotation_matrix;
	real_quaternion displacement_rotation_quaternion;
	real angle;

	matrix4x3_inverse(b, &b_inverse);
	matrix4x3_multiply(a, &b_inverse, &displacement_rotation_matrix);
	matrix4x3_rotation_to_quaternion_internal(&displacement_rotation_matrix, &displacement_rotation_quaternion);
	quaternion_to_angle_and_vector(&displacement_rotation_quaternion, &angle, rotation);
	scale_vector3d(rotation, angle, rotation);

	return rotation;
}

static void matrix4x3_rotation_to_quaternion_internal(real_matrix4x3 const *matrix, real_quaternion *quaternion)
{
	real trace = matrix->matrix3x3.n[0][0] + matrix->matrix3x3.n[1][1] + matrix->matrix3x3.n[2][2];
	real s;

	if (trace > 0.0f)
	{
		s = square_root(trace + 1.0f);
		quaternion->w = s / 2.0f;
		s = 0.5f / s;
		quaternion->v.i = (matrix->matrix3x3.n[2][1] - matrix->matrix3x3.n[1][2]) * s;
		quaternion->v.j = (matrix->matrix3x3.n[0][2] - matrix->matrix3x3.n[2][0]) * s;
		quaternion->v.k = (matrix->matrix3x3.n[1][0] - matrix->matrix3x3.n[0][1]) * s;
	}
	else
	{
		static short next_field[3] = { 1, 2, 0 };
		short i = 0;
		short j;
		short k;
		real q[3];

		if (matrix->matrix3x3.n[1][1] > matrix->matrix3x3.n[0][0])
		{
			i = 1;
		}

		if (matrix->matrix3x3.n[2][2] > matrix->matrix3x3.n[i][i])
		{
			i = 2;
		}

		j = next_field[i];
		k = next_field[j];

		s = square_root(matrix->matrix3x3.n[i][i] - (matrix->matrix3x3.n[j][j] + matrix->matrix3x3.n[k][k]) + 1.0f);
		q[i] = s * 0.5f;
		if (s != 0.0f)
		{
			s = 0.5f / s;
		}

		q[j] = (matrix->matrix3x3.n[j][i] + matrix->matrix3x3.n[i][j]) * s;
		q[k] = (matrix->matrix3x3.n[k][i] + matrix->matrix3x3.n[i][k]) * s;
		quaternion->w = (matrix->matrix3x3.n[k][j] - matrix->matrix3x3.n[j][k]) * s;
		quaternion->v.i = q[0];
		quaternion->v.j = q[1];
		quaternion->v.k = q[2];
	}
}

static void observer_apply_rotational_displacement(real_vector3d const *rotational_displacement, real_vector3d *forward, real_vector3d *up)
{
	real_vector3d axis_of_rotation = *rotational_displacement;
	real theta = normalize3d(&axis_of_rotation);

	if (theta != 0.0f)
	{
		real sine_theta = sine(theta);
		real cosine_theta = cosine(theta);

		rotate_vector_about_axis(forward, &axis_of_rotation, sine_theta, cosine_theta);
		rotate_vector_about_axis(up, &axis_of_rotation, sine_theta, cosine_theta);
	}
}

static void observer_postcheck(long user_index)
{
	observer *observer = observer_get(user_index);
	real_point3d focus_position = observer->focus_position;
	real focus_distance = PIN(observer->focus_distance, 0.0f, REAL_MAX);
	real_vector2d camera_horizontal;

	match_assert(THIS_FILE, 1166, valid_world_real_point3d(&focus_position));
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1167, &observer->forward, &observer->up);
	match_assert(THIS_FILE, 1168, valid_world_real_point3d((real_point3d *) &observer->focus_offset));
	match_assert(THIS_FILE, 1169, valid_focus_distance(focus_distance));

	observer->field_of_view = PIN(observer->field_of_view, 0.001f, 0.5f * _pi);
	focus_position.x = PIN(focus_position.x, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	focus_position.y = PIN(focus_position.y, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	focus_position.z = PIN(focus_position.z, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	focus_distance = PIN(focus_distance, 0.0f, MAXIMUM_WORLD_COORDINATE);

	camera_horizontal.i = observer->forward.i;
	camera_horizontal.j = observer->forward.j;
	normalize2d(&camera_horizontal);

	focus_position.x = observer->focus_offset.i * camera_horizontal.i + observer->focus_offset.j * camera_horizontal.j + focus_position.x;
	focus_position.y = observer->focus_offset.i * camera_horizontal.j - observer->focus_offset.j * camera_horizontal.i + focus_position.y;
	focus_position.z = focus_position.z + observer->focus_offset.k;

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1190, &observer->forward, &observer->up);
	match_assert(THIS_FILE, 1191, valid_field_of_view(observer->field_of_view));

	observer->result.velocity.i = -observer->velocities.focus_position.i;
	observer->result.velocity.j = -observer->velocities.focus_position.j;
	observer->result.velocity.k = -observer->velocities.focus_position.k;
	observer->result.forward = observer->forward;
	observer->result.up = observer->up;
	observer->result.horizontal_field_of_view = observer->field_of_view;

	if (observer->is_relative)
	{
		matrix4x3_transform_point(&observer->focus_space, &focus_position, &focus_position);
		matrix4x3_transform_vector(&observer->focus_space, &observer->result.velocity, &observer->result.velocity);
		matrix4x3_transform_vector(&observer->focus_space, &observer->result.forward, &observer->result.forward);
		matrix4x3_transform_vector(&observer->focus_space, &observer->result.up, &observer->result.up);

		match_assert_valid_real_vector3d_axes2(THIS_FILE, 1209, &observer->result.forward, &observer->result.up);

		point_from_line3d((real_point3d *)&observer->result.velocity, &observer->last_command.focus_velocity, 30.0f, (real_point3d *)&observer->result.velocity);
	}

	if (!TEST_BIT(observer->last_command.flags, _observer_command_ignore_obstructions_bit) && focus_distance != 0.0f)
	{
		observer_check_penetration(&focus_position, &observer->result.forward, &observer->result.up, &focus_distance, 0.02f);
	}

	observer->result.position.x = focus_position.x - focus_distance * observer->result.forward.i;
	observer->result.position.y = focus_position.y - focus_distance * observer->result.forward.j;
	observer->result.position.z = focus_position.z - focus_distance * observer->result.forward.k;

	match_assert(THIS_FILE, 1244, valid_world_real_point3d(&observer->result.position));

	observer->result.position.x = PIN(observer->result.position.x, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	observer->result.position.y = PIN(observer->result.position.y, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	observer->result.position.z = PIN(observer->result.position.z, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);

	{
		location new_location;

		scenario_location_from_point(&new_location, &observer->result.position);

		if (new_location.cluster_index != NONE)
		{
			if (new_location.cluster_index != observer->result.location.cluster_index)
			{
				render_visibility_predict_resources_for_cluster(new_location.cluster_index);
			}

			observer->result.location = new_location;
		}
	}

	{
		real water_depth = scenario_location_water_depth(&observer->result.location, &observer->result.position);
		real const water_clearance = 0.05f;

		if (fabs(water_depth) < water_clearance)
		{
			if (water_depth > 0.0f)
			{
				observer->result.position.z = observer->result.position.z - (water_clearance - water_depth);
			}
			else
			{
				observer->result.position.z = water_clearance + water_depth + observer->result.position.z;
			}
		}
	}

	if (user_index == players_first_active_user())
	{
		sprintf(observer_meters[_observer_line_positions].text, "positions: p (%.2f, %.2f, %.2f) f (%.2f, %.2f, %.2f) u (%.2f, %.2f, %.2f), fo (%.2f, %.2f, %.2f)",
			observer->focus_position.x, observer->focus_position.y, observer->focus_position.z,
			observer->forward.i, observer->forward.j, observer->forward.k,
			observer->up.i, observer->up.j, observer->up.k,
			observer->focus_offset.i, observer->focus_offset.j, observer->focus_offset.k);
		sprintf(observer_meters[_observer_line_velocities].text, "velocities: v (%.2f, %.2f, %.2f) r (%.2f, %.2f, %.2f), fo (%.2f, %.2f, %.2f)",
			observer->velocities.focus_position.i, observer->velocities.focus_position.j, observer->velocities.focus_position.k,
			observer->velocities.rotation.i, observer->velocities.rotation.j, observer->velocities.rotation.k,
			observer->velocities.focus_offset.i, observer->velocities.focus_offset.j, observer->velocities.focus_offset.k);
		sprintf(observer_meters[_observer_line_accelerations].text, "accelerations: a (%.2f, %.2f, %.2f) r (%.2f, %.2f, %.2f), fo (%.2f, %.2f, %.2f)",
			observer->accelerations.focus_position.i, observer->accelerations.focus_position.j, observer->accelerations.focus_position.k,
			observer->accelerations.rotation.i, observer->accelerations.rotation.j, observer->accelerations.rotation.k,
			observer->accelerations.focus_offset.i, observer->accelerations.focus_offset.j, observer->accelerations.focus_offset.k);
		sprintf(observer_meters[_observer_line_displacements].text, "displacements: p (%.2f, %.2f, %.2f) r (%.2f, %.2f, %.2f), fo (%.2f, %.2f, %.2f)",
			observer->displacements.focus_position.i, observer->displacements.focus_position.j, observer->displacements.focus_position.k,
			observer->displacements.rotation.i, observer->displacements.rotation.j, observer->displacements.rotation.k,
			observer->displacements.focus_offset.i, observer->displacements.focus_offset.j, observer->displacements.focus_offset.k);
	}
}

static void observer_check_penetration(real_point3d *focus_position, real_vector3d const *forward, real_vector3d const *up, real *distance, real safe_distance)
{
	real safe_t = 1.0f;
	real_vector3d camera_ray;
	real_point3d camera_point;
	location location;
	bool underwater;

	scenario_location_from_point(&location, focus_position);
	underwater = scenario_location_underwater(&location, focus_position, NULL);

	camera_ray.i = -(*distance + safe_distance) * forward->i;
	camera_ray.j = -(*distance + safe_distance) * forward->j;
	camera_ray.k = -(*distance + safe_distance) * forward->k;
	camera_point.x = focus_position->x + camera_ray.i;
	camera_point.y = focus_position->y + camera_ray.j;
	camera_point.z = focus_position->z + camera_ray.k;

	observer_collision_test_with_t(focus_position, &camera_point, &safe_t, underwater);

	{
		static real const sine_region_angle = 0.174f;

		real_vector3d camera_region_basis[2];
		short direction_index;
		real minimum_t = safe_t;
		real_vector3d const *minimum_basis_vector = NULL;
		real basis_length = sine_region_angle * *distance;
		real minimum_sign;

		camera_region_basis[0] = *up;
		cross_product3d(up, forward, &camera_region_basis[1]);
		camera_region_basis[0].i = camera_region_basis[0].i * basis_length;
		camera_region_basis[0].j = camera_region_basis[0].j * basis_length;
		camera_region_basis[0].k = camera_region_basis[0].k * basis_length;
		camera_region_basis[1].i = camera_region_basis[1].i * basis_length;
		camera_region_basis[1].j = camera_region_basis[1].j * basis_length;
		camera_region_basis[1].k = camera_region_basis[1].k * basis_length;

		for (direction_index = 0; direction_index < 4; direction_index++)
		{
			real sign = (direction_index & 2) ? 1 : -1;
			real t;

			if (observer_collision_test_differential(focus_position, &camera_point, &camera_region_basis[direction_index & 1], sign, &t, underwater) && t < minimum_t)
			{
				minimum_t = t;
				minimum_basis_vector = &camera_region_basis[direction_index & 1];
				minimum_sign = sign;
			}
		}

		if (minimum_basis_vector)
		{
			real minimum_differential;
			real near_bound = 0.0f;
			real far_bound = minimum_sign;
			real near_bound_t = safe_t;
			real far_bound_t = minimum_t;
			short bisection_count = 0;
			short const bisection_limit = 10;
			real const epsilon = 0.1f;

			for (bisection_count = 0; bisection_count < bisection_limit; bisection_count++)
			{
				real midpoint = (near_bound + far_bound) * 0.5f;
				real t;
				bool collided = observer_collision_test_differential(focus_position, &camera_point, minimum_basis_vector, midpoint, &t, underwater);

				if (collided && fabs(t - far_bound_t) < epsilon)
				{
					far_bound = midpoint;
					far_bound_t = t;
				}
				else
				{
					near_bound = midpoint;
					near_bound_t = collided ? t : 1.0f;
				}
			}

			minimum_differential = ABS(near_bound_t < far_bound_t ? near_bound : far_bound);
			safe_t = minimum_differential * safe_t + (1.0f - minimum_differential) * minimum_t;
		}
	}

	*distance = *distance * safe_t;
}

static bool observer_collision_test_with_t(real_point3d const *p0, real_point3d const *p1, real *t, bool ignore_media)
{
	collision_result collision;
	unsigned long flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_media_bit) | FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_scenery_bit);
	bool result = false;

	if (ignore_media)
	{
		SET_BIT(flags, _collision_test_media_bit, false);
	}

	collision_log_begin_user(THIS_FILE, 1449, _collision_user_observer);

	if (collision_test_line(flags, p0, p1, NONE, &collision))
	{
		*t = collision.t;
		result = true;
	}

	collision_log_end_user(THIS_FILE, 1455);

	return result;
}

static bool observer_collision_test_differential(real_point3d const *origin, real_point3d const *destination, real_vector3d const *differential_basis, real differential, real *t, bool ignore_media)
{
	real_point3d destination_plus_d;

	point_from_line3d(destination, differential_basis, differential, &destination_plus_d);

	return observer_collision_test_with_t(origin, &destination_plus_d, t, ignore_media);
}

void observer_obsolete_position(long user_index)
{
	observer *observer = observer_get(user_index);
	observer_clear(observer);
}
