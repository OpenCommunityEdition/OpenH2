#ifdef _XBOX

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "text/draw_string.h"

#include <xtl.h>

/* ---------- constants */

enum e_primitive_type
{
	_primitive_type_none = 0,
	_primitive_type_line_list,
	_primitive_type_line_strip,
	_primitive_type_triangle_list,
	_primitive_type_quad_list,
	k_primitive_type_count
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_debug.cpp"

/* ---------- prototypes */

static void rasterizer_debug_primitive_begin(long primitive_type);
static void rasterizer_debug_primitive_end(void);

/* ---------- globals */

bool render_debug_use_sorted_cache;

static bool rasterizer_debug_globals_active;
static long rasterizer_debug_globals_primitive_type;

/* ---------- public code */

bool rasterizer_debug_initialize(void)
{
	return true;
}

void rasterizer_debug_begin(bool depth_buffer)
{
	match_assert(THIS_FILE, 57, global_d3d_device);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 8);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	if (depth_buffer)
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
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, 0);
	}

	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_debug);
	rasterizer_submit_stream_and_declaration_flush();
	rasterizer_set_pixel_shader(&pixel_shader);
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_synchronize_textures();

	rasterizer_debug_globals_active= true;
	rasterizer_debug_globals_primitive_type= _primitive_type_none;
}

bool rasterizer_debug_active(void)
{
	return rasterizer_debug_globals_active;
}

void rasterizer_debug_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color0, real_argb_color const *color1)
{
	bool success= true;

	match_assert(THIS_FILE, 118, p0 && p1 && color0);
	match_assert(THIS_FILE, 119, global_d3d_device);

	rasterizer_debug_primitive_begin(_primitive_type_line_list);
	RASTERIZER_XBOX_CALL(123, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color0->red, color0->green, color0->blue, color0->alpha));
	RASTERIZER_XBOX_CALL(124, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p0->x, p0->y, p0->z, 1.0f));
	if (color1)
	{
		RASTERIZER_XBOX_CALL(125, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color1->red, color1->green, color1->blue, color1->alpha));
	}
	RASTERIZER_XBOX_CALL(126, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p1->x, p1->y, p1->z, 1.0f));
	rasterizer_debug_primitive_end();
}

void rasterizer_debug_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color0, real_argb_color const *color1, real_argb_color const *color2)
{
	bool success= true;

	match_assert(THIS_FILE, 143, p0 && p1 && p2 && color0);
	match_assert(THIS_FILE, 144, global_d3d_device);

	rasterizer_debug_primitive_begin(_primitive_type_triangle_list);
	RASTERIZER_XBOX_CALL(148, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color0->red, color0->green, color0->blue, color0->alpha));
	RASTERIZER_XBOX_CALL(149, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p0->x, p0->y, p0->z, 1.0f));
	if (color1)
	{
		RASTERIZER_XBOX_CALL(150, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color1->red, color1->green, color1->blue, color1->alpha));
	}
	RASTERIZER_XBOX_CALL(151, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p1->x, p1->y, p1->z, 1.0f));
	if (color2)
	{
		RASTERIZER_XBOX_CALL(152, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, color2->red, color2->green, color2->blue, color2->alpha));
	}
	RASTERIZER_XBOX_CALL(153, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p2->x, p2->y, p2->z, 1.0f));
	rasterizer_debug_primitive_end();
}

void rasterizer_debug_end(void)
{
	D3DDevice::SetRenderState(D3DRS_ZBIAS, 0);
	rasterizer_debug_primitive_end();
	rasterizer_debug_globals_active= false;
}

void rasterizer_debug_dispose(void)
{
}

void rasterizer_debug_cached_type_begin(long type)
{
}

void rasterizer_debug_cached_type_end(long type)
{
}

void rasterizer_debug_begin_screenspace(void)
{
	bool success= true;
	short width;
	short height;

	match_assert(THIS_FILE, 197, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen2);
	rasterizer_submit_stream_and_declaration_flush();

	width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
	height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
	{
		real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
		{
			{ 2.0f / width, 0.0f, 0.0f, -1.0f - 1.0f / width },
			{ 0.0f, -2.0f / height, 0.0f, 1.0f / height + 1.0f },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }
		};

		RASTERIZER_XBOX_CALL(226, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
	}

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);
	rasterizer_set_pixel_shader(&pixel_shader);
	rasterizer_synchronize_textures();

	rasterizer_debug_globals_active= true;
	rasterizer_debug_globals_primitive_type= _primitive_type_none;
}

void rasterizer_debug_line_screenspace(point2d const *p0, point2d const *p1, real_argb_color const *color0, real_argb_color const *color1)
{
	bool success= true;
	unsigned long pixel_color0;
	unsigned long pixel_color1;

	match_assert(THIS_FILE, 255, p0 && p1 && color0);
	match_assert(THIS_FILE, 256, global_d3d_device);

	pixel_color0= real_argb_color_to_pixel32(color0);
	if (color1)
	{
		pixel_color1= real_argb_color_to_pixel32(color1);
	}

	rasterizer_debug_primitive_begin(_primitive_type_line_list);
	RASTERIZER_XBOX_CALL(263, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, pixel_color0));
	RASTERIZER_XBOX_CALL(264, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, p0->x, p0->y));
	if (color1)
	{
		RASTERIZER_XBOX_CALL(266, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, pixel_color1));
	}
	RASTERIZER_XBOX_CALL(267, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, p1->x, p1->y));
	rasterizer_debug_primitive_end();
}

void rasterizer_debug_linestrip_screenspace(point2d const *points, short point_count, real_argb_color const *color)
{
	bool success= true;
	unsigned long pixel_color;
	short point_index;

	match_assert(THIS_FILE, 283, points && color && point_count>1);
	match_assert(THIS_FILE, 284, global_d3d_device);

	pixel_color= real_argb_color_to_pixel32(color);

	rasterizer_debug_primitive_begin(_primitive_type_line_strip);
	RASTERIZER_XBOX_CALL(290, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, pixel_color));
	for (point_index= 0; point_index < point_count; point_index++)
	{
		RASTERIZER_XBOX_CALL(293, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, points[point_index].x, points[point_index].y));
	}
	rasterizer_debug_primitive_end();
}

void rasterizer_debug_quad_screenspace(point2d const *points, real_argb_color const *colors, long color_count)
{
	bool success= true;
	short point_index;

	match_assert(THIS_FILE, 309, points && colors && (color_count==1 || color_count==4));
	match_assert(THIS_FILE, 310, global_d3d_device);

	rasterizer_debug_primitive_begin(_primitive_type_quad_list);
	for (point_index= 0; point_index < 4; point_index++)
	{
		unsigned long pixel_color= real_argb_color_to_pixel32(&colors[color_count > 1 ? point_index : 0]);

		RASTERIZER_XBOX_CALL(318, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, pixel_color));
		RASTERIZER_XBOX_CALL(319, IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, points[point_index].x, points[point_index].y));
	}
	rasterizer_debug_primitive_end();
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

	if (value > maximum_value)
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
		rectangle2d label_bounds;

		interface_set_bitmap_text_draw_mode(0, _text_style_plain, _text_justification_left, 0, 5, 0);
		set_rectangle2d(&label_bounds, (short)(bounds->x1 + 4.0f), (short)(bounds->y0 - 2.0f), (short)(bounds->x1 + 400.0f), (short)(bounds->y0 + 50.0f));
		draw_string_set_tab_stops(NULL, 0);
		draw_string_set_color(global_real_argb_white);
		rasterizer_draw_string(&label_bounds, NULL, NULL, 0, label);
		draw_string_reset_state();
	}
}

void rasterizer_debug_end_screenspace(void)
{
	rasterizer_debug_primitive_end();
	rasterizer_debug_globals_active= false;
}

/* ---------- private code */

static void rasterizer_debug_primitive_begin(long primitive_type)
{
	bool success= true;

	match_assert(THIS_FILE, 411, primitive_type>_primitive_type_none && primitive_type<k_primitive_type_count);

	if (rasterizer_debug_globals_primitive_type != primitive_type)
	{
		rasterizer_debug_primitive_end();
		RASTERIZER_XBOX_CALL_STRING(417, IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_LINEWIDTH, *(long *)&rasterizer_debug_options.line_width),
			"IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_LINEWIDTH, *(long *)&rasterizer_debug_options.line_width)");

		switch (primitive_type)
		{
		case _primitive_type_line_list:
			RASTERIZER_XBOX_CALL(422, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_LINELIST));
			break;
		case _primitive_type_line_strip:
			RASTERIZER_XBOX_CALL(426, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_LINESTRIP));
			break;
		case _primitive_type_triangle_list:
			RASTERIZER_XBOX_CALL(430, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLELIST));
			break;
		case _primitive_type_quad_list:
			RASTERIZER_XBOX_CALL(434, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST));
			break;
		default:
			match_unreachable(THIS_FILE, 438);
			break;
		}

		rasterizer_debug_globals_primitive_type= primitive_type;
	}
}

static void rasterizer_debug_primitive_end(void)
{
	bool success= true;

	if (rasterizer_debug_globals_primitive_type != _primitive_type_none)
	{
		real const k_one= 1.0f;

		RASTERIZER_XBOX_CALL(461, IDirect3DDevice8_End(global_d3d_device));
		RASTERIZER_XBOX_CALL(462, IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_LINEWIDTH, *(long *)&k_one));
		rasterizer_debug_globals_primitive_type= _primitive_type_none;
	}
}

#else

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- code */

void rasterizer_debug_linestrip_screenspace(point2d const *points, short point_count, real_argb_color const *color)
{
}

void rasterizer_debug_draw_meter(real_rectangle2d const *bounds, real warning_value, real maximum_value, real value, char const *label)
{
}

void rasterizer_debug_end_screenspace(void)
{
	global_d3d_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	global_d3d_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
}

#endif // _XBOX
