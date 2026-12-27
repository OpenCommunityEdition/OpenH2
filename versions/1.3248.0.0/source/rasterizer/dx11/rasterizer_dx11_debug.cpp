#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"

#include "cseries/debug_memory.h"
#include "math/integer_math.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer_dx11_constants.h"

#define global_d3d_device (*rasterizer_get_device_address())
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_debug.cpp"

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

struct s_debug_vertex
{
	real_point3d point;
	pixel32 color;
};

/* ---------- globals */

static bool rasterizer_debug_globals_active;
static long rasterizer_debug_globals_unused;
static ID3D11PixelShader *debug_pixel_shaders[k_debug_pixel_shader_count];
static ID3D11Buffer *debug_vertices_buffer;
extern void const *rasterizer_debug[k_debug_pixel_shader_count];
extern size_t const rasterizer_debug_length[k_debug_pixel_shader_count];
extern bool g_rasterizer_stencil_in_use;

bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer);

enum { D3DPT_LINELIST = 2, D3DPT_LINESTRIP = 3 };
enum { k_debug_vertex_count = 128 };

bool rasterizer_debug_initialize(void)
{
	bool success = true;
	if (rasterizer_d3d_call_begin)
		rasterizer_d3d_call_begin(THIS_FILE, 69);

	for (long i = 0; i < k_debug_pixel_shader_count; i++)
	{
		HRESULT result = global_d3d->CreatePixelShader(rasterizer_debug[i], rasterizer_debug_length[i], NULL, &debug_pixel_shaders[i]);
		success = success && result >= 0;
		if (!success)
			rasterizer_dx11_error(result, "global_d3d->CreatePixelShader(rasterizer_debug[i], rasterizer_debug_length[i], NULL, &local_pixel_shaders[i])");
	}

	if (success)
	{
		D3D11_BUFFER_DESC desc;
		desc.ByteWidth = k_debug_vertex_count * sizeof(s_debug_vertex);
		desc.Usage = D3D11_USAGE_DYNAMIC;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;
		HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &debug_vertices_buffer);
		if (result < 0)
			rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &rasterizer_dx11_debug_globals.debug_vertices_buffer)");
	}
	if (rasterizer_d3d_call_end)
		rasterizer_d3d_call_end();
	return true;
}

void rasterizer_debug_begin(bool depth_buffer)
{
	match_assert(THIS_FILE, 95, global_d3d_device);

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
		rasterizer_get_context()->PSSetShader(debug_pixel_shaders[_debug_pixel_shader_opaque], NULL, 0);
	else
		rasterizer_get_context()->PSSetShader(debug_pixel_shaders[_debug_pixel_shader_transparent], NULL, 0);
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
	match_assert(THIS_FILE, 169, p0 && p1 && color0);
	match_assert(THIS_FILE, 170, global_d3d_device);

	s_debug_vertex line[2];

	line[0].point= *p0;
	line[1].point= *p1;
	line[0].color= real_argb_color_to_pixel32(color0);
	line[1].color= color1 ? real_argb_color_to_pixel32(color1) : line[0].color;
	rasterizer_submit_primitive_up(D3DPT_LINELIST, 1, line, sizeof(line[0]), debug_vertices_buffer);
}

void rasterizer_debug_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color0, real_argb_color const *color1, real_argb_color const *color2)
{
	match_assert(THIS_FILE, 211, p0 && p1 && p2 && color0);
	match_assert(THIS_FILE, 212, global_d3d_device);

	s_debug_vertex tri[3];

	tri[0].point= *p0;
	tri[1].point= *p1;
	tri[2].point= *p2;

	tri[0].color= real_argb_color_to_pixel32(color0);
	tri[1].color= color1 ? real_argb_color_to_pixel32(color1) : tri[0].color;
	tri[2].color= color2 ? real_argb_color_to_pixel32(color2) : tri[1].color;
	rasterizer_submit_primitive_up(D3DPT_TRIANGLELIST, 1, tri, sizeof(tri[0]), debug_vertices_buffer);
}

void rasterizer_debug_end(void)
{
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_debug_globals_active= false;
}

void rasterizer_debug_dispose(void)
{
	if (debug_vertices_buffer)
	{
		debug_vertices_buffer->Release();
		debug_vertices_buffer = NULL;
	}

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
	match_assert(THIS_FILE, 282, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, false);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, false);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	long const k_debug_screen_vertex_shader = 32;
	rasterizer_submit_global_vertex_shader(k_debug_screen_vertex_shader);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_debug);
	rasterizer_submit_stream_and_declaration_flush();

	{
		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		__declspec(align(4)) real_vector4d vsh_constants__screenproj[k_vsh_constants_screenproj_count]=
		{
			{ 2.0f/viewport_width, 0.0f, 0.0f, -1.0f - 1.0f/viewport_width },
			{ 0.0f, -2.0f/viewport_height, 0.0f, 1.0f + 1.0f/viewport_height },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }
		};

		g_vertex_shader_constants.set(k_vsh_constants_screenproj_offset, vsh_constants__screenproj, k_vsh_constants_screenproj_count);
	}

	rasterizer_get_context()->PSSetShader(debug_pixel_shaders[_debug_pixel_shader_opaque], NULL, 0);

	rasterizer_debug_globals_active= true;
	rasterizer_debug_globals_unused= 0;
}

void rasterizer_debug_line_screenspace(point2d const *p0, point2d const *p1, real_argb_color const *color0, real_argb_color const *color1)
{
	s_debug_vertex line[2];

	match_assert(THIS_FILE, 332, p0 && p1 && color0);
	match_assert(THIS_FILE, 333, global_d3d_device);

	line[0].point.x= p0->x;
	line[0].point.y= p0->y;
	line[0].point.z= 0.0f;
	line[1].point.x= p1->x;
	line[1].point.y= p1->y;
	line[1].point.z= 0.0f;
	line[0].color= real_argb_color_to_pixel32(color0);
	line[1].color= color1 ? real_argb_color_to_pixel32(color1) : line[0].color;
	rasterizer_submit_primitive_up(D3DPT_LINELIST, 1, line, sizeof(s_debug_vertex), debug_vertices_buffer);
}

void rasterizer_debug_linestrip_screenspace(point2d const *points, short point_count, real_argb_color const *color)
{
	short point_index;

	match_assert(THIS_FILE, 356, point_count > 1);
	match_assert(THIS_FILE, 357, global_d3d_device);

	long const k_small_list_count= 16;
	s_debug_vertex small_list[k_small_list_count];
	s_debug_vertex *list= small_list;

	if (point_count > k_small_list_count)
	{
		list= (s_debug_vertex *)match_malloc(THIS_FILE, 366, point_count * sizeof(s_debug_vertex));
		if (!list)
		{
			return;
		}
	}

	do
	{
		long count = point_count < k_debug_vertex_count ? point_count : k_debug_vertex_count;
		for (point_index= 0; point_index < count; point_index++)
		{
			list[point_index].point.x= points[point_index].x;
			list[point_index].point.y= points[point_index].y;
			list[point_index].point.z= 0.0f;
			list[point_index].color= real_argb_color_to_pixel32(color);
		}

		rasterizer_submit_primitive_up(D3DPT_LINESTRIP, count - 1, list, sizeof(s_debug_vertex), debug_vertices_buffer);
		points += count;
		point_count -= count;
	}
	while (point_count > 0);

	if (list != small_list)
	{
		match_free(THIS_FILE, 393, list);
	}
}

void rasterizer_debug_quad_screenspace(point2d const *points, real_argb_color const *colors, long color_count)
{
	short index;
	s_debug_vertex vertices[4];

	match_assert(THIS_FILE, 408, points && colors && (color_count==1 || color_count==4));
	match_assert(THIS_FILE, 409, global_d3d_device);

	for (index= 0; index < 4; index++)
	{
		long vertex_index = index ^ (index >> 1);
		vertices[vertex_index].point.x= points[index].x;
		vertices[vertex_index].point.y= points[index].y;
		vertices[vertex_index].color= real_argb_color_to_pixel32(&colors[color_count > 1 ? index : 0]);
	}

	rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(s_debug_vertex), debug_vertices_buffer);
}

void rasterizer_debug_end_screenspace(void)
{
	rasterizer_debug_globals_active= false;
}
