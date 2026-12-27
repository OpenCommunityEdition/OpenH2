/* ---------- constants */

/* The handles of a light volume. */
enum volume_pick_type
{
	_volume_pick_position = 0,
	_volume_pick_position_x,
	_volume_pick_position_y,
	_volume_pick_position_z,
	_volume_pick_rotate_x,
	_volume_pick_rotate_y,
	_volume_pick_rotate_z,
	_volume_pick_scale_local_x,
	_volume_pick_scale_local_y,
	_volume_pick_uniform_scale,
	_volume_pick_target_point,
	_volume_pick_target_point_x,
	_volume_pick_target_point_y,
	_volume_pick_target_point_z,
	_volume_pick_near_cutoff,
	_volume_pick_falloff_distance,
	_volume_pick_cutoff_distance,
	_volume_pick_projection,
	NUMBER_OF_VOLUME_PICK_TYPES
};

/* light_volume_editing_flags; the last six are commands */
enum
{
	_light_volume_lock_target_point_bit = 0,
	_light_volume_lock_falloff_scale_bit,
	_light_volume_lock_cutoff_relative_to_target_point_bit,
	_light_volume_snap_light_to_surface_normal_bit,
	_light_volume_render_bounding_sphere_bit,
	_light_volume_dont_render_gel_bit,
	_light_volume_render_projection_on_structure_bit,
	_light_volume_reset_target_point_bit,
	_light_volume_snap_direction_to_target_point_bit,
	_light_volume_reset_scale_bit,
	_light_volume_reset_projection_scale_bit,
	_light_volume_reset_falloff_and_cutoff_bit,
	_light_volume_set_definition_from_light_bit,
	NUMBER_OF_LIGHT_VOLUME_EDITING_FLAGS
};

/* ---------- macros */

#define LIGHT_VOLUME_WRAPPER_INL "..\\..\\source\\sapien\\light_volume_wrapper.inl"

#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))
#define RADIANS_TO_DEGREES(radians) ((radians) * 57.29578f)

#define MINIMUM_LIGHT_WIDTH 0.015625f
#define MINIMUM_LIGHT_HEIGHT_SCALE 0.0625f
#define MAXIMUM_LIGHT_HEIGHT_SCALE 16.0f
#define MINIMUM_LIGHT_NEAR_DISTANCE 0.0078125f
#define MINIMUM_LIGHT_FALLOFF_LENGTH 0.125f
#define MINIMUM_LIGHT_FIELD_OF_VIEW (DEGREES_TO_RADIANS(15.0f))
#define MAXIMUM_LIGHT_FIELD_OF_VIEW (DEGREES_TO_RADIANS(120.0f))
#define MAXIMUM_LIGHT_TARGET_ANGLE (DEGREES_TO_RADIANS(60.0f))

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
		return flags;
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
		match_vwarn(LIGHT_VOLUME_WRAPPER_INL, 40, false, NULL);
	}

private:
	t_type *member;
};

/* ---------- prototypes */

void light_get_local_transform(s_scenario_light const &light, real_matrix4x3 *transform);

real light_definition_get_aspect_ratio(light_definition const *definition);
real light_definition_get_default_width(light_definition const *definition);
real light_definition_get_default_height_scale(light_definition const *definition);
real light_definition_get_default_field_of_view(light_definition const *definition);
real light_definition_get_default_falloff(light_definition const *definition);
real light_definition_get_default_cutoff(light_definition const *definition);
real light_definition_get_sphere_radius(light_definition const *definition);

scenario_object_palette_entry *light_get_palette_entry(s_scenario_light const &light);
light_definition *light_get_definition(s_scenario_light const &light);
short light_get_type(s_scenario_light const &light);
real light_get_actual_value(s_scenario_light const &light, real const &value, real (*get_default_value)(light_definition const *definition), bool default_if_zero);
real light_get_near_width(s_scenario_light const &light, bool default_if_zero);
real light_get_horizontal_fov(s_scenario_light const &light, bool default_if_zero);
real light_get_falloff_distance(s_scenario_light const &light, bool default_if_zero);
real light_get_cutoff_distance(s_scenario_light const &light, bool default_if_zero);
real light_get_aspect_ratio(s_scenario_light const &light);
real light_get_projection_width(s_scenario_light const &light, real distance);
#define light_get_projection_height(light, distance) (light_get_projection_width(light, distance) * light_get_aspect_ratio(light))
real_point3d light_get_target_point(s_scenario_light const &light);
void light_get_render_sphere(s_scenario_light const &light, real_point3d *center, real *radius);

bool valid_light_local_target_point(real_point3d const &point);
bool valid_light_target_point(s_scenario_light const &light);
void move_target_point_to_cutoff_plane(s_scenario_light *light);

/* ---------- code */

void light_get_local_transform(s_scenario_light const &light, real_matrix4x3 *transform)
{
	matrix4x3_rotation_from_angles(transform, light.object.rotation.yaw, light.object.rotation.pitch, light.object.rotation.roll);
	transform->position = light.object.position;
}

real light_definition_get_aspect_ratio(light_definition const *definition)
{
	real aspect_ratio = 1.0f;

	if (definition && definition->gel.map.index != NONE)
	{
		bitmap_group *group = bitmap_group_get(definition->gel.map.index);

		if (group->type == _bitmap_group_type_2d_textures)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);

			if (bitmap)
			{
				aspect_ratio = (real)bitmap->width / (real)bitmap->height;
			}
		}
	}

	return aspect_ratio;
}

real light_definition_get_default_width(light_definition const *definition)
{
	return definition && definition->geometry.frustum.near_width >= MINIMUM_LIGHT_WIDTH ? definition->geometry.frustum.near_width : 1.0f;
}

real light_definition_get_default_height_scale(light_definition const *definition)
{
	return definition && MINIMUM_LIGHT_HEIGHT_SCALE <= definition->geometry.frustum.height_scale && definition->geometry.frustum.height_scale <= MAXIMUM_LIGHT_HEIGHT_SCALE ?
		definition->geometry.frustum.height_scale : 1.0f;
}

real light_definition_get_default_field_of_view(light_definition const *definition)
{
	if (definition)
	{
		real field_of_view = RADIANS_TO_DEGREES(definition->geometry.frustum.field_of_view);

		if (15.0f <= field_of_view && field_of_view <= 120.0f)
		{
			return definition->geometry.frustum.field_of_view;
		}
	}

	return DEGREES_TO_RADIANS(60.0f);
}

real light_definition_get_default_cutoff(light_definition const *definition)
{
	return definition && definition->geometry.frustum.falloff_distance - MINIMUM_LIGHT_NEAR_DISTANCE >= MINIMUM_LIGHT_FALLOFF_LENGTH ?
		definition->geometry.frustum.cutoff_distance : 1.0f;
}

real light_definition_get_default_falloff(light_definition const *definition)
{
	if (definition)
	{
		real cutoff_distance = light_definition_get_default_cutoff(definition);

		if (MINIMUM_LIGHT_NEAR_DISTANCE <= definition->geometry.frustum.falloff_distance &&
			definition->geometry.frustum.falloff_distance <= cutoff_distance - MINIMUM_LIGHT_FALLOFF_LENGTH)
		{
			return definition->geometry.frustum.falloff_distance;
		}
	}

	return (light_definition_get_default_cutoff(definition) + MINIMUM_LIGHT_NEAR_DISTANCE - MINIMUM_LIGHT_FALLOFF_LENGTH) * 0.5f;
}

real light_definition_get_sphere_radius(light_definition const *definition)
{
	return definition ? definition->geometry.spherical.diffuse_radius : 1.0f;
}

scenario_object_palette_entry *light_get_palette_entry(s_scenario_light const &light)
{
	return light.header.palette_entry_index != NONE ?
		TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->lights_palette, light.header.palette_entry_index, scenario_object_palette_entry) : NULL;
}

light_definition *light_get_definition(s_scenario_light const &light)
{
	long definition_index = light.header.palette_entry_index != NONE ?
		TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->lights_palette, light.header.palette_entry_index, scenario_object_palette_entry)->reference.index : NONE;

	return definition_index != NONE ? light_definition_get(definition_index) : NULL;
}

short light_get_type(s_scenario_light const &light)
{
	if (TEST_FLAG(light.light.flags, _scenario_light_custom_geometry_bit))
	{
		return light.light.type;
	}
	else
	{
		long definition_index = light.header.palette_entry_index != NONE ?
			TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->lights_palette, light.header.palette_entry_index, scenario_object_palette_entry)->reference.index : NONE;
		light_definition const *definition = definition_index != NONE ? light_definition_get(definition_index) : NULL;

		return definition ? definition->geometry.geometry_type : (short)_light_type_projective;
	}
}

real light_get_actual_value(s_scenario_light const &light, real const &value, real (*get_default_value)(light_definition const *definition), bool default_if_zero)
{
	return TEST_FLAG(light.light.flags, _scenario_light_custom_geometry_bit) && (!default_if_zero || value != 0.0f) ? value : get_default_value(light_get_definition(light));
}

real light_get_near_width(s_scenario_light const &light, bool default_if_zero)
{
	if (light_get_type(light) == _light_type_pyramid)
	{
		return 0.0f;
	}

	return light_get_actual_value(light, light.light.width, light_definition_get_default_width, default_if_zero);
}

inline real light_get_height_scale(s_scenario_light const &light, bool default_if_zero)
{
	return light_get_actual_value(light, light.light.height_scale, light_definition_get_default_height_scale, default_if_zero);
}

real light_get_horizontal_fov(s_scenario_light const &light, bool default_if_zero)
{
	if (light_get_type(light) == _light_type_orthogonal)
	{
		return 0.0f;
	}

	return light_get_actual_value(light, light.light.field_of_view, light_definition_get_default_field_of_view, default_if_zero);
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

real light_get_aspect_ratio(s_scenario_light const &light)
{
	return light_get_height_scale(light, false) /
		light_definition_get_aspect_ratio(light_get_definition(light));
}

real light_get_projection_width(s_scenario_light const &light, real distance)
{
	real width = light_get_near_width(light, false);

	return (real)tan(light_get_horizontal_fov(light, false) * 0.5f) * distance * 2.0f + width;
}

real_point3d light_get_target_point(s_scenario_light const &light)
{
	real_point3d target_point;

	if (TEST_FLAG(light.light.flags, _scenario_light_custom_geometry_bit))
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

bool valid_light_local_target_point(real_point3d const &point)
{
	return point.z >= MINIMUM_LIGHT_FALLOFF_LENGTH && magnitude2d((real_vector2d const *)&point) / ((real)tan(MAXIMUM_LIGHT_TARGET_ANGLE) * point.z) - 1.0f < _valid_real_epsilon;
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
	real_point3d local_target_direction;

	light_get_local_transform(*light, &light_space_transform);
	matrix4x3_inverse_transform_point(&light_space_transform, &light->light.target_point, &local_target_direction);

	if (local_target_direction.z >= MINIMUM_LIGHT_NEAR_DISTANCE)
	{
		real scale = light_get_cutoff_distance(*light, false) / local_target_direction.z;

		local_target_direction.x *= scale;
		local_target_direction.y *= scale;
		local_target_direction.z *= scale;
		matrix4x3_transform_point(&light_space_transform, &local_target_direction, &light->light.target_point);
	}
}

/* ---------- globals */

/* where the handles of the axes and planes are */
static real_vector3d const light_volume_offset_vectors[] =
{
	{ 1.0f, 0.0f, 0.0f },
	{ 0.0f, 1.0f, 0.0f },
	{ 0.0f, 0.0f, 1.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 0.0f, 1.0f, 1.0f },
	{ 1.0f, 0.0f, 1.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 0.0f, 1.0f, 0.0f }
};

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
		real_vector3d offset = light_volume_offset_vectors[type - _volume_pick_position_x];
		real_point3d center;
		real radius;

		normalize3d(&offset);

		real_point3d const *point = from_target ? &light.light.target_point : &light.object.position;

		light_get_render_sphere(light, &center, &radius);
		scale_vector3d(&offset, editor_get_world_size(*point, radius, marker_config.axis_length), &offset);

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
		match_vwarn(LIGHT_VOLUME_WRAPPER_INL, 394, false, NULL);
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
	}

	virtual real_vector3d get_value(s_scenario_light const &light) const
	{
		real_vector3d retval = *global_zero_vector3d;

		if (light_get_type(light) != _light_type_pyramid)
		{
			retval.k = 0.0f;
		}
		else
		{
			retval.k = light_get_cutoff_distance(light, false);
		}

		switch (type)
		{
			case _volume_pick_scale_local_x:
				retval.i = light_get_projection_width(light, retval.k) * 0.5f;
				break;
			case _volume_pick_scale_local_y:
				retval.j = light_get_projection_height(light, retval.k) * 0.5f;
				break;
			default:
				match_unreachable(LIGHT_VOLUME_WRAPPER_INL, 426);
				break;
		}

		return retval;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real_vector3d const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		match_vwarn(LIGHT_VOLUME_WRAPPER_INL, 438, false, NULL);
	}

private:
	volume_pick_type type;
};

/* The distance of the plane with the handles for width and height. */
class light_volume_scaling_plane : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return light_get_type(light) != _light_type_pyramid ? 0.0f : light_get_cutoff_distance(light, false);
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		match_vwarn(LIGHT_VOLUME_WRAPPER_INL, 477, false, NULL);
	}
};

class light_datum_near_cutoff_editor : public light_volume_attribute<real>
{
public:
	virtual real get_value(s_scenario_light const &light) const
	{
		return light.light.near_distance;
	}

	virtual void set_value_custom_flags(s_scenario_light *light, real const &value, boost::shared_ptr<light_volume_editing_flags> flags)
	{
		real falloff_fraction = (light->light.cutoff_distance - light->light.falloff_distance) / (light->light.cutoff_distance - light->light.near_distance);

		light->light.near_distance = MAX(value, MINIMUM_LIGHT_NEAR_DISTANCE);

		if (flags->test_flag(_light_volume_lock_falloff_scale_bit))
		{
			double length = light->light.cutoff_distance - light->light.near_distance;
			real falloff_length = falloff_fraction * length;

			if (falloff_length < MINIMUM_LIGHT_FALLOFF_LENGTH)
			{
				falloff_length = MINIMUM_LIGHT_FALLOFF_LENGTH;
				length = MINIMUM_LIGHT_FALLOFF_LENGTH / falloff_fraction;
			}

			light->light.cutoff_distance = length + light->light.near_distance;
			light->light.falloff_distance = light->light.cutoff_distance - falloff_length;
		}
		else
		{
			light->light.cutoff_distance = MAX(light->light.cutoff_distance, light->light.near_distance + MINIMUM_LIGHT_FALLOFF_LENGTH);
			light->light.falloff_distance = light->light.falloff_distance < light->light.near_distance ? light->light.near_distance :
				MIN(light->light.falloff_distance, light->light.cutoff_distance - MINIMUM_LIGHT_FALLOFF_LENGTH);
		}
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
		light->light.falloff_distance = PIN(value, 0.0f, light->light.cutoff_distance - MINIMUM_LIGHT_FALLOFF_LENGTH);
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
		real field_of_view = arctangent((value - light_get_projection_width(*light, 0.0f)) * 0.5f, distance) * 2.0f;

		light->light.field_of_view = PIN(field_of_view, MINIMUM_LIGHT_FIELD_OF_VIEW, MAXIMUM_LIGHT_FIELD_OF_VIEW);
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

inline real calculate_field_of_view(real half_width, real distance)
{
	return 2.0f * arctangent(half_width, distance);
}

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
			real field_of_view;

			light->light.width = MAX(value, 0.075f);
			height /= light->light.width;
			light->light.height_scale = PIN(height, MINIMUM_LIGHT_HEIGHT_SCALE, MAXIMUM_LIGHT_HEIGHT_SCALE);
			light_get_projection_height(*light, 1.0f);
			field_of_view = arctangent((projection_height / light->light.height_scale - light->light.width) * 0.5f, 1.0f) * 2.0f;
			light->light.field_of_view = PIN(field_of_view, MINIMUM_LIGHT_FIELD_OF_VIEW, MAXIMUM_LIGHT_FIELD_OF_VIEW);
		}
		else
		{
			real projection_height = light_get_projection_height(*light, 1.0f);
			real distance = light_get_cutoff_distance(*light, false);

			if (distance > _valid_real_epsilon)
			{
				light->light.field_of_view = PIN(calculate_field_of_view(value / distance * 0.5f, distance), MINIMUM_LIGHT_FIELD_OF_VIEW, MAXIMUM_LIGHT_FIELD_OF_VIEW);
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
			real falloff_fraction = (light->light.cutoff_distance - light->light.falloff_distance) / light->light.cutoff_distance;
			double new_distance = value;
			real cutoff_distance = new_distance;

			light->light.cutoff_distance = new_distance;

			if (cutoff_distance * falloff_fraction < MINIMUM_LIGHT_FALLOFF_LENGTH)
			{
				real near_distance;

				cutoff_distance = MINIMUM_LIGHT_FALLOFF_LENGTH / falloff_fraction;
				near_distance = (real)new_distance - cutoff_distance;

				if (light_get_type(*light) != _light_type_spherical)
				{
					light->light.near_distance = MAX(near_distance, MINIMUM_LIGHT_NEAR_DISTANCE);
				}

				light->light.cutoff_distance = cutoff_distance;
			}

			light->light.falloff_distance = light->light.cutoff_distance - cutoff_distance * falloff_fraction;
		}
		else
		{
			light->light.cutoff_distance = MAX(value, MINIMUM_LIGHT_FALLOFF_LENGTH);
			light->light.cutoff_distance = MAX(light->light.cutoff_distance, MINIMUM_LIGHT_FALLOFF_LENGTH);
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
		real_matrix4x3 light_space_transform;
		real_point3d local_target_point;
		real maximum_radius;
		real scale;

		light_get_local_transform(*light, &light_space_transform);
		matrix4x3_inverse_transform_point(&light_space_transform, &value, &local_target_point);
		local_target_point.z = MAX(local_target_point.z, MINIMUM_LIGHT_FALLOFF_LENGTH);
		maximum_radius = (real)tan(MAXIMUM_LIGHT_TARGET_ANGLE) * local_target_point.z;
		scale = square_root(local_target_point.y * local_target_point.y + local_target_point.x * local_target_point.x);

		if (scale > maximum_radius)
		{
			scale = maximum_radius / scale;
			local_target_point.x *= scale;
			local_target_point.y *= scale;
		}

		light_datum_cutoff_distance_editor().light_datum_cutoff_distance_editor::set_value_custom_flags(light, local_target_point.z, flags);
		matrix4x3_transform_point(&light_space_transform, &local_target_point, &light->light.target_point);
	}
};

/* Moves and turns a whole light. The target point and the distances follow as the flags say. */
class light_volume_datum_editor
{
public:
	light_volume_datum_editor()
	{
	}

	void set_light(long new_collection_size, long new_light_index, s_scenario_light *new_light, boost::shared_ptr<light_volume_editing_flags> const &new_editing_flags)
	{
		real_matrix4x3 light_space_transform;

		collection_size = new_collection_size;
		light_index = new_light_index;
		light = new_light;
		editing_flags = new_editing_flags;
		move_target_point_to_cutoff_plane(light);
		light_get_local_transform(*light, &light_space_transform);
		matrix4x3_inverse_transform_point(&light_space_transform, &light->light.target_point, (real_point3d *)&local_target_direction);
		falloff_fraction = (light->light.falloff_distance - light->light.near_distance) / (light->light.cutoff_distance - light->light.near_distance);

		if (!valid_light_local_target_point(*(real_point3d *)&local_target_direction) || normalize3d(&local_target_direction) == 0.0f ||
			light_get_type(*new_light) == _light_type_spherical)
		{
			local_target_direction = *global_up3d;
		}

		original_light = *light;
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

		if (valid_light_target_point(temp_light))
		{
			*light = temp_light;
			remote_modify_light(collection_size, light_index, false);
		}
	}

	void rotate(real_vector3d const &axis, real angle)
	{
		s_scenario_light temp_light = *light;
		real_matrix4x3 new_light_space;
		real_matrix4x3 rotation_transform;
		real_point3d new_local_target_point;

		matrix4x3_rotation_from_angles(&new_light_space, temp_light.object.rotation.yaw, temp_light.object.rotation.pitch, temp_light.object.rotation.roll);
		matrix4x3_rotation_from_axis_and_angle(&rotation_transform, &axis, sine(angle), cosine(angle));
		matrix4x3_multiply(&rotation_transform, &new_light_space, &new_light_space);
		matrix4x3_rotation_to_angles(&new_light_space, &temp_light.object.rotation);
		new_light_space.position = light->object.position;
		update_target_point(&temp_light, new_light_space, &new_local_target_point);
		update_falloff_start(&temp_light, new_local_target_point);

		if (valid_light_target_point(temp_light))
		{
			*light = temp_light;
			remote_modify_light(collection_size, light_index, false);
		}
	}

private:
	void update_orientation(s_scenario_light *new_light, real_quaternion const &rotation, real_matrix4x3 *new_light_space) const
	{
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

		matrix4x3_rotation_to_angles(new_light_space, &new_light->object.rotation);
	}

	void update_target_point(s_scenario_light *new_light, real_matrix4x3 const &transform, real_point3d *new_local_target_point) const
	{
		if (!editing_flags->test_flag(_light_volume_lock_target_point_bit) || !TEST_FLAG(new_light->light.flags, _scenario_light_custom_geometry_bit))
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
			real length = new_light->light.cutoff_distance - new_light->light.near_distance;

			if (length > 0.0f)
			{
				new_light->light.falloff_distance = length * falloff_fraction + new_light->light.near_distance;
			}
		}
		else
		{
			new_light->light.falloff_distance = PIN(original_light.light.falloff_distance, new_light->light.near_distance, new_light->light.cutoff_distance);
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
