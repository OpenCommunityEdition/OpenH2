/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "shell/shell.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_vertex_buffers.cpp"

/* ---------- code */

bool rasterizer_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *out_buffer_size)
{
	bool success= true;
	long lock_offset;
	long lock_size;
	IDirect3DVertexBuffer9 *hardware_format= (IDirect3DVertexBuffer9 *)vertex_buffer->hardware_format;

	match_assert(THIS_FILE, 30, vertex_buffer);
	match_assert(THIS_FILE, 31, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 32, vertex_buffer->stride>0);
	match_assert(THIS_FILE, 33, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));

	lock_offset= vertex_buffer->default_vertex_offset_bytes + first_vertex_index * vertex_buffer->stride;
	lock_size= vertex_count * vertex_buffer->stride;
	rasterizer_profile_vertex_buffer_lock_begin(vertex_buffer, lock_offset, lock_size);

	RASTERIZER_DX9_CALL(hardware_format->Lock( lock_offset, lock_size, (void **)data, 0));
	if (!*data)
	{
		success= false;
	}
	if (!success)
	{
		*data= NULL;
	}
	rasterizer_profile_vertex_buffer_locked_hardware_address(vertex_buffer, *data);

	match_assert(THIS_FILE, 50, out_buffer_size);
	*out_buffer_size= vertex_count * vertex_buffer->stride;

	return success;
}

bool rasterizer_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer)
{
	bool success= true;
	IDirect3DVertexBuffer9 *hardware_format= (IDirect3DVertexBuffer9 *)vertex_buffer->hardware_format;

	match_assert(THIS_FILE, 63, vertex_buffer);
	match_assert(THIS_FILE, 64, vertex_buffer->hardware_format);

	RASTERIZER_DX9_CALL(hardware_format->Unlock());
	rasterizer_profile_vertex_buffer_lock_end(vertex_buffer);

	return success;
}

bool rasterizer_vertex_buffer_allocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer, long vertex_count, long stride, long extra_size)
{
	bool success= true;
	void *data= NULL;
	long expected_buffer_size= 0;

	match_assert(THIS_FILE, 83, vertex_buffer);

	success= success && rasterizer_vertex_buffer_lock(vertex_buffer, 0, vertex_count, &data, &expected_buffer_size);
	if (success)
	{
		match_assert(THIS_FILE, 96, data);
		match_assert(THIS_FILE, 97, expected_buffer_size==vertex_count*stride);

		vertex_buffer->base_address= data;
#ifdef TAG_BUILD
		vertex_buffer->base_address= (byte *)data - extra_size;
#endif
		success= success && rasterizer_vertex_buffer_unlock(vertex_buffer);
	}

	return success;
}

void rasterizer_vertex_buffer_deallocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer)
{
	match_assert(THIS_FILE, 114, vertex_buffer);

	vertex_buffer->base_address= NULL;
}

bool rasterizer_vertex_buffer_in_use(rasterizer_vertex_buffer *vertex_buffer)
{
	return true;
}

void rasterizer_vertex_buffer_block_until_idle(rasterizer_vertex_buffer *vertex_buffer)
{
}

void rasterizer_vertex_buffer_register(rasterizer_vertex_buffer *vertex_buffer, void *actual_vertex_data, bool block_until_not_busy)
{
}

bool rasterizer_vertex_buffer_offsets_available(void)
{
	return false;
}

void rasterizer_vertex_buffer_apply_offset(rasterizer_vertex_buffer *vertex_buffer, long actual_vertex_offset_bytes, bool block_until_not_busy)
{
}

void rasterizer_vertex_buffer_remove_offset(rasterizer_vertex_buffer *vertex_buffer)
{
}

/* the D3DDECLTYPE of an element of a vertex; Direct3D 9 does not have all of them */
long rasterizer_get_hardware_vertex_format(long type)
{
	long d3d_type= NONE;

	switch (type)
	{
	case _vertex_element_type_float1:
		d3d_type= D3DDECLTYPE_FLOAT1;
		break;
	case _vertex_element_type_float2:
		d3d_type= D3DDECLTYPE_FLOAT2;
		break;
	case _vertex_element_type_float3:
		d3d_type= D3DDECLTYPE_FLOAT3;
		break;
	case _vertex_element_type_float4:
		d3d_type= D3DDECLTYPE_FLOAT4;
		break;
	case _vertex_element_type_byte1:
		match_assert(THIS_FILE, 259, false);
		break;
	case _vertex_element_type_byte2:
		match_assert(THIS_FILE, 263, false);
		break;
	case _vertex_element_type_byte3:
		match_assert(THIS_FILE, 267, false);
		break;
	case _vertex_element_type_byte4:
		d3d_type= D3DDECLTYPE_UBYTE4N;
		break;
	case _vertex_element_type_short1:
		match_assert(THIS_FILE, 274, false);
		break;
	case _vertex_element_type_short2:
		d3d_type= D3DDECLTYPE_SHORT2;
		break;
	case _vertex_element_type_short3:
		match_assert(THIS_FILE, 281, false);
		break;
	case _vertex_element_type_short4:
		d3d_type= D3DDECLTYPE_SHORT4;
		break;
	case _vertex_element_type_normalized_short1:
		match_assert(THIS_FILE, 288, false);
		break;
	case _vertex_element_type_normalized_short2:
		d3d_type= D3DDECLTYPE_SHORT2N;
		break;
	case _vertex_element_type_normalized_short3:
		match_assert(THIS_FILE, 295, false);
		break;
	case _vertex_element_type_normalized_short4:
		d3d_type= D3DDECLTYPE_SHORT4N;
		break;
	case _vertex_element_type_normalized_packed3:
		match_assert(THIS_FILE, 302, false);
		break;
	case _vertex_element_type_color:
		d3d_type= D3DDECLTYPE_D3DCOLOR;
		break;
	default:
		match_unreachable(THIS_FILE, 308);
	}

	return d3d_type;
}

void rasterizer_index_buffer_new(long index_count, void const *indices, long *index_buffer_handle)
{
	bool success= true;
	long hardware_format= NONE;
	void *buffer_contents;
	long index_bytes= index_count * sizeof(word);

	success= rasterizer_allocate_index_buffer(index_count, sizeof(word), (void **)&hardware_format);
	if (success && shell_application_type())
	{
		IDirect3DIndexBuffer9 *index_buffer= GetIB(hardware_format);

		RASTERIZER_DX9_CALL(index_buffer->Lock(0, index_bytes, (void**)&buffer_contents, D3DLOCK_NOOVERWRITE));
		buffer_contents= offset_pointer(buffer_contents, GetIBStart(hardware_format) * sizeof(word));
		if (success)
		{
			csmemcpy(buffer_contents, indices, index_bytes);
			RASTERIZER_DX9_CALL(index_buffer->Unlock());
		}
	}

	*index_buffer_handle= hardware_format;
}

void rasterizer_index_buffer_delete(long index_buffer)
{
}
