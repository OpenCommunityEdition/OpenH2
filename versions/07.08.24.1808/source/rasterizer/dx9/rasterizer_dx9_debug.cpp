/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#ifndef TAG_BUILD
#include "interface/interface.h"
#endif
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_debug.cpp"

enum
{
	_debug_pixel_shader_opaque = 0,
	_debug_pixel_shader_transparent,
	k_debug_pixel_shader_count
};

enum
{
	k_vsh_constants_screenproj_offset = 177,
	k_vsh_constants_screenproj_count = 5
};

/* ---------- macros */

/* the macros of the headers for C */
#define IDirect3DDevice9_DrawPrimitiveUP(p, a, b, c, d) (p)->DrawPrimitiveUP(a, b, c, d)

/* ---------- types */

struct s_debug_vertex
{
	real_point3d point;
	pixel32 color;
};

/* ---------- globals */

static bool rasterizer_debug_globals_active;
static long rasterizer_debug_globals_unused;
static IDirect3DPixelShader9 *debug_pixel_shaders[k_debug_pixel_shader_count];

/* compiled shaders, which are not source; the name is ours */
extern DWORD const *const rasterizer_dx9_debug_shaders[k_debug_pixel_shader_count];

/* ---------- public code */

/* the next four are functions of the scripting language */
bool rasterizer_debug_initialize(void)
{
	HRESULT hr;

	for (long index= 0; index < k_debug_pixel_shader_count; index++)
	{
		hr= global_d3d_device->CreatePixelShader(rasterizer_dx9_debug_shaders[index], &debug_pixel_shaders[index]);
		match_assert(THIS_FILE, 63, SUCCEEDED(hr));
	}

	return true;
}

void rasterizer_debug_begin(bool depth_buffer)
{
	match_assert(THIS_FILE, 72, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, false);
	}

	if (depth_buffer)
	{
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, false);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, false);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, true);
	}
	else
	{
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, true);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, false);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, false);
	}

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_debug);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_debug);
	rasterizer_submit_stream_and_declaration_flush();
	if (depth_buffer)
	{
		global_d3d_device->SetPixelShader(debug_pixel_shaders[_debug_pixel_shader_opaque]);
	}
	else
	{
		global_d3d_device->SetPixelShader(debug_pixel_shaders[_debug_pixel_shader_transparent]);
	}
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

	rasterizer_debug_globals_active= true;
	rasterizer_debug_globals_unused= 0;
}

bool rasterizer_debug_active(void)
{
	return rasterizer_debug_globals_active;
}

void rasterizer_debug_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color0, real_argb_color const *color1)
{
	match_assert(THIS_FILE, 146, p0 && p1 && color0);
	match_assert(THIS_FILE, 147, global_d3d_device);

#ifdef TAG_BUILD
	s_debug_vertex v[2];
	bool success= true;

	v[0].point.x= p0->x;
	v[0].point.y= p0->y;
	v[0].point.z= p0->z;
	v[0].color= real_argb_color_to_pixel32(color0);
	v[1].point.x= p1->x;
	v[1].point.y= p1->y;
	v[1].point.z= p1->z;
	v[1].color= real_argb_color_to_pixel32(color1 ? color1 : color0);
	RASTERIZER_DX9_CALL(IDirect3DDevice9_DrawPrimitiveUP(global_d3d_device, D3DPT_LINELIST, 1, v, sizeof(s_debug_vertex)));
#else
	s_debug_vertex line[2];

	line[0].point= *p0;
	line[1].point= *p1;
	line[0].color= real_argb_color_to_pixel32(color0);
	line[1].color= color1 ? real_argb_color_to_pixel32(color1) : line[0].color;
	rasterizer_submit_primitive_up(D3DPT_LINELIST, 1, line, sizeof(line[0]));
#endif
}

void rasterizer_debug_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color0, real_argb_color const *color1, real_argb_color const *color2)
{
	bool success= true;

	match_assert(THIS_FILE, 190, p0 && p1 && p2 && color0);
	match_assert(THIS_FILE, 191, global_d3d_device);

	s_debug_vertex tri[3]; // the tools do not use it any more

	tri[0].point= *p0;
	tri[1].point= *p1;
	tri[2].point= *p2;

#ifdef TAG_BUILD
	s_debug_vertex v[3];

	v[0].point.x= p0->x;
	v[0].point.y= p0->y;
	v[0].point.z= p0->z;
	v[0].color= real_argb_color_to_pixel32(color0);
	v[1].point.x= p1->x;
	v[1].point.y= p1->y;
	v[1].point.z= p1->z;
	v[1].color= real_argb_color_to_pixel32(color1 ? color1 : color0);
	v[2].point.x= p2->x;
	v[2].point.y= p2->y;
	v[2].point.z= p2->z;
	v[2].color= real_argb_color_to_pixel32(color2 ? color2 : color0);
	RASTERIZER_DX9_CALL(IDirect3DDevice9_DrawPrimitiveUP(global_d3d_device, D3DPT_TRIANGLELIST, 1, v, sizeof(s_debug_vertex)));
#else
	tri[0].color= real_argb_color_to_pixel32(color0);
	tri[1].color= color1 ? real_argb_color_to_pixel32(color1) : tri[0].color;
	tri[2].color= color2 ? real_argb_color_to_pixel32(color2) : tri[1].color;
	rasterizer_submit_primitive_up(D3DPT_TRIANGLELIST, 1, tri, sizeof(tri[0]));
#endif
}

void rasterizer_debug_end(void)
{
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_debug_globals_active= false;
}

void rasterizer_debug_dispose(void)
{
	for (long index= 0; index < k_debug_pixel_shader_count; index++)
	{
		if (debug_pixel_shaders[index])
		{
			debug_pixel_shaders[index]->Release();
			debug_pixel_shaders[index]= NULL;
		}
	}
}

void rasterizer_debug_cached_type_begin(long type)
{
}

void rasterizer_debug_cached_type_end(long type)
{
}

void rasterizer_debug_begin_screenspace(void)
{
	match_assert(THIS_FILE, 261, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, false);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, false);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen2);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_debug);
	rasterizer_submit_stream_and_declaration_flush();

	{
		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real vsh_constants__screenproj[k_vsh_constants_screenproj_count][4]=
		{
			{ 2.0f/viewport_width, 0.0f, 0.0f, -1.0f - 1.0f/viewport_width },
			{ 0.0f, -2.0f/viewport_height, 0.0f, 1.0f + 1.0f/viewport_height },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }
		};

		rasterizer_submit_vertex_shader_constants(k_vsh_constants_screenproj_offset, vsh_constants__screenproj, k_vsh_constants_screenproj_count, true);
	}

	global_d3d_device->SetPixelShader(debug_pixel_shaders[_debug_pixel_shader_opaque]);

	rasterizer_debug_globals_active= true;
	rasterizer_debug_globals_unused= 0;
}

void rasterizer_debug_line_screenspace(point2d const *p0, point2d const *p1, real_argb_color const *color0, real_argb_color const *color1)
{
	s_debug_vertex line[2];

	match_assert(THIS_FILE, 311, p0 && p1 && color0);
	match_assert(THIS_FILE, 312, global_d3d_device);

	line[0].point.x= p0->x;
	line[0].point.y= p0->y;
	line[0].point.z= 0.0f;
	line[1].point.x= p1->x;
	line[1].point.y= p1->y;
	line[1].point.z= 0.0f;
	line[0].color= real_argb_color_to_pixel32(color0);
	line[1].color= color1 ? real_argb_color_to_pixel32(color1) : line[0].color;
	rasterizer_submit_primitive_up(D3DPT_LINELIST, 1, line, sizeof(s_debug_vertex));
}

void rasterizer_debug_linestrip_screenspace(point2d const *points, short point_count, real_argb_color const *color)
{
	short point_index;

	match_assert(THIS_FILE, 337, point_count > 1);
	match_assert(THIS_FILE, 338, global_d3d_device);

	long const k_small_list_count= 16;
	s_debug_vertex small_list[k_small_list_count];
	s_debug_vertex *list= small_list;

	if (point_count > k_small_list_count)
	{
		list= (s_debug_vertex *)match_malloc(THIS_FILE, 347, point_count * sizeof(s_debug_vertex));
		if (!list)
		{
			return;
		}
	}

	for (point_index= 0; point_index < point_count; point_index++)
	{
		list[point_index].point.x= points[point_index].x;
		list[point_index].point.y= points[point_index].y;
		list[point_index].point.z= 0.0f;
		list[point_index].color= real_argb_color_to_pixel32(color);
	}

	rasterizer_submit_primitive_up(D3DPT_LINESTRIP, point_count - 1, list, sizeof(s_debug_vertex));

	if (list != small_list)
	{
		match_free(THIS_FILE, 369, list);
	}
}

void rasterizer_debug_quad_screenspace(point2d const *points, real_argb_color const *colors, long color_count)
{
	short index;
	s_debug_vertex vertices[4];

	match_assert(THIS_FILE, 384, points && colors && (color_count==1 || color_count==4));
	match_assert(THIS_FILE, 385, global_d3d_device);

	for (index= 0; index < 4; index++)
	{
		vertices[index].point.x= points[index].x;
		vertices[index].point.y= points[index].y;
		vertices[index].color= real_argb_color_to_pixel32(&colors[color_count > 1 ? index : 0]);
	}

	rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, vertices, sizeof(s_debug_vertex));
}

void rasterizer_debug_draw_meter(real_rectangle2d const *bounds, real warning_value, real maximum_value, real value, char const *label)
{
	real maximum;
	real yellow_x0;
	real limit_x;
	real value_x;
	point2d points[4];

	rasterizer_debug_begin_screenspace();

	maximum= MAX(maximum_value, value);
	yellow_x0= (warning_value / maximum) * (bounds->x1 - bounds->x0) + bounds->x0;
	limit_x= (maximum_value / maximum) * (bounds->x1 - bounds->x0) + bounds->x0;
	value_x= (value / maximum) * (bounds->x1 - bounds->x0) + bounds->x0;

	set_point2d(&points[0], (short)bounds->x0, (short)bounds->y1);
	set_point2d(&points[1], (short)yellow_x0, (short)bounds->y1);
	set_point2d(&points[2], (short)yellow_x0, (short)bounds->y0);
	set_point2d(&points[3], (short)bounds->x0, (short)bounds->y0);
	rasterizer_debug_quad_screenspace(points, global_real_argb_green, 1);

	points[0].x= (short)yellow_x0;
	points[1].x= (short)limit_x;
	points[2].x= (short)limit_x;
	points[3].x= (short)yellow_x0;
	rasterizer_debug_quad_screenspace(points, global_real_argb_yellow, 1);

	if (maximum_value < value)
	{
		points[0].x= (short)limit_x;
		points[1].x= (short)bounds->x1;
		points[2].x= (short)bounds->x1;
		points[3].x= (short)limit_x;
		rasterizer_debug_quad_screenspace(points, global_real_argb_red, 1);
	}

	set_point2d(&points[0], (short)value_x, (short)bounds->y1);
	set_point2d(&points[1], (short)value_x, (short)bounds->y1);
	set_point2d(&points[2], (short)(value_x - 2.0f), (short)(bounds->y1 + 4.0f));
	set_point2d(&points[3], (short)(value_x + 2.0f), (short)(bounds->y1 + 4.0f));
	rasterizer_debug_quad_screenspace(points, global_real_argb_white, 1);

	rasterizer_debug_end_screenspace();

	if (label)
	{
		rectangle2d text_bounds;

#ifndef TAG_BUILD
		interface_set_bitmap_text_draw_mode(0, (e_text_style)NONE, (e_text_justification)0, 0, 5, 0);
#endif
		set_rectangle2d(&text_bounds, (short)(bounds->x1 + 4.0f), (short)(bounds->y0 - 2.0f), (short)(bounds->x1 + 400.0f), (short)(bounds->y0 + 50.0f));
		draw_string_set_tab_stops(NULL, 0);
		draw_string_set_color(global_real_argb_white);
		rasterizer_draw_string(&text_bounds, NULL, NULL, 0, label);
		draw_string_reset_state();
	}
}

void rasterizer_debug_end_screenspace(void)
{
	rasterizer_debug_globals_active= false;
}
