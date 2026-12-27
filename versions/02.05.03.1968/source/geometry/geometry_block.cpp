/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cseries/debug_memory.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\geometry\\geometry_block.cpp"

#define GEOMETRY_BLOCK_HEADER_SIGNATURE 'blkh'
#define GEOMETRY_BLOCK_RESOURCE_SIGNATURE 'rsrc'
#define GEOMETRY_BLOCK_FOOTER_SIGNATURE 'blkf'

#define MAXIMUM_FIELDS_PER_GEOMETRY_BLOCK 1024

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

#ifdef TAG_BUILD
void geometry_block_unlink(geometry_block_info *block_info);
static bool geometry_section_build_vertex_buffer_info(rasterizer_vertex_buffer *vertex_buffer, word primary_locator, word secondary_locator, geometry_block_info *block_info);
static bool geometry_section_add_resource(long type, word primary_locator, word secondary_locator, long resource_data_size, long alignment_bits, geometry_block_info *block_info);
#endif
static void *geometry_section_get_resource_pointer(geometry_block_info const *block_info, geometry_block_resource const *resource, long block_data_size, byte const *block_data);

/* ---------- public code */

#ifdef TAG_BUILD

bool geometry_section_build_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info)
{
	bool success = true;

	match_assert(THIS_FILE, 78, tag_index!=NONE);
	match_assert(THIS_FILE, 79, tag_section);
	match_assert(THIS_FILE, 80, block_info);

	if (tag_section->count > 0)
	{
		void *tag_section_address;
		long tag_section_size;
		tag_field_scan_state scan_state;

		match_assert(THIS_FILE, 85, tag_section->count==1);
		match_assert(THIS_FILE, 86, tag_section->definition);
		match_assert(THIS_FILE, 87, tag_section->definition->current_field_set);

		tag_section_size = tag_section->definition->current_field_set->element_size;
		tag_section_address = tag_section->address;
		match_assert(THIS_FILE, 94, (byte *)block_info+sizeof(*block_info) <= (byte *)tag_section_address || (byte *)block_info >= (byte *)tag_section_address+tag_section_size);

		block_info->geometry_block_offset = NONE;
		block_info->geometry_block_size = 0;
		block_info->section_data_size = tag_section_size;
		match_assert(THIS_FILE, 102, address_is_aligned(block_info->section_data_size, 2));
		block_info->resource_data_size = 0;
		tag_block_resize(&block_info->resources, 0);

		tag_field_scan_state_new(&scan_state, tag_section->definition->current_field_set->field_ptr, tag_section_address);
		tag_field_scan_state_add_field_type(&scan_state, _field_vertex_buffer);
		tag_field_scan_state_add_field_type(&scan_state, _field_data);
		tag_field_scan_state_add_field_type(&scan_state, _field_block);
		tag_field_scan_state_add_field_type(&scan_state, _field_tag_reference);

		while (success && tag_field_scan(&scan_state))
		{
			switch (scan_state.field->type)
			{
				case _field_vertex_buffer:
				{
					success = geometry_section_build_vertex_buffer_info((rasterizer_vertex_buffer *)scan_state.address, (word)pointer_difference(tag_section_address, scan_state.address), (word)NONE, block_info);
					break;
				}
				case _field_data:
				{
					tag_data *data = (tag_data *)scan_state.address;

					if (data->definition && data->size > 0 && data->address)
					{
						success = geometry_section_add_resource(_geometry_block_resource_tag_data, (word)pointer_difference(tag_section_address, scan_state.address), (word)NONE, data->size, data->definition->alignment_bits, block_info);
					}
					break;
				}
				case _field_block:
				{
					tag_block *block = (tag_block *)scan_state.address;

					if (block->definition && block->definition->current_field_set && block->definition->current_field_set->element_size > 0 && block->count > 0)
					{
						tag_field const *fields = block->definition->current_field_set->field_ptr;
						long element_size;
						long field_index;

						match_assert(THIS_FILE, 163, fields);

						/* the vertices of a block of vertex buffers go with it */
						if (fields[0].type == _field_vertex_buffer && fields[1].type == _field_terminator)
						{
							word primary_locator = (word)pointer_difference(tag_section_address, scan_state.address);

							for (long vertex_buffer_index = 0; success && vertex_buffer_index < block->count; vertex_buffer_index++)
							{
								success = geometry_section_build_vertex_buffer_info(TAG_BLOCK_GET_ELEMENT(block, vertex_buffer_index, rasterizer_vertex_buffer), primary_locator, (word)vertex_buffer_index, block_info);
								if (!success)
								{
									break;
								}
							}
						}

						for (field_index = 0; field_index < MAXIMUM_FIELDS_PER_GEOMETRY_BLOCK && fields[field_index].type != _field_terminator; field_index++)
						{
							switch (fields[field_index].type)
							{
								case _field_tag_reference:
								case _field_block:
								case _field_data:
									match_vassert(THIS_FILE, 197, false, csprintf(temporary, "geometry_section_build_block_info: there are nested data blocks in %s!", tag_section->definition->name));
									break;
							}
						}
						match_assert(THIS_FILE, 203, fields[field_index].type==_field_terminator);

						element_size = block->definition->current_field_set->element_size;
						match_assert(THIS_FILE, 208, element_size>0 && element_size<=UNSIGNED_SHORT_MAX);

						success = geometry_section_add_resource(_geometry_block_resource_tag_block, (word)pointer_difference(tag_section_address, scan_state.address), (word)element_size, block->count * element_size, block->definition->current_field_set->alignment_bits, block_info);
					}
					break;
				}
				case _field_tag_reference:
				{
					match_vassert(THIS_FILE, 224, false, csprintf(temporary, "geometry_section_build_block_info: there are non-streamable fields in %s!", tag_section->definition->name));
					break;
				}
			}
		}

		if (success)
		{
			block_info->resource_data_size = align_address(block_info->resource_data_size, 2);
			match_assert(THIS_FILE, 236, geometry_block_info_valid(block_info));
		}
		else
		{
			block_info->resource_data_size = 0;
			tag_block_resize(&block_info->resources, 0);
		}
	}
	else
	{
		success = true;
	}

	return success;
}

long geometry_section_stream_to_block(long tag_index, tag_block *tag_section, geometry_block_info const *block_info, byte *block_data)
{
	geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();
	long total_block_size = block_get_total_size(block_info);
	long bytes_written = 0;
	long section_data_offset = block_get_section_data_base(block_info);
	long footer_offset;
	long resource_index;
	void *tag_section_address;
	long tag_section_size;
	void *output_tag_section;

	match_assert(THIS_FILE, 272, tag_index!=NONE);
	match_assert(THIS_FILE, 273, tag_section);
	match_assert(THIS_FILE, 278, tag_section->count==1);
	match_assert(THIS_FILE, 279, tag_section->definition);
	match_assert(THIS_FILE, 280, tag_section->definition->current_field_set);
	tag_section_size = tag_section->definition->current_field_set->element_size;
	match_assert(THIS_FILE, 282, tag_section_size==block_info->section_data_size);
	tag_section_address = tag_section->address;
	match_assert(THIS_FILE, 286, block_info->geometry_block_offset==NONE);
	match_assert(THIS_FILE, 289, address_is_aligned(total_block_size, 2));

	csmemset(block_data, 0, total_block_size);

	{
		geometry_block_header *header = (geometry_block_header *)block_data;

		header->signature = GEOMETRY_BLOCK_HEADER_SIGNATURE;
		header->resource_data_size = block_info->resource_data_size;
		bytes_written = block_get_resource_data_base(block_info);
	}

	for (resource_index = 0; resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);
		void *resource_pointer = NULL;
		long resource_size = 0;
		void *resource_tracking_structure = NULL;
		rasterizer_vertex_buffer *vertex_buffer = NULL;

		switch (resource->type)
		{
			case _geometry_block_resource_tag_block:
			{
				tag_block *block;
				long block_element_size;

				match_assert(THIS_FILE, 327, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=tag_section_size);
				block = (tag_block *)((byte *)tag_section_address + resource->primary_locator);
				block_element_size = resource->secondary_locator;
				match_assert(THIS_FILE, 332, block->definition);
				match_assert(THIS_FILE, 333, block->definition->current_field_set);
				match_assert(THIS_FILE, 334, block->definition->current_field_set->element_size==block_element_size);

				resource_tracking_structure = block;
				resource_size = block->count * block_element_size;
				resource_pointer = block->address;
				break;
			}
			case _geometry_block_resource_tag_data:
			{
				tag_data *data;

				match_assert(THIS_FILE, 347, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_data)<=tag_section_size);
				data = (tag_data *)((byte *)tag_section_address + resource->primary_locator);

				resource_tracking_structure = data;
				resource_size = data->size;
				resource_pointer = data->address;
				break;
			}
			case _geometry_block_resource_vertex_buffer:
			{
				if (resource->secondary_locator == (word)NONE)
				{
					match_assert(THIS_FILE, 360, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct rasterizer_vertex_buffer)<=tag_section_size);
					vertex_buffer = (rasterizer_vertex_buffer *)((byte *)tag_section_address + resource->primary_locator);
				}
				else
				{
					tag_block *vertex_buffers;

					match_assert(THIS_FILE, 368, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=tag_section_size);
					vertex_buffers = (tag_block *)((byte *)tag_section_address + resource->primary_locator);
					vertex_buffer = TAG_BLOCK_GET_ELEMENT(vertex_buffers, resource->secondary_locator, rasterizer_vertex_buffer);
				}

				if (vertex_buffer->count > 0)
				{
					long stride = rasterizer_vertex_buffer_get_stride(vertex_buffer);
					long actual_offset_vertex_count;
					long default_offset_vertex_count;

					match_assert(THIS_FILE, 383, stride>0);
					match_assert(THIS_FILE, 384, vertex_buffer->actual_vertex_offset_bytes%stride == 0);
					actual_offset_vertex_count = vertex_buffer->actual_vertex_offset_bytes / stride;
					match_assert(THIS_FILE, 386, vertex_buffer->default_vertex_offset_bytes%stride == 0);
					default_offset_vertex_count = vertex_buffer->default_vertex_offset_bytes / stride;

					if (vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, actual_offset_vertex_count - default_offset_vertex_count, vertex_buffer->count + default_offset_vertex_count, &resource_pointer, &resource_size))
					{
						match_assert(THIS_FILE, 394, resource_size==stride*(vertex_buffer->count+default_offset_vertex_count));
						match_assert(THIS_FILE, 395, resource_pointer!=NULL);
						resource_tracking_structure = vertex_buffer;
					}
					else
					{
						match_vassert(THIS_FILE, 400, false, "geometry_section_stream_to_block: unable to access vertices");
					}
				}
				break;
			}
			default:
				match_unreachable(THIS_FILE, 407);
				break;
		}

		if (!resource_pointer)
		{
			resource->resource_data_size = 0;
			resource->resource_data_offset = NONE;
		}
		else
		{
			geometry_block_resource_header *resource_header;
			long resource_block_offset;

			match_vassert(THIS_FILE, 420, resource_size==resource->resource_data_size, "geometry_section_stream_to_block: some m'f'r is modifying geometry after building it");
			match_assert(THIS_FILE, 421, resource_pointer);
			match_assert(THIS_FILE, 422, resource_tracking_structure);
			match_assert(THIS_FILE, 425, resource->resource_data_offset>=sizeof(struct geometry_block_resource_header) && resource->resource_data_offset+resource_size<=block_info->resource_data_size);

			resource_block_offset = block_get_resource_data_base(block_info) + resource->resource_data_offset;
			resource_header = (geometry_block_resource_header *)(block_data + resource_block_offset) - 1;
			resource_header->signature = GEOMETRY_BLOCK_RESOURCE_SIGNATURE;
			match_assert(THIS_FILE, 436, resource_block_offset>=bytes_written);
			csmemcpy(block_data + resource_block_offset, resource_pointer, resource_size);
			bytes_written = resource_block_offset + resource_size;
		}

		if (vertex_buffer)
		{
			vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
		}

		/* what is in the block now is no longer needed in the tag */
		switch (resource->type)
		{
			case _geometry_block_resource_tag_block:
			{
				tag_block_resize((tag_block *)resource_tracking_structure, 0);
				break;
			}
			case _geometry_block_resource_tag_data:
			{
				tag_data_resize((tag_data *)resource_tracking_structure, 0);
				break;
			}
			case _geometry_block_resource_vertex_buffer:
			{
				rasterizer_vertex_buffer *local_vertex_buffer = (rasterizer_vertex_buffer *)resource_tracking_structure;
				word declaration_index = local_vertex_buffer->declaration_index;
				long actual_vertex_offset_bytes = local_vertex_buffer->actual_vertex_offset_bytes;
				long default_vertex_offset_bytes = local_vertex_buffer->default_vertex_offset_bytes;

				vertex_buffer_interface->vertex_buffer_delete(local_vertex_buffer);
				csmemset(local_vertex_buffer, 0, sizeof(*local_vertex_buffer));
				local_vertex_buffer->declaration_index = declaration_index;
				local_vertex_buffer->actual_vertex_offset_bytes = actual_vertex_offset_bytes;
				local_vertex_buffer->default_vertex_offset_bytes = default_vertex_offset_bytes;
				break;
			}
			default:
				match_unreachable(THIS_FILE, 497);
				break;
		}
	}

	output_tag_section = match_malloc(THIS_FILE, 503, tag_section_size);
	match_assert(THIS_FILE, 504, output_tag_section);
	csmemcpy(output_tag_section, tag_section_address, tag_section_size);
	tag_block_resize(tag_section, 0);

	/* a game that loads the block does not know the definitions */
	for (resource_index = 0; resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);

		switch (resource->type)
		{
			case _geometry_block_resource_tag_block:
			{
				tag_block *block;
				long block_element_size;

				match_assert(THIS_FILE, 529, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=tag_section_size);
				block = (tag_block *)((byte *)output_tag_section + resource->primary_locator);
				block_element_size = resource->secondary_locator;
				match_assert(THIS_FILE, 534, block->definition);
				match_assert(THIS_FILE, 535, block->definition->current_field_set);
				match_assert(THIS_FILE, 536, block->definition->current_field_set->element_size==block_element_size);

				block->definition = NULL;
				break;
			}
			case _geometry_block_resource_tag_data:
			{
				tag_data *data;

				match_assert(THIS_FILE, 548, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_data)<=tag_section_size);
				data = (tag_data *)((byte *)output_tag_section + resource->primary_locator);
				match_assert(THIS_FILE, 552, data->definition);

				data->definition = NULL;
				break;
			}
			case _geometry_block_resource_vertex_buffer:
				break;
			default:
				match_unreachable(THIS_FILE, 564);
				break;
		}
	}

	match_assert(THIS_FILE, 569, section_data_offset+block_info->section_data_size<=bytes_written);
	csmemcpy(block_data + section_data_offset, output_tag_section, block_info->section_data_size);
	match_free(THIS_FILE, 571, output_tag_section);

	{
		geometry_block_footer *footer;

		footer_offset = block_get_footer_base(block_info);
		footer = (geometry_block_footer *)(block_data + footer_offset);
		match_assert(THIS_FILE, 578, bytes_written<=footer_offset);
		footer->signature = GEOMETRY_BLOCK_FOOTER_SIGNATURE;
		bytes_written = footer_offset + sizeof(*footer);
	}

	match_assert(THIS_FILE, 583, bytes_written==total_block_size);
	match_assert(THIS_FILE, 584, geometry_section_verify_block(block_info, total_block_size, block_data));

	return total_block_size;
}

void geometry_block_link(long tag_index, void *owner_structure, long owner_structure_size, tag_block *tag_section, geometry_block_info *block_info)
{
	long section_offset;

	match_assert(THIS_FILE, 598, block_info);
	match_assert(THIS_FILE, 599, tag_index!=NONE);
	match_assert(THIS_FILE, 600, tag_section);
	match_assert(THIS_FILE, 604, tag_section->definition);
	match_assert(THIS_FILE, 605, tag_section->definition->current_field_set);
	match_assert(THIS_FILE, 606, tag_section->definition->current_field_set->element_size==block_info->section_data_size);
	match_assert(THIS_FILE, 611, block_info>=owner_structure && ((byte *) block_info + sizeof(*block_info))<=((byte *) owner_structure + owner_structure_size));
	match_assert(THIS_FILE, 612, tag_section>=owner_structure && ((byte *) tag_section + sizeof(*tag_section))<=((byte *) owner_structure + owner_structure_size));

	section_offset = (byte *)tag_section - (byte *)block_info;
	match_assert(THIS_FILE, 614, section_offset>=SHORT_MIN && section_offset<=SHORT_MAX);

	block_info->owner_tag_index = tag_index;
	block_info->owner_tag_section_offset = (short)section_offset;
	geometry_cache_block_new(block_info);
}

void geometry_block_unlink(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 629, block_info);

	geometry_cache_block_delete(block_info);
	block_info->owner_tag_index = NONE;
	block_info->owner_tag_section_offset = 0;
}

#endif

bool geometry_block_info_valid(geometry_block_info const *block_info)
{
	bool valid = true;

	valid = valid && block_info;
	valid = valid && block_info->section_data_size > 0;
	valid = valid && block_info->resource_data_size >= 0;

	return valid;
}

void geometry_section_reconstruct_from_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
{
	tag_block *section_block;
	long resource_index;
	byte *section_address;

	match_assert(THIS_FILE, 667, block_info);
	match_assert(THIS_FILE, 668, geometry_block_info_valid(block_info));
	match_assert(THIS_FILE, 671, block_data);
	match_assert(THIS_FILE, 672, (size_t)block_data_size==block_get_total_size(block_info));
	match_assert(THIS_FILE, 676, pointer_is_aligned((void *) block_data, 6));
	match_assert(THIS_FILE, 679, block_info->owner_tag_index!=NONE);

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
		match_vassert(THIS_FILE, 694, false, "geometry_section_reconstruct_from_block: you must call geometry_block_link before reconstructing a block");
	}

	section_block = (tag_block *)((byte *)block_info + block_info->owner_tag_section_offset);
	match_assert(THIS_FILE, 699, section_block->count==0);
	match_assert(THIS_FILE, 700, section_block->address==NULL);
	match_assert(THIS_FILE, 703, block_info->section_data_size>0 && block_info->section_data_size+block_get_section_data_base(block_info)<block_data_size);

	section_address = (byte *)block_data + block_get_section_data_base(block_info);
	section_block->count = 1;
	section_block->address = section_address;

	for (resource_index = block_info->resources.count - 1; resource_index >= 0; resource_index--)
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

					match_assert(THIS_FILE, 729, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
					block = (tag_block *)(section_address + resource->primary_locator);
					block_element_size = resource->secondary_locator;
					match_assert(THIS_FILE, 734, block_element_size>0);
					match_assert(THIS_FILE, 735, resource->resource_data_size % block_element_size == 0);

					block->count = resource->resource_data_size / block_element_size;
					block->address = resource_pointer;
					break;
				}
				case _geometry_block_resource_tag_data:
				{
					tag_data *data;

					match_assert(THIS_FILE, 746, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_data)<=block_info->section_data_size);
					data = (tag_data *)(section_address + resource->primary_locator);

					data->size = resource->resource_data_size;
					data->address = resource_pointer;
					data->stream_position = NONE;
					break;
				}
				case _geometry_block_resource_vertex_buffer:
				{
					rasterizer_vertex_buffer *vertex_buffer;
					long vertex_stride;
					long vertex_count;

					if (resource->secondary_locator == (word)NONE)
					{
						match_assert(THIS_FILE, 766, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct rasterizer_vertex_buffer)<=block_info->section_data_size);
						vertex_buffer = (rasterizer_vertex_buffer *)(section_address + resource->primary_locator);
					}
					else
					{
						tag_block *vertex_buffers;

						match_assert(THIS_FILE, 774, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
						vertex_buffers = (tag_block *)(section_address + resource->primary_locator);
						vertex_buffer = TAG_BLOCK_GET_ELEMENT(vertex_buffers, resource->secondary_locator, rasterizer_vertex_buffer);
					}

					vertex_stride = rasterizer_vertex_buffer_get_stride(vertex_buffer);
					match_assert(THIS_FILE, 783, vertex_stride>0);
					match_assert(THIS_FILE, 784, resource->resource_data_size%vertex_stride == 0);
					match_assert(THIS_FILE, 785, vertex_buffer->default_vertex_offset_bytes%vertex_stride == 0);

					vertex_count = (resource->resource_data_size - vertex_buffer->default_vertex_offset_bytes) / vertex_stride;
					vertex_buffer->count = (word)vertex_count;
					vertex_buffer->base_address = resource_pointer;
					vertex_buffer->hardware_format = &vertex_buffer->local_d3d_vertex_buffer;
					rasterizer_vertex_buffer_register(vertex_buffer, resource_pointer, false);
					break;
				}
				default:
					match_unreachable(THIS_FILE, 800);
					break;
			}
		}
	}
}

void geometry_section_release_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
{
	tag_block *section_block;
	long resource_index;
	byte *section_address;

	match_assert(THIS_FILE, 820, block_info);
	match_assert(THIS_FILE, 821, geometry_block_info_valid(block_info));
	match_assert(THIS_FILE, 824, block_data);
	match_assert(THIS_FILE, 825, (size_t)block_data_size==block_get_total_size(block_info));
	match_assert(THIS_FILE, 828, block_info->owner_tag_index!=NONE);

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
		match_vassert(THIS_FILE, 843, false, "geometry_section_release_block: you must call geometry_block_link before reconstructing a block");
	}

	section_block = (tag_block *)((byte *)block_info + block_info->owner_tag_section_offset);
	match_assert(THIS_FILE, 848, block_info->section_data_size>0 && block_info->section_data_size+block_get_section_data_base(block_info)<block_data_size);
	section_address = (byte *)block_data + block_get_section_data_base(block_info);
	match_assert(THIS_FILE, 852, section_block->count==1);
	match_assert(THIS_FILE, 853, section_block->address==section_address);

	for (resource_index = 0; resource_index < block_info->resources.count; resource_index++)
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

					match_assert(THIS_FILE, 872, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
					block = (tag_block *)(section_address + resource->primary_locator);
					block_element_size = resource->secondary_locator;
					match_assert(THIS_FILE, 877, block->address==resource_pointer);
					match_assert(THIS_FILE, 878, block_element_size>0);
					match_assert(THIS_FILE, 879, resource->resource_data_size % block_element_size == 0);
					match_assert(THIS_FILE, 880, block->count==resource->resource_data_size / block_element_size);

					block->count = 0;
					block->address = NULL;
					break;
				}
				case _geometry_block_resource_tag_data:
				{
					tag_data *data;

					match_assert(THIS_FILE, 893, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_data)<=block_info->section_data_size);
					data = (tag_data *)(section_address + resource->primary_locator);
					match_assert(THIS_FILE, 897, data->size==resource->resource_data_size);
					match_assert(THIS_FILE, 898, data->address==resource_pointer);

					data->size = 0;
					data->address = NULL;
					break;
				}
				case _geometry_block_resource_vertex_buffer:
				{
					rasterizer_vertex_buffer *vertex_buffer;

					if (resource->secondary_locator == (word)NONE)
					{
						match_assert(THIS_FILE, 914, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct rasterizer_vertex_buffer)<=block_info->section_data_size);
						vertex_buffer = (rasterizer_vertex_buffer *)(section_address + resource->primary_locator);
					}
					else
					{
						tag_block *vertex_buffers;

						match_assert(THIS_FILE, 922, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
						vertex_buffers = (tag_block *)(section_address + resource->primary_locator);
						vertex_buffer = TAG_BLOCK_GET_ELEMENT(vertex_buffers, resource->secondary_locator, rasterizer_vertex_buffer);
					}

					vertex_buffer->count = 0;
					vertex_buffer->base_address = NULL;
					csmemset(&vertex_buffer->local_d3d_vertex_buffer, 0, sizeof(vertex_buffer->local_d3d_vertex_buffer));
					break;
				}
				default:
					match_unreachable(THIS_FILE, 938);
					break;
			}
		}
	}

	section_block->count = 0;
	section_block->address = NULL;
}

bool geometry_section_verify_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
{
	bool valid = true;

	match_assert(THIS_FILE, 959, block_info);
	match_assert(THIS_FILE, 960, block_data);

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

#ifdef TAG_BUILD

static bool geometry_section_build_vertex_buffer_info(rasterizer_vertex_buffer *vertex_buffer, word primary_locator, word secondary_locator, geometry_block_info *block_info)
{
	bool success = true;

	match_assert(THIS_FILE, 1016, vertex_buffer);
	match_assert(THIS_FILE, 1017, primary_locator!=NONE);
	match_assert(THIS_FILE, 1018, block_info);

	if (vertex_buffer->count > 0)
	{
		success = geometry_section_add_resource(_geometry_block_resource_vertex_buffer, primary_locator, secondary_locator, rasterizer_vertex_buffer_get_size(vertex_buffer), 0, block_info);
	}

	return success;
}

static bool geometry_section_add_resource(long type, word primary_locator, word secondary_locator, long resource_data_size, long alignment_bits, geometry_block_info *block_info)
{
	long resource_index = tag_block_add_element(&block_info->resources);

	if (resource_index != NONE)
	{
		geometry_block_resource *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);
		long resource_offset;

		resource->type = (byte)type;
		resource->primary_locator = primary_locator;
		resource->secondary_locator = secondary_locator;

		resource_offset = block_get_footer_base(block_info) + sizeof(geometry_block_resource_header);
		alignment_bits = MAX(alignment_bits, 2);
		resource->resource_data_offset = align_address(resource_offset, alignment_bits) - block_get_resource_data_base(block_info);
		resource->resource_data_size = resource_data_size;
		block_info->resource_data_size = resource->resource_data_offset + resource_data_size;
	}

	return resource_index != NONE;
}

#endif

static void *geometry_section_get_resource_pointer(geometry_block_info const *block_info, geometry_block_resource const *resource, long block_data_size, byte const *block_data)
{
	void *resource_pointer;

	match_assert(THIS_FILE, 1088, resource->resource_data_offset!=NONE);
	match_assert(THIS_FILE, 1089, resource->resource_data_offset>=0 && resource->resource_data_offset+resource->resource_data_size<=block_info->resource_data_size);

	resource_pointer = (void *)(block_data + (block_get_resource_data_base(block_info) + resource->resource_data_offset));

	return resource_pointer;
}
