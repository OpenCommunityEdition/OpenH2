/* ---------- macros */

#define LIGHT_VOLUME_MOVE_TASKS_INL "e:\\h2v\\main\\source\\h2sapien\\light_volume_move_tasks.inl"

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
		return true;
	}

protected:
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
		match_assert(LIGHT_VOLUME_MOVE_TASKS_INL, 215, local_axis_component!=NONE);

		long light_index = tool->get_focus_index();
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);

		original_light = *light;

		real_point3d world_pos;
		real_vector3d world_ray;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);

		real_vector3d axis = *global_zero_vector3d;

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
		translate_task.move_to(screen_point);

		real_point3d new_position;

		translate_task.get_position(&new_position);

		long light_index = tool->get_focus_index();
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);

		*light = original_light;
		point_attribute->set_value(light, new_position);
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
		long light_index = tool->get_focus_index();
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);

		if (light_get_type(*light) != _light_type_spherical)
		{
			real_matrix4x3 matrix;

			light_get_local_transform(*light, &matrix);
			direction = matrix.up;
		}
		else
		{
			real_plane3d light_sphere_collision_plane;
			real_point3d world_point;
			real_vector3d world_ray;

			plane3d_from_point_and_normal(&light_sphere_collision_plane, &light->object.position, &editor_render_camera.forward);
			global_game_view->inverse_transform_screen_point(screen_point, &world_point, &world_ray);

			real t = vector_intersect_plane3d(&world_point, &world_ray, &light_sphere_collision_plane);
			real_point3d editor_point;
			real_vector3d ray_to_collision;

			point_from_line3d(&world_point, &world_ray, t, &editor_point);
			vector_from_points3d(&light->object.position, &editor_point, &ray_to_collision);
			matrix4x3_transform_vector(&editor_render_projection.world_to_view, &ray_to_collision, &ray_to_collision);
			ray_to_collision.k = 0.0f;

			if (realcmp(normalize3d(&ray_to_collision), 0.0f))
			{
				ray_to_collision = *global_forward3d;
			}

			direction = *global_zero_vector3d;

			real_vector3d camera_right;

			cross_product3d(&editor_render_camera.forward, &editor_render_camera.up, &camera_right);
			normalize3d(&camera_right);
			scale_vector3d(&editor_render_camera.up, -ray_to_collision.j, &direction);
			point_from_line3d((real_point3d *)&direction, &camera_right, ray_to_collision.i, (real_point3d *)&direction);
			normalize3d(&direction);
		}

		real_point3d world_pos;
		real_vector3d world_vec;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);
		calculate_point_on_plane_from_ray(*light, world_pos, world_vec, &hit_point);
		original_falloff_distance = light->light.falloff_distance;
		original_cutoff_distance = light->light.cutoff_distance;

		real near_distance = light_get_near_distance(*light, false);
		real_vector3d target_direction;

		vector_from_points3d(&light->object.position, &light->light.target_point, &target_direction);

		real cutoff_distance = light->light.cutoff_distance;

		if (cutoff_distance - near_distance > _valid_real_epsilon)
		{
			falloff_fraction = (original_falloff_distance - near_distance) / (cutoff_distance - near_distance);
		}
		else
		{
			falloff_fraction = 1.0f;
		}
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		long light_index = tool->get_focus_index();
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);
		real_point3d world_pos;
		real_vector3d world_vec;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);

		real distance_change = find_closest_point_to_ray_from_ray(&hit_point, &direction, &world_pos, &world_vec);
		real distance = distance_attribute->get_value(*light);

		light->light.falloff_distance = original_falloff_distance;
		light->light.cutoff_distance = original_cutoff_distance;
		distance_attribute->set_value(light, distance + distance_change);
		calculate_point_on_plane_from_ray(*light, world_pos, world_vec, &hit_point);
		editor_set_modified(NONE, true);
	}

private:
	void calculate_point_on_plane_from_ray(s_scenario_light const &light, real_point3d const &ray_origin, real_vector3d const &ray_direction, real_point3d *plane_point) const
	{
		match_assert(LIGHT_VOLUME_MOVE_TASKS_INL, 464, plane_point);

		if (light_get_type(light) != _light_type_spherical)
		{
			real_point3d plane_reference_point = point_attribute->get_value(light);
			real_plane3d plane;

			point_from_line3d(&plane_reference_point, &direction, distance_attribute->get_value(light), &plane_reference_point);
			plane3d_from_point_and_normal(&plane, &plane_reference_point, &direction);

			real t = vector_intersect_plane3d(&ray_origin, &ray_direction, &plane);

			point_from_line3d(&ray_origin, &ray_direction, t, plane_point);
		}
		else
		{
			real_point3d ray_reference_point = point_attribute->get_value(light);
			real t = find_closest_point_to_ray_from_ray(&ray_origin, &ray_direction, &ray_reference_point, &direction);

			point_from_line3d(&ray_origin, &ray_direction, t, plane_point);
		}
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
		long light_index = tool->get_focus_index();
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);

		original_light = *light;

		real_matrix4x3 matrix;

		light_get_local_transform(*light, &matrix);

		real_vector3d reference_normal = matrix.up;

		center = point_attribute->get_value(*light);

		if (distance_attribute)
		{
			point_from_line3d(&center, &reference_normal, distance_attribute->get_value(*light), &center);
		}

		plane3d_from_point_and_normal(&plane, &center, &reference_normal);

		real_point3d world_pos;
		real_vector3d world_vec;
		real_point3d collision_point;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);
		calculate_hit_point(world_pos, world_vec, &collision_point);
		vector_from_points3d(&center, &collision_point, &original_offset);
		original_scale = scale_attribute->get_value(*light);
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		long light_index = tool->get_focus_index();
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);
		real_point3d world_pos;
		real_vector3d world_vec;
		real_point3d collision_point;
		real_vector3d collision_vector;

		global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_vec);
		calculate_hit_point(world_pos, world_vec, &collision_point);
		vector_from_points3d(&center, &collision_point, &collision_vector);

		real scale_change = dot_product3d(&original_offset, &collision_vector);

		scale_change = scale_change / magnitude_squared3d(&original_offset);

		real new_scale = original_scale * scale_change;

		*light = original_light;
		scale_attribute->set_value(light, new_scale);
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
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);

		editor.set_light(collection.size(), light_index, light, global_light_volume_editing_flags);

		real_matrix4x3 light_space_transform;
		real_plane3d cutoff_plane;

		light_get_local_transform(*light, &light_space_transform);
		plane3d_from_point_and_normal(&cutoff_plane, &light->light.target_point, &light_space_transform.up);
		move_task.set_plane(cutoff_plane);
		move_task.set_position(light->light.target_point);
		move_task.initialize(screen_point);
	}

	virtual void move_to(create_tool_interface *tool, point2d const &screen_point)
	{
		move_task.move_to(screen_point);

		long light_index = tool->get_focus_index();
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);
		real_point3d new_position;
		real_point3d local_target_point;
		real_matrix4x3 light_space_transform;

		editor.update_light(*light);
		move_task.get_position(&new_position);
		light_get_local_transform(*light, &light_space_transform);
		matrix4x3_inverse_transform_point(&light_space_transform, &new_position, &local_target_point);

		real_vector2d *offset = (real_vector2d *)&local_target_point;
		real maximum_radius = tangent(MAXIMUM_LIGHT_TARGET_ANGLE) * local_target_point.z;
		real radius = magnitude2d(offset);

		scale_vector2d(offset, MIN(radius, maximum_radius) / radius, offset);
		matrix4x3_transform_point(&light_space_transform, &local_target_point, &new_position);
		light->light.target_point = new_position;

		light_datum_cutoff_distance_editor cutoff_editor;

		cutoff_editor.set_value_custom_flags(light, local_target_point.z, global_light_volume_editing_flags);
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
		match_assert(LIGHT_VOLUME_MOVE_TASKS_INL, 284, new_plane_index>=0 && new_plane_index<NUMBER_OF_ROTATION_PLANES);
		plane_index = new_plane_index;
	}

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point)
	{
		long light_index = tool->get_focus_index();
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);

		editor.set_light(collection.size(), light_index, light, global_light_volume_editing_flags);
		angle = 0.0f;

		if (tool->use_object_local_axes())
		{
			real_matrix4x3 light_space_transform;

			light_get_local_transform(*light, &light_space_transform);
			axis = light_space_transform.basis[light_volume_rotation_axis_get(plane_index)];
		}
		else
		{
			axis = *global_zero_vector3d;
			axis.n[light_volume_rotation_axis_get(plane_index)] = 1.0f;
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
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);
		real_point3d world_pos;
		real_vector3d world_vec;
		s_editor_collision_result result;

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
		move_task.move_to(screen_point);

		long light_index = tool->get_focus_index();
		s_scenario_light *light = (s_scenario_light *)collection.get_element_direct_only_use_for_extreme_measures(light_index, &scenario_light_block);
		real_point3d new_position;
		s_editor_collision_result result;
		real_quaternion q;

		editor.update_light(*light);
		*light = original_light;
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
