/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "geometry/geometry_definitions_new.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\tag_files\\tag_vertex_buffers.cpp"

/* ---------- structures */

/* The tool has no hardware: its vertex buffers are plain memory, which then goes into the tag. The name is inferred. */
struct s_tag_hardware_vertex_buffer
{
	long vertex_data_size;
	byte *data;
	long stride;
};

/* ---------- prototypes */

static bool tag_hardware_vertex_buffer_new(long vertex_count, long stride, s_tag_hardware_vertex_buffer **out_hardware_format);
static void tag_hardware_vertex_buffer_delete(s_tag_hardware_vertex_buffer *hardware_vertex_buffer);
static bool tag_hardware_vertex_buffer_lock(s_tag_hardware_vertex_buffer *hardware_vertex_buffer, long first_vertex_index, long vertex_count, long *out_data_size, void **out_data);

static bool tag_vertex_buffer_set_data(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void const *vertex_data, long vertex_data_size);
static bool tag_vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags);
static void tag_vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer);
static bool tag_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *data_size);
static bool tag_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer);

/* ---------- globals */

extern geometry_vertex_buffer_interface const tag_vertex_buffer_interface =
{
	NULL,
	tag_vertex_buffer_new,
	tag_vertex_buffer_delete,
	tag_vertex_buffer_lock,
	tag_vertex_buffer_unlock
};

/* ---------- code */

static bool tag_hardware_vertex_buffer_new(long vertex_count, long stride, s_tag_hardware_vertex_buffer **out_hardware_format)
{
	bool success;
	long size;
	s_tag_hardware_vertex_buffer *hardware_vertex_buffer;

	match_assert(THIS_FILE, 49, out_hardware_format);

	success = true;
	size = vertex_count * stride;
	hardware_vertex_buffer = new s_tag_hardware_vertex_buffer;
	if (hardware_vertex_buffer)
	{
		hardware_vertex_buffer->vertex_data_size = size;
		hardware_vertex_buffer->data = (byte *)operator new(size);
		hardware_vertex_buffer->stride = stride;

		if (hardware_vertex_buffer->data)
		{
			*out_hardware_format = hardware_vertex_buffer;
			success = true;
		}
	}

	return success;
}

static void tag_hardware_vertex_buffer_delete(s_tag_hardware_vertex_buffer *hardware_vertex_buffer)
{
	if (hardware_vertex_buffer)
	{
		s_tag_hardware_vertex_buffer *buffer = hardware_vertex_buffer;

		operator delete(buffer->data);
		delete buffer;
	}
}

static bool tag_hardware_vertex_buffer_lock(s_tag_hardware_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, long *out_data_size, void **out_data)
{
	bool success = false;
	void *data = NULL;

	if (vertex_buffer)
	{
		s_tag_hardware_vertex_buffer *hardware_vertex_buffer = vertex_buffer;
		long offset;

		match_assert(THIS_FILE, 137, IN_RANGE(first_vertex_index*hardware_vertex_buffer->stride, 0, hardware_vertex_buffer->vertex_data_size));
		match_assert(THIS_FILE, 138, IN_RANGE((first_vertex_index+vertex_count)*hardware_vertex_buffer->stride, 0, hardware_vertex_buffer->vertex_data_size));

		*out_data_size = hardware_vertex_buffer->stride * vertex_count;
		data = hardware_vertex_buffer->data;
		offset = first_vertex_index * hardware_vertex_buffer->stride;
		*out_data = offset_pointer(data, offset);
		success = true;
	}

	return success;
}

static bool tag_vertex_buffer_set_data(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void const *vertex_data, long vertex_data_size)
{
	bool success = true;

	match_assert(THIS_FILE, 93, vertex_buffer);
	match_assert(THIS_FILE, 94, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 95, vertex_data);

	if (vertex_count > 0)
	{
		void *data = NULL;
		long data_size = 0;

		match_assert(THIS_FILE, 102, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));
		match_assert(THIS_FILE, 103, vertex_data_size==vertex_count*vertex_buffer->stride);

		if (tag_vertex_buffer_lock(vertex_buffer, first_vertex_index, vertex_count, &data, &data_size))
		{
			match_assert(THIS_FILE, 112, data);
			match_assert(THIS_FILE, 113, data_size==vertex_data_size);
			csmemcpy(data, vertex_data, vertex_data_size);
			success = tag_vertex_buffer_unlock(vertex_buffer);
		}
	}

	return success;
}

static bool tag_vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags)
{
	bool success = true;

	match_assert(THIS_FILE, 164, vertex_buffer);
	match_assert(THIS_FILE, 165, declaration);

	csmemset(vertex_buffer, 0, sizeof(*vertex_buffer));

	match_assert(THIS_FILE, 171, actual_vertex_offset_bytes==0);
	match_assert(THIS_FILE, 172, default_vertex_offset_bytes==0);

	if (count > 0)
	{
		long stride = rasterizer_vertex_get_stride_from_declaration(declaration);

		success = success && tag_hardware_vertex_buffer_new(count, stride, (s_tag_hardware_vertex_buffer **)&vertex_buffer->hardware_format);
		if (success)
		{
			s_tag_hardware_vertex_buffer *hardware_vertex_buffer = (s_tag_hardware_vertex_buffer *)vertex_buffer->hardware_format;

			vertex_buffer->type = declaration->declaration_index;
			vertex_buffer->stride = (byte)stride;
			vertex_buffer->count = (word)count;
			vertex_buffer->actual_vertex_offset_bytes = 0;
			vertex_buffer->default_vertex_offset_bytes = default_vertex_offset_bytes;

			if (cpu_access)
			{
				vertex_buffer->base_address = hardware_vertex_buffer->data;
			}

			if (success)
			{
				match_assert(THIS_FILE, 201, actual_vertex_offset_bytes==0);

				if (vertex_data)
				{
					tag_vertex_buffer_set_data(vertex_buffer, 0, count, vertex_data, vertex_data_size);
				}
			}
		}

		if (!success)
		{
			error(_error_silent, c_string_resource(0x10af).c_str()); // "### ERROR failed to create tag file cache vertex buffer"
		}
	}
	else
	{
		success = false;
	}

	return success;
}

static void tag_vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer)
{
	tag_hardware_vertex_buffer_delete((s_tag_hardware_vertex_buffer *)vertex_buffer->hardware_format);
	csmemset(vertex_buffer, 0, sizeof(*vertex_buffer));
}

static bool tag_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *data_size)
{
	bool success = false;

	if (vertex_buffer->hardware_format)
	{
		success = tag_hardware_vertex_buffer_lock((s_tag_hardware_vertex_buffer *)vertex_buffer->hardware_format, first_vertex_index, vertex_count, data_size, data);
	}

	return success;
}

static bool tag_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer)
{
	return true;
}
