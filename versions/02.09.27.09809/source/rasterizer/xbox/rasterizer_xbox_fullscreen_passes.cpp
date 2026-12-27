#ifdef _XBOX

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_texture_camera.h"
#include "shaders/shader_definitions.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_fullscreen_passes.cpp"

enum
{
	k_fullscreen_quad_vertex_count = 4,
	k_fullscreen_quad_maximum_stages = 4,
	k_fullscreen_quad_highest_vertex_register = 15,
	k_fullscreen_quad_strip_vertices_per_column = 2,
	k_zoom_tessellation_columns = 10,
	k_zoom_tessellation_rows = 15
};

/* The w of a position is computed rather than fixed at one. */
#define FULLSCREEN_QUAD_POSITION_UNIT_W false

/* ---------- structures */

struct s_fullscreen_quad_draw_parameters
{
	real z;
	real texel_offset;
	real_point2d texture_offset[k_fullscreen_quad_maximum_stages];
	real_vector2d texture_scale[k_fullscreen_quad_maximum_stages];
	real zoom_amounts[k_fullscreen_quad_maximum_stages];
	real zoom_inner_radius;
	real zoom_outer_radius;
	real position_scale;
	long stage_count;
};

/* ---------- prototypes */

static bool rasterizer_default_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
void rasterizer_fullscreen_quad_draw_tessellated(real_rectangle2d const *bounds, fullscreen_quad_callback begin_callback, fullscreen_quad_get_register_callback get_register_callback, fullscreen_quad_callback end_callback, long x_divisions, long y_divisions, void *callback_data);
static bool rasterizer_default_get_register2(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
void rasterizer_fullscreen_quad_display_alpha_channel(long source_rasterizer_target, long destination_rasterizer_target);

/* ---------- globals */

/* ---------- code */

void rasterizer_fullscreen_quad_draw(
	real_rectangle2d const *bounds,
	fullscreen_quad_callback begin_callback,
	fullscreen_quad_get_register_callback get_register_callback,
	fullscreen_quad_callback end_callback,
	void *callback_data)
{
	bool draw = true;
	real_rectangle2d default_bounds;
	long vertex_index;

	rasterizer_shader_submit_initialize();

	if (!bounds)
	{
		if (global_rasterizer_state.rasterizer_target == render_texture_camera_get_target() && global_window_parameters.is_texture_camera)
		{
			set_real_rectangle2d(&default_bounds, 0.0f, 640.0f, 0.0f, 480.0f);
		}
		else
		{
			set_real_rectangle2d(&default_bounds,
				global_window_parameters.camera.viewport_bounds.x0,
				global_window_parameters.camera.viewport_bounds.x1,
				global_window_parameters.camera.viewport_bounds.y0,
				global_window_parameters.camera.viewport_bounds.y1);
		}
		bounds = &default_bounds;
	}

	if (!get_register_callback)
	{
		get_register_callback = rasterizer_default_get_register;
	}

	if (begin_callback)
	{
		draw = begin_callback(callback_data);
	}

	if (draw)
	{
		real_point2d locations[k_fullscreen_quad_vertex_count] =
		{
			{ 0.0f, 0.0f },
			{ 0.0f, 1.0f },
			{ 1.0f, 1.0f },
			{ 1.0f, 0.0f }
		};

		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_texture_stage_state(3, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_synchronize_textures();
		rasterizer_submit_stream_and_declaration_flush();

		D3DDevice::Begin(D3DPT_TRIANGLEFAN);
		for (vertex_index = 0; vertex_index < k_fullscreen_quad_vertex_count; vertex_index++)
		{
			for (long register_index = k_fullscreen_quad_highest_vertex_register; register_index >= 0; register_index--)
			{
				real_vector4d value = { 0.0f, 0.0f, 0.0f, 1.0f };

				if (get_register_callback(register_index, bounds, &locations[vertex_index], &value, callback_data))
				{
					D3DDevice::SetVertexData4f(register_index == 0 ? D3DVSDE_VERTEX : register_index, value.i, value.j, value.k, value.l);
				}
			}
		}
		D3DDevice::End();
	}

	if (end_callback)
	{
		end_callback(callback_data);
	}
}

static bool rasterizer_default_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	default:
		return false;
	}

	return true;
}

void rasterizer_fullscreen_quad_draw_tessellated(
	real_rectangle2d const *bounds,
	fullscreen_quad_callback begin_callback,
	fullscreen_quad_get_register_callback get_register_callback,
	fullscreen_quad_callback end_callback,
	long x_divisions,
	long y_divisions,
	void *callback_data)
{
	bool draw = true;
	real_rectangle2d default_bounds;

	rasterizer_shader_submit_initialize();

	if (!bounds)
	{
		set_real_rectangle2d(&default_bounds,
			global_window_parameters.camera.viewport_bounds.x0,
			global_window_parameters.camera.viewport_bounds.x1,
			global_window_parameters.camera.viewport_bounds.y0,
			global_window_parameters.camera.viewport_bounds.y1);
		bounds = &default_bounds;
	}

	if (!get_register_callback)
	{
		get_register_callback = rasterizer_default_get_register;
	}

	if (begin_callback)
	{
		draw = begin_callback(callback_data);
	}

	if (draw)
	{
		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_texture_stage_state(2, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_texture_stage_state(3, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_synchronize_textures();
		rasterizer_submit_stream_and_declaration_flush();

		for (long row = 0; row < y_divisions; row++)
		{
			D3DDevice::Begin(D3DPT_TRIANGLESTRIP);
			for (long column = 0; column <= x_divisions; column++)
			{
				for (long dx = 0, dy = 0; dy < k_fullscreen_quad_strip_vertices_per_column; dy++)
				{
					for (long register_index = k_fullscreen_quad_highest_vertex_register; register_index >= 0; register_index--)
					{
						real_vector4d value = { 0.0f, 0.0f, 0.0f, 1.0f };
						real_point2d point;

						point.x = (real)(column + dx) / (real)x_divisions;
						point.y = (real)(row + dy) / (real)y_divisions;
						if (get_register_callback(register_index, bounds, &point, &value, callback_data))
						{
							D3DDevice::SetVertexData4f(register_index == 0 ? D3DVSDE_VERTEX : register_index, value.i, value.j, value.k, value.l);
						}
					}
				}
			}
			D3DDevice::End();
		}
	}

	if (end_callback)
	{
		end_callback(callback_data);
	}
}

void rasterizer_fullscreen_quad_draw2(
	long rasterizer_target,
	long framebuffer_blend_function,
	long color_write_enable,
	bool z_enable,
	bool z_write_enable,
	real z,
	real texel_offset,
	real position_scale,
	long stage_count,
	bool target_bounds,
	bool render_viewport_textures)
{
	long target_resolution_x = 0;
	long target_resolution_y = 0;
	real one_over_target_resolution_x = 0.0f;
	real one_over_target_resolution_y = 0.0f;
	real_rectangle2d bounds;
	s_fullscreen_quad_draw_parameters data;
	long stage_index;

	match_assert(THIS_FILE, 321, stage_count>=0 && stage_count<=4);

	if (rasterizer_target != NONE)
	{
		rasterizer_target_get_resolution(rasterizer_target, &target_resolution_x, &target_resolution_y);
	}
	else
	{
		rasterizer_target_get_resolution(global_rasterizer_state.rasterizer_target, &target_resolution_x, &target_resolution_y);
	}

	if (target_bounds)
	{
		set_real_rectangle2d(&bounds, 0.0f, (real)target_resolution_x, 0.0f, (real)target_resolution_y);
	}
	else
	{
		bounds.x0 = render.camera.viewport_bounds.x0;
		bounds.y0 = render.camera.viewport_bounds.y0;
		bounds.x1 = render.camera.viewport_bounds.x1;
		bounds.y1 = render.camera.viewport_bounds.y1;
	}

	match_assert(THIS_FILE, 344, target_resolution_x>0);
	match_assert(THIS_FILE, 345, target_resolution_y>0);

	one_over_target_resolution_x = 1.0f / target_resolution_x;
	one_over_target_resolution_y = 1.0f / target_resolution_y;

	data.z = ABS(z);
	data.texel_offset = texel_offset;
	for (stage_index = 0; stage_index < stage_count; stage_index++)
	{
		long texture_width = 0;
		long texture_height = 0;

		if (render_viewport_textures)
		{
			texture_width = render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0;
			texture_height = render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0;
			data.texture_offset[stage_index].x = render.camera.viewport_bounds.x0;
			data.texture_offset[stage_index].y = render.camera.viewport_bounds.y0;
		}
		else
		{
			rasterizer_get_texture_resolution(stage_index, &texture_width, &texture_height);
			data.texture_offset[stage_index].x = 0.0f;
			data.texture_offset[stage_index].y = 0.0f;
		}
		data.texture_scale[stage_index].i = texture_width * one_over_target_resolution_x;
		data.texture_scale[stage_index].j = texture_height * one_over_target_resolution_y;
		data.zoom_amounts[stage_index] = 0.0f;
	}
	data.zoom_inner_radius = 0.0f;
	data.zoom_outer_radius = 0.0f;
	data.position_scale = position_scale;
	data.stage_count = stage_count;

	if (rasterizer_target != NONE)
	{
		rasterizer_set_target((short)rasterizer_target, 0, z_enable);
	}

	if (framebuffer_blend_function != NONE)
	{
		rasterizer_set_framebuffer_blend_function((short)framebuffer_blend_function);
	}

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, color_write_enable);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, z_enable ? D3DZB_USEW : D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	if (z_enable)
	{
		rasterizer_submit_renderstate(D3DRS_ZFUNC, z < 0.0f ? D3DCMP_GREATER : D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, z_write_enable);
	}

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_fullscreen_quad_draw(&bounds, NULL, rasterizer_default_get_register2, NULL, &data);
}

static bool rasterizer_default_get_register2(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	s_fullscreen_quad_draw_parameters *draw_parameters = (s_fullscreen_quad_draw_parameters *)data;
	long stage_index = register_index - 1;
	real center_x = (bounds->x0 + bounds->x1) * 0.5f;
	real center_y = (bounds->y0 + bounds->y1) * 0.5f;

	/* Somewhere to put a breakpoint. */
	if (register_index <= _fullscreen_quad_texture0_register)
	{
		long breakpoint = 0;
		breakpoint++;
	}

	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, draw_parameters->z, output);
		output->i *= draw_parameters->position_scale;
		output->j *= draw_parameters->position_scale;
		break;
	case _fullscreen_quad_texture0_register:
	case _fullscreen_quad_texture1_register:
	case _fullscreen_quad_texture2_register:
	case _fullscreen_quad_texture3_register:
		if (stage_index >= draw_parameters->stage_count)
		{
			return false;
		}

		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		if (draw_parameters->zoom_amounts[stage_index] != 0.0f)
		{
			real zoom = draw_parameters->zoom_amounts[stage_index];

			if (draw_parameters->zoom_inner_radius != draw_parameters->zoom_outer_radius)
			{
				real distance = square_root(PIN(SQR(2.0f * location->x - 1.0f) + SQR(2.0f * location->y - 1.0f), 0.0f, 1.0f));

				zoom *= PIN((distance - draw_parameters->zoom_inner_radius) / (draw_parameters->zoom_outer_radius - draw_parameters->zoom_inner_radius), 0.0f, 1.0f);
			}
			output->i = ((1.0f - zoom) * output->i + (center_x * zoom) + (draw_parameters->texel_offset * ((stage_index & 1) == 0 ? -0.5f : 0.5f))) * draw_parameters->texture_scale[stage_index].i;
			output->j = (((1.0f - zoom) * output->j) + center_y * zoom + (draw_parameters->texel_offset * ((stage_index >> 1) == 0 ? -0.5f : 0.5f))) * draw_parameters->texture_scale[stage_index].j;
		}
		else
		{
			output->i = (draw_parameters->texel_offset * ((stage_index & 1) == 0 ? -0.5f : 0.5f) + output->i) * draw_parameters->texture_scale[stage_index].i;
			output->j = (draw_parameters->texel_offset * ((stage_index >> 1) == 0 ? -0.5f : 0.5f) + output->j) * draw_parameters->texture_scale[stage_index].j;
		}
		output->i += draw_parameters->texture_offset[stage_index].x;
		output->j += draw_parameters->texture_offset[stage_index].y;
		break;
	case _fullscreen_quad_untransformed_texture_register:
		output->i = location->x;
		output->j = location->y;
		break;
	default:
		return false;
	}

	return true;
}

void rasterizer_fullscreen_quad_draw2_with_zoom(
	long rasterizer_target,
	long framebuffer_blend_function,
	long color_write_enable,
	bool z_enable,
	bool z_write_enable,
	real z,
	real zoom_amounts[],
	real zoom_inner_radius,
	real zoom_outer_radius,
	bool target_bounds,
	fullscreen_quad_get_register_callback get_register_callback)
{
	long target_resolution_x = 0;
	long target_resolution_y = 0;
	real one_over_target_resolution_x = 0.0f;
	real one_over_target_resolution_y = 0.0f;
	real_rectangle2d bounds;
	s_fullscreen_quad_draw_parameters data;
	long stage_index;

	if (rasterizer_target != NONE)
	{
		rasterizer_target_get_resolution(rasterizer_target, &target_resolution_x, &target_resolution_y);
	}
	else
	{
		rasterizer_target_get_resolution(global_rasterizer_state.rasterizer_target, &target_resolution_x, &target_resolution_y);
	}

	if (target_bounds)
	{
		set_real_rectangle2d(&bounds, 0.0f, (real)target_resolution_x, 0.0f, (real)target_resolution_y);
	}
	else
	{
		bounds.x0 = render.camera.viewport_bounds.x0;
		bounds.y0 = render.camera.viewport_bounds.y0;
		bounds.x1 = render.camera.viewport_bounds.x1;
		bounds.y1 = render.camera.viewport_bounds.y1;
	}

	match_assert(THIS_FILE, 452, target_resolution_x>0);
	match_assert(THIS_FILE, 453, target_resolution_y>0);

	one_over_target_resolution_x = 1.0f / target_resolution_x;
	one_over_target_resolution_y = 1.0f / target_resolution_y;

	data.z = ABS(z);
	data.texel_offset = 0.0f;
	for (stage_index = 0; stage_index < k_fullscreen_quad_maximum_stages; stage_index++)
	{
		long texture_width = 0;
		long texture_height = 0;

		rasterizer_get_texture_resolution(stage_index, &texture_width, &texture_height);
		data.texture_offset[stage_index].x = 0.0f;
		data.texture_offset[stage_index].y = 0.0f;
		data.texture_scale[stage_index].i = texture_width * one_over_target_resolution_x;
		data.texture_scale[stage_index].j = texture_height * one_over_target_resolution_y;
		data.zoom_amounts[stage_index] = zoom_amounts[stage_index];
	}
	data.zoom_inner_radius = zoom_inner_radius;
	data.zoom_outer_radius = zoom_outer_radius;
	data.position_scale = 1.0f;
	data.stage_count = k_fullscreen_quad_maximum_stages;

	if (rasterizer_target != NONE)
	{
		rasterizer_set_target((short)rasterizer_target, 0, z_enable);
	}

	if (framebuffer_blend_function != NONE)
	{
		rasterizer_set_framebuffer_blend_function((short)framebuffer_blend_function);
	}

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, color_write_enable);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, z_enable ? D3DZB_USEW : D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	if (z_enable)
	{
		rasterizer_submit_renderstate(D3DRS_ZFUNC, z < 0.0f ? D3DCMP_GREATER : D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, z_write_enable);
	}

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
	rasterizer_fullscreen_quad_draw_tessellated(&bounds, NULL,
		get_register_callback ? get_register_callback : rasterizer_default_get_register2,
		NULL,
		MAX(1, rasterizer_debug_options.tessellation_scale) * k_zoom_tessellation_columns,
		MAX(1, rasterizer_debug_options.tessellation_scale) * k_zoom_tessellation_rows,
		&data);
}

void rasterizer_fullscreen_quad_set_position(real_rectangle2d const *bounds, real_point2d const *location, real z, real_vector4d *output)
{
	match_assert(THIS_FILE, 521, bounds);
	match_assert(THIS_FILE, 522, location);
	match_assert(THIS_FILE, 523, output);

	output->i = (bounds->x1 - bounds->x0) * location->x + bounds->x0;
	output->j = (bounds->y1 - bounds->y0) * location->y + bounds->y0;
	output->k = rasterizer_distance_to_z_value(z, _rasterizer_z_value_z_buffer);
	output->l = FULLSCREEN_QUAD_POSITION_UNIT_W ? 1.0f : rasterizer_distance_to_z_value(z, _rasterizer_z_value_w_buffer);
}

void rasterizer_fullscreen_quad_set_fullscreen_texture(real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output)
{
	match_assert(THIS_FILE, 537, bounds);
	match_assert(THIS_FILE, 538, location);
	match_assert(THIS_FILE, 539, output);

	output->i = (bounds->x1 - bounds->x0) * location->x + bounds->x0;
	output->j = (bounds->y1 - bounds->y0) * location->y + bounds->y0;
	output->k = 0.0f;
	output->l = 1.0f;
}

void rasterizer_fullscreen_quad_copy_rendertarget(long source_rasterizer_target, long destination_rasterizer_target)
{
	rasterizer_set_target((short)destination_rasterizer_target, 0, true);
	rasterizer_set_target_as_texture(0, (short)source_rasterizer_target, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);

	rasterizer_fullscreen_quad_draw2(destination_rasterizer_target, NONE, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, 0.0f, 1.0f, 1, false, false);
}

void rasterizer_fullscreen_quad_display_alpha_channel(long source_rasterizer_target, long destination_rasterizer_target)
{
	rasterizer_set_target((short)destination_rasterizer_target, 0, true);
	rasterizer_set_target_as_texture(0, (short)source_rasterizer_target, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);

	rasterizer_fullscreen_quad_draw(NULL, NULL, NULL, NULL, NULL);
}

void rasterizer_fullscreen_quad_color_blend_with_render_target(long rasterizer_target, unsigned long color, long framebuffer_blend_function, unsigned long blend_color)
{
	rasterizer_set_target((short)rasterizer_target, 0, true);
	rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, blend_color);
	rasterizer_set_framebuffer_blend_function((short)framebuffer_blend_function);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSFinalCombinerConstant0 = color;
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);

	rasterizer_fullscreen_quad_draw(NULL, NULL, NULL, NULL, NULL);
}

void rasterizer_fullscreen_quad_copy_backbuffer_to_target(long rasterizer_target, bool filter)
{
	real filter_texel_offset = 0.5f;
	long stage_count = filter ? 4 : 1;
	long stage_index;

	rasterizer_submit_stipple(1.0f);

	if (rasterizer_target == NONE)
	{
		rasterizer_target = _rasterizer_target_active_camo;
	}

	for (stage_index = 0; stage_index < stage_count; stage_index++)
	{
		rasterizer_set_target_as_texture((short)stage_index, (short)global_rasterizer_state.rasterizer_target, 0);
		rasterizer_set_texture_stage_usage(stage_index, _texture_stage_usage_target_linear);
	}

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	if (filter)
	{
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_T3, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	}
	else
	{
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	}
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_fullscreen_quad_draw2(rasterizer_target, _shader_framebuffer_blend_function_none, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, filter ? filter_texel_offset : 0.0f, 1.0f, stage_count, true, true);
}

#else

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"

/* ---------- code */

void rasterizer_fullscreen_quad_draw(real_rectangle2d const *bounds, fullscreen_quad_callback begin_callback, fullscreen_quad_get_register_callback get_register_callback, fullscreen_quad_callback end_callback, void *data)
{
}

void rasterizer_fullscreen_quad_set_position(real_rectangle2d const *bounds, real_point2d const *location, real z, real_vector4d *output)
{
}

void rasterizer_fullscreen_quad_set_fullscreen_texture(real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output)
{
}

void rasterizer_fullscreen_quad_copy_rendertarget(long source_rasterizer_target, long destination_rasterizer_target)
{
}

void rasterizer_fullscreen_quad_display_alpha_channel(long source_rasterizer_target, long destination_rasterizer_target)
{
}

void rasterizer_fullscreen_quad_color_blend_with_render_target(long rasterizer_target, unsigned long color, long framebuffer_blend_function, unsigned long blend_color)
{
}

#endif // _XBOX
