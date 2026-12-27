/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "main/main_screenshot.h"
#endif
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#include "rasterizer/dx9/rasterizer_dx9_screen_effect.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_texture_camera.h"
#include "shaders/shader_definitions.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_fullscreen_passes.cpp"

enum
{
	k_fullscreen_quad_vertex_count = 4,
	k_fullscreen_quad_maximum_stages = 4,
	k_fullscreen_quad_maximum_texture_stages = 8,
	k_fullscreen_quad_position_size = 4,
	k_fullscreen_quad_texture_size = 3,
	k_fullscreen_quad_color_size = 1,
	k_zoom_tessellation_columns = 10,
	k_zoom_tessellation_rows = 15
};

/* the first of nine vertex shaders, for as many texture stages */
#define FULLSCREEN_QUAD_FIRST_VERTEX_SHADER 24

#define FULLSCREEN_QUAD_POSITION_UNIT_W true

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

void rasterizer_fullscreen_quad_draw_tessellated(real_rectangle2d const *bounds, fullscreen_quad_callback begin_callback, fullscreen_quad_get_register_callback get_register_callback, fullscreen_quad_callback end_callback, long x_divisions, long y_divisions, void *callback_data);
void rasterizer_fullscreen_quad_display_alpha_channel(long source_rasterizer_target, long destination_rasterizer_target);

/* ---------- code */

/* the lines of the assertions show that the callbacks stand here; an inline function comes out behind the first one that uses it */
static inline bool rasterizer_default_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case _fullscreen_quad_texture0_register + 1:
	{
		pixel32 color = NONE;

		output->i = *(real *)&color;
		break;
	}
	default:
		return false;
	}

	return true;
}

static inline bool rasterizer_color_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case _fullscreen_quad_texture0_register + 1:
	{
		pixel32 const *color = (pixel32 const *)data;

		output->i = *(real *)color;
		break;
	}
	default:
		return false;
	}

	return true;
}

static inline bool rasterizer_default_get_register2(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *callback_data)
{
	s_fullscreen_quad_draw_parameters *data = (s_fullscreen_quad_draw_parameters *)callback_data;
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
		rasterizer_fullscreen_quad_set_position(bounds, location, data->z, output);
		output->i *= data->position_scale;
		output->j *= data->position_scale;
		break;
	case _fullscreen_quad_texture0_register:
	case _fullscreen_quad_texture0_register + 1:
	case _fullscreen_quad_texture0_register + 2:
	case _fullscreen_quad_texture0_register + 3:
		if (stage_index >= data->stage_count || stage_index >= NUMBEROF(data->texture_scale))
		{
			return false;
		}

		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		if (data->zoom_amounts[stage_index] != 0.0f)
		{
			real zoom = data->zoom_amounts[stage_index];

			if (data->zoom_inner_radius != data->zoom_outer_radius)
			{
				real distance = square_root(PIN(SQR(2.0f * location->x - 1.0f) + SQR(2.0f * location->y - 1.0f), 0.0f, 1.0f));

				zoom *= PIN((distance - data->zoom_inner_radius) / (data->zoom_outer_radius - data->zoom_inner_radius), 0.0f, 1.0f);
			}
			output->i = ((1.0f - zoom) * output->i + center_x * zoom + data->texel_offset * ((stage_index & 1) == 0 ? -0.5f : 0.5f)) * data->texture_scale[stage_index].i;
			output->j = ((1.0f - zoom) * output->j + center_y * zoom + data->texel_offset * ((stage_index >> 1) == 0 ? -0.5f : 0.5f)) * data->texture_scale[stage_index].j;
		}
		else
		{
			match_vassert(THIS_FILE, 133, stage_index >= 0 && stage_index < NUMBEROF(data->texture_scale), "stage_index >= 0 && stage_index < _countof(data->texture_scale)");

			output->i = (data->texel_offset * ((stage_index & 1) == 0 ? -0.5f : 0.5f) + output->i) * data->texture_scale[stage_index].i;
			output->j = (data->texel_offset * ((stage_index >> 1) == 0 ? -0.5f : 0.5f) + output->j) * data->texture_scale[stage_index].j;
		}

		match_vassert(THIS_FILE, 138, stage_index >= 0 && stage_index < NUMBEROF(data->texture_offset), "stage_index >= 0 && stage_index < _countof(data->texture_offset)");

		output->i += data->texture_offset[stage_index].x;
		output->j += data->texture_offset[stage_index].y;
		break;
	case _fullscreen_quad_texture0_register + 4:
	{
		pixel32 color = NONE;

		output->i = *(real *)&color;
		break;
	}
	default:
		return false;
	}

	return true;
}

/* its name is ours, and it lies behind the last function of the file */
inline bool rasterizer_use_back_buffer_copy(void)
{
#ifdef TAG_BUILD
	return false;
#else
	return screenshot_in_progress();
#endif
}

void rasterizer_fullscreen_quad_draw(
	real_rectangle2d const *bounds,
	fullscreen_quad_callback begin_callback,
	fullscreen_quad_get_register_callback get_register_callback,
	fullscreen_quad_callback end_callback,
	void *callback_data,
	short texture_stages,
	bool set_vertex_shader)
{
	bool draw = true;
	real_rectangle2d default_rect;

	rasterizer_shader_submit_reset();

	if (!bounds)
	{
		if (global_rasterizer_state.rasterizer_target == render_texture_camera_get_target() && global_window_parameters.is_texture_camera)
		{
			set_real_rectangle2d(&default_rect, -1.0f, 1.0f, -1.0f, 1.0f);
		}
		else
		{
			set_real_rectangle2d(&default_rect,
				global_window_parameters.camera.viewport_bounds.x0,
				global_window_parameters.camera.viewport_bounds.x1,
				global_window_parameters.camera.viewport_bounds.y0,
				global_window_parameters.camera.viewport_bounds.y1);
		}
		bounds = &default_rect;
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
			{ 1.0f, 0.0f },
			{ 1.0f, 1.0f },
			{ 0.0f, 1.0f }
		};
		real v[k_fullscreen_quad_vertex_count * (k_fullscreen_quad_position_size + k_fullscreen_quad_texture_size * k_fullscreen_quad_maximum_texture_stages + k_fullscreen_quad_color_size)];

		match_assert(THIS_FILE, 223, texture_stages >= 0 && texture_stages < 8);

		if (set_vertex_shader)
		{
			rasterizer_submit_global_vertex_shader(FULLSCREEN_QUAD_FIRST_VERTEX_SHADER + texture_stages);
		}

		long vertex_size = texture_stages * k_fullscreen_quad_texture_size + k_fullscreen_quad_position_size + k_fullscreen_quad_color_size;

		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_interpolators_0 + texture_stages);
		rasterizer_submit_stream_and_declaration_flush();

		for (long vertex_index = 0; vertex_index < k_fullscreen_quad_vertex_count; vertex_index++)
		{
			real *vertex = &v[vertex_index * vertex_size];
			real_vector4d result;

			get_register_callback(_fullscreen_quad_position_register, bounds, &locations[vertex_index], (real_vector4d *)vertex, callback_data);

			for (long texture_index = 0; texture_index < texture_stages; texture_index++)
			{
				get_register_callback(texture_index + _fullscreen_quad_texture0_register, bounds, &locations[vertex_index], &result, callback_data);
				vertex[k_fullscreen_quad_position_size + texture_index * k_fullscreen_quad_texture_size + 0] = result.i;
				vertex[k_fullscreen_quad_position_size + texture_index * k_fullscreen_quad_texture_size + 1] = result.j;
				vertex[k_fullscreen_quad_position_size + texture_index * k_fullscreen_quad_texture_size + 2] = result.k;
			}

			get_register_callback(texture_stages + _fullscreen_quad_texture0_register, bounds, &locations[vertex_index], &result, callback_data);
			vertex[vertex_size - 1] = result.i;
		}

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, v, vertex_size * sizeof(real));
	}

	if (end_callback)
	{
		end_callback(callback_data);
	}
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
	real_rectangle2d default_rect;

	rasterizer_shader_submit_reset();

	if (!bounds)
	{
		set_real_rectangle2d(&default_rect,
			global_window_parameters.camera.viewport_bounds.x0,
			global_window_parameters.camera.viewport_bounds.x1,
			global_window_parameters.camera.viewport_bounds.y0,
			global_window_parameters.camera.viewport_bounds.y1);
		bounds = &default_rect;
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
		rasterizer_submit_stream_and_declaration_flush();

		/* nothing is drawn: this was never finished for Direct3D 9 */
		for (long row = 0; row < y_divisions; row++)
		{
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
	unsigned long const *color,
	long stage_count,
	bool target_bounds)
{
	real_rectangle2d bounds;

	match_assert(THIS_FILE, 377, stage_count>=0 && stage_count<=4);

	if (target_bounds)
	{
		long resolution_x = 0;
		long resolution_y = 0;

		rasterizer_get_texture_resolution(0, &resolution_x, &resolution_y);
		set_real_rectangle2d(&bounds, 0.0f, (real)resolution_x, 0.0f, (real)resolution_y);
	}
	else
	{
		bounds.x0 = render.camera.viewport_bounds.x0;
		bounds.y0 = render.camera.viewport_bounds.y0;
		bounds.x1 = render.camera.viewport_bounds.x1;
		bounds.y1 = render.camera.viewport_bounds.y1;
	}

	if (rasterizer_target != NONE)
	{
		rasterizer_set_target((short)rasterizer_target, 0, z_enable);
	}

	if (framebuffer_blend_function != NONE)
	{
		rasterizer_set_framebuffer_blend_function((short)framebuffer_blend_function);
	}

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, color_write_enable);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, z_enable ? D3DZB_TRUE : D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_CLIPPING, FALSE);
	if (z_enable)
	{
		rasterizer_submit_renderstate(D3DRS_ZFUNC, z < 0.0f ? D3DCMP_GREATER : D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, z_write_enable);
	}

	if (!color)
	{
		rasterizer_fullscreen_quad_draw(&bounds, NULL, rasterizer_default_get_register, NULL, NULL, (short)stage_count, true);
	}
	else
	{
		rasterizer_fullscreen_quad_draw(&bounds, NULL, rasterizer_color_get_register, NULL, (void *)color, (short)stage_count, true);
	}

	rasterizer_submit_renderstate(D3DRS_CLIPPING, TRUE);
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
	s_fullscreen_quad_draw_parameters data;
	long target_resolution_x = 0;
	long target_resolution_y = 0;
	real one_over_target_resolution_x = 0.0f;
	real one_over_target_resolution_y = 0.0f;
	long stage_index;
	real_rectangle2d bounds;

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

	match_assert(THIS_FILE, 470, target_resolution_x>0);
	match_assert(THIS_FILE, 471, target_resolution_y>0);

	one_over_target_resolution_x = 1.0f / target_resolution_x;
	one_over_target_resolution_y = 1.0f / target_resolution_y;

	data.z = ABS(z);
	data.texel_offset = 0.0f;
	for (stage_index = 0; stage_index < k_fullscreen_quad_maximum_stages; stage_index++)
	{
		long resolution_x = 0;
		long resolution_y = 0;

		rasterizer_get_texture_resolution(stage_index, &resolution_x, &resolution_y);
		data.texture_offset[stage_index].x = 0.0f;
		data.texture_offset[stage_index].y = 0.0f;
		data.texture_scale[stage_index].i = resolution_x * one_over_target_resolution_x;
		data.texture_scale[stage_index].j = resolution_y * one_over_target_resolution_y;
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
	rasterizer_submit_renderstate(D3DRS_ZENABLE, z_enable ? D3DZB_TRUE : D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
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
	match_assert(THIS_FILE, 540, bounds);
	match_assert(THIS_FILE, 541, location);
	match_assert(THIS_FILE, 542, output);

	output->i = 2.0f * location->x + -1.0f;
	output->j = -(2.0f * location->y + -1.0f);
	output->k = z != 0.0f ? rasterizer_distance_to_z_value(z, _rasterizer_z_value_z_buffer) : 0.0f;
	output->l = FULLSCREEN_QUAD_POSITION_UNIT_W ? 1.0f : rasterizer_distance_to_z_value(z, _rasterizer_z_value_w_buffer);
}

void rasterizer_fullscreen_quad_set_fullscreen_texture(real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output)
{
	match_assert(THIS_FILE, 560, bounds);
	match_assert(THIS_FILE, 561, location);
	match_assert(THIS_FILE, 562, output);

	real width = bounds->x1 - bounds->x0;
	real height = bounds->y1 - bounds->y0;

	output->i = 0.5f / width + location->x;
	output->j = 0.5f / height + location->y;
	output->k = 0.0f;
	output->l = 1.0f;
}

void rasterizer_fullscreen_quad_copy_rendertarget(long source_rasterizer_target, long destination_rasterizer_target)
{
	global_d3d_device->StretchRect(rasterizer_target_get_d3d_surface(source_rasterizer_target), NULL, rasterizer_target_get_d3d_surface(destination_rasterizer_target), NULL, D3DTEXF_POINT);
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
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_fullscreen_quad_draw(NULL, NULL, NULL, NULL, NULL, 0, true);
}

void rasterizer_fullscreen_quad_color_blend_with_render_target(long rasterizer_target, unsigned long color, long framebuffer_blend_function, unsigned long blend_color)
{
	rasterizer_set_target((short)rasterizer_target, 0, true);
	rasterizer_set_framebuffer_blend_function((short)framebuffer_blend_function);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSFinalCombinerConstant0 = color;
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_fullscreen_quad_draw(NULL, NULL, NULL, NULL, NULL, 0, true);
}

/* the image that is ready goes to the back buffer, with the player's gamma and brightness. The name is ours. */
void rasterizer_fullscreen_quad_copy_target_to_backbuffer(long rasterizer_target)
{
	IDirect3DSurface9 *pBackBuffer = NULL;

	if (global_window_parameters.is_texture_camera && !g_render_texture_camera_view)
	{
		long texture_camera_target = render_texture_camera_get_target();

		if (texture_camera_target != NONE)
		{
			global_d3d_device->StretchRect(rasterizer_get_target_surface((short)rasterizer_target, 0), NULL, rasterizer_get_target_surface((short)texture_camera_target, 0), NULL, D3DTEXF_POINT);
		}

		return;
	}
	else if (rasterizer_use_back_buffer_copy())
	{
		pBackBuffer = global_d3d_surface_screenshot;
		pBackBuffer->AddRef();
	}
	else
	{
		global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer);
	}

	if (rasterizer_globals.unknownC4 != 0.0f || rasterizer_globals.unknownC0 != 1.0f)
	{
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		if (!g_rasterizer_stencil_in_use)
		{
			rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		}
		rasterizer_set_framebuffer_blend_function(_shader_framebuffer_blend_function_none);
		rasterizer_submit_render_target(pBackBuffer, (void const *)NONE, true);
		rasterizer_set_target_as_texture(0, (short)rasterizer_target, 0);
		rasterizer_submit_pixel_shader_constants(0, &rasterizer_globals.unknownC0, 1, true);
		rasterizer_screen_effect_set_pixel_shader(_shader_screen_effect3);
		rasterizer_fullscreen_quad_draw(NULL, NULL, NULL, NULL, NULL, 1, true);
	}
	else
	{
		global_d3d_device->StretchRect(rasterizer_get_target_surface((short)rasterizer_target, 0), NULL, pBackBuffer, NULL, D3DTEXF_NONE);
	}

	if (pBackBuffer)
	{
		pBackBuffer->Release();
		pBackBuffer = NULL;
	}
}

/* copies the middle of the image, in the given share of the window, to the target of the sun's glow: what is seen in a scope. The name is ours. */
void rasterizer_fullscreen_quad_copy_center_to_sun_glow(real_vector2d const *size)
{
	RECT bounds;
#ifdef TAG_BUILD
	real center_x;
	real center_y;
#else
	real_point2d center;
#endif
	real half_width;
	real half_height;

	match_assert(THIS_FILE, 736, size);

	half_width = size->i * 0.5f * (global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0);
	half_height = size->j * 0.5f * (global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);
#ifdef TAG_BUILD
	center_x = (global_window_parameters.camera.viewport_bounds.x1 + global_window_parameters.camera.viewport_bounds.x0) * 0.5f;
	center_y = (global_window_parameters.camera.viewport_bounds.y1 + global_window_parameters.camera.viewport_bounds.y0) * 0.5f;

	bounds.left = (long)(center_x - half_width);
	bounds.right = (long)(center_x + half_width);
	bounds.top = (long)(center_y - half_height);
	bounds.bottom = (long)(center_y + half_height);
#else
	new_hud_get_anchor_position(_hud_widget_anchor_crosshair, &center);

	bounds.left = (long)(center.x - half_width);
	bounds.right = (long)(center.x + half_width);
	bounds.top = (long)(center.y - half_height);
	bounds.bottom = (long)(center.y + half_height);
#endif
	global_d3d_device->StretchRect(global_d3d_surface_render_primary, &bounds, global_d3d_surface_sun_glow_primary, NULL, D3DTEXF_LINEAR);
}
