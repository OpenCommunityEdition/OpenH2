/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\dx8\\rasterizer_dx8_dynamic_geometry.cpp"

enum
{
	MAXIMUM_DYNAMIC_GEOMETRIES_PER_FRAME = 4096,
	MAXIMUM_DYNAMIC_VERTICES_PER_VERTEX_BUFFER = 32768
};

/* ---------- types */

struct rasterizer_dynamic_geometry
{
	short type;
	short usage;
	short primitive_type;
	byte vertex_declaration_index;
	byte vertex_size;
	word vertex_count;
	word index_count;
	long first_vertex_index;
};

/* ---------- prototypes */

bool rasterizer_dynamic_geometry_draw(long geometry_index);
bool rasterizer_dynamic_geometry_draw_subset(long geometry_index, long first_vertex_index, long vertex_count);

static long primitive_count_from_vertex_count(long primitive_type, long vertex_count);

/* ---------- globals */

/* There are no quads: they are drawn as triangle fans. */
static D3DPRIMITIVETYPE const d3d_primitive_types[k_number_of_rasterizer_dynamic_geometry_primitive_types]=
{
	D3DPT_POINTLIST,
	D3DPT_LINELIST,
	D3DPT_TRIANGLELIST,
	(D3DPRIMITIVETYPE)NONE,
	D3DPT_TRIANGLESTRIP
};

static struct
{
	rasterizer_dynamic_geometry geometries[MAXIMUM_DYNAMIC_GEOMETRIES_PER_FRAME];
	long geometry_count;
	IDirect3DVertexBuffer8 *vertex_buffers[NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS];
	long vertex_counts[NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS];
} dynamic_geometry_globals;

/* ---------- public code */

void rasterizer_dynamic_geometry_initialize(void)
{
	long vertex_declaration_index;

	for (vertex_declaration_index= 0; vertex_declaration_index<NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS; vertex_declaration_index++)
	{
		dynamic_geometry_globals.vertex_buffers[vertex_declaration_index]= NULL;
		dynamic_geometry_globals.vertex_counts[vertex_declaration_index]= 0;
	}
}

void rasterizer_dynamic_geometry_frame_begin(void)
{
	long vertex_declaration_index;

	for (vertex_declaration_index= 0; vertex_declaration_index<NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS; vertex_declaration_index++)
	{
		dynamic_geometry_globals.vertex_counts[vertex_declaration_index]= 0;
	}
	dynamic_geometry_globals.geometry_count= 0;
}

/* makes room for vertices that nobody has built yet */
long rasterizer_dynamic_geometry_allocate(long usage, long primitive_type, long vertex_declaration_index, long vertex_size, long vertex_count)
{
	bool success= true;
	long dynamic_geometry_index= NONE;

	match_assert(THIS_FILE, 117, usage>=0 && usage<k_number_of_rasterizer_dynamic_geometry_usages);
	match_assert(THIS_FILE, 118, primitive_type>=0 && primitive_type<k_number_of_rasterizer_dynamic_geometry_primitive_types);
	match_assert(THIS_FILE, 119, vertex_count>0 && vertex_count<=UNSIGNED_SHORT_MAX);

	match_assert(THIS_FILE, 120, vertex_size==rasterizer_vertex_get_stride_from_declaration(rasterizer_vertex_get_declaration(vertex_declaration_index)));
	match_assert(THIS_FILE, 121, vertex_size>0 && vertex_size<=UNSIGNED_CHAR_MAX);

	if (dynamic_geometry_globals.geometry_count<MAXIMUM_DYNAMIC_GEOMETRIES_PER_FRAME)
	{
		void *vertices= NULL;

		if (!dynamic_geometry_globals.vertex_buffers[vertex_declaration_index])
		{
			RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_CreateVertexBuffer(global_d3d_device, MAXIMUM_DYNAMIC_VERTICES_PER_VERTEX_BUFFER*vertex_size, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &dynamic_geometry_globals.vertex_buffers[vertex_declaration_index]), "CreateVertexBuffer");

			if (!success)
			{
				error(_error_silent, "couldn't create dynamic vertex buffer");
			}
		}

		if (vertex_count>MAXIMUM_DYNAMIC_VERTICES_PER_VERTEX_BUFFER - dynamic_geometry_globals.vertex_counts[vertex_declaration_index])
		{
			static bool first_time= true;

			if (first_time)
			{
				first_time= false;
				error(_error_silent, "###ERROR: rasterizer_dynamic_geometry_new ran out of vertices");
			}
		}
		else if (dynamic_geometry_globals.vertex_counts[vertex_declaration_index]==0)
		{
			RASTERIZER_DX8_CALL_STRING(IDirect3DVertexBuffer8_Lock(dynamic_geometry_globals.vertex_buffers[vertex_declaration_index], 0, vertex_count*vertex_size, (BYTE **)&vertices, D3DLOCK_DISCARD), "Lock");
		}
		else
		{
			RASTERIZER_DX8_CALL_STRING(IDirect3DVertexBuffer8_Lock(dynamic_geometry_globals.vertex_buffers[vertex_declaration_index], dynamic_geometry_globals.vertex_counts[vertex_declaration_index]*vertex_size, vertex_count*vertex_size, (BYTE **)&vertices, D3DLOCK_NOOVERWRITE), "Lock");
		}

		if (vertices)
		{
			rasterizer_dynamic_geometry *datum;

			dynamic_geometry_index= dynamic_geometry_globals.geometry_count++;
			datum= &dynamic_geometry_globals.geometries[dynamic_geometry_index];
			RASTERIZER_DX8_CALL_STRING(IDirect3DVertexBuffer8_Unlock(dynamic_geometry_globals.vertex_buffers[vertex_declaration_index]), "Unlock");

			datum->type= _rasterizer_dynamic_geometry_type_temporary;
			datum->vertex_count= (word)vertex_count;
			datum->usage= (short)usage;
			datum->primitive_type= (short)primitive_type;
			datum->vertex_declaration_index= (byte)vertex_declaration_index;
			datum->vertex_size= (byte)vertex_size;
			datum->first_vertex_index= dynamic_geometry_globals.vertex_counts[vertex_declaration_index];
			dynamic_geometry_globals.vertex_counts[vertex_declaration_index]+= vertex_count;
		}
	}

	return dynamic_geometry_index;
}

long rasterizer_dynamic_geometry_temporary_fastpath_new(long primitive_type, long vertex_declaration_index, long vertex_size, long vertex_count, long index_count)
{
	return 0;
}

long rasterizer_dynamic_geometry_new(long type, long usage, long primitive_type, long vertex_declaration_index, long vertex_size, long vertex_count, dynamic_geometry_builder vertex_builder, long index_count, dynamic_geometry_builder index_builder, void *data)
{
	bool success= true;
	long dynamic_geometry_index= NONE;

	match_assert(THIS_FILE, 219, type>=0 && type<k_number_of_rasterizer_dynamic_geometry_types);
	match_assert(THIS_FILE, 220, usage>=0 && usage<k_number_of_rasterizer_dynamic_geometry_usages);
	match_assert(THIS_FILE, 221, primitive_type>=0 && primitive_type<k_number_of_rasterizer_dynamic_geometry_primitive_types);
	match_assert(THIS_FILE, 222, vertex_count>0 && vertex_count<=UNSIGNED_SHORT_MAX);
	match_assert(THIS_FILE, 223, index_count>=0 && index_count<=UNSIGNED_SHORT_MAX);
	match_assert(THIS_FILE, 224, vertex_builder);

	match_assert(THIS_FILE, 225, vertex_size==rasterizer_vertex_get_stride_from_declaration(rasterizer_vertex_get_declaration(vertex_declaration_index)));
	match_assert(THIS_FILE, 226, vertex_size>0 && vertex_size<=UNSIGNED_CHAR_MAX);

	if (type==_rasterizer_dynamic_geometry_type_immediate)
	{
		rasterizer_dynamic_geometry_draw(rasterizer_dynamic_geometry_new(_rasterizer_dynamic_geometry_type_temporary, usage, primitive_type, vertex_declaration_index, vertex_size, vertex_count, vertex_builder, index_count, index_builder, data));
	}
	else if (type==_rasterizer_dynamic_geometry_type_temporary)
	{
		if (dynamic_geometry_globals.geometry_count<MAXIMUM_DYNAMIC_GEOMETRIES_PER_FRAME)
		{
			void *vertices= NULL;

			if (!dynamic_geometry_globals.vertex_buffers[vertex_declaration_index])
			{
				RASTERIZER_DX8_CALL_STRING(IDirect3DDevice8_CreateVertexBuffer(global_d3d_device, MAXIMUM_DYNAMIC_VERTICES_PER_VERTEX_BUFFER*vertex_size, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &dynamic_geometry_globals.vertex_buffers[vertex_declaration_index]), "CreateVertexBuffer");

				if (!success)
				{
					error(_error_silent, "couldn't create dynamic vertex buffer");
				}
			}

			long first_vertex_index= dynamic_geometry_globals.vertex_counts[vertex_declaration_index];

			if (vertex_count>MAXIMUM_DYNAMIC_VERTICES_PER_VERTEX_BUFFER - first_vertex_index)
			{
				static bool first_time= true;

				if (first_time)
				{
					first_time= false;
					error(_error_silent, "###ERROR: rasterizer_dynamic_geometry_new ran out of vertices");
				}
			}
			else if (first_vertex_index==0)
			{
				RASTERIZER_DX8_CALL_STRING(IDirect3DVertexBuffer8_Lock(dynamic_geometry_globals.vertex_buffers[vertex_declaration_index], 0, vertex_count*vertex_size, (BYTE **)&vertices, D3DLOCK_DISCARD), "Lock");
			}
			else
			{
				RASTERIZER_DX8_CALL_STRING(IDirect3DVertexBuffer8_Lock(dynamic_geometry_globals.vertex_buffers[vertex_declaration_index], first_vertex_index*vertex_size, vertex_count*vertex_size, (BYTE **)&vertices, D3DLOCK_NOOVERWRITE), "Lock");
			}

			if (vertices)
			{
				rasterizer_dynamic_geometry *datum;

				dynamic_geometry_index= dynamic_geometry_globals.geometry_count++;
				datum= &dynamic_geometry_globals.geometries[dynamic_geometry_index];
				vertex_builder(vertices, vertex_count*vertex_size, data);
				RASTERIZER_DX8_CALL_STRING(IDirect3DVertexBuffer8_Unlock(dynamic_geometry_globals.vertex_buffers[vertex_declaration_index]), "Unlock");

				datum->type= _rasterizer_dynamic_geometry_type_temporary;
				datum->vertex_count= (word)vertex_count;
				datum->usage= (short)usage;
				datum->primitive_type= (short)primitive_type;
				datum->vertex_declaration_index= (byte)vertex_declaration_index;
				datum->vertex_size= (byte)vertex_size;
				datum->first_vertex_index= dynamic_geometry_globals.vertex_counts[vertex_declaration_index];
				dynamic_geometry_globals.vertex_counts[vertex_declaration_index]+= vertex_count;
			}
		}
	}

	return dynamic_geometry_index;
}

bool rasterizer_dynamic_geometry_draw(long geometry_index)
{
	bool result= false;

	if (geometry_index>=0 && geometry_index<dynamic_geometry_globals.geometry_count)
	{
		rasterizer_dynamic_geometry *datum= &dynamic_geometry_globals.geometries[geometry_index];

		result= rasterizer_dynamic_geometry_draw_subset(geometry_index, 0, datum->vertex_count);
	}

	return result;
}

bool rasterizer_dynamic_geometry_draw_subset(long geometry_index, long first_vertex_index, long vertex_count)
{
	bool result= false;

	if (geometry_index>=0 && geometry_index<dynamic_geometry_globals.geometry_count)
	{
		rasterizer_dynamic_geometry *datum= &dynamic_geometry_globals.geometries[geometry_index];

		match_assert(THIS_FILE, 355, dynamic_geometry_globals.vertex_buffers[datum->vertex_declaration_index]!=NULL);

		IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, dynamic_geometry_globals.vertex_buffers[datum->vertex_declaration_index], datum->vertex_size);

		if (datum->primitive_type==_rasterizer_dynamic_geometry_primitive_type_quad_list)
		{
			long quad_index;
			long quad_count= datum->vertex_count/4;

			match_assert(THIS_FILE, 365, (datum->vertex_count&3)==0);

			for (quad_index= 0; quad_index<quad_count; quad_index++)
			{
				IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_TRIANGLEFAN, datum->first_vertex_index + quad_index*4 + first_vertex_index, 2);
			}
		}
		else
		{
			IDirect3DDevice8_DrawPrimitive(global_d3d_device, d3d_primitive_types[datum->primitive_type], datum->first_vertex_index + first_vertex_index,
				primitive_count_from_vertex_count(datum->primitive_type, datum->vertex_count));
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

void rasterizer_dynamic_geometry_submit_shaders(long shader_index, long implementation_index, long level_of_detail, long layer_index, long pass_index)
{
}

void rasterizer_dynamic_geometry_lock_vertex_buffer(long geometry_index)
{
}

void rasterizer_dynamic_geometry_unlock_vertex_buffer(long geometry_index)
{
}

bool rasterizer_dynamic_geometry_delete(long geometry_index)
{
	return false;
}

bool rasterizer_dynamic_geometry_build_vertices_default(void *data, unsigned long size, void *context)
{
	match_assert(THIS_FILE, 437, data);
	match_assert(THIS_FILE, 438, context);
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
	case _rasterizer_dynamic_geometry_primitive_type_triangle_strip:
		primitive_count= vertex_count - 2;
		break;
	default:
		match_unreachable(THIS_FILE, 468);
	}

	return primitive_count;
}
