/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "camera/first_person_camera.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "game/game_time.h"
#include "hs/hs.h"
#include "main/console.h"
#include "main/main_time.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/models.h"
#include "objects/objects.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\camera\\camera_scripting.cpp"

enum e_camera_script_mode
{
	_camera_script_mode_none = 0,
	_camera_script_mode_point,
	_camera_script_mode_point_pan,
	_camera_script_mode_animation,
	_camera_script_mode_first_person,
	k_camera_script_modes_count
};

/* ---------- types */

/* Moves along a path in a given time, with a different velocity at each end. */
class c_camera_pan_navigator
{
public:
	bool set_parameters(real total_time, real ease_in_time, real ease_out_time, real start_velocity_scale, real end_velocity_scale);
	real evaluate(long current_tick_count);

private:
	real m_a;
	real m_x;
	real m_magic_a;
	real m_magic_b;
	short m_ease_in_ticks;
	short m_ease_out_ticks;
	short m_total_ticks;
	bool m_initialized;
};

struct s_cinematic_field_of_view
{
	real time_elapsed;
	real time_total;
	real start;
	real end;
};

struct s_scripted_camera_dolly
{
	real_point3d start_point;
	real_vector3d movement_vector;
};

struct s_scripted_camera_control_point
{
	short camera_point_index;
	c_enum<e_scenario_camera_type, short, _scenario_camera_type_target_relative, k_number_of_scenario_camera_types> camera_type;
	s_scripted_camera_dolly dolly;
};

struct s_scripted_camera_constant_pan
{
	real_point3d target_point;
	real_quaternion target_orientation;
	long start_time;
	c_camera_pan_navigator pan_navigator;
};

struct s_scripted_camera_animation
{
	long start_tick;
	long animation_graph_index;
	string_id animation_name_id;
	short relative_cutscene_flag_index;
};

struct s_scripted_camera_globals
{
	bool enabled;
	bool first_update;
	c_enum<e_camera_script_mode, short, _camera_script_mode_none, k_camera_script_modes_count> mode;
	s_cinematic_field_of_view fov;
	long game_tick_timer;
	real_point3d point;
	real_vector3d forward;
	real_vector3d up;
	long relative_object_index;
	union
	{
		s_scripted_camera_control_point internal_control_point;
		s_scripted_camera_constant_pan internal_constant_pan;
		s_scripted_camera_animation internal_animation;
	};
};

#ifdef TAG_BUILD
/* Which object the camera points placed in the editor are relative to. */
struct s_scripted_camera_placement
{
	bool relative;
	long relative_object_index;
};
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
static void scripted_camera_print_placement(void);
#endif
static void scripted_camera_initialize_for_control_point(void);
static void scripted_camera_initialize_for_constant_pan(void);
static void scripted_camera_initialize_for_animation(void);
static void scripted_camera_initialize_for_first_person_camera(void);
static s_scripted_camera_control_point *scripted_camera_get_control_point(void);
static s_scripted_camera_constant_pan *scripted_camera_get_constant_pan(void);
static s_scripted_camera_animation *scripted_camera_get_animation(void);
static bool scripted_camera_get_deterministic_animated_camera_matrix(real_matrix4x3 *out_matrix, real *time);
static real scripted_camera_get_field_of_view(void);

/* ---------- globals */

s_scripted_camera_globals *g_camera_script_globals;
#ifdef TAG_BUILD
static s_scripted_camera_placement g_camera_script_placement;
#endif

/* ---------- public code */

bool c_camera_pan_navigator::set_parameters(real total_time, real ease_in_time, real ease_out_time, real start_velocity_scale, real end_velocity_scale)
{
	bool success = false;
	short total_tick_count = (short)game_seconds_to_ticks_round(total_time);
	short ease_in_tick_count = (short)game_seconds_to_ticks_round(ease_in_time);
	short ease_out_tick_count = (short)game_seconds_to_ticks_round(ease_out_time);

	m_initialized = false;
	if (total_tick_count > 0)
	{
		real x_denominator = (start_velocity_scale - 1.0f) * ease_in_tick_count + (end_velocity_scale - 1.0f) * ease_out_tick_count + 2 * total_tick_count;

		if (x_denominator > 0.001f)
		{
			m_x = 2.0f / x_denominator;
			m_a = m_x * start_velocity_scale;
			if (ease_in_tick_count > 0)
			{
				m_magic_a = (m_x - m_a) / (2.0f * ease_in_tick_count);
			}
			else
			{
				m_magic_a = 0.0f;
			}
			if (ease_out_tick_count > 0)
			{
				m_magic_b = (end_velocity_scale - 1.0f) * m_x / (2.0f * ease_out_tick_count);
			}
			else
			{
				m_magic_b = 0.0f;
			}
			m_ease_in_ticks = ease_in_tick_count;
			m_ease_out_ticks = ease_out_tick_count;
			m_total_ticks = total_tick_count;
			m_initialized = true;
			success = true;
		}
	}

	return success;
}

real c_camera_pan_navigator::evaluate(long current_tick_count)
{
	real t = 1.0f;

	if (m_initialized)
	{
		real_vector3d velocity_vector;
		real_vector3d acceleration_vector;
		real_vector3d t_vector;
		real_vector3d t2_vector;

		velocity_vector.i = m_a;
		velocity_vector.j = m_x;
		velocity_vector.k = m_x;
		acceleration_vector.i = m_magic_a;
		acceleration_vector.j = 0.0f;
		acceleration_vector.k = m_magic_b;
		t_vector.i = (real)CLAMP(current_tick_count, 0, m_ease_in_ticks);
		t_vector.j = (real)CLAMP(current_tick_count - m_ease_in_ticks, 0, m_total_ticks - m_ease_out_ticks - m_ease_in_ticks);
		t_vector.k = (real)CLAMP(current_tick_count - (m_total_ticks - m_ease_out_ticks), 0, m_ease_out_ticks);
		t2_vector.i = t_vector.i * t_vector.i;
		t2_vector.j = t_vector.j * t_vector.j;
		t2_vector.k = t_vector.k * t_vector.k;
		t = dot_product3d(&velocity_vector, &t_vector) + dot_product3d(&acceleration_vector, &t2_vector);
	}

	return CLAMP(t, 0.0f, 1.0f);
}

void scripted_camera_initialize(void)
{
	g_camera_script_globals = (s_scripted_camera_globals *)game_state_malloc("scripted camera globals", NULL, sizeof(s_scripted_camera_globals));
	match_malloc_assert(THIS_FILE, 248, g_camera_script_globals);
}

void scripted_camera_initialize_for_new_map(void)
{
	g_camera_script_globals->mode = _camera_script_mode_none;
	g_camera_script_globals->relative_object_index = NONE;
}

void scripted_camera_game_tick(void)
{
	g_camera_script_globals->game_tick_timer = FLOOR(g_camera_script_globals->game_tick_timer - 1, 0);
	g_camera_script_globals->fov.time_elapsed += game_ticks_to_seconds(1.0f);
}

void scripted_camera_enable(bool enabled)
{
	g_camera_script_globals->enabled = enabled;
	g_camera_script_globals->first_update = true;
}

void scripted_camera_set_animation_relative(long animation_graph_index, string_id animation_name_id, long unit_index, short flag_index)
{
	if (animation_graph_index != NONE)
	{
		c_animation_manager temp_manager;

		temp_manager.reset_graph(animation_graph_index, NONE, true);

		c_animation_id animation_id = temp_manager.find_animation(animation_name_id);

		if (animation_id.valid())
		{
			c_model_animation const *animation = temp_manager.get_animation(animation_id);

			if (animation != NULL)
			{
				s_scripted_camera_animation *camera_animation;
				real animation_seconds;

				scripted_camera_initialize_for_animation();
				camera_animation = scripted_camera_get_animation();
				animation_seconds = (animation->get_frame_count() - 1.0f) / k_animation_frames_per_second;
				camera_animation->animation_graph_index = animation_graph_index;
				camera_animation->animation_name_id = animation_name_id;
				camera_animation->relative_cutscene_flag_index = flag_index;
				camera_animation->start_tick = game_time_get();
				g_camera_script_globals->game_tick_timer = game_seconds_to_ticks_round(animation_seconds);
				if (unit_index != NONE && object_try_and_get_and_verify_type(unit_index, _object_mask_unit) != NULL && unit_is_playing_custom_animation(unit_index))
				{
					g_camera_script_globals->relative_object_index = unit_index;
				}
				else
				{
					g_camera_script_globals->relative_object_index = NONE;
				}
			}
		}
	}
}

void scripted_camera_predict_resources_at_point(short camera_point_index)
{
	scenario const *scenario = global_scenario_get();

	if (camera_point_index >= 0 && camera_point_index < scenario->cutscene_camera_points.count)
	{
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 330, scenario)->cutscene_camera_points, camera_point_index, scenario_cutscene_camera_point const);
		real_matrix4x3 matrix;

		matrix4x3_rotation_from_angles(&matrix, camera_point->orientation.yaw, camera_point->orientation.pitch, camera_point->orientation.roll);
		matrix.position = camera_point->position;
		render_visibility_predict_resources_for_view(&matrix);
	}
}

void scripted_camera_predict_resources_at_frame(long animation_graph_index, string_id animation_name_id, long unit_index, short flag_index, long frame_index)
{
	if (animation_graph_index != NONE)
	{
		c_animation_manager temp_manager;

		temp_manager.reset_graph(animation_graph_index, NONE, true);

		c_animation_id animation_id = temp_manager.find_animation(animation_name_id);

		if (animation_id.valid())
		{
			real_matrix4x3 matrix;

			temp_manager.animation_get_root_matrix(animation_id, (real)frame_index / k_animation_frames_per_second, NULL, &matrix);
			if (unit_index != NONE)
			{
				real_matrix4x3 desired_origin_matrix;
				unit_datum const *unit = unit_get(unit_index);
				unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
				render_model_definition const *render_model = model_get_render_model(unit_definition->object.model.index);
				real_matrix4x3 const *default_root_node_inverse_matrix = model_get_default_inverse_matrix(render_model, 0);
				real_matrix4x3 const *root_node_matrix = object_get_node_matrix(unit_index, 0);

				matrix4x3_multiply(root_node_matrix, default_root_node_inverse_matrix, &desired_origin_matrix);
				matrix4x3_multiply(&desired_origin_matrix, &matrix, &matrix);
			}
			if (flag_index != NONE)
			{
				scenario_cutscene_flag const *cutscene_flag = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 377, global_scenario_get())->cutscene_flags, flag_index, scenario_cutscene_flag const);
				real_vector3d forward;
				real_vector3d up;
				real_matrix4x3 flag_space;

				vector3d_from_euler_angles2d(&forward, &cutscene_flag->facing);
				generate_up_vector3d(&forward, &up);
				matrix4x3_from_point_and_vectors(&flag_space, &cutscene_flag->position, &forward, &up);
				matrix4x3_multiply(&flag_space, &matrix, &matrix);
			}
			render_visibility_predict_resources_for_view(&matrix);
		}
	}
}

void scripted_camera_set_animation(long animation_graph_index, string_id animation_name_id)
{
	scripted_camera_set_animation_relative(animation_graph_index, animation_name_id, NONE, NONE);
}

void scripted_camera_set_first_person(long unit_index)
{
	if (unit_index != NONE)
	{
		scripted_camera_initialize_for_first_person_camera();
		g_camera_script_globals->relative_object_index = unit_index;
	}
	else
	{
		error(_error_silent, "cannot set first person camera on a unit that doesn't exist.");
	}
}

long scripted_camera_get_first_person_camera_object(void)
{
	long object_index = NONE;

	if (g_camera_script_globals->enabled && g_camera_script_globals->mode == _camera_script_mode_first_person && object_try_and_get_and_verify_type(g_camera_script_globals->relative_object_index, _object_mask_unit) != NULL)
	{
		object_index = g_camera_script_globals->relative_object_index;
	}

	return object_index;
}

void scripted_camera_set(short camera_point_index, short hs_tick_count, long relative_to_object_index)
{
	scenario const *scenario = global_scenario_get();

	if (camera_point_index >= 0 && camera_point_index < scenario->cutscene_camera_points.count)
	{
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 447, scenario)->cutscene_camera_points, camera_point_index, scenario_cutscene_camera_point const);
		s_scripted_camera_control_point *control_point;
		real interpolation_seconds;

		scripted_camera_initialize_for_control_point();
		control_point = scripted_camera_get_control_point();
		interpolation_seconds = hs_ticks_to_seconds(hs_tick_count);
		control_point->camera_type = (e_scenario_camera_type)camera_point->type;
		control_point->camera_point_index = camera_point_index;
		g_camera_script_globals->point = camera_point->position;
		vectors3d_from_euler_angles3d(&g_camera_script_globals->forward, &g_camera_script_globals->up, &camera_point->orientation);
		g_camera_script_globals->game_tick_timer = game_seconds_to_ticks_round(interpolation_seconds);
		if (relative_to_object_index != NONE)
		{
			switch (control_point->camera_type)
			{
				case _scenario_camera_type_target_relative:
				{
					break;
				}

				case _scenario_camera_type_ignore_target_orientation:
				{
					real_matrix4x3 camera_transform;

					scripted_camera_get_relative_object_space(relative_to_object_index, &camera_transform);
					matrix4x3_transform_vector(&camera_transform, &g_camera_script_globals->forward, &g_camera_script_globals->forward);
					matrix4x3_transform_vector(&camera_transform, &g_camera_script_globals->up, &g_camera_script_globals->up);
					matrix4x3_transform_vector(&camera_transform, (real_vector3d const *)&g_camera_script_globals->point, (real_vector3d *)&g_camera_script_globals->point);
					break;
				}

				case _scenario_camera_type_ignore_target_updates:
				{
					real_matrix4x3 camera_transform;

					scripted_camera_get_relative_object_space(relative_to_object_index, &camera_transform);
					matrix4x3_transform_point(&camera_transform, &g_camera_script_globals->point, &g_camera_script_globals->point);
					matrix4x3_transform_vector(&camera_transform, &g_camera_script_globals->forward, &g_camera_script_globals->forward);
					matrix4x3_transform_vector(&camera_transform, &g_camera_script_globals->up, &g_camera_script_globals->up);
					relative_to_object_index = NONE;
					break;
				}

				case _scenario_camera_type_dolly:
				{
					s_scripted_camera_dolly *dolly = &control_point->dolly;
					real_matrix4x3 camera_transform;

					scripted_camera_get_relative_object_space(relative_to_object_index, &camera_transform);
					matrix4x3_transform_vector(&camera_transform, &g_camera_script_globals->forward, &g_camera_script_globals->forward);
					matrix4x3_transform_vector(&camera_transform, &g_camera_script_globals->up, &g_camera_script_globals->up);
					matrix4x3_transform_vector(&camera_transform, (real_vector3d const *)&g_camera_script_globals->point, (real_vector3d *)&g_camera_script_globals->point);
					dolly->start_point = camera_transform.position;
					cross_product3d(&g_camera_script_globals->forward, &g_camera_script_globals->up, &dolly->movement_vector);
					normalize3d(&dolly->movement_vector);
					break;
				}

				default:
				{
					match_unreachable(THIS_FILE, 511);
					break;
				}
			}
		}
		g_camera_script_globals->relative_object_index = relative_to_object_index;
		director_update(0.0f);
		observer_update(_real_epsilon);
	}
	else
	{
		error(_error_silent, "scripted_camera_set: cutscene camera point %d does not exist", camera_point_index);
	}
}

void scripted_camera_set_absolute(short camera_point_index, short hs_tick_count)
{
	scripted_camera_set(camera_point_index, hs_tick_count, NONE);
}

void scripted_camera_set_pan(short camera_point_index, short hs_tick_count)
{
	if (hs_tick_count > 0)
	{
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 544, global_scenario_get())->cutscene_camera_points, camera_point_index, scenario_cutscene_camera_point const);
		real total_time = hs_ticks_to_seconds(hs_tick_count);
		s_scripted_camera_constant_pan *constant_pan;

		scripted_camera_initialize_for_constant_pan();
		constant_pan = scripted_camera_get_constant_pan();
		match_assert(THIS_FILE, 549, camera_point);
		constant_pan->target_point = camera_point->position;
		{
			real_matrix4x3 temp_matrix;
			real_matrix3x3 i_hate_this;

			matrix4x3_rotation_from_angles(&temp_matrix, camera_point->orientation.yaw, camera_point->orientation.pitch, camera_point->orientation.roll);
			i_hate_this.forward = temp_matrix.forward;
			i_hate_this.up = temp_matrix.up;
			i_hate_this.left = temp_matrix.left;
			matrix3x3_rotation_to_quaternion(&i_hate_this, &constant_pan->target_orientation);
		}
		constant_pan->start_time = game_time_get();
		constant_pan->pan_navigator.set_parameters(total_time, 0.0f, 0.0f, 1.0f, 1.0f);
	}
	else
	{
		scripted_camera_set_absolute(camera_point_index, hs_tick_count);
	}
}

void scripted_camera_pan(short start_camera_point_index, short end_camera_point_index, short total_hs_ticks, short ease_in_hs_ticks, real start_velocity_scale, short ease_out_hs_ticks, real end_velocity_scale)
{
	real total_time;
	real ease_in_time;
	real ease_out_time;
	s_scripted_camera_constant_pan *constant_pan;

	total_time = hs_ticks_to_seconds(total_hs_ticks);
	ease_in_time = hs_ticks_to_seconds(ease_in_hs_ticks);
	ease_out_time = hs_ticks_to_seconds(ease_out_hs_ticks);
	scripted_camera_set_absolute(start_camera_point_index, 0);
	scripted_camera_initialize_for_constant_pan();
	constant_pan = scripted_camera_get_constant_pan();
	if (constant_pan->pan_navigator.set_parameters(total_time, ease_in_time, ease_out_time, start_velocity_scale, end_velocity_scale))
	{
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 598, global_scenario_get())->cutscene_camera_points, end_camera_point_index, scenario_cutscene_camera_point const);
		s_scripted_camera_constant_pan *end_constant_pan;

		scripted_camera_initialize_for_constant_pan();
		end_constant_pan = scripted_camera_get_constant_pan();
		match_assert(THIS_FILE, 602, camera_point);
		end_constant_pan->target_point = camera_point->position;
		{
			real_matrix4x3 temp_matrix;

			matrix4x3_rotation_from_angles(&temp_matrix, camera_point->orientation.yaw, camera_point->orientation.pitch, camera_point->orientation.roll);
			matrix3x3_rotation_to_quaternion(&temp_matrix.matrix3x3, &end_constant_pan->target_orientation);
		}
		end_constant_pan->start_time = game_time_get();
	}
	else
	{
		error(_error_silent, "### WARNING: invalid parameters to camera_pan, will do constant pan");
		scripted_camera_set_pan(end_camera_point_index, total_hs_ticks);
	}
}

#ifdef TAG_BUILD
void scripted_camera_set_camera_point_relative(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, short hs_tick_count, long relative_to_object_index, bool update)
{
	s_scripted_camera_control_point *control_point;
	real interpolation_seconds;

	scripted_camera_initialize_for_control_point();
	control_point = scripted_camera_get_control_point();
	interpolation_seconds = hs_ticks_to_seconds(hs_tick_count);
	control_point->camera_type = _scenario_camera_type_target_relative;
	control_point->camera_point_index = NONE;
	g_camera_script_globals->point = *position;
	g_camera_script_globals->forward = *forward;
	g_camera_script_globals->up = *up;
	g_camera_script_globals->game_tick_timer = game_seconds_to_ticks_round(interpolation_seconds);
	g_camera_script_globals->relative_object_index = relative_to_object_index;

	if (update)
	{
		director_update(0.0f);
		observer_update(_real_epsilon);
	}
}

void scripted_camera_set_camera_point_absolute(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, short hs_tick_count, bool update)
{
	scripted_camera_set_camera_point_relative(position, forward, up, hs_tick_count, NONE, update);
}

void scripted_camera_set_camera_point_absolute_adjust_to_relative(real_point3d const *absolute_position, real_vector3d const *absolute_forward, real_vector3d const *absolute_up, short hs_tick_count, long relative_to_object_index, bool update)
{
	if (object_try_and_get(relative_to_object_index))
	{
		real_point3d true_position;
		real_vector3d true_forward;
		real_vector3d true_up;
		real_matrix4x3 object_space;

		scripted_camera_get_relative_object_space(relative_to_object_index, &object_space);
		matrix4x3_inverse_transform_point(&object_space, absolute_position, &true_position);
		matrix4x3_inverse_transform_vector(&object_space, absolute_forward, &true_forward);
		matrix4x3_inverse_transform_vector(&object_space, absolute_up, &true_up);
		scripted_camera_set_camera_point_relative(&true_position, &true_forward, &true_up, hs_tick_count, relative_to_object_index, update);
	}
	else
	{
		scripted_camera_set_camera_point_absolute(absolute_position, absolute_forward, absolute_up, hs_tick_count, update);
	}
}

void scripted_camera_adjust_placement(real_point3d *position)
{
	if (g_camera_script_placement.relative)
	{
		object_datum const *object = object_try_and_get(g_camera_script_placement.relative_object_index);

		if (!object)
		{
			char const *chief_name = "chief";
			long chief_index = object_index_from_name_index(scenario_object_name_index_from_string(global_scenario_get(), chief_name));

			object = object_try_and_get(chief_index);
		}

		if (object)
		{
			point_from_line3d(position, (real_vector3d const *)&object->object.bounding_sphere_center, -1.0f, position);
		}
		else
		{
			console_printf("### WARNING couldn't find an object to adjust camera placement for");
		}
	}
}

void scripted_camera_set_placement_relative(long object_index)
{
	g_camera_script_placement.relative_object_index = object_index;
	g_camera_script_placement.relative = object_index != NONE;
	scripted_camera_print_placement();
}

void scripted_camera_set_placement_absolute(void)
{
	g_camera_script_placement.relative_object_index = NONE;
	g_camera_script_placement.relative = false;
	scripted_camera_print_placement();
}
#endif

void scripted_camera_get_relative_object_space(long relative_object_index, real_matrix4x3 *out_object_space)
{
	if (object_try_and_get_and_verify_type(relative_object_index, _object_mask_all))
	{
		bool found_matrix = false;

		if (!found_matrix)
		{
			*out_object_space = *object_get_node_matrix(relative_object_index, 0);
		}
	}
	else
	{
		*out_object_space = *global_identity4x3;
	}
}

void scripted_camera_set_field_of_view(real fov, short hs_tick_count)
{
	if (!cinematic_in_progress())
	{
		console_printf("warning: field of view is only active during a cinematic");
	}

	if (g_camera_script_globals->fov.start == 0.0f)
	{
		g_camera_script_globals->fov.start = observer_suggested_field_of_view();
	}

	g_camera_script_globals->fov.start = scripted_camera_get_field_of_view();
	g_camera_script_globals->fov.time_elapsed = 0.0f;
	g_camera_script_globals->fov.time_total = hs_ticks_to_seconds(hs_tick_count);
	g_camera_script_globals->fov.end = fov * k_degrees_to_radians;

	if (!valid_field_of_view(g_camera_script_globals->fov.end))
	{
		error(_error_silent, "field of view set to unexpected value, clearing");
		csmemset(&g_camera_script_globals->fov, 0, sizeof(g_camera_script_globals->fov));
	}
}

void scripted_camera_cinematic_stop(void)
{
	csmemset(&g_camera_script_globals->fov, 0, sizeof(g_camera_script_globals->fov));
}

long scripted_camera_object_relative_to(void)
{
	return g_camera_script_globals->relative_object_index;
}

void scripted_camera_update(void *unused_void_camera, s_camera_control const *controls, s_observer_command *result)
{
	bool valid = true;
	real speed = game_time_get_speed();

	result->flags = 0;
	SET_FLAG(result->flags, _observer_command_force_time_bit, true);
	SET_FLAG(result->flags, _observer_command_freeze_camera_bit, game_time_get_paused());

	switch (g_camera_script_globals->mode)
	{
		case _camera_script_mode_point:
		{
			s_scripted_camera_control_point const *control_point = scripted_camera_get_control_point();

			if (g_camera_script_globals->relative_object_index != NONE)
			{
				object_datum const *object = object_try_and_get(g_camera_script_globals->relative_object_index);

				if (object)
				{
					scripted_camera_get_relative_object_space(g_camera_script_globals->relative_object_index, &result->focus_space);

					switch (control_point->camera_type)
					{
						case _scenario_camera_type_ignore_target_orientation:
						{
							result->focus_space.forward = *global_forward3d;
							result->focus_space.up = *global_up3d;
							result->focus_space.left = *global_left3d;
							break;
						}

						case _scenario_camera_type_dolly:
						{
							s_scripted_camera_dolly const *dolly = &control_point->dolly;
							real_plane3d dolly_plane;
							real dolly_t;

							result->focus_space.forward = *global_forward3d;
							result->focus_space.up = *global_up3d;
							result->focus_space.left = *global_left3d;
							plane3d_from_point_and_normal(&dolly_plane, &result->focus_space.position, &dolly->movement_vector);
							dolly_t = vector_intersect_plane3d(&dolly->start_point, &dolly->movement_vector, &dolly_plane);
							point_from_line3d(&dolly->start_point, &dolly->movement_vector, dolly_t, &result->focus_space.position);
							break;
						}
					}

					SET_FLAG(result->flags, _observer_command_relative_bit, true);
				}
				else
				{
					valid = false;
				}
			}

			if (valid)
			{
				real game_timer_seconds = game_ticks_to_seconds((real)g_camera_script_globals->game_tick_timer);

				result->timer = speed != 0.0f ? game_timer_seconds / speed : 0.0f;
				result->forward = g_camera_script_globals->forward;
				result->up = g_camera_script_globals->up;

				if (g_camera_script_globals->relative_object_index != NONE)
				{
					real t;
					real_vector3d world_offset;
					real theta;

					theta = arctangent(result->forward.j, result->forward.i);
					t = dot_product3d((real_vector3d const *)&g_camera_script_globals->point, &result->forward);
					t = MIN(t, 0.0f);
					result->focus_position = *global_origin3d;
					result->focus_distance = -t;
					world_offset.i = -t * result->forward.i;
					world_offset.j = -t * result->forward.j;
					world_offset.k = -t * result->forward.k;
					result->focus_offset.i = cosine(theta) * world_offset.i + sine(theta) * world_offset.j;
					result->focus_offset.j = sine(theta) * world_offset.i - cosine(theta) * world_offset.j;
					result->focus_offset.k = world_offset.k;
					result->relative_space_identifier = g_camera_script_globals->relative_object_index;
				}
				else
				{
					result->relative_space_identifier = NONE;
				}

				/* The original does this for the relative camera too, which has just set it to the origin. */
				result->focus_position = g_camera_script_globals->point;
				SET_FLAG(result->flags, _observer_command_valid_bit, true);
			}
			break;
		}

		case _camera_script_mode_point_pan:
		{
			s_scripted_camera_constant_pan *constant_pan = scripted_camera_get_constant_pan();
			real t = constant_pan->pan_navigator.evaluate(game_time_get() - constant_pan->start_time);

			result->timer = 0.0f;
			t = PIN(t, 0.0f, 1.0f);
			{
				real_matrix3x3 temp_space;
				real_matrix4x3 look_matrix;
				real_quaternion temp_quat;

				matrix3x3_from_forward_and_up(&temp_space, &g_camera_script_globals->forward, &g_camera_script_globals->up);
				matrix3x3_rotation_to_quaternion(&temp_space, &temp_quat);
				quaternions_slerp_interpolate_and_normalize(&temp_quat, &constant_pan->target_orientation, t, &temp_quat);
				matrix4x3_from_point_and_quaternion(&look_matrix, global_origin3d, &temp_quat);
				result->forward = look_matrix.forward;
				result->up = look_matrix.up;
			}
			points_interpolate(&g_camera_script_globals->point, &constant_pan->target_point, PIN(t, 0.0f, 1.0f), &result->focus_position);
			SET_FLAG(result->flags, _observer_command_valid_bit, true);
			break;
		}

		case _camera_script_mode_animation:
		{
			real animation_time = 0.0f;
			real_matrix4x3 frame_matrix;

			if (scripted_camera_get_deterministic_animated_camera_matrix(&frame_matrix, &animation_time))
			{
				result->forward = frame_matrix.forward;
				result->up = frame_matrix.up;
				result->focus_position = frame_matrix.position;
				result->focus_distance = 0.0f;
				result->timer = 0.0f;
				SET_FLAG(result->flags, _observer_command_force_time_bit, true);
				SET_FLAG(result->flags, _observer_command_valid_bit, true);
				SET_FLAG(result->flags, _observer_command_ignore_obstructions_bit, true);
				result->relative_space_identifier = NONE;
				valid = true;
			}

			c_prediction_stats::update_cinematic_stats(scripted_camera_get_animation()->animation_name_id, animation_time);
			break;
		}

		case _camera_script_mode_first_person:
		{
			long unit_index = scripted_camera_get_first_person_camera_object();

			if (unit_index != NONE)
			{
				first_person_camera_fake(unit_index, result);
			}
			break;
		}
	}

	g_camera_script_globals->first_update = false;
	result->horizontal_field_of_view = scripted_camera_get_field_of_view();
	result->field_of_view_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
	result->field_of_view_timer = 0.0f;
	observer_validate_camera_command(result);
}

short scripted_camera_time_in_hs_ticks(void)
{
	real game_seconds = game_ticks_to_seconds((real)g_camera_script_globals->game_tick_timer);

	return (short)hs_seconds_to_ticks(game_seconds);
}

long scripted_camera_get_deterministic_cluster_index(void)
{
	long cluster_index = NONE;

	switch (g_camera_script_globals->mode)
	{
		case _camera_script_mode_point:
		{
			cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&g_camera_script_globals->point));
			break;
		}

		case _camera_script_mode_point_pan:
		{
			s_scripted_camera_constant_pan const *constant_pan = scripted_camera_get_constant_pan();

			cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&constant_pan->target_point));
			break;
		}

		case _camera_script_mode_animation:
		{
			real_matrix4x3 camera_matrix;
			real time;

			if (scripted_camera_get_deterministic_animated_camera_matrix(&camera_matrix, &time))
			{
				cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&camera_matrix.position));
			}
			break;
		}

		case _camera_script_mode_first_person:
		{
			long unit_index = scripted_camera_get_first_person_camera_object();

			if (unit_index != NONE)
			{
				real_point3d position;
				real_vector3d forward;

				first_person_camera_deterministic(unit_index, &position, &forward);
				cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&position));
			}
			break;
		}
	}

	return cluster_index;
}

/* ---------- private code */

static void scripted_camera_initialize_for_control_point(void)
{
	g_camera_script_globals->mode = _camera_script_mode_point;
	g_camera_script_globals->first_update = true;
}

static void scripted_camera_initialize_for_constant_pan(void)
{
	g_camera_script_globals->mode = _camera_script_mode_point_pan;
	g_camera_script_globals->first_update = true;
}

static void scripted_camera_initialize_for_animation(void)
{
	g_camera_script_globals->mode = _camera_script_mode_animation;
	g_camera_script_globals->first_update = true;
}

static void scripted_camera_initialize_for_first_person_camera(void)
{
	g_camera_script_globals->mode = _camera_script_mode_first_person;
	g_camera_script_globals->first_update = true;
}

static s_scripted_camera_control_point *scripted_camera_get_control_point(void)
{
	match_assert(THIS_FILE, 1131, g_camera_script_globals->mode==_camera_script_mode_point);

	return &g_camera_script_globals->internal_control_point;
}

static s_scripted_camera_constant_pan *scripted_camera_get_constant_pan(void)
{
	match_assert(THIS_FILE, 1146, g_camera_script_globals->mode==_camera_script_mode_point_pan);

	return &g_camera_script_globals->internal_constant_pan;
}

static s_scripted_camera_animation *scripted_camera_get_animation(void)
{
	match_assert(THIS_FILE, 1153, g_camera_script_globals->mode==_camera_script_mode_animation);

	return &g_camera_script_globals->internal_animation;
}

static bool scripted_camera_get_deterministic_animated_camera_matrix(real_matrix4x3 *out_matrix, real *time)
{
	match_assert(THIS_FILE, 1160, out_matrix);

	bool success = false;
	s_scripted_camera_animation const *camera_animation = scripted_camera_get_animation();
	c_animation_manager temp_manager;

	temp_manager.reset_graph(camera_animation->animation_graph_index, NONE, true);

	c_animation_id animation_id = temp_manager.find_animation(camera_animation->animation_name_id);

	match_assert(THIS_FILE, 1166, time);

	if (animation_id.valid())
	{
		c_model_animation const *animation = temp_manager.get_animation(animation_id);
		real animation_time;
		real_matrix4x3 frame_matrix;

		match_assert(THIS_FILE, 1173, animation);

		if (g_camera_script_globals->relative_object_index != NONE &&
			object_try_and_get_and_verify_type(g_camera_script_globals->relative_object_index, _object_mask_unit) &&
			unit_is_playing_custom_animation(g_camera_script_globals->relative_object_index))
		{
			object_datum *relative_object = object_get(g_camera_script_globals->relative_object_index);
			c_animation_manager const *animation_manager = (c_animation_manager const *)OBJECT_HEADER_BLOCK_GET(g_camera_script_globals->relative_object_index, relative_object, &match_assert_return(THIS_FILE, 1184, relative_object)->object.animation_manager);

			animation_time = animation_manager->get_state_animation_time();
		}
		else
		{
			long elapsed_ticks = game_time_get() - camera_animation->start_tick;

			if (campaign_cinematic_in_progress() && main_time_get_native_tick_rate() > k_animation_frames_per_second)
			{
				/* the animation has a frame for every second tick */
				elapsed_ticks -= elapsed_ticks & 1;
			}

			animation_time = game_ticks_to_seconds((real)elapsed_ticks);
		}

		*time = animation_time;
		temp_manager.animation_get_root_matrix(animation_id, animation_time, NULL, &frame_matrix);

		if (!valid_world_real_point3d(&frame_matrix.position))
		{
			error(_error_silent, "bad camera animation in tag %s", tag_get_name(camera_animation->animation_graph_index));
			frame_matrix.position = *global_origin3d;
		}

		if (camera_animation->relative_cutscene_flag_index != NONE)
		{
			scenario_cutscene_flag const *cutscene_flag = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1212, global_scenario_get())->cutscene_flags, camera_animation->relative_cutscene_flag_index, scenario_cutscene_flag);
			real_vector3d forward;
			real_vector3d up;
			real_matrix4x3 flag_space;

			vector3d_from_euler_angles2d(&forward, &cutscene_flag->facing);
			generate_up_vector3d(&forward, &up);
			matrix4x3_from_point_and_vectors(&flag_space, &cutscene_flag->position, &forward, &up);
			matrix4x3_multiply(&flag_space, &frame_matrix, &frame_matrix);
		}

		*out_matrix = frame_matrix;
		success = true;
	}

	return success;
}

static real scripted_camera_get_field_of_view(void)
{
	real horizontal_field_of_view = observer_suggested_field_of_view();

	if (cinematic_in_progress() && g_camera_script_globals->fov.end != 0.0f)
	{
		if (g_camera_script_globals->fov.time_elapsed >= g_camera_script_globals->fov.time_total)
		{
			horizontal_field_of_view = g_camera_script_globals->fov.end;
		}
		else
		{
			real interpolation_factor = g_camera_script_globals->fov.time_elapsed / g_camera_script_globals->fov.time_total;

			interpolation_factor = PIN(interpolation_factor, 0.0f, 1.0f);
			horizontal_field_of_view = interpolate_linear(g_camera_script_globals->fov.start, g_camera_script_globals->fov.end, interpolation_factor);
		}
	}

	return horizontal_field_of_view;
}

#ifdef TAG_BUILD
static void scripted_camera_print_placement(void)
{
	if (g_camera_script_placement.relative)
	{
		object_datum const *object = object_try_and_get(g_camera_script_placement.relative_object_index);

		if (object)
		{
			scenario_object_name const *object_name = NULL;

			if (object->object.name_index != NONE)
			{
				object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 824, global_scenario_get())->object_names, object->object.name_index, scenario_object_name);
			}

			console_printf("camera point setting is now RELATIVE to %s", object_name == NULL ? "<unnamed>" : object_name->name);
		}
		else
		{
			console_printf("camera point setting is now CHIEF-RELATIVE");
		}
	}
	else
	{
		console_printf("camera point setting is now WORLDSPACE");
	}
}
#endif
