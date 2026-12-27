/* The motion sensor of the HUD, which takes the place of rasterizer_xbox_motion_sensor.cpp. In the tools the five functions of this file are empty: they stand in
   rasterizer_dx9_vertex_shaders_initialize.cpp. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "interface/interface.h"
#include "interface/new_hud.h"
#include "math/color_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_motion_sensor.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_motion_sensor.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_motion_sensor.cpp"

enum
{
	MOTION_SENSOR_VERTICES_PER_BLIP = 6,
	k_maximum_motion_sensor_blips = 160
};

/* ---------- types */

struct s_motion_sensor_vertex
{
	real_point2d position;
	real_point2d texcoord;
	pixel32 color;
};

/* ---------- globals */

/* The compiled shaders are not part of this source: only the table that the program fills with their addresses is. */
extern DWORD const *const rasterizer_dx9_motion_sensor[_NUM_rasterizer_dx9_motion_sensor];

static short local_blip_index;
static s_motion_sensor_vertex local_blip_vb[k_maximum_motion_sensor_blips * MOTION_SENSOR_VERTICES_PER_BLIP];
static bool rasterizer_motion_sensor_begin_said_to_draw;
static IDirect3DPixelShader9 *local_pixel_shaders[_NUM_rasterizer_dx9_motion_sensor];

/* ---------- private code */

/* From pixels to the coordinates of the screen, which go from -1 to 1. The names are ours. */
static __forceinline real motion_sensor_screen_x(real x, real width)
{
	return x / width * 2.0f - 1.0f;
}

static __forceinline real motion_sensor_screen_y(real y, real height)
{
	return 1.0f - y / height * 2.0f;
}

/* ---------- public code */

/* These two have the names of the empty functions of the tools: they create and release the pixel shaders of this file. */
void rasterizer_vertex_shaders_reset(void)
{
	HRESULT hr;

	for (long shader_index= 0; shader_index < _NUM_rasterizer_dx9_motion_sensor; shader_index++)
	{
		hr= global_d3d_device->CreatePixelShader(rasterizer_dx9_motion_sensor[shader_index], &local_pixel_shaders[shader_index]);
		match_assert(THIS_FILE, 64, SUCCEEDED(hr));
	}
}

void rasterizer_vertex_shaders_unused_dispose(void)
{
	for (long shader_index= 0; shader_index < _NUM_rasterizer_dx9_motion_sensor; shader_index++)
	{
		if (local_pixel_shaders[shader_index])
		{
			local_pixel_shaders[shader_index]->Release();
			local_pixel_shaders[shader_index]= NULL;
		}
	}
}

void rasterizer_hud_motion_sensor_blip_begin(void)
{
	bool success= true;
	bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);
	bitmap_data *bitmap2= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);

	match_assert(THIS_FILE, 87, bitmap && bitmap2);
	match_assert(THIS_FILE, 88, global_d3d_device);

	rasterizer_shader_submit_reset();
	rasterizer_motion_sensor_begin_said_to_draw= false;

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		texture_cache_bitmap_load(bitmap, 0.0f) &&
		texture_cache_bitmap_load(bitmap2, 0.0f))
	{
		rasterizer_motion_sensor_begin_said_to_draw= true;
		csmemset(local_blip_vb, 0, sizeof(local_blip_vb));
		local_blip_index= 0;

		rasterizer_set_target(_rasterizer_target_motion_sensor, 0, false);
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0, 1.0f, 0);
		rasterizer_set_z_clipping(false, 0.0f, 0.0f);

		rasterizer_set_texture_bitmap_data(0, bitmap, 0.0f);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(0, D3DSAMP_BORDERCOLOR, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MAX);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);

		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_stream_and_declaration_flush();

		{
			real_vector4d fade;

			fade.i= get_global_hud_fade(render.user_index);
			fade.j= 0.0f;
			fade.k= 0.0f;
			fade.l= 0.0f;
			rasterizer_submit_pixel_shader_constants(0, &fade, 1, true);
		}
		RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_motion_sensor_blip]));

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_hud_motion_sensor_blip_begin failed");
		}
	}
}

void rasterizer_hud_motion_sensor_blip_draw(real_point2d const *blip_position, real fade, real radius, real_rgb_color const *blip_color, bool custom)
{
	if (rasterizer_debug_options.draw_hud_motion_sensor && rasterizer_motion_sensor_begin_said_to_draw)
	{
		real_point2d blip_draw_position= *blip_position;
		real blip_size= radius;
		real resolution;
		real_argb_color color;
		pixel32 pixel_color;
		s_motion_sensor_vertex *vertices;

		if (!custom)
		{
			blip_size+= 4.0f;
		}

		/* this counts blips, not vertices */
		match_assert(THIS_FILE, 176, local_blip_index + MOTION_SENSOR_VERTICES_PER_BLIP <= _countof(local_blip_vb));
		vertices= &local_blip_vb[local_blip_index * MOTION_SENSOR_VERTICES_PER_BLIP];
		local_blip_index++;

		color.alpha= 1.0f;
		color.red= blip_color->red;
		color.green= blip_color->green;
		color.blue= blip_color->blue;
		pixel_color= real_argb_color_to_pixel32(&color);
		resolution= (real)g_motion_sensor_resolution;

		vertices[0].position.x= motion_sensor_screen_x(blip_draw_position.x - blip_size, resolution);
		vertices[0].position.y= motion_sensor_screen_y(blip_draw_position.y + blip_size, resolution);
		vertices[0].texcoord.x= 0.0f;
		vertices[0].texcoord.y= 0.0f;
		vertices[0].color= pixel_color;
		vertices[1].position.x= motion_sensor_screen_x(blip_draw_position.x + blip_size, resolution);
		vertices[1].position.y= motion_sensor_screen_y(blip_draw_position.y + blip_size, resolution);
		vertices[1].texcoord.x= 1.0f;
		vertices[1].texcoord.y= 0.0f;
		vertices[1].color= pixel_color;
		vertices[2].position.x= motion_sensor_screen_x(blip_draw_position.x - blip_size, resolution);
		vertices[2].position.y= motion_sensor_screen_y(blip_draw_position.y - blip_size, resolution);
		vertices[2].texcoord.x= 0.0f;
		vertices[2].texcoord.y= 1.0f;
		vertices[2].color= pixel_color;
		vertices[3].position.x= motion_sensor_screen_x(blip_draw_position.x - blip_size, resolution);
		vertices[3].position.y= motion_sensor_screen_y(blip_draw_position.y - blip_size, resolution);
		vertices[3].texcoord.x= 0.0f;
		vertices[3].texcoord.y= 1.0f;
		vertices[3].color= pixel_color;
		vertices[4].position.x= motion_sensor_screen_x(blip_draw_position.x + blip_size, resolution);
		vertices[4].position.y= motion_sensor_screen_y(blip_draw_position.y + blip_size, resolution);
		vertices[4].texcoord.x= 1.0f;
		vertices[4].texcoord.y= 0.0f;
		vertices[4].color= pixel_color;
		vertices[5].position.x= motion_sensor_screen_x(blip_draw_position.x + blip_size, resolution);
		vertices[5].position.y= motion_sensor_screen_y(blip_draw_position.y - blip_size, resolution);
		vertices[5].texcoord.x= 1.0f;
		vertices[5].texcoord.y= 1.0f;
		vertices[5].color= pixel_color;

		/* these have another bitmap and are drawn at once */
		if (custom)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);

			match_assert(THIS_FILE, 227, bitmap);
			if (texture_cache_bitmap_load(bitmap, 0.0f))
			{
				rasterizer_set_texture_bitmap_data(0, bitmap, 0.0f);
				rasterizer_submit_primitive_up(D3DPT_TRIANGLELIST, 2, vertices, sizeof(vertices[0]));
				local_blip_index--;
			}
		}
	}
}

void rasterizer_hud_motion_sensor_blip_end(real_point2d const *center_point, real theta)
{
	bool success= true;
	bitmap_data *sweep_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep), 0);
	bitmap_data *sweep_mask_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep_mask), 0);

	match_assert(THIS_FILE, 260, global_d3d_device);

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		rasterizer_motion_sensor_begin_said_to_draw &&
		texture_cache_bitmap_load(sweep_texture, 0.0f) &&
		texture_cache_bitmap_load(sweep_mask_texture, 0.0f))
	{
		match_assert(THIS_FILE, 267, global_d3d_device);

		if (local_blip_index > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);

			match_assert(THIS_FILE, 274, bitmap);
			if (texture_cache_bitmap_load(bitmap, 0.0f))
			{
				rasterizer_set_texture_bitmap_data(0, bitmap, 0.0f);
				/* one triangle for each blip, although each has two */
				rasterizer_submit_primitive_up(D3DPT_TRIANGLELIST, local_blip_index, local_blip_vb, sizeof(local_blip_vb[0]));
			}
		}

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);

		rasterizer_set_texture_bitmap_data(0, sweep_texture, 0.0f);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(0, D3DSAMP_BORDERCOLOR, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
		rasterizer_submit_stream_and_declaration_flush();
		RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_motion_sensor_sweep]));

		{
			real_rgb_color const *hud_color= default_hud_color(render.user_index);
			real_argb_color color;
			pixel32 pixel_color;
			s_motion_sensor_vertex vertices[4];

			color.alpha= 1.0f;
			color.red= hud_color->red;
			color.green= hud_color->green;
			color.blue= hud_color->blue;
			pixel_color= real_argb_color_to_pixel32(&color);

			vertices[0].position.x= -1.0f;
			vertices[0].position.y= -1.0f;
			vertices[0].texcoord.x= theta * 0.5f + 0.5f;
			vertices[0].texcoord.y= theta * -0.5f + 0.5f;
			vertices[0].color= pixel_color;
			vertices[1].position.x= -1.0f;
			vertices[1].position.y= 1.0f;
			vertices[1].texcoord.x= theta * -0.5f + 0.5f;
			vertices[1].texcoord.y= theta * -0.5f + 0.5f;
			vertices[1].color= pixel_color;
			vertices[2].position.x= 1.0f;
			vertices[2].position.y= 1.0f;
			vertices[2].texcoord.x= theta * -0.5f + 0.5f;
			vertices[2].texcoord.y= theta * 0.5f + 0.5f;
			vertices[2].color= pixel_color;
			vertices[3].position.x= 1.0f;
			vertices[3].position.y= -1.0f;
			vertices[3].texcoord.x= theta * 0.5f + 0.5f;
			vertices[3].texcoord.y= theta * 0.5f + 0.5f;
			vertices[3].color= pixel_color;
			rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, vertices, sizeof(vertices[0]));
		}

		rasterizer_set_texture_bitmap_data(0, sweep_mask_texture, 0.0f);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);
		RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_motion_sensor_mask]));

		{
			s_motion_sensor_vertex vertices[4];

			vertices[0].position.x= -1.0f;
			vertices[0].position.y= -1.0f;
			vertices[0].color= 0xFFFFFFFF;
			vertices[0].texcoord.x= 1.0f;
			vertices[0].texcoord.y= 0.0f;
			vertices[1].position.x= -1.0f;
			vertices[1].position.y= 1.0f;
			vertices[1].color= 0xFFFFFFFF;
			vertices[1].texcoord.x= 0.0f;
			vertices[1].texcoord.y= 0.0f;
			vertices[2].position.x= 1.0f;
			vertices[2].position.y= 1.0f;
			vertices[2].color= 0xFFFFFFFF;
			vertices[2].texcoord.x= 0.0f;
			vertices[2].texcoord.y= 1.0f;
			vertices[3].position.x= 1.0f;
			vertices[3].position.y= -1.0f;
			vertices[3].color= 0xFFFFFFFF;
			vertices[3].texcoord.x= 1.0f;
			vertices[3].texcoord.y= 1.0f;
			rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, vertices, sizeof(vertices[0]));
		}

		IDirect3DSurface9 *surface= NULL;

		global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface);
		rasterizer_submit_render_target(surface, (void const *)NONE, true);
		if (surface)
		{
			surface->Release();
			surface= NULL;
		}

		rasterizer_set_target_as_texture(0, _rasterizer_target_motion_sensor, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(0, D3DSAMP_BORDERCOLOR, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_motion_sensor_hud]));

		{
			real viewport_width= (real)(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0);
			real viewport_height= (real)(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0);
			real size= new_hud_scale * 166.0f;
			s_motion_sensor_vertex vertices[4];

			vertices[0].position.x= motion_sensor_screen_x(center_point->x, viewport_width);
			vertices[0].position.y= motion_sensor_screen_y(center_point->y, viewport_height);
			vertices[0].texcoord.x= 0.0f;
			vertices[0].texcoord.y= 1.0f;
			vertices[0].color= 0xFFFFFFFF;
			vertices[1].position.x= motion_sensor_screen_x(center_point->x + size, viewport_width);
			vertices[1].position.y= motion_sensor_screen_y(center_point->y + 0.0f, viewport_height);
			vertices[1].texcoord.x= 1.0f;
			vertices[1].texcoord.y= 1.0f;
			vertices[1].color= 0xFFFFFFFF;
			vertices[2].position.x= motion_sensor_screen_x(center_point->x + size, viewport_width);
			vertices[2].position.y= motion_sensor_screen_y(center_point->y - size, viewport_height);
			vertices[2].texcoord.x= 1.0f;
			vertices[2].texcoord.y= 0.0f;
			vertices[2].color= 0xFFFFFFFF;
			vertices[3].position.x= motion_sensor_screen_x(center_point->x + 0.0f, viewport_width);
			vertices[3].position.y= motion_sensor_screen_y(center_point->y - size, viewport_height);
			vertices[3].texcoord.x= 0.0f;
			vertices[3].texcoord.y= 0.0f;
			vertices[3].color= 0xFFFFFFFF;
			rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, vertices, sizeof(vertices[0]));
		}
	}
	else if (rasterizer_debug_options.draw_hud_motion_sensor && rasterizer_motion_sensor_begin_said_to_draw)
	{
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_hud_motion_sensor_blip_end failed");
	}
}
