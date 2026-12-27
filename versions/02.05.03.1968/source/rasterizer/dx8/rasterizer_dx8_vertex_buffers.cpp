/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_buffers.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\dx8\\rasterizer_dx8_vertex_buffers.cpp"

/* ---------- globals */

static rasterizer_vertex_buffer *current_lock_vertex_buffer= NULL;
static void *current_lock_data= NULL;
static long current_lock_offset= 0;
static long current_lock_size= 0;

/* ---------- public code */

bool rasterizer_vertex_buffer_offsets_available(void)
{
	return false;
}

bool rasterizer_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *out_buffer_size)
{
	bool success= true;
	long stride= rasterizer_vertex_buffer_get_stride(vertex_buffer);
	long lock_offset= first_vertex_index * stride + vertex_buffer->default_vertex_offset_bytes;
	long lock_size= vertex_count * stride;

	match_assert(THIS_FILE, 35, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 36, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));

	RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Lock((IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format, lock_offset, lock_size, (byte **)data, 0));
	if (!*data)
	{
		success= false;
	}
	if (!success)
	{
		*data= NULL;
	}

	current_lock_vertex_buffer= vertex_buffer;
	current_lock_data= *data;
	current_lock_offset= lock_offset;
	current_lock_size= lock_size;

	match_assert(THIS_FILE, 52, out_buffer_size);
	*out_buffer_size= vertex_count * stride;

	return success;
}

bool rasterizer_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer)
{
	bool success= true;

	match_assert(THIS_FILE, 63, vertex_buffer);
	match_assert(THIS_FILE, 64, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 67, current_lock_vertex_buffer==vertex_buffer);

	if (vertex_buffer->base_address)
	{
		csmemcpy((byte *)vertex_buffer->base_address + current_lock_offset, current_lock_data, current_lock_size);
	}

	RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Unlock((IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format));

	current_lock_vertex_buffer= NULL;
	current_lock_data= NULL;
	current_lock_offset= 0;
	current_lock_size= 0;

	return success;
}

bool rasterizer_vertex_buffer_allocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer, long vertex_count, long stride, long extra_size)
{
	bool success= true;

	match_assert(THIS_FILE, 97, vertex_buffer);

	if (vertex_count>0 && stride>0)
	{
		long size= vertex_count * stride + extra_size;

		vertex_buffer->base_address= match_malloc(THIS_FILE, 104, size);
		if (!vertex_buffer->base_address)
		{
			success= false;
		}
	}

	return success;
}

void rasterizer_vertex_buffer_deallocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer)
{
	match_assert(THIS_FILE, 117, vertex_buffer);

	if (vertex_buffer->base_address)
	{
		match_free(THIS_FILE, 120, vertex_buffer->base_address);
		vertex_buffer->base_address= NULL;
	}
}

void rasterizer_vertex_buffer_register(rasterizer_vertex_buffer *vertex_buffer, void *actual_vertex_data, bool block_until_not_busy)
{
	match_vassert(THIS_FILE, 132, false, "rasterizer_vertex_buffer_register not supported under dx8");
}

void rasterizer_vertex_buffer_apply_offset(rasterizer_vertex_buffer *vertex_buffer, long actual_vertex_offset_bytes, bool block_until_not_busy)
{
	match_vassert(THIS_FILE, 143, false, "rasterizer_vertex_buffer_apply_offset not supported under dx8");
}

void rasterizer_vertex_buffer_remove_offset(rasterizer_vertex_buffer *vertex_buffer)
{
	if (vertex_buffer->actual_vertex_offset_bytes > 0)
	{
		vertex_buffer->actual_vertex_offset_bytes= 0;
	}
}

long rasterizer_get_hardware_vertex_format(long type)
{
	long hardware_format= NONE;

	switch (type)
	{
	case _vertex_element_type_float1:
		hardware_format= D3DVSDT_FLOAT1;
		break;
	case _vertex_element_type_float2:
		hardware_format= D3DVSDT_FLOAT2;
		break;
	case _vertex_element_type_float3:
		hardware_format= D3DVSDT_FLOAT3;
		break;
	case _vertex_element_type_float4:
		hardware_format= D3DVSDT_FLOAT4;
		break;
	case _vertex_element_type_short2:
		hardware_format= D3DVSDT_SHORT2;
		break;
	case _vertex_element_type_short4:
		hardware_format= D3DVSDT_SHORT4;
		break;
	case _vertex_element_type_color:
		hardware_format= D3DVSDT_D3DCOLOR;
		break;
	default:
		match_unreachable(THIS_FILE, 200);
	}

	return hardware_format;
}

bool rasterizer_triangle_buffer_new(triangle_buffer *triangle_buffer, short type, long count, void const *triangles)
{
	bool success= true;
	IDirect3DIndexBuffer8 *d3d_index_buffer= NULL;
	void *index_buffer_data;
	long index_count= 0;
	long buffer_size;

	match_assert(THIS_FILE, 219, triangle_buffer);
	match_assert(THIS_FILE, 220, count>0);
	match_assert(THIS_FILE, 221, triangles);

	switch (type)
	{
	case _triangle_buffer_type_triangles:
		index_count= count * 3;
		break;
	case _triangle_buffer_type_precompiled_strip:
		index_count= count + 2;
		break;
	default:
		match_unreachable(THIS_FILE, 232);
	}
	buffer_size= index_count * sizeof(word);

	triangle_buffer->type= type;
	triangle_buffer->count= count;
	triangle_buffer->hardware_format= NULL;

	if (global_d3d_device)
	{
		success= rasterizer_allocate_index_buffer(index_count, sizeof(word), (void **)&d3d_index_buffer);
		if (success)
		{
			RASTERIZER_DX8_CALL(IDirect3DIndexBuffer8_Lock(d3d_index_buffer, 0, buffer_size, (unsigned char**)&index_buffer_data, 0));
			if (!index_buffer_data)
			{
				success= false;
			}
			if (!success)
			{
				index_buffer_data= NULL;
			}
		}

		if (success)
		{
			csmemcpy(index_buffer_data, triangles, buffer_size);
			RASTERIZER_DX8_CALL(IDirect3DIndexBuffer8_Unlock(d3d_index_buffer));

			triangle_buffer->triangles= triangles;
			triangle_buffer->hardware_format= d3d_index_buffer;
		}
		else
		{
			csmemset(triangle_buffer, 0, sizeof(*triangle_buffer));
			error(_error_silent, "### ERROR failed to create triangle buffer hardware format");
		}
	}

	return success;
}

void rasterizer_triangle_buffer_delete(triangle_buffer *triangle_buffer)
{
	if (triangle_buffer && triangle_buffer->hardware_format)
	{
		rasterizer_deallocate_index_buffer(triangle_buffer->hardware_format);
		triangle_buffer->hardware_format= NULL;
	}
}

void rasterizer_index_buffer_delete(void *index_buffer)
{
	if (index_buffer)
	{
		rasterizer_deallocate_index_buffer(index_buffer);
	}
}
