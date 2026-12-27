#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/lights.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_projections_and_volumes.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_lights.cpp"

enum
{
	_overbrighten_scale_one = 0,
	_overbrighten_scale_two,
	_overbrighten_scale_four
};

/* ---------- prototypes */

void rasterizer_build_light_constants(light_state const *light_state, light_definition const *definition, light_geometry const *geometry, real_rgb_color const *color_diffuse, real_rgb_color const *color_specular, real shadow_extrusion, real brightness, long *overbrighten_scale, rasterizer_light_constants *constants, real_vector4d *shadow_buffer_xform_x, real_vector4d *shadow_buffer_xform_y);

void rasterizer_light_debug(light_datum const *light, light_state const *state, light_definition const *definition, light_geometry const *geometry, rasterizer_light_constants const *constants, bitmap_data const *gel_bitmap, real gel_aspect_ratio);

/* ---------- code */

bool rasterizer_light_visible(long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry)
{
	bool visible = true;

	if (TEST_BIT(definition->flags, _light_only_in_dynamic_environment_map_bit) && global_window_parameters.rasterizer_target != _rasterizer_target_dynamic_environment_map)
	{
		visible = false;
	}

	return visible;
}

void rasterizer_build_light_constants(light_state const *light_state, light_definition const *definition, light_geometry const *geometry, real_rgb_color const *color_diffuse, real_rgb_color const *color_specular, real shadow_extrusion, real brightness, long *overbrighten_scale, rasterizer_light_constants *constants, real_vector4d *shadow_buffer_xform_x, real_vector4d *shadow_buffer_xform_y)
{
	light_intermediate_spherical_geometry const *intermediate_spherical = NULL;
	light_intermediate_frustum_geometry const *intermediate_frustum = NULL;
	real falloff_scale = -1.0f;
	static real const left_wobble_speed = 1.0f;
	static real const up_wobble_speed = 1.0f;
	static real const up_wobble_amplitude = 0.03f;
	static real const up_wobble_offset = 0.0f;
	static real const left_wobble_amplitude = 0.025f;
	static real const left_wobble_offset = 0.0f;

	match_assert(THIS_FILE, 61, definition);
	match_assert(THIS_FILE, 62, light_state);
	match_assert(THIS_FILE, 63, geometry);
	match_assert(THIS_FILE, 64, color_diffuse);
	match_assert(THIS_FILE, 65, color_specular);
	match_assert(THIS_FILE, 66, overbrighten_scale);
	match_assert(THIS_FILE, 67, constants);
	match_assert(THIS_FILE, 68, geometry->intermediate.valid);
	match_assert(THIS_FILE, 69, shadow_buffer_xform_x);
	match_assert(THIS_FILE, 70, shadow_buffer_xform_y);

	if (light_type_is_spherical(geometry->geometry_type))
	{
		intermediate_spherical = &geometry->intermediate.spherical;
	}
	else
	{
		intermediate_frustum = &geometry->intermediate.frustum;
	}

	bool from_camera = TEST_BIT(definition->flags, _light_render_first_person_only_bit) && TEST_BIT(definition->flags, _light_first_person_move_to_camera_bit);
	real_point3d origin = from_camera ? render.camera.position : geometry->intermediate.origin;
	real_vector3d forward = from_camera ? render.camera.forward : light_state->forward;
	real_vector3d skew = from_camera ? render.camera.forward : intermediate_frustum ? intermediate_frustum->skew : light_state->forward;
	real_vector3d up = from_camera ? render.camera.up : light_state->up;
	real_vector3d right;

	if (from_camera)
	{
		real_vector3d left;

		cross_product3d(&up, &forward, &left);
		real left_wobble = sine(left_wobble_speed * 5.6f * render.camera.position.x + render.camera.position.y);
		real up_wobble = (sine(up_wobble_speed * 8.2f * render.camera.position.x) * sine(render.camera.position.x) * cosine(up_wobble_speed * 7.8f * render.camera.position.y) + cosine(up_wobble_speed * 7.75f * render.camera.position.y)) * 0.5f;
		point_from_line3d(&origin, &up, up_wobble * up_wobble_amplitude + up_wobble_offset, &origin);
		point_from_line3d(&origin, &left, left_wobble * left_wobble_amplitude + left_wobble_offset, &origin);
		cross_product3d(&forward, &up, &right);
	}
	else
	{
		right = geometry->intermediate.basis_right;
	}

	switch (definition->falloff.falloff_geometry)
	{
	case _light_falloff_geometry_directional:
		match_assert(THIS_FILE, 136, intermediate_frustum);
		if (intermediate_frustum)
		{
			falloff_scale = -1.0f / (intermediate_frustum->cutoff_distance - intermediate_frustum->falloff_distance);
		}
		break;
	case _light_falloff_geometry_spherical:
	{
		real radius = intermediate_spherical ? intermediate_spherical->maximum_radius : intermediate_frustum->cutoff_distance;
		falloff_scale = -1.0f / radius;
		break;
	}
	default:
		match_unreachable(THIS_FILE, 156);
	}

	if (geometry->geometry_type == _light_type_orthogonal)
	{
		match_vassert(THIS_FILE, 161, false, "orthogonal lights are broken");
	}
	else
	{
		constants->position = origin;
		constants->position_w = 1.0f;
		constants->specular_position = origin;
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
		match_vassert(THIS_FILE, 200, false, "orthogonal lights are broken");
	}
	else
	{
		real_vector3d gel_xform_x;
		real_vector3d gel_xform_y;

		match_assert(THIS_FILE, 232, intermediate_frustum);
		cross_product3d(&skew, &up, &gel_xform_x);
		cross_product3d(&skew, &right, &gel_xform_y);
		point_from_line3d((real_point3d *)&forward, &gel_xform_x, -1.0f / intermediate_frustum->projection.i, (real_point3d *)&gel_xform_x);
		point_from_line3d((real_point3d *)&forward, &gel_xform_y, -1.0f / intermediate_frustum->projection.j, (real_point3d *)&gel_xform_y);
		scale_vector3d(&gel_xform_x, 0.5f * falloff_scale, &constants->gel_x.n);
		scale_vector3d(&gel_xform_y, 0.5f * falloff_scale, &constants->gel_y.n);
		constants->gel_x.d = 0.0f;
		constants->gel_y.d = 0.0f;
	}

	switch (definition->falloff.falloff_geometry)
	{
	case _light_falloff_geometry_directional:
	{
		match_assert(THIS_FILE, 287, intermediate_frustum);
		if (geometry->geometry_type == _light_type_orthogonal)
		{
			match_vassert(THIS_FILE, 291, false, "orthogonal lights are broken");
		}
		else
		{
			real_vector3d const *falloff_forward = from_camera ? &render.camera.forward : &light_state->forward;

			constants->falloff.n.i = falloff_scale * falloff_forward->i;
			constants->falloff.n.j = falloff_scale * falloff_forward->j;
			constants->falloff.n.k = falloff_scale * falloff_forward->k;
			constants->falloff.d = (intermediate_frustum->falloff_distance + geometry->intermediate.origin_offset) * falloff_scale;

			if (TEST_BIT(definition->flags, _light_render_first_person_only_bit))
			{
				constants->cutoff.n = *global_zero_vector3d;
				constants->cutoff.d = 1.0f;
			}
			else
			{
				real cutoff_scale = (1.0f / MAX(1.0f, stencilshadow_control.e3_clip_scale)) * (intermediate_frustum->cutoff_distance - intermediate_frustum->falloff_distance) * 0.5f;

				constants->cutoff.n.i = cutoff_scale * constants->falloff.n.i;
				constants->cutoff.n.j = cutoff_scale * constants->falloff.n.j;
				constants->cutoff.n.k = cutoff_scale * constants->falloff.n.k;
				constants->cutoff.d = cutoff_scale * falloff_scale * (0.0078125f + geometry->intermediate.origin_offset) + 0.5f;
			}
		}
		break;
	}
	case _light_falloff_geometry_spherical:
		constants->falloff.n.i = falloff_scale * forward.i;
		constants->falloff.n.j = falloff_scale * forward.j;
		constants->falloff.n.k = falloff_scale * forward.k;
		constants->falloff.d = 0.5f * falloff_scale;
		constants->cutoff.n = *global_zero_vector3d;
		constants->cutoff.d = 0.0f;
		break;
	default:
		match_unreachable(THIS_FILE, 342);
	}

	*shadow_buffer_xform_x = *(real_vector4d const *)&constants->gel_x;
	*shadow_buffer_xform_y = *(real_vector4d const *)&constants->gel_y;
	point_from_line3d((real_point3d *)&constants->gel_x.n, &constants->falloff.n, (light_state->gel_translation.i), (real_point3d *)&constants->gel_x.n);
	point_from_line3d((real_point3d *)&constants->gel_y.n, &constants->falloff.n, (light_state->gel_translation.j), (real_point3d *)&constants->gel_y.n);

	{
		real_rgb_color diffuse = *color_diffuse;
		real_rgb_color specular = *color_specular;

		diffuse.red *= brightness * stencilshadow_control.light_diffuse * stencilshadow_control.overbright;
		diffuse.green *= brightness * stencilshadow_control.light_diffuse * stencilshadow_control.overbright;
		diffuse.blue *= brightness * stencilshadow_control.light_diffuse * stencilshadow_control.overbright;
		specular.red *= brightness * stencilshadow_control.light_specular * stencilshadow_control.overbright;
		specular.green *= brightness * stencilshadow_control.light_specular * stencilshadow_control.overbright;
		specular.blue *= brightness * stencilshadow_control.light_specular * stencilshadow_control.overbright;

		real diffuse_max = MAX(diffuse.red, MAX(diffuse.green, diffuse.blue));
		real specular_max = MAX(specular.red, MAX(specular.green, specular.blue));
		real maximum = MAX(diffuse_max, specular_max);

		if (maximum > 2.0f)
		{
			constants->diffuse_color.red = PIN(diffuse.red / 4.0f, 0.0f, 1.0f);
			constants->diffuse_color.green = PIN(diffuse.green / 4.0f, 0.0f, 1.0f);
			constants->diffuse_color.blue = PIN(diffuse.blue / 4.0f, 0.0f, 1.0f);
			constants->specular_color.red = PIN(specular.red / 4.0f, 0.0f, 1.0f);
			constants->specular_color.green = PIN(specular.green / 4.0f, 0.0f, 1.0f);
			constants->specular_color.blue = PIN(specular.blue / 4.0f, 0.0f, 1.0f);
			*overbrighten_scale = _overbrighten_scale_four;
		}
		else if (maximum > 1.0f)
		{
			constants->diffuse_color.red = PIN(diffuse.red / 2.0f, 0.0f, 1.0f);
			constants->diffuse_color.green = PIN(diffuse.green / 2.0f, 0.0f, 1.0f);
			constants->diffuse_color.blue = PIN(diffuse.blue / 2.0f, 0.0f, 1.0f);
			constants->specular_color.red = PIN(specular.red / 2.0f, 0.0f, 1.0f);
			constants->specular_color.green = PIN(specular.green / 2.0f, 0.0f, 1.0f);
			constants->specular_color.blue = PIN(specular.blue / 2.0f, 0.0f, 1.0f);
			*overbrighten_scale = _overbrighten_scale_two;
		}
		else
		{
			constants->diffuse_color.red = PIN(diffuse.red, 0.0f, 1.0f);
			constants->diffuse_color.green = PIN(diffuse.green, 0.0f, 1.0f);
			constants->diffuse_color.blue = PIN(diffuse.blue, 0.0f, 1.0f);
			constants->specular_color.red = PIN(specular.red, 0.0f, 1.0f);
			constants->specular_color.green = PIN(specular.green, 0.0f, 1.0f);
			constants->specular_color.blue = PIN(specular.blue, 0.0f, 1.0f);
			*overbrighten_scale = _overbrighten_scale_one;
		}
	}

	if (!light_type_is_spherical(geometry->geometry_type))
	{
		match_assert(THIS_FILE, 425, intermediate_frustum);
	}
}

void rasterizer_light_begin(long light_index, light_state const *state, light_definition const *light_definition, light_geometry const *geometry, real shadow_extrusion, bool cast_shadows, real light_scale)
{
	light_datum const *light = light_index == NONE ? NULL : DATUM_GET(light_data, light_index, light_datum const);
	c_visibility_collection *camera_collection = visibility_collection_get_global_camera_collection();
	s_visibility_region *region = camera_collection->get_region();

	match_assert(THIS_FILE, 583, !global_rasterizer_state.light.valid);

	global_rasterizer_state.light.valid = true;
	global_rasterizer_state.light.definition = light_definition;
	global_rasterizer_state.light.attached_object_index = light == NULL || light->object_attachment_index == NONE ? NONE : light->attached_object_index;
	global_rasterizer_state.light.diffuse_color = state->diffuse_color;
	global_rasterizer_state.light.specular_color = rasterizer_debug_options.force_specular ? global_real_argb_white->rgb : state->specular_color;
	global_rasterizer_state.light.brightness = state->brightness;
	global_rasterizer_state.light.unknownA4 = 0.0f;
	global_rasterizer_state.light.type = geometry->geometry_type;
	global_rasterizer_state.light.debug_name = light == NULL ? "fake light" : tag_name_strip_path(tag_get_name(light->definition_index));

	match_assert(THIS_FILE, 601, light_geometry_is_valid(global_rasterizer_state.light.debug_name, light_definition, geometry));

	if (light != NULL)
	{
		global_rasterizer_state.light.shadow_fade = state->shadow_fade;
		global_rasterizer_state.light.diffuse_scale = state->illumination_fade * light_scale;
		global_rasterizer_state.light.specular_scale = MIN(state->specular_fade, state->illumination_fade);
		global_rasterizer_state.light.shadow_quality_fade = state->shadow_quality_fade;
		global_rasterizer_state.light.shadow_tap_fade = state->shadow_tap_fade;
		global_rasterizer_state.light.diffuse_color.red = global_rasterizer_state.light.diffuse_color.red * global_rasterizer_state.light.diffuse_scale;
		global_rasterizer_state.light.diffuse_color.green = global_rasterizer_state.light.diffuse_color.green * global_rasterizer_state.light.diffuse_scale;
		global_rasterizer_state.light.diffuse_color.blue = global_rasterizer_state.light.diffuse_color.blue * global_rasterizer_state.light.diffuse_scale;
		global_rasterizer_state.light.specular_color.red = global_rasterizer_state.light.specular_color.red * global_rasterizer_state.light.specular_scale;
		global_rasterizer_state.light.specular_color.green = global_rasterizer_state.light.specular_color.green * global_rasterizer_state.light.specular_scale;
		global_rasterizer_state.light.specular_color.blue = global_rasterizer_state.light.specular_color.blue * global_rasterizer_state.light.specular_scale;
	}
	else
	{
		global_rasterizer_state.light.shadow_fade = 1.0f;
		global_rasterizer_state.light.shadow_quality_fade = 1.0f;
		global_rasterizer_state.light.diffuse_scale = 1.0f;
		global_rasterizer_state.light.specular_scale = 1.0f;
		global_rasterizer_state.light.shadow_tap_fade = 0.0f;
	}

	rasterizer_build_light_constants(state, light_definition, geometry,
		&global_rasterizer_state.light.diffuse_color,
		&global_rasterizer_state.light.specular_color,
		shadow_extrusion,
		global_rasterizer_state.light.brightness,
		&global_rasterizer_state.light.overbrighten_scale,
		&global_rasterizer_state.light.constants,
		&global_rasterizer_state.light.shadow_buffer_xform_x,
		&global_rasterizer_state.light.shadow_buffer_xform_y);

	if (light != NULL)
	{
		rectangle2d const *screen_bounds = &rasterizer_globals.screen_bounds;
		real_rectangle2d const *frustum_bounds = &region->projections[0].volume.frustum_bounds;
		real_rectangle3d bounds;
		bool projected = visibility_project_sphere(&region->projections[0], &light->lod_sphere_center, light->lod_sphere_radius, &bounds);

		if (projected &&
			frustum_bounds->x1 != frustum_bounds->x0 &&
			frustum_bounds->y1 != frustum_bounds->y0 &&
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
			global_rasterizer_state.light.projected_bounds.z0 = -region->projections[0].far_distance;
			global_rasterizer_state.light.projected_bounds.z1 = -region->projections[0].near_distance;
		}
	}
	else
	{
		rectangle2d const *screen_bounds = &rasterizer_globals.screen_bounds;

		global_rasterizer_state.light.projected_bounds.x0 = screen_bounds->x0;
		global_rasterizer_state.light.projected_bounds.x1 = screen_bounds->x1;
		global_rasterizer_state.light.projected_bounds.y0 = screen_bounds->y0;
		global_rasterizer_state.light.projected_bounds.y1 = screen_bounds->y1;
		global_rasterizer_state.light.projected_bounds.z0 = -region->projections[0].far_distance;
		global_rasterizer_state.light.projected_bounds.z1 = -region->projections[0].near_distance;
	}

	match_assert(THIS_FILE, 788, global_rasterizer_state.light.projected_bounds.x1>=global_rasterizer_state.light.projected_bounds.x0);
	match_assert(THIS_FILE, 789, global_rasterizer_state.light.projected_bounds.y1>=global_rasterizer_state.light.projected_bounds.y0);
	match_assert(THIS_FILE, 790, global_rasterizer_state.light.projected_bounds.z1>=global_rasterizer_state.light.projected_bounds.z0);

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
				gel_bitmap = TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(light_definition->gel.map.index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((light_definition->gel.map.index))))", THIS_FILE, 814)->bitmaps, 0, bitmap_data);
				gel_aspect_ratio = (real)gel_bitmap->width / (real)gel_bitmap->height;
			}

			rasterizer_light_debug(light, state, light_definition, geometry, &global_rasterizer_state.light.constants, gel_bitmap, gel_aspect_ratio);
		}
	}

	global_rasterizer_state.light.cast_shadows = cast_shadows;
	rasterizer_light_submit();
}
