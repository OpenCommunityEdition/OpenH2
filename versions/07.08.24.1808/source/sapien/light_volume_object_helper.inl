/* ---------- macros */

#define LIGHT_VOLUME_OBJECT_HELPER_INL "e:\\h2v\\main\\source\\h2sapien\\light_volume_object_helper.inl"

/* ---------- types */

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
		real_matrix4x3 transform;

		light_get_local_transform(*(s_scenario_light const *)element, &transform);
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
		real_quaternion new_orientation;
		real_matrix4x3 new_transform;
		real_matrix4x3 old_transform;

		matrix4x3_from_point_and_vectors(&new_transform, &light->object.position, &orientation.forward, &orientation.up);
		matrix4x3_rotation_to_quaternion(&new_transform, &new_orientation);

		if (true)
		{
			light_get_local_transform(*light, &old_transform);
			matrix4x3_inverse_transform_point(&old_transform, &light->light.target_point, &light->light.target_point);
			point_from_line3d(&light->light.target_point, (real_vector3d *)&light->object.position, 1.0f, &light->light.target_point);
		}

		csmemset(&light->object.rotation, 0, sizeof(light->object.rotation));

		scenario const *scenario = global_scenario_get();
		long light_index = light - TAG_BLOCK_GET_ELEMENT(&match_assert_return(LIGHT_VOLUME_OBJECT_HELPER_INL, 78, scenario)->lights, 0, s_scenario_light);

		match_assert(LIGHT_VOLUME_OBJECT_HELPER_INL, 80, (light_index >= 0) && (light_index < scenario->lights.count));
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
