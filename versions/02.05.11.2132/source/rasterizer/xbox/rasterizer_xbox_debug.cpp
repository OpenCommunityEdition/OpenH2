/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "bitmaps/bitmaps_inlines.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_debug.cpp"

enum
{
	NUMBER_OF_VERTICES_PER_QUAD = 4
};

/* ---------- globals */

bool global_inside_debug_block = false;

/* ---------- public code */

void rasterizer_debug_drawing_begin(bool opaque, long z_bias)
{
	bool success = true;

	match_assert(THIS_FILE, 23, global_d3d_device);

	if (rasterizer_debug_options.debug_geometry)
	{
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_debug);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, rasterizer_debug_options.zbias);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);

		rasterizer_submit_texture(0, NULL);
		rasterizer_submit_texture(1, NULL);
		rasterizer_submit_texture(2, NULL);
		rasterizer_submit_texture(3, NULL);

		if (opaque)
		{
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}

		rasterizer_set_pixel_shader(&pixel_shader);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_debug_drawing_begin failed");
	}
}

void rasterizer_debug_drawing_end(void)
{
}

void rasterizer_debug_immediate_begin(void)
{
	global_inside_debug_block = true;

	match_assert(THIS_FILE, 89, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, rasterizer_debug_options.zbias);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_debug);
	rasterizer_set_pixel_shader(&pixel_shader);
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
}

void rasterizer_debug_immediate_line(real_point3d const *p0, real_point3d const *p1, real_rgb_color const *color0, real_rgb_color const *color1)
{
	bool success = true;

	match_assert(THIS_FILE, 124, p0 && p1 && color0);
	match_assert(THIS_FILE, 125, global_d3d_device);

	rasterizer_synchronize_textures();

	RASTERIZER_XBOX_CALL(129, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_LINELIST));
	RASTERIZER_XBOX_CALL(130, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color0->red, color0->green, color0->blue, 1.0f));
	RASTERIZER_XBOX_CALL(131, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p0->x, p0->y, p0->z, 1.0f));
	if (color1)
	{
		RASTERIZER_XBOX_CALL(132, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color1->red, color1->green, color1->blue, 1.0f));
	}
	RASTERIZER_XBOX_CALL(133, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p1->x, p1->y, p1->z, 1.0f));
	RASTERIZER_XBOX_CALL(134, IDirect3DDevice8_End(global_d3d_device));
}

void rasterizer_debug_immediate_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_rgb_color const *color0, real_rgb_color const *color1, real_rgb_color const *color2)
{
	bool success = true;

	match_assert(THIS_FILE, 149, p0 && p1 && p2 && color0);
	match_assert(THIS_FILE, 150, global_d3d_device);

	rasterizer_synchronize_textures();

	RASTERIZER_XBOX_CALL(154, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLELIST));
	RASTERIZER_XBOX_CALL(155, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color0->red, color0->green, color0->blue, 1.0f));
	RASTERIZER_XBOX_CALL(156, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p0->x, p0->y, p0->z, 1.0f));
	if (color1)
	{
		RASTERIZER_XBOX_CALL(157, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color1->red, color1->green, color1->blue, 1.0f));
	}
	RASTERIZER_XBOX_CALL(158, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p1->x, p1->y, p1->z, 1.0f));
	if (color2)
	{
		RASTERIZER_XBOX_CALL(159, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color2->red, color2->green, color2->blue, 1.0f));
	}
	RASTERIZER_XBOX_CALL(160, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p2->x, p2->y, p2->z, 1.0f));
	RASTERIZER_XBOX_CALL(161, IDirect3DDevice8_End(global_d3d_device));
}

void rasterizer_debug_immediate_end(void)
{
	global_inside_debug_block = false;
}

void rasterizer_debug_immediate_dispose(void)
{
}

void rasterizer_debug_immediate_begin_screenspace(void)
{
	bool success = true;

	match_assert(THIS_FILE, 186, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_screen2);

	{
		short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
		{
			{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
			{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f + 1.0f / viewport_height },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }
		};

		RASTERIZER_XBOX_CALL(213, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
	}

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);
	rasterizer_set_pixel_shader(&pixel_shader);
}

void rasterizer_debug_immediate_line_screenspace(point2d const *p0, point2d const *p1, real_rgb_color const *color0, real_rgb_color const *color1)
{
	bool success = true;
	pixel32 pixel_color0;
	pixel32 pixel_color1;

	match_assert(THIS_FILE, 237, p0 && p1 && color0);
	match_assert(THIS_FILE, 238, global_d3d_device);

	pixel_color0 = real_rgb_color_to_pixel32(color0);
	if (color1)
	{
		pixel_color1 = real_rgb_color_to_pixel32(color1);
	}

	rasterizer_synchronize_textures();

	RASTERIZER_XBOX_CALL(245, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_LINESTRIP));
	RASTERIZER_XBOX_CALL(247, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, pixel_color0));
	RASTERIZER_XBOX_CALL(248, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, p0->x, p0->y));
	if (color1)
	{
		RASTERIZER_XBOX_CALL(250, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, pixel_color1));
	}
	RASTERIZER_XBOX_CALL(251, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, p1->x, p1->y));
	RASTERIZER_XBOX_CALL(253, IDirect3DDevice8_End(global_d3d_device));
}

void rasterizer_debug_immediate_linestrip_screenspace(point2d const *points, short point_count, real_rgb_color const *color)
{
	bool success = true;
	pixel32 pixel_color;
	short point_index;

	match_assert(THIS_FILE, 267, points && color && point_count>1);
	match_assert(THIS_FILE, 268, global_d3d_device);

	pixel_color = real_rgb_color_to_pixel32(color);

	rasterizer_synchronize_textures();

	RASTERIZER_XBOX_CALL(274, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_LINESTRIP));
	RASTERIZER_XBOX_CALL(275, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, pixel_color));
	for (point_index = 0; point_index < point_count; point_index++)
	{
		RASTERIZER_XBOX_CALL(279, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, points[point_index].x, points[point_index].y));
	}
	RASTERIZER_XBOX_CALL(282, IDirect3DDevice8_End(global_d3d_device));
}

void rasterizer_debug_immediate_quad_screenspace(point2d const *points, real_rgb_color const *colors, long color_count)
{
	bool success = true;
	short point_index;

	match_assert(THIS_FILE, 295, points && colors && (color_count==1 || color_count==4));
	match_assert(THIS_FILE, 296, global_d3d_device);

	rasterizer_synchronize_textures();

	RASTERIZER_XBOX_CALL(300, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST));
	for (point_index = 0; point_index < NUMBER_OF_VERTICES_PER_QUAD; point_index++)
	{
		pixel32 pixel_color = real_rgb_color_to_pixel32(&colors[color_count > 1 ? point_index : 0]);

		RASTERIZER_XBOX_CALL(306, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, pixel_color));
		RASTERIZER_XBOX_CALL(307, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, points[point_index].x, points[point_index].y));
	}
	RASTERIZER_XBOX_CALL(310, IDirect3DDevice8_End(global_d3d_device));
}

void rasterizer_debug_immediate_end_screenspace(void)
{
}
