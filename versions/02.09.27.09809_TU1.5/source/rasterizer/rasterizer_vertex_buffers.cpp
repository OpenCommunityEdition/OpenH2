/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_buffers.h"

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\rasterizer_vertex_buffers.cpp"

/* ---------- prototypes */

long rasterizer_vertex_buffer_get_size(rasterizer_vertex_buffer const *vertex_buffer);
bool rasterizer_vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count,
	long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags);
bool rasterizer_vertex_buffer_write_vertices(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count,
	void const *vertex_data, long vertex_data_size);
void rasterizer_vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer);

/* ---------- public code */

long rasterizer_vertex_buffer_get_size(
	rasterizer_vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 16, vertex_buffer);

	return vertex_buffer->count * vertex_buffer->stride + vertex_buffer->default_vertex_offset_bytes;
}

bool rasterizer_vertex_buffer_new(
	rasterizer_vertex_buffer *vertex_buffer,
	rasterizer_vertex_declaration const *declaration,
	long count,
	long actual_vertex_offset_bytes,
	long default_vertex_offset_bytes,
	bool cpu_access,
	void const *vertex_data,
	long vertex_data_size,
	long flags)
{
	bool success= true;

	match_assert(THIS_FILE, 33, vertex_buffer);
	match_assert(THIS_FILE, 34, declaration);
	match_assert(THIS_FILE, 35, actual_vertex_offset_bytes>=0);

	csmemset(vertex_buffer, 0, sizeof(*vertex_buffer));
	if (count > 0 && rasterizer_is_initialized())
	{
		byte stride= rasterizer_vertex_get_stride_from_declaration(declaration);
		long extra_size= 0;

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
			vertex_buffer->type= declaration->declaration_index;
			vertex_buffer->stride= stride;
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

bool rasterizer_vertex_buffer_write_vertices(
	rasterizer_vertex_buffer *vertex_buffer,
	long first_vertex_index,
	long vertex_count,
	void const *vertex_data,
	long vertex_data_size)
{
	bool success= true;

	match_assert(THIS_FILE, 149, vertex_buffer);
	match_assert(THIS_FILE, 150, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 151, vertex_buffer->stride>0);
	match_assert(THIS_FILE, 152, vertex_data);

	if (vertex_count > 0)
	{
		void *data= NULL;
		long data_size= 0;

		match_assert(THIS_FILE, 159, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));
		match_assert(THIS_FILE, 160, vertex_data_size==vertex_count*vertex_buffer->stride);

		if (rasterizer_vertex_buffer_lock(vertex_buffer, first_vertex_index, vertex_count, &data, &data_size))
		{
			match_assert(THIS_FILE, 169, data);
			match_assert(THIS_FILE, 170, data_size==vertex_data_size);

			csmemcpy(data, vertex_data, vertex_data_size);
			success= rasterizer_vertex_buffer_unlock(vertex_buffer);
		}
	}

	return success;
}

void rasterizer_vertex_buffer_delete(
	rasterizer_vertex_buffer *vertex_buffer)
{
	match_unreachable(THIS_FILE, 184);
}

bool rasterizer_vertex_buffer_valid_range(
	rasterizer_vertex_buffer const *vertex_buffer,
	long first_vertex_index,
	long vertex_count)
{
	bool valid= true;
	long actual_vertex_offset;
	long default_vertex_offset;

	match_assert(THIS_FILE, 216, vertex_buffer->stride>0);
	match_assert(THIS_FILE, 217, vertex_buffer->actual_vertex_offset_bytes%vertex_buffer->stride == 0);
	actual_vertex_offset= vertex_buffer->actual_vertex_offset_bytes / vertex_buffer->stride;
	match_assert(THIS_FILE, 219, vertex_buffer->default_vertex_offset_bytes%vertex_buffer->stride == 0);
	default_vertex_offset= vertex_buffer->default_vertex_offset_bytes / vertex_buffer->stride;

	valid= valid && first_vertex_index + default_vertex_offset >= actual_vertex_offset;
	valid= valid && first_vertex_index + default_vertex_offset < actual_vertex_offset + default_vertex_offset + vertex_buffer->count;
	valid= valid && first_vertex_index + default_vertex_offset + vertex_count <= actual_vertex_offset + default_vertex_offset + vertex_buffer->count;

	return valid;
}
