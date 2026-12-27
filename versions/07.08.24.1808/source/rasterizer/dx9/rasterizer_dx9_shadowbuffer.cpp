/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shadowbuffer.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_primitive.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_shadowbuffer.cpp"

enum
{
	VSH_CONSTANTS__SHADOWBUFFER_START_INDEX = 40
};

/* ---------- structures */

/* The vertex shader constants of the shadow buffer, in register order. */
struct s_shadowbuffer_vertex_shader_constants
{
	real_vector4d light_depth;
	real_vector4d light_direction;
	real_vector4d target_size;
	real_vector4d depth_offset;
	real_plane3d near_plane;
	real_plane3d far_plane;
	real_vector4d gel_projection_u;
	real_vector4d gel_projection_v;
	real_vector4d viewport_transform;
};

/* ---------- globals */

static s_shadowbuffer_vertex_shader_constants shadowbuffer_constants;

/* ---------- public code */

void multiply_vectors(real_vector4d const *a, real_vector4d const *b, real_vector4d *result)
{
	result->i = a->i * b->i;
	result->j = a->j * b->j;
	result->k = a->k * b->k;
	result->l = a->l * b->l;
}

void rasterizer_shadowbuffer_begin(long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry)
{
	if (stencilshadow_control.shadow_mode == _shadow_mode_shadow_buffer)
	{
		light_datum *light = NULL;

		if (light_index != NONE)
		{
			light = DATUM_GET(light_data, light_index, light_datum);
		}

		light_intermediate_frustum_geometry const *intermediate_frustum = NULL;
		real near_distance;
		real light_range;
		real depth_scale;
		real desired_resolution = 0.0f;
		real sqrt_height_scale;
		real far_width;
		long resolution_x;
		long resolution_y;
		long shadow_buffer_importance = 0;
		real shadow_buffer_offset_bias = 0.0f;

		match_assert(THIS_FILE, 86, geometry->intermediate.valid);
		match_assert(THIS_FILE, 87, !light_type_is_spherical(geometry->geometry_type));
		match_vassert(THIS_FILE, 88, geometry->frustum.height_scale > 0.0f, "light frustum must have > 0 height scale for frustum");

		sqrt_height_scale = sqrt(geometry->frustum.height_scale);

		intermediate_frustum = &geometry->intermediate.frustum;
		match_assert(THIS_FILE, 93, intermediate_frustum);

		switch (definition->falloff.falloff_geometry)
		{
		case _light_falloff_geometry_directional:
			light_range = intermediate_frustum->cutoff_distance;
			near_distance = geometry->intermediate.origin_offset;
			break;
		case _light_falloff_geometry_spherical:
			light_range = intermediate_frustum->cutoff_distance;
			near_distance = 0.0f;
			break;
		default:
			match_unreachable(THIS_FILE, 114);
		}

		depth_scale = light_range != 0.0f ? (1.0f / light_range) : k_real_min;

		shadowbuffer_constants.light_depth.i = depth_scale * state->forward.i;
		shadowbuffer_constants.light_depth.j = depth_scale * state->forward.j;
		shadowbuffer_constants.light_depth.k = depth_scale * state->forward.k;
		shadowbuffer_constants.light_depth.l = -depth_scale * near_distance;
		shadowbuffer_constants.light_direction.i = -state->forward.i;
		shadowbuffer_constants.light_direction.j = -state->forward.j;
		shadowbuffer_constants.light_direction.k = -state->forward.k;
		shadowbuffer_constants.light_direction.l = 0.0f;

		if (c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_shadow_casting)->layer_is_empty(_render_layer_shadow_buffer_generate))
		{
			shadow_buffer_importance = 2;
		}
		else if (global_rasterizer_state.light.shadow_tap_fade > 0.0f && definition->geometry.shadow_tap_bias == _light_shadow_tap_bias_3_tap)
		{
			shadow_buffer_importance = 1;
		}
		else
		{
			shadow_buffer_importance = 0;
		}

		far_width = geometry->frustum.near_width;

		if (geometry->frustum.field_of_view > 0.0f)
		{
			far_width += 2.0f * tangent(geometry->frustum.field_of_view * 0.5f) * light_range;
		}

		rasterizer_target_get_resolution(_rasterizer_target_shadow_buffer, &resolution_x, &resolution_y);

		if (light && rasterizer_debug_options.shadow_buffer_debug)
		{
			char output[256];

			render_debug_string_at_point(&light->lod_sphere_center,
				csnzprintf(output, sizeof(output), "desired: %d - actual:%d,%d, imp: %d", real_to_long_floor(desired_resolution), resolution_x, resolution_y, shadow_buffer_importance),
				global_real_argb_grey);
		}

		global_rasterizer_state.light.importance = (byte)shadow_buffer_importance;

		rasterizer_submit_texture(0, NULL);
		rasterizer_submit_texture(1, NULL);
		rasterizer_submit_texture(2, NULL);
		rasterizer_submit_texture(3, NULL);

		set_real_vector4d(&shadowbuffer_constants.target_size, (real)resolution_x, (real)resolution_y, 16777215.0f, 1.0f);
		set_real_vector4d(&shadowbuffer_constants.viewport_transform, 1.0f, 1.0f, 0.0f, 0.0f);

		if (shadow_buffer_importance > 0)
		{
			shadow_buffer_offset_bias = rasterizer_debug_options.shadow_buffer_blur;
		}

		shadowbuffer_constants.depth_offset.i = (0.5f + shadow_buffer_offset_bias) / g_shadow_buffer_resolution;
		shadowbuffer_constants.depth_offset.j = (0.5f - shadow_buffer_offset_bias) / g_shadow_buffer_resolution;
		shadowbuffer_constants.depth_offset.l = 0.0f;

		{
			real_point3d position;
			real_vector3d vector;
			real inverse_falloff;

			point_from_line3d(&state->position, &state->forward, 0.01f, &position);
			negate_vector3d(&state->forward, &vector);
			plane3d_from_point_and_normal(&shadowbuffer_constants.near_plane, &position, &vector);
			scale_vector3d(&shadowbuffer_constants.near_plane.n, 100.0f, &shadowbuffer_constants.near_plane.n);
			shadowbuffer_constants.near_plane.d = shadowbuffer_constants.near_plane.d * -100.0f;

			inverse_falloff = definition->geometry.frustum.cutoff_distance > definition->geometry.frustum.falloff_distance ? 1.0f / (definition->geometry.frustum.cutoff_distance - definition->geometry.frustum.falloff_distance) : 1000.0f;

			point_from_line3d(&state->position, &state->forward, (definition->geometry.frustum.falloff_distance), &position);
			vector = state->forward;
			plane3d_from_point_and_normal(&shadowbuffer_constants.far_plane, &position, &vector);
			scale_vector3d(&shadowbuffer_constants.far_plane.n, inverse_falloff, &shadowbuffer_constants.far_plane.n);
			shadowbuffer_constants.far_plane.d *= -inverse_falloff;
		}

		shadowbuffer_constants.gel_projection_u = global_rasterizer_state.light.shadow_buffer_xform_x;
		shadowbuffer_constants.gel_projection_v = global_rasterizer_state.light.shadow_buffer_xform_y;

		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__SHADOWBUFFER_START_INDEX, &shadowbuffer_constants, sizeof(shadowbuffer_constants) / sizeof(real_vector4d), true);
	}
}

void rasterizer_shadow_buffer_set_cinematic_shadow_projection(real_rectangle3d const *projected_bounds, real_rectangle2d const *frame_bounds)
{
	real_rectangle2d bounds;

	bounds.x0 = 1.0f - (projected_bounds->x0 - frame_bounds->x0) / (frame_bounds->x1 - frame_bounds->x0);
	bounds.x1 = 1.0f - (projected_bounds->x1 - frame_bounds->x0) / (frame_bounds->x1 - frame_bounds->x0);
	bounds.y0 = (projected_bounds->y0 - frame_bounds->y0) / (frame_bounds->y1 - frame_bounds->y0);
	bounds.y1 = (projected_bounds->y1 - frame_bounds->y0) / (frame_bounds->y1 - frame_bounds->y0);

	global_render_light_set_flag(_global_render_light_shadow_3_tap_bit, true);
	global_render_light_set_flag(_global_render_light_is_cinematic_shadow_bit, true);
	global_render_light_set_flag(_global_render_light_is_self_shadowing_bit, true);

	real scale_x = 1.0f / (bounds.x1 - bounds.x0);
	real scale_y = 1.0f / (bounds.y1 - bounds.y0);
	real shadow_buffer_offset_bias = rasterizer_debug_options.shadow_buffer_blur;

	shadowbuffer_constants.depth_offset.i = (0.5f + shadow_buffer_offset_bias) / g_shadow_buffer_resolution;
	shadowbuffer_constants.depth_offset.j = (0.5f - shadow_buffer_offset_bias) / g_shadow_buffer_resolution;
	shadowbuffer_constants.depth_offset.l = 0.0f;

	set_real_vector4d(&shadowbuffer_constants.target_size, (real)g_shadow_buffer_resolution, (real)g_shadow_buffer_resolution, 16777215.0f, 1.0f);
	set_real_vector4d(&shadowbuffer_constants.viewport_transform, -scale_x, scale_y, 1.0f + bounds.x0 * scale_x, -bounds.y0 * scale_y);
	rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__SHADOWBUFFER_START_INDEX, &shadowbuffer_constants, sizeof(shadowbuffer_constants) / sizeof(real_vector4d), true);
}

void rasterizer_shadowbuffer_generation_begin(void)
{
}

void rasterizer_shadowbuffer_generation_end(void)
{
}

void rasterizer_shadowbuffer_application_begin(void)
{
}

void rasterizer_shadowbuffer_application_end(void)
{
}
