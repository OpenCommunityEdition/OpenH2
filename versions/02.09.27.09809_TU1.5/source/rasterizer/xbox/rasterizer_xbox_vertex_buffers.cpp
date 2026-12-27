/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_buffers.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_vertex_buffers.cpp"

enum e_triangle_buffer_type
{
	_triangle_buffer_type_triangles= 0,
	_triangle_buffer_type_precompiled_strip,

	k_number_of_triangle_buffer_types
};

/* ---------- macros */

#define D3DCALL(success, call, line) \
	{ \
		HRESULT result; \
		DEBUG_XBOX_MEMORY_CONSUMER(#call, line); \
		result= (call); \
		xbox_memory_consumer_end(); \
		(success)= (success) && SUCCEEDED(result); \
		if (!(success)) \
		{ \
			rasterizer_error(result, #call); \
		} \
	}

/* ---------- structures */

struct triangle_buffer
{
	short type;
	long count;
	void const *triangles;
	void *hardware_format;
};

/* ---------- prototypes */

void rasterizer_vertex_buffer_deallocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer);
void rasterizer_vertex_buffer_remove_offset(rasterizer_vertex_buffer *vertex_buffer);
bool rasterizer_triangle_buffer_new(triangle_buffer *triangle_buffer, short type, long count, void const *triangles);
void rasterizer_triangle_buffer_delete(triangle_buffer *triangle_buffer);
void rasterizer_index_buffer_delete(void *index_buffer);

/* ---------- public code */

bool rasterizer_vertex_buffer_lock(
	rasterizer_vertex_buffer *vertex_buffer,
	long first_vertex_index,
	long vertex_count,
	void **data,
	long *out_buffer_size)
{
	bool success= true;
	long lock_offset;
	long lock_size;

	match_assert(THIS_FILE, 27, vertex_buffer);
	match_assert(THIS_FILE, 28, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 29, vertex_buffer->stride>0);
	match_assert(THIS_FILE, 30, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));

	lock_offset= vertex_buffer->stride * first_vertex_index + vertex_buffer->default_vertex_offset_bytes;
	lock_size= vertex_buffer->stride * vertex_count;

	rasterizer_profile_vertex_buffer_lock_begin(vertex_buffer, lock_offset, lock_size);
	D3DCALL(success, IDirect3DVertexBuffer8_Lock((D3DVertexBuffer *)vertex_buffer->hardware_format, lock_offset, lock_size, (byte **)data, 0), 41);
	if (!*data)
	{
		success= false;
	}
	if (!success)
	{
		*data= NULL;
	}
	rasterizer_profile_vertex_buffer_locked_hardware_address(vertex_buffer, *data);

	match_assert(THIS_FILE, 47, out_buffer_size);
	*out_buffer_size= vertex_buffer->stride * vertex_count;

	return success;
}

bool rasterizer_vertex_buffer_unlock(
	rasterizer_vertex_buffer *vertex_buffer)
{
	bool success= true;

	match_assert(THIS_FILE, 58, vertex_buffer);
	match_assert(THIS_FILE, 59, vertex_buffer->hardware_format);

	D3DCALL(success, IDirect3DVertexBuffer8_Unlock((D3DVertexBuffer *)vertex_buffer->hardware_format), 61);
	rasterizer_profile_vertex_buffer_lock_end(vertex_buffer);

	return success;
}

bool rasterizer_vertex_buffer_allocate_cpu_access(
	rasterizer_vertex_buffer *vertex_buffer,
	long vertex_count,
	long stride,
	long extra_size)
{
	bool success= true;
	void *data= NULL;
	long expected_buffer_size= 0;

	match_assert(THIS_FILE, 77, vertex_buffer);

	success= success && rasterizer_vertex_buffer_lock(vertex_buffer, 0, vertex_count, &data, &expected_buffer_size);
	if (success)
	{
		match_assert(THIS_FILE, 90, data);
		match_assert(THIS_FILE, 91, expected_buffer_size==vertex_count*stride);

		vertex_buffer->base_address= data;
		success= success && rasterizer_vertex_buffer_unlock(vertex_buffer);
	}

	return success;
}

void rasterizer_vertex_buffer_deallocate_cpu_access(
	rasterizer_vertex_buffer *vertex_buffer)
{
	match_assert(THIS_FILE, 108, vertex_buffer);

	vertex_buffer->base_address= NULL;
}

bool rasterizer_vertex_buffer_in_use(
	rasterizer_vertex_buffer *vertex_buffer)
{
	bool in_use= false;

	if (vertex_buffer->hardware_format)
	{
		in_use= IDirect3DVertexBuffer8_IsBusy((D3DVertexBuffer *)vertex_buffer->hardware_format) > 0;
	}

	return in_use;
}

void rasterizer_vertex_buffer_block_until_idle(
	rasterizer_vertex_buffer *vertex_buffer)
{
	if (vertex_buffer->hardware_format)
	{
		IDirect3DVertexBuffer8_BlockUntilNotBusy((D3DVertexBuffer *)vertex_buffer->hardware_format);
	}
}

void rasterizer_vertex_buffer_register(
	rasterizer_vertex_buffer *vertex_buffer,
	void *actual_vertex_data,
	bool block_until_not_busy)
{
	D3DVertexBuffer *d3d_vertex_buffer;

	match_assert(THIS_FILE, 145, vertex_buffer);
	match_assert(THIS_FILE, 146, actual_vertex_data);

	d3d_vertex_buffer= (D3DVertexBuffer *)vertex_buffer->hardware_format;
	match_assert(THIS_FILE, 148, d3d_vertex_buffer);

	if (block_until_not_busy && d3d_vertex_buffer->Data)
	{
		IDirect3DVertexBuffer8_BlockUntilNotBusy(d3d_vertex_buffer);
	}

	vertex_buffer->base_address= (byte *)actual_vertex_data - vertex_buffer->actual_vertex_offset_bytes;
	d3d_vertex_buffer->Common= D3DCOMMON_TYPE_VERTEXBUFFER | 1;
	d3d_vertex_buffer->Data= (DWORD)actual_vertex_data - vertex_buffer->actual_vertex_offset_bytes;
	d3d_vertex_buffer->D3DResource::Lock= 0;
	IDirect3DVertexBuffer8_Register(d3d_vertex_buffer, NULL);
}

bool rasterizer_vertex_buffer_offsets_available(
	void)
{
	return true;
}

void rasterizer_vertex_buffer_apply_offset(
	rasterizer_vertex_buffer *vertex_buffer,
	long actual_vertex_offset_bytes,
	bool block_until_not_busy)
{
	D3DVertexBuffer *d3d_vertex_buffer;

	match_assert(THIS_FILE, 183, vertex_buffer);
	match_assert(THIS_FILE, 184, actual_vertex_offset_bytes>0);

	d3d_vertex_buffer= (D3DVertexBuffer *)vertex_buffer->hardware_format;
	match_assert(THIS_FILE, 186, d3d_vertex_buffer);

	if (block_until_not_busy && d3d_vertex_buffer->Data)
	{
		IDirect3DVertexBuffer8_BlockUntilNotBusy(d3d_vertex_buffer);
	}

	match_assert(THIS_FILE, 194, vertex_buffer->actual_vertex_offset_bytes==0);
	vertex_buffer->actual_vertex_offset_bytes= actual_vertex_offset_bytes;
	if (vertex_buffer->base_address)
	{
		vertex_buffer->base_address= (byte *)vertex_buffer->base_address - vertex_buffer->actual_vertex_offset_bytes;
	}
	d3d_vertex_buffer->Data= d3d_vertex_buffer->Data - vertex_buffer->actual_vertex_offset_bytes;
}

void rasterizer_vertex_buffer_remove_offset(
	rasterizer_vertex_buffer *vertex_buffer)
{
	match_assert(THIS_FILE, 211, vertex_buffer);
	match_assert(THIS_FILE, 212, vertex_buffer->hardware_format);

	if (vertex_buffer->actual_vertex_offset_bytes > 0)
	{
		D3DVertexBuffer *d3d_vertex_buffer= (D3DVertexBuffer *)vertex_buffer->hardware_format;

		if (vertex_buffer->base_address)
		{
			vertex_buffer->base_address= (byte *)vertex_buffer->base_address + vertex_buffer->actual_vertex_offset_bytes;
		}
		d3d_vertex_buffer->Data= d3d_vertex_buffer->Data + vertex_buffer->actual_vertex_offset_bytes;
		vertex_buffer->actual_vertex_offset_bytes= 0;
	}
}

long rasterizer_get_hardware_vertex_format(
	long type)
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
	case _vertex_element_type_byte1:
		hardware_format= D3DVSDT_PBYTE1;
		break;
	case _vertex_element_type_byte2:
		hardware_format= D3DVSDT_PBYTE2;
		break;
	case _vertex_element_type_byte3:
		hardware_format= D3DVSDT_PBYTE3;
		break;
	case _vertex_element_type_byte4:
		hardware_format= D3DVSDT_PBYTE4;
		break;
	case _vertex_element_type_short1:
		hardware_format= D3DVSDT_SHORT1;
		break;
	case _vertex_element_type_short2:
		hardware_format= D3DVSDT_SHORT2;
		break;
	case _vertex_element_type_short3:
		hardware_format= D3DVSDT_SHORT3;
		break;
	case _vertex_element_type_short4:
		hardware_format= D3DVSDT_SHORT4;
		break;
	case _vertex_element_type_normalized_short1:
		hardware_format= D3DVSDT_NORMSHORT1;
		break;
	case _vertex_element_type_normalized_short2:
		hardware_format= D3DVSDT_NORMSHORT2;
		break;
	case _vertex_element_type_normalized_short3:
		hardware_format= D3DVSDT_NORMSHORT3;
		break;
	case _vertex_element_type_normalized_short4:
		hardware_format= D3DVSDT_NORMSHORT4;
		break;
	case _vertex_element_type_normalized_packed3:
		hardware_format= D3DVSDT_NORMPACKED3;
		break;
	case _vertex_element_type_color:
		hardware_format= D3DVSDT_D3DCOLOR;
		break;
	default:
		match_unreachable(THIS_FILE, 294);
	}

	return hardware_format;
}

bool rasterizer_triangle_buffer_new(
	triangle_buffer *triangle_buffer,
	short type,
	long count,
	void const *triangles)
{
	bool success= true;
	IDirect3DIndexBuffer8 *d3d_index_buffer= NULL;
	void *index_buffer_data;
	long index_count;
	long buffer_size;

	match_assert(THIS_FILE, 312, triangle_buffer);
	match_assert(THIS_FILE, 313, triangles);
	match_assert(THIS_FILE, 314, count>0);

	switch (type)
	{
	case _triangle_buffer_type_triangles:
		index_count= count * 3;
		break;
	case _triangle_buffer_type_precompiled_strip:
		index_count= count + 2;
		break;
	default:
		match_unreachable(THIS_FILE, 325);
	}
	buffer_size= index_count * sizeof(word);

	if (!global_d3d_device)
	{
		success= false;
	}

	success= success && rasterizer_allocate_index_buffer(index_count, sizeof(word), (void **)&d3d_index_buffer);
	if (success)
	{
		D3DCALL(success, IDirect3DIndexBuffer8_Lock(d3d_index_buffer, 0, buffer_size, (unsigned char**)&index_buffer_data, 0), 346);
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
		D3DCALL(success, IDirect3DIndexBuffer8_Unlock(d3d_index_buffer), 354);

		triangle_buffer->type= type;
		triangle_buffer->count= count;
		triangle_buffer->triangles= triangles;
		triangle_buffer->hardware_format= d3d_index_buffer;
	}
	else
	{
		csmemset(triangle_buffer, 0, sizeof(*triangle_buffer));
		error(_error_silent, "### ERROR failed to create triangle buffer hardware format");
	}

	return success;
}

void rasterizer_triangle_buffer_delete(
	triangle_buffer *triangle_buffer)
{
	if (triangle_buffer && triangle_buffer->hardware_format)
	{
		if (triangle_buffer->hardware_format)
		{
			IDirect3DIndexBuffer8_Release((IDirect3DIndexBuffer8 *)triangle_buffer->hardware_format);
			triangle_buffer->hardware_format= NULL;
		}
	}
}

void rasterizer_index_buffer_delete(
	void *index_buffer)
{
	if (global_d3d_device && index_buffer)
	{
		if (index_buffer)
		{
			IDirect3DIndexBuffer8_Release((IDirect3DIndexBuffer8 *)index_buffer);
			index_buffer= NULL;
		}
	}
}
