/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\dx8\\rasterizer_dx8_debug.cpp"

enum
{
	k_vertices_per_line_count = 2,
	k_vertices_per_triangle_count = 3,
	k_maximum_immediate_vertices = 4
};

/* ---------- types */

struct debug_vertex
{
	real_point3d point;
	pixel32 color;
};

/* ---------- globals */

long stupid_count= 0;

static IDirect3DVertexBuffer8 *local_d3d_vertex_buffer= NULL;

/* ---------- public code */

void rasterizer_debug_drawing_begin(bool opaque, long z_bias)
{
	bool success= true;

	match_assert(THIS_FILE, 21, global_d3d_device);

	if (rasterizer_debug_options.debug_geometry)
	{
		rasterizer_set_vertex_shader(_vertex_shader_debug);

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, z_bias));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_DIFFUSE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE));

		if (opaque)
		{
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, true));
		}
		else
		{
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, true));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, false));
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_debug_drawing_begin failed");
	}
}

void rasterizer_debug_drawing_end(void)
{
	bool success= true;

	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0));

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_debug_drawing_end failed");
	}
}

void rasterizer_debug_immediate_begin(void)
{
	bool success= true;
	short vertex_size= (short)OLD_rasterizer_vertex_get_size_from_type(_OLD_rasterizer_vertex_type_debug);

	match_assert(THIS_FILE, 89, global_d3d_device);

	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, false));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, false));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, true));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_DIFFUSE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE));

	rasterizer_set_vertex_shader(_vertex_shader_debug);

	if (!local_d3d_vertex_buffer)
	{
		success= rasterizer_allocate_vertex_buffer(k_maximum_immediate_vertices, sizeof(debug_vertex), 0, 1, (void**)&local_d3d_vertex_buffer);
		match_assert(THIS_FILE, 114, success);
		match_assert(THIS_FILE, 115, local_d3d_vertex_buffer);
	}

	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, local_d3d_vertex_buffer, vertex_size));
}

void rasterizer_debug_immediate_line(real_point3d const *p0, real_point3d const *p1, real_rgb_color const *color0, real_rgb_color const *color1)
{
	bool success= true;
	short vertex_size= (short)OLD_rasterizer_vertex_get_size_from_type(_OLD_rasterizer_vertex_type_debug);
	debug_vertex *vertices= NULL;

	stupid_count++;

	match_assert(THIS_FILE, 138, global_d3d_device);
	match_assert(THIS_FILE, 139, local_d3d_vertex_buffer);

	RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, vertex_size*0, vertex_size*k_vertices_per_line_count, (unsigned char**)&vertices, D3DLOCK_DISCARD));

	if (success && vertices)
	{
		match_assert(THIS_FILE, 149, p0 && p1);

		vertices[0].point= *p0;
		vertices[1].point= *p1;

		vertices[0].color= color0 ? real_rgb_color_to_pixel32(color0) : 0xFFFFFFFF;
		vertices[1].color= color1 ? real_rgb_color_to_pixel32(color1) : vertices[0].color;

		RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Unlock(local_d3d_vertex_buffer));
		rasterizer_set_vertex_shader(_vertex_shader_debug);
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, local_d3d_vertex_buffer, vertex_size));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_LINELIST, 0, 1));
	}
}

void rasterizer_debug_immediate_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_rgb_color const *color0, real_rgb_color const *color1, real_rgb_color const *color2)
{
	bool success= true;
	short vertex_size= (short)OLD_rasterizer_vertex_get_size_from_type(_OLD_rasterizer_vertex_type_debug);
	debug_vertex *vertices= NULL;

	match_assert(THIS_FILE, 181, global_d3d_device);
	match_assert(THIS_FILE, 182, local_d3d_vertex_buffer);

	RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, vertex_size*0, vertex_size*k_vertices_per_triangle_count, (unsigned char**)&vertices, D3DLOCK_DISCARD));

	if (success && vertices)
	{
		match_assert(THIS_FILE, 192, p0 && p1 && p2);

		vertices[0].point= *p0;
		vertices[1].point= *p1;
		vertices[2].point= *p2;

		vertices[0].color= color0 ? real_rgb_color_to_pixel32(color0) : 0xFFFFFFFF;
		vertices[1].color= color1 ? real_rgb_color_to_pixel32(color1) : vertices[0].color;
		vertices[2].color= color2 ? real_rgb_color_to_pixel32(color2) : vertices[1].color;

		RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Unlock(local_d3d_vertex_buffer));
		rasterizer_set_vertex_shader(_vertex_shader_debug);
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, local_d3d_vertex_buffer, vertex_size));
		RASTERIZER_DX8_CALL(IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, 1));
	}
}

void rasterizer_debug_immediate_end(void)
{
}

void rasterizer_debug_immediate_begin_screenspace(void)
{
}

void rasterizer_debug_immediate_line_screenspace(point2d const *p0, point2d const *p1, real_rgb_color const *color0, real_rgb_color const *color1)
{
}

void rasterizer_debug_immediate_linestrip_screenspace(point2d const *points, short point_count, real_rgb_color const *color)
{
}

void rasterizer_debug_immediate_quad_screenspace(point2d const *points, real_rgb_color const *colors, long color_count)
{
}

void rasterizer_debug_immediate_end_screenspace(void)
{
}

void rasterizer_debug_immediate_dispose(void)
{
	if (local_d3d_vertex_buffer)
	{
		rasterizer_deallocate_vertex_buffer(local_d3d_vertex_buffer);
		local_d3d_vertex_buffer= NULL;
	}
}
