/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game_globals.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_dynamic_geometry.cpp"

/* NV2A pushbuffer methods. */
enum
{
	_pushbuffer_method_set_begin_end = 0x17FC,
	_pushbuffer_method_inline_array = 0x1818,
	_pushbuffer_flag_no_increment = 0x40000000,
	_pushbuffer_count_shift = 18
};

enum
{
	k_maximum_pushbuffer_dword_count = 2048,
	k_maximum_draw_primitive_up_data_size = 8192
};

/* ---------- prototypes */

void rasterizer_dynamic_geometry_initialize(void);
void rasterizer_dynamic_geometry_frame_begin(void);
long rasterizer_dynamic_geometry_temporary_fastpath_new(long primitive_type, long vertex_declaration_index, long vertex_size, long vertex_count, long index_count);
void *rasterizer_dynamic_geometry_get_vertex_buffer_data(long geometry_index);
void rasterizer_dynamic_geometry_lock_vertex_buffer(long geometry_index);
void rasterizer_dynamic_geometry_unlock_vertex_buffer(long geometry_index);
bool rasterizer_dynamic_geometry_draw(long geometry_index);
bool rasterizer_dynamic_geometry_draw_subset(long geometry_index, long first_vertex_index, long vertex_count);
bool rasterizer_dynamic_geometry_draw_indexed(long geometry_index, unsigned short *indices, long first_index, long index_count, bool unused);
bool rasterizer_dynamic_geometry_draw_indexed_submit(long geometry_index, long index_count, unsigned short *indices);
bool rasterizer_dynamic_geometry_delete(long geometry_index);
bool rasterizer_dynamic_geometry_build_vertices_default(void *data, unsigned long size, void *context);

static long primitive_count_from_vertex_count(long primitive_type, long vertex_count);

/* ---------- globals */

static D3DPRIMITIVETYPE const rasterizer_dynamic_geometry_d3d_primitive_types[k_number_of_rasterizer_dynamic_geometry_primitive_types]=
{
	D3DPT_POINTLIST,
	D3DPT_LINELIST,
	D3DPT_TRIANGLELIST,
	D3DPT_QUADLIST,
	D3DPT_TRIANGLESTRIP
};

/* ---------- public code */

void rasterizer_dynamic_geometry_initialize(void)
{
}

void rasterizer_dynamic_geometry_frame_begin(void)
{
	match_vassert(THIS_FILE, 103, false, "anyone using this? (rasterizer_dynamic_geometry_frame_begin)");
}

long rasterizer_dynamic_geometry_temporary_fastpath_new(
	long primitive_type,
	long vertex_declaration_index,
	long vertex_size,
	long vertex_count,
	long index_count)
{
	long geometry_index;

	match_vassert(THIS_FILE, 118, false, "anyone using this? (rasterizer_dynamic_geometry_temporary_fastpath_new)");
	geometry_index= NONE;

	return geometry_index;
}

long rasterizer_dynamic_geometry_new(
	long type,
	long usage,
	long primitive_type,
	long vertex_declaration_index,
	long vertex_size,
	long vertex_count,
	dynamic_geometry_builder vertex_builder,
	long index_count,
	dynamic_geometry_builder index_builder,
	void *data)
{
	bool success= true;
	long geometry_index= NONE;

	match_assert(THIS_FILE, 178, type>=0 && type<k_number_of_rasterizer_dynamic_geometry_types);
	match_assert(THIS_FILE, 179, usage>=0 && usage<k_number_of_rasterizer_dynamic_geometry_usages);
	match_assert(THIS_FILE, 180, primitive_type>=0 && primitive_type<k_number_of_rasterizer_dynamic_geometry_primitive_types);
	match_assert(THIS_FILE, 181, vertex_count>0 && vertex_count<=UNSIGNED_SHORT_MAX);
	match_assert(THIS_FILE, 182, index_count>=0 && index_count<=UNSIGNED_SHORT_MAX);
	match_assert(THIS_FILE, 183, vertex_builder);
	match_assert(THIS_FILE, 184, vertex_size==rasterizer_vertex_get_stride_from_declaration(rasterizer_vertex_get_declaration(vertex_declaration_index)));
	match_assert(THIS_FILE, 185, vertex_size>0 && vertex_size<=UNSIGNED_CHAR_MAX);

	if (type==_rasterizer_dynamic_geometry_type_immediate)
	{
		bool const use_draw_primitive_up= false;

		if (use_draw_primitive_up)
		{
			DWORD vertices[k_maximum_draw_primitive_up_data_size/sizeof(DWORD)];

			if (vertex_count*vertex_size<sizeof(vertices))
			{
				vertex_builder(vertices, vertex_size*vertex_count, data);
				IDirect3DDevice8_DrawPrimitiveUP(global_d3d_device, rasterizer_dynamic_geometry_d3d_primitive_types[primitive_type],
					primitive_count_from_vertex_count(primitive_type, vertex_count), vertices, vertex_size);
			}
			else
			{
				static bool first_time= true;

				if (first_time)
				{
					first_time= false;
					error(_error_silent, "DrawPrimitiveUP was given too much data to swallow, skipping");
				}
			}
		}
		else
		{
			long const k_pushbuffer_overhead_dword_count= 5;
			long pushbuffer_vertex_dword_count= vertex_size*vertex_count/sizeof(DWORD);
			DWORD *pushbuffer_data;

			match_assert(THIS_FILE, 228, vertex_size>=sizeof(DWORD)*2);
			match_assert(THIS_FILE, 231, !(vertex_size&3));
			match_assert(THIS_FILE, 232, usage==_rasterizer_dynamic_geometry_usage_raw_primitives);
			match_assert(THIS_FILE, 233, index_count==0);

			if (pushbuffer_vertex_dword_count + k_pushbuffer_overhead_dword_count<k_maximum_pushbuffer_dword_count)
			{
				HRESULT hr;

				rasterizer_synchronize_textures();

				DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_BeginPush(global_d3d_device, pushbuffer_vertex_dword_count + k_pushbuffer_overhead_dword_count, &pushbuffer_data)", 239);
				hr= IDirect3DDevice8_BeginPush(global_d3d_device, pushbuffer_vertex_dword_count + k_pushbuffer_overhead_dword_count, &pushbuffer_data);
				xbox_memory_consumer_end();
				success= success && SUCCEEDED(hr);
				if (!success)
				{
					rasterizer_error(hr, "IDirect3DDevice8_BeginPush(global_d3d_device, pushbuffer_vertex_dword_count + k_pushbuffer_overhead_dword_count, &pushbuffer_data)");
				}

				if (success)
				{
					HRESULT end_hr;

					*pushbuffer_data++= (1<<_pushbuffer_count_shift) + _pushbuffer_method_set_begin_end;
					*pushbuffer_data++= rasterizer_dynamic_geometry_d3d_primitive_types[primitive_type];
					*pushbuffer_data++= (pushbuffer_vertex_dword_count<<_pushbuffer_count_shift) + (_pushbuffer_flag_no_increment + _pushbuffer_method_inline_array);
					vertex_builder(pushbuffer_data, vertex_size*vertex_count, data);
					pushbuffer_data+= pushbuffer_vertex_dword_count;
					*pushbuffer_data++= (1<<_pushbuffer_count_shift) + _pushbuffer_method_set_begin_end;
					*pushbuffer_data++= 0;

					DEBUG_XBOX_MEMORY_CONSUMER("IDirect3DDevice8_EndPush(global_d3d_device, pushbuffer_data)", 259);
					end_hr= IDirect3DDevice8_EndPush(global_d3d_device, pushbuffer_data);
					xbox_memory_consumer_end();
					success= success && SUCCEEDED(end_hr);
					if (!success)
					{
						rasterizer_error(end_hr, "IDirect3DDevice8_EndPush(global_d3d_device, pushbuffer_data)");
					}
				}
			}
			else
			{
				static bool first_time= true;

				if (first_time)
				{
					first_time= false;
					error(_error_silent, "BeginPush was given too much data to swallow, skipping");
				}
			}
		}
	}
	else if (type==_rasterizer_dynamic_geometry_type_temporary)
	{
		match_vassert(THIS_FILE, 276, false, "anyone using this? (rasterizer_dynamic_geometry_new, type==_rasterizer_dynamic_geometry_type_temporary");
	}
	else if (type==_rasterizer_dynamic_geometry_type_persistent)
	{
		match_vassert(THIS_FILE, 327, false, "not supported yet");
	}
	else
	{
		match_unreachable(THIS_FILE, 331);
	}

	return geometry_index;
}

void *rasterizer_dynamic_geometry_get_vertex_buffer_data(
	long geometry_index)
{
	match_vassert(THIS_FILE, 339, false, "anyone using this? (rasterizer_dynamic_geometry_get_vertex_buffer_data)");

	return NULL;
}

void rasterizer_dynamic_geometry_lock_vertex_buffer(
	long geometry_index)
{
	match_vassert(THIS_FILE, 353, false, "anyone using this? (rasterizer_dynamic_geometry_lock_vertex_buffer)");
}

void rasterizer_dynamic_geometry_unlock_vertex_buffer(
	long geometry_index)
{
	match_vassert(THIS_FILE, 370, false, "anyone using this? (rasterizer_dynamic_geometry_unlock_vertex_buffer)");
}

bool rasterizer_dynamic_geometry_draw(
	long geometry_index)
{
	bool result= false;

	match_vassert(THIS_FILE, 386, false, "anyone using this? (rasterizer_dynamic_geometry_draw)");

	return result;
}

bool rasterizer_dynamic_geometry_draw_subset(
	long geometry_index,
	long first_vertex_index,
	long vertex_count)
{
	bool result= false;

	match_vassert(THIS_FILE, 404, false, "anyone using this? (rasterizer_dynamic_geometry_draw_subset)");

	return result;
}

void rasterizer_dynamic_geometry_submit_shaders(
	long shader_index,
	long implementation_index,
	long level_of_detail,
	long layer_index,
	long pass_index)
{
	long resolved_shader_index= shader_index==NONE ? global_rasterizer_data->default_shader.index : shader_index;
	long vertex_shader_index= shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, implementation_index)->vertex_shader_index;

	rasterizer_shader_submit(resolved_shader_index, level_of_detail, layer_index, pass_index, implementation_index, 640.0f);
	rasterizer_submit_geometry_vertex_shader(vertex_shader_index, 0, 0);
}

bool rasterizer_dynamic_geometry_draw_indexed(
	long geometry_index,
	unsigned short *indices,
	long first_index,
	long index_count,
	bool unused)
{
	bool result= false;

	match_vassert(THIS_FILE, 451, false, "anyone using this? (rasterizer_dynamic_geometry_draw_indexed)");

	return result;
}

bool rasterizer_dynamic_geometry_draw_indexed_submit(
	long geometry_index,
	long index_count,
	unsigned short *indices)
{
	return false;
}

bool rasterizer_dynamic_geometry_delete(
	long geometry_index)
{
	return false;
}

bool rasterizer_dynamic_geometry_build_vertices_default(
	void *data,
	unsigned long size,
	void *context)
{
	match_assert(THIS_FILE, 519, data);
	match_assert(THIS_FILE, 520, context);

	csmemcpy(data, context, size);

	return true;
}

/* ---------- private code */

static long primitive_count_from_vertex_count(
	long primitive_type,
	long vertex_count)
{
	long primitive_count= 0;

	switch (primitive_type)
	{
	case _rasterizer_dynamic_geometry_primitive_type_point_list:
		primitive_count= vertex_count;
		break;
	case _rasterizer_dynamic_geometry_primitive_type_line_list:
		primitive_count= vertex_count/2;
		break;
	case _rasterizer_dynamic_geometry_primitive_type_triangle_list:
		primitive_count= vertex_count/3;
		break;
	case _rasterizer_dynamic_geometry_primitive_type_quad_list:
		primitive_count= vertex_count/4;
		break;
	case _rasterizer_dynamic_geometry_primitive_type_triangle_strip:
		primitive_count= vertex_count - 2;
		break;
	default:
		match_unreachable(THIS_FILE, 552);
	}

	return primitive_count;
}
