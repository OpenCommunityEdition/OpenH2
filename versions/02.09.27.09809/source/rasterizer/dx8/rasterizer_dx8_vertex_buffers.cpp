/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/system_headers.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\dx8\\rasterizer_dx8_vertex_buffers.cpp"

enum
{
	_triangle_buffer_type_list = 0,
	_triangle_buffer_type_strip
};

/* ---------- prototypes */

long rasterizer_vertex_element_type_to_d3d(long element_type);
void rasterizer_deallocate_index_buffer(void *hardware_format);

/* ---------- globals */

static long current_lock_size;
static long current_lock_offset;
static void *current_lock_data;
static rasterizer_vertex_buffer *current_lock_vertex_buffer;

/* ---------- code */

bool rasterizer_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *out_buffer_size)
{
	bool success = true;
	long lock_offset;
	long lock_size;

	match_assert(THIS_FILE, 35, vertex_buffer);
	match_assert(THIS_FILE, 36, vertex_buffer->stride);
	match_assert(THIS_FILE, 37, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 38, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));

	lock_offset = vertex_buffer->default_vertex_offset_bytes + first_vertex_index * vertex_buffer->stride;
	lock_size = vertex_count * vertex_buffer->stride;
	RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Lock((IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format, lock_offset, lock_size, (byte **)data, 0));
	if (!*data)
	{
		success = false;
	}
	if (!success)
	{
		*data = NULL;
	}

	current_lock_offset = lock_offset;
	current_lock_vertex_buffer = vertex_buffer;
	current_lock_data = *data;
	current_lock_size = lock_size;

	match_assert(THIS_FILE, 57, out_buffer_size);
	*out_buffer_size = vertex_count * vertex_buffer->stride;

	return success;
}

bool rasterizer_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer)
{
	bool success = true;

	match_assert(THIS_FILE, 68, vertex_buffer);
	match_assert(THIS_FILE, 69, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 72, current_lock_vertex_buffer==vertex_buffer);

	if (vertex_buffer->base_address)
	{
		csmemcpy((byte *)vertex_buffer->base_address + current_lock_offset, current_lock_data, current_lock_size);
	}

	RASTERIZER_DX8_CALL(IDirect3DVertexBuffer8_Unlock((IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format));

	current_lock_vertex_buffer = NULL;
	current_lock_data = NULL;
	current_lock_offset = 0;
	current_lock_size = 0;

	return success;
}

bool rasterizer_vertex_buffer_allocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer, long vertex_count, long stride, long extra_size)
{
	bool success = true;

	match_assert(THIS_FILE, 102, vertex_buffer);

	if (vertex_count > 0 && stride > 0)
	{
		vertex_buffer->base_address = match_malloc(THIS_FILE, 109, vertex_count * stride + extra_size);
		if (!vertex_buffer->base_address)
		{
			success = false;
		}
	}

	return success;
}

void rasterizer_vertex_buffer_deallocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer)
{
	match_assert(THIS_FILE, 122, vertex_buffer);

	if (vertex_buffer->base_address)
	{
		match_free(THIS_FILE, 125, vertex_buffer->base_address);
		vertex_buffer->base_address = NULL;
	}
}

bool rasterizer_vertex_buffer_in_use(rasterizer_vertex_buffer *vertex_buffer)
{
	match_vassert(THIS_FILE, 135, false, "rasterizer_vertex_buffer_in_use not supported under dx8");

	return false;
}

void rasterizer_vertex_buffer_block_until_idle(rasterizer_vertex_buffer *vertex_buffer)
{
}

void rasterizer_vertex_buffer_register(rasterizer_vertex_buffer *vertex_buffer, void *actual_vertex_data, bool block_until_not_busy)
{
	match_vassert(THIS_FILE, 151, false, "rasterizer_vertex_buffer_register not supported under dx8");
}

void rasterizer_vertex_buffer_apply_offset(rasterizer_vertex_buffer *vertex_buffer, long actual_vertex_offset_bytes, bool block_until_not_busy)
{
	match_vassert(THIS_FILE, 162, false, "rasterizer_vertex_buffer_apply_offset not supported under dx8");
}

bool rasterizer_vertex_buffer_offsets_available(void)
{
	return false;
}

void rasterizer_vertex_buffer_remove_offset(rasterizer_vertex_buffer *vertex_buffer)
{
	if (vertex_buffer->actual_vertex_offset_bytes > 0)
	{
		vertex_buffer->actual_vertex_offset_bytes = 0;
	}
}

/* the D3DVSDT_ type of an element of a vertex, NONE if Direct3D 8 has none */
long rasterizer_vertex_element_type_to_d3d(long element_type)
{
	long d3d_type = NONE;

	switch (element_type)
	{
	case _vertex_element_type_float1:
		d3d_type = D3DVSDT_FLOAT1;
		break;
	case _vertex_element_type_float2:
		d3d_type = D3DVSDT_FLOAT2;
		break;
	case _vertex_element_type_float3:
		d3d_type = D3DVSDT_FLOAT3;
		break;
	case _vertex_element_type_float4:
		d3d_type = D3DVSDT_FLOAT4;
		break;
	case _vertex_element_type_short2:
		d3d_type = D3DVSDT_SHORT2;
		break;
	case _vertex_element_type_short4:
		d3d_type = D3DVSDT_SHORT4;
		break;
	case _vertex_element_type_color:
		d3d_type = D3DVSDT_D3DCOLOR;
		break;
	default:
		break;
	}

	match_vassert(THIS_FILE, 219, d3d_type != NONE, "unreachable");

	return d3d_type;
}

bool rasterizer_triangle_buffer_new(triangle_buffer *triangle_buffer, short type, long count, void const *triangles)
{
	bool success = true;
	long index_count = 0;
	IDirect3DIndexBuffer8 *d3d_index_buffer = NULL;
	void *index_buffer_data;

	match_assert(THIS_FILE, 238, triangle_buffer);
	match_assert(THIS_FILE, 239, count>0);
	match_assert(THIS_FILE, 240, triangles);

	switch (type)
	{
	case _triangle_buffer_type_list:
		index_count = 3 * count;
		break;
	case _triangle_buffer_type_strip:
		index_count = count + 2;
		break;
	default:
		match_vassert(THIS_FILE, 251, false, "unreachable");
		break;
	}

	long buffer_size = index_count * sizeof(word);

	triangle_buffer->count = count;
	triangle_buffer->type = type;
	triangle_buffer->hardware_format = NULL;

	if (global_d3d_device)
	{
		success = rasterizer_allocate_index_buffer(index_count, 2, (void **)&d3d_index_buffer);
		if (success)
		{
			RASTERIZER_DX8_CALL(IDirect3DIndexBuffer8_Lock(d3d_index_buffer, 0, buffer_size, (unsigned char**)&index_buffer_data, 0));
			if (!index_buffer_data)
			{
				success = false;
			}
			if (!success)
			{
				index_buffer_data = NULL;
			}
		}

		if (success)
		{
			csmemcpy(index_buffer_data, triangles, buffer_size);
			RASTERIZER_DX8_CALL(IDirect3DIndexBuffer8_Unlock(d3d_index_buffer));
			triangle_buffer->triangles = index_buffer_data;
			triangle_buffer->hardware_format = d3d_index_buffer;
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
		triangle_buffer->hardware_format = NULL;
	}
}

void rasterizer_index_buffer_delete(void *index_buffer)
{
	if (index_buffer)
	{
		rasterizer_deallocate_index_buffer(index_buffer);
	}
}
