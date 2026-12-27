#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_vertex_buffers.cpp"

/* ---------- public code */

void rasterizer_lock(void);
void rasterizer_unlock(void);

byte *rasterizer_vertex_buffer::get_base_address(long offset, long index, long element_size) const
{
	byte *base = (byte *)(((size_t)base_address_high << 32) | base_address_low);
	return base + index * element_size + offset;
}

void *rasterizer_vertex_buffer::get_hardware_format() const
{
	return (void *)(((size_t)hardware_format_high << 32) | hardware_format_low);
}

void rasterizer_vertex_buffer::set_base_address(void const *address)
{
	base_address_low = (unsigned long)(size_t)address;
	base_address_high = (unsigned long)((size_t)address >> 32);
}

void rasterizer_vertex_buffer::set_hardware_format(void *format)
{
	hardware_format_low = (unsigned long)(size_t)format;
	hardware_format_high = (unsigned long)((size_t)format >> 32);
}

long rasterizer_vertex_buffer_get_size(rasterizer_vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 84, vertex_buffer);

	return vertex_buffer->count * vertex_buffer->stride + vertex_buffer->default_vertex_offset_bytes;
}

bool rasterizer_vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags)
{
	bool success= true;

	match_assert(THIS_FILE, 101, vertex_buffer);
	match_assert(THIS_FILE, 102, declaration);
	match_assert(THIS_FILE, 103, actual_vertex_offset_bytes>=0);

	rasterizer_lock();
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

		void *hardware_format= vertex_buffer->get_hardware_format();
		success= success && rasterizer_allocate_vertex_buffer(count, stride, extra_size, 2, &hardware_format);
		vertex_buffer->set_hardware_format(hardware_format);
		if (success)
		{
			vertex_buffer->type= declaration->declaration_index;
			vertex_buffer->stride= stride;
			vertex_buffer->count= (word)count;
			vertex_buffer->actual_vertex_offset_bytes= 0;
			vertex_buffer->default_vertex_offset_bytes= default_vertex_offset_bytes;
			vertex_buffer->set_base_address(vertex_data);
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
						if (vertex_data)
						{
							rasterizer_vertex_buffer_apply_offset(vertex_buffer, actual_vertex_offset_bytes, false);
						}
					}
					else
					{
						vertex_buffer->actual_vertex_offset_bytes= actual_vertex_offset_bytes;
					}
				}
				if (vertex_data)
				{
					rasterizer_vertex_buffer_write_vertices(vertex_buffer, 0, count, vertex_buffer->get_base_address(0, 0, 1), vertex_data_size);
				}
			}
			else
			{
				rasterizer_vertex_buffer_delete(vertex_buffer);
				memset(vertex_buffer, 0, sizeof(*vertex_buffer));
			}
		}

		if (!success)
		{
			memset(vertex_buffer, 0, sizeof(*vertex_buffer));
			error(_error_silent, "### ERROR failed to create vertex buffer hardware format");
		}
	}
	else
	{
		memset(vertex_buffer, 0, sizeof(*vertex_buffer));
		success= false;
	}

	rasterizer_unlock();
	return success;
}

bool rasterizer_vertex_buffer_write_vertices(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void const *vertex_data, long vertex_data_size)
{
	bool success= true;

	match_assert(THIS_FILE, 227, vertex_buffer);
	match_assert(THIS_FILE, 228, vertex_buffer->get_hardware_format());
	match_assert(THIS_FILE, 229, vertex_buffer->stride>0);
	match_assert(THIS_FILE, 230, vertex_data);

	if (vertex_count > 0)
	{
		void *data= NULL;
		long data_size= 0;

		match_assert(THIS_FILE, 237, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));
		match_assert(THIS_FILE, 238, vertex_data_size>=vertex_count*vertex_buffer->stride);

		if (rasterizer_vertex_buffer_lock(vertex_buffer, first_vertex_index, vertex_count, &data, &data_size))
		{
			match_assert(THIS_FILE, 247, data);
			match_assert(THIS_FILE, 248, data_size<=vertex_data_size);

			memcpy(data, vertex_data, vertex_data_size);
			success= rasterizer_vertex_buffer_unlock(vertex_buffer);
		}
	}

	return success;
}

void rasterizer_vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer)
{
	if (vertex_buffer)
	{
		if (vertex_buffer->get_hardware_format())
		{
			rasterizer_deallocate_vertex_buffer(vertex_buffer->get_hardware_format());
			vertex_buffer->set_hardware_format(NULL);
		}
		rasterizer_vertex_buffer_deallocate_cpu_access(vertex_buffer);
		memset(vertex_buffer, 0, sizeof(*vertex_buffer));
	}
}

bool rasterizer_vertex_buffer_valid_range(rasterizer_vertex_buffer const *vertex_buffer, long first_vertex_index, long vertex_count)
{
	bool success= true;
	long actual_offset;
	long default_offset;

	match_assert(THIS_FILE, 290, vertex_buffer->stride>0);
	match_assert(THIS_FILE, 291, vertex_buffer->actual_vertex_offset_bytes%vertex_buffer->stride == 0);
	actual_offset= vertex_buffer->actual_vertex_offset_bytes / vertex_buffer->stride;
	match_assert(THIS_FILE, 293, vertex_buffer->default_vertex_offset_bytes%vertex_buffer->stride == 0);
	default_offset= vertex_buffer->default_vertex_offset_bytes / vertex_buffer->stride;

	success= success && first_vertex_index + default_offset >= actual_offset;
	success= success && first_vertex_index + default_offset < actual_offset + default_offset + vertex_buffer->count;
	success= success && first_vertex_index + default_offset + vertex_count <= actual_offset + default_offset + vertex_buffer->count;

	return success;
}

void rasterizer_vertex_buffer::clear_runtime_data()
{
	count = 0;
	set_base_address(NULL);
	set_hardware_format(NULL);
	unknown1c = 0;
}
