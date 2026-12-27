/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_file_vertex_buffers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_platform.h"
#include "geometry/geometry_definitions_new.h"
#include "math/integer_math.h"
#include "memory/array.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"

#include <boost/shared_ptr.hpp>
#include <boost/weak_ptr.hpp>
#include <map>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\cache_file_vertex_buffers.cpp"

/* until a region is dumped, the hardware format of a vertex buffer is the index of its hardware vertex buffer */
#define HARDWARE_FORMAT_MASK 0xFF000000

enum
{
	VERTEX_DATA_ALIGNMENT_BITS = 0,
	VERTEX_DATA_MEMORY_LIMIT = 0x2000000
};

/* ---------- types */

/* D3DVertexBuffer of the Xbox */
struct xbox_vertex_buffer
{
	unsigned long Common;
	unsigned long Data;
	unsigned long Lock;
};

struct hardware_vertex_buffer
{
	long vertex_data_size;
	void *vertex_data_address;
	xbox_vertex_buffer hardware_format;
};

struct cache_file_vertex_buffer
{
	long flags;
	word declaration_index;
	long vertex_count;
	rasterizer_vertex_buffer *tag_vertex_buffer;
};

struct cache_file_vertex_buffer_region
{
public:
	static void initialize_constants(void);

	cache_file_vertex_buffer_region(cache_file_vertex_buffer_created_function created_function);
	~cache_file_vertex_buffer_region();

	bool vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags);
	void vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer);
	bool vertex_buffer_write_vertices(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void const *vertex_data, long vertex_data_size);
	bool vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **out_buffer, long *out_buffer_size);
	bool vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer);
	bool vertex_buffer_allocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer, long vertex_count, long stride, long default_vertex_offset_bytes);
	void vertex_buffer_apply_offset(rasterizer_vertex_buffer *vertex_buffer, long actual_vertex_offset_bytes, bool unused);
	bool allocate_vertex_buffer(long vertex_count, long stride, long default_vertex_offset_bytes, long usage, long flags, void **out_hardware_format);
	void dump_vertex_buffer_data(void *buffer, void *real_base, void *virtual_base, cache_file_vertex_data_definition *definition);
	void activate(geometry_vertex_buffer_interface const *vb_interface);
	void deactivate(void);

private:
	void *allocate_vertex_data(long size);
	void create_vertex_buffer(rasterizer_vertex_buffer *tag_vertex_buffer, long flags, bool created);
	rasterizer_vertex_buffer *get_tag_vertex_buffer(long cache_file_vertex_buffer_index);
	long find_cache_file_vertex_buffer_from_hardware_vertex_buffer(long hardware_vertex_buffer_index);
	hardware_vertex_buffer *get_hardware_vertex_buffer(void *hardware_format);
	void remove_hardware_vertex_buffer(rasterizer_vertex_buffer *vertex_buffer, long hardware_vertex_buffer_index);

	static long vertex_data_growth_quantum;
	static long vertex_data_page_alignment_bits;

	/* reserved memory, of which the part before vertex_data_end is committed */
	byte *vertex_data_base;
	byte *vertex_data_next;
	byte *vertex_data_end;
	byte *vertex_data_limit;

	/* where the data was dumped, and the addresses that it has in the cache file */
	bool dumped_vertex_buffer_data;
	byte *vertex_buffer_dumped_real_base;
	byte *vertex_buffer_dumped_virtual_base;
	byte *vertex_data_dumped_real_base;
	byte *vertex_data_dumped_virtual_base;

	array_template<hardware_vertex_buffer> hardware_vertex_buffers;
	array_template<cache_file_vertex_buffer> cache_file_vertex_buffers;
	cache_file_vertex_buffer_created_function created_function;
	geometry_vertex_buffer_interface const *old_vb_interface;
	geometry_vertex_buffer_interface const *current_vb_interface;
};

struct cache_file_vertex_buffer_region_globals_definition
{
	std::map<unsigned long, boost::shared_ptr<cache_file_vertex_buffer_region> > region_map;
	std::map<unsigned long, unsigned long> key_map;
	unsigned long next_region_index;
	unsigned long active_region_index;
	boost::weak_ptr<cache_file_vertex_buffer_region> active_region;

	cache_file_vertex_buffer_region_globals_definition()
	{
		active_region_index = NONE;
		next_region_index = 1;
	}
};

/* ---------- prototypes */

static bool cache_file_builder_vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags);
static void cache_file_builder_vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer);
static bool cache_file_builder_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *data_size);
static bool cache_file_builder_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer);

/* ---------- globals */

long cache_file_vertex_buffer_region::vertex_data_growth_quantum = NONE;
long cache_file_vertex_buffer_region::vertex_data_page_alignment_bits = NONE;

static geometry_vertex_buffer_interface const cache_file_builder_vertex_buffer_interface =
{
	cache_file_builder_vertex_buffer_new,
	cache_file_builder_vertex_buffer_delete,
	cache_file_builder_vertex_buffer_lock,
	cache_file_builder_vertex_buffer_unlock
};

static cache_file_vertex_buffer_region_globals_definition *region_globals;

/* ---------- code */

void cache_file_vertex_buffer_region::initialize_constants(void)
{
	SYSTEM_INFO system_info;

	GetSystemInfo(&system_info);
	vertex_data_growth_quantum = system_info.dwPageSize;
	match_assert(THIS_FILE, 130, is_power_of_2(vertex_data_growth_quantum));
	vertex_data_page_alignment_bits = floor_log2(vertex_data_growth_quantum);
}

cache_file_vertex_buffer_region::cache_file_vertex_buffer_region(cache_file_vertex_buffer_created_function created_function) :
	vertex_data_base((byte *)VirtualAlloc(NULL, VERTEX_DATA_MEMORY_LIMIT, MEM_RESERVE, PAGE_NOACCESS)),
	vertex_data_limit(vertex_data_base + VERTEX_DATA_MEMORY_LIMIT),
	dumped_vertex_buffer_data(false),
	vertex_buffer_dumped_real_base(NULL),
	vertex_buffer_dumped_virtual_base(NULL),
	vertex_data_dumped_real_base(NULL),
	vertex_data_dumped_virtual_base(NULL),
	created_function(created_function),
	old_vb_interface(NULL),
	current_vb_interface(NULL)
{
	match_assert(THIS_FILE, 147, vertex_data_base);

	vertex_data_next = vertex_data_base;
	vertex_data_end = vertex_data_base;
}

cache_file_vertex_buffer_region::~cache_file_vertex_buffer_region()
{
	match_assert(THIS_FILE, 155, pointer_difference(vertex_data_base, vertex_data_limit)==VERTEX_DATA_MEMORY_LIMIT);

	VirtualFree(vertex_data_base, VERTEX_DATA_MEMORY_LIMIT, MEM_RELEASE);
	hardware_vertex_buffers.clear();
	cache_file_vertex_buffers.clear();
	vertex_data_next = NULL;
	vertex_data_end = NULL;
}

bool cache_file_vertex_buffer_region::vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags)
{
	bool success;
	long stride = rasterizer_vertex_get_stride_from_declaration(declaration);

	match_assert(THIS_FILE, 179, vertex_buffer);
	match_assert(THIS_FILE, 180, declaration);

	csmemset(vertex_buffer, 0, sizeof(*vertex_buffer));

	if (count > 0)
	{
		if (allocate_vertex_buffer(count, stride, default_vertex_offset_bytes, 0, flags, &vertex_buffer->hardware_format))
		{
			vertex_buffer->declaration_index = declaration->declaration_index;
			vertex_buffer->count = (word)count;
			vertex_buffer->actual_vertex_offset_bytes = 0;
			vertex_buffer->default_vertex_offset_bytes = default_vertex_offset_bytes;
			success = true;
		}
		else
		{
			success = false;
		}

		if (success && cpu_access)
		{
			if (vertex_buffer_allocate_cpu_access(vertex_buffer, count, stride, default_vertex_offset_bytes))
			{
				success = true;
			}
			else
			{
				success = false;
				match_unreachable(THIS_FILE, 237);
			}
		}

		if (!success)
		{
			error(_error_silent, "### ERROR failed to create vertex buffer hardware format");
		}
		else
		{
			if (actual_vertex_offset_bytes > 0)
			{
				vertex_buffer_apply_offset(vertex_buffer, actual_vertex_offset_bytes, false);
			}

			if (vertex_data)
			{
				vertex_buffer_write_vertices(vertex_buffer, 0, count, vertex_data, vertex_data_size);
			}

			create_vertex_buffer(vertex_buffer, flags, true);
		}
	}
	else
	{
		success = false;
	}

	return success;
}

bool cache_file_vertex_buffer_region::vertex_buffer_write_vertices(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void const *vertex_data, long vertex_data_size)
{
	bool success = true;
	long stride = rasterizer_vertex_buffer_get_stride(vertex_buffer);

	match_assert(THIS_FILE, 266, vertex_buffer);
	match_assert(THIS_FILE, 267, vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 268, vertex_data);

	if (vertex_count > 0)
	{
		void *data = NULL;
		long data_size = 0;

		match_assert(THIS_FILE, 275, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));
		match_assert(THIS_FILE, 276, vertex_data_size==vertex_count*stride);

		if (vertex_buffer_lock(vertex_buffer, first_vertex_index, vertex_count, &data, &data_size))
		{
			match_assert(THIS_FILE, 285, data);
			match_assert(THIS_FILE, 286, data_size==vertex_data_size);

			csmemcpy(data, vertex_data, vertex_data_size);
			success = vertex_buffer_unlock(vertex_buffer);
		}
	}

	return success;
}

void cache_file_vertex_buffer_region::vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer)
{
	if (vertex_buffer->hardware_format)
	{
		long hardware_vertex_buffer_index = (long)vertex_buffer->hardware_format & ~HARDWARE_FORMAT_MASK;

		if (((long)vertex_buffer->hardware_format & HARDWARE_FORMAT_MASK) == HARDWARE_FORMAT_MASK
			&& hardware_vertex_buffers.is_valid_index(hardware_vertex_buffer_index))
		{
			remove_hardware_vertex_buffer(vertex_buffer, hardware_vertex_buffer_index);
		}
	}
}

bool cache_file_vertex_buffer_region::vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **out_buffer, long *out_buffer_size)
{
	bool success = true;
	long stride = rasterizer_vertex_buffer_get_stride(vertex_buffer);
	long offset = first_vertex_index * stride + vertex_buffer->default_vertex_offset_bytes;
	long hardware_vertex_buffer_index;
	byte *data_pointer;

	match_assert(THIS_FILE, 334, rasterizer_vertex_buffer_valid_range(vertex_buffer, first_vertex_index, vertex_count));

	hardware_vertex_buffer_index = (long)vertex_buffer->hardware_format & ~HARDWARE_FORMAT_MASK;

	if (((long)vertex_buffer->hardware_format & HARDWARE_FORMAT_MASK) == HARDWARE_FORMAT_MASK
		&& hardware_vertex_buffers.is_valid_index(hardware_vertex_buffer_index))
	{
		data_pointer = (byte *)get_hardware_vertex_buffer(vertex_buffer->hardware_format)->hardware_format.Data;
	}
	else
	{
		byte *vertex_buffer_dumped_end = vertex_buffer_dumped_virtual_base + hardware_vertex_buffers.count * sizeof(xbox_vertex_buffer);
		byte *vertex_data_dumped_end = vertex_data_dumped_virtual_base + pointer_difference(vertex_data_base, vertex_data_next);
		byte *hardware_format;

		match_assert(THIS_FILE, 357, dumped_vertex_buffer_data);

		hardware_format = (byte *)vertex_buffer->hardware_format;

		match_assert(THIS_FILE, 361, hardware_format);
		match_assert(THIS_FILE, 362, hardware_format>=vertex_buffer_dumped_virtual_base && hardware_format<vertex_buffer_dumped_end);

		hardware_format += vertex_buffer_dumped_real_base - vertex_buffer_dumped_virtual_base;
		data_pointer = (byte *)((xbox_vertex_buffer *)hardware_format)->Data;

		match_assert(THIS_FILE, 369, data_pointer>=vertex_data_dumped_virtual_base && data_pointer<vertex_data_dumped_end);

		data_pointer += vertex_data_dumped_real_base - vertex_data_dumped_virtual_base;
	}

	match_assert(THIS_FILE, 374, data_pointer);

	*out_buffer = data_pointer + offset;
	if (!*out_buffer)
	{
		success = false;
		*out_buffer = NULL;
	}

	match_assert(THIS_FILE, 381, out_buffer_size);
	*out_buffer_size = vertex_count * stride;

	return success;
}

bool cache_file_vertex_buffer_region::vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer)
{
	long hardware_vertex_buffer_index;
	byte *data_pointer;

	match_assert(THIS_FILE, 393, vertex_buffer);
	match_assert(THIS_FILE, 394, vertex_buffer->hardware_format);

	hardware_vertex_buffer_index = (long)vertex_buffer->hardware_format & ~HARDWARE_FORMAT_MASK;

	if (((long)vertex_buffer->hardware_format & HARDWARE_FORMAT_MASK) == HARDWARE_FORMAT_MASK
		&& hardware_vertex_buffers.is_valid_index(hardware_vertex_buffer_index))
	{
		data_pointer = (byte *)get_hardware_vertex_buffer(vertex_buffer->hardware_format)->hardware_format.Data;
	}
	else
	{
		byte *vertex_buffer_dumped_end = vertex_buffer_dumped_virtual_base + hardware_vertex_buffers.count * sizeof(xbox_vertex_buffer);
		byte *vertex_data_dumped_end = vertex_data_dumped_virtual_base + pointer_difference(vertex_data_base, vertex_data_next);
		byte *hardware_format;

		match_assert(THIS_FILE, 417, dumped_vertex_buffer_data);

		hardware_format = (byte *)vertex_buffer->hardware_format;

		match_assert(THIS_FILE, 421, hardware_format);
		match_assert(THIS_FILE, 422, hardware_format>=vertex_buffer_dumped_virtual_base && hardware_format<vertex_buffer_dumped_end);

		hardware_format += vertex_buffer_dumped_real_base - vertex_buffer_dumped_virtual_base;
		data_pointer = (byte *)((xbox_vertex_buffer *)hardware_format)->Data;

		match_assert(THIS_FILE, 429, data_pointer>=vertex_data_dumped_virtual_base && data_pointer<vertex_data_dumped_end);

		data_pointer += vertex_data_dumped_real_base - vertex_data_dumped_virtual_base;
	}

	match_assert(THIS_FILE, 434, data_pointer);

	return true;
}

bool cache_file_vertex_buffer_region::vertex_buffer_allocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer, long vertex_count, long stride, long default_vertex_offset_bytes)
{
	void *data = NULL;
	long expected_buffer_size = 0;

	match_assert(THIS_FILE, 449, vertex_buffer);

	if (!vertex_buffer_lock(vertex_buffer, 0, vertex_count, &data, &expected_buffer_size))
	{
		return false;
	}

		match_assert(THIS_FILE, 463, data);
		match_assert(THIS_FILE, 464, expected_buffer_size==vertex_count*stride);

		vertex_buffer->base_address = data;

	if (!vertex_buffer_unlock(vertex_buffer))
	{
		return false;
	}

	return true;
}

void cache_file_vertex_buffer_region::vertex_buffer_apply_offset(rasterizer_vertex_buffer *vertex_buffer, long actual_vertex_offset_bytes, bool unused)
{
	hardware_vertex_buffer *d3d_vertex_buffer;

	match_assert(THIS_FILE, 499, vertex_buffer);
	match_assert(THIS_FILE, 500, actual_vertex_offset_bytes>0);

	d3d_vertex_buffer = get_hardware_vertex_buffer(vertex_buffer->hardware_format);
	match_assert(THIS_FILE, 502, d3d_vertex_buffer);

	match_assert(THIS_FILE, 504, vertex_buffer->actual_vertex_offset_bytes==0);
	vertex_buffer->actual_vertex_offset_bytes = actual_vertex_offset_bytes;

	if (vertex_buffer->base_address)
	{
		vertex_buffer->base_address = (byte *)vertex_buffer->base_address - vertex_buffer->actual_vertex_offset_bytes;
	}

	d3d_vertex_buffer->hardware_format.Data -= vertex_buffer->actual_vertex_offset_bytes;
}

bool cache_file_vertex_buffer_region::allocate_vertex_buffer(long vertex_count, long stride, long default_vertex_offset_bytes, long usage, long flags, void **out_hardware_format)
{
	bool success = true;
	long vertex_data_size = vertex_count * stride + default_vertex_offset_bytes;
	long hardware_vertex_buffer_index = hardware_vertex_buffers.new_element_index();
	hardware_vertex_buffer *new_vertex_buffer = hardware_vertex_buffers.get_element(hardware_vertex_buffer_index);

	match_assert(THIS_FILE, 555, out_hardware_format);

	new_vertex_buffer->vertex_data_size = vertex_data_size;
	new_vertex_buffer->vertex_data_address = allocate_vertex_data(vertex_data_size);

	if (new_vertex_buffer->vertex_data_address)
	{
		csmemset(&new_vertex_buffer->hardware_format, 0, sizeof(new_vertex_buffer->hardware_format));
		new_vertex_buffer->hardware_format.Data = (unsigned long)new_vertex_buffer->vertex_data_address;
		*out_hardware_format = (void *)(hardware_vertex_buffer_index | HARDWARE_FORMAT_MASK);
	}

	return success;
}

void cache_file_vertex_buffer_region::dump_vertex_buffer_data(void *buffer, void *real_base, void *virtual_base, cache_file_vertex_data_definition *definition)
{
	xbox_vertex_buffer *output_vertex_buffers;
	void *output_vertex_buffers_virtual_address;
	void *output_vertex_data;
	void *output_vertex_data_virtual_address;
	long vertex_buffer_count;
	long vertex_data_size;

	match_assert(THIS_FILE, 586, !dumped_vertex_buffer_data);

	vertex_buffer_count = hardware_vertex_buffers.count;
	output_vertex_buffers = (xbox_vertex_buffer *)align_pointer(buffer, 2);
	output_vertex_buffers_virtual_address = offset_pointer(virtual_base, pointer_difference(real_base, output_vertex_buffers));

	if (vertex_buffer_count > 0)
	{
		for (long hardware_vertex_buffer_index = 0; hardware_vertex_buffer_index < hardware_vertex_buffers.count; hardware_vertex_buffer_index++)
		{
			hardware_vertex_buffer *hardware_vertex_buffer = hardware_vertex_buffers.get_element(hardware_vertex_buffer_index);

			match_vassert(THIS_FILE, 606, hardware_vertex_buffer->vertex_data_address, "someone has deleted a vertex buffer but not a hacked vertex buffer pointing at it");
			match_assert(THIS_FILE, 608, hardware_vertex_buffer->vertex_data_address>=vertex_data_base && (byte *) hardware_vertex_buffer->vertex_data_address+hardware_vertex_buffer->vertex_data_size<=vertex_data_next);

			output_vertex_buffers[hardware_vertex_buffer_index] = hardware_vertex_buffer->hardware_format;
		}

		definition->vertex_buffers = offset_pointer(virtual_base, pointer_difference(real_base, output_vertex_buffers));
		buffer = offset_pointer(output_vertex_buffers, hardware_vertex_buffers.element_size * hardware_vertex_buffers.count);
	}
	else
	{
		definition->vertex_buffers = NULL;
	}

	definition->vertex_buffer_count = vertex_buffer_count;
	vertex_data_size = pointer_difference(vertex_data_base, vertex_data_next);

	{
		array_template<long> cache_file_vertex_buffer_indices;
		long cache_file_vertex_buffer_index_count;
		long hardware_vertex_buffer_index;

		output_vertex_data = align_pointer(buffer, VERTEX_DATA_ALIGNMENT_BITS);
		output_vertex_data_virtual_address = offset_pointer(virtual_base, pointer_difference(real_base, output_vertex_data));
		csmemcpy(output_vertex_data, vertex_data_base, vertex_data_size);

		cache_file_vertex_buffer_index_count = definition->vertex_buffer_count;
		cache_file_vertex_buffer_indices.resize_fill(cache_file_vertex_buffer_index_count, 0);

		/* find all of them before the first one changes */
		for (hardware_vertex_buffer_index = 0; hardware_vertex_buffer_index < definition->vertex_buffer_count; hardware_vertex_buffer_index++)
		{
			long cache_file_vertex_buffer_index = find_cache_file_vertex_buffer_from_hardware_vertex_buffer(hardware_vertex_buffer_index);
			cache_file_vertex_buffer *cache_file_vertex_buffer = cache_file_vertex_buffers.get_element(cache_file_vertex_buffer_index);
			rasterizer_vertex_buffer *tag_vertex_buffer = cache_file_vertex_buffer->tag_vertex_buffer;
			hardware_vertex_buffer *hardware_vertex_buffer = hardware_vertex_buffers.get_element(hardware_vertex_buffer_index);
			xbox_vertex_buffer *output_vertex_buffer = &output_vertex_buffers[hardware_vertex_buffer_index];

			match_assert(THIS_FILE, 651, tag_vertex_buffer!=NULL);
			match_assert(THIS_FILE, 652, get_hardware_vertex_buffer(tag_vertex_buffer->hardware_format)==hardware_vertex_buffer);
			match_assert(THIS_FILE, 653, hardware_vertex_buffer->hardware_format.Data==output_vertex_buffer->Data);

			cache_file_vertex_buffer_indices.element(hardware_vertex_buffer_index) = cache_file_vertex_buffer_index;
		}

		for (hardware_vertex_buffer_index = 0; hardware_vertex_buffer_index < definition->vertex_buffer_count; hardware_vertex_buffer_index++)
		{
			long cache_file_vertex_buffer_index = cache_file_vertex_buffer_indices.element(hardware_vertex_buffer_index);
			cache_file_vertex_buffer *cache_file_vertex_buffer = cache_file_vertex_buffers.get_element(cache_file_vertex_buffer_index);
			rasterizer_vertex_buffer *tag_vertex_buffer = cache_file_vertex_buffer->tag_vertex_buffer;
			hardware_vertex_buffer *hardware_vertex_buffer = hardware_vertex_buffers.get_element(hardware_vertex_buffer_index);
			xbox_vertex_buffer *output_vertex_buffer = &output_vertex_buffers[hardware_vertex_buffer_index];

			match_assert(THIS_FILE, 673, tag_vertex_buffer!=NULL);
			match_assert(THIS_FILE, 674, get_hardware_vertex_buffer(tag_vertex_buffer->hardware_format)==hardware_vertex_buffer);
			match_assert(THIS_FILE, 675, hardware_vertex_buffer->hardware_format.Data==output_vertex_buffer->Data);

			output_vertex_buffer->Data = (unsigned long)offset_pointer(output_vertex_data_virtual_address, pointer_difference(vertex_data_base, (void *)hardware_vertex_buffer->hardware_format.Data));

			if (virtual_base)
			{
				tag_vertex_buffer->hardware_format = offset_pointer(virtual_base, pointer_difference(real_base, output_vertex_buffer));
				tag_vertex_buffer->base_address = (void *)output_vertex_buffer->Data;
			}

			{
				long out_offset = pointer_difference(output_vertex_data_virtual_address, (void *)output_vertex_buffer->Data);
				long original_offset = pointer_difference(vertex_data_base, (void *)hardware_vertex_buffer->hardware_format.Data);

				match_assert(THIS_FILE, 707, out_offset==original_offset);

				if (out_offset >= 0)
				{
					void *out_real_address = offset_pointer(real_base, pointer_difference(virtual_base, (void *)output_vertex_buffer->Data));

					match_assert(THIS_FILE, 721, memcmp( out_real_address, (void *)hardware_vertex_buffer->hardware_format.Data, rasterizer_vertex_buffer_get_size(tag_vertex_buffer) )==0);
				}
				else
				{
					/* the vertices begin before the first one of the region */
					void *out_real_address = offset_pointer(real_base, pointer_difference(virtual_base, (void *)(output_vertex_buffer->Data - out_offset)));
					void *real_data_address = (void *)(hardware_vertex_buffer->hardware_format.Data - out_offset);

					match_assert(THIS_FILE, 739, memcmp( out_real_address, real_data_address, rasterizer_vertex_buffer_get_size(tag_vertex_buffer) )==0);
				}
			}
		}

		buffer = offset_pointer(output_vertex_data, vertex_data_size);

		if (virtual_base)
		{
			dumped_vertex_buffer_data = true;
			vertex_buffer_dumped_real_base = (byte *)output_vertex_buffers;
			vertex_buffer_dumped_virtual_base = (byte *)output_vertex_buffers_virtual_address;
			vertex_data_dumped_real_base = (byte *)output_vertex_data;
			vertex_data_dumped_virtual_base = (byte *)output_vertex_data_virtual_address;
		}
	}

	definition->end = buffer;
}

void cache_file_vertex_buffer_region::activate(geometry_vertex_buffer_interface const *vb_interface)
{
	match_assert(THIS_FILE, 770, current_vb_interface==NULL);
	match_assert(THIS_FILE, 771, old_vb_interface==NULL);

	current_vb_interface = vb_interface;
	old_vb_interface = geometry_vertex_buffer_interface_set(current_vb_interface);
}

void cache_file_vertex_buffer_region::deactivate(void)
{
	geometry_vertex_buffer_interface const *sanity_check_vb_interface = geometry_vertex_buffer_interface_set(old_vb_interface);

	match_assert(THIS_FILE, 783, current_vb_interface==sanity_check_vb_interface);

	current_vb_interface = NULL;
	old_vb_interface = NULL;
}

void *cache_file_vertex_buffer_region::allocate_vertex_data(long size)
{
	byte *vertex_data = vertex_data_next;
	byte *commit_start = vertex_data_end;

	if (pointer_difference(vertex_data, commit_start) < size)
	{
		vertex_data_end = vertex_data + size;
		vertex_data_end = (byte *)align_pointer(vertex_data_end, vertex_data_page_alignment_bits);
		match_assert(THIS_FILE, 803, vertex_data_end<=vertex_data_limit);
		match_assert(THIS_FILE, 804, pointer_difference(commit_start, vertex_data_end)%vertex_data_growth_quantum==0);

		VirtualAlloc(commit_start, pointer_difference(commit_start, vertex_data_end), MEM_COMMIT, PAGE_READWRITE);
	}

	vertex_data_next = vertex_data + size;

	return vertex_data;
}

void cache_file_vertex_buffer_region::create_vertex_buffer(rasterizer_vertex_buffer *tag_vertex_buffer, long flags, bool created)
{
	cache_file_vertex_buffer *new_vertex_buffer = cache_file_vertex_buffers.get_new_element();

	match_assert(THIS_FILE, 822, tag_vertex_buffer);

	new_vertex_buffer->flags = flags;
	new_vertex_buffer->vertex_count = tag_vertex_buffer->count;
	new_vertex_buffer->declaration_index = tag_vertex_buffer->declaration_index;
	new_vertex_buffer->tag_vertex_buffer = tag_vertex_buffer;
	match_assert(THIS_FILE, 828, ((long)tag_vertex_buffer->hardware_format & HARDWARE_FORMAT_MASK)==HARDWARE_FORMAT_MASK);
	match_assert(THIS_FILE, 829, hardware_vertex_buffers.is_valid_index((long)tag_vertex_buffer->hardware_format & ~HARDWARE_FORMAT_MASK));

	if (created_function)
	{
		created_function(tag_vertex_buffer, flags, created);
	}
}

rasterizer_vertex_buffer *cache_file_vertex_buffer_region::get_tag_vertex_buffer(long cache_file_vertex_buffer_index)
{
	cache_file_vertex_buffer *cache_file_vertex_buffer = cache_file_vertex_buffers.get_element(cache_file_vertex_buffer_index);
	rasterizer_vertex_buffer *tag_vertex_buffer = cache_file_vertex_buffer->tag_vertex_buffer;

	match_assert(THIS_FILE, 844, tag_vertex_buffer);
	match_assert(THIS_FILE, 845, tag_vertex_buffer->declaration_index==cache_file_vertex_buffer->declaration_index);
	match_assert(THIS_FILE, 846, tag_vertex_buffer->count==cache_file_vertex_buffer->vertex_count);

	return tag_vertex_buffer;
}

long cache_file_vertex_buffer_region::find_cache_file_vertex_buffer_from_hardware_vertex_buffer(long hardware_vertex_buffer_index)
{
	long result = 0;

	match_assert(THIS_FILE, 857, hardware_vertex_buffer_index>=0 && hardware_vertex_buffer_index<hardware_vertex_buffers.count);

	for (long cache_file_vertex_buffer_index = 0; cache_file_vertex_buffer_index < cache_file_vertex_buffers.count; cache_file_vertex_buffer_index++)
	{
		rasterizer_vertex_buffer *tag_vertex_buffer = get_tag_vertex_buffer(cache_file_vertex_buffer_index);
		long this_hardware_vertex_buffer_index;

		match_assert(THIS_FILE, 865, (((long)tag_vertex_buffer->hardware_format) & HARDWARE_FORMAT_MASK)==HARDWARE_FORMAT_MASK);
		this_hardware_vertex_buffer_index = (long)tag_vertex_buffer->hardware_format & ~HARDWARE_FORMAT_MASK;
		match_assert(THIS_FILE, 867, hardware_vertex_buffers.is_valid_index(this_hardware_vertex_buffer_index));

		if (this_hardware_vertex_buffer_index == hardware_vertex_buffer_index)
		{
			result = cache_file_vertex_buffer_index;
			break;
		}
	}

	return result;
}

hardware_vertex_buffer *cache_file_vertex_buffer_region::get_hardware_vertex_buffer(void *hardware_format)
{
	long hardware_vertex_buffer_index;

	match_assert(THIS_FILE, 884, (((long) hardware_format) & HARDWARE_FORMAT_MASK)==HARDWARE_FORMAT_MASK);

	hardware_vertex_buffer_index = (long)hardware_format & ~HARDWARE_FORMAT_MASK;

	return hardware_vertex_buffers.get_element(hardware_vertex_buffer_index);
}

/* Moves the vertices behind it to its place, and changes the indices and the addresses of the vertex buffers that follow. */
void cache_file_vertex_buffer_region::remove_hardware_vertex_buffer(rasterizer_vertex_buffer *vertex_buffer, long hardware_vertex_buffer_index)
{
	long cache_file_vertex_buffer_index = find_cache_file_vertex_buffer_from_hardware_vertex_buffer(hardware_vertex_buffer_index);

	match_assert(THIS_FILE, 897, get_tag_vertex_buffer(cache_file_vertex_buffer_index)==vertex_buffer);

	if (hardware_vertex_buffer_index < hardware_vertex_buffers.count - 1)
	{
		long update_cache_file_vertex_buffer_index;
		long update_hardware_vertex_buffer_index;

		for (update_cache_file_vertex_buffer_index = 0; update_cache_file_vertex_buffer_index < cache_file_vertex_buffers.count; update_cache_file_vertex_buffer_index++)
		{
			rasterizer_vertex_buffer *update_vertex_buffer = get_tag_vertex_buffer(update_cache_file_vertex_buffer_index);
			long update_hardware_vertex_buffer_index;

			match_assert(THIS_FILE, 914, (((long) update_vertex_buffer->hardware_format) & HARDWARE_FORMAT_MASK)==HARDWARE_FORMAT_MASK);
			update_hardware_vertex_buffer_index = (long)update_vertex_buffer->hardware_format & ~HARDWARE_FORMAT_MASK;
			match_assert(THIS_FILE, 916, hardware_vertex_buffers.is_valid_index(update_hardware_vertex_buffer_index));

			if (update_hardware_vertex_buffer_index < hardware_vertex_buffer_index)
			{
				/* it stays where it is */
			}
			else if (update_hardware_vertex_buffer_index > hardware_vertex_buffer_index)
			{
				update_vertex_buffer->hardware_format = (void *)((update_hardware_vertex_buffer_index - 1) | HARDWARE_FORMAT_MASK);
			}
			else
			{
				match_assert(THIS_FILE, 930, update_cache_file_vertex_buffer_index==cache_file_vertex_buffer_index);
			}
		}

		void *vertex_data_deletion_start = hardware_vertex_buffers.get_element(hardware_vertex_buffer_index)->vertex_data_address;
		void *vertex_data_move_start = NULL;
		long vertex_data_move_size = 0;
		long vertex_data_move_amount = 0;

		for (update_hardware_vertex_buffer_index = 0; update_hardware_vertex_buffer_index < hardware_vertex_buffers.count; update_hardware_vertex_buffer_index++)
		{
			void *vertex_address = hardware_vertex_buffers.get_element(update_hardware_vertex_buffer_index)->vertex_data_address;

			if (update_hardware_vertex_buffer_index < hardware_vertex_buffer_index)
			{
				match_assert(THIS_FILE, 952, vertex_address<vertex_data_deletion_start);
			}
			else if (update_hardware_vertex_buffer_index > hardware_vertex_buffer_index)
			{
				if (!vertex_data_move_start)
				{
					match_assert(THIS_FILE, 960, vertex_address>vertex_data_deletion_start);

					vertex_data_move_start = vertex_address;
					vertex_data_move_size = pointer_difference(vertex_address, vertex_data_next);
					vertex_data_move_amount = pointer_difference(vertex_data_deletion_start, vertex_address);
				}
				else
				{
					match_assert(THIS_FILE, 970, vertex_address>vertex_data_move_start);
					match_assert(THIS_FILE, 971, vertex_address<(byte *)vertex_data_move_start+vertex_data_move_size);
				}
			}
			else
			{
				match_assert(THIS_FILE, 977, vertex_address==vertex_data_deletion_start);
			}
		}

		if (vertex_data_move_start)
		{
			match_assert(THIS_FILE, 989, vertex_data_move_size && vertex_data_move_amount);
			match_assert(THIS_FILE, 990, align_pointer(vertex_data_move_start, VERTEX_DATA_ALIGNMENT_BITS)==vertex_data_move_start);
			match_assert(THIS_FILE, 991, align_pointer(vertex_data_deletion_start, VERTEX_DATA_ALIGNMENT_BITS)==vertex_data_deletion_start);

			csmemmove(vertex_data_deletion_start, vertex_data_move_start, vertex_data_move_size);
		}

		vertex_data_next -= vertex_data_move_amount;

		for (update_hardware_vertex_buffer_index = 0; update_hardware_vertex_buffer_index < hardware_vertex_buffers.count; update_hardware_vertex_buffer_index++)
		{
			hardware_vertex_buffer *update_hardware_vertex_buffer = hardware_vertex_buffers.get_element(update_hardware_vertex_buffer_index);
			void *vertex_address = update_hardware_vertex_buffer->vertex_data_address;

			if (vertex_address)
			{
				if (vertex_address < vertex_data_deletion_start)
				{
					match_assert(THIS_FILE, 1013, update_hardware_vertex_buffer_index<hardware_vertex_buffer_index);
				}
				else if (vertex_address > vertex_data_deletion_start)
				{
					void *new_vertex_address;

					match_assert(THIS_FILE, 1020, update_hardware_vertex_buffer_index>hardware_vertex_buffer_index);

					new_vertex_address = offset_pointer(vertex_address, -vertex_data_move_amount);
					match_assert(THIS_FILE, 1024, new_vertex_address>=vertex_data_deletion_start);

					update_hardware_vertex_buffer->vertex_data_address = new_vertex_address;
					update_hardware_vertex_buffer->hardware_format.Data += pointer_difference(vertex_address, new_vertex_address);
					match_assert(THIS_FILE, 1030, update_hardware_vertex_buffer->vertex_data_address>=vertex_data_base);
				}
				else
				{
					match_assert(THIS_FILE, 1035, update_hardware_vertex_buffer_index==hardware_vertex_buffer_index);
				}
			}
		}
	}

	cache_file_vertex_buffers.delete_element(cache_file_vertex_buffer_index);
	hardware_vertex_buffers.delete_element(hardware_vertex_buffer_index);
}

void cache_file_vertex_buffer_regions_initialize(void)
{
	region_globals = new cache_file_vertex_buffer_region_globals_definition;
	match_assert(THIS_FILE, 1092, region_globals);

	cache_file_vertex_buffer_region::initialize_constants();
}

void cache_file_vertex_buffer_regions_dispose(void)
{
	delete region_globals;
	region_globals = NULL;
}

unsigned long create_cache_file_vertex_buffer_region(cache_file_vertex_buffer_created_function created_function)
{
	unsigned long region_index = region_globals->next_region_index++;

	region_globals->region_map[region_index].reset(new cache_file_vertex_buffer_region(created_function));

	return region_index;
}

unsigned long set_active_cache_file_vertex_buffer_region(unsigned long new_region_index)
{
	unsigned long old_region_index = region_globals->active_region_index;

	if (region_globals->active_region.get())
	{
		region_globals->active_region.get()->deactivate();
	}

	if (new_region_index != NONE)
	{
		match_assert(THIS_FILE, 1126, region_globals->region_map.find(new_region_index)!=region_globals->region_map.end());
		region_globals->active_region = region_globals->region_map[new_region_index];
	}
	else
	{
		region_globals->active_region.reset();
	}

	region_globals->active_region_index = new_region_index;

	if (region_globals->active_region.get())
	{
		region_globals->active_region.get()->activate(&cache_file_builder_vertex_buffer_interface);
	}

	return old_region_index;
}

void set_cache_file_vertex_buffer_region_key(unsigned long region_index, unsigned long key)
{
	std::map<unsigned long, unsigned long>::iterator iterator = region_globals->key_map.find(key);

	if (iterator != region_globals->key_map.end())
	{
		match_warn(THIS_FILE, 1152, false);
	}

	region_globals->key_map[key] = region_index;
}

unsigned long get_cache_file_vertex_buffer_region_from_key(unsigned long key)
{
	unsigned long region_index = NONE;
	std::map<unsigned long, unsigned long>::const_iterator iterator = region_globals->key_map.find(key);

	if (iterator != region_globals->key_map.end())
	{
		region_index = iterator->second;
	}

	return region_index;
}

void dump_cache_file_vertex_buffer_region_data(unsigned long region_index, void *buffer, void *real_base, void *virtual_base, cache_file_vertex_data_definition *definition)
{
	match_assert(THIS_FILE, 1180, region_globals->region_map.find(region_index)!=region_globals->region_map.end());

	region_globals->region_map[region_index]->dump_vertex_buffer_data(buffer, real_base, virtual_base, definition);
}

void free_cache_file_vertex_buffer_region(unsigned long region_index)
{
	region_globals->region_map.erase(region_index);
}

static bool cache_file_builder_vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags)
{
	match_assert(THIS_FILE, 1208, region_globals->active_region.get());

	return region_globals->active_region.get()->vertex_buffer_new(vertex_buffer, declaration, count, actual_vertex_offset_bytes, default_vertex_offset_bytes, cpu_access, vertex_data, vertex_data_size, flags);
}

static void cache_file_builder_vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer)
{
	match_assert(THIS_FILE, 1216, region_globals->active_region.get());

	region_globals->active_region.get()->vertex_buffer_delete(vertex_buffer);
}

static bool cache_file_builder_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *data_size)
{
	match_assert(THIS_FILE, 1229, region_globals->active_region.get());

	return region_globals->active_region.get()->vertex_buffer_lock(vertex_buffer, first_vertex_index, vertex_count, data, data_size);
}

static bool cache_file_builder_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer)
{
	match_assert(THIS_FILE, 1237, region_globals->active_region.get());

	return region_globals->active_region.get()->vertex_buffer_unlock(vertex_buffer);
}
