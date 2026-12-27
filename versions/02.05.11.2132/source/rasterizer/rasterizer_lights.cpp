/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/lights.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/old_render_debug.h"
#include "render/render_visibility.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"

#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_lights.cpp"

enum
{
	_overbrighten_scale_one = 0,
	_overbrighten_scale_two,
	_overbrighten_scale_four
};

/* ---------- prototypes */

static void rasterizer_build_light_constants(light_state const *light_state, light_definition const *definition, light_geometry const *geometry, real_rgb_color const *color_diffuse, real_rgb_color const *color_specular, real shadow_extrusion, real brightness, long *overbrighten_scale, rasterizer_light_constants *constants);
static void rasterizer_light_debug(point_light const *light, light_state const *state, light_definition const *definition, light_geometry const *geometry, rasterizer_light_constants const *constants, bitmap_data const *gel_bitmap, real gel_aspect_ratio);

/* ---------- code */

bool rasterizer_light_visible(long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry)
{
	bool visible = true;

	if (TEST_BIT(definition->flags, _light_only_in_dynamic_environment_map_bit) && global_window_parameters.rasterizer_target != _rasterizer_window_target_dynamic_environment_map)
	{
		visible = false;
	}

	return visible;
}

static void rasterizer_build_light_constants(light_state const *light_state, light_definition const *definition, light_geometry const *geometry, real_rgb_color const *color_diffuse, real_rgb_color const *color_specular, real shadow_extrusion, real brightness, long *overbrighten_scale, rasterizer_light_constants *constants)
{
	light_intermediate_spherical_geometry const *intermediate_spherical = NULL;
	light_intermediate_frustum_geometry const *intermediate_frustum = NULL;
	real falloff_scale;

	match_assert(THIS_FILE, 65, light_state);
	match_assert(THIS_FILE, 66, definition);
	match_assert(THIS_FILE, 67, geometry);
	match_assert(THIS_FILE, 68, color_diffuse);
	match_assert(THIS_FILE, 69, color_specular);
	match_assert(THIS_FILE, 70, overbrighten_scale);
	match_assert(THIS_FILE, 71, constants);
	match_assert(THIS_FILE, 72, geometry->intermediate.valid);

	constants->diffuse_color_alpha = rasterizer_debug_options.f0;

	if (light_type_is_spherical(geometry->geometry_type))
	{
		intermediate_spherical = &geometry->intermediate.spherical;
	}
	else
	{
		intermediate_frustum = &geometry->intermediate.frustum;
	}

	switch (definition->falloff.falloff_geometry)
	{
	case _light_falloff_geometry_directional:
		match_assert(THIS_FILE, 91, intermediate_frustum);
		falloff_scale = -1.0f / (intermediate_frustum->cutoff_distance - intermediate_frustum->falloff_distance);
		break;
	case _light_falloff_geometry_spherical:
	{
		real radius = intermediate_spherical ? intermediate_spherical->maximum_radius : intermediate_frustum->cutoff_distance;

		falloff_scale = -1.0f / radius;
		break;
	}
	default:
		match_unreachable(THIS_FILE, 111);
	}

	if (geometry->geometry_type == _light_type_orthogonal)
	{
		real_vector3d direction = intermediate_frustum->skew;

		normalize3d(&direction);
		constants->position.x = -direction.i;
		constants->position.y = -direction.j;
		constants->position.z = -direction.k;
		constants->position_w = 0.0f;
		point_from_line3d(&light_state->position, &intermediate_frustum->skew, 0.0078125f, &constants->specular_position);
	}
	else
	{
		constants->position = geometry->intermediate.origin;
		constants->position_w = 1.0f;
		constants->specular_position = geometry->intermediate.origin;
	}

	if (geometry->geometry_type == _light_type_spherical)
	{
		scale_vector3d(&geometry->intermediate.basis_right, falloff_scale, &constants->gel_x.n);
		scale_vector3d(&light_state->up, falloff_scale, &constants->gel_y.n);
		constants->gel_x.d = 0.0f;
		constants->gel_y.d = 0.0f;
	}
	else if (geometry->geometry_type == _light_type_orthogonal)
	{
		real_vector3d gel_x_axis;
		real_vector3d gel_y_axis;
		real x_scale;
		real y_scale;

		cross_product3d(&intermediate_frustum->skew, &light_state->up, &gel_x_axis);
		cross_product3d(&intermediate_frustum->skew, &geometry->intermediate.basis_right, &gel_y_axis);
		x_scale = dot_product3d(&gel_x_axis, &geometry->intermediate.basis_right);
		y_scale = dot_product3d(&gel_y_axis, &light_state->up);
		scale_vector3d(&gel_x_axis, 1.0f / (x_scale * intermediate_frustum->size.i), &constants->gel_x.n);
		scale_vector3d(&gel_y_axis, -1.0f / (y_scale * intermediate_frustum->size.j), &constants->gel_y.n);
		constants->gel_x.d = 0.5f;
		constants->gel_y.d = 0.5f;
	}
	else
	{
		real_vector3d gel_x_axis;
		real_vector3d gel_y_axis;

		cross_product3d(&intermediate_frustum->skew, &light_state->up, &gel_x_axis);
		cross_product3d(&intermediate_frustum->skew, &geometry->intermediate.basis_right, &gel_y_axis);
		point_from_line3d((real_point3d *)&light_state->forward, &gel_x_axis, -1.0f / intermediate_frustum->projection.i, (real_point3d *)&gel_x_axis);
		point_from_line3d((real_point3d *)&light_state->forward, &gel_y_axis, -1.0f / intermediate_frustum->projection.j, (real_point3d *)&gel_y_axis);
		scale_vector3d(&gel_x_axis, 0.5f * falloff_scale, &constants->gel_x.n);
		scale_vector3d(&gel_y_axis, 0.5f * falloff_scale, &constants->gel_y.n);
		constants->gel_x.d = 0.0f;
		constants->gel_y.d = 0.0f;
	}

	scale_vector3d(&light_state->forward, falloff_scale, &constants->falloff.n);

	switch (definition->falloff.falloff_geometry)
	{
	case _light_falloff_geometry_directional:
		match_assert(THIS_FILE, 216, intermediate_frustum);
		constants->shadow_offset = (0.0078125f + geometry->intermediate.origin_offset) * falloff_scale;
		if (geometry->geometry_type == _light_type_orthogonal)
		{
			constants->falloff.d = falloff_scale * intermediate_frustum->falloff_distance;
		}
		else
		{
			constants->falloff.d = (intermediate_frustum->falloff_distance + geometry->intermediate.origin_offset) * falloff_scale;
		}
		break;
	case _light_falloff_geometry_spherical:
		constants->shadow_offset = 0.0f;
		constants->falloff.d = 0.5f * falloff_scale;
		break;
	default:
		match_unreachable(THIS_FILE, 242);
	}

	constants->shadow_extrusion = shadow_extrusion;

	{
		real_rgb_color diffuse_color = *color_diffuse;
		real_rgb_color specular_color = *color_specular;

		diffuse_color.red *= brightness * stencilshadow_control.light_diffuse * stencilshadow_control.overbright;
		diffuse_color.green *= brightness * stencilshadow_control.light_diffuse * stencilshadow_control.overbright;
		diffuse_color.blue *= brightness * stencilshadow_control.light_diffuse * stencilshadow_control.overbright;
		specular_color.red *= brightness * stencilshadow_control.light_specular * stencilshadow_control.overbright;
		specular_color.green *= brightness * stencilshadow_control.light_specular * stencilshadow_control.overbright;
		specular_color.blue *= brightness * stencilshadow_control.light_specular * stencilshadow_control.overbright;

		real diffuse_max = MAX(diffuse_color.red, MAX(diffuse_color.green, diffuse_color.blue));
		real specular_max = MAX(specular_color.red, MAX(specular_color.green, specular_color.blue));
		real maximum = MAX(diffuse_max, specular_max);

		if (maximum > 2.0f)
		{
			constants->diffuse_color.red = PIN(diffuse_color.red / 4.0f, 0.0f, 1.0f);
			constants->diffuse_color.green = PIN(diffuse_color.green / 4.0f, 0.0f, 1.0f);
			constants->diffuse_color.blue = PIN(diffuse_color.blue / 4.0f, 0.0f, 1.0f);
			constants->specular_color.red = PIN(specular_color.red / 4.0f, 0.0f, 1.0f);
			constants->specular_color.green = PIN(specular_color.green / 4.0f, 0.0f, 1.0f);
			constants->specular_color.blue = PIN(specular_color.blue / 4.0f, 0.0f, 1.0f);
			*overbrighten_scale = _overbrighten_scale_four;
		}
		else if (maximum > 1.0f)
		{
			constants->diffuse_color.red = PIN(diffuse_color.red / 2.0f, 0.0f, 1.0f);
			constants->diffuse_color.green = PIN(diffuse_color.green / 2.0f, 0.0f, 1.0f);
			constants->diffuse_color.blue = PIN(diffuse_color.blue / 2.0f, 0.0f, 1.0f);
			constants->specular_color.red = PIN(specular_color.red / 2.0f, 0.0f, 1.0f);
			constants->specular_color.green = PIN(specular_color.green / 2.0f, 0.0f, 1.0f);
			constants->specular_color.blue = PIN(specular_color.blue / 2.0f, 0.0f, 1.0f);
			*overbrighten_scale = _overbrighten_scale_two;
		}
		else
		{
			constants->diffuse_color.red = PIN(diffuse_color.red, 0.0f, 1.0f);
			constants->diffuse_color.green = PIN(diffuse_color.green, 0.0f, 1.0f);
			constants->diffuse_color.blue = PIN(diffuse_color.blue, 0.0f, 1.0f);
			constants->specular_color.red = PIN(specular_color.red, 0.0f, 1.0f);
			constants->specular_color.green = PIN(specular_color.green, 0.0f, 1.0f);
			constants->specular_color.blue = PIN(specular_color.blue, 0.0f, 1.0f);
			*overbrighten_scale = _overbrighten_scale_one;
		}
	}
}

static void rasterizer_light_debug(point_light const *light, light_state const *state, light_definition const *definition, light_geometry const *geometry, rasterizer_light_constants const *constants, bitmap_data const *gel_bitmap, real gel_aspect_ratio)
{
	if (!light_type_is_spherical(geometry->geometry_type))
	{
		long slice_index;
		long slice_count = 32;
		real_vector3d forward;

		slice_count = PIN(real_to_long_round(geometry->frustum.cutoff_distance / 0.4f), 10, 500);
		forward = geometry->intermediate.frustum.skew;
		normalize3d(&forward);

		if (geometry->geometry_type != _light_type_orthogonal)
		{
			OLD_render_debug_line(true, &state->position, &global_rasterizer_state.light.constants.position, global_real_argb_white);
		}

		for (slice_index = 0; slice_index < slice_count; slice_index++)
		{
			long point_index;
			real depth = ((real)slice_index / (real)(slice_count - 1)) * geometry->frustum.cutoff_distance;
			real fade = (geometry->frustum.cutoff_distance - depth) / (geometry->frustum.cutoff_distance - geometry->frustum.falloff_distance);
			real slice_width = geometry->intermediate.frustum.projection.i * 2.0f * depth + geometry->intermediate.frustum.size.i;
			real vertical_size = geometry->intermediate.frustum.inverse_aspect * slice_width;
			real_argb_color line_color;
			real_point3d slice_points[4];

			line_color.red = line_color.green = line_color.blue = PIN(fade, 0.0f, 1.0f);
			line_color.alpha = 1.0f;

			for (point_index = 0; point_index < 4; point_index++)
			{
				long const corners[4] = { 0, 1, 3, 2 };

				point_from_line3d(&state->position, &forward, depth, &slice_points[point_index]);
				/* an original bug: the width goes along basis_right and the height along up, not the other way around */
				point_from_line3d(&slice_points[point_index], &state->up, (0.5f * ((corners[point_index] & 1) ? 1.0f : -1.0f) * slice_width), &slice_points[point_index]);
				point_from_line3d(&slice_points[point_index], &geometry->intermediate.basis_right, (0.5f * ((corners[point_index] & 2) ? 1.0f : -1.0f) * vertical_size), &slice_points[point_index]);
			}

			OLD_render_debug_polygon_edges(slice_points, 4, &line_color);
		}
	}
	else
	{
		real radius = MAX(geometry->spherical.diffuse_radius, geometry->spherical.specular_radius);
		real_rectangle3d bounds;

		bounds.x0 = state->position.x - radius;
		bounds.y0 = state->position.y - radius;
		bounds.z0 = state->position.z - radius;
		bounds.x1 = state->position.x + radius;
		bounds.y1 = state->position.y + radius;
		bounds.z1 = state->position.z + radius;
		OLD_render_debug_box_outline(true, &bounds, global_real_argb_white);
	}
}

void rasterizer_lights_begin(void)
{
}

void rasterizer_lights_end(void)
{
}

void rasterizer_light_begin(long light_index, light_state const *state, light_definition const *light_definition, light_geometry const *geometry, real shadow_extrusion)
{
	point_light const *light = light_index == NONE ? NULL : DATUM_GET(light_data, light_index, point_light const);

	match_assert(THIS_FILE, 439, !global_rasterizer_state.light.valid);

	global_rasterizer_state.light.valid = true;
	global_rasterizer_state.light.definition = light_definition;
	global_rasterizer_state.light.attached_object_index = light != NULL && light->object_attachment_index != NONE ? light->object_index : NONE;
	global_rasterizer_state.light.diffuse_color = state->diffuse_color;
	global_rasterizer_state.light.specular_color = state->specular_color;
	global_rasterizer_state.light.brightness = state->brightness;
	global_rasterizer_state.light.bloom = rasterizer_debug_options.pad3_scale + state->bloom - 1.0f;
	global_rasterizer_state.light.type = geometry->geometry_type;
	global_rasterizer_state.light.debug_name = light == NULL ? "fake light" : tag_name_strip_path(tag_get_name(light->definition_index));

	match_assert(THIS_FILE, 457, light_geometry_is_valid(global_rasterizer_state.light.debug_name, light_definition, geometry));

	if (light != NULL)
	{
		global_rasterizer_state.light.shadow_fade = state->shadow_fade;
		global_rasterizer_state.light.illumination_fade = state->illumination_fade;
		global_rasterizer_state.light.diffuse_color.red = global_rasterizer_state.light.diffuse_color.red * global_rasterizer_state.light.illumination_fade;
		global_rasterizer_state.light.diffuse_color.green = global_rasterizer_state.light.diffuse_color.green * global_rasterizer_state.light.illumination_fade;
		global_rasterizer_state.light.diffuse_color.blue = global_rasterizer_state.light.diffuse_color.blue * global_rasterizer_state.light.illumination_fade;
		global_rasterizer_state.light.specular_color.red = global_rasterizer_state.light.specular_color.red * global_rasterizer_state.light.illumination_fade;
		global_rasterizer_state.light.specular_color.green = global_rasterizer_state.light.specular_color.green * global_rasterizer_state.light.illumination_fade;
		global_rasterizer_state.light.specular_color.blue = global_rasterizer_state.light.specular_color.blue * global_rasterizer_state.light.illumination_fade;
	}
	else
	{
		global_rasterizer_state.light.shadow_fade = 1.0f;
		global_rasterizer_state.light.illumination_fade = 1.0f;
	}

	rasterizer_build_light_constants(state, light_definition, geometry,
		&global_rasterizer_state.light.diffuse_color,
		&global_rasterizer_state.light.specular_color,
		shadow_extrusion,
		global_rasterizer_state.light.brightness,
		&global_rasterizer_state.light.overbrighten_scale,
		&global_rasterizer_state.light.constants);

	if (light != NULL)
	{
		rectangle2d const *screen_bounds = &rasterizer_globals.screen_bounds;
		real_rectangle2d const *frustum_bounds = &render_visibility.projection.volume.frustum_bounds;
		real_rectangle3d bounds;
		bool projected = visibility_project_sphere(&render_visibility.projection, &light->bounding_center, light->bounding_radius, &bounds);

		if (projected &&
			bounds.x0 <= frustum_bounds->x1 &&
			bounds.x1 >= frustum_bounds->x0 &&
			bounds.y0 <= frustum_bounds->y1 &&
			bounds.y1 >= frustum_bounds->y0)
		{
			real y0 = bounds.y0;

			bounds.x0 = PIN(bounds.x0, frustum_bounds->x0, frustum_bounds->x1);
			bounds.x1 = PIN(bounds.x1, frustum_bounds->x0, frustum_bounds->x1);
			bounds.y0 = PIN(-bounds.y1, frustum_bounds->y0, frustum_bounds->y1);
			bounds.y1 = PIN(-y0, frustum_bounds->y0, frustum_bounds->y1);
			bounds.x0 = screen_bounds->x0 + (screen_bounds->x1 - screen_bounds->x0) * (bounds.x0 - frustum_bounds->x0) / (frustum_bounds->x1 - frustum_bounds->x0);
			bounds.x1 = screen_bounds->x0 + (screen_bounds->x1 - screen_bounds->x0) * (bounds.x1 - frustum_bounds->x0) / (frustum_bounds->x1 - frustum_bounds->x0);
			bounds.y0 = screen_bounds->y0 + (screen_bounds->y1 - screen_bounds->y0) * (bounds.y0 - frustum_bounds->y0) / (frustum_bounds->y1 - frustum_bounds->y0);
			bounds.y1 = screen_bounds->y0 + (screen_bounds->y1 - screen_bounds->y0) * (bounds.y1 - frustum_bounds->y0) / (frustum_bounds->y1 - frustum_bounds->y0);
			global_rasterizer_state.light.projected_bounds = bounds;
		}
		else
		{
			global_rasterizer_state.light.projected_bounds.x0 = screen_bounds->x0;
			global_rasterizer_state.light.projected_bounds.x1 = screen_bounds->x1;
			global_rasterizer_state.light.projected_bounds.y0 = screen_bounds->y0;
			global_rasterizer_state.light.projected_bounds.y1 = screen_bounds->y1;
			global_rasterizer_state.light.projected_bounds.z0 = -render_visibility.projection.far_distance;
			global_rasterizer_state.light.projected_bounds.z1 = -render_visibility.projection.near_distance;
		}
	}
	else
	{
		rectangle2d const *screen_bounds = &rasterizer_globals.screen_bounds;

		global_rasterizer_state.light.projected_bounds.x0 = screen_bounds->x0;
		global_rasterizer_state.light.projected_bounds.x1 = screen_bounds->x1;
		global_rasterizer_state.light.projected_bounds.y0 = screen_bounds->y0;
		global_rasterizer_state.light.projected_bounds.y1 = screen_bounds->y1;
		global_rasterizer_state.light.projected_bounds.z0 = -render_visibility.projection.far_distance;
		global_rasterizer_state.light.projected_bounds.z1 = -render_visibility.projection.near_distance;
	}

	match_assert(THIS_FILE, 555, global_rasterizer_state.light.projected_bounds.x1>=global_rasterizer_state.light.projected_bounds.x0);
	match_assert(THIS_FILE, 556, global_rasterizer_state.light.projected_bounds.y1>=global_rasterizer_state.light.projected_bounds.y0);
	match_assert(THIS_FILE, 557, global_rasterizer_state.light.projected_bounds.z1>=global_rasterizer_state.light.projected_bounds.z0);

	if (light == NULL)
	{
		global_rasterizer_state.light.bounding_sphere_valid = false;
	}
	else
	{
		global_rasterizer_state.light.bounding_sphere_valid = true;
		global_rasterizer_state.light.bounding_center = light->bounding_center;
		global_rasterizer_state.light.bounding_radius = light->bounding_radius;

		if (stencilshadow_control.debug && stencilshadow_control.debug_lights)
		{
			bitmap_data const *gel_bitmap = NULL;
			real gel_aspect_ratio = 1.0f;

			if (light_definition->gel.map.index != NONE)
			{
				gel_bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(light_definition->gel.map.index)->bitmaps, 0, bitmap_data);
				gel_aspect_ratio = (real)gel_bitmap->width / (real)gel_bitmap->height;
			}

			rasterizer_light_debug(light, state, light_definition, geometry, &global_rasterizer_state.light.constants, gel_bitmap, gel_aspect_ratio);
		}
	}

	rasterizer_light_submit();
}

void rasterizer_light_end(void)
{
	match_assert(THIS_FILE, 598, global_rasterizer_state.light.valid);

	global_rasterizer_state.light.valid = false;
}
