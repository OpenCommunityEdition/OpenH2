/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "effects/player_effects.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "main/console.h"
#include "main/main_render.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\camera\\observer.cpp"

enum
{
	OBSERVER_SIGNATURE = 'rad!'
};

enum
{
	_observer_line_positions = 0,
	_observer_line_velocities,
	_observer_line_accelerations,
	_observer_line_displacements,
	k_number_of_observer_lines
};

static real const k_observer_default_aspect_ratio = 4.0f / 3.0f;
static real const k_world_min = -50000.0f;
static real const k_world_max = 50000.0f;
static real const k_distance_min = 0.0f;
static real const k_time_min = 0.0f;
static real const k_time_max = 3600.0f;
static real const k_maximum_time_extension = 2.0f;
static real const k_safe_distance = 0.02f;

/* ---------- types */

struct s_observer_derivative
{
	union
	{
		struct
		{
			real_vector3d focus_position;
			real_vector3d focus_offset;
			real_vector2d view_offset;
			real focus_distance;
			real field_of_view;
			real_vector3d rotation;
		};
		real n[k_observer_real_velocities_count];
	};
};

struct s_observer
{
	long header_signature;
	s_observer_command *pending_command;
	s_observer_command last_command;
	bool updated_for_frame;
	bool first_command;
	bool is_relative;
	s_observer_result result;
	union
	{
		struct
		{
			real_point3d focus_position;
			real_vector3d focus_offset;
			real_vector2d view_offset;
			real focus_distance;
			real horizontal_field_of_view;
			real_vector3d forward;
			real_vector3d up;
		};
		real positions[k_observer_real_parameters_count];
	};
	real_matrix4x3 focus_space;
	s_observer_derivative velocities;
	s_observer_derivative accelerations;
	real a[k_observer_real_velocities_count];
	real b[k_observer_real_velocities_count];
	real c[k_observer_real_velocities_count];
	real d[k_observer_real_velocities_count];
	real e[k_observer_real_velocities_count];
	real f[k_observer_real_velocities_count];
	s_observer_derivative displacements;
	long trailer_signature;
};

struct s_observer_globals
{
	real dtime;
	s_observer observers[k_number_of_users];
	bool first_call;
	bool bsp_lightmap_block_requested_for_next_tick;
	bool full_block_requested_for_next_tick;
};

/* Part of the saved game. */
struct s_observer_gamestate_globals
{
	long structure_bsp_index;
	long cluster_indices[k_number_of_users];
};

/* ---------- prototypes */

#ifdef DEBUG
static s_observer *observer_get(long user_index);
#else
#define observer_get(user_index) (&observer_globals.observers[user_index])
#endif
static void observer_clear_all(void);
static void observer_apply_camera_effect(long user_index);
static void observer_clear(s_observer *observer);
static void observer_result_clear(s_observer_result *result);
static void observer_command_clear(s_observer_command *command);
static void observer_update_command(long user_index);
static void observer_pass_time(long user_index);
static void observer_update_displacements(long user_index);
static void observer_update_polynomial(long user_index);
static void observer_update_accelerations(long user_index);
static void observer_update_velocities(long user_index);
static void observer_update_positions(long user_index);
static void observer_find_displacement(real const position0[], real const position1[], s_observer_derivative *displacement);
static void observer_rotational_displacement(real_vector3d const *forward0, real_vector3d const *up0, real_vector3d const *forward1, real_vector3d const *up1, real_vector3d *rotation);
static void observer_apply_rotational_displacement(real_vector3d const *rotational_displacement, real_vector3d *forward, real_vector3d *up);
static void observer_postcheck(long user_index);
static void predict_cluster_safe(long cluster_index);
static void observer_check_penetration(real_point3d *focus_position, real_vector3d const *forward, real_vector3d const *up, real *distance, real safe_distance);
static bool observer_collision_test_with_t(real_point3d const *p0, real_point3d const *p1, real *t, bool ignore_media);
static bool observer_collision_test_differential(real_point3d const *origin, real_point3d const *destination, real_vector3d const *differential_basis, real differential, real *t, bool ignore_media);
static void observer_result_compute_parameters(s_observer_result *in_out_observer_result);

/* ---------- globals */

static short observer_parameter_real_counts[k_observer_parameters_count] = {3, 3, 2, 1, 1, 6};
static short observer_parameter_derivative_real_counts[k_observer_parameters_count] = {3, 3, 2, 1, 1, 3};

static real const observer_maximum_accelerations[k_observer_parameters_count] =
{
	1500.0f, 1500.0f, 1500.0f, 100000.0f, 100000.0f, 100000.0f
};

static s_observer_globals observer_globals;
static s_observer_gamestate_globals *observer_gamestate_globals;

real g_camera_speed = 1.0f;
char const *k_global_camera_parameters_name = "definitions";
bool observer_meter_display;
bool g_debug_observer_render;
s_status_line observer_meters[k_number_of_observer_lines];

static real k_distance_max = k_world_max;

/* ---------- code */

void observer_initialize(void)
{
	observer_gamestate_globals = (s_observer_gamestate_globals *)game_state_malloc("observer globals", NULL, sizeof(s_observer_gamestate_globals));
	status_lines_initialize(observer_meters, &observer_meter_display, NUMBEROF(observer_meters));
}

void observer_dispose(void)
{
}

void observer_initialize_before_saved_game(long game_state_proc_flags)
{
	bool effects_location_after_death = !TEST_BIT(game_state_proc_flags, _doesnt_effect_location_after_death_bit);

	if (effects_location_after_death)
	{
		observer_gamestate_globals->structure_bsp_index = global_structure_bsp_index_get();

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			observer_gamestate_globals->cluster_indices[user_index] = NONE;

			if (players_user_is_active(user_index))
			{
				location observer_location;
				s_observer *observer = observer_get(user_index);

				scenario_location_from_point(&observer_location, &observer->result.position);

				observer_gamestate_globals->cluster_indices[user_index] = observer_location.cluster_index;
			}
		}
	}
}

#ifdef DEBUG
static s_observer *observer_get(long user_index)
{
	match_assert(THIS_FILE, 150, user_index>=0 && user_index<k_number_of_users);

	return &observer_globals.observers[user_index];
}
#endif

static void observer_clear_all(void)
{
	observer_globals.first_call = true;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		s_observer *observer = observer_get(user_index);

		observer_clear(observer);
	}
}

void observer_initialize_for_saved_game(long game_state_proc_flags)
{
	observer_clear_all();
}

void observer_initialize_after_load_saved_game(long game_state_proc_flags)
{
	if (!game_is_networked())
	{
		observer_globals.full_block_requested_for_next_tick = true;
	}
}

void observer_initialize_for_new_map(void)
{
	observer_clear_all();

	observer_gamestate_globals->structure_bsp_index = NONE;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		observer_gamestate_globals->cluster_indices[user_index] = NONE;
	}
}

void observer_dispose_from_old_map(void)
{
}

void observer_block_for_one_frame(void)
{
	observer_globals.full_block_requested_for_next_tick = true;
}

void observer_initialize_for_new_structure_bsp(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			s_observer *observer = observer_get(user_index);

			scenario_location_from_point(&observer->result.location, &observer->result.position);
		}
	}

	if (!cinematic_in_progress() && game_time_get() > 0)
	{
		observer_globals.bsp_lightmap_block_requested_for_next_tick = true;
	}
}

void observer_dispose_from_old_structure_bsp(void)
{
}

static void observer_apply_camera_effect(long user_index)
{
	real_matrix4x3 camera_effect_matrix = *global_identity4x3;
	s_observer *observer = observer_get(user_index);

	if (user_index != NONE)
	{
		if (director_get_perspective(user_index) == _director_perspective_first_person)
		{
			first_person_weapon_apply_camera_effect(user_index, &camera_effect_matrix);
		}

		if (!console_is_active() && !game_time_get_paused())
		{
			switch (director_get_perspective(user_index))
			{
			case _director_perspective_first_person:
			case _director_perspective_scripted:
				player_effect_apply_camera_effect_matrix(user_index, &camera_effect_matrix);
				break;
			}
		}
	}

	{
		real_vector3d forward;
		real_vector3d up;
		real_matrix4x3 camera_matrix;
		real_point3d position;

		position = observer->result.position;
		forward = observer->result.forward;
		up = observer->result.up;

		matrix4x3_from_point_and_vectors(&camera_matrix, &position, &forward, &up);
		matrix4x3_multiply(&camera_matrix, &camera_effect_matrix, &camera_matrix);
		matrix4x3_to_point_and_vectors(&camera_matrix, &position, &forward, &up);

		if (!valid_real_vector3d_axes2(&forward, &up))
		{
			normalize3d_with_default(&forward, global_forward3d);
			/* The original falls back to forward here too. */
			normalize3d_with_default(&up, global_forward3d);

			if (!valid_real_vector3d_axes2(&forward, &up))
			{
				error(_error_silent, "camera effect matrix was bad, cannot recover");

				forward = *global_forward3d;
				up = *global_up3d;
			}
		}

		match_assert_valid_real_vector3d_axes2(THIS_FILE, 285, &forward, &up);

		if (!TEST_BIT(observer->last_command.flags, _observer_command_ignore_obstructions_bit))
		{
			location camera_location;

			scenario_location_from_point(&camera_location, &position);

			real const collision_scale = 0.9f;
			real t;
			bool under_media = scenario_location_underwater(&camera_location, &position, NULL);
			bool collision = observer_collision_test_with_t(&observer->result.position, &position, &t, under_media);

			if (collision)
			{
				points_interpolate(&observer->result.position, &position, t * collision_scale, &position);
			}
		}

		observer->result.position = position;
		observer->result.forward = forward;
		observer->result.up = up;
	}
}

void observer_set_camera(long user_index, s_observer_command *command)
{
	s_observer *observer = observer_get(user_index);

	observer_validate_camera_command(command);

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

void observer_game_tick(void)
{
	if (observer_globals.bsp_lightmap_block_requested_for_next_tick)
	{
		if (!game_is_multiplayer())
		{
			main_render_start_blocking_frame();
			geometry_cache_block_for_one_frame(_geometry_block_type_bsp_geometry);
			texture_cache_block_for_one_frame(_texture_cache_block_type_lightmaps);
		}

		observer_globals.bsp_lightmap_block_requested_for_next_tick = false;
	}

	if (observer_globals.full_block_requested_for_next_tick)
	{
		if (!game_is_multiplayer())
		{
			main_render_start_blocking_frame();
			geometry_cache_block_for_one_frame(_geometry_block_type_all);
			texture_cache_block_for_one_frame(_texture_cache_block_type_all);
		}

		observer_globals.full_block_requested_for_next_tick = false;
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
			s_observer *observer = observer_get(user_index);
			location observer_location;

			match_assert(THIS_FILE, 522, observer->header_signature==OBSERVER_SIGNATURE && observer->trailer_signature==OBSERVER_SIGNATURE);
			match_assert(THIS_FILE, 523, !observer->updated_for_frame);

			observer->updated_for_frame = true;

			observer_update_command(user_index);

			if (observer_globals.dtime != 0.0f)
			{
				observer_pass_time(user_index);
			}

			observer_postcheck(user_index);
			observer_apply_camera_effect(user_index);

			scenario_location_from_point(&observer_location, &observer->result.position);

			if (!cinematic_in_progress())
			{
				if (observer_globals.first_call)
				{
					if (observer_location.cluster_index != NONE)
					{
						render_visibility_predict_resources_for_pvs(observer_location.cluster_index);
					}
				}
				else
				{
					render_visibility_predict_resources_for_cluster(observer_location.cluster_index);
				}
			}

			match_assert(THIS_FILE, 560, observer->header_signature==OBSERVER_SIGNATURE && observer->trailer_signature==OBSERVER_SIGNATURE);
		}
	}

	observer_globals.first_call = false;

	collision_log_end_period();
}

s_observer_result const *observer_get_camera(long user_index)
{
	s_observer_result const *result = observer_try_and_get_camera(user_index);

	match_assert(THIS_FILE, 577, user_index != NONE);
	match_assert(THIS_FILE, 578, global_structure_bsp_index_get() != NONE);
	match_assert(THIS_FILE, 579, result != NULL);

	return result;
}

s_observer_result const *observer_try_and_get_camera(long user_index)
{
	s_observer_result const *result = NULL;

	if (user_index != NONE && global_structure_bsp_index_get() != NONE)
	{
		s_observer const *observer = observer_get(user_index);

		result = &observer->result;

		match_assert(THIS_FILE, 594, (observer->result.location.cluster_index>=NONE && observer->result.location.cluster_index<global_structure_bsp_get()->clusters.count));
	}

	return result;
}

bool observer_command_has_finished(long user_index)
{
	short parameter_index;
	s_observer const *observer = observer_get(user_index);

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

real observer_suggested_field_of_view(void)
{
	return k_default_horizontal_field_of_view;
}

static void observer_result_clear(s_observer_result *result)
{
	result->position = *global_origin3d;
	scenario_location_clear(&result->location);
	result->velocity = *global_zero_vector3d;
	result->forward = *global_forward3d;
	result->up = *global_up3d;
	result->horizontal_field_of_view = observer_suggested_field_of_view();
	set_real_vector2d(&result->view_offset, 0.0f, 0.0f);
}

static void observer_command_clear(s_observer_command *command)
{
	csmemset(command, 0, sizeof(s_observer_command));

	command->forward = *global_forward3d;
	command->up = *global_up3d;
	command->horizontal_field_of_view = observer_suggested_field_of_view();
}

static void observer_clear(s_observer *observer)
{
	observer->forward = *global_forward3d;
	observer->up = *global_up3d;
	observer->horizontal_field_of_view = observer_suggested_field_of_view();

	observer_result_clear(&observer->result);
	observer_command_clear(&observer->last_command);

	observer->trailer_signature = OBSERVER_SIGNATURE;
	observer->header_signature = OBSERVER_SIGNATURE;
	observer->updated_for_frame = true;
	observer->first_command = false;
	observer->is_relative = false;
}

static void observer_update_command(long user_index)
{
	s_observer *observer = observer_get(user_index);
	real *pending_command_times = observer->pending_command->parameter_timers;
	real const *last_command_times = observer->last_command.parameter_timers;
	byte const *pending_command_flags = observer->pending_command->parameter_flags;

	observer_validate_camera_command(observer->pending_command);

	if (TEST_BIT(observer->pending_command->flags, _observer_command_valid_bit))
	{
		for (short parameter_index = 0; parameter_index < k_observer_parameters_count; parameter_index++)
		{
			if (TEST_BIT(*pending_command_flags, _observer_time_valid_bit))
			{
				if (!TEST_BIT(*pending_command_flags, _observer_time_force_bit) && *pending_command_times < *last_command_times)
				{
					*pending_command_times = MIN(*last_command_times, k_maximum_time_extension);
				}
			}
			else if (observer->pending_command->timer < *last_command_times && !TEST_BIT(observer->pending_command->flags, _observer_command_force_time_bit))
			{
				*pending_command_times = MIN(*last_command_times, k_maximum_time_extension);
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
					match_assert_valid_real_matrix4x3(THIS_FILE, 737, &observer->pending_command->focus_space);
					matrix4x3_inverse(&observer->pending_command->focus_space, &old_to_new_transform);
				}
				else
				{
					old_to_new_transform = *global_identity4x3;
				}

				if (observer->is_relative)
				{
					match_assert_valid_real_matrix4x3(THIS_FILE, 747, &observer->focus_space);
					matrix4x3_multiply(&old_to_new_transform, &observer->focus_space, &old_to_new_transform);
				}

				match_assert_valid_real_matrix4x3(THIS_FILE, 751, &old_to_new_transform);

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
	s_observer *observer = observer_get(user_index);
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
	s_observer *observer = observer_get(user_index);

	observer_find_displacement(observer->focus_position.n, observer->last_command.focus_position.n, &observer->displacements);
}

static void observer_update_polynomial(long user_index)
{
	short parameter_index;
	s_observer *observer = observer_get(user_index);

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

	observer_validate_camera_command(&observer->last_command);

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
					real desired_velocity = observer->last_command.focus_velocity.n[real_index];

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
	s_observer *observer = observer_get(user_index);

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

	for (long parameter_index = 0; parameter_index < k_observer_parameters_count; parameter_index++)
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
	s_observer *observer = observer_get(user_index);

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
	s_observer *observer = observer_get(user_index);
	s_observer_derivative new_camera_displacements;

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
		match_assert_valid_real(THIS_FILE, 1150, observer->velocities.n[parameter_index]);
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

static void observer_find_displacement(real const position0[], real const position1[], s_observer_derivative *displacement)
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

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1290, forward0, up0);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1291, forward1, up1);

	matrix4x3_rotation_from_vectors(&orientation_matrix0, forward0, up0);
	matrix4x3_rotation_from_vectors(&orientation_matrix1, forward1, up1);
	vector_from_matrices4x3(&orientation_matrix0, &orientation_matrix1, rotation);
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
	s_observer *observer = observer_get(user_index);
	real_point3d focus_position = observer->focus_position;
	real focus_distance = CLAMP(observer->focus_distance, 0.0f, k_real_max);
	real_vector2d camera_horizontal;

	if (!valid_world_real_point3d(&focus_position))
	{
		error(_error_silent, "observer_postcheck: focus_position is out of bounds");
	}

	if (!valid_focus_distance(focus_distance))
	{
		error(_error_silent, "observer_postcheck: focus_distance is out of bounds");
	}

	if (!valid_real_vector3d_axes2(&observer->forward, &observer->up))
	{
		error(_error_silent, "observer_postcheck: forward/up was invalid");

		observer->forward = *global_forward3d;
		observer->up = *global_up3d;
	}

	match_assert(THIS_FILE, 1382, valid_world_real_point3d((real_point3d *) &observer->focus_offset));

	observer->horizontal_field_of_view = CLAMP(observer->horizontal_field_of_view, k_horizontal_field_of_view_min, k_horizontal_field_of_view_max);

	focus_position.x = CLAMP(focus_position.x, k_world_min, k_world_max);
	focus_position.y = CLAMP(focus_position.y, k_world_min, k_world_max);
	focus_position.z = CLAMP(focus_position.z, k_world_min, k_world_max);
	focus_distance = CLAMP(focus_distance, k_distance_min, k_distance_max);

	camera_horizontal.i = observer->forward.i;
	camera_horizontal.j = observer->forward.j;
	normalize2d(&camera_horizontal);

	focus_position.x = observer->focus_offset.i * camera_horizontal.i + observer->focus_offset.j * camera_horizontal.j + focus_position.x;
	focus_position.y = observer->focus_offset.i * camera_horizontal.j - observer->focus_offset.j * camera_horizontal.i + focus_position.y;
	focus_position.z = focus_position.z + observer->focus_offset.k;

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1403, &observer->forward, &observer->up);
	match_assert(THIS_FILE, 1404, valid_field_of_view(observer->horizontal_field_of_view));

	observer->result.velocity.i = -observer->velocities.focus_position.i;
	observer->result.velocity.j = -observer->velocities.focus_position.j;
	observer->result.velocity.k = -observer->velocities.focus_position.k;
	observer->result.forward = observer->forward;
	observer->result.up = observer->up;
	observer->result.horizontal_field_of_view = observer->horizontal_field_of_view;
	observer->result.view_offset = observer->view_offset;
	observer->result.aspect_ratio = k_observer_default_aspect_ratio;

	observer_result_compute_parameters(&observer->result);

	if (observer->is_relative)
	{
		matrix4x3_transform_point(&observer->focus_space, &focus_position, &focus_position);
		matrix4x3_transform_vector(&observer->focus_space, &observer->result.velocity, &observer->result.velocity);
		matrix4x3_transform_vector(&observer->focus_space, &observer->result.forward, &observer->result.forward);
		matrix4x3_transform_vector(&observer->focus_space, &observer->result.up, &observer->result.up);

		match_assert_valid_real_vector3d_axes2(THIS_FILE, 1427, &observer->result.forward, &observer->result.up);

		add_vectors3d(&observer->result.velocity, &observer->last_command.focus_velocity, &observer->result.velocity);
	}

	if (!TEST_BIT(observer->last_command.flags, _observer_command_ignore_obstructions_bit) && focus_distance != 0.0f)
	{
		observer_check_penetration(&focus_position, &observer->result.forward, &observer->result.up, &focus_distance, k_safe_distance);
	}

	observer->result.position.x = focus_position.x - focus_distance * observer->result.forward.i;
	observer->result.position.y = focus_position.y - focus_distance * observer->result.forward.j;
	observer->result.position.z = focus_position.z - focus_distance * observer->result.forward.k;

	match_assert(THIS_FILE, 1446, valid_world_real_point3d(&observer->result.position));

	observer->result.position.x = CLAMP(observer->result.position.x, k_world_min, k_world_max);
	observer->result.position.y = CLAMP(observer->result.position.y, k_world_min, k_world_max);
	observer->result.position.z = CLAMP(observer->result.position.z, k_world_min, k_world_max);

	{
		location new_location;

		scenario_location_from_point(&new_location, &observer->result.position);

		if (new_location.cluster_index != NONE)
		{
			if (new_location.cluster_index != observer->result.location.cluster_index)
			{
				predict_cluster_safe(new_location.cluster_index);
			}

			observer->result.location = new_location;
		}
	}

	{
		long player_index = player_index_from_user_index(user_index);
		player_datum const *player = player_get(player_index);
		bool is_dead = player->unit_index == NONE && !TEST_BIT(player->flags, _player_initial_spawn_bit);

		if (is_dead && observer_gamestate_globals->structure_bsp_index == global_structure_bsp_index_get())
		{
			predict_cluster_safe(observer_gamestate_globals->cluster_indices[user_index]);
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

	if (observer_meter_display && user_index == players_first_active_user())
	{
		observer_meters[_observer_line_positions].text.print("positions: p (%.2f, %.2f, %.2f) f (%.2f, %.2f, %.2f) u (%.2f, %.2f, %.2f), fo (%.2f, %.2f, %.2f)",
			observer->focus_position.x, observer->focus_position.y, observer->focus_position.z,
			observer->forward.i, observer->forward.j, observer->forward.k,
			observer->up.i, observer->up.j, observer->up.k,
			observer->focus_offset.i, observer->focus_offset.j, observer->focus_offset.k);
		observer_meters[_observer_line_velocities].text.print("velocities: v (%.2f, %.2f, %.2f) r (%.2f, %.2f, %.2f), fo (%.2f, %.2f, %.2f)",
			observer->velocities.focus_position.i, observer->velocities.focus_position.j, observer->velocities.focus_position.k,
			observer->velocities.rotation.i, observer->velocities.rotation.j, observer->velocities.rotation.k,
			observer->velocities.focus_offset.i, observer->velocities.focus_offset.j, observer->velocities.focus_offset.k);
		observer_meters[_observer_line_accelerations].text.print("accelerations: a (%.2f, %.2f, %.2f) r (%.2f, %.2f, %.2f), fo (%.2f, %.2f, %.2f)",
			observer->accelerations.focus_position.i, observer->accelerations.focus_position.j, observer->accelerations.focus_position.k,
			observer->accelerations.rotation.i, observer->accelerations.rotation.j, observer->accelerations.rotation.k,
			observer->accelerations.focus_offset.i, observer->accelerations.focus_offset.j, observer->accelerations.focus_offset.k);
		observer_meters[_observer_line_displacements].text.print("displacements: p (%.2f, %.2f, %.2f) r (%.2f, %.2f, %.2f), fo (%.2f, %.2f, %.2f)",
			observer->displacements.focus_position.i, observer->displacements.focus_position.j, observer->displacements.focus_position.k,
			observer->displacements.rotation.i, observer->displacements.rotation.j, observer->displacements.rotation.k,
			observer->displacements.focus_offset.i, observer->displacements.focus_offset.j, observer->displacements.focus_offset.k);
	}
}

static void predict_cluster_safe(long cluster_index)
{
	structure_bsp *structure = global_structure_bsp_get();

	if (cluster_index >= 0 && cluster_index < structure->clusters.count)
	{
		render_visibility_predict_resources_for_cluster(cluster_index);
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
	unsigned long flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_media_bit)
		| FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_scenery_bit) | FLAG(_collision_test_objects_machines_bit) | FLAG(_collision_test_objects_crates_bit);
	bool result = false;

	if (ignore_media)
	{
		SET_BIT(flags, _collision_test_media_bit, false);
	}

	collision_log_begin_user(THIS_FILE, 1668, _collision_user_observer);

	if (collision_test_line(flags, p0, p1, NONE, NONE, &collision))
	{
		*t = collision.t;
		result = true;
	}

	collision_log_end_user(THIS_FILE, 1674);

	return result;
}

static bool observer_collision_test_differential(real_point3d const *origin, real_point3d const *destination, real_vector3d const *differential_basis, real differential, real *t, bool ignore_media)
{
	real_point3d destination_plus_d;

	point_from_line3d(destination, differential_basis, differential, &destination_plus_d);

	return observer_collision_test_with_t(origin, &destination_plus_d, t, ignore_media);
}

static void observer_result_compute_parameters(s_observer_result *in_out_observer_result)
{
	real horizontal_half_tangent;

	match_assert(THIS_FILE, 1697, in_out_observer_result);
	match_assert(THIS_FILE, 1698, valid_field_of_view(in_out_observer_result->horizontal_field_of_view));

	horizontal_half_tangent = tangent(0.5f * in_out_observer_result->horizontal_field_of_view);
	in_out_observer_result->vertical_field_of_view = 2.0f * arctangent(horizontal_half_tangent / in_out_observer_result->aspect_ratio, 1.0f);

	match_assert(THIS_FILE, 1707, in_out_observer_result->vertical_field_of_view < _pi - _real_epsilon);
	match_assert(THIS_FILE, 1708, in_out_observer_result->vertical_field_of_view > _real_epsilon);

	in_out_observer_result->field_of_view_scale = in_out_observer_result->horizontal_field_of_view / k_default_horizontal_field_of_view;

	{
		real half_field_of_view = 0.5f * in_out_observer_result->vertical_field_of_view;
		real_point2d angles;
		real_vector3d pre_offset_forward;

		{
			real total_height = tan(half_field_of_view);

			angles.x = atan(total_height * in_out_observer_result->view_offset.i);
			angles.y = atan(total_height * in_out_observer_result->view_offset.j);
		}

		pre_offset_forward = in_out_observer_result->forward;

		{
			real_matrix3x3 horizontal_rotation;

			matrix3x3_from_axis_and_angle(&horizontal_rotation, global_up3d, sine(angles.x), cosine(angles.x));
			matrix3x3_transform_vector(&horizontal_rotation, &in_out_observer_result->forward, &in_out_observer_result->forward);
			matrix3x3_transform_vector(&horizontal_rotation, &in_out_observer_result->up, &in_out_observer_result->up);
		}

		{
			real_matrix3x3 vertical_rotation;
			real_vector3d axis;

			cross_product3d(&in_out_observer_result->forward, &in_out_observer_result->up, &axis);

			matrix3x3_from_axis_and_angle(&vertical_rotation, &axis, sine(angles.y), cosine(angles.y));
			matrix3x3_transform_vector(&vertical_rotation, &in_out_observer_result->forward, &in_out_observer_result->forward);
			matrix3x3_transform_vector(&vertical_rotation, &in_out_observer_result->up, &in_out_observer_result->up);
		}

		{
			real dot_result = dot_product3d(&in_out_observer_result->forward, &pre_offset_forward);
			real_vector3d difference;

			dot_result = MAX(dot_result, _real_epsilon);

			scale_vector3d(&pre_offset_forward, 1.0f / dot_result, &pre_offset_forward);
			subtract_vectors3d(&pre_offset_forward, &in_out_observer_result->forward, &difference);

			in_out_observer_result->magic_crosshair_offset = magnitude3d(&difference);
		}
	}
}

void observer_obsolete_position(long user_index)
{
	s_observer *observer = observer_get(user_index);
	observer_clear(observer);
}

bool valid_world_real(real x)
{
	bool result = valid_real(x) && IN_RANGE_INCLUSIVE(x, k_world_min, k_world_max);
	return result;
}

bool valid_world_real_point3d(real_point3d *point)
{
	bool result = valid_world_real(point->x) && valid_world_real(point->y) && valid_world_real(point->z);
	return result;
}

bool valid_field_of_view(real fov)
{
	bool result = valid_real(fov) && IN_RANGE_INCLUSIVE(fov, k_horizontal_field_of_view_min, k_horizontal_field_of_view_max);
	return result;
}

bool valid_focus_distance(real distance)
{
	bool result = valid_real(distance) && IN_RANGE_INCLUSIVE(distance, k_distance_min, k_distance_max);
	return result;
}

bool valid_timer(real time)
{
	bool result = valid_real(time) && IN_RANGE_INCLUSIVE(time, k_time_min, k_time_max);
	return result;
}

bool observer_valid_camera_command(s_observer_command *command)
{
	bool result = command != NULL
		&& (!TEST_BIT(command->flags, _observer_command_valid_bit)
			|| (valid_real_vector3d_axes2(&command->forward, &command->up)
				&& valid_world_real_point3d(&command->focus_position)
				&& valid_world_real_point3d((real_point3d *)&command->focus_offset)
				&& valid_real_vector3d(&command->focus_velocity)
				&& valid_focus_distance(command->focus_distance)
				&& valid_field_of_view(command->horizontal_field_of_view)
				&& valid_timer(command->timer)));

	return result;
}

void observer_validate_camera_command(s_observer_command *command)
{
	bool valid_command = observer_valid_camera_command(command);

	if (!valid_command)
	{
		error(_error_silent, "observer command was invalid, fixing up");

		if (!valid_real_vector3d_axes2(&command->forward, &command->up))
		{
			command->forward = *global_forward3d;
			command->up = *global_up3d;
		}

		command->focus_position.x = CLAMP(command->focus_position.x, k_world_min, k_world_max);
		command->focus_position.y = CLAMP(command->focus_position.y, k_world_min, k_world_max);
		command->focus_position.z = CLAMP(command->focus_position.z, k_world_min, k_world_max);

		command->focus_offset.i = CLAMP(command->focus_offset.i, k_world_min, k_world_max);
		command->focus_offset.j = CLAMP(command->focus_offset.j, k_world_min, k_world_max);
		command->focus_offset.k = CLAMP(command->focus_offset.k, k_world_min, k_world_max);

		if (!valid_real_vector3d(&command->focus_velocity))
		{
			command->focus_velocity = *global_zero_vector3d;
		}

		command->horizontal_field_of_view = CLAMP(command->horizontal_field_of_view, k_horizontal_field_of_view_min, k_horizontal_field_of_view_max);
		command->focus_distance = CLAMP(command->focus_distance, k_distance_min, k_distance_max);

		valid_command = observer_valid_camera_command(command);
	}

	if (!valid_command)
	{
		observer_command_clear(command);
	}

#ifdef DEBUG
	observer_assert_command_valid(command);
#endif
}

void observer_build_result_from_point_and_vectors(s_observer_result *out_observer_result, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up)
{
	match_assert(THIS_FILE, 1875, position);
	match_assert(THIS_FILE, 1876, forward);
	match_assert(THIS_FILE, 1877, up);
	match_assert(THIS_FILE, 1878, out_observer_result);

	csmemset(out_observer_result, 0, sizeof(s_observer_result));

	out_observer_result->position = *position;
	out_observer_result->forward = *forward;
	out_observer_result->up = *up;
	out_observer_result->horizontal_field_of_view = observer_suggested_field_of_view();
	out_observer_result->aspect_ratio = k_observer_default_aspect_ratio;

	scenario_location_from_point(&out_observer_result->location, position);

	observer_result_compute_parameters(out_observer_result);
}

#ifdef DEBUG
void observer_assert_command_valid(s_observer_command *command)
{
	if (!observer_valid_camera_command(command))
	{
		match_vassert(THIS_FILE, 1906, false, csnzprintf(temporary, sizeof(temporary),
			"Invalid camera command.\nF: (%f, %f, %f) U: (%f, %f, %f)\nP: (%f, %f, %f) O: (%f, %f, %f)\nD: %f V: (%f, %f, %f), FOV: %f, T: %f, FL: %ld",
			command->forward.i, command->forward.j, command->forward.k,
			command->up.i, command->up.j, command->up.k,
			command->focus_position.x, command->focus_position.y, command->focus_position.z,
			command->focus_offset.i, command->focus_offset.j, command->focus_offset.k,
			command->focus_distance,
			command->focus_velocity.i, command->focus_velocity.j, command->focus_velocity.k,
			command->horizontal_field_of_view,
			command->timer,
			command->flags));
	}
}
#endif

void debug_render_observer(void)
{
	if (g_debug_observer_render)
	{
		long user_index = players_first_active_user();
		s_observer const *observer = observer_get(user_index);
		render_camera camera;
		render_projection projection;
		real_point2d screen_points[4];
		real_point3d frustum_points[4];
		real_argb_color frustum_color;

		render_camera_build(&camera, &observer->result, NULL, NULL);
		render_view_compute_fullscreen_bounds(&camera.viewport_bounds, &camera.window_bounds);
		render_camera_build_projection(&camera, NULL, &projection);

		screen_points[0].x = camera.viewport_bounds.x0;
		screen_points[0].y = camera.viewport_bounds.y0;
		screen_points[1].x = camera.viewport_bounds.x0;
		screen_points[1].y = camera.viewport_bounds.y1;
		screen_points[2].x = camera.viewport_bounds.x1;
		screen_points[2].y = camera.viewport_bounds.y1;
		screen_points[3].x = camera.viewport_bounds.x1;
		screen_points[3].y = camera.viewport_bounds.y0;

		frustum_color = *global_real_argb_red;

		for (long i = 0; i < NUMBEROF(screen_points); i++)
		{
			real_point3d world_point;
			real_vector3d frustum_edge;

			render_camera_screen_to_world(&camera, &projection, &screen_points[i], &world_point, &frustum_edge);
			point_from_line3d(&world_point, &frustum_edge, 1.0f, &frustum_points[i]);
			render_debug_vector(false, &world_point, &frustum_edge, 1.0f, &frustum_color);
		}

		render_debug_polygon_edges(frustum_points, NUMBEROF(frustum_points), &frustum_color);

		/* The original transforms a position that was never set, and does not draw it. */
		if (observer->is_relative)
		{
			real_point3d focus_position;

			matrix4x3_transform_point(&observer->focus_space, &focus_position, &focus_position);
		}
	}
}

bool active_user_close_to_point_not_deterministic(real_point3d const *point, real max_distance, e_adjust_for_fov_scale adjust_for_fov_scale)
{
	bool close_to_point = false;
	real max_distance_squared = max_distance * max_distance;

	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		s_observer_result const *observer_result = observer_get_camera(user_index);
		real_point3d const *observer_point = &observer_result->position;
		real distance_squared = distance_squared3d(point, observer_point);

		if (adjust_for_fov_scale == _adjust_for_fov_scale)
		{
			real field_of_view_scale = observer_result->field_of_view_scale;

			distance_squared *= field_of_view_scale * field_of_view_scale;
		}

		if (distance_squared < max_distance_squared)
		{
			close_to_point = true;
			break;
		}
	}

	return close_to_point;
}
