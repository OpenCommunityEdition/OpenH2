/* ---------- macros */

#define LIGHT_VOLUME_EDITOR_INL "e:\\h2v\\main\\source\\h2sapien\\light_volume_editor.inl"

/* ---------- types */

/* Moves and turns a whole light. The target point and the distances follow as the flags say. */
class light_volume_datum_editor
{
public:
	light_volume_datum_editor()
	{
	}

	void set_light(long new_collection_size, long new_light_index, s_scenario_light *new_light, boost::shared_ptr<light_volume_editing_flags> const &new_editing_flags)
	{
		match_assert(LIGHT_VOLUME_EDITOR_INL, 13, (new_light_index >= 0) && (new_light_index < new_collection_size));
		match_assert(LIGHT_VOLUME_EDITOR_INL, 14, new_light);
		collection_size = new_collection_size;
		light_index = new_light_index;
		light = new_light;
		match_assert(LIGHT_VOLUME_EDITOR_INL, 20, new_editing_flags.get());
		editing_flags = new_editing_flags;

		real_matrix4x3 light_space_transform;

		move_target_point_to_cutoff_plane(light);
		light_get_local_transform(*light, &light_space_transform);
		matrix4x3_inverse_transform_point(&light_space_transform, &light->light.target_point, (real_point3d *)&local_target_direction);

		real cutoff_distance = MAX(light->light.cutoff_distance, MINIMUM_LIGHT_FALLOFF_LENGTH);

		falloff_fraction = light->light.falloff_distance / cutoff_distance;

		if (!valid_light_local_target_point(*(real_point3d *)&local_target_direction) || normalize3d(&local_target_direction) == 0.0f ||
			light_get_type(*new_light) == _light_type_spherical)
		{
			local_target_direction = *global_up3d;
		}

		original_light = *light;
	}

	/* the scenario may have moved its lights since set_light; the name is ours */
	void update_light(s_scenario_light &valid_light)
	{
		match_assert(LIGHT_VOLUME_EDITOR_INL, 47, &valid_light==light);
	}

	void set_origin(real_point3d const &position, real_quaternion const &rotation)
	{
		s_scenario_light temp_light = *light;
		real_matrix4x3 new_light_space;
		real_point3d new_local_target_point;

		temp_light.object.position = position;
		update_orientation(&temp_light, rotation, &new_light_space);
		new_light_space.position = position;
		update_target_point(&temp_light, new_light_space, &new_local_target_point);
		update_falloff_start(&temp_light, new_local_target_point);
		set_light_if_valid(temp_light);
	}

	void rotate(real_vector3d const &axis, real angle)
	{
		s_scenario_light temp_light = *light;
		real_matrix4x3 new_light_space;
		real_euler_angles3d &rotation = temp_light.object.rotation;
		real_matrix4x3 rotation_transform;
		real_point3d new_local_target_point;

		matrix4x3_rotation_from_angles(&new_light_space, rotation.yaw, rotation.pitch, rotation.roll);
		matrix4x3_rotation_from_axis_and_angle(&rotation_transform, &axis, sine(angle), cosine(angle));
		matrix4x3_multiply(&rotation_transform, &new_light_space, &new_light_space);
		matrix4x3_rotation_to_angles(&new_light_space, &rotation);
		new_light_space.position = light->object.position;
		update_target_point(&temp_light, new_light_space, &new_local_target_point);
		update_falloff_start(&temp_light, new_local_target_point);
		set_light_if_valid(temp_light);
	}

private:
	/* the names of these two are ours */
	void set_light_if_valid(s_scenario_light const &new_light)
	{
		if (is_valid(new_light))
		{
			*light = new_light;
		}
	}

	static bool is_valid(s_scenario_light const &new_light)
	{
		return valid_light_target_point(new_light);
	}

	void update_orientation(s_scenario_light *new_light, real_quaternion const &rotation, real_matrix4x3 *new_light_space) const
	{
		match_assert(LIGHT_VOLUME_EDITOR_INL, 182, new_light_space);
		light_get_local_transform(*light, new_light_space);

		if (editing_flags->test_flag(_light_volume_snap_light_to_surface_normal_bit))
		{
			quaternion_transform_point(&rotation, (real_point3d const *)&new_light_space->forward, (real_point3d *)&new_light_space->forward);
			quaternion_transform_point(&rotation, (real_point3d const *)&new_light_space->up, (real_point3d *)&new_light_space->up);
			quaternion_transform_point(&rotation, (real_point3d const *)&new_light_space->left, (real_point3d *)&new_light_space->left);

			if (!valid_real_vector3d_axes3(&new_light_space->forward, &new_light_space->left, &new_light_space->up))
			{
				normalize3d(&new_light_space->up);
				cross_product3d(&new_light_space->up, &new_light_space->forward, &new_light_space->left);
				normalize3d(&new_light_space->left);
				cross_product3d(&new_light_space->left, &new_light_space->up, &new_light_space->forward);
			}
		}

		light_set_local_rotation(new_light, new_light_space);
	}

	void update_target_point(s_scenario_light *new_light, real_matrix4x3 const &transform, real_point3d *new_local_target_point) const
	{
		match_assert(LIGHT_VOLUME_EDITOR_INL, 211, new_local_target_point);

		if (!editing_flags->test_flag(_light_volume_lock_target_point_bit) || !light_has_custom_geometry(*new_light))
		{
			real_vector3d world_target_direction;

			matrix4x3_transform_vector(&transform, &local_target_direction, &world_target_direction);
			point_from_line3d(&new_light->object.position, &world_target_direction, light_get_cutoff_distance(*new_light, false) / local_target_direction.k, &new_light->light.target_point);
		}

		matrix4x3_inverse_transform_point(&transform, &new_light->light.target_point, new_local_target_point);
		update_cutoff_distance(new_light, *new_local_target_point);
	}

	void update_cutoff_distance(s_scenario_light *new_light, real_point3d const &local_target_point) const
	{
		real_matrix4x3 old_transform;
		real_point3d old_local_target_point;

		light_get_local_transform(*light, &old_transform);
		matrix4x3_inverse_transform_point(&old_transform, &light->light.target_point, &old_local_target_point);
		new_light->light.cutoff_distance = light->light.cutoff_distance - old_local_target_point.z + local_target_point.z;
	}

	void update_falloff_start(s_scenario_light *new_light, real_point3d const &local_target_point) const
	{
		if (editing_flags->test_flag(_light_volume_lock_falloff_scale_bit))
		{
			real length = new_light->light.cutoff_distance;

			if (length > 0.0f)
			{
				new_light->light.falloff_distance = length * falloff_fraction;
			}
		}
		else
		{
			new_light->light.falloff_distance = PIN(original_light.light.falloff_distance, 0.0f, new_light->light.cutoff_distance);
		}
	}

	real_vector3d local_target_direction;
	real falloff_fraction;
	boost::shared_ptr<light_volume_editing_flags> editing_flags;
	s_scenario_light original_light;
	s_scenario_light *light;
	long collection_size;
	long light_index;
};
