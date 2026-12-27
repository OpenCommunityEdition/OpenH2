#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "interface/new_hud_definitions.h"
#include "rasterizer_dx11_targets.h"
#include "rasterizer_dx11.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "render/render.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_fullscreen_passes.cpp"

extern bool g_rasterizer_stencil_in_use;
void rasterizer_submit_renderstate(unsigned long state, unsigned long value);
void new_hud_get_anchor_position(long anchor, real_point2d *position, bool scaled);
void rasterizer_copy_surface(ID3D11RenderTargetView *src, RECT const *source_bounds, ID3D11RenderTargetView *dst, RECT const *destination_bounds);
void rasterizer_copy_texture_to_target(ID3D11ShaderResourceView *src, RECT const *source_bounds, short target, RECT const *destination_bounds);

enum
{
	D3DRS_CLIPPING = 136,
	D3DCMP_GREATER = 5
};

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

static inline bool rasterizer_far_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, rasterizer_globals.z_far_value, output);
		break;
	case _fullscreen_quad_texture0_register:
		output->i = location->x;
		output->j = location->y;
		output->k = 0.0f;
		output->l = 1.0f;
		break;
	case _fullscreen_quad_texture0_register + 1:
		output->i = location->x;
		output->j = location->y;
		output->k = 0.0f;
		output->l = 1.0f;
		break;
	case _fullscreen_quad_texture0_register + 2:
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

	match_assert(THIS_FILE, 352, stage_count>=0 && stage_count<=4);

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

void rasterizer_fullscreen_quad_draw_far(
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

	match_assert(THIS_FILE, 454, stage_count>=0 && stage_count<=4);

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
		rasterizer_fullscreen_quad_draw(&bounds, NULL, rasterizer_far_get_register, NULL, NULL, (short)stage_count, true);
	}
	else
	{
		rasterizer_fullscreen_quad_draw(&bounds, NULL, rasterizer_color_get_register, NULL, (void *)color, (short)stage_count, true);
	}

	rasterizer_submit_renderstate(D3DRS_CLIPPING, TRUE);
}

void rasterizer_fullscreen_quad_set_position(real_rectangle2d const *bounds, real_point2d const *location, real z, real_vector4d *output)
{
	match_assert(THIS_FILE, 511, bounds);
	match_assert(THIS_FILE, 512, location);
	match_assert(THIS_FILE, 513, output);

	output->i = 2.0f * location->x + -1.0f;
	output->j = -(2.0f * location->y + -1.0f);
	output->k = z != 0.0f ? rasterizer_distance_to_z_value(z, _rasterizer_z_value_z_buffer) : 0.0f;
	output->l = 1.0f;
}

void rasterizer_fullscreen_quad_set_fullscreen_texture(real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output)
{
	match_assert(THIS_FILE, 531, bounds);
	match_assert(THIS_FILE, 532, location);
	match_assert(THIS_FILE, 533, output);

	real width = bounds->x1 - bounds->x0;
	real height = bounds->y1 - bounds->y0;

	output->i = 0.5f / width + location->x;
	output->j = 0.5f / height + location->y;
	output->k = 0.0f;
	output->l = 1.0f;
}

void rasterizer_fullscreen_quad_set_viewport_texture(real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output)
{
	match_assert(THIS_FILE, 551, bounds);
	match_assert(THIS_FILE, 552, location);
	match_assert(THIS_FILE, 553, output);

	long screen_width = rasterizer_get_target_width();
	long screen_height = rasterizer_get_target_height();
	real width = bounds->x1 - bounds->x0;
	real height = bounds->y1 - bounds->y0;

	output->i = location->x * width / screen_width + bounds->x0 / screen_width;
	output->j = location->y * height / screen_height + bounds->y0 / screen_height;
	output->k = 0.0f;
	output->l = 1.0f;
}

bool rasterizer_viewport_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
		rasterizer_fullscreen_quad_set_viewport_texture(bounds, location, output);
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

	rasterizer_fullscreen_quad_draw(NULL, NULL, NULL, NULL, NULL, 0, true);
}

void rasterizer_fullscreen_quad_copy_rendertarget(long source_rasterizer_target, long destination_rasterizer_target)
{
	rasterizer_copy_surface(rasterizer_target_get_d3d_surface(source_rasterizer_target), NULL, rasterizer_target_get_d3d_surface(destination_rasterizer_target), NULL);
}

void rasterizer_fullscreen_quad_copy_center_to_sun_glow(real_vector2d const *size)
{
	RECT bounds;
	real_point2d center;
	real half_width;
	real half_height;

	match_assert(THIS_FILE, 742, size);

	half_width = size->i * 0.5f * (global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0);
	half_height = size->j * 0.5f * (global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);
	new_hud_get_anchor_position(_hud_widget_anchor_crosshair, &center, false);

	bounds.left = (long)(center.x - half_width);
	bounds.right = (long)(center.x + half_width);
	bounds.top = (long)(center.y - half_height);
	bounds.bottom = (long)(center.y + half_height);
	rasterizer_copy_texture_to_target(global_d3d_texture_render_primary, &bounds, _rasterizer_target_sun_glow_primary, NULL);
}

static ID3D11Buffer *fullscreen_quad;

bool rasterizer_fullscreen_quad_initialize(void)
{
	D3D11_BUFFER_DESC desc;
	desc.ByteWidth = 464;
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;

	if (rasterizer_d3d_call_begin)
	{
		rasterizer_d3d_call_begin(THIS_FILE, 209);
	}

	HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &fullscreen_quad);
	bool success;
	if (result >= 0)
	{
		success = true;
	}
	else
	{
		success = false;
		rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &fullscreen_quad)");
	}

	if (rasterizer_d3d_call_end)
	{
		rasterizer_d3d_call_end();
	}

	return success;
}

void rasterizer_fullscreen_quad_dispose(void)
{
	if (fullscreen_quad)
	{
		fullscreen_quad->Release();
		fullscreen_quad = NULL;
	}
}
