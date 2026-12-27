/* ---------- headers */

#include "stdafx.h"
#include "sapien/light_volume_picker.h"

#include <algorithm>
#include <map>
#include <vector>

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "boost/bind.hpp"
#include "boost/function.hpp"
#include "game/game_globals.h"
#include "main/console.h"
#include "math/real_math.h"
#include "networking/tools/remote_command.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/create_tool_interface.h"
#include "sapien/create_tool_old_markers.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/editor_windows.h"
#include "sapien/game_view_interface.h"
#include "sapien/generic_scenario_object_move_tasks.h"
#include "sapien/render_z_fail_primitives.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_move_tasks.h"
#include "scenario/scenario.h"
#include "scenario/scenario_lights.h"
#include "scenario/scenario_object_definitions.h"
#include "tag_files/tag_groups.h"

/* boost/function.hpp includes <cassert>, which replaced Bungie's assert(): the assertions of the headers after it are not in the code. */
#undef match_assert
#define match_assert(file, line, expression) do {} while (0)

#include "sapien/tag_block_interface.h"

/* ---------- constants */

#define THIS_FILE ".\\light_volume_picker.cpp"

#define CUTOFF_PLANE_FLAGS (FLAG(_volume_pick_cutoff_distance) | FLAG(_volume_pick_projection))

/* Whether one of these handles of the light is under the mouse. */
#define HANDLE_SELECTED(type_flags) (highlighted && (selected_flags & (type_flags)))

/* the axis on which the plane of a rotation handle stands */
static long const light_volume_rotation_axes[] = { 2, 0, 1 };

/* ---------- inline functions */

inline real fast_abs(real x)
{
	*(unsigned long *)&x &= 0x7fffffff;

	return x;
}

#include "sapien/light_volume_wrapper.inl"

/* ---------- types */

class light_volume_move_task : public create_tool_default_move_task
{
public:
	light_volume_move_task(scenario_object_collection &new_collection) :
		collection(new_collection)
	{
	}

	virtual bool dispose(create_tool_interface *tool, point2d const &screen_point)
	{
		remote_modify_light(collection.size(), tool->get_focus_index(), true);

		return true;
	}

protected:
	s_scenario_light *get_light(long light_index) const
	{
		return (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);
	}

	scenario_object_collection &collection;
};

/* Moves the source or the target point along an axis. */
class light_volume_move_axis_task : public light_volume_move_task
{
public:
	light_volume_move_axis_task(scenario_object_collection &new_collection) :
		light_volume_move_task(new_collection),
		local_axis_component(NONE)
	{
	}

	void set_attribute(long new_axis, light_volume_attribute<real_point3d> *new_point_attribute)
	{
		local_axis_component = new_axis;
		point_attribute = new_point_attribute;
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		s_scenario_light *light = get_light(tool->get_focus_index());
		real_point3d world_pos;
		real_vector3d world_ray;
		real_vector3d axis;

		original_light = *light;
		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
		axis = *global_zero_vector3d;

		if (tool->use_object_local_axes())
		{
			real_matrix4x3 light_space_transform;

			light_get_local_transform(*light, &light_space_transform);
			axis = light_space_transform.basis[local_axis_component];
		}
		else
		{
			axis.n[local_axis_component] = 1.0f;
		}

		real_point3d position = point_attribute->get_value(*light);

		translate_task.set_axis(axis);
		translate_task.set_position(position);
		translate_task.initialize(screen_point);
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		real_point3d new_position;
		long light_index;
		s_scenario_light *light;

		translate_task.move_to(screen_point);
		translate_task.get_position(&new_position);
		light_index = tool->get_focus_index();
		light = get_light(light_index);
		*light = original_light;
		point_attribute->set_value(light, new_position);
		remote_modify_light(collection.size(), light_index, false);
		editor_set_modified(NONE, true);
	}

private:
	simple_axis_translate_task translate_task;
	long local_axis_component;
	s_scenario_light original_light;
	light_volume_attribute<real_point3d> *point_attribute;
};

/* Moves the falloff plane or the cutoff plane. */
class light_volume_move_plane_task : public light_volume_move_task
{
public:
	light_volume_move_plane_task(scenario_object_collection &new_collection) :
		light_volume_move_task(new_collection)
	{
	}

	void set_attributes(light_volume_attribute<real> *new_distance_attribute, light_volume_attribute<real_point3d> *new_point_attribute)
	{
		distance_attribute = new_distance_attribute;
		point_attribute = new_point_attribute;
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		s_scenario_light *light = get_light(tool->get_focus_index());
		real_matrix4x3 matrix;

		if (light_get_type(*light) != _light_type_spherical)
		{
			matrix4x3_rotation_from_angles(&matrix, light->object.rotation.yaw, light->object.rotation.pitch, light->object.rotation.roll);
			direction = matrix.up;
		}
		else
		{
			real_vector3d ray_to_collision;

			{
				real_plane3d light_sphere_collision_plane;
				real_point3d world_point;
				real_vector3d world_ray;
				real_point3d editor_point;

				plane3d_from_point_and_normal(&light_sphere_collision_plane, &light->object.position, &editor_render_camera.forward);
				global_game_view->inverse_transform_screen_point(screen_point, &world_point, &world_ray);
				point_from_line3d(&world_point, &world_ray, vector_intersect_plane3d(&world_point, &world_ray, &light_sphere_collision_plane), &editor_point);
				vector_from_points3d(&light->object.position, &editor_point, &ray_to_collision);
				matrix4x3_transform_vector(&editor_render_projection.world_to_view, &ray_to_collision, &ray_to_collision);
				ray_to_collision.k = 0.0f;
			}

			if (realcmp(normalize3d(&ray_to_collision), 0.0f))
			{
				ray_to_collision = *global_forward3d;
			}

			direction = *global_zero_vector3d;

			{
				real_vector3d camera_right;

				cross_product3d(&editor_render_camera.forward, &editor_render_camera.up, &camera_right);
				normalize3d(&camera_right);
				scale_vector3d(&editor_render_camera.up, -ray_to_collision.j, &direction);
				point_from_line3d((real_point3d *)&direction, &camera_right, ray_to_collision.i, (real_point3d *)&direction);
				normalize3d(&direction);
			}
		}

		{
			real_point3d world_point;
			real_vector3d world_ray;

			global_game_view->inverse_transform_screen_point(screen_point, &world_point, &world_ray);
			calculate_point_on_plane_from_ray(*light, world_point, world_ray, &hit_point);
		}

		original_falloff_distance = light->light.falloff_distance;
		original_cutoff_distance = light->light.cutoff_distance;

		real cutoff_distance = light->light.cutoff_distance;

		if (cutoff_distance > _valid_real_epsilon)
		{
			falloff_fraction = original_falloff_distance / cutoff_distance;
		}
		else
		{
			falloff_fraction = 1.0f;
		}
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		long light_index = tool->get_focus_index();
		s_scenario_light *light = get_light(light_index);
		real_point3d world_pos;
		real_vector3d world_vec;
		real distance;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);
		distance = find_closest_point_to_ray_from_ray(&hit_point, &direction, &world_pos, &world_vec);
		double new_distance = distance_attribute->get_value(*light) + distance;

		light->light.falloff_distance = original_falloff_distance;
		distance = new_distance;
		light->light.cutoff_distance = original_cutoff_distance;
		distance_attribute->set_value(light, distance);
		calculate_point_on_plane_from_ray(*light, world_pos, world_vec, &hit_point);
		remote_modify_light(collection.size(), light_index, false);
		editor_set_modified(NONE, true);
	}

private:
	void calculate_point_on_plane_from_ray(s_scenario_light const &light, real_point3d const &ray_origin, real_vector3d const &ray_direction, real_point3d *plane_point) const
	{
		real distance;

		if (light_get_type(light) != _light_type_spherical)
		{
			real_point3d plane_reference_point = point_attribute->get_value(light);
			double plane_distance = distance_attribute->get_value(light);
			real_plane3d plane;

			point_from_line3d(&plane_reference_point, &direction, plane_distance, &plane_reference_point);
			plane.n = direction;
			plane.d = plane_reference_point.y * plane.n.j + plane_reference_point.x * plane.n.i + plane_reference_point.z * plane.n.k;
			distance = vector_intersect_plane3d(&ray_origin, &ray_direction, &plane);
		}
		else
		{
			real_point3d ray_reference_point = point_attribute->get_value(light);

			distance = find_closest_point_to_ray_from_ray(&ray_origin, &ray_direction, &ray_reference_point, &direction);
		}

		point_from_line3d(&ray_origin, &ray_direction, distance, plane_point);
	}

	light_volume_attribute<real> *distance_attribute;
	light_volume_attribute<real_point3d> *point_attribute;
	real_point3d hit_point;
	real_vector3d direction;
	real original_near_distance;
	real original_falloff_distance;
	real original_cutoff_distance;
	real falloff_fraction;
};

/* Changes a size of the light with the distance of the mouse from the axis of the light. */
class light_volume_adjust_scale_task : public light_volume_move_task
{
public:
	light_volume_adjust_scale_task(scenario_object_collection &new_collection) :
		light_volume_move_task(new_collection)
	{
	}

	void set_attributes(light_volume_attribute<real> *new_scale_attribute, light_volume_attribute<real> *new_distance_attribute, light_volume_attribute<real_point3d> *new_point_attribute)
	{
		scale_attribute = new_scale_attribute;
		distance_attribute = new_distance_attribute;
		point_attribute = new_point_attribute;
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		s_scenario_light *light = get_light(tool->get_focus_index());

		original_light = *light;

		{
			real_matrix4x3 matrix;

			light_get_local_transform(*light, &matrix);

			real_vector3d reference_normal = matrix.up;

			center = point_attribute->get_value(*light);

			if (distance_attribute)
			{
				point_from_line3d(&center, &reference_normal, distance_attribute->get_value(*light), &center);
			}

			plane3d_from_point_and_normal(&plane, &center, &reference_normal);
		}

		{
			real_point3d world_pos;
			real_vector3d world_vec;
			real_point3d collision_point;

			global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);
			calculate_hit_point(world_pos, world_vec, &collision_point);
			vector_from_points3d(&center, &collision_point, &original_offset);
		}

		original_scale = scale_attribute->get_value(*light);
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		long light_index = tool->get_focus_index();
		s_scenario_light *light = get_light(light_index);
		real_point3d world_pos;
		real_vector3d world_vec;
		real_point3d collision_point;
		real_vector3d collision_vector;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);
		calculate_hit_point(world_pos, world_vec, &collision_point);
		vector_from_points3d(&center, &collision_point, &collision_vector);

		real new_scale = dot_product3d(&collision_vector, &original_offset);

		new_scale /= magnitude_squared3d(&original_offset);
		new_scale *= original_scale;
		*light = original_light;
		scale_attribute->set_value(light, new_scale);
		remote_modify_light(collection.size(), light_index, false);
	}

private:
	void calculate_hit_point(real_point3d const &ray_origin, real_vector3d const &ray_direction, real_point3d *hit_point) const
	{
		real t = vector_intersect_plane3d(&ray_origin, &ray_direction, &plane);

		point_from_line3d(&ray_origin, &ray_direction, t, hit_point);
	}

	light_volume_attribute<real> *scale_attribute;
	light_volume_attribute<real> *distance_attribute;
	light_volume_attribute<real_point3d> *point_attribute;
	s_scenario_light original_light;
	real original_scale;
	real_plane3d plane;
	real_point3d center;
	real_vector3d original_offset;
};

/* Moves the target point in the cutoff plane. */
class light_volume_move_target_point_task : public light_volume_move_task
{
public:
	light_volume_move_target_point_task(scenario_object_collection &new_collection) :
		light_volume_move_task(new_collection)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		long light_index = tool->get_focus_index();
		s_scenario_light *light = get_light(light_index);

		editor.set_light(collection.size(), light_index, light, global_light_volume_editing_flags);

		{
			real_matrix4x3 light_space_transform;
			real_plane3d cutoff_plane;

			light_get_local_transform(*light, &light_space_transform);
			plane3d_from_point_and_normal(&cutoff_plane, &light->light.target_point, &light_space_transform.up);
			move_task.set_plane(cutoff_plane);
			move_task.set_position(light->light.target_point);
		}

		move_task.initialize(screen_point);
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		move_task.move_to(screen_point);

		long light_index = tool->get_focus_index();
		s_scenario_light *light = get_light(light_index);
		real_point3d new_position;

		move_task.get_position(&new_position);

		{
			real_matrix4x3 light_space_transform;
			real_point3d local_target_point;

			light_get_local_transform(*light, &light_space_transform);
			matrix4x3_inverse_transform_point(&light_space_transform, &new_position, &local_target_point);

			real scale = (real)tan(MAXIMUM_LIGHT_TARGET_ANGLE) * local_target_point.z;
			real radius = square_root(local_target_point.y * local_target_point.y + local_target_point.x * local_target_point.x);

			scale = MIN(radius, scale) / radius;
			local_target_point.x *= scale;
			local_target_point.y *= scale;
			matrix4x3_transform_point(&light_space_transform, &local_target_point, &new_position);
			light->light.target_point = new_position;
			light_datum_cutoff_distance_editor().light_datum_cutoff_distance_editor::set_value_custom_flags(light, local_target_point.z, global_light_volume_editing_flags);
		}

		remote_modify_light(collection.size(), light_index, false);
		editor_set_modified(NONE, true);
	}

private:
	simple_free_move_on_plane_task move_task;
	light_volume_datum_editor editor;
};

/* Turns the light around one of its axes. */
class light_volume_rotate_task : public light_volume_move_task
{
public:
	light_volume_rotate_task(scenario_object_collection &new_collection) :
		light_volume_move_task(new_collection)
	{
	}

	void set_plane(long new_plane_index)
	{
		plane_index = new_plane_index;
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		long light_index = tool->get_focus_index();
		s_scenario_light *light = get_light(light_index);

		editor.set_light(collection.size(), light_index, light, global_light_volume_editing_flags);
		angle = 0.0f;

		if (tool->use_object_local_axes())
		{
			real_matrix4x3 light_space_transform;

			light_get_local_transform(*light, &light_space_transform);
			axis = light_space_transform.basis[light_volume_rotation_axes[plane_index]];
		}
		else
		{
			axis = *global_zero_vector3d;
			axis.n[light_volume_rotation_axes[plane_index]] = 1.0f;
		}

		rotate_task.set_angle(light->object.position, axis, 0.0f);
		rotate_task.initialize(screen_point);
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		real_vector3d dummy_axis;
		real new_angle;
		real angle_change;

		rotate_task.move_to(screen_point);
		rotate_task.get_angle(&dummy_axis, &new_angle);
		angle_change = new_angle - angle;
		angle = new_angle;
		editor.rotate(axis, angle_change);
		editor_set_modified(NONE, true);
	}

private:
	simple_rotate_angle_task rotate_task;
	light_volume_datum_editor editor;
	long plane_index;
	real angle;
	real_vector3d axis;
};

/* Moves the light along the structure below the mouse. */
class light_volume_move_position_task : public light_volume_move_task
{
public:
	light_volume_move_position_task(scenario_object_collection &new_collection) :
		light_volume_move_task(new_collection)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		long light_index = tool->get_focus_index();
		s_scenario_light *light = get_light(light_index);
		real_point3d world_pos;
		real_vector3d world_vec;
		editor_collision_result result;

		original_light = *light;
		editor.set_light(collection.size(), light_index, light, global_light_volume_editing_flags);
		move_task.set_position(light->object.position);
		move_task.initialize(screen_point);
		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);

		if (global_game_view->collide_vector(world_pos, world_vec, 0, NONE, &result))
		{
			original_normal = result.plane.n;
		}
		else
		{
			original_normal = *global_zero_vector3d;
		}
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		real_point3d new_position;
		editor_collision_result result;
		real_quaternion q;

		move_task.move_to(screen_point);
		*get_light(tool->get_focus_index()) = original_light;
		move_task.get_position(&new_position);
		move_task.get_collision_point(&result);

		if (magnitude_squared3d(&original_normal) != 0.0f)
		{
			quaternion_from_unit_vectors(&q, &original_normal, &result.plane.n);
		}
		else
		{
			q.v = *global_zero_vector3d;
			q.w = 1.0f;
		}

		editor.set_origin(new_position, q);
		editor_set_modified(NONE, true);
	}

private:
	simple_free_move_task move_task;
	light_volume_datum_editor editor;
	s_scenario_light original_light;
	real_vector3d original_normal;
};

/* Finds out whether the mouse is above a handle. */
class light_volume_attribute_picker
{
public:
	virtual bool hit_test(s_scenario_light const &light, real_matrix4x3 const &transform, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point) = 0;
};

class light_volume_point_picker : public light_volume_attribute_picker
{
public:
	void initialize(light_volume_attribute<real_point3d> *new_point);

	virtual bool hit_test(s_scenario_light const &light, real_matrix4x3 const &transform, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point)
	{
		bool hit = false;

		if (marker_config.center_position)
		{
			real_point3d position = point_attribute->get_value(light);
			real_point3d center;
			real radius;
			real distance;

			light_get_render_sphere(light, &center, &radius);
			distance = fast_vector_intersection_with_sphere(&origin, &direction, &position,
				editor_get_world_size(position, marker_config.center_handle_size / marker_config.axis_length * radius, marker_config.center_handle_size) * marker_config.hit_test_scale);
			hit = IN_RANGE(distance, 0.0f, 1.05f);

			if (hit)
			{
				point_from_line3d(&origin, &direction, distance, hit_point);
			}
		}

		return hit;
	}

private:
	light_volume_attribute<real_point3d> *point_attribute;
};

void light_volume_point_picker::initialize(light_volume_attribute<real_point3d> *new_point)
{
	point_attribute = new_point;
}

class light_volume_point_offset_picker : public light_volume_attribute_picker
{
public:
	void initialize(light_volume_attribute<real_point3d> const *new_point_attribute, light_volume_attribute<real_vector3d> const *new_offset_attribute)
	{
		point_attribute = new_point_attribute;
		offset_attribute = new_offset_attribute;
	}

	virtual bool hit_test(s_scenario_light const &light, real_matrix4x3 const &transform, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point)
	{
		bool hit = false;

		if (marker_config.rotation)
		{
			real_point3d point = point_attribute->get_value(light);
			real_vector3d local_offset = offset_attribute->get_value(light);
			real_point3d center;
			real radius;
			real distance;

			matrix4x3_transform_vector(&transform, &local_offset, &local_offset);
			point_from_line3d(&point, &local_offset, 1.0f, &point);

			if (local_z_offset)
			{
				point_from_line3d(&point, &transform.up, local_z_offset->get_value(light), &point);
			}

			light_get_render_sphere(light, &center, &radius);
			radius = editor_get_world_size(point, marker_config.axis_handle_size / marker_config.axis_length * radius, marker_config.axis_handle_size) * marker_config.hit_test_scale;
			distance = fast_vector_intersection_with_sphere(&origin, &direction, &point, radius);
			hit = IN_RANGE(distance, 0.0f, 1.05f);

			if (hit)
			{
				point_from_line3d(&origin, &direction, distance, hit_point);
			}
		}

		return hit;
	}

private:
	light_volume_attribute<real_point3d> const *point_attribute;
	light_volume_attribute<real_vector3d> const *offset_attribute;
	light_volume_attribute<real> const *local_z_offset;
};

class light_volume_plane_picker : public light_volume_attribute_picker
{
public:
	void initialize(light_volume_attribute<real_point3d> *new_point_attribute, light_volume_attribute<real> *new_distance_attribute, real new_border)
	{
		point_attribute = new_point_attribute;
		distance_attribute = new_distance_attribute;
		border = new_border;
	}

	virtual bool hit_test(s_scenario_light const &light, real_matrix4x3 const &transform, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point)
	{
		real_point3d local_reference_point = point_attribute->get_value(light);
		real_point3d light_target_point;
		real_point3d local_target_vector;
		real_point3d local_start_pos;
		real distance;
		real cutoff_distance;
		real width;
		real height;
		bool hit;

		light_target_point = light_get_target_point(light);
		matrix4x3_inverse_transform_point(&transform, &origin, &local_start_pos);
		matrix4x3_inverse_transform_point(&transform, &local_reference_point, &local_reference_point);
		matrix4x3_inverse_transform_point(&transform, &light_target_point, &local_target_vector);
		distance = distance_attribute->get_value(light) + local_reference_point.z;
		cutoff_distance = light.light.cutoff_distance;
		width = light_get_projection_width(light, distance);
		height = light_get_projection_height(light, distance);

		if (light_get_type(light) != _light_type_spherical)
		{
			real_vector3d local_pick_vector;
			real_rectangle3d plane_rect;
			real scale;

			matrix4x3_inverse_transform_vector(&transform, &direction, &local_pick_vector);
			scale = distance / cutoff_distance;
			scale_vector3d((real_vector3d *)&local_target_vector, scale, (real_vector3d *)&local_target_vector);
			set_real_rectangle3d(&plane_rect, local_target_vector.x - (width + border) * 0.5f, local_target_vector.x + (width + border) * 0.5f,
				local_target_vector.y - (height + border) * 0.5f, local_target_vector.y + (height + border) * 0.5f, distance, distance + 0.01f);
			hit = vector_intersects_rectangle3d(&local_start_pos, &local_pick_vector, &plane_rect) == true;

			if (hit && fabs(local_pick_vector.k) != 0.0f)
			{
				real_point3d local_hit_point;

				point_from_line3d(&local_start_pos, &local_pick_vector, (distance - local_start_pos.z) / local_pick_vector.k, &local_hit_point);
				matrix4x3_transform_point(&transform, &local_hit_point, hit_point);
			}
		}
		else
		{
			real_vector3d reverse_vec;
			real_point3d reversed_point;
			real t;

			negate_vector3d(&direction, &reverse_vec);
			point_from_line3d(&origin, &direction, 1.0f, &reversed_point);
			t = fast_vector_intersection_with_sphere(&reversed_point, &reverse_vec, &light.object.position, distance + border);

			hit = IN_RANGE(t, 0.0f, 1.05f);

			if (hit)
			{
				point_from_line3d(&reversed_point, &reverse_vec, t, hit_point);
			}
		}

		return hit;
	}

private:
	light_volume_attribute<real_point3d> *point_attribute;
	light_volume_attribute<real> *distance_attribute;
	real border;
};

class scenario_light_helper : public scenario_object_collection_helper
{
public:
	virtual bool get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		*position = ((s_scenario_light const *)element)->object.position;

		return true;
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		s_scenario_light const *light = (s_scenario_light const *)element;
		real_matrix4x3 transform;

		matrix4x3_rotation_from_angles(&transform, light->object.rotation.yaw, light->object.rotation.pitch, light->object.rotation.roll);
		orientation->forward = transform.forward;
		orientation->up = transform.up;
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
		s_scenario_light *light = (s_scenario_light *)element;
		real_vector3d target_offset;

		vector_from_points3d(&light->object.position, &light->light.target_point, &target_offset);
		light->object.position = position;
		point_from_line3d(&light->object.position, &target_offset, 1.0f, &light->light.target_point);
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
		s_scenario_light *light = (s_scenario_light *)element;
		real_matrix4x3 matrix;
		real_quaternion new_orientation;
		scenario *scenario;
		long light_index;

		matrix4x3_from_point_and_vectors(&matrix, &light->object.position, &orientation.forward, &orientation.up);
		hack_matrix4x3_rotation_to_quaternion(&matrix, &new_orientation);
		light_get_local_transform(*light, &matrix);
		matrix4x3_inverse_transform_point(&matrix, &light->light.target_point, &light->light.target_point);
		add_vectors3d((real_vector3d *)&light->light.target_point, (real_vector3d *)&light->object.position, (real_vector3d *)&light->light.target_point);
		csmemset(&light->object.rotation, 0, sizeof(light->object.rotation));
		scenario = global_scenario_get();
		light_index = light - TAG_BLOCK_GET_ELEMENT(&scenario->lights, 0, s_scenario_light);
		set_light_to_position_and_orientation(scenario->lights.count, light_index, light, light->object.position, new_orientation);
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		return FLAG_RANGE(0, 7);
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return false;
	}

	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		s_scenario_light const *light = (s_scenario_light const *)element;
		real_point3d unused_position;
		real unused_offset;

		return light_find_valid_point(&light->object.position, &light->light.target_point, &unused_position, &unused_offset);
	}
};

/* ---------- globals */

static char const *light_volume_editing_flags_strings[] =
{
	"lock target point",
	"lock falloff scale",
	"lock cutoff relative to target point",
	"snap light to surface normal",
	"render light bounding sphere",
	"don't render gel",
	"render projection on structure",
	"reset target point!",
	"snap direction to target point!",
	"reset scale!",
	"reset projection scale!",
	"reset falloff/cutoff planes!",
	"set definition from current light!"
};

flags_definition light_volume_editing_flags_definition = { NUMBEROF(light_volume_editing_flags_strings), light_volume_editing_flags_strings };

/* the handles that each type of light has */
unsigned long light_volume_type_masks[NUMBER_OF_LIGHT_TYPES] =
{
	FLAG_RANGE(_volume_pick_position, _volume_pick_rotate_z) | FLAG(_volume_pick_cutoff_distance),
	FLAG_RANGE(_volume_pick_position, _volume_pick_target_point_z) | FLAG(_volume_pick_falloff_distance) | FLAG(_volume_pick_cutoff_distance),
	FLAG_RANGE(_volume_pick_position, _volume_pick_target_point_z) | FLAG(_volume_pick_falloff_distance) | FLAG(_volume_pick_cutoff_distance) | FLAG(_volume_pick_projection),
	(FLAG_RANGE(_volume_pick_position, _volume_pick_target_point_z) & ~FLAG(_volume_pick_uniform_scale)) | FLAG(_volume_pick_falloff_distance) | FLAG(_volume_pick_cutoff_distance) |
		FLAG(_volume_pick_projection)
};

real light_plane_alpha = 0.25f;

/* the near plane, which always stands at the source point */
static c_null_light_volume_real null_light_volume_real;

unsigned long global_light_volume_editing_flags_value;

/* ---------- code */

light_volume_attribute<real_point3d> *get_attribute_wrapper(real_point3d *member);
light_volume_attribute<real> *get_attribute_wrapper(real *member);

#define LIGHT_ATTRIBUTE(member) get_attribute_wrapper(&((s_scenario_light *)NULL)->member)

light_volume_attribute<real_vector3d> const *get_light_volume_offset_attribute(volume_pick_type type, bool from_target)
{
	static std::map<std::pair<volume_pick_type, bool>, boost::shared_ptr<light_volume_attribute<real_vector3d> > > attributes;
	boost::shared_ptr<light_volume_attribute<real_vector3d> > &attribute = attributes[std::pair<volume_pick_type, bool>(type, from_target)];

	if (!attribute)
	{
		light_volume_attribute<real_vector3d> *new_attribute;

		if (type >= _volume_pick_scale_local_x && type <= _volume_pick_scale_local_y)
		{
			new_attribute = new light_volume_scale_offset(type);
		}
		else
		{
			new_attribute = new light_volume_constant_offset(type, from_target);
		}

		attribute.reset(new_attribute);
	}

	return attribute.get();
}

/* ---------- globals */

boost::shared_ptr<scenario_object_collection_helper> light_volume_helper(new scenario_light_helper);

/* ---------- code */

light_volume_attribute_picker *init_picker(boost::function<void> initialize, light_volume_attribute_picker *picker)
{
	initialize();

	return picker;
}

unsigned long get_valid_light_volume_type_flags()
{
	unsigned long flags = (editor_is_key_down(VK_MENU) ? FLAG(_volume_pick_falloff_distance) | FLAG(_volume_pick_cutoff_distance) : 0) |
		(editor_is_key_down(VK_CONTROL) ? FLAG_RANGE(_volume_pick_scale_local_x, _volume_pick_uniform_scale) | FLAG(_volume_pick_projection) : 0) |
		(editor_is_key_down(VK_SHIFT) ? FLAG_RANGE(_volume_pick_rotate_x, _volume_pick_rotate_z) : 0) |
		FLAG_RANGE(_volume_pick_position, _volume_pick_position_z) | FLAG_RANGE(_volume_pick_target_point, _volume_pick_target_point_z);

	flags &= editor_is_key_down(VK_MENU) ? ~(FLAG_RANGE(_volume_pick_position, _volume_pick_rotate_z) | FLAG_RANGE(_volume_pick_target_point, _volume_pick_target_point_z)) : NONE;
	flags &= editor_is_key_down(VK_CONTROL) ?
		~(FLAG_RANGE(_volume_pick_position, _volume_pick_position_y) | FLAG_RANGE(_volume_pick_rotate_x, _volume_pick_rotate_z) | FLAG_RANGE(_volume_pick_target_point, _volume_pick_target_point_z) | FLAG(_volume_pick_cutoff_distance)) : NONE;
	flags &= editor_is_key_down(VK_SHIFT) ? ~FLAG_RANGE(_volume_pick_position_x, _volume_pick_position_z) : NONE;

	return flags;
}

inline unsigned long get_light_volume_type_flags(s_scenario_light const &light)
{
	bool custom_geometry = TEST_FLAG(light.light.flags, _scenario_light_custom_geometry_bit);
	unsigned long flags = get_valid_light_volume_type_flags() & light_volume_type_masks[light_get_type(light)] & (custom_geometry ? NONE : FLAG_RANGE(_volume_pick_position, _volume_pick_rotate_z) | ~FLAG_RANGE(_volume_pick_position, _volume_pick_projection));

	return global_light_volume_editing_flags->update_selection_flags(flags);
}

void initialize_scenario_light(s_scenario_light *light)
{
	real_matrix4x3 transform;
	real_point3d local_target_point;

	light->light.type = light_get_type(*light);

	if (light->light.width == 0.0f)
	{
		light->light.width = light_get_near_width(*light, true);
	}

	if (light->light.height_scale == 0.0f)
	{
		light->light.height_scale = light_get_height_scale(*light, true);
	}

	if (light->light.field_of_view == 0.0f)
	{
		light->light.field_of_view = light_get_horizontal_fov(*light, true);
	}

	if (light->light.falloff_distance == 0.0f)
	{
		light->light.falloff_distance = light_get_falloff_distance(*light, true);
	}

	if (light->light.cutoff_distance == 0.0f)
	{
		light->light.cutoff_distance = light_get_cutoff_distance(*light, true);
	}

	light_get_local_transform(*light, &transform);
	matrix4x3_inverse_transform_point(&transform, &light->light.target_point, &local_target_point);

	if (!valid_light_local_target_point(local_target_point))
	{
		local_target_point = *global_origin3d;
		local_target_point.z = light_get_cutoff_distance(*light, false);
	}

	add_vectors3d((real_vector3d *)&local_target_point, (real_vector3d *)&light->object.position, (real_vector3d *)&light->light.target_point);
	csmemset(&light->object.rotation, 0, sizeof(light->object.rotation));
}

void reset_light_to_definition(s_scenario_light *light)
{
	SET_FLAG(light->light.flags, _scenario_light_custom_geometry_bit, false);

	if (light->header.palette_entry_index != NONE)
	{
		light->light.type = light_get_type(*light);
		light->light.width = light_get_near_width(*light, true);
		light->light.height_scale = light_get_height_scale(*light, true);
		light->light.field_of_view = light_get_horizontal_fov(*light, true);
		light->light.falloff_distance = light_get_falloff_distance(*light, true);
		light->light.cutoff_distance = light_get_cutoff_distance(*light, true);
		move_target_point_to_cutoff_plane(light);
	}
}

/* Unless the light has a geometry of its own, it takes over the one of its definition. */
void update_light_from_definition(s_scenario_light *light)
{
	if (light->header.palette_entry_index != NONE)
	{
		light->light.width = light_get_near_width(*light, false);
		light->light.height_scale = light_get_height_scale(*light, false);
		light->light.field_of_view = light_get_horizontal_fov(*light, false);
		light->light.falloff_distance = light_get_falloff_distance(*light, false);
		light->light.cutoff_distance = light_get_cutoff_distance(*light, false);
	}
}

bool on_light_editing_flags_update(unsigned long flags, long bit_index, bool value, property_view_interface *view)
{
	bool result = false;

	if (bit_index >= _light_volume_reset_target_point_bit && bit_index <= _light_volume_set_definition_from_light_bit)
	{
		scenario_block_interface<s_scenario_light> lights(global_scenario_get()->lights);
		bit_vector const &selection = global_editor_facade->get_current_selection();
		long light_index;

		for (light_index = selection.next_set_flag(NONE); light_index != NONE; light_index = selection.next_set_flag(light_index))
		{
			s_scenario_light *light = &lights[light_index];

			if (TEST_FLAG(light->light.flags, _scenario_light_custom_geometry_bit))
			{
				switch (bit_index)
				{
					case _light_volume_reset_target_point_bit:
					{
						real_point3d new_local_point = *global_origin3d;
						real_matrix4x3 light_space_transform;

						new_local_point.z = light_get_cutoff_distance(*light, false);
						light_get_local_transform(*light, &light_space_transform);
						matrix4x3_transform_point(&light_space_transform, &new_local_point, &light->light.target_point);
						break;
					}
					case _light_volume_snap_direction_to_target_point_bit:
					{
						real_vector3d new_local_z;

						vector_from_points3d(&light->object.position, &light->light.target_point, &new_local_z);

						if (normalize3d(&new_local_z) != 0.0f)
						{
							real_matrix4x3 light_space_transform;
							real_quaternion rotation;

							light_get_local_transform(*light, &light_space_transform);
							quaternion_from_unit_vectors(&rotation, &light_space_transform.up, &new_local_z);
							quaternion_transform_point(&rotation, (real_point3d const *)&light_space_transform.forward, (real_point3d *)&light_space_transform.forward);
							quaternion_transform_point(&rotation, (real_point3d const *)&light_space_transform.up, (real_point3d *)&light_space_transform.up);
							quaternion_transform_point(&rotation, (real_point3d const *)&light_space_transform.left, (real_point3d *)&light_space_transform.left);

							if (!valid_real_vector3d_axes3(&light_space_transform.forward, &light_space_transform.left, &light_space_transform.up))
							{
								normalize3d(&light_space_transform.up);
								cross_product3d(&light_space_transform.up, &light_space_transform.forward, &light_space_transform.left);
								normalize3d(&light_space_transform.left);
								cross_product3d(&light_space_transform.left, &light_space_transform.up, &light_space_transform.forward);
							}
							matrix4x3_rotation_to_angles(&light_space_transform, &light->object.rotation);
						}

						break;
					}
					case _light_volume_reset_scale_bit:
					case _light_volume_reset_projection_scale_bit:
					case _light_volume_reset_falloff_and_cutoff_bit:
					{
						light_definition *definition = light_get_definition(*light);

						switch (bit_index)
						{
							case _light_volume_reset_scale_bit:
								light->light.height_scale = light_definition_get_default_height_scale(definition);
								light->light.width = light_definition_get_default_width(definition);
								break;
							case _light_volume_reset_projection_scale_bit:
								light->light.field_of_view = light_definition_get_default_field_of_view(definition);
								break;
							case _light_volume_reset_falloff_and_cutoff_bit:
								light->light.falloff_distance = light_definition_get_default_falloff(definition);
								light->light.cutoff_distance = light_definition_get_default_cutoff(definition);
								break;
						}

						break;
					}
					case _light_volume_set_definition_from_light_bit:
					{
						if (light_get_definition(*light))
						{
							scenario_object_palette_entry *entry = light_get_palette_entry(*light);
							long definition_index = tag_load(entry->reference.group_tag, entry->reference.name,
								FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_orphan_bit));
							bool saved = false;

							if (definition_index != NONE && definition_index != entry->reference.index)
							{
								light_definition *definition = light_definition_get(definition_index);

								definition->geometry.geometry_type = light_get_type(*light);

								if (light_get_type(*light) != _light_type_spherical)
								{
									definition->geometry.frustum.cutoff_distance = light_get_cutoff_distance(*light, false);
									definition->geometry.frustum.falloff_distance = light_get_falloff_distance(*light, false);
									definition->geometry.frustum.field_of_view = RADIANS_TO_DEGREES(light_get_horizontal_fov(*light, false));
									definition->geometry.frustum.near_width = light_get_near_width(*light, false);
								}
								else
								{
									definition->geometry.spherical.diffuse_radius = light_get_cutoff_distance(*light, false);
								}

								saved = tag_save(definition_index) != false;
								tag_unload(definition_index);
							}

							if (!saved)
							{
								console_printf("could not update light definition tag");
							}
						}

						break;
					}
					default:
						match_unreachable(THIS_FILE, 540);
						break;
				}

				remote_modify_light(lights.size(), light_index, true);
			}
		}
	}
	else
	{
		result = true;
	}

	return result;
}

void set_light_to_position_and_orientation(long light_count, long light_index, s_scenario_light *light, real_point3d const &position, real_quaternion const &orientation)
{
	class initialize_light_volume_flags : public light_volume_editing_flags
	{
	public:
		virtual bool test_flag(int flag) const
		{
			bool result = false;

			if (flag == _light_volume_snap_light_to_surface_normal_bit)
			{
				result = true;
			}

			return result;
		}
	};

	boost::shared_ptr<light_volume_editing_flags> flags(static_cast<light_volume_editing_flags *>(new initialize_light_volume_flags));
	light_volume_datum_editor light_editor;

	light_editor.set_light(light_count, light_index, light, flags);
	light_editor.set_origin(position, orientation);
}

light_volume_picker::light_volume_picker(scenario_object_collection &new_collection) :
	collection(new_collection),
	move_plane_task(new light_volume_move_plane_task(new_collection)),
	move_position_task(new light_volume_move_position_task(new_collection)),
	move_target_point_task(new light_volume_move_target_point_task(new_collection)),
	move_axis_task(new light_volume_move_axis_task(new_collection)),
	rotate_task(new light_volume_rotate_task(new_collection)),
	adjust_scale_task(new light_volume_adjust_scale_task(new_collection))
{
}

light_volume_picker::~light_volume_picker()
{
}

real_point3d *point_from_line3d_ref(real_point3d const &point, real_vector3d const &vector, real t, real_point3d &result)
{
	return point_from_line3d(&point, &vector, t, &result);
}

real_point3d *matrix4x3_transform_point_ref(real_matrix4x3 const *matrix, real_point3d const &point, real_point3d &result)
{
	return matrix4x3_transform_point(matrix, &point, &result);
}

void light_get_render_sphere(s_scenario_light const &light, real_point3d *center, real *radius)
{
	if (light_get_type(light) != _light_type_spherical)
	{
		real_matrix4x3 light_space_transform;
		real_point3d light_target_point;
		real_vector3d target_direction;
		real_vector3d local_target_direction;

		light_get_local_transform(light, &light_space_transform);
		light_target_point = light_get_target_point(light);
		vector_from_points3d(&light.object.position, &light_target_point, &target_direction);
		matrix4x3_inverse_transform_vector(&light_space_transform, &target_direction, &local_target_direction);

		real distance = local_target_direction.k;

		if (distance > 0.001f)
		{
			real_vector3d light_diameter_vector;
			real depth = light_get_cutoff_distance(light, false);

			point_from_line3d(&light.object.position, &target_direction, light_get_cutoff_distance(light, false) / (distance * 2.0f), center);

			light_diameter_vector.i = light_get_projection_width(light, light_get_cutoff_distance(light, false)) + fast_abs(local_target_direction.i) / distance * light_get_cutoff_distance(light, false);
			light_diameter_vector.j = light_get_projection_width(light, light_get_cutoff_distance(light, false)) * light_get_aspect_ratio(light) + fast_abs(local_target_direction.j) / distance * light_get_cutoff_distance(light, false);

			light_diameter_vector.k = depth;
			*radius = magnitude3d(&light_diameter_vector) * 0.5f;
		}
		else
		{
			*center = light.object.position;
			real height0 = light_get_projection_width(light, 0.0f) * light_get_aspect_ratio(light);
			real height1 = light_get_projection_width(light, 0.0f) * light_get_aspect_ratio(light);

			*radius = square_root(height0 * height1 + SQR(light_get_projection_width(light, 0.0f)));
		}
	}
	else
	{
		*center = light.object.position;
		*radius = light_get_cutoff_distance(light, false);
	}
}

inline real light_get_render_radius(s_scenario_light const &light)
{
	real_point3d centroid;
	real radius;

	light_get_render_sphere(light, &centroid, &radius);

	return radius;
}

bitmap_data *light_get_rendered_gel(s_scenario_light const &light)
{
	light_definition *definition = light_get_definition(light);
	bitmap_data *bitmap = NULL;

	if (definition && definition->gel.map.index != NONE)
	{
		bitmap_group *group = bitmap_group_get(definition->gel.map.index);

		if (group->type == _bitmap_group_type_2d_textures || group->type == _bitmap_group_type_interface_bitmaps)
		{
			bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);
		}
	}

	if (global_light_volume_editing_flags->test_flag(_light_volume_dont_render_gel_bit) || !bitmap)
	{
		s_game_globals *game_globals = scenario_get_game_globals();
		s_game_globals_rasterizer_data *rasterizer_game_globals = game_globals->rasterizer_data.count ?
			TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, s_game_globals_rasterizer_data) : NULL;

		bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(rasterizer_game_globals->default_textures[0].index)->bitmaps, 1, bitmap_data);
	}

	return bitmap;
}

/* The corners of the cross section of a light at a distance from its near plane. */
void calculate_light_plane_corners(s_scenario_light const &light, real_point3d const &origin, real_matrix4x3 const &transform, real_vector3d const &direction, real distance, real minimum_width, real_point3d (&corners)[4])
{
	real plane_distance = distance + origin.z;
	real t = plane_distance / (real)(direction.k);
	real width = MAX(minimum_width, light_get_projection_width(light, plane_distance));
	real height = light_get_aspect_ratio(light) * width;
	real_point3d points[4] =
	{
		{ width * 0.5f, height * 0.5f, 0.0f },
		{ width * 0.5f, height * -0.5f, 0.0f },
		{ width * -0.5f, height * -0.5f, 0.0f },
		{ width * -0.5f, height * 0.5f, 0.0f }
	};

	std::for_each(points, points + 4, boost::bind(point_from_line3d_ref, _1, direction, t, _1));
	std::for_each(points, points + 4, boost::bind(matrix4x3_transform_point_ref, &transform, _1, _1));
	csmemcpy(corners, points, sizeof(points));
}

void render_light_volume_plane(s_scenario_light const &light, real_point3d const &origin, real_matrix4x3 const &transform, real_vector3d const &direction, real distance, real minimum_width, real_argb_color const &color, real_argb_color const &line_color, bool render_gel)
{
	real_point3d corners[4];

	calculate_light_plane_corners(light, origin, transform, direction, distance, minimum_width, corners);

	if (valid_polygon3d(4, corners))
	{
		render_quad_z_fail_transparent(render_gel ? light_get_rendered_gel(light) : NULL, corners[0], corners[1], corners[2], corners[3], color, line_color, 0);
	}
}

/* Cuts a polygon with several planes, one after the other. */
long point3d_clip_to_planes(long plane_count, real_plane3d const *const planes, long point_count, real_point3d const *const points, long maximum_clipped_point_count, real_point3d *const clipped_points)
{
	std::vector<real_point3d> clipped_point_input(maximum_clipped_point_count);
	std::vector<real_point3d> clipped_point_output(maximum_clipped_point_count);

	std::copy(points, points + point_count, clipped_point_output.begin());

	long clipped_point_count = point_count;

	for (long i = 0; i < plane_count && clipped_point_count; ++i)
	{
		clipped_point_input.swap(clipped_point_output);
		clipped_point_count = plane3d_clip_polygon(&planes[i], false, 0.001f, clipped_point_count, &*clipped_point_input.begin(), maximum_clipped_point_count, &*clipped_point_output.begin());
	}

	std::copy(clipped_point_output.begin(), clipped_point_output.begin() + clipped_point_count, clipped_points);

	return clipped_point_count;
}

/* Draws the part of the structure that a light shines on. */
void render_projection(real_point3d const *near_corners, real_point3d const *far_corners, s_scenario_light const &light, real_argb_color const &color)
{
	if (light_get_type(light) != _light_type_spherical)
	{
		real_point3d position;
		real radius;
		collision_bsp_test_sphere_result collision;

		light_get_render_sphere(light, &position, &radius);

		collision_bsp *bsp = global_collision_bsp_get();

		if (collision_bsp_test_sphere(bsp, 0, NULL, &position, radius, &collision))
		{
			real_matrix4x3 light_space_transform;
			real_plane3d light_planes[6];

			light_get_local_transform(light, &light_space_transform);
			plane3d_from_points(&light_planes[1], &far_corners[0], &far_corners[1], &near_corners[1]);
			plane3d_from_points(&light_planes[2], &far_corners[1], &far_corners[2], &near_corners[2]);
			plane3d_from_points(&light_planes[0], &far_corners[2], &far_corners[3], &near_corners[3]);
			plane3d_from_points(&light_planes[3], &far_corners[3], &far_corners[0], &near_corners[0]);
			plane3d_from_point_and_normal(&light_planes[4], &light_space_transform.position, &light_space_transform.up);
			plane3d_negate(&light_planes[4], &light_planes[4]);
			plane3d_from_points(&light_planes[5], &far_corners[2], &far_corners[1], &far_corners[0]);

			for (long i = 0; i < collision.surface_count; ++i)
			{
				std::vector<real_point3d> vertices;
				long surface_index = collision.surface_indices[i];
				long first_edge_index = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface)->first_edge_index;
				long edge_index = first_edge_index;

				do
				{
					collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
					bool next_side = edge->surface_indices[1] == collision.surface_indices[i];
					bool side = edge->surface_indices[0] == surface_index;

					vertices.push_back(TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[side], collision_vertex)->point);
					edge_index = edge->edge_indices[next_side];
				}
				while (edge_index != first_edge_index);

				std::vector<real_point3d> clipped_vertices(vertices.size() + 6);
				long point_count = point3d_clip_to_planes(6, light_planes, vertices.size(), &*vertices.begin(), clipped_vertices.size(), &*clipped_vertices.begin());

				if (point_count)
				{
					for (long j = 0; j < point_count; ++j)
					{
						points_interpolate(&light.object.position, &clipped_vertices[j], 0.99f, &clipped_vertices[j]);
					}

					render_debug_polygon(&*clipped_vertices.begin(), (short)point_count, &color);
				}
			}
		}
	}
}

inline bool test_handle_flag(unsigned long flags, long type)
{
	return TEST_FLAG(flags, type);
}

void light_volume_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	static z_fail_transparent_marker_renderer renderer;
	s_scenario_light const &light = *(s_scenario_light const *)collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_light_block);
	real_matrix4x3 light_space_transform;
	real_point3d light_target_point;

	light_get_local_transform(light, &light_space_transform);
	light_target_point = light_get_target_point(light);

	unsigned long selected_flags = FLAG(selected_type);
	unsigned long flags = get_light_volume_type_flags(light);
	real_argb_color default_color = TEST_FLAG(light.light.flags, _scenario_light_custom_geometry_bit) ? *global_real_argb_green : *global_real_argb_aqua;

	if (light_get_type(light) != _light_type_spherical)
	{
		{
			bool projection = global_light_volume_editing_flags->test_flag(_light_volume_render_projection_on_structure_bit);
			bool render_gel = selected && !projection;
			real_argb_color default_grey = *global_real_argb_grey;
			real_argb_color default_plane_color;
			real_argb_color selected_plane_color;
			real_point3d top_corners[4];
			real_point3d bottom_corners[4];

			default_grey.alpha = light_plane_alpha;
			default_plane_color = default_color;
			default_plane_color.alpha = light_plane_alpha;
			selected_plane_color = *global_real_argb_red;
			selected_plane_color.alpha = light_plane_alpha;

			real_point3d local_target_point;

			matrix4x3_inverse_transform_point(&light_space_transform, &light_target_point, &local_target_point);

			if (light_get_type(light) != _light_type_pyramid)
			{
				bool near_plane_enabled = TEST_FLAG(flags, _volume_pick_uniform_scale);

				render_light_volume_plane(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, 0.0f, 0.0f,
					highlighted && near_plane_enabled ? selected_plane_color : near_plane_enabled ? default_plane_color : default_grey, highlighted && near_plane_enabled ? *global_real_argb_red : default_color, render_gel);
			}

			bool falloff_plane_enabled = TEST_FLAG(flags, _volume_pick_falloff_distance);

			render_light_volume_plane(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, light_get_falloff_distance(light, false), HANDLE_SELECTED(FLAG(_volume_pick_falloff_distance)) ? 0.0625f : 0.0f,
				HANDLE_SELECTED(FLAG(_volume_pick_falloff_distance)) ? selected_plane_color : falloff_plane_enabled ? default_plane_color : default_grey, HANDLE_SELECTED(FLAG(_volume_pick_falloff_distance)) ? *global_real_argb_red : default_color, render_gel);

			bool cutoff_plane_enabled = TEST_MASK(flags, CUTOFF_PLANE_FLAGS);

			render_light_volume_plane(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, light_get_cutoff_distance(light, false), 0.0f,
				HANDLE_SELECTED(CUTOFF_PLANE_FLAGS) ? selected_plane_color : cutoff_plane_enabled ? default_plane_color : default_grey, HANDLE_SELECTED(CUTOFF_PLANE_FLAGS) ? *global_real_argb_red : default_color, render_gel);

			calculate_light_plane_corners(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, 0.0f, 0.0f, top_corners);
			calculate_light_plane_corners(light, *global_origin3d, light_space_transform, *(real_vector3d *)&local_target_point, light_get_cutoff_distance(light, false), 0.0f, bottom_corners);

			render_line_z_fail_transparent(top_corners[0], bottom_corners[0], default_color);
			render_line_z_fail_transparent(top_corners[1], bottom_corners[1], default_color);
			render_line_z_fail_transparent(top_corners[2], bottom_corners[2], default_color);
			render_line_z_fail_transparent(top_corners[3], bottom_corners[3], default_color);

			if (selected && projection)
			{
				real_argb_color clipped_color = *global_real_argb_red;

				clipped_color.alpha = 0.25f;
				render_projection(top_corners, bottom_corners, light, clipped_color);
			}

			if (global_light_volume_editing_flags->test_flag(_light_volume_render_bounding_sphere_bit))
			{
				real_point3d center;
				real radius;

				get_render_sphere(object_index, &center, &radius);
				radius *= 1.001f;

				if (point_in_sphere(&top_corners[0], &center, radius) && point_in_sphere(&top_corners[1], &center, radius) &&
					point_in_sphere(&top_corners[2], &center, radius) && point_in_sphere(&top_corners[3], &center, radius) &&
					point_in_sphere(&bottom_corners[0], &center, radius) && point_in_sphere(&bottom_corners[1], &center, radius) &&
					point_in_sphere(&bottom_corners[2], &center, radius) && point_in_sphere(&bottom_corners[3], &center, radius))
				{
					render_debug_sphere(true, &center, radius, global_real_argb_grey);
				}
				else
				{
					render_debug_sphere(true, &center, radius, global_real_argb_red);
				}
			}
		}

		if (TEST_FLAG(flags, _volume_pick_target_point))
		{
			renderer.render_handle(light_target_point, light_get_render_radius(light) / marker_config.axis_length * marker_config.center_handle_size, marker_config.center_handle_size,
				*global_real_argb_violet, HANDLE_SELECTED(FLAG(_volume_pick_target_point)));
		}

		render_line_z_fail_transparent(light.object.position, light_target_point, *global_real_argb_white);

		if (TEST_FLAG(flags, _volume_pick_scale_local_x))
		{
			real_vector3d offset = get_light_volume_offset_attribute(_volume_pick_scale_local_x, false)->get_value(light);
			real_point3d scale_point = *(real_point3d *)&offset;
			real scale = fast_abs(scale_point.x);

			matrix4x3_transform_point(&light_space_transform, &scale_point, &scale_point);
			renderer.render_handle(scale_point, light_get_render_radius(light), MIN(scale * 32.0f, 1.0f) * marker_config.axis_handle_size,
				*global_real_argb_orange, highlighted && test_handle_flag(selected_flags, _volume_pick_scale_local_x));
		}

		if (TEST_FLAG(flags, _volume_pick_scale_local_y))
		{
			real_vector3d offset = get_light_volume_offset_attribute(_volume_pick_scale_local_y, false)->get_value(light);
			real_point3d scale_point = *(real_point3d *)&offset;
			real scale = scale_point.y;

			matrix4x3_transform_point(&light_space_transform, &scale_point, &scale_point);
			renderer.render_handle(scale_point, light_get_render_radius(light), MIN(scale * 32.0f, 1.0f) * marker_config.axis_handle_size,
				*global_real_argb_violet, highlighted && test_handle_flag(selected_flags, _volume_pick_scale_local_y));
		}
	}
	else
	{
		if (selected)
		{
			real_point3d target_point = *global_origin3d;

			target_point.z = light_get_cutoff_distance(light, false);
			matrix4x3_transform_point(&light_space_transform, &target_point, &target_point);
			render_line_z_fail_transparent(light.object.position, target_point, *global_real_argb_white);
		}

		bool distance_selected = HANDLE_SELECTED(FLAG(_volume_pick_falloff_distance) | FLAG(_volume_pick_cutoff_distance));
		bool cutoff_selected = HANDLE_SELECTED(FLAG(_volume_pick_cutoff_distance));
		real_argb_color sphere_color = cutoff_selected ? *global_real_argb_yellow : *global_real_argb_orange;

		sphere_color.alpha = cutoff_selected || !distance_selected ? 1.0f : 0.5f;
		render_debug_sphere(true, &light.object.position, light_get_cutoff_distance(light, false), &sphere_color);

		light_definition *definition = light_get_definition(light);
		bitmap_data *bitmap = NULL;

		if (definition && definition->gel.map.index != NONE)
		{
			bitmap_group *group = bitmap_group_get(definition->gel.map.index);

			if (group->type == _bitmap_group_type_cube_maps)
			{
				bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);
			}
		}

		if (selected && bitmap && !global_light_volume_editing_flags->test_flag(_light_volume_dont_render_gel_bit))
		{
			real_argb_color cube_color = *global_real_argb_white;

			cube_color.alpha = light_plane_alpha;

			real size = light_get_cutoff_distance(light, false);
			long corner_indices[6][4] =
			{
				{ 0, 1, 3, 2 },
				{ 6, 7, 5, 4 },
				{ 4, 5, 1, 0 },
				{ 2, 3, 7, 6 },
				{ 0, 2, 6, 4 },
				{ 5, 7, 3, 1 }
			};
			real_point3d corners[8] =
			{
				{ size, size, size },
				{ size, size, -size },
				{ size, -size, size },
				{ size, -size, -size },
				{ -size, size, size },
				{ -size, size, -size },
				{ -size, -size, size },
				{ -size, -size, -size }
			};
			long face;
			bool inside;

			std::for_each(corners, corners + 8, boost::bind(matrix4x3_transform_point_ref, &light_space_transform, _1, _1));

			unsigned long visible_faces = 0;

			{
				real_point3d light_space_camera_point;
				real_rectangle3d light_local_bounds;

				matrix4x3_inverse_transform_point(&light_space_transform, &editor_render_camera.position, &light_space_camera_point);
				set_real_rectangle3d(&light_local_bounds, -size, size, -size, size, -size, size);
				inside = point_in_rectangle3d(&light_space_camera_point, &light_local_bounds);
			}

			if (inside)
			{
				visible_faces = MASK(6);
			}
			else
			{
				for (face = 0; face < 6; ++face)
				{
					real_plane3d face_plane;

					plane3d_from_points(&face_plane, &corners[corner_indices[face][0]], &corners[corner_indices[face][1]], &corners[corner_indices[face][2]]);
					SET_FLAG(visible_faces, face, plane3d_distance_to_point(&face_plane, &editor_render_camera.position) > -_real_epsilon);
				}
			}

			for (face = 0; face < 6; ++face)
			{
				if (TEST_FLAG(visible_faces, face))
				{
					render_quad_z_fail_transparent(bitmap, corners[corner_indices[face][0]], corners[corner_indices[face][1]], corners[corner_indices[face][2]], corners[corner_indices[face][3]], cube_color, sphere_color, 0, face);
				}
			}
		}
	}

	{
		real_quaternion basis;

		if (TEST_FLAG(flags, _volume_pick_position))
		{
			bool position_selected = highlighted && test_handle_flag(selected_flags, _volume_pick_position);
			real_argb_color color = *global_real_argb_white;

			color.alpha = position_selected ? 0.25f : 1.0f;
			renderer.render_handle(light.object.position, light_get_render_radius(light) / marker_config.axis_length * marker_config.center_handle_size, marker_config.center_handle_size,
				color, position_selected);
		}
		else
		{
			render_debug_matrix(true, &light_space_transform, 0.1f);
		}

		collection.active_basis_from_index(object_index, &basis);

		if (TEST_FLAG(flags, _volume_pick_position_x))
		{
			render_marker_axis(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_red, _cursor_hit_x_axis, highlighted && test_handle_flag(selected_flags, _volume_pick_position_x));
		}
		if (TEST_FLAG(flags, _volume_pick_position_y))
		{
			render_marker_axis(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_green, _cursor_hit_y_axis, highlighted && test_handle_flag(selected_flags, _volume_pick_position_y));
		}
		if (TEST_FLAG(flags, _volume_pick_position_z))
		{
			render_marker_axis(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_blue, _cursor_hit_z_axis, highlighted && test_handle_flag(selected_flags, _volume_pick_position_z));
		}
		if (TEST_FLAG(flags, _volume_pick_target_point_x))
		{
			render_marker_axis(&renderer, &basis, &camera_position, &light_target_point, light_get_render_radius(light), global_real_argb_red, _cursor_hit_x_axis, highlighted && test_handle_flag(selected_flags, _volume_pick_target_point_x));
		}
		if (TEST_FLAG(flags, _volume_pick_target_point_y))
		{
			render_marker_axis(&renderer, &basis, &camera_position, &light_target_point, light_get_render_radius(light), global_real_argb_green, _cursor_hit_y_axis, highlighted && test_handle_flag(selected_flags, _volume_pick_target_point_y));
		}
		if (TEST_FLAG(flags, _volume_pick_target_point_z))
		{
			render_marker_axis(&renderer, &basis, &camera_position, &light_target_point, light_get_render_radius(light), global_real_argb_blue, _cursor_hit_z_axis, highlighted && test_handle_flag(selected_flags, _volume_pick_target_point_z));
		}
		if (TEST_FLAG(flags, _volume_pick_rotate_x))
		{
			render_marker_plane(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_yellow, _cursor_hit_xy_plane, highlighted && test_handle_flag(selected_flags, _volume_pick_rotate_x));
		}
		if (TEST_FLAG(flags, _volume_pick_rotate_y))
		{
			render_marker_plane(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_cyan, _cursor_hit_yz_plane, highlighted && test_handle_flag(selected_flags, _volume_pick_rotate_y));
		}
		if (TEST_FLAG(flags, _volume_pick_rotate_z))
		{
			render_marker_plane(&renderer, &basis, &camera_position, &light.object.position, light_get_render_radius(light), global_real_argb_magenta, _cursor_hit_xz_plane, highlighted && test_handle_flag(selected_flags, _volume_pick_rotate_z));
		}
	}
}

boost::function<light_volume_attribute_picker *> (&get_pickers())[NUMBER_OF_VOLUME_PICK_TYPES]
{
	static boost::function<light_volume_attribute_picker *> pickers[NUMBER_OF_VOLUME_PICK_TYPES];
	static bool initialized = false;

	if (!initialized)
	{
		static light_volume_point_picker point_picker;
		static light_volume_point_offset_picker point_offset_picker;
		static light_volume_plane_picker plane_picker;

#define POINT_PICKER(member) \
	boost::bind(init_picker, boost::function<void>(boost::bind(&light_volume_point_picker::initialize, &point_picker, LIGHT_ATTRIBUTE(member))), &point_picker)
#define POINT_OFFSET_PICKER(member, type, from_target) \
	boost::bind(init_picker, boost::function<void>(boost::bind(&light_volume_point_offset_picker::initialize, &point_offset_picker, LIGHT_ATTRIBUTE(member), \
		get_light_volume_offset_attribute(type, from_target))), &point_offset_picker)
#define PLANE_PICKER(attribute, border) \
	boost::bind(init_picker, boost::function<void>(boost::bind(&light_volume_plane_picker::initialize, &plane_picker, LIGHT_ATTRIBUTE(object.position), \
		attribute, border)), &plane_picker)

		pickers[_volume_pick_position] = POINT_PICKER(object.position);
		pickers[_volume_pick_position_x] = POINT_OFFSET_PICKER(object.position, _volume_pick_position_x, false);
		pickers[_volume_pick_position_y] = POINT_OFFSET_PICKER(object.position, _volume_pick_position_y, false);
		pickers[_volume_pick_position_z] = POINT_OFFSET_PICKER(object.position, _volume_pick_position_z, false);
		pickers[_volume_pick_rotate_x] = POINT_OFFSET_PICKER(object.position, _volume_pick_rotate_x, false);
		pickers[_volume_pick_rotate_y] = POINT_OFFSET_PICKER(object.position, _volume_pick_rotate_y, false);
		pickers[_volume_pick_rotate_z] = POINT_OFFSET_PICKER(object.position, _volume_pick_rotate_z, false);
		pickers[_volume_pick_scale_local_x] = POINT_OFFSET_PICKER(object.position, _volume_pick_scale_local_x, false);
		pickers[_volume_pick_scale_local_y] = POINT_OFFSET_PICKER(object.position, _volume_pick_scale_local_y, false);
		pickers[_volume_pick_uniform_scale] = PLANE_PICKER(&null_light_volume_real, 0.0f);
		pickers[_volume_pick_target_point] = POINT_PICKER(light.target_point);
		pickers[_volume_pick_target_point_x] = POINT_OFFSET_PICKER(light.target_point, _volume_pick_position_x, true);
		pickers[_volume_pick_target_point_y] = POINT_OFFSET_PICKER(light.target_point, _volume_pick_position_y, true);
		pickers[_volume_pick_target_point_z] = POINT_OFFSET_PICKER(light.target_point, _volume_pick_position_z, true);
		pickers[_volume_pick_falloff_distance] = PLANE_PICKER(LIGHT_ATTRIBUTE(light.falloff_distance), 0.0625f);
		pickers[_volume_pick_projection] = pickers[_volume_pick_cutoff_distance] = PLANE_PICKER(LIGHT_ATTRIBUTE(light.cutoff_distance), 0.0f);
		initialized = true;

#undef POINT_PICKER
#undef POINT_OFFSET_PICKER
#undef PLANE_PICKER
	}

	return pickers;
}

long light_volume_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selection_type = NONE;
	boost::function<light_volume_attribute_picker *> (&pickers)[NUMBER_OF_VOLUME_PICK_TYPES] = get_pickers();
	s_scenario_light const *light = (s_scenario_light const *)collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_light_block);
	unsigned long type_flags = get_light_volume_type_flags(*light);
	real_matrix4x3 light_space_transform;
	real_point3d hit_pt;
	long type;

	light_get_local_transform(*light, &light_space_transform);

	for (type = 0; type < NUMBER_OF_VOLUME_PICK_TYPES; type++)
	{
		if (TEST_FLAG(type_flags, type) && pickers[type]()->hit_test(*light, light_space_transform, origin, direction, &hit_pt))
		{
			update_selection_type(&selection_type, 0, type, origin, hit_pt, min_distsq);
		}
	}

	if (selection_type != NONE)
	{
		*hit_point = hit_pt;
	}

	return selection_type;
}

create_tool_move_task *light_volume_picker::get_move_task(long selection_type) const
{
	if (selection_type == _volume_pick_position)
	{
		return move_position_task.get();
	}
	else if (selection_type == _volume_pick_target_point)
	{
		return move_target_point_task.get();
	}
	else if (selection_type >= _volume_pick_position_x && selection_type <= _volume_pick_position_z)
	{
		static light_volume_source_point_editor source_point_editor;

		move_axis_task->set_attribute(selection_type - _volume_pick_position_x, &source_point_editor);

		return move_axis_task.get();
	}
	else if (selection_type >= _volume_pick_target_point_x && selection_type <= _volume_pick_target_point_z)
	{
		static light_volume_target_point_editor target_point_editor;

		move_axis_task->set_attribute(selection_type - _volume_pick_target_point_x, &target_point_editor);

		return move_axis_task.get();
	}
	else if (selection_type >= _volume_pick_rotate_x && selection_type <= _volume_pick_rotate_z)
	{
		rotate_task->set_plane(selection_type - _volume_pick_rotate_x);

		return rotate_task.get();
	}
	else if (selection_type == _volume_pick_falloff_distance)
	{
		static light_datum_falloff_distance_editor falloff_distance_editor;

		move_plane_task->set_attributes(&falloff_distance_editor, LIGHT_ATTRIBUTE(object.position));

		return move_plane_task.get();
	}
	else if (selection_type == _volume_pick_cutoff_distance)
	{
		static light_datum_cutoff_distance_editor cutoff_distance_editor;

		move_plane_task->set_attributes(&cutoff_distance_editor, LIGHT_ATTRIBUTE(object.position));

		return move_plane_task.get();
	}
	else if (selection_type == _volume_pick_projection)
	{
		static light_datum_projection_scaler projection_scaler;

		adjust_scale_task->set_attributes(&projection_scaler, LIGHT_ATTRIBUTE(light.cutoff_distance), LIGHT_ATTRIBUTE(object.position));

		return adjust_scale_task.get();
	}
	else if (selection_type == _volume_pick_uniform_scale)
	{
		static light_datum_uniform_scaler uniform_scaler;

		adjust_scale_task->set_attributes(&uniform_scaler, NULL, LIGHT_ATTRIBUTE(object.position));

		return adjust_scale_task.get();
	}
	else
	{
		static light_volume_scaling_plane scaling_plane;

		if (selection_type == _volume_pick_scale_local_y)
		{
			static light_datum_height_scaler height_scaler;

			adjust_scale_task->set_attributes(&height_scaler, &scaling_plane, LIGHT_ATTRIBUTE(object.position));

			return adjust_scale_task.get();
		}
		else if (selection_type == _volume_pick_scale_local_x)
		{
			static light_datum_width_scaler width_scaler;

			adjust_scale_task->set_attributes(&width_scaler, &scaling_plane, LIGHT_ATTRIBUTE(object.position));

			return adjust_scale_task.get();
		}
	}

	return NULL;
}

light_volume_attribute<real_point3d> *get_attribute_wrapper(real_point3d *member)
{
	static std::map<real_point3d *, boost::shared_ptr<light_volume_attribute<real_point3d> > > attributes;
	boost::shared_ptr<light_volume_attribute<real_point3d> > &attribute = attributes[member];

	if (!attribute)
	{
		attribute.reset(new member_light_volume_attribute<real_point3d>(member));
	}

	return attribute.get();
}

light_volume_attribute<real> *get_attribute_wrapper(real *member)
{
	static std::map<real *, boost::shared_ptr<light_volume_attribute<real> > > attributes;
	boost::shared_ptr<light_volume_attribute<real> > &attribute = attributes[member];

	if (!attribute)
	{
		attribute.reset(new member_light_volume_attribute<real>(member));
	}

	return attribute.get();
}

bool light_volume_picker::is_valid_selection_type(long type) const
{
	return type >= 0 && type < NUMBER_OF_VOLUME_PICK_TYPES;
}

bool light_volume_picker::initialize_object(long object_index, editor_collision_result const &collision) const
{
	s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_light_block);

	initialize_scenario_light(light);

	if (collision.type != NONE)
	{
		real_quaternion new_orientation;

		quaternion_from_unit_vectors(&new_orientation, global_up3d, &collision.plane.n);

		class initialize_light_volume_flags : public light_volume_editing_flags
		{
		public:
			virtual bool test_flag(int flag) const
			{
				return false;
			}
		};

		boost::shared_ptr<light_volume_editing_flags> flags(static_cast<light_volume_editing_flags *>(new initialize_light_volume_flags));
		light_volume_datum_editor light_editor;

		light_editor.set_light(collection.size(), object_index, light, flags);
		light_editor.set_origin(collision.point, new_orientation);
	}

	return true;
}

bool light_volume_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	s_scenario_light const *light = (s_scenario_light const *)collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_light_block);

	light_get_render_sphere(*light, position, radius);

	return true;
}

long light_volume_picker::get_picker_count() const
{
	return NUMBER_OF_VOLUME_PICK_TYPES;
}
