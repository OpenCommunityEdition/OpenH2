/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "geometry/geometry_block.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "cache/cache_file_builder.h"
#include "cache/cache_file_dynamic.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_definitions_new.h"
#include "tag_files/tag_field_scan.h"
#endif

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\geometry\\geometry_block.cpp"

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

/* ---------- globals */

#ifdef TAG_BUILD
long const _tag_file_cache_invalid = NONE;
#endif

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

/* ---------- classes */

#ifdef TAG_BUILD

/* Blocks that are made while a program runs go to the dynamic cache file. */
class c_dynamic_cache_file_writer :
	public c_tag_file_cache_writer
{
public:
	virtual long round_up_read_size(long size)
	{
		return align_address(size, 9);
	}

	virtual void *get_scratch_space(long size, long *actual_size)
	{
		void *scratch_space = dynamic_cache_file_get_scratch_space(size);

		*actual_size = scratch_space ? size : 0;

		return scratch_space;
	}

	virtual bool write(long cache_file_type, void const *data, long size, long *offset)
	{
		return dynamic_cache_file_add_resource(data, size, offset) != _add_resource_failed;
	}
};

#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
static void tag_block_restore_definitions(tag_block *block);
static long tag_section_get_size(tag_block const *tag_section);
static bool geometry_section_build_vertex_buffer_info(rasterizer_vertex_buffer *vertex_buffer, word cache_file_locator, word primary_locator, word secondary_locator, geometry_block_info *block_info);
static bool geometry_section_add_resource(e_geometry_block_resource_type type, word cache_file_locator, word primary_locator, word secondary_locator, long resource_data_size, long alignment_bits, geometry_block_info *block_info);
#endif
static void *geometry_section_get_resource_pointer(geometry_block_info const *block_info, geometry_block_resource const *resource, long block_data_size, byte const *block_data);

/* ---------- public code */

#ifdef TAG_BUILD

void geometry_block_info_initialize(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 85, block_info);

	block_info->geometry_block_offset = NONE;
	block_info->geometry_block_size = 0;
	block_info->section_data_size = 0;
	block_info->resource_data_size = 0;
	tag_block_delete_all_elements(&block_info->resources);
	block_info->owner_tag_index = NONE;
	block_info->owner_tag_section_offset = 0;
	block_info->runtime_section_data_valid = false;
	block_info->runtime_cache_block_index = NONE;
}

bool geometry_section_verify_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info)
{
	bool valid = true;
	tag_field_scan_state state;

	match_assert(THIS_FILE, 111, block_info);
	match_assert(THIS_FILE, 112, tag_section);
	match_assert(THIS_FILE, 113, tag_section->definition);
	match_assert(THIS_FILE, 114, tag_section->definition->current_field_set);

	block_info->owner_tag_index = tag_index;
	block_info->runtime_section_data_valid = false;
	block_info->runtime_cache_block_index = NONE;

	tag_field_scan_state_new(&state, tag_section->definition->current_field_set->field_ptr, NULL);
	tag_field_scan_state_add_field_type(&state, _field_block);
	tag_field_scan_state_add_field_type(&state, _field_data);

	for (long resource_index = 0; valid && resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);

		if (resource->resource_data_offset != NONE)
		{
			switch (resource->type)
			{
				case _geometry_block_resource_tag_block:
				{
					if (!state.done)
					{
						while (valid && tag_field_scan(&state))
						{
							if (state.base_address_offset == resource->primary_locator && state.field->type == _field_block)
							{
								tag_block_definition const *definition = (tag_block_definition const *)state.field->definition;

								valid = resource->secondary_locator == definition->current_field_set->element_size;
								break;
							}

							if (state.base_address_offset > resource->primary_locator)
							{
								valid = false;
							}
						}
					}
					else
					{
						valid = false;
					}
					break;
				}
				case _geometry_block_resource_tag_data:
				{
					if (!state.done)
					{
						while (valid && tag_field_scan(&state))
						{
							if (state.base_address_offset == resource->primary_locator && state.field->type == _field_data)
							{
								valid = true;
								break;
							}

							if (state.base_address_offset > resource->primary_locator)
							{
								valid = false;
							}
						}
					}
					else
					{
						valid = false;
					}
					break;
				}
				case _geometry_block_resource_vertex_buffer:
					break;
				default:
					match_unreachable(THIS_FILE, 185);
					break;
			}
		}
	}

	if (!valid)
	{
		error(_error_silent, "### ERROR mismatching geometry cache information: '%s' cache data is invalid", tag_section->definition->name);
	}

	return valid;
}

bool geometry_section_build_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info)
{
	bool success = true;

	match_assert(THIS_FILE, 209, tag_index!=NONE);
	match_assert(THIS_FILE, 210, tag_section);
	match_assert(THIS_FILE, 211, block_info);

	if (tag_section->count > 0)
	{
		void *tag_section_address;
		long block_element_size;
		long tag_section_size;
		tag_field_scan_state state;

		match_assert(THIS_FILE, 216, tag_section->count==1);
		match_assert(THIS_FILE, 217, tag_section->definition);
		match_assert(THIS_FILE, 218, tag_section->definition->current_field_set);

		block_element_size = tag_section->definition->current_field_set->element_size;
		tag_section_size = tag_section_get_size(tag_section);
		tag_section_address = tag_section->address;
		match_assert(THIS_FILE, 226, (byte *)block_info+sizeof(*block_info) <= (byte *)tag_section_address || (byte *)block_info >= (byte *)tag_section_address+block_element_size);

		block_info->geometry_block_offset = NONE;
		block_info->geometry_block_size = 0;
		block_info->section_data_size = tag_section_size;
		match_assert(THIS_FILE, 234, address_is_aligned(block_info->section_data_size, 2));
		block_info->resource_data_size = 0;
		tag_block_resize(&block_info->resources, 0);

		tag_field_scan_state_new(&state, tag_section->definition->current_field_set->field_ptr, tag_section_address);
		tag_field_scan_state_add_field_type(&state, _field_vertex_buffer);
		tag_field_scan_state_add_field_type(&state, _field_data);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);
		tag_field_scan_state_add_field_type(&state, _field_string_id);
		tag_field_scan_state_add_field_type(&state, _field_old_string_id);

		while (success && tag_field_scan(&state))
		{
			match_assert(THIS_FILE, 253, (byte *) state.address - (byte *) tag_section_address==state.base_address_offset);

			switch (state.field->type)
			{
				case _field_vertex_buffer:
				{
					success = geometry_section_build_vertex_buffer_info((rasterizer_vertex_buffer *)state.address, (word)state.field_cache_file_offset, (word)state.base_address_offset, (word)NONE, block_info);
					break;
				}
				case _field_data:
				{
					tag_data *data = (tag_data *)state.address;

					if (data->definition && data->size > 0 && data->address)
					{
						success = geometry_section_add_resource(_geometry_block_resource_tag_data, (word)state.field_cache_file_offset, (word)state.base_address_offset, (word)NONE, data->size, data->definition->alignment_bits, block_info);
					}
					break;
				}
				case _field_block:
				{
					tag_block *block = (tag_block *)state.address;

					if (block->definition && block->definition->current_field_set && block->definition->current_field_set->element_size > 0 && block->count > 0)
					{
						tag_field const *fields = block->definition->current_field_set->field_ptr;
						long element_size = block->definition->current_field_set->element_size;

						match_assert(THIS_FILE, 298, element_size>0 && element_size<=UNSIGNED_SHORT_MAX);

						{
							tag_field_scan_state invalid_field_scan_state;

							tag_field_scan_state_new(&invalid_field_scan_state, fields, NULL);
							tag_field_scan_state_add_field_type(&invalid_field_scan_state, _field_tag_reference);
							tag_field_scan_state_add_field_type(&invalid_field_scan_state, _field_data);
							tag_field_scan_state_add_field_type(&invalid_field_scan_state, _field_block);
							tag_field_scan_state_add_field_type(&invalid_field_scan_state, _field_string_id);
							tag_field_scan_state_add_field_type(&invalid_field_scan_state, _field_old_string_id);

							if (tag_field_scan(&invalid_field_scan_state))
							{
								match_vassert(THIS_FILE, 323, false, csnzprintf(temporary, sizeof(temporary), "geometry_section_build_block_info: invalid field %s (type %s)!", invalid_field_scan_state.field->name, tag_field_type_name(invalid_field_scan_state.field->type)));
							}
						}

						success = geometry_section_add_resource(_geometry_block_resource_tag_block, (word)state.field_cache_file_offset, (word)state.base_address_offset, (word)element_size, block->count * element_size, block->definition->current_field_set->alignment_bits, block_info);
						match_assert(THIS_FILE, 342, fields);

						/* the vertices of a block of vertex buffers go with it */
						{
							tag_field_scan_state vertex_checker_state;

							tag_field_scan_state_new(&vertex_checker_state, fields, NULL);
							tag_field_scan_state_add_field_type(&vertex_checker_state, _field_vertex_buffer);

							if (tag_field_scan(&vertex_checker_state))
							{
								match_assert(THIS_FILE, 349, vertex_checker_state.field->type==_field_vertex_buffer);
								match_assert(THIS_FILE, 350, vertex_checker_state.next_offset==element_size);
								match_assert(THIS_FILE, 351, vertex_checker_state.base_address_offset==0);

								word cache_file_locator = (word)state.field_cache_file_offset;
								word primary_locator = (word)state.base_address_offset;
								for (long vertex_buffer_index = 0; success && vertex_buffer_index < block->count; vertex_buffer_index++)
								{
									success = geometry_section_build_vertex_buffer_info(TAG_BLOCK_GET_ELEMENT(block, vertex_buffer_index, rasterizer_vertex_buffer), cache_file_locator, primary_locator, (word)vertex_buffer_index, block_info);
									if (!success)
									{
										break;
									}
								}
							}
						}
					}
					break;
				}
				case _field_string_id:
				case _field_old_string_id:
				case _field_tag_reference:
				{
					match_vassert(THIS_FILE, 382, false, csnzprintf(temporary, sizeof(temporary), "geometry_section_build_block_info: there are non-streamable fields in %s!", tag_section->definition->name));
					break;
				}
			}
		}

		if (success)
		{
			block_info->resource_data_size = align_address(block_info->resource_data_size, 2);
			match_assert(THIS_FILE, 394, geometry_block_info_valid(block_info));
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
	byte *tag_section_address;
	unsigned long tag_section_element_size;
	long tag_section_size;
	byte *output_tag_section;

	match_assert(THIS_FILE, 428, tag_index!=NONE);
	match_assert(THIS_FILE, 429, tag_section);
	match_assert(THIS_FILE, 434, tag_section->count==1);
	match_assert(THIS_FILE, 435, tag_section->definition);
	match_assert(THIS_FILE, 436, tag_section->definition->current_field_set);
	tag_section_element_size = tag_section->definition->current_field_set->element_size;
	tag_section_size = tag_section_get_size(tag_section);
	match_assert(THIS_FILE, 440, tag_section_size==block_info->section_data_size);
	tag_section_address = (byte *)tag_section->address;
	match_assert(THIS_FILE, 444, block_info->geometry_block_offset==NONE);
	match_assert(THIS_FILE, 447, address_is_aligned(total_block_size, 2));

	csmemset(block_data, 0, total_block_size);

	{
		geometry_block_header *header = (geometry_block_header *)block_data;

		header->signature = GEOMETRY_BLOCK_HEADER_SIGNATURE;
		header->resource_data_size = block_info->resource_data_size;
		bytes_written = block_get_resource_data_base(block_info);
	}

	for (long resource_index = 0; resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);
		void *resource_tracking_structure = NULL;
		rasterizer_vertex_buffer *vertex_buffer = NULL;
		void *resource_pointer = NULL;
		long resource_size = 0;

		switch (resource->type)
		{
			case _geometry_block_resource_tag_block:
			{
				tag_block *block;
				long block_element_size;

				match_assert(THIS_FILE, 485, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=tag_section_element_size);
				block = (tag_block *)(tag_section_address + resource->primary_locator);
				block_element_size = resource->secondary_locator;
				match_assert(THIS_FILE, 490, block->definition);
				match_assert(THIS_FILE, 491, block->definition->current_field_set);
				match_assert(THIS_FILE, 492, block->definition->current_field_set->element_size==block_element_size);

				resource_tracking_structure = block;
				resource_size = block->count * block_element_size;
				resource_pointer = block->address;
				break;
			}
			case _geometry_block_resource_tag_data:
			{
				tag_data *data;

				match_assert(THIS_FILE, 505, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_data)<=tag_section_element_size);
				data = (tag_data *)(tag_section_address + resource->primary_locator);

				resource_tracking_structure = data;
				resource_size = data->size;
				resource_pointer = data->address;
				break;
			}
			case _geometry_block_resource_vertex_buffer:
			{
				if (resource->secondary_locator == (word)NONE)
				{
					match_assert(THIS_FILE, 518, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct rasterizer_vertex_buffer)<=tag_section_element_size);
					vertex_buffer = (rasterizer_vertex_buffer *)(tag_section_address + resource->primary_locator);
				}
				else
				{
					tag_block *vertex_buffers;

					match_assert(THIS_FILE, 526, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=tag_section_element_size);
					vertex_buffers = (tag_block *)(tag_section_address + resource->primary_locator);
					vertex_buffer = TAG_BLOCK_GET_ELEMENT(vertex_buffers, resource->secondary_locator, rasterizer_vertex_buffer);
				}

				if (vertex_buffer->count > 0)
				{
					long actual_offset_vertex_count;
					long default_offset_vertex_count;

					match_assert(THIS_FILE, 539, vertex_buffer->stride>0);
					match_assert(THIS_FILE, 540, vertex_buffer->actual_vertex_offset_bytes%vertex_buffer->stride == 0);
					actual_offset_vertex_count = vertex_buffer->actual_vertex_offset_bytes / vertex_buffer->stride;
					match_assert(THIS_FILE, 542, vertex_buffer->default_vertex_offset_bytes%vertex_buffer->stride == 0);
					default_offset_vertex_count = vertex_buffer->default_vertex_offset_bytes / vertex_buffer->stride;

					if (vertex_buffer_interface->vertex_buffer_lock(vertex_buffer, actual_offset_vertex_count - default_offset_vertex_count, vertex_buffer->count + default_offset_vertex_count, &resource_pointer, &resource_size))
					{
						match_assert(THIS_FILE, 550, resource_size==vertex_buffer->stride*(vertex_buffer->count+default_offset_vertex_count));
						match_assert(THIS_FILE, 551, resource_pointer!=NULL);
						resource_tracking_structure = vertex_buffer;
					}
					else
					{
						match_vassert(THIS_FILE, 556, false, "geometry_section_stream_to_block: unable to access vertices");
					}
				}
				break;
			}
			default:
				match_unreachable(THIS_FILE, 562);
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

			match_vassert(THIS_FILE, 575, resource_size==resource->resource_data_size, "geometry_section_stream_to_block: some m'f'r is modifying geometry after building it");
			match_assert(THIS_FILE, 576, resource_pointer);
			match_assert(THIS_FILE, 577, resource_tracking_structure);
			match_assert(THIS_FILE, 580, resource->resource_data_offset>=sizeof(struct geometry_block_resource_header) && resource->resource_data_offset+resource_size<=block_info->resource_data_size);

			resource_block_offset = block_get_resource_data_base(block_info) + resource->resource_data_offset;
			match_assert(THIS_FILE, 582, (dword)resource_block_offset==align_up(resource_block_offset, resource->alignment_bits));

			resource_header = (geometry_block_resource_header *)(block_data + resource_block_offset) - 1;
			resource_header->signature = GEOMETRY_BLOCK_RESOURCE_SIGNATURE;
			match_assert(THIS_FILE, 592, resource_block_offset>=bytes_written);

			if (resource->type == _geometry_block_resource_tag_block && runtime_platform_building_for_cache_file())
			{
				unsigned long unused_output_address = 0;
				byte *output_end = cache_file_builder_stream_tag_block(tag_index, (tag_block *)resource_tracking_structure, FLAG(_cache_file_builder_stream_for_non_fixed_address_bit) | FLAG(_cache_file_builder_stream_without_children_bit), (block_data + resource_block_offset), (block_data + resource_block_offset), &unused_output_address);
				long block_stream_size = output_end - (block_data + resource_block_offset);

				match_assert(THIS_FILE, 610, IN_RANGE(block_stream_size, resource_size, (long)align_up(resource_size, resource->alignment_bits)));
				match_assert(THIS_FILE, 611, resource->resource_data_offset+block_stream_size<=block_info->resource_data_size);
			}
			else
			{
				csmemcpy((block_data + resource_block_offset), resource_pointer, resource_size);
			}

			bytes_written = resource_block_offset + resource_size;
		}

		if (vertex_buffer)
		{
			vertex_buffer_interface->vertex_buffer_unlock(vertex_buffer);
		}

		switch (resource->type)
		{
			case _geometry_block_resource_tag_block:
				break;
			case _geometry_block_resource_tag_data:
				break;
			case _geometry_block_resource_vertex_buffer:
			{
				/* what is in the block now is no longer needed in the tag */
				rasterizer_vertex_buffer *local_vertex_buffer = (rasterizer_vertex_buffer *)resource_tracking_structure;
				byte type = local_vertex_buffer->type;
				byte stride = local_vertex_buffer->stride;
				long actual_vertex_offset_bytes = local_vertex_buffer->actual_vertex_offset_bytes;
				long default_vertex_offset_bytes = local_vertex_buffer->default_vertex_offset_bytes;

				vertex_buffer_interface->vertex_buffer_delete(local_vertex_buffer);
				csmemset(local_vertex_buffer, 0, sizeof(*local_vertex_buffer));
				local_vertex_buffer->type = type;
				local_vertex_buffer->stride = stride;
				local_vertex_buffer->actual_vertex_offset_bytes = actual_vertex_offset_bytes;
				local_vertex_buffer->default_vertex_offset_bytes = default_vertex_offset_bytes;
				break;
			}
			default:
				match_unreachable(THIS_FILE, 666);
				break;
		}
	}

	match_assert(THIS_FILE, 671, section_data_offset+block_info->section_data_size<=bytes_written);
	output_tag_section = block_data + section_data_offset;

	if (runtime_platform_building_for_cache_file())
	{
		unsigned long unused_output_address = 0;
		byte *output_end = cache_file_builder_stream_tag_block(tag_index, tag_section, FLAG(_cache_file_builder_stream_for_non_fixed_address_bit) | FLAG(_cache_file_builder_stream_without_children_bit), output_tag_section, output_tag_section, &unused_output_address);

		match_assert(THIS_FILE, 680, output_end==offset_pointer(output_tag_section, tag_section_size));
	}
	else
	{
		csmemcpy(output_tag_section, tag_section_address, tag_section_size);
	}

	tag_block_resize(tag_section, 0);

	if (!runtime_platform_building_for_cache_file())
	{
		tag_field_scan_state resource_field_state;

		for (long resource_index = 0; resource_index < block_info->resources.count; resource_index++)
		{
			geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);
			void *resource_pointer = geometry_section_get_resource_pointer(block_info, resource, total_block_size, block_data);

			switch (resource->type)
			{
				case _geometry_block_resource_tag_block:
				{
					tag_block *block;
					long block_element_size;

					match_assert(THIS_FILE, 715, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=tag_section_element_size);
					block = (tag_block *)(output_tag_section + resource->primary_locator);
					block_element_size = resource->secondary_locator;
					match_assert(THIS_FILE, 720, block->definition);
					match_assert(THIS_FILE, 721, block->definition->current_field_set);
					match_assert(THIS_FILE, 722, block->definition->current_field_set->element_size==block_element_size);

					block->address = resource_pointer;
					break;
				}
				case _geometry_block_resource_tag_data:
				{
					tag_data *data;

					match_assert(THIS_FILE, 733, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_data)<=tag_section_element_size);
					data = (tag_data *)(output_tag_section + resource->primary_locator);
					match_assert(THIS_FILE, 737, data->definition);
					break;
				}
				case _geometry_block_resource_vertex_buffer:
				{
					rasterizer_vertex_buffer *vertex_buffer;

					if (resource->secondary_locator == (word)NONE)
					{
						match_assert(THIS_FILE, 749, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct rasterizer_vertex_buffer)<=tag_section_element_size);
						vertex_buffer = (rasterizer_vertex_buffer *)(output_tag_section + resource->primary_locator);
					}
					else
					{
						tag_block *vertex_buffers;

						match_assert(THIS_FILE, 757, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=tag_section_element_size);
						vertex_buffers = (tag_block *)(output_tag_section + resource->primary_locator);
						vertex_buffer = TAG_BLOCK_GET_ELEMENT(vertex_buffers, resource->secondary_locator, rasterizer_vertex_buffer);
					}

					match_assert(THIS_FILE, 765, vertex_buffer->stride>0);
					match_assert(THIS_FILE, 766, resource->resource_data_size%vertex_buffer->stride == 0);
					match_assert(THIS_FILE, 767, vertex_buffer->default_vertex_offset_bytes%vertex_buffer->stride == 0);

					vertex_buffer->count = 0;
					vertex_buffer->base_address = NULL;
					vertex_buffer->hardware_format = NULL;
					csmemset(&vertex_buffer->local_d3d_vertex_buffer, 0, sizeof(vertex_buffer->local_d3d_vertex_buffer));
					break;
				}
				default:
					match_unreachable(THIS_FILE, 779);
			}
		}

		/* geometry_section_reconstruct_from_block fills these in again */
		tag_field_scan_state_new(&resource_field_state, tag_section->definition->current_field_set->field_ptr, output_tag_section);
		tag_field_scan_state_add_field_type(&resource_field_state, _field_block);
		tag_field_scan_state_add_field_type(&resource_field_state, _field_data);

		while (tag_field_scan(&resource_field_state))
		{
			switch (resource_field_state.field->type)
			{
				case _field_block:
				{
					tag_block *block = (tag_block *)resource_field_state.address;

					block->definition = NULL;
					block->address = NULL;
					break;
				}
				case _field_data:
				{
					tag_data *data = (tag_data *)resource_field_state.address;

					data->address = NULL;
					data->definition = NULL;
					data->stream_position = 0;
					data->flags = 0;
					break;
				}
			}
		}
	}
	else
	{
		/* a cache file has short blocks, so the fields are elsewhere */
		for (long resource_index = 0; resource_index < block_info->resources.count; resource_index++)
		{
			geometry_block_resource *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);

			resource->primary_locator = resource->cache_file_locator;
		}
	}

	{
		geometry_block_footer *footer;

		long footer_offset = block_get_footer_base(block_info);
		footer = (geometry_block_footer *)(block_data + footer_offset);
		match_assert(THIS_FILE, 836, bytes_written<=footer_offset);
		footer->signature = GEOMETRY_BLOCK_FOOTER_SIGNATURE;
		bytes_written = footer_offset + sizeof(*footer);
	}

	match_assert(THIS_FILE, 841, bytes_written==total_block_size);
	match_assert(THIS_FILE, 842, geometry_section_verify_block(block_info, total_block_size, block_data));

	return total_block_size;
}

bool geometry_section_prepare_for_cache(long tag_index, void *owner_structure, long owner_structure_size, tag_block *tag_section, geometry_block_info *block_info, long cache_file_type, c_tag_file_cache_writer *cache_interface)
{
	bool success = true;
	long block_offset = NONE;
	long block_size = 0;

	match_assert(THIS_FILE, 891, block_info);

	if (geometry_block_info_valid(block_info))
	{
		if (block_info->geometry_block_offset != NONE)
		{
			match_assert(THIS_FILE, 897, block_info->geometry_block_size>0);
			block_offset = block_info->geometry_block_offset;
			block_size = block_info->geometry_block_size;
		}
		else
		{
			c_tag_file_cache_writer *current_interface = cache_interface;
			bool uses_dynamic_cache = false;
			c_dynamic_cache_file_writer dynamic_writer;

			if (current_interface)
			{
				match_assert(THIS_FILE, 910, cache_file_type!=_tag_file_cache_invalid);
			}
			else if (dynamic_cache_file_is_open())
			{
				current_interface = &dynamic_writer;
				uses_dynamic_cache = true;
			}

			if (current_interface)
			{
				long estimated_size;
				long actual_size;
				byte *block_data;

				match_assert(THIS_FILE, 921, geometry_block_info_valid(block_info));
				estimated_size = block_get_total_size(block_info);
				block_data = (byte *)current_interface->get_scratch_space(estimated_size, &actual_size);

				if (block_data)
				{
					match_assert(THIS_FILE, 928, actual_size>=estimated_size);
					block_size = geometry_section_stream_to_block(tag_index, tag_section, block_info, block_data);
					match_assert(THIS_FILE, 937, block_size==estimated_size);
					match_assert(THIS_FILE, 938, tag_section->count==0);

					if (current_interface->write(cache_file_type, block_data, estimated_size, &block_offset))
					{
						match_assert(THIS_FILE, 944, block_offset!=NONE);
						block_info->flags.set(_geometry_block_cached_bit, true);
						block_info->flags.set(_geometry_block_uses_dynamic_cache_bit, uses_dynamic_cache);
					}
					else
					{
						error(_error_silent, "### ERROR geometry_section_prepare_for_cache: write to dynamic cache file failed, so much for that data");
						success = false;
					}
				}
				else
				{
					error(_error_silent, "### ERROR geometry_section_prepare_for_cache: couldn't get %d bytes scratch space", block_info->geometry_block_size);
					success = false;
				}
			}
		}
	}

	if (success)
	{
		block_info->geometry_block_offset = block_offset;
		block_info->geometry_block_size = block_size;

		if (!runtime_platform_building_for_cache_file())
		{
			geometry_block_link(tag_index, owner_structure, owner_structure_size, NULL, tag_section, block_info);
		}
	}

	return success;
}

void geometry_block_link(long tag_index, void *owner_structure, long owner_structure_size, tag_block_definition const *owner_block_definition, tag_block *tag_section, geometry_block_info *block_info)
{
	long section_offset;

	match_assert(THIS_FILE, 997, block_info);
	match_assert(THIS_FILE, 998, tag_index!=NONE);
	match_assert(THIS_FILE, 999, tag_section);
	match_assert(THIS_FILE, 1000, owner_block_definition || !runtime_platform_building_for_cache_file());

	if (geometry_block_info_valid(block_info))
	{
		match_assert(THIS_FILE, 1006, tag_section->definition);
		match_assert(THIS_FILE, 1007, tag_section->definition->current_field_set);

		if (runtime_platform_building_for_cache_file())
		{
			match_assert(THIS_FILE, 1011, tag_section->definition->current_field_set->cache_file_element_size==block_info->section_data_size);
		}
		else
		{
			match_assert(THIS_FILE, 1015, tag_section->definition->current_field_set->element_size==block_info->section_data_size);
		}
	}

	match_assert(THIS_FILE, 1022, block_info>=owner_structure && ((byte *) block_info + sizeof(*block_info))<=((byte *) owner_structure + owner_structure_size));
	match_assert(THIS_FILE, 1023, tag_section>=owner_structure && ((byte *) tag_section + sizeof(*tag_section))<=((byte *) owner_structure + owner_structure_size));

	if (!runtime_platform_building_for_cache_file())
	{
		section_offset = pointer_difference(block_info, tag_section);
	}
	else
	{
		/* where they are in the cache file */
		tag_field_scan_state section_scan_state;

		tag_field_scan_state_new(&section_scan_state, owner_block_definition->current_field_set->field_ptr, owner_structure);
		tag_field_scan_state_add_all_field_types(&section_scan_state);

		long tag_section_offset;
		long block_info_offset;
		bool valid_section_offset = false;
		bool valid_block_info_offset = false;

		while (!(valid_section_offset && valid_block_info_offset) && tag_field_scan(&section_scan_state))
		{
			if (!valid_section_offset && section_scan_state.address == tag_section)
			{
				tag_section_offset = section_scan_state.field_cache_file_offset;
				valid_section_offset = true;
			}
			else if (!valid_block_info_offset && section_scan_state.address == block_info)
			{
				block_info_offset = section_scan_state.field_cache_file_offset;
				valid_block_info_offset = true;
			}
		}

		match_assert(THIS_FILE, 1057, valid_section_offset);
		match_assert(THIS_FILE, 1058, valid_block_info_offset);

		section_offset = tag_section_offset - block_info_offset;
	}

	match_assert(THIS_FILE, 1063, section_offset>=SHORT_MIN && section_offset<=SHORT_MAX);

	block_info->owner_tag_index = tag_index;
	block_info->owner_tag_section_offset = (short)section_offset;
	geometry_cache_block_new(block_info);
}

void geometry_block_unlink(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 1078, block_info);

	geometry_cache_block_delete(block_info);
	block_info->owner_tag_index = NONE;
	block_info->owner_tag_section_offset = 0;
}

/* In a block of a file the blocks and data have no definitions, because these are addresses of the program. */
static void tag_block_restore_definitions(tag_block *block)
{
	match_assert(THIS_FILE, 1093, block->definition);

	if (block->count && TEST_BIT(block->definition->current_field_set->flags, 0))
	{
		for (long element_index = 0; element_index < block->count; element_index++)
		{
			tag_field_scan_state state;

			tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, tag_block_get_element_with_size(block, element_index, block->definition->current_field_set->element_size));
			tag_field_scan_state_add_field_type(&state, _field_block);
			tag_field_scan_state_add_field_type(&state, _field_data);

			while (tag_field_scan(&state))
			{
				switch (state.field->type)
				{
					case _field_block:
					{
						tag_block *block = (tag_block *)state.address;

						match_assert(THIS_FILE, 1112, block);
						match_assert(THIS_FILE, 1113, block->definition==NULL);
						block->definition = (tag_block_definition const *)state.field->definition;
						break;
					}
					case _field_data:
					{
						tag_data *data = (tag_data *)state.address;

						match_assert(THIS_FILE, 1121, data);
						match_assert(THIS_FILE, 1122, data->definition==NULL);
						data->definition = (tag_data_definition *)state.field->definition;
						break;
					}
				}
			}
		}
	}
}

static long tag_section_get_size(tag_block const *tag_section)
{
	match_assert(THIS_FILE, 1137, tag_section);

	return runtime_platform_building_for_cache_file() ? tag_section->definition->current_field_set->cache_file_element_size : tag_section->definition->current_field_set->element_size;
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
	match_assert(THIS_FILE, 1201, section_block->count==0);
	match_assert(THIS_FILE, 1202, section_block->address==NULL);
	match_assert(THIS_FILE, 1205, block_info->section_data_size>0 && block_info->section_data_size+block_get_section_data_base(block_info)<block_data_size);

	section_address = (byte *)block_data + block_get_section_data_base(block_info);
	section_block->count = 1;
	section_block->address = section_address;
#ifdef TAG_BUILD
	tag_block_restore_definitions(section_block);
#endif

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
#ifdef TAG_BUILD
					tag_block_restore_definitions(block);
#endif
					break;
				}
				case _geometry_block_resource_tag_data:
				{
					tag_data *data;

					match_assert(THIS_FILE, 1257, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_data)<=block_info->section_data_size);
					data = (tag_data *)(section_address + resource->primary_locator);

					data->size = resource->resource_data_size;
					data->address = resource_pointer;
#ifdef TAG_BUILD
					data->stream_position = NONE;
#endif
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

#ifdef TAG_BUILD

static bool geometry_section_build_vertex_buffer_info(rasterizer_vertex_buffer *vertex_buffer, word cache_file_locator, word primary_locator, word secondary_locator, geometry_block_info *block_info)
{
	bool success = true;

	match_assert(THIS_FILE, 1642, vertex_buffer);
	match_assert(THIS_FILE, 1643, primary_locator!=NONE);
	match_assert(THIS_FILE, 1644, block_info);

	if (vertex_buffer->count > 0)
	{
		success = geometry_section_add_resource(_geometry_block_resource_vertex_buffer, cache_file_locator, primary_locator, secondary_locator, rasterizer_vertex_buffer_get_size(vertex_buffer), 0, block_info);
	}

	return success;
}

static bool geometry_section_add_resource(e_geometry_block_resource_type type, word cache_file_locator, word primary_locator, word secondary_locator, long resource_data_size, long alignment_bits, geometry_block_info *block_info)
{
	long resource_index = tag_block_add_element(&block_info->resources);

	if (resource_index != NONE)
	{
		geometry_block_resource *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);
		long resource_offset;

		resource->type = type;
		resource->cache_file_locator = cache_file_locator;
		resource->primary_locator = primary_locator;
		resource->secondary_locator = secondary_locator;

		resource_offset = block_get_footer_base(block_info);
		resource_offset += sizeof(geometry_block_resource_header);
		alignment_bits = MAX(alignment_bits, 2);
		resource_offset = align_address(resource_offset, alignment_bits);
		resource->alignment_bits = (char)alignment_bits;
		resource->resource_data_offset = resource_offset - block_get_resource_data_base(block_info);
		resource->resource_data_size = resource_data_size;
		block_info->resource_data_size = resource->resource_data_offset + resource_data_size;
	}

	return resource_index != NONE;
}

#endif

static void *geometry_section_get_resource_pointer(geometry_block_info const *block_info, geometry_block_resource const *resource, long block_data_size, byte const *block_data)
{
	void *resource_pointer;

	match_assert(THIS_FILE, 1718, resource->resource_data_offset!=NONE);
	match_assert(THIS_FILE, 1719, resource->resource_data_offset>=0 && resource->resource_data_offset+resource->resource_data_size<=block_info->resource_data_size);

	resource_pointer = (void *)(block_data + (block_get_resource_data_base(block_info) + resource->resource_data_offset));
	match_assert(THIS_FILE, 1722, align_pointer(resource_pointer, resource->alignment_bits)==resource_pointer);

	return resource_pointer;
}
