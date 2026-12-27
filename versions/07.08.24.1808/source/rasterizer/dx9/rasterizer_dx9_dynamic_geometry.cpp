/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "shaders/shader_postprocess_definitions.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_dynamic_geometry.cpp"

enum
{
	k_maximum_draw_primitive_up_data_size = 8192,
	k_maximum_pushbuffer_dword_count = 2048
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
		bool const use_draw_primitive_up= true;

		if (use_draw_primitive_up)
		{
			DWORD temp_storage[k_maximum_draw_primitive_up_data_size/sizeof(DWORD)];

			if (vertex_count*vertex_size<sizeof(temp_storage))
			{
				vertex_builder(temp_storage, vertex_size*vertex_count, data);
				rasterizer_submit_primitive_up(rasterizer_dynamic_geometry_d3d_primitive_types[primitive_type],
					primitive_count_from_vertex_count(primitive_type, vertex_count), temp_storage, vertex_size);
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

			match_assert(THIS_FILE, 231, vertex_size>=sizeof(DWORD)*2);
			match_assert(THIS_FILE, 234, !(vertex_size&3));
			match_assert(THIS_FILE, 235, usage==_rasterizer_dynamic_geometry_usage_raw_primitives);
			match_assert(THIS_FILE, 236, index_count==0);

			if (pushbuffer_vertex_dword_count + k_pushbuffer_overhead_dword_count<k_maximum_pushbuffer_dword_count)
			{
				/* there is no push buffer */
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
	}
	else if (type==_rasterizer_dynamic_geometry_type_persistent)
	{
		match_vassert(THIS_FILE, 331, false, "not supported yet");
	}
	else
	{
		match_unreachable(THIS_FILE, 335);
	}

	return geometry_index;
}

void *rasterizer_dynamic_geometry_get_vertex_buffer_data(
	long geometry_index)
{
	match_vassert(THIS_FILE, 343, false, "anyone using this? (rasterizer_dynamic_geometry_get_vertex_buffer_data)");

	return NULL;
}

void rasterizer_dynamic_geometry_lock_vertex_buffer(
	long geometry_index)
{
	match_vassert(THIS_FILE, 357, false, "anyone using this? (rasterizer_dynamic_geometry_lock_vertex_buffer)");
}

void rasterizer_dynamic_geometry_unlock_vertex_buffer(
	long geometry_index)
{
	match_vassert(THIS_FILE, 374, false, "anyone using this? (rasterizer_dynamic_geometry_unlock_vertex_buffer)");
}

bool rasterizer_dynamic_geometry_draw(
	long geometry_index)
{
	bool result= false;

	match_vassert(THIS_FILE, 390, false, "anyone using this? (rasterizer_dynamic_geometry_draw)");

	return result;
}

bool rasterizer_dynamic_geometry_draw_subset(
	long geometry_index,
	long first_vertex_index,
	long vertex_count)
{
	bool result= false;

	match_vassert(THIS_FILE, 408, false, "anyone using this? (rasterizer_dynamic_geometry_draw_subset)");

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

	match_vassert(THIS_FILE, 458, false, "anyone using this? (rasterizer_dynamic_geometry_draw_indexed)");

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
	match_assert(THIS_FILE, 528, data);
	match_assert(THIS_FILE, 529, context);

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
	case _rasterizer_dynamic_geometry_primitive_type_triangle_strip:
		primitive_count= vertex_count - 2;
		break;
	default:
		match_unreachable(THIS_FILE, 561);
	}

	return primitive_count;
}
