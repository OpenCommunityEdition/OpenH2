#include "mcc/vista.h"

#include "cseries/cseries.h"
#undef memcpy
#include "shell/shell.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer_dx11_context.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_vertex_buffers.cpp"
#define global_d3d_device rasterizer_get_context()

enum { D3D11_MAP_WRITE_NO_OVERWRITE = 5 };

bool rasterizer_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *out_buffer_size)
{
	bool success;
	long lock_offset;
	long lock_size;
	ID3D11Resource *hardware_format= (ID3D11Resource *)vertex_buffer->get_hardware_format();

	match_assert(THIS_FILE, 31, vertex_buffer);
	match_assert(THIS_FILE, 32, vertex_buffer->get_hardware_format());
	match_assert(THIS_FILE, 33, vertex_buffer->stride>0);
	match_assert(THIS_FILE, 34, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));

	lock_offset= vertex_buffer->default_vertex_offset_bytes + first_vertex_index * vertex_buffer->stride;
	lock_size= vertex_count * vertex_buffer->stride;
	rasterizer_profile_vertex_buffer_lock_begin(vertex_buffer, lock_offset, lock_size);

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	HRESULT result = global_d3d_device->Map(hardware_format, 0, D3D11_MAP_WRITE_NO_OVERWRITE, 0, &mapped);
	if (result >= 0)
	{
		success = true;
	}
	else
	{
		success = false;
		rasterizer_dx11_error(result, "global_d3d_device->Map(hardware_format, 0, D3D11_MAP_WRITE_NO_OVERWRITE, 0, &mapped)");
	}
	if (!mapped.pData)
	{
		success = false;
	}
	if (!success)
	{
		*data = NULL;
	}
	if (success)
	{
		*data = (byte *)mapped.pData + lock_offset;
	}
	rasterizer_profile_vertex_buffer_locked_hardware_address(vertex_buffer, *data);

	match_assert(THIS_FILE, 51, out_buffer_size);
	*out_buffer_size= lock_size;

	return success;
}

bool rasterizer_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer)
{
	bool success= true;
	ID3D11Resource *hardware_format= (ID3D11Resource *)vertex_buffer->get_hardware_format();

	match_assert(THIS_FILE, 64, vertex_buffer);
	match_assert(THIS_FILE, 65, vertex_buffer->get_hardware_format());

	global_d3d_device->Unmap(hardware_format, 0);
	rasterizer_profile_vertex_buffer_lock_end(vertex_buffer);

	return success;
}

bool rasterizer_vertex_buffer_allocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer, long vertex_count, long stride, long extra_size)
{
	bool success= true;
	void *data= NULL;
	long expected_buffer_size= 0;

	match_assert(THIS_FILE, 84, vertex_buffer);

	success= success && rasterizer_vertex_buffer_lock(vertex_buffer, 0, vertex_count, &data, &expected_buffer_size);
	if (success)
	{
		match_assert(THIS_FILE, 97, data);
		match_assert(THIS_FILE, 98, expected_buffer_size==vertex_count*stride);

		vertex_buffer->set_base_address(data);
		success= success && rasterizer_vertex_buffer_unlock(vertex_buffer);
	}

	return success;
}

void rasterizer_vertex_buffer_deallocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer)
{
	match_assert(THIS_FILE, 116, vertex_buffer);

	vertex_buffer->set_base_address(NULL);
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

void rasterizer_lock(void);
void rasterizer_unlock(void);
bool rasterizer_allocate_index_buffer(long index_count, long usage, long *out_hardware_format);

enum { k_index_buffer_offset_bits = 18 };
extern ID3D11Resource *g_index_buffers[];

void rasterizer_index_buffer_new(long index_count, void const *indices, long *index_buffer_handle)
{
	rasterizer_lock();
	long new_buffer = NONE;
	if (rasterizer_allocate_index_buffer(index_count, 2, &new_buffer) && shell_application_type() != _shell_application_tool)
	{
		ID3D11Resource *index_buffer = g_index_buffers[new_buffer >> k_index_buffer_offset_bits];
		D3D11_MAPPED_SUBRESOURCE lock;
		HRESULT result = global_d3d_device->Map(index_buffer, 0, D3D11_MAP_WRITE_NO_OVERWRITE, 0, &lock);
		if (result < 0)
		{
			rasterizer_dx11_error(result, "global_d3d_device->Map(index_buffer, 0, D3D11_MAP_WRITE_NO_OVERWRITE, 0, &lock)");
		}
		else
		{
			memcpy((word *)lock.pData + (new_buffer & MASK(k_index_buffer_offset_bits)), indices, index_count * (long)sizeof(word));
			global_d3d_device->Unmap(index_buffer, 0);
		}
	}
	rasterizer_unlock();
	*index_buffer_handle = new_buffer;
}

void rasterizer_index_buffer_delete(long index_buffer)
{
}

enum
{
	DXGI_FORMAT_R32_FLOAT = 41,
	DXGI_FORMAT_R32G32_FLOAT = 16,
	DXGI_FORMAT_R32G32B32_FLOAT = 6,
	DXGI_FORMAT_R32G32B32A32_FLOAT = 2,
	DXGI_FORMAT_R8G8B8A8_UNORM = 28,
	DXGI_FORMAT_R16G16_SINT = 38,
	DXGI_FORMAT_R16G16B16A16_SINT = 14,
	DXGI_FORMAT_R16G16_SNORM = 37,
	DXGI_FORMAT_R16G16B16A16_SNORM = 13,
	DXGI_FORMAT_B8G8R8A8_UNORM = 87
};

long rasterizer_get_hardware_vertex_format(long type)
{
	long d3d_type= NONE;

	switch (type)
	{
	case _vertex_element_type_float1:
		d3d_type= DXGI_FORMAT_R32_FLOAT;
		break;
	case _vertex_element_type_float2:
		d3d_type= DXGI_FORMAT_R32G32_FLOAT;
		break;
	case _vertex_element_type_float3:
		d3d_type= DXGI_FORMAT_R32G32B32_FLOAT;
		break;
	case _vertex_element_type_float4:
		d3d_type= DXGI_FORMAT_R32G32B32A32_FLOAT;
		break;
	case _vertex_element_type_byte1:
		match_assert(THIS_FILE, 211, false);
		break;
	case _vertex_element_type_byte2:
		match_assert(THIS_FILE, 215, false);
		break;
	case _vertex_element_type_byte3:
		match_assert(THIS_FILE, 219, false);
		break;
	case _vertex_element_type_byte4:
		d3d_type= DXGI_FORMAT_R8G8B8A8_UNORM;
		break;
	case _vertex_element_type_short1:
		match_assert(THIS_FILE, 226, false);
		break;
	case _vertex_element_type_short2:
		d3d_type= DXGI_FORMAT_R16G16_SINT;
		break;
	case _vertex_element_type_short3:
		match_assert(THIS_FILE, 233, false);
		break;
	case _vertex_element_type_short4:
		d3d_type= DXGI_FORMAT_R16G16B16A16_SINT;
		break;
	case _vertex_element_type_normalized_short1:
		match_assert(THIS_FILE, 240, false);
		break;
	case _vertex_element_type_normalized_short2:
		d3d_type= DXGI_FORMAT_R16G16_SNORM;
		break;
	case _vertex_element_type_normalized_short3:
		match_assert(THIS_FILE, 247, false);
		break;
	case _vertex_element_type_normalized_short4:
		d3d_type= DXGI_FORMAT_R16G16B16A16_SNORM;
		break;
	case _vertex_element_type_normalized_packed3:
		match_assert(THIS_FILE, 254, false);
		break;
	case _vertex_element_type_color:
		d3d_type= DXGI_FORMAT_B8G8R8A8_UNORM;
		break;
	default:
		match_unreachable(THIS_FILE, 260);
	}

	return d3d_type;
}
