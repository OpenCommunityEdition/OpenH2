/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\dx8\\rasterizer_dx8_debug.cpp"

enum
{
	k_vertices_per_line_count = 2,
	k_vertices_per_triangle_count = 3,
	k_maximum_immediate_vertices = 4,
	MAXIMUM_CACHED_DEBUG_VERTEX_BUFFER_SIZE = 16384
};

/* ---------- types */

struct debug_vertex
{
	real_point3d point;
	pixel32 color;
};

struct debug_screenspace_vertex
{
	real x;
	real y;
	real u;
	real v;
	pixel32 color;
};

struct s_rasterizer_dx8_debug_globals
{
	bool caching_geometry;
	debug_vertex *vertices;
	long type;
	long cached_element_count;
	IDirect3DVertexBuffer8 *cached_d3d_vertex_buffer;
};

/* ---------- prototypes */

void rasterizer_deallocate_vertex_buffer(void *hardware_format);

/* ---------- globals */

static s_rasterizer_dx8_debug_globals rasterizer_dx8_globals;
static bool g_rasterizer_debug_active;
static IDirect3DVertexBuffer8 *local_d3d_vertex_buffer;
bool render_debug_use_sorted_cache= true;

/* ---------- public code */

bool rasterizer_debug_initialize(void)
{
	csmemset(&rasterizer_dx8_globals, 0, sizeof(rasterizer_dx8_globals));

	return true;
}

void rasterizer_debug_begin(bool depth_buffer)
{
	bool success= true;

	match_assert(THIS_FILE, 47, global_d3d_device);
	match_assert(THIS_FILE, 48, !g_rasterizer_debug_active);
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_DIFFUSE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE));
	if (depth_buffer)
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
	rasterizer_set_vertex_shader(_vertex_shader_debug);
	if (!local_d3d_vertex_buffer)
	{
		success= rasterizer_allocate_vertex_buffer(k_maximum_immediate_vertices, sizeof(debug_vertex), 0, 1, (void **)&local_d3d_vertex_buffer);
		match_assert(THIS_FILE, 88, success);
		match_assert(THIS_FILE, 89, local_d3d_vertex_buffer);
	}
	if (!rasterizer_dx8_globals.cached_d3d_vertex_buffer)
	{
		success= rasterizer_allocate_vertex_buffer(k_maximum_immediate_vertices, MAXIMUM_CACHED_DEBUG_VERTEX_BUFFER_SIZE * sizeof(debug_vertex), 0, 1, (void **)&rasterizer_dx8_globals.cached_d3d_vertex_buffer);
		match_assert(THIS_FILE, 101, success);
		match_assert(THIS_FILE, 102, rasterizer_dx8_globals.cached_d3d_vertex_buffer);
	}
	g_rasterizer_debug_active= true;
}

bool rasterizer_debug_active(void)
{
	return g_rasterizer_debug_active;
}

void rasterizer_debug_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color0, real_argb_color const *color1)
{
	bool success= true;

	match_assert(THIS_FILE, 124, global_d3d_device);
	match_assert(THIS_FILE, 125, g_rasterizer_debug_active);
	if (rasterizer_dx8_globals.caching_geometry && render_debug_use_sorted_cache)
	{
		long first_vertex_index= rasterizer_dx8_globals.cached_element_count * k_vertices_per_line_count;

		match_assert(THIS_FILE, 130, rasterizer_dx8_globals.vertices);
		match_assert(THIS_FILE, 131, rasterizer_dx8_globals.type==_rasterizer_debug_line);
		if (rasterizer_dx8_globals.cached_element_count < MAXIMUM_CACHED_DEBUG_VERTEX_BUFFER_SIZE)
		{
			debug_vertex *vertices= rasterizer_dx8_globals.vertices;

			vertices[first_vertex_index + 0].point= *p0;
			vertices[first_vertex_index + 1].point= *p1;
			vertices[first_vertex_index + 0].color= color0 ? real_argb_color_to_pixel32(color0) : 0xFFFFFFFF;
			vertices[first_vertex_index + 1].color= color1 ? real_argb_color_to_pixel32(color1) : vertices[first_vertex_index + 0].color;
			rasterizer_dx8_globals.cached_element_count++;
		}
	}
	else
	{
		short const vertex_size= sizeof(debug_vertex);
		debug_vertex *aliased_locked_vertices= NULL;
		debug_vertex *vertices;

		match_assert(THIS_FILE, 149, local_d3d_vertex_buffer);
		RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, vertex_size*0, vertex_size*k_vertices_per_line_count, (unsigned char**)&aliased_locked_vertices, D3DLOCK_DISCARD));
		vertices= aliased_locked_vertices;
		if (success && vertices)
		{
			match_assert(THIS_FILE, 165, p0 && p1);
			vertices[0].point= *p0;
			vertices[1].point= *p1;
			vertices[0].color= color0 ? real_argb_color_to_pixel32(color0) : 0xFFFFFFFF;
			vertices[1].color= color1 ? real_argb_color_to_pixel32(color1) : vertices[0].color;
			RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Unlock(local_d3d_vertex_buffer));
			rasterizer_set_vertex_shader(_vertex_shader_debug);
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, local_d3d_vertex_buffer, vertex_size));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_LINELIST, 0, 1));
		}
	}
}

void rasterizer_debug_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color0, real_argb_color const *color1, real_argb_color const *color2)
{
	bool success= true;

	match_assert(THIS_FILE, 196, global_d3d_device);
	if (rasterizer_dx8_globals.caching_geometry && render_debug_use_sorted_cache)
	{
		long first_vertex_index= rasterizer_dx8_globals.cached_element_count * k_vertices_per_triangle_count;

		match_assert(THIS_FILE, 201, rasterizer_dx8_globals.vertices);
		match_assert(THIS_FILE, 202, rasterizer_dx8_globals.type==_rasterizer_debug_triangle);
		match_assert(THIS_FILE, 204, p0 && p1 && p2);
		if (rasterizer_dx8_globals.cached_element_count < MAXIMUM_CACHED_DEBUG_VERTEX_BUFFER_SIZE)
		{
			debug_vertex *vertices= rasterizer_dx8_globals.vertices;

			vertices[first_vertex_index + 0].point= *p0;
			vertices[first_vertex_index + 1].point= *p1;
			vertices[first_vertex_index + 2].point= *p2;
			vertices[first_vertex_index + 0].color= color0 ? real_argb_color_to_pixel32(color0) : 0xFFFFFFFF;
			vertices[first_vertex_index + 1].color= color1 ? real_argb_color_to_pixel32(color1) : vertices[first_vertex_index + 0].color;
			vertices[first_vertex_index + 2].color= color2 ? real_argb_color_to_pixel32(color2) : vertices[first_vertex_index + 1].color;
			rasterizer_dx8_globals.cached_element_count++;
		}
	}
	else
	{
		short const vertex_size= sizeof(debug_vertex);
		debug_vertex *aliased_locked_vertices= NULL;
		debug_vertex *vertices;

		match_assert(THIS_FILE, 224, local_d3d_vertex_buffer);
		RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, vertex_size*0, vertex_size*k_vertices_per_triangle_count, (unsigned char**)&aliased_locked_vertices, D3DLOCK_DISCARD));
		vertices= aliased_locked_vertices;
		if (success && vertices)
		{
			match_assert(THIS_FILE, 236, p0 && p1 && p2);
			vertices[0].point= *p0;
			vertices[1].point= *p1;
			vertices[2].point= *p2;
			vertices[0].color= color0 ? real_argb_color_to_pixel32(color0) : 0xFFFFFFFF;
			vertices[1].color= color1 ? real_argb_color_to_pixel32(color1) : vertices[0].color;
			vertices[2].color= color2 ? real_argb_color_to_pixel32(color2) : vertices[1].color;
			RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Unlock(local_d3d_vertex_buffer));
			rasterizer_set_vertex_shader(_vertex_shader_debug);
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, local_d3d_vertex_buffer, vertex_size));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, 1));
		}
	}
}

void rasterizer_debug_cached_type_begin(long type)
{
	bool success= true;

	if (type==_rasterizer_debug_line || type==_rasterizer_debug_triangle)
	{
		long size;

		match_assert(THIS_FILE, 268, !rasterizer_dx8_globals.caching_geometry);
		rasterizer_dx8_globals.caching_geometry= true;
		rasterizer_dx8_globals.vertices= NULL;
		rasterizer_dx8_globals.type= type;
		rasterizer_dx8_globals.cached_element_count= 0;
		match_assert(THIS_FILE, 274, global_d3d_device);
		match_assert(THIS_FILE, 275, rasterizer_dx8_globals.cached_d3d_vertex_buffer);
		switch (type)
		{
		case _rasterizer_debug_line:
			size= k_vertices_per_line_count * sizeof(debug_vertex);
			break;
		case _rasterizer_debug_triangle:
			size= k_vertices_per_triangle_count * sizeof(debug_vertex);
			break;
		default:
			match_unreachable(THIS_FILE, 286);
		}
		RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Lock(rasterizer_dx8_globals.cached_d3d_vertex_buffer, 0, size*MAXIMUM_CACHED_DEBUG_VERTEX_BUFFER_SIZE, (unsigned char**)&rasterizer_dx8_globals.vertices, D3DLOCK_DISCARD));
	}
}

void rasterizer_debug_cached_type_end(long type)
{
	bool success= true;

	if (type==_rasterizer_debug_line || type==_rasterizer_debug_triangle)
	{
		short const vertex_size= sizeof(debug_vertex);

		match_assert(THIS_FILE, 306, rasterizer_dx8_globals.caching_geometry);
		rasterizer_dx8_globals.caching_geometry= false;
		RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Unlock(rasterizer_dx8_globals.cached_d3d_vertex_buffer));
		if (rasterizer_dx8_globals.cached_element_count > 0)
		{
			rasterizer_set_vertex_shader(_vertex_shader_debug);
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, rasterizer_dx8_globals.cached_d3d_vertex_buffer, vertex_size));
			switch (rasterizer_dx8_globals.type)
			{
			case _rasterizer_debug_line:
				RASTERIZER_DX8_CALL(IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_LINELIST, 0, rasterizer_dx8_globals.cached_element_count));
				break;
			case _rasterizer_debug_triangle:
				RASTERIZER_DX8_CALL(IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, rasterizer_dx8_globals.cached_element_count));
				break;
			default:
				match_unreachable(THIS_FILE, 328);
			}
		}
	}
}

void rasterizer_debug_end(void)
{
	match_assert(THIS_FILE, 338, g_rasterizer_debug_active);
	g_rasterizer_debug_active= false;
}

void rasterizer_debug_dispose(void)
{
	if (g_rasterizer_debug_active)
	{
		rasterizer_debug_end();
	}
	if (rasterizer_dx8_globals.cached_d3d_vertex_buffer)
	{
		rasterizer_deallocate_vertex_buffer(rasterizer_dx8_globals.cached_d3d_vertex_buffer);
		rasterizer_dx8_globals.cached_d3d_vertex_buffer= NULL;
	}
	if (local_d3d_vertex_buffer)
	{
		rasterizer_deallocate_vertex_buffer(local_d3d_vertex_buffer);
		local_d3d_vertex_buffer= NULL;
	}
}

void rasterizer_debug_begin_screenspace(void)
{
	match_assert(THIS_FILE, 372, global_d3d_device);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, false);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, false);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
	rasterizer_set_vertex_shader(_vertex_shader_screen);

	{
		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
		{
			{ 2.0f/viewport_width, 0.0f, 0.0f, -1.0f - 1.0f/viewport_width },
			{ 0.0f, -2.0f/viewport_height, 0.0f, 1.0f + 1.0f/viewport_height },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }
		};

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
	}

	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

void rasterizer_debug_line_screenspace(point2d const *point0, point2d const *point1, real_argb_color const *color0, real_argb_color const *color1)
{
}

void rasterizer_debug_linestrip_screenspace(point2d const *points, short point_count, real_argb_color const *color)
{
}

void rasterizer_debug_quad_screenspace(point2d const *points, real_argb_color const *colors, long color_count)
{
	debug_screenspace_vertex vertices[4];
	short index;

	match_assert(THIS_FILE, 438, points && colors && (color_count==1 || color_count==4));
	match_assert(THIS_FILE, 439, global_d3d_device);
	for (index= 0; index<4; index++)
	{
		vertices[index].x= points[index].x;
		vertices[index].y= points[index].y;
		vertices[index].u= 0.0f;
		vertices[index].v= 0.0f;
		vertices[index].color= real_argb_color_to_pixel32(&colors[color_count>1 ? index : 0]);
	}
	IDirect3DDevice8_DrawPrimitiveUP(global_d3d_device, D3DPT_TRIANGLEFAN, 2, vertices, sizeof(debug_screenspace_vertex));
}

void rasterizer_debug_end_screenspace(void)
{
}
