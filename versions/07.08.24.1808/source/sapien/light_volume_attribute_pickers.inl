/* ---------- macros */

#define LIGHT_VOLUME_ATTRIBUTE_PICKERS_INL "e:\\h2v\\main\\source\\h2sapien\\light_volume_attribute_pickers.inl"

/* ---------- types */

/* Finds out whether the mouse is above a handle. */
class light_volume_attribute_picker
{
public:
	virtual bool hit_test(s_scenario_light const &light, real_matrix4x3 const &transform, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point) = 0;
};

class light_volume_point_picker : public light_volume_attribute_picker
{
public:
	void initialize(light_volume_attribute<real_point3d> *new_point)
	{
		match_assert(LIGHT_VOLUME_ATTRIBUTE_PICKERS_INL, 25, new_point);
		point_attribute = new_point;
	}

	virtual bool hit_test(s_scenario_light const &light, real_matrix4x3 const &transform, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point)
	{
		bool hit = false;

		if (marker_config.center_position)
		{
			real_point3d center = point_attribute->get_value(light);
			real distance = fast_vector_intersection_with_sphere(&origin, &direction, &center,
				editor_get_world_size(center, light_get_render_radius(light) * marker_config.center_handle_size / marker_config.axis_length, marker_config.center_handle_size) * marker_config.hit_test_scale);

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

			matrix4x3_transform_vector(&transform, &local_offset, &local_offset);
			point_from_line3d(&point, &local_offset, 1.0f, &point);
			match_assert(LIGHT_VOLUME_ATTRIBUTE_PICKERS_INL, 96, !local_z_offset);

			if (local_z_offset)
			{
				point_from_line3d(&point, &transform.up, local_z_offset->get_value(light), &point);
			}

			real radius = editor_get_world_size(point, light_get_render_radius(light) * marker_config.axis_handle_size / marker_config.axis_length, marker_config.axis_handle_size) * marker_config.hit_test_scale;
			real distance = fast_vector_intersection_with_sphere(&origin, &direction, &point, radius);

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
		bool hit = false;
		real_point3d local_start_pos;
		real_point3d local_reference_point = point_attribute->get_value(light);
		real_point3d local_target_vector;
		real_point3d light_target_point;

		light_target_point = light_get_target_point(light);
		matrix4x3_inverse_transform_point(&transform, &origin, &local_start_pos);
		matrix4x3_inverse_transform_point(&transform, &local_reference_point, &local_reference_point);
		matrix4x3_inverse_transform_point(&transform, &light_target_point, &local_target_vector);

		real distance = distance_attribute->get_value(light) + local_reference_point.z;
		real cutoff_distance = light.light.cutoff_distance;
		real width = light_get_projection_width(light, distance);
		real height = light_get_projection_height(light, distance);

		if (light_get_type(light) != _light_type_spherical)
		{
			real_vector3d local_pick_vector;
			real_rectangle3d plane_rect;

			matrix4x3_inverse_transform_vector(&transform, &direction, &local_pick_vector);
			scale_vector3d((real_vector3d *)&local_target_vector, distance / cutoff_distance, (real_vector3d *)&local_target_vector);
			plane_rect.x0 = local_target_vector.x - (width + border) / 2.0f;
			plane_rect.x1 = local_target_vector.x + (border + width) / 2.0f;
			plane_rect.y0 = local_target_vector.y - (height + border) / 2.0f;
			plane_rect.y1 = local_target_vector.y + (border + height) / 2.0f;
			plane_rect.z0 = distance;
			plane_rect.z1 = distance + 0.01f;
			hit = vector_intersects_rectangle3d(&local_start_pos, &local_pick_vector, &plane_rect) == true;

			if (hit && fabs(local_pick_vector.k) != 0.0f)
			{
				real plane_offset = distance - local_start_pos.z;
				real t = plane_offset / local_pick_vector.k;
				real_point3d local_hit_point;

				point_from_line3d(&local_start_pos, &local_pick_vector, t, &local_hit_point);
				matrix4x3_transform_point(&transform, &local_hit_point, hit_point);
			}
		}
		else
		{
			real_vector3d reverse_vec;
			real_point3d reversed_point;

			negate_vector3d(&direction, &reverse_vec);
			point_from_line3d(&origin, &direction, 1.0f, &reversed_point);

			real t = fast_vector_intersection_with_sphere(&reversed_point, &reverse_vec, &light.object.position, distance + border);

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
