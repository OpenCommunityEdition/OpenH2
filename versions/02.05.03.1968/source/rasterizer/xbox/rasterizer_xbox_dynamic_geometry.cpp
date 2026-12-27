/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_dynamic_geometry.cpp"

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
	MAXIMUM_DYNAMIC_GEOMETRIES_PER_FRAME = 4096
};

enum
{
	k_maximum_pushbuffer_dword_count = 2048,
	k_maximum_draw_primitive_up_data_size = 8192
};

/* ---------- structures */

struct rasterizer_dynamic_geometry
{
	short type;
	short usage;
	short primitive_type;
	short unused;
	long vertex_declaration_index;
	long vertex_count;
	long index_count;
	long vertex_designator;
	long index_designator;
	long vertex_buffer_index;
};

/* ---------- prototypes */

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

static struct
{
	rasterizer_dynamic_geometry geometries[MAXIMUM_DYNAMIC_GEOMETRIES_PER_FRAME];
	long geometry_count;
} rasterizer_dynamic_geometry_globals;

/* ---------- public code */

void rasterizer_dynamic_geometry_initialize(void)
{
}

void rasterizer_dynamic_geometry_frame_begin(void)
{
	rasterizer_dynamic_geometry_globals.geometry_count= 0;
}

long rasterizer_dynamic_geometry_new(long type, long usage, long primitive_type, long vertex_declaration_index, long vertex_count, dynamic_geometry_builder vertex_builder, long index_count, dynamic_geometry_builder index_builder, void *data)
{
	bool success= true;
	long dynamic_geometry_index= NONE;

	match_assert(THIS_FILE, 100, type>=0 && type<k_number_of_rasterizer_dynamic_geometry_types);
	match_assert(THIS_FILE, 101, usage>=0 && usage<k_number_of_rasterizer_dynamic_geometry_usages);
	match_assert(THIS_FILE, 102, primitive_type>=0 && primitive_type<k_number_of_rasterizer_dynamic_geometry_primitive_types);
	match_assert(THIS_FILE, 103, vertex_count>0);
	match_assert(THIS_FILE, 104, vertex_builder);

	long vertex_size= rasterizer_vertex_get_stride_from_declaration(rasterizer_vertex_get_declaration(vertex_declaration_index));

	match_assert(THIS_FILE, 107, vertex_size>0);

	if (type==_rasterizer_dynamic_geometry_type_immediate)
	{
		bool const use_draw_primitive_up= false;

		if (use_draw_primitive_up)
		{
			DWORD vertices[k_maximum_draw_primitive_up_data_size/sizeof(DWORD)];

			if (vertex_count*vertex_size<sizeof(vertices))
			{
				rasterizer_synchronize_textures();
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

			match_assert(THIS_FILE, 146, vertex_size>=sizeof(DWORD)*2);
			match_assert(THIS_FILE, 149, !(vertex_size&3));
			match_assert(THIS_FILE, 150, usage==_rasterizer_dynamic_geometry_usage_raw_primitives);
			match_assert(THIS_FILE, 151, index_count==0);

			if (pushbuffer_vertex_dword_count + k_pushbuffer_overhead_dword_count<k_maximum_pushbuffer_dword_count)
			{
				rasterizer_synchronize_textures();

				RASTERIZER_XBOX_CALL(157, IDirect3DDevice8_BeginPush(global_d3d_device, pushbuffer_vertex_dword_count + k_pushbuffer_overhead_dword_count, &pushbuffer_data));

				if (success)
				{
					*pushbuffer_data++= (1<<_pushbuffer_count_shift) + _pushbuffer_method_set_begin_end;
					*pushbuffer_data++= rasterizer_dynamic_geometry_d3d_primitive_types[primitive_type];
					*pushbuffer_data++= (pushbuffer_vertex_dword_count<<_pushbuffer_count_shift) + (_pushbuffer_flag_no_increment + _pushbuffer_method_inline_array);
					vertex_builder(pushbuffer_data, vertex_size*vertex_count, data);
					pushbuffer_data+= pushbuffer_vertex_dword_count;
					*pushbuffer_data++= (1<<_pushbuffer_count_shift) + _pushbuffer_method_set_begin_end;
					*pushbuffer_data++= 0;

					RASTERIZER_XBOX_CALL(177, IDirect3DDevice8_EndPush(global_d3d_device, pushbuffer_data));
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
		if (rasterizer_dynamic_geometry_globals.geometry_count<MAXIMUM_DYNAMIC_GEOMETRIES_PER_FRAME
			&& rasterizer_memory_bytes_remaining(_rasterizer_memory_pool_GPU)>=vertex_count*vertex_size)
		{
			long index_designator= NONE;
			long vertex_designator= rasterizer_memory_allocate(_rasterizer_memory_pool_GPU, vertex_count, vertex_size);

			if (vertex_designator!=NONE)
			{
				long vertex_buffer_index= rasterizer_memory_allocate_vertex_buffer(vertex_declaration_index, vertex_count, vertex_designator, 0);
				bool indexed= usage==_rasterizer_dynamic_geometry_usage_indexed_primitives && index_count>0 && index_builder;

				if (indexed)
				{
					index_designator= rasterizer_memory_allocate(_rasterizer_memory_pool_CPU, index_count, sizeof(word));
				}

				if (vertex_buffer_index!=NONE && (!indexed || index_designator!=NONE))
				{
					rasterizer_dynamic_geometry *geometry;

					dynamic_geometry_index= rasterizer_dynamic_geometry_globals.geometry_count++;
					geometry= &rasterizer_dynamic_geometry_globals.geometries[dynamic_geometry_index];
					geometry->type= (short)type;
					geometry->usage= (short)usage;
					geometry->vertex_count= vertex_count;
					geometry->primitive_type= (short)primitive_type;
					geometry->vertex_declaration_index= vertex_declaration_index;
					geometry->vertex_designator= vertex_designator;
					geometry->vertex_buffer_index= vertex_buffer_index;

					vertex_builder(rasterizer_memory_get_vertex_buffer_data(geometry->vertex_buffer_index), vertex_size*vertex_count, data);
					if (indexed)
					{
						index_builder(rasterizer_memory_get(index_designator), index_count*sizeof(word), data);
					}
				}
			}
		}
	}
	else if (type==_rasterizer_dynamic_geometry_type_persistent)
	{
		match_vassert(THIS_FILE, 241, false, "not supported yet");
	}
	else
	{
		match_unreachable(THIS_FILE, 245);
	}

	return dynamic_geometry_index;
}

bool rasterizer_dynamic_geometry_draw(long geometry_index)
{
	bool result= false;

	if (geometry_index>=0 && geometry_index<rasterizer_dynamic_geometry_globals.geometry_count)
	{
		rasterizer_dynamic_geometry *geometry= &rasterizer_dynamic_geometry_globals.geometries[geometry_index];

		result= rasterizer_dynamic_geometry_draw_subset(geometry_index, 0, geometry->vertex_count);
	}

	return result;
}

bool rasterizer_dynamic_geometry_draw_subset(long geometry_index, long first_vertex_index, long vertex_count)
{
	bool result= false;

	if (geometry_index>=0 && geometry_index<rasterizer_dynamic_geometry_globals.geometry_count)
	{
		rasterizer_dynamic_geometry *geometry= &rasterizer_dynamic_geometry_globals.geometries[geometry_index];
		rasterizer_vertex_buffer *vertex_buffer= rasterizer_memory_get_vertex_buffer(geometry->vertex_buffer_index);

		if (vertex_buffer)
		{
			rasterizer_submit_vertex_buffer(vertex_buffer);
			rasterizer_submit_stream_and_declaration_flush();
			rasterizer_synchronize_textures();
			global_d3d_device->DrawPrimitive(rasterizer_dynamic_geometry_d3d_primitive_types[geometry->primitive_type], first_vertex_index,
				primitive_count_from_vertex_count(geometry->primitive_type, vertex_count));
			global_d3d_device->SetVertexShaderInput(0, 0, NULL);
			result= true;
		}
	}

	return result;
}

bool rasterizer_dynamic_geometry_draw_indexed(long geometry_index, long first_index, long index_count)
{
	return false;
}

bool rasterizer_dynamic_geometry_draw_indexed_submit(long geometry_index, long index_count, unsigned short *indices)
{
	return false;
}

bool rasterizer_dynamic_geometry_delete(long geometry_index)
{
	return false;
}

bool rasterizer_dynamic_geometry_build_vertices_default(void *data, unsigned long size, void *context)
{
	match_assert(THIS_FILE, 319, data);
	match_assert(THIS_FILE, 320, context);

	csmemcpy(data, context, size);

	return true;
}

/* ---------- private code */

static long primitive_count_from_vertex_count(long primitive_type, long vertex_count)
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
		match_unreachable(THIS_FILE, 352);
	}

	return primitive_count;
}
