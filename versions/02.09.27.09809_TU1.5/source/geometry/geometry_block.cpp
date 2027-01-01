/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "geometry/geometry_block.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_groups.h"

#ifdef OPENH2_NATIVE
/* port: bound section links by the loaded owner. */
#include "cache/cache_files.h"
#include <stdexcept>
#else
#include <xtl.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\geometry\\geometry_block.cpp"

#define GEOMETRY_BLOCK_HEADER_SIGNATURE 'blkh'
#define GEOMETRY_BLOCK_RESOURCE_SIGNATURE 'rsrc'
#define GEOMETRY_BLOCK_FOOTER_SIGNATURE 'blkf'

/* ---------- macros */

/* A block is a header, the section data, the resource data and a footer. Every resource has a signature in front of it. */
#define block_get_section_data_base(block_info) \
	(sizeof(geometry_block_header))
#define block_get_resource_data_base(block_info) \
	(block_get_section_data_base(block_info) + (block_info)->section_data_size)
#define block_get_footer_base(block_info) \
	(block_get_resource_data_base(block_info) + (block_info)->resource_data_size)
#define block_get_total_size(block_info) \
	(block_get_footer_base(block_info) + sizeof(geometry_block_footer))

/* ---------- structures */

struct geometry_block_header
{
	unsigned long signature;
	long resource_data_size;
};

struct geometry_block_resource_header
{
	unsigned long signature;
};

struct geometry_block_footer
{
	unsigned long signature;
};

/* ---------- prototypes */

static void *geometry_section_get_resource_pointer(geometry_block_info const *block_info, geometry_block_resource const *resource, long block_data_size, byte const *block_data);

/* ---------- public code */

bool geometry_block_info_valid(geometry_block_info const *block_info)
{
	bool valid = true;

	valid = valid && block_info;
	valid = valid && block_info->section_data_size > 0;
	valid = valid && block_info->resource_data_size >= 0;

	return valid;
}

#ifdef OPENH2_NATIVE
/* port: a cached tag block is adjacent to its block info in either order. */
static bool geometry_section_owner_valid(geometry_block_info const *info)
{
	long offset = info->owner_tag_section_offset;
	if (offset != -(long)sizeof(tag_block) && offset != (long)sizeof(*info))
		return false;
	unsigned long first = (unsigned long)info + (offset < 0 ? offset : 0);
	if (first % alignof(geometry_block_info) ||
		!cache_file_tag_contains(info->owner_tag_index, (void const *)first, 1, sizeof(*info) + sizeof(tag_block)))
		return false;

	tag_block const &resources = info->resources;
	if (!resources.count)
		return true;
	unsigned long table = (unsigned long)resources.address;
	if (table % alignof(geometry_block_resource) ||
		!cache_file_tag_contains(info->owner_tag_index, resources.address, resources.count, sizeof(geometry_block_resource)))
		return false;
	return first < table ? table - first >= sizeof(*info) + sizeof(tag_block) :
		(unsigned long)resources.count <= (first - table) / sizeof(geometry_block_resource);
}

/* port: check every locator before reconstructing the section or registering buffers. */
static bool geometry_section_resources_valid(geometry_block_info const *info, long size, byte const *data)
{
	if (!info || (unsigned long)info % alignof(geometry_block_info) || !geometry_block_info_valid(info) ||
		!data || !pointer_is_aligned((void *)data, 6) ||
		size != info->geometry_block_size || size < (long)(sizeof(geometry_block_header) + sizeof(geometry_block_footer)))
		return false;

	long payload = size - sizeof(geometry_block_header) - sizeof(geometry_block_footer);
	if (info->section_data_size > payload || info->resource_data_size != payload - info->section_data_size ||
		payload % alignof(geometry_block_footer) || !geometry_section_owner_valid(info))
		return false;

	byte const *section = data + sizeof(geometry_block_header);
	byte const *resources = section + info->section_data_size;
	long end = 0;
	long next_locator = 0;
	long vertex_locator = NONE;
	long vertex_count = 0;
	rasterizer_vertex_buffer const *buffers = NULL;
	for (long i = 0; i < info->resources.count; i++)
	{
		geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&info->resources, i, geometry_block_resource const);
		long offset = resource->resource_data_offset;
		if (offset == NONE)
			continue;
		long bytes = resource->resource_data_size;
		if (!resource->type.in_range() || offset < end || offset - end < (long)sizeof(geometry_block_resource_header) ||
			bytes < 0 || bytes > info->resource_data_size - offset ||
			resource->alignment_bits < 0 || resource->alignment_bits >= LONG_BITS - 1 ||
			(unsigned long)(resources + offset) % alignof(geometry_block_resource_header) ||
			!pointer_is_aligned((void *)(resources + offset), resource->alignment_bits))
			return false;
		end = offset + bytes;

		long locator = resource->primary_locator;
		long element = resource->secondary_locator;
		bool vertex = resource->type == _geometry_block_resource_vertex_buffer;
		bool nested = vertex && element != (word)NONE;
		if (!nested)
		{
			long width = vertex ? sizeof(rasterizer_vertex_buffer) :
				resource->type == _geometry_block_resource_tag_block ? sizeof(tag_block) : sizeof(tag_data);
			if (locator < next_locator || locator % sizeof(long) || width > info->section_data_size - locator)
				return false;
			next_locator = locator + width;
			vertex_locator = NONE;
		}

		if (resource->type == _geometry_block_resource_tag_block)
		{
			if (!element || bytes % element)
				return false;
			if (element == sizeof(rasterizer_vertex_buffer))
			{
				vertex_locator = locator;
				vertex_count = bytes / element;
				buffers = (rasterizer_vertex_buffer const *)(resources + offset);
			}
		}
		else if (vertex)
		{
			if (nested && (locator != vertex_locator || element >= vertex_count))
				return false;
			rasterizer_vertex_buffer const *buffer = nested ? buffers + element : (rasterizer_vertex_buffer const *)(section + locator);
			long start = buffer->default_vertex_offset_bytes;
			if (!buffer->stride || start < 0 || start > bytes || bytes % buffer->stride ||
				start % buffer->stride || (bytes - start) / buffer->stride > UNSIGNED_SHORT_MAX)
				return false;
		}
		else if (!(resource->type == _geometry_block_resource_tag_data))
			return false;
	}
	return true;
}
#endif

void geometry_section_reconstruct_from_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
{
#ifdef OPENH2_NATIVE
	/* port: verify the transfer before publishing its section. */
	if (!geometry_section_verify_block(block_info, block_data_size, block_data))
		throw std::runtime_error("Invalid geometry block");
#endif
	tag_block *section_block;
	byte *section_address;

	match_assert(THIS_FILE, 1169, block_info);
	match_assert(THIS_FILE, 1170, geometry_block_info_valid(block_info));
	match_assert(THIS_FILE, 1173, block_data);
	match_assert(THIS_FILE, 1174, (size_t)block_data_size==block_get_total_size(block_info));
	match_assert(THIS_FILE, 1178, pointer_is_aligned((void *) block_data, 6));
	match_assert(THIS_FILE, 1181, block_info->owner_tag_index!=NONE);

	if (block_info->owner_tag_section_offset <= -(long)sizeof(tag_block))
	{
		/* the section block is before the block info */
	}
	else if (block_info->owner_tag_section_offset >= sizeof(geometry_block_info))
	{
		/* the section block is after the block info */
	}
	else
	{
		match_vassert(THIS_FILE, 1196, false, "geometry_section_reconstruct_from_block: you must call geometry_block_link before reconstructing a block");
	}

	section_block = (tag_block *)((byte *)block_info + block_info->owner_tag_section_offset);
#ifdef OPENH2_NATIVE
	/* port: never replace a live section. */
	if (section_block->count || section_block->address)
		throw std::runtime_error("Geometry section already loaded");
#endif
	match_assert(THIS_FILE, 1201, section_block->count==0);
	match_assert(THIS_FILE, 1202, section_block->address==NULL);
	match_assert(THIS_FILE, 1205, block_info->section_data_size>0 && block_info->section_data_size+block_get_section_data_base(block_info)<block_data_size);

	section_address = (byte *)block_data + block_get_section_data_base(block_info);
	section_block->count = 1;
	section_block->address = section_address;

	for (long resource_index = 0; resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);

		if (resource->resource_data_offset != NONE)
		{
			void *resource_pointer = geometry_section_get_resource_pointer(block_info, resource, block_data_size, block_data);

			switch (resource->type)
			{
				case _geometry_block_resource_tag_block:
				{
					tag_block *block;
					long block_element_size;

					match_assert(THIS_FILE, 1236, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
					block = (tag_block *)(section_address + resource->primary_locator);
					block_element_size = resource->secondary_locator;
					match_assert(THIS_FILE, 1241, block_element_size>0);
					match_assert(THIS_FILE, 1242, resource->resource_data_size % block_element_size == 0);

					block->count = resource->resource_data_size / block_element_size;
					block->address = resource_pointer;
					break;
				}
				case _geometry_block_resource_tag_data:
				{
					tag_data *data;

					match_assert(THIS_FILE, 1257, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_data)<=block_info->section_data_size);
					data = (tag_data *)(section_address + resource->primary_locator);

					data->size = resource->resource_data_size;
					data->address = resource_pointer;
					break;
				}
				case _geometry_block_resource_vertex_buffer:
				{
					rasterizer_vertex_buffer *vertex_buffer;
					long vertex_count;

					if (resource->secondary_locator == (word)NONE)
					{
						match_assert(THIS_FILE, 1277, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct rasterizer_vertex_buffer)<=block_info->section_data_size);
						vertex_buffer = (rasterizer_vertex_buffer *)(section_address + resource->primary_locator);
					}
					else
					{
						tag_block *vertex_buffers;

						match_assert(THIS_FILE, 1285, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
						vertex_buffers = (tag_block *)(section_address + resource->primary_locator);
						vertex_buffer = TAG_BLOCK_GET_ELEMENT(vertex_buffers, resource->secondary_locator, rasterizer_vertex_buffer);
					}

					match_assert(THIS_FILE, 1293, vertex_buffer->stride>0);
					match_assert(THIS_FILE, 1294, resource->resource_data_size%vertex_buffer->stride == 0);
					match_assert(THIS_FILE, 1295, vertex_buffer->default_vertex_offset_bytes%vertex_buffer->stride == 0);

					vertex_count = (resource->resource_data_size - vertex_buffer->default_vertex_offset_bytes) / vertex_buffer->stride;
					vertex_buffer->count = (word)vertex_count;
					vertex_buffer->base_address = resource_pointer;
					vertex_buffer->hardware_format = &vertex_buffer->local_d3d_vertex_buffer;
					rasterizer_vertex_buffer_register(vertex_buffer, resource_pointer, false);
					break;
				}
				default:
					match_unreachable(THIS_FILE, 1309);
					break;
			}
		}
	}
}

bool geometry_section_block_in_use(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
{
	bool in_use = false;
	long resource_index;
	byte *section_address;

	match_assert(THIS_FILE, 1330, block_info);
	match_assert(THIS_FILE, 1331, geometry_block_info_valid(block_info));
	match_assert(THIS_FILE, 1334, block_data);
	match_assert(THIS_FILE, 1335, (size_t)block_data_size==block_get_total_size(block_info));
	match_assert(THIS_FILE, 1338, block_info->section_data_size>0 && block_info->section_data_size+block_get_section_data_base(block_info)<block_data_size);

	section_address = (byte *)block_data + block_get_section_data_base(block_info);

	for (resource_index = 0; resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);

		if (resource->resource_data_offset != NONE && resource->type == _geometry_block_resource_vertex_buffer)
		{
			rasterizer_vertex_buffer *vertex_buffer;

			if (resource->secondary_locator == (word)NONE)
			{
				match_assert(THIS_FILE, 1354, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct rasterizer_vertex_buffer)<=block_info->section_data_size);
				vertex_buffer = (rasterizer_vertex_buffer *)(section_address + resource->primary_locator);
			}
			else
			{
				tag_block *vertex_buffers;

				match_assert(THIS_FILE, 1362, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
				vertex_buffers = (tag_block *)(section_address + resource->primary_locator);
				vertex_buffer = TAG_BLOCK_GET_ELEMENT(vertex_buffers, resource->secondary_locator, rasterizer_vertex_buffer);
			}

			if (rasterizer_vertex_buffer_in_use(vertex_buffer))
			{
				in_use = true;
				break;
			}
		}
	}

	return in_use;
}

void geometry_section_block_until_idle(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
{
	long resource_index;
	byte *section_address;

	match_assert(THIS_FILE, 1388, block_info);
	match_assert(THIS_FILE, 1389, geometry_block_info_valid(block_info));
	match_assert(THIS_FILE, 1392, block_data);
	match_assert(THIS_FILE, 1393, (size_t)block_data_size==block_get_total_size(block_info));
	match_assert(THIS_FILE, 1396, block_info->section_data_size>0 && block_info->section_data_size+block_get_section_data_base(block_info)<block_data_size);

	section_address = (byte *)block_data + block_get_section_data_base(block_info);

	for (resource_index = 0; resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);

		if (resource->resource_data_offset != NONE && resource->type == _geometry_block_resource_vertex_buffer)
		{
			rasterizer_vertex_buffer *vertex_buffer;

			if (resource->secondary_locator == (word)NONE)
			{
				match_assert(THIS_FILE, 1412, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct rasterizer_vertex_buffer)<=block_info->section_data_size);
				vertex_buffer = (rasterizer_vertex_buffer *)(section_address + resource->primary_locator);
			}
			else
			{
				tag_block *vertex_buffers;

				match_assert(THIS_FILE, 1420, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
				vertex_buffers = (tag_block *)(section_address + resource->primary_locator);
				vertex_buffer = TAG_BLOCK_GET_ELEMENT(vertex_buffers, resource->secondary_locator, rasterizer_vertex_buffer);
			}

			rasterizer_vertex_buffer_block_until_idle(vertex_buffer);
		}
	}
}

void geometry_section_release_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
{
	tag_block *section_block;
	byte *section_address;

	match_assert(THIS_FILE, 1444, block_info);
	match_assert(THIS_FILE, 1445, geometry_block_info_valid(block_info));
	match_assert(THIS_FILE, 1448, block_data);
	match_assert(THIS_FILE, 1449, (size_t)block_data_size==block_get_total_size(block_info));
	match_assert(THIS_FILE, 1452, block_info->owner_tag_index!=NONE);

	if (block_info->owner_tag_section_offset <= -(long)sizeof(tag_block))
	{
		/* the section block is before the block info */
	}
	else if (block_info->owner_tag_section_offset >= sizeof(geometry_block_info))
	{
		/* the section block is after the block info */
	}
	else
	{
		match_vassert(THIS_FILE, 1467, false, "geometry_section_release_block: you must call geometry_block_link before reconstructing a block");
	}

	section_block = (tag_block *)((byte *)block_info + block_info->owner_tag_section_offset);
	match_assert(THIS_FILE, 1472, block_info->section_data_size>0 && block_info->section_data_size+block_get_section_data_base(block_info)<block_data_size);
	section_address = (byte *)block_data + block_get_section_data_base(block_info);
	match_assert(THIS_FILE, 1476, section_block->count==1);
	match_assert(THIS_FILE, 1477, section_block->address==section_address);

	section_block->count = 0;
	section_block->address = NULL;
}

bool geometry_section_verify_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
{
	bool valid = true;

#ifdef OPENH2_NATIVE
	/* port: establish the extents before reading the signatures. */
	if (!geometry_section_resources_valid(block_info, block_data_size, block_data))
		return false;
#endif
	match_assert(THIS_FILE, 1584, block_info);
	match_assert(THIS_FILE, 1585, block_data);

	valid = valid && geometry_block_info_valid(block_info);
	valid = valid && (size_t)block_data_size == block_get_total_size(block_info);

	{
		geometry_block_header const *header = (geometry_block_header const *)block_data;

		valid = valid && header->signature == GEOMETRY_BLOCK_HEADER_SIGNATURE;
		valid = valid && header->resource_data_size == block_info->resource_data_size;
	}

	for (long resource_index = 0; resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);

		if (resource->resource_data_offset != NONE)
		{
			void *resource_pointer = geometry_section_get_resource_pointer(block_info, resource, block_data_size, block_data);
			geometry_block_resource_header const *resource_header = (geometry_block_resource_header const *)resource_pointer - 1;

			valid = valid && resource_header->signature == GEOMETRY_BLOCK_RESOURCE_SIGNATURE;
		}
	}

	{
		geometry_block_footer const *footer = (geometry_block_footer const *)(block_data + block_get_footer_base(block_info));

		valid = valid && footer->signature == GEOMETRY_BLOCK_FOOTER_SIGNATURE;
	}

	return valid;
}

/* ---------- private code */

static void *geometry_section_get_resource_pointer(geometry_block_info const *block_info, geometry_block_resource const *resource, long block_data_size, byte const *block_data)
{
	void *resource_pointer;

	match_assert(THIS_FILE, 1718, resource->resource_data_offset!=NONE);
	match_assert(THIS_FILE, 1719, resource->resource_data_offset>=0 && resource->resource_data_offset+resource->resource_data_size<=block_info->resource_data_size);

	resource_pointer = (void *)(block_data + (block_get_resource_data_base(block_info) + resource->resource_data_offset));
	match_assert(THIS_FILE, 1722, align_pointer(resource_pointer, resource->alignment_bits)==resource_pointer);

	return resource_pointer;
}
