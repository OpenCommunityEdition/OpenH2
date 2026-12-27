/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_buffers.h"

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_vertex_buffers.cpp"

/* ---------- public code */

long rasterizer_vertex_buffer_get_stride(rasterizer_vertex_buffer const *vertex_buffer)
{
	rasterizer_vertex_declaration const *declaration= NULL;
	long stride= 0;

	match_assert(THIS_FILE, 19, vertex_buffer);

	declaration= rasterizer_vertex_get_declaration(vertex_buffer->declaration_index);
	stride= rasterizer_vertex_get_stride_from_declaration(declaration);

	return stride;
}

long rasterizer_vertex_buffer_get_size(rasterizer_vertex_buffer const *vertex_buffer)
{
	long size= 0;

	match_assert(THIS_FILE, 32, vertex_buffer);

	if (vertex_buffer->count > 0)
	{
		size= vertex_buffer->count * rasterizer_vertex_buffer_get_stride(vertex_buffer) + vertex_buffer->default_vertex_offset_bytes;
	}

	return size;
}

bool rasterizer_vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags)
{
	bool success= true;
	long stride= rasterizer_vertex_get_stride_from_declaration(declaration);
	long extra_size= 0;

	match_assert(THIS_FILE, 58, vertex_buffer);
	match_assert(THIS_FILE, 59, declaration);
	match_assert(THIS_FILE, 60, actual_vertex_offset_bytes>=0);

	csmemset(vertex_buffer, 0, sizeof(*vertex_buffer));
	if (count > 0 && rasterizer_is_initialized())
	{
		if (!rasterizer_vertex_buffer_offsets_available())
		{
			if (default_vertex_offset_bytes > 0)
			{
				default_vertex_offset_bytes= 0;
			}
			if (actual_vertex_offset_bytes > 0)
			{
				extra_size+= actual_vertex_offset_bytes;
			}
		}
		extra_size+= default_vertex_offset_bytes;

		success= success && rasterizer_allocate_vertex_buffer(count, stride, extra_size, 2, &vertex_buffer->hardware_format);
		if (success)
		{
			vertex_buffer->declaration_index= declaration->declaration_index;
			vertex_buffer->count= (word)count;
			vertex_buffer->actual_vertex_offset_bytes= 0;
			vertex_buffer->default_vertex_offset_bytes= default_vertex_offset_bytes;
			if (cpu_access)
			{
				success= success && rasterizer_vertex_buffer_allocate_cpu_access(vertex_buffer, count, stride, extra_size);
			}

			if (success)
			{
				if (actual_vertex_offset_bytes > 0)
				{
					if (rasterizer_vertex_buffer_offsets_available())
					{
						rasterizer_vertex_buffer_apply_offset(vertex_buffer, actual_vertex_offset_bytes, false);
					}
					else
					{
						vertex_buffer->actual_vertex_offset_bytes= actual_vertex_offset_bytes;
					}
				}
				if (vertex_data)
				{
					rasterizer_vertex_buffer_write_vertices(vertex_buffer, 0, count, vertex_data, vertex_data_size);
				}
			}
			else
			{
				rasterizer_vertex_buffer_delete(vertex_buffer);
				csmemset(vertex_buffer, 0, sizeof(*vertex_buffer));
			}
		}

		if (!success)
		{
			error(_error_silent, "### ERROR failed to create vertex buffer hardware format");
		}
	}
	else
	{
		success= false;
	}

	return success;
}

bool rasterizer_vertex_buffer_write_vertices(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void const *vertex_data, long vertex_data_size)
{
	bool success= true;
	long stride= rasterizer_vertex_buffer_get_stride(vertex_buffer);

	match_assert(THIS_FILE, 171, vertex_buffer);
	match_assert(THIS_FILE, 172, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 173, vertex_data);

	if (vertex_count > 0)
	{
		void *data= NULL;
		long data_size= 0;

		match_assert(THIS_FILE, 180, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));
		match_assert(THIS_FILE, 181, vertex_data_size==vertex_count*stride);

		if (rasterizer_vertex_buffer_lock(vertex_buffer, first_vertex_index, vertex_count, &data, &data_size))
		{
			match_assert(THIS_FILE, 190, data);
			match_assert(THIS_FILE, 191, data_size==vertex_data_size);

			csmemcpy(data, vertex_data, vertex_data_size);
			success= rasterizer_vertex_buffer_unlock(vertex_buffer);
		}
	}

	return success;
}

void rasterizer_vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer)
{
#ifdef _XBOX
	match_unreachable(THIS_FILE, 205);
#else
	if (vertex_buffer)
	{
		if (vertex_buffer->hardware_format)
		{
			rasterizer_vertex_buffer_remove_offset(vertex_buffer);
			rasterizer_deallocate_vertex_buffer(vertex_buffer->hardware_format);
			vertex_buffer->hardware_format= NULL;
		}
		rasterizer_vertex_buffer_deallocate_cpu_access(vertex_buffer);
		csmemset(vertex_buffer, 0, sizeof(*vertex_buffer));
	}
#endif
}

bool rasterizer_vertex_buffer_valid_range(rasterizer_vertex_buffer const *vertex_buffer, long first_vertex_index, long vertex_count)
{
	bool success= true;
	long stride= rasterizer_vertex_buffer_get_stride(vertex_buffer);
	long actual_offset;
	long default_offset;

	match_assert(THIS_FILE, 238, stride>0);
	match_assert(THIS_FILE, 239, vertex_buffer->actual_vertex_offset_bytes%stride == 0);
	actual_offset= vertex_buffer->actual_vertex_offset_bytes / stride;
	match_assert(THIS_FILE, 241, vertex_buffer->default_vertex_offset_bytes%stride == 0);
	default_offset= vertex_buffer->default_vertex_offset_bytes / stride;

	success= success && first_vertex_index + default_offset >= actual_offset;
	success= success && first_vertex_index + default_offset < actual_offset + default_offset + vertex_buffer->count;
	success= success && first_vertex_index + default_offset + vertex_count <= actual_offset + default_offset + vertex_buffer->count;

	return success;
}
