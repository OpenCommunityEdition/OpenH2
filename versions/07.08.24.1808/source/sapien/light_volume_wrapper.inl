/* ---------- macros */

#define LIGHT_VOLUME_WRAPPER_INL "e:\\h2v\\main\\source\\h2sapien\\light_volume_wrapper.inl"

#define MINIMUM_LIGHT_WIDTH 0.015625f
#define MINIMUM_LIGHT_HEIGHT_SCALE 0.0625f
#define MAXIMUM_LIGHT_HEIGHT_SCALE 16.0f
#define MINIMUM_LIGHT_NEAR_DISTANCE 0.0078125f
#define MINIMUM_LIGHT_FALLOFF_LENGTH 0.125f
#define MINIMUM_LIGHT_FIELD_OF_VIEW (1.0f * k_degrees_to_radians)
#define MINIMUM_ORTHOGONAL_LIGHT_FIELD_OF_VIEW (k_degrees_to_radians * 15.0f)
#define MAXIMUM_LIGHT_FIELD_OF_VIEW (120.0f * k_degrees_to_radians)
#define MAXIMUM_LIGHT_TARGET_ANGLE (60.0f * k_degrees_to_radians)

#define LIGHT_ATTRIBUTE(member) get_attribute_wrapper(&((s_scenario_light *)NULL)->member)

/* ---------- constants */

/* the name is ours */
static real const k_radians_to_degrees = 57.29578f;

/* ---------- types */

/* How the changes of one member of a light act on the others. */
class light_volume_editing_flags
{
public:
	virtual bool test_flag(int flag) const
	{
		return TEST_FLAG(global_light_volume_editing_flags_value, flag);
	}

	virtual unsigned long update_selection_flags(unsigned long flags) const
	{
		unsigned long result = flags;

		return result;
	}
};

static boost::shared_ptr<light_volume_editing_flags> global_light_volume_editing_flags(new light_volume_editing_flags);

/* A value of a light that a handle changes. */
template<typename t_type>
class light_volume_attribute
{
public:
	virtual t_type get_value(s_scenario_light const &light) const = 0;
	virtual void set_value_custom_flags(s_scenario_light *light, t_type const &value, boost::shared_ptr<light_volume_editing_flags> flags) = 0;

	void set_value(s_scenario_light *light, t_type const &value)
	{
		set_value_custom_flags(light, value, global_light_volume_editing_flags);
	}
};

/* A member of s_scenario_light. The address is the one that it has in a light at address 0. */
template<typename t_type>
class member_light_volume_attribute : public light_volume_attribute<t_type>
{
public:
	member_light_volume_attribute(t_type *new_member) :
		member(new_member)
	{
	}

	virtual t_type get_value(s_scenario_light const &light) const
	{
		return *(t_type const *)((byte const *)&light + (long)member);
	}

	virtual void set_value_custom_flags(s_scenario_light *light, t_type const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		match_vwarn(LIGHT_VOLUME_WRAPPER_INL, 42, false, NULL);
	}

private:
	t_type *member;
};

/* The one attribute of the member at this address of a light at address 0. */
template<typename t_type>
light_volume_attribute<t_type> *get_attribute_wrapper(t_type *member)
{
	static std::map<t_type *, boost::shared_ptr<light_volume_attribute<t_type> > > attributes;
	boost::shared_ptr<light_volume_attribute<t_type> > &attribute_ptr = attributes[member];

	if (!attribute_ptr.get())
	{
		attribute_ptr.reset(new member_light_volume_attribute<t_type>(member));
	}

	match_assert(LIGHT_VOLUME_WRAPPER_INL, 81, attribute_ptr.get());

	return attribute_ptr.get();
}

/* ---------- prototypes */

real light_get_cutoff_distance(s_scenario_light const &light, bool default_if_zero);
light_volume_attribute<real_vector3d> const *get_light_volume_offset_attribute(volume_pick_type type, bool from_target);
void light_get_render_sphere(s_scenario_light const &light, real_point3d *center, real *radius);

/* ---------- code */

void light_get_local_transform(s_scenario_light const &light, real_matrix4x3 *transform)
{
	match_line_base(88);

	match_assert(LIGHT_VOLUME_WRAPPER_INL, __LINE__Var + 1, transform);
	matrix4x3_rotation_from_angles(transform, light.object.rotation.yaw, light.object.rotation.pitch, light.object.rotation.roll);
	transform->position = light.object.position;
}

/* the name is ours */
void light_set_local_rotation(s_scenario_light *light, real_matrix4x3 *transform)
{
	matrix4x3_rotation_to_angles(transform, &light->object.rotation);
}

/* the name is ours */
bool light_has_custom_geometry(s_scenario_light const &light)
{
	return TEST_FLAG(light.light.flags, _scenario_light_custom_geometry_bit);
}

/* the name is ours */
bitmap_data *light_definition_get_gel_bitmap(light_definition const *definition)
{
	match_line_base(105);
	bitmap_data *result = NULL;

	if (definition && definition->gel.map.index != NONE)
	{
		bitmap_group *bitmap = bitmap_group_get(definition->gel.map.index);

		if (bitmap->type == _bitmap_group_type_2d_textures || bitmap->type == _bitmap_group_type_interface_bitmaps)
		{
			result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(LIGHT_VOLUME_WRAPPER_INL, __LINE__Var + 10, bitmap)->bitmaps, 0, bitmap_data);
		}
	}

	return result;
}

/* the name is ours */
bitmap_data *light_definition_get_cube_bitmap(light_definition const *definition)
{
	match_line_base(123);
	bitmap_data *result = NULL;

	if (definition && definition->gel.map.index != NONE)
	{
		bitmap_group *bitmap = bitmap_group_get(definition->gel.map.index);

		if (bitmap->type == _bitmap_group_type_cube_maps)
		{
			result = TAG_BLOCK_GET_ELEMENT(&match_assert_return(LIGHT_VOLUME_WRAPPER_INL, __LINE__Var + 10, bitmap)->bitmaps, 0, bitmap_data);
		}
	}

	return result;
}

real light_get_render_radius(s_scenario_light const &light)
{
	real radius;
	real_point3d centroid;

	light_get_render_sphere(light, &centroid, &radius);

	return radius;
}

real light_definition_get_aspect_ratio(light_definition const *definition)
{
	real aspect_ratio = 1.0f;
	bitmap_data const *bitmap = light_definition_get_gel_bitmap(definition);

	if (bitmap)
	{
		aspect_ratio = (real)bitmap->width / (real)bitmap->height;
	}

	return aspect_ratio;
}

/* the name is ours */
short light_definition_get_type(light_definition const *definition)
{
	return definition ? definition->geometry.geometry_type : _light_type_projective;
}

real light_definition_get_default_width(light_definition const *definition)
{
	return definition && definition->geometry.frustum.near_width >= MINIMUM_LIGHT_WIDTH ? definition->geometry.frustum.near_width : 1.0f;
}

real light_definition_get_default_height_scale(light_definition const *definition)
{
	return definition && in_range(definition->geometry.frustum.height_scale, MINIMUM_LIGHT_HEIGHT_SCALE, MAXIMUM_LIGHT_HEIGHT_SCALE) ? definition->geometry.frustum.height_scale : 1.0f;
}

real light_definition_get_default_field_of_view(light_definition const *definition)
{
	return k_degrees_to_radians * (definition ? definition->geometry.frustum.field_of_view * k_radians_to_degrees : 60.0f);
}

/* the name is ours: lights have a near distance no more */
real light_definition_get_default_near_distance(light_definition const *definition)
{
	return MINIMUM_LIGHT_NEAR_DISTANCE;
}

real light_definition_get_default_cutoff(light_definition const *definition)
{
	return definition && definition->geometry.frustum.falloff_distance - light_definition_get_default_near_distance(definition) >= MINIMUM_LIGHT_FALLOFF_LENGTH ?
		definition->geometry.frustum.cutoff_distance : 1.0f;
}

real light_definition_get_default_falloff(light_definition const *definition)
{
	return definition && in_range(definition->geometry.frustum.falloff_distance, light_definition_get_default_near_distance(definition),
		light_definition_get_default_cutoff(definition) - MINIMUM_LIGHT_FALLOFF_LENGTH) ?
		definition->geometry.frustum.falloff_distance :
		(light_definition_get_default_near_distance(definition) + light_definition_get_default_cutoff(definition) - MINIMUM_LIGHT_FALLOFF_LENGTH) / 2.0f;
}

real light_definition_get_sphere_radius(light_definition const *definition)
{
	return definition ? definition->geometry.spherical.diffuse_radius : 1.0f;
}

scenario_object_palette_entry *light_get_palette_entry(s_scenario_light const &light)
{
	short palette_entry_index = light.header.palette_entry_index;

	return palette_entry_index != NONE ? TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->lights_palette, palette_entry_index, scenario_object_palette_entry) : NULL;
}

light_definition *light_get_definition(s_scenario_light const &light)
{
	short palette_entry_index = light.header.palette_entry_index;
	long definition_index = palette_entry_index != NONE ?
		TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->lights_palette, palette_entry_index, scenario_object_palette_entry)->reference.index : NONE;

	return definition_index != NONE ? light_definition_get(definition_index) : NULL;
}

template<typename t_type>
t_type light_get_actual_value(s_scenario_light const &light, t_type const &value, t_type (*get_default_value)(light_definition const *definition), bool default_if_zero)
{
	return light_has_custom_geometry(light) && (!default_if_zero || value != 0) ? value : get_default_value(light_get_definition(light));
}

short light_get_type(s_scenario_light const &light)
{
	return light_get_actual_value(light, light.light.type, light_definition_get_type, false);
}

/* the name is ours */
real light_get_near_distance(s_scenario_light const &light, bool default_if_zero)
{
	return 0.0f;
}

real light_get_falloff_distance(s_scenario_light const &light, bool default_if_zero)
{
	return light_get_actual_value(light, light.light.falloff_distance, light_definition_get_default_falloff, default_if_zero);
}

real light_get_cutoff_distance(s_scenario_light const &light, bool default_if_zero)
{
	return light_get_actual_value(light, light.light.cutoff_distance,
		light_get_type(light) != _light_type_spherical ? light_definition_get_default_cutoff : light_definition_get_sphere_radius, default_if_zero);
}

real light_get_near_width(s_scenario_light const &light, bool default_if_zero)
{
	return light_get_type(light) == _light_type_pyramid ? 0.0f : light_get_actual_value(light, light.light.width, light_definition_get_default_width, default_if_zero);
}

real light_get_horizontal_fov(s_scenario_light const &light, bool default_if_zero)
{
	return light_get_type(light) == _light_type_orthogonal ? 0.0f : light_get_actual_value(light, light.light.field_of_view, light_definition_get_default_field_of_view, default_if_zero);
}

real light_get_height_scale(s_scenario_light const &light, bool default_if_zero)
{
	return light_get_actual_value(light, light.light.height_scale, light_definition_get_default_height_scale, default_if_zero);
}

real_point3d light_get_target_point(s_scenario_light const &light)
{
	real_point3d target_point;

	if (light_has_custom_geometry(light))
	{
		target_point = light.light.target_point;
	}
	else
	{
		real_matrix4x3 light_space_transform;

		target_point = *global_origin3d;
		target_point.z = light_get_cutoff_distance(light, false);
		light_get_local_transform(light, &light_space_transform);
		matrix4x3_transform_point(&light_space_transform, &target_point, &target_point);
	}

	return target_point;
}

real light_get_projection_width(s_scenario_light const &light, real distance)
{
	real width = light_get_near_width(light, false);
	real field_of_view = light_get_horizontal_fov(light, false);

	return 2.0f * (tangent(field_of_view / 2.0f) * distance) + width;
}

real light_get_aspect_ratio(s_scenario_light const &light)
{
	return light_get_height_scale(light, false) / light_definition_get_aspect_ratio(light_get_definition(light));
}

real light_get_projection_height(s_scenario_light const &light, real distance)
{
	return light_get_projection_width(light, distance) * light_get_aspect_ratio(light);
}

bool valid_light_local_target_point(real_point3d const &point)
{
	real_vector2d const *offset = (real_vector2d const *)&point;
	real maximum_radius = tangent(MAXIMUM_LIGHT_TARGET_ANGLE) * point.z;
	real radius = magnitude2d(offset);

	return point.z >= MINIMUM_LIGHT_FALLOFF_LENGTH && radius / maximum_radius - 1.0f < _valid_real_epsilon;
}

bool valid_light_target_point(s_scenario_light const &light)
{
	real_matrix4x3 light_space_transform;
	real_point3d local_target_point;

	light_get_local_transform(light, &light_space_transform);
	matrix4x3_inverse_transform_point(&light_space_transform, &light.light.target_point, &local_target_point);

	return valid_light_local_target_point(local_target_point);
}

void move_target_point_to_cutoff_plane(s_scenario_light *light)
{
	real_matrix4x3 light_space_transform;
	real_vector3d local_target_direction;

	light_get_local_transform(*light, &light_space_transform);
	matrix4x3_inverse_transform_point(&light_space_transform, &light->light.target_point, (real_point3d *)&local_target_direction);

	if (local_target_direction.k >= MINIMUM_LIGHT_NEAR_DISTANCE)
	{
		scale_vector3d(&local_target_direction, light_get_cutoff_distance(*light, false) / local_target_direction.k, &local_target_direction);
		matrix4x3_transform_point(&light_space_transform, (real_point3d *)&local_target_direction, &light->light.target_point);
	}
}

/* ---------- attributes */

/* The way from the source or the target point to a handle that always looks equally far away. */
class light_volume_constant_offset : public light_volume_attribute<real_vector3d>
{
public:
	light_volume_constant_offset(volume_pick_type new_type, bool new_from_target) :
		type(new_type),
		from_target(new_from_target)
	{
	}

	virtual real_vector3d get_value(s_scenario_light const &light) const
	{
		real_vector3d offset = light_volume_offset_vector_get(type);

		normalize3d(&offset);

		real world_size = editor_get_world_size(from_target ? light.light.target_point : light.object.position, light_get_render_radius(light), marker_config.axis_length);

		scale_vector3d(&offset, world_size, &offset);

		if (!marker_config.local_axes && !editor_is_key_down(VK_TAB))
		{
			real_matrix4x3 transform;

			light_get_local_transform(light, &transform);
			matrix4x3_inverse_transform_vector(&transform, &offset, &offset);
		}

		return offset;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real_vector3d const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		match_vwarn(LIGHT_VOLUME_WRAPPER_INL, 414, false, NULL);
	}

private:
	volume_pick_type type;
	bool from_target;
};

/* The way from the center of the plane of a light to the middle of one of its sides. */
class light_volume_scale_offset : public light_volume_attribute<real_vector3d>
{
public:
	light_volume_scale_offset(volume_pick_type new_type) :
		type(new_type)
	{
		match_assert(LIGHT_VOLUME_WRAPPER_INL, 427, in_range(type, _volume_pick_scale_local_x, _volume_pick_scale_local_y));
	}

	virtual real_vector3d get_value(s_scenario_light const &light) const
	{
		real_vector3d retval = *global_zero_vector3d;

		retval.k = light_get_type(light) != _light_type_pyramid ? light_get_near_distance(light, false) : light_get_cutoff_distance(light, false);

		switch (type)
		{
			case _volume_pick_scale_local_x:
				retval.i = light_get_projection_width(light, retval.k) / 2.0f;
				break;
			case _volume_pick_scale_local_y:
				retval.j = light_get_projection_height(light, retval.k) / 2.0f;
				break;
			default:
				match_unreachable(LIGHT_VOLUME_WRAPPER_INL, 446);
				break;
		}

		return retval;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real_vector3d const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		match_vwarn(LIGHT_VOLUME_WRAPPER_INL, 458, false, NULL);
	}

private:
	volume_pick_type type;
};

light_volume_attribute<real_vector3d> const *get_light_volume_offset_attribute(volume_pick_type type, bool from_target)
{
	static std::map<std::pair<volume_pick_type, bool>, boost::shared_ptr<light_volume_attribute<real_vector3d> > > attributes;
	boost::shared_ptr<light_volume_attribute<real_vector3d> > &attribute = attributes[std::make_pair(type, from_target)];

	if (!attribute.get())
	{
		attribute.reset(in_range(type, _volume_pick_scale_local_x, _volume_pick_scale_local_y) ?
			static_cast<light_volume_attribute<real_vector3d> *>(new light_volume_scale_offset(type)) : new light_volume_constant_offset(type, from_target));
	}

	return attribute.get();
}

/* ---------- code */

inline unsigned long get_light_volume_type_flags(s_scenario_light const &light)
{
	unsigned long flags = get_valid_light_volume_type_flags() & light_volume_type_masks[light_get_type(light)] &
		(light_has_custom_geometry(light) ? NONE : FLAG_RANGE(_volume_pick_position, _volume_pick_rotate_z) | ~FLAG_RANGE(_volume_pick_position, _volume_pick_projection));

	return global_light_volume_editing_flags->update_selection_flags(flags);
}

void light_get_render_sphere(s_scenario_light const &light, real_point3d *center, real *radius)
{
	if (light_get_type(light) != _light_type_spherical)
	{
		real_matrix4x3 light_space_transform;
		real_vector3d target_direction;
		real_vector3d local_target_direction;
		real_point3d light_target_point;

		light_get_local_transform(light, &light_space_transform);
		light_target_point = light_get_target_point(light);
		vector_from_points3d(&light.object.position, &light_target_point, &target_direction);
		matrix4x3_inverse_transform_vector(&light_space_transform, &target_direction, &local_target_direction);

		real distance = local_target_direction.k;

		if (distance > _valid_real_epsilon)
		{
			real depth = light_get_cutoff_distance(light, false) - light_get_near_distance(light, false);
			real_vector3d light_diameter_vector;

			point_from_line3d(&light.object.position, &target_direction,
				(light_get_cutoff_distance(light, false) + light_get_near_distance(light, false)) / (2.0f * distance), center);
			light_diameter_vector.i = light_get_projection_width(light, light_get_cutoff_distance(light, false)) + fast_abs(local_target_direction.i) / distance * light_get_cutoff_distance(light, false);
			light_diameter_vector.j = light_get_projection_height(light, light_get_cutoff_distance(light, false)) + fast_abs(local_target_direction.j) / distance * light_get_cutoff_distance(light, false);
			light_diameter_vector.k = depth;
			*radius = magnitude3d(&light_diameter_vector) / 2.0f;
		}
		else
		{
			*center = light.object.position;

			real near_distance = light_get_near_distance(light, false);

			*radius = sqrt(SQR(light_get_projection_width(light, near_distance)) + SQR(light_get_projection_height(light, near_distance)));
		}
	}
	else
	{
		*center = light.object.position;
		*radius = light_get_cutoff_distance(light, false);
	}
}

/* ---------- attributes of the members */

/* The distance of the plane with the handles for width and height. */
class light_volume_scaling_plane : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return light_get_type(light) != _light_type_pyramid ? light_get_near_distance(light, false) : light_get_cutoff_distance(light, false);
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		match_vwarn(LIGHT_VOLUME_WRAPPER_INL, 497, false, NULL);
	}
};

class c_null_light_volume_real : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return 0.0f;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		return;
	}
};

class light_datum_falloff_distance_editor : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return light.light.falloff_distance;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		light->light.falloff_distance = PIN(value, light_get_near_distance(*light, false), light->light.cutoff_distance - MINIMUM_LIGHT_FALLOFF_LENGTH);
	}
};

class light_datum_projection_scaler : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return light_get_projection_width(light, light.light.cutoff_distance);
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		real distance = light->light.cutoff_distance;
		real half_width = (value - light_get_projection_width(*light, 0.0f)) / 2.0f;

		light->light.field_of_view = PIN(2.0f * arctangent(half_width, distance), MINIMUM_LIGHT_FIELD_OF_VIEW, MAXIMUM_LIGHT_FIELD_OF_VIEW);
	}
};

class light_datum_uniform_scaler : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return light.light.width;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		light->light.width = MAX(value, MINIMUM_LIGHT_WIDTH);
	}
};

class light_datum_height_scaler : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return light.light.height_scale;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		light->light.height_scale = PIN(value, MINIMUM_LIGHT_HEIGHT_SCALE, MAXIMUM_LIGHT_HEIGHT_SCALE);
	}
};

class light_datum_width_scaler : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return light_get_type(light) != _light_type_pyramid ? light.light.width : light_get_projection_width(light, light_get_cutoff_distance(light, false));
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		if (light_get_type(*light) != _light_type_pyramid)
		{
			real height = light->light.width * light->light.height_scale;
			real projection_height = light_get_projection_height(*light, 1.0f);

			light->light.width = MAX(value, 0.075f);
			light->light.height_scale = PIN(height / light->light.width, MINIMUM_LIGHT_HEIGHT_SCALE, MAXIMUM_LIGHT_HEIGHT_SCALE);

			real half_width = (projection_height / light->light.height_scale - light->light.width) / 2.0f;

			light->light.field_of_view = PIN(2.0f * arctangent(half_width, 1.0f), MINIMUM_ORTHOGONAL_LIGHT_FIELD_OF_VIEW, k_degrees_to_radians * 120.0f);
		}
		else
		{
			real projection_height = light_get_projection_height(*light, 1.0f);
			real distance = light_get_cutoff_distance(*light, false);

			if (distance > _valid_real_epsilon)
			{
				light->light.field_of_view = PIN(2.0f * arctangent(value / distance / 2.0f, distance), MINIMUM_LIGHT_FIELD_OF_VIEW, MAXIMUM_LIGHT_FIELD_OF_VIEW);
			}

			light->light.height_scale = PIN(projection_height / light_get_projection_width(*light, 1.0f), MINIMUM_LIGHT_HEIGHT_SCALE, MAXIMUM_LIGHT_HEIGHT_SCALE);
		}
	}
};

class light_datum_cutoff_distance_editor : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return light.light.cutoff_distance;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		if (flags->test_flag(_light_volume_lock_falloff_scale_bit))
		{
			real falloff_fraction = (light->light.cutoff_distance - light->light.falloff_distance) / (light->light.cutoff_distance - light_get_near_distance(*light, false));

			light->light.cutoff_distance = value;

			real length = light->light.cutoff_distance - light_get_near_distance(*light, false);

			if (length * falloff_fraction < MINIMUM_LIGHT_FALLOFF_LENGTH)
			{
				length = MINIMUM_LIGHT_FALLOFF_LENGTH / falloff_fraction;

				if (light_get_type(*light) != _light_type_spherical)
				{
					/* the near distance was set here, before lights lost it */
				}

				light->light.cutoff_distance = light_get_near_distance(*light, false) + length;
			}

			light->light.falloff_distance = light->light.cutoff_distance - length * falloff_fraction;
		}
		else
		{
			light->light.cutoff_distance = MAX(value, light_get_near_distance(*light, false) + MINIMUM_LIGHT_FALLOFF_LENGTH);
			light->light.cutoff_distance = MAX(light->light.cutoff_distance, light_get_near_distance(*light, false) + MINIMUM_LIGHT_FALLOFF_LENGTH);
			light->light.falloff_distance = MIN(light->light.falloff_distance, light->light.cutoff_distance - MINIMUM_LIGHT_FALLOFF_LENGTH);
		}

		move_target_point_to_cutoff_plane(light);
	}
};

class light_volume_source_point_editor : public light_volume_attribute<real_point3d>
{
public:
	virtual real_point3d get_value(s_scenario_light const &light) const
	{
		return light.object.position;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real_point3d const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		real_vector3d adjustment;

		vector_from_points3d(&light->object.position, &value, &adjustment);

		if (flags->test_flag(_light_volume_lock_target_point_bit))
		{
			s_scenario_light temp_light = *light;

			point_from_line3d(&temp_light.object.position, &adjustment, 1.0f, &temp_light.object.position);

			if (valid_light_target_point(temp_light))
			{
				*light = temp_light;
			}
		}
		else
		{
			point_from_line3d(&light->object.position, &adjustment, 1.0f, &light->object.position);
			point_from_line3d(&light->light.target_point, &adjustment, 1.0f, &light->light.target_point);
		}
	}
};

class light_volume_target_point_editor : public light_volume_attribute<real_point3d>
{
public:
	virtual real_point3d get_value(s_scenario_light const &light) const
	{
		return light_get_target_point(light);
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real_point3d const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		real_point3d local_target_point;
		real_matrix4x3 light_space_transform;

		light_get_local_transform(*light, &light_space_transform);
		matrix4x3_inverse_transform_point(&light_space_transform, &value, &local_target_point);
		local_target_point.z = MAX(local_target_point.z, MINIMUM_LIGHT_FALLOFF_LENGTH);

		real_vector2d *offset = (real_vector2d *)&local_target_point;
		real maximum_radius = tangent(MAXIMUM_LIGHT_TARGET_ANGLE) * local_target_point.z;
		real radius = magnitude2d(offset);

		if (radius > maximum_radius)
		{
			scale_vector2d(offset, maximum_radius / radius, offset);
		}

		light_datum_cutoff_distance_editor cutoff_editor;

		cutoff_editor.set_value_custom_flags(light, local_target_point.z, flags);
		matrix4x3_transform_point(&light_space_transform, &local_target_point, &light->light.target_point);
	}
};
