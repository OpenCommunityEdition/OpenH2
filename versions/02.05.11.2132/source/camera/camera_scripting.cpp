/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_graph_definitions.h"
#include "animations/animation_navigator.h"
#include "cache/cache_files.h"
#include "camera/camera_scripting.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/first_person_camera.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "main/console.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/physics_definitions.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\camera\\camera_scripting.cpp"

enum
{
	_camera_script_mode_point = 0,
	_camera_script_mode_point_pan,
	_camera_script_mode_animation,
	_camera_script_mode_first_person,
	_camera_script_mode_dead,
	NUMBER_OF_CAMERA_SCRIPT_MODES
};

/* ---------- types */

/* Moves along a path in a given time, with a different velocity at each end. */
class c_camera_pan_navigator
{
public:
	bool set_parameters(short total_tick_count, short ease_in_tick_count, short ease_out_tick_count, real start_velocity_scale, real end_velocity_scale);
	real evaluate(long current_tick_count);

	real m_a;
	real m_x;
	real m_magic_a;
	real m_magic_b;
	short m_ease_in_ticks;
	short m_ease_out_ticks;
	short m_total_ticks;
	bool m_initialized;
};

struct s_scripted_camera_dolly
{
	real_point3d start_point;
	real_vector3d movement_vector;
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
	short animation_index;
	short relative_cutscene_flag_index;
};

#ifndef _XBOX
/* Which object the camera points placed in the editor are relative to. */
struct s_scripted_camera_placement
{
	bool relative;
	long relative_object_index;
};
#endif

struct s_scripted_camera_globals
{
	bool enabled;
	bool first_update;
	short mode;
	short camera_point_index;
	short camera_type;
	real time_stop;
	real_point3d point;
	real_vector3d forward;
	real_vector3d up;
	real field_of_view;
	long relative_object_index;
	s_scripted_camera_dolly dolly;
	s_scripted_camera_constant_pan constant_pan;
	s_scripted_camera_animation animation;
#ifndef _XBOX
	s_scripted_camera_placement placement;
#endif
};

/* ---------- prototypes */

#ifndef _XBOX
static void scripted_camera_print_placement(void);
#endif

/* ---------- globals */

static s_scripted_camera_globals camera_script_globals =
{
	false,
	false,
	NONE,
	NONE,
	_scenario_camera_type_target_relative,
	0.0f,
	{ 0.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, 1.0f },
	{ 0.0f, 1.0f, 0.0f },
	observer_default_field_of_view(),
	NONE,
	{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
	{ { 0.0f, 0.0f, 0.0f }, { { 0.0f, 0.0f, 0.0f }, 1.0f }, 0, { 0.0f, 0.0f, 0.0f, 0.0f, 0, 0 } },
	{ NONE, NONE, NONE, NONE },
#ifndef _XBOX
	{ false, NONE }
#endif
};

/* ---------- public code */

bool c_camera_pan_navigator::set_parameters(short total_tick_count, short ease_in_tick_count, short ease_out_tick_count, real start_velocity_scale, real end_velocity_scale)
{
	bool success = false;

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
				m_magic_a = (m_x - m_a) / (ease_in_tick_count * 2.0f);
			}
			else
			{
				m_magic_a = 0.0f;
			}
			if (ease_out_tick_count > 0)
			{
				m_magic_b = (end_velocity_scale - 1.0f) * m_x / (ease_out_tick_count * 2.0f);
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
		real_vector3d t2_vector;
		real_vector3d acceleration_vector;
		real_vector3d t_vector;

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

void scripted_camera_enable(bool enabled)
{
	camera_script_globals.enabled = enabled;
	camera_script_globals.first_update = true;
}

void scripted_camera_set_animation_relative(long animation_graph_index, char const *animation_name, long unit_index, short flag_index)
{
	if (animation_graph_index != NONE)
	{
		animation_graph const *animation_graph_definition = animation_graph_definition_get(animation_graph_index);

		if (animation_graph_definition)
		{
			c_animation2_graph_definition const *animation2_graph = animation_graph_get_animation2_graph(animation_graph_definition);

			if (animation2_graph)
			{
				c_animation2_graph_definition const *default_graph = animation2_graph_definition_get(animation2_graph->m_graph_index);

				if (default_graph)
				{
					c_animation2_rig_definition *rig = default_graph->get_rig(animation2_graph->m_default_rig_index);
					long animation_index = rig->find_animation(string_id_exists(animation_name));
					animation const *animation = rig->get_animation(animation_index);

					if (animation)
					{
						camera_script_globals.mode = _camera_script_mode_animation;
						camera_script_globals.first_update = true;
						camera_script_globals.animation.animation_graph_index = animation_graph_index;
						camera_script_globals.animation.animation_index = (short)animation_index;
						camera_script_globals.animation.relative_cutscene_flag_index = flag_index;
						camera_script_globals.camera_type = _scenario_camera_type_target_relative;
						camera_script_globals.camera_point_index = NONE;
						camera_script_globals.relative_object_index = NONE;
						camera_script_globals.field_of_view = observer_default_field_of_view();
						camera_script_globals.animation.start_tick = game_time_get();
						camera_script_globals.time_stop = animation->frame_count / (real)TICKS_PER_SECOND;
						if (unit_index != NONE && unit_try_and_get(unit_index) && unit_is_playing_custom_animation(unit_index))
						{
							camera_script_globals.relative_object_index = unit_index;
						}
						else
						{
							camera_script_globals.relative_object_index = NONE;
						}
					}
				}
			}
		}
	}
}

void scripted_camera_set_animation(long animation_graph_index, char const *animation_name)
{
	scripted_camera_set_animation_relative(animation_graph_index, animation_name, NONE, NONE);
}

void scripted_camera_set_first_person(long unit_index)
{
	if (unit_index != NONE)
	{
		camera_script_globals.mode = _camera_script_mode_first_person;
		camera_script_globals.first_update = true;
		camera_script_globals.relative_object_index = unit_index;
	}
	else
	{
		error(_error_silent, "cannot set first person camera on a unit that doesn't exist.");
	}
}

void scripted_camera_set_dead(long unit_index)
{
	if (unit_index != NONE)
	{
		camera_script_globals.mode = _camera_script_mode_dead;
		camera_script_globals.first_update = true;
		camera_script_globals.relative_object_index = unit_index;
	}
	else
	{
		error(_error_silent, "cannot set first person camera on a unit that doesn't exist.");
	}
}

long scripted_camera_get_first_person_camera_object(void)
{
	long object_index = NONE;

	if (camera_script_globals.enabled && camera_script_globals.mode == _camera_script_mode_first_person)
	{
		object_index = camera_script_globals.relative_object_index;
	}

	return object_index;
}

void scripted_camera_predict(short camera_point_index)
{
	scenario const *scenario = global_scenario_get();

	if (camera_point_index >= 0 && camera_point_index < scenario->cutscene_camera_points.count)
	{
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&scenario->cutscene_camera_points, camera_point_index, scenario_cutscene_camera_point);

		render_visibility_predict_resources_for_camera_point(camera_point);
	}
	else
	{
		error(_error_silent, "script called camera predict with invalid camera point (%d)", camera_point_index);
	}
}

void scripted_camera_set(short camera_point_index, short hs_tick_count, long relative_to_object_index)
{
	scenario const *scenario = global_scenario_get();

	if (camera_point_index >= 0 && camera_point_index < scenario->cutscene_camera_points.count)
	{
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&scenario->cutscene_camera_points, camera_point_index, scenario_cutscene_camera_point);
		real interpolation_seconds = hs_tick_count;

		interpolation_seconds /= TICKS_PER_SECOND;
		camera_script_globals.mode = _camera_script_mode_point;
		camera_script_globals.first_update = true;
		camera_script_globals.camera_type = camera_point->type;
		camera_script_globals.camera_point_index = camera_point_index;
		camera_script_globals.point = camera_point->position;
		vectors3d_from_euler_angles3d(&camera_script_globals.forward, &camera_script_globals.up, &camera_point->orientation);
		camera_script_globals.field_of_view = camera_point->field_of_view == 0.0f ? observer_default_field_of_view() : camera_point->field_of_view;
		camera_script_globals.time_stop = interpolation_seconds;
		if (relative_to_object_index != NONE)
		{
			switch (camera_script_globals.camera_type)
			{
				case _scenario_camera_type_target_relative:
				{
					break;
				}

				case _scenario_camera_type_ignore_target_orientation:
				{
					real_matrix4x3 camera_transform;

					scripted_camera_get_relative_object_space(relative_to_object_index, &camera_transform);
					matrix4x3_transform_vector(&camera_transform, &camera_script_globals.forward, &camera_script_globals.forward);
					matrix4x3_transform_vector(&camera_transform, &camera_script_globals.up, &camera_script_globals.up);
					matrix4x3_transform_vector(&camera_transform, (real_vector3d const *)&camera_script_globals.point, (real_vector3d *)&camera_script_globals.point);
					break;
				}

				case _scenario_camera_type_ignore_target_updates:
				{
					real_matrix4x3 camera_transform;

					scripted_camera_get_relative_object_space(relative_to_object_index, &camera_transform);
					matrix4x3_transform_point(&camera_transform, &camera_script_globals.point, &camera_script_globals.point);
					matrix4x3_transform_vector(&camera_transform, &camera_script_globals.forward, &camera_script_globals.forward);
					matrix4x3_transform_vector(&camera_transform, &camera_script_globals.up, &camera_script_globals.up);
					relative_to_object_index = NONE;
					break;
				}

				case _scenario_camera_type_dolly:
				{
					real_matrix4x3 camera_transform;

					scripted_camera_get_relative_object_space(relative_to_object_index, &camera_transform);
					matrix4x3_transform_vector(&camera_transform, &camera_script_globals.forward, &camera_script_globals.forward);
					matrix4x3_transform_vector(&camera_transform, &camera_script_globals.up, &camera_script_globals.up);
					matrix4x3_transform_vector(&camera_transform, (real_vector3d const *)&camera_script_globals.point, (real_vector3d *)&camera_script_globals.point);
					camera_script_globals.dolly.start_point = camera_transform.position;
					cross_product3d(&camera_script_globals.forward, &camera_script_globals.up, &camera_script_globals.dolly.movement_vector);
					normalize3d(&camera_script_globals.dolly.movement_vector);
					break;
				}

				default:
				{
					match_unreachable(THIS_FILE, 415);
					break;
				}
			}
		}
		camera_script_globals.relative_object_index = relative_to_object_index;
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
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_camera_points, camera_point_index, scenario_cutscene_camera_point);

		camera_script_globals.constant_pan.target_point = camera_point->position;
		{
			real_matrix3x3 i_hate_this;
			real_matrix4x3 temp_matrix;

			matrix4x3_rotation_from_angles(&temp_matrix, camera_point->orientation.yaw, camera_point->orientation.pitch, camera_point->orientation.roll);
			i_hate_this.forward = temp_matrix.forward;
			i_hate_this.up = temp_matrix.up;
			i_hate_this.left = temp_matrix.left;
			matrix3x3_rotation_to_quaternion(&i_hate_this, &camera_script_globals.constant_pan.target_orientation);
		}
		camera_script_globals.constant_pan.start_time = game_time_get();
		camera_script_globals.constant_pan.pan_navigator.set_parameters(hs_tick_count, 0, 0, 1.0f, 1.0f);
		camera_script_globals.mode = _camera_script_mode_point_pan;
	}
	else
	{
		scripted_camera_set_absolute(camera_point_index, hs_tick_count);
	}
}

void scripted_camera_pan(short start_camera_point_index, short end_camera_point_index, short total_hs_ticks, short ease_in_hs_ticks, real start_velocity_scale, short ease_out_hs_ticks, real end_velocity_scale)
{
	scripted_camera_set_absolute(start_camera_point_index, 0);
	if (camera_script_globals.constant_pan.pan_navigator.set_parameters(total_hs_ticks, ease_in_hs_ticks, ease_out_hs_ticks, start_velocity_scale, end_velocity_scale))
	{
		scenario_cutscene_camera_point const *camera_point = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_camera_points, end_camera_point_index, scenario_cutscene_camera_point);

		camera_script_globals.constant_pan.target_point = camera_point->position;
		{
			real_matrix3x3 i_hate_this;
			real_matrix4x3 temp_matrix;

			matrix4x3_rotation_from_angles(&temp_matrix, camera_point->orientation.yaw, camera_point->orientation.pitch, camera_point->orientation.roll);
			i_hate_this.forward = temp_matrix.forward;
			i_hate_this.up = temp_matrix.up;
			i_hate_this.left = temp_matrix.left;
			matrix3x3_rotation_to_quaternion(&i_hate_this, &camera_script_globals.constant_pan.target_orientation);
		}
		camera_script_globals.constant_pan.start_time = game_time_get();
		camera_script_globals.mode = _camera_script_mode_point_pan;
	}
	else
	{
		error(_error_silent, "### WARNING: invalid parameters to camera_pan, will do constant pan");
		scripted_camera_set_pan(end_camera_point_index, total_hs_ticks);
	}
}

void scripted_camera_set_camera_point_relative(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view, short hs_tick_count, long relative_to_object_index, bool update)
{
	camera_script_globals.mode = _camera_script_mode_point;
	camera_script_globals.camera_type = _scenario_camera_type_target_relative;
	camera_script_globals.camera_point_index = NONE;
	camera_script_globals.point = *position;
	camera_script_globals.forward = *forward;
	camera_script_globals.up = *up;
	camera_script_globals.field_of_view = field_of_view == 0.0f ? observer_default_field_of_view() : field_of_view;
	camera_script_globals.time_stop = hs_tick_count / (real)TICKS_PER_SECOND;
	camera_script_globals.relative_object_index = relative_to_object_index;

	if (update)
	{
		director_update(0.0f);
		observer_update(_real_epsilon);
	}
}

void scripted_camera_set_camera_point_absolute(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view, short hs_tick_count, bool update)
{
	scripted_camera_set_camera_point_relative(position, forward, up, field_of_view, hs_tick_count, NONE, update);
}

void scripted_camera_set_camera_point_absolute_adjust_to_relative(real_point3d const *absolute_position, real_vector3d const *absolute_forward, real_vector3d const *absolute_up, real field_of_view, short hs_tick_count, long relative_to_object_index, bool update)
{
	if (object_try_and_get(relative_to_object_index))
	{
		real_matrix4x3 object_space;
		real_point3d true_position;
		real_vector3d true_forward;
		real_vector3d true_up;

		scripted_camera_get_relative_object_space(relative_to_object_index, &object_space);
		matrix4x3_inverse_transform_point(&object_space, absolute_position, &true_position);
		matrix4x3_inverse_transform_vector(&object_space, absolute_forward, &true_forward);
		matrix4x3_inverse_transform_vector(&object_space, absolute_up, &true_up);
		scripted_camera_set_camera_point_relative(&true_position, &true_forward, &true_up, field_of_view, hs_tick_count, relative_to_object_index, update);
	}
	else
	{
		scripted_camera_set_camera_point_absolute(absolute_position, absolute_forward, absolute_up, field_of_view, hs_tick_count, update);
	}
}

void scripted_camera_get_relative_object_space(long relative_object_index, real_matrix4x3 *out_object_space)
{
	if (object_try_and_get(relative_object_index))
	{
		bool found = false;
		object_datum const *vehicle = (object_datum *)object_try_and_get_and_verify_type(relative_object_index, _object_mask_vehicle);

		if (vehicle)
		{
			long definition_index = vehicle->definition_index;

			if (definition_index != NONE)
			{
				object_definition const *object_definition = object_definition_get(definition_index);

				if (object_definition->object.model.index != NONE)
				{
					s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);

					if (model_definition->physics.index != NONE && model_definition->render_model.index != NONE)
					{
						physics_definition const *physics = physics_definition_get(model_definition->physics.index);
						render_model_definition const *render_model = render_model_definition_get(model_definition->render_model.index);
						real_matrix4x3 const *default_inverse_matrix;
						real_point3d com;

						*out_object_space = *object_get_node_matrix(relative_object_index, 0);
						default_inverse_matrix = model_get_default_inverse_matrix(render_model, 0);
						matrix4x3_transform_point(default_inverse_matrix, &physics->center_of_mass, &com);
						matrix4x3_transform_vector(out_object_space, (real_vector3d *)&com, (real_vector3d *)&com);
						add_vectors3d((real_vector3d *)&out_object_space->position, (real_vector3d *)&com, (real_vector3d *)&out_object_space->position);
						found = true;
					}
				}
			}
		}

		if (!found)
		{
			real_point3d position;
			real_vector3d forward;
			real_vector3d up;

			object_get_origin(relative_object_index, &position);
			object_get_orientation(relative_object_index, &forward, &up);
			matrix4x3_from_point_and_vectors(out_object_space, &position, &forward, &up);
		}
	}
	else
	{
		*out_object_space = *global_identity4x3;
	}
}

#ifndef _XBOX
void scripted_camera_adjust_placement(real_point3d *position)
{
	if (camera_script_globals.placement.relative)
	{
		object_datum const *object = object_try_and_get(camera_script_globals.placement.relative_object_index);

		if (!object)
		{
			long chief_index = object_index_from_name_index(scenario_object_name_index_from_string(global_scenario_get(), "chief"));

			object = object_try_and_get(chief_index);
		}

		if (object)
		{
			position->x -= object->object.bounding_sphere_center.x;
			position->y -= object->object.bounding_sphere_center.y;
			position->z -= object->object.bounding_sphere_center.z;
		}
		else
		{
			console_printf("### WARNING couldn't find an object to adjust camera placement for");
		}
	}
}

void scripted_camera_set_placement_relative(long object_index)
{
	camera_script_globals.placement.relative_object_index = object_index;
	camera_script_globals.placement.relative = object_index != NONE;
	scripted_camera_print_placement();
}

void scripted_camera_set_placement_absolute(void)
{
	camera_script_globals.placement.relative_object_index = NONE;
	camera_script_globals.placement.relative = false;
	scripted_camera_print_placement();
}
#endif

short scripted_camera_next_camera_point(void)
{
	return camera_script_globals.camera_point_index;
}

long scripted_camera_object_relative_to(void)
{
	return camera_script_globals.relative_object_index;
}

void scripted_camera_update(void *unused_void_camera, camera_control const *controls, observer_command *result)
{
	dead_camera *camera = (dead_camera *)unused_void_camera;
	bool valid = true;
	real speed = game_time_get_speed();

	result->flags = 0;
	SET_FLAG(result->flags, _observer_command_force_time_bit, true);
	SET_FLAG(result->flags, _observer_command_freeze_camera_bit, game_time_get_paused());

	switch (camera_script_globals.mode)
	{
		case _camera_script_mode_point:
		{
			if (camera_script_globals.relative_object_index != NONE)
			{
				object_datum const *object = object_try_and_get(camera_script_globals.relative_object_index);

				if (object)
				{
					scripted_camera_get_relative_object_space(camera_script_globals.relative_object_index, &result->focus_space);

					switch (camera_script_globals.camera_type)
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
							real_plane3d dolly_plane;
							real dolly_t;

							result->focus_space.forward = *global_forward3d;
							result->focus_space.up = *global_up3d;
							result->focus_space.left = *global_left3d;
							plane3d_from_point_and_normal(&dolly_plane, &result->focus_space.position, &camera_script_globals.dolly.movement_vector);
							dolly_t = vector_intersect_plane3d(&camera_script_globals.dolly.start_point, &camera_script_globals.dolly.movement_vector, &dolly_plane);
							point_from_line3d(&camera_script_globals.dolly.start_point, &camera_script_globals.dolly.movement_vector, dolly_t, &result->focus_space.position);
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
				result->timer = speed != 0.0f ? camera_script_globals.time_stop / speed : 0.0f;
				result->horizontal_field_of_view = camera_script_globals.field_of_view;
				result->forward = camera_script_globals.forward;
				result->up = camera_script_globals.up;

				if (camera_script_globals.relative_object_index != NONE)
				{
					real t;
					real theta;
					real_vector3d world_offset;

					theta = arctangent(result->forward.j, result->forward.i);
					t = dot_product3d((real_vector3d const *)&camera_script_globals.point, &result->forward);
					t = MIN(t, 0.0f);
					result->focus_position = *global_origin3d;
					result->focus_distance = -t;
					world_offset.i = -t * result->forward.i;
					world_offset.j = -t * result->forward.j;
					world_offset.k = -t * result->forward.k;
					result->focus_offset.i = cosine(theta) * world_offset.i + sine(theta) * world_offset.j;
					result->focus_offset.j = sine(theta) * world_offset.i - cosine(theta) * world_offset.j;
					result->focus_offset.k = world_offset.k;
					result->relative_space_identifier = camera_script_globals.relative_object_index;
				}
				else
				{
					result->relative_space_identifier = NONE;
				}

				/* This is done for the relative camera too, which has just set it to the origin. */
				result->focus_position = camera_script_globals.point;
				SET_FLAG(result->flags, _observer_command_valid_bit, true);
			}
			break;
		}

		case _camera_script_mode_point_pan:
		{
			real t = camera_script_globals.constant_pan.pan_navigator.evaluate(game_time_get() - camera_script_globals.constant_pan.start_time);

			result->timer = 0.0f;
			result->horizontal_field_of_view = camera_script_globals.field_of_view;

			if (t < 1.0f)
			{
				real_quaternion temp_quat;
				real_matrix3x3 temp_space;
				real_matrix4x3 look_matrix;

				matrix3x3_from_forward_and_up(&temp_space, &camera_script_globals.forward, &camera_script_globals.up);
				matrix3x3_rotation_to_quaternion(&temp_space, &temp_quat);
				quaternions_slerp_interpolate_and_normalize(&temp_quat, &camera_script_globals.constant_pan.target_orientation, t, &temp_quat);
				matrix4x3_from_point_and_quaternion(&look_matrix, global_origin3d, &temp_quat);
				result->forward = look_matrix.forward;
				result->up = look_matrix.up;
			}
			else
			{
				real_matrix4x3 look_matrix;

				matrix4x3_from_point_and_quaternion(&look_matrix, global_origin3d, &camera_script_globals.constant_pan.target_orientation);
				camera_script_globals.point = camera_script_globals.constant_pan.target_point;
				camera_script_globals.forward = look_matrix.forward;
				camera_script_globals.up = look_matrix.up;
				result->forward = look_matrix.forward;
				result->up = look_matrix.up;
				camera_script_globals.mode = _camera_script_mode_point;
			}

			points_interpolate(&camera_script_globals.point, &camera_script_globals.constant_pan.target_point, PIN(t, 0.0f, 1.0f), &result->focus_position);
			SET_FLAG(result->flags, _observer_command_valid_bit, true);
			return;
		}

		case _camera_script_mode_animation:
		{
			animation_graph const *animation_graph_definition = animation_graph_definition_get(camera_script_globals.animation.animation_graph_index);
			c_animation2_graph_definition const *animation2_graph = animation_graph_get_animation2_graph(animation_graph_definition);
			c_animation2_graph_definition const *default_graph = animation2_graph_definition_get(animation2_graph->m_graph_index);
			c_animation2_rig_definition const *rig = default_graph->get_rig(animation2_graph->m_default_rig_index);
			animation const *animation = rig->get_animation(camera_script_globals.animation.animation_index);
			short frame_index;
			real_matrix4x3 frame_matrix;

			if (camera_script_globals.relative_object_index != NONE && unit_try_and_get(camera_script_globals.relative_object_index) && unit_is_playing_custom_animation(camera_script_globals.relative_object_index))
			{
				frame_index = (short)object_get(camera_script_globals.relative_object_index)->object.animation.get_frame_index();
			}
			else
			{
				frame_index = (short)(game_time_get() - camera_script_globals.animation.start_tick);
				frame_index = PIN(frame_index, 0, animation->frame_count - 1);
			}

			rig->animation_get_root_matrix(camera_script_globals.animation.animation_index, frame_index, NULL, &frame_matrix);

			if (camera_script_globals.animation.relative_cutscene_flag_index != NONE)
			{
				scenario_cutscene_flag const *cutscene_flag = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, camera_script_globals.animation.relative_cutscene_flag_index, scenario_cutscene_flag);
				real_vector3d forward;
				real_vector3d up;
				real_matrix4x3 flag_space;

				vector3d_from_euler_angles2d(&forward, &cutscene_flag->facing);
				observer_up_from_forward(&forward, &up);
				matrix4x3_from_point_and_vectors(&flag_space, &cutscene_flag->position, &forward, &up);
				matrix4x3_multiply(&flag_space, &frame_matrix, &frame_matrix);
			}

			result->horizontal_field_of_view = observer_default_field_of_view();
			result->forward = frame_matrix.forward;
			result->up = frame_matrix.up;
			result->focus_position = frame_matrix.position;
			result->focus_distance = 0.0f;
			result->timer = 0.0f;
			SET_FLAG(result->flags, _observer_command_force_time_bit, true);
			SET_FLAG(result->flags, _observer_command_valid_bit, true);
			SET_FLAG(result->flags, _observer_command_ignore_obstructions_bit, true);
			result->relative_space_identifier = NONE;

			bool valid = true;

			valid &= valid_real_vector3d_axes2(&result->forward, &result->up);
			valid &= valid_world_real_point3d(&result->focus_position);
			valid &= valid_world_real_point3d((real_point3d *)&result->focus_offset);
			valid &= valid_real_vector3d(&result->focus_velocity);
			valid &= valid_focus_distance(result->focus_distance);
			valid &= valid_field_of_view(result->horizontal_field_of_view);
			valid &= valid_timer(result->timer);
			break;
		}

		case _camera_script_mode_first_person:
		{
			if (unit_try_and_get(camera_script_globals.relative_object_index))
			{
				first_person_camera_fake(camera_script_globals.relative_object_index, result);
			}
			break;
		}

		case _camera_script_mode_dead:
		{
			if (unit_try_and_get(camera_script_globals.relative_object_index))
			{
				if (camera_script_globals.first_update)
				{
					dead_camera_new(camera, controls->user_index, camera_script_globals.relative_object_index);
				}

				dead_camera_update(camera, controls, result);
			}
			break;
		}
	}

	camera_script_globals.time_stop = MAX(0.0f, camera_script_globals.time_stop - speed * controls->seconds_elapsed);
	camera_script_globals.first_update = false;

	match_assert_valid_observer_command(THIS_FILE, 1006, result);
}

short scripted_camera_time(void)
{
	return (short)(TICKS_PER_SECOND * camera_script_globals.time_stop);
}

#ifndef _XBOX
/* ---------- private code */

static void scripted_camera_print_placement(void)
{
	if (camera_script_globals.placement.relative)
	{
		object_datum const *object = object_try_and_get(camera_script_globals.placement.relative_object_index);

		if (object)
		{
			scenario_object_name const *object_name = object->object.name_index != NONE ? TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, object->object.name_index, scenario_object_name) : NULL;

			console_printf("camera point setting is now RELATIVE to %s", object_name ? object_name->name : "<unnamed>");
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
