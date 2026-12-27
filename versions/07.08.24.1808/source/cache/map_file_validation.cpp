/* New in 2007: a map from the user's folder is not trusted. Everything that the game reads from it later is checked here first.
   The names in the assertions and in the texts of the errors are the original's; those of the types and most functions are ours. */

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <mmintrin.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/map_file_validation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "geometry/geometry_definitions_new.h"
#include "main/level_definitions.h"
#include "main/map_repository.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "models/render_model_definitions.h"
#include "physics/collision_bsp_physics_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/physics_model_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE "..\\cache\\map_file_validation.cpp"

enum
{
	k_map_file_header_size = 0x800,
	k_minimum_map_file_size = 0xC00,
	k_maximum_map_file_size = 250 * 1024 * 1024,
	k_map_file_tags_virtual_base = 20 * 1024 * 1024,
	k_maximum_map_file_tags_size = 50 * 1024 * 1024,
	k_maximum_map_file_tag_instance_count = 20000,
	k_maximum_shared_tag_dependencies_size = 1024 * 1024,
	k_maximum_shared_map_file_size = 0xDC00000,
	k_maximum_custom_gestalt_block_count = 0x3FFF,
	k_maximum_bitmaps_per_group = 4096,
	k_maximum_simultaneous_bitmaps = 10000,
	k_validation_group_count = 63,

	k_maximum_validation_bitmap_width = 30000,
	k_maximum_validation_bitmap_height = 30000,
	k_maximum_validation_bitmap_depth = 256
};

enum e_validation_field_type
{
	_validation_field_data = 0,
	_validation_field_block,
	_validation_field_reference,
	_validation_field_char_block_index,
	_validation_field_short_block_index,
	_validation_field_long_block_index,
	_validation_field_enum,
	_validation_field_unchecked
};

/* ---------- macros */

#define GROUP_TAG_CHARACTERS(group_tag) ((char const *)&(group_tag))[3], ((char const *)&(group_tag))[2], ((char const *)&(group_tag))[1], ((char const *)&(group_tag))[0]

/* ---------- types */

/* What the elements of a block have to look like. The tables were made from the definitions of the tags. */
struct s_validation_field
{
	long type;
	long offset;
	void const *definition;
};

struct s_validation_block
{
	long element_size;
	long maximum_element_count;
	long alignment_bits;
	bool writeable;
	s_validation_field const *fields;
	long field_count;
};

struct s_validation_data
{
	long maximum_size;
	long alignment_bits;
	bool writeable;
};

struct s_validation_reference
{
	unsigned long const *group_tags;
	long group_tag_count;
};

struct s_validation_enum
{
	long byte_size;
	unsigned long count;
	bool const *valid_values;
};

/* the block to which an index belongs: in the scenario, or in the parent some blocks further out */
struct s_validation_block_index
{
	bool in_scenario;
	long unused[3];
	long parent_count;
	long block_offset;
};

struct s_validation_group
{
	unsigned long group_tag;
	s_validation_block const *root_block;
};

struct s_block_element_offset
{
	long offset;
	s_block_element_offset *previous;
};

struct s_validation_tag_iterator
{
	long absolute_index;
	unsigned long group_tag;
};

struct s_shared_tag_dependency_header
{
	long range_count;
};

struct s_shared_tag_dependency_range
{
	long first_dependency_index;
	long dependency_count;
};

struct s_shared_tag_dependency_info
{
	s_shared_tag_dependency_header *header;
	s_shared_tag_dependency_range *ranges;
	long *dependencies;
};

/* the pieces of the tag data that can be used more than once, in ascending order */
class c_file_extent_list
{
public:
	c_file_extent_list(void)
	{
		head = NULL;
		filled = 0;
	}

	~c_file_extent_list(void)
	{
		while (head)
		{
			s_node *node = head;

			head = node->next;
			match_free(THIS_FILE, 291, node);
		}
	}

	bool add(s_file_extent const *extent);
	bool contains(s_file_extent const *extent) const;

private:
	struct s_node
	{
		s_file_extent extent[8192];
		s_node *next;
	};

	static int __cdecl compare(void *context, void const *a, void const *b);

	s_node *head;
	long filled;
};

/* ---------- prototypes */

static bool validate_block_element(s_validation_block const *block, byte *element, s_cache_file_header const *header, cache_file_tags_header *tags_header, c_file_extent_list *read_only_extents, s_block_element_offset *previous_offset, long *tag_data_offset);

/* ---------- globals */

/* Only declared here: the tables of 63 groups with 1136 blocks and 2742 fields, 0xace444 to 0xae4190 in the program. */
extern s_validation_group const *const g_validation_groups[k_validation_group_count];

s_cache_file_header const *g_local_header;
byte *g_tags_base_address;
cache_file_tags_header *g_local_tags_header;
cache_file_tags_header *g_shared_tags_header;
s_file_extent g_local_tags_extent;
s_file_extent g_shared_tags_extent;
byte *g_shared_tag_data;
s_cache_file_header g_shared_headers[2]; /* mainmenu.map and shared.map */

/* ---------- code */

bool extents_overlap(s_file_extent const *a, s_file_extent const *b)
{
	return a->offset + a->size > b->offset && b->offset + b->size > a->offset;
}

bool extents_disjoint(s_file_extent const *extents, long extent_count)
{
	for (long i = 0; i < extent_count; i++)
	{
		for (long j = i + 1; j < extent_count; j++)
		{
			if (extents_overlap(&extents[i], &extents[j]))
			{
				return false;
			}
		}
	}

	return true;
}

bool extent_within(s_file_extent const *outer, s_file_extent const *inner)
{
	return IN_RANGE(inner->offset, outer->offset, outer->offset + outer->size) &&
		IN_RANGE(inner->size, 0, outer->size - inner->offset + outer->offset);
}

bool c_file_extent_list::add(s_file_extent const *extent)
{
	if (head == NULL || filled == _countof(head->extent))
	{
		s_node *node = (s_node *)match_malloc(THIS_FILE, 299, sizeof(s_node));

		if (node == NULL)
		{
			return false;
		}

		csmemset(node, 0, sizeof(s_node));
		node->next = head;
		head = node;
		filled = 0;
	}

	match_assert(THIS_FILE, 313, head!=NULL);
	match_assert(THIS_FILE, 314, filled<_countof(head->extent));
	match_assert(THIS_FILE, 317, filled>0 || head->next==NULL || extent->offset>=(head->next->extent[_countof(head->extent)-1].offset+head->next->extent[_countof(head->extent)-1].size));
	match_assert(THIS_FILE, 318, filled==0 || extent->offset>=head->extent[filled-1].offset+head->extent[filled-1].size);

	head->extent[filled] = *extent;
	filled++;

	return true;
}

int __cdecl c_file_extent_list::compare(void *context, void const *a, void const *b)
{
	s_file_extent const *extent_a = (s_file_extent const *)a;
	s_file_extent const *extent_b = (s_file_extent const *)b;

	if (extent_a->offset < extent_b->offset)
	{
		return -1;
	}
	else if (extent_a->offset > extent_b->offset)
	{
		return 1;
	}
	else if (extent_a->size < extent_b->size)
	{
		return -1;
	}
	else if (extent_a->size > extent_b->size)
	{
		return 1;
	}

	return 0;
}

bool c_file_extent_list::contains(s_file_extent const *extent) const
{
	s_node const *node = head;
	long count = filled;

	while (node)
	{
		if (count > 0 && extent->offset >= node->extent[0].offset)
		{
			return bsearch_s(extent, node->extent, count, sizeof(s_file_extent), compare, NULL) != NULL;
		}

		node = node->next;
		count = _countof(node->extent);
	}

	return false;
}

/* The program has a function here that returns true and does nothing else; that it belongs to this type of field is a guess. */
static bool validate_unchecked(s_validation_field const *field, void const *data)
{
	return true;
}

static bool validate_enum(s_validation_field const *field, byte const *data)
{
	s_validation_enum const *schema = (s_validation_enum const *)field->definition;
	unsigned long value;

	match_assert(THIS_FILE, 476, schema->byte_size == 4 || schema->byte_size == 2 || schema->byte_size == 1);

	switch (schema->byte_size)
	{
	case 1:
		value = *(byte const *)data;
		break;
	case 2:
		value = *(word const *)data;
		break;
	case 4:
		value = *(unsigned long const *)data;
		break;
	}

	match_assert(THIS_FILE, 492, schema->count);

	if (value > schema->count)
	{
		return false;
	}

	return schema->valid_values[value];
}

static bool validate_block_index(s_validation_field const *field, byte const *data, s_cache_file_header const *header, cache_file_tags_header *tags_header, s_block_element_offset const *element_offset)
{
	s_validation_block_index const *schema = (s_validation_block_index const *)field->definition;
	long block_index = NONE;

	switch (field->type)
	{
	case _validation_field_char_block_index:
		block_index = *(char const *)data;
		break;
	case _validation_field_short_block_index:
		block_index = *(short const *)data;
		break;
	case _validation_field_long_block_index:
		block_index = *(long const *)data;
		break;
	default:
		match_unreachable(THIS_FILE, 533);
	}

	if (block_index != NONE)
	{
		long parent_block_element_offset;
		tag_block const *block;

		if (block_index < 0)
		{
			error(_error_delayed, "validation:block_index: bogus block index %d", block_index);
			return false;
		}

		if (schema->in_scenario)
		{
			parent_block_element_offset = tags_header->tag_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(tags_header->scenario_tag_index)].offset_from_base_address;
		}
		else
		{
			s_block_element_offset const *current_offset = element_offset;

			for (long i = 0; i < schema->parent_count; i++)
			{
				match_assert(THIS_FILE, 566, current_offset->previous!=NULL);
				current_offset = current_offset->previous;
			}

			parent_block_element_offset = current_offset->offset;
		}

		match_vassert(THIS_FILE, 574, parent_block_element_offset>=(long)(header->tags_header_size+header->tag_virtual_base_address), "parent_block_element_offset>=header->tag_instances_size+header->tags_virtual_base");

		block = (tag_block const *)((byte *)tags_header + (parent_block_element_offset + (schema->block_offset - header->tag_virtual_base_address)));

		if (block->count < 0)
		{
			error(_error_delayed, "validation:block_index: detected bogus block count in block at 0x%08x", block);
			return false;
		}

		if (block->count == 0)
		{
			error(_error_delayed, "validation:block_index: block@0x%08x is empty; index to element %d is invalid", block, block_index);
			return false;
		}

		if (block->count - 1 < block_index)
		{
			error(_error_delayed, "validation:block_index: block@0x%08x has %d elements; index to element %d is invalid", block, block->count, block_index);
			return false;
		}
	}

	return true;
}

static bool validate_reference(s_validation_field const *field, tag_reference const *reference, cache_file_tags_header const *tags_header)
{
	s_validation_reference const *schema = (s_validation_reference const *)field->definition;

	long absolute_index;

	if (reference->index == NONE)
	{
		return true;
	}

	if (schema->group_tag_count > 0)
	{
		bool found = false;

		for (long i = 0; i < schema->group_tag_count; i++)
		{
			if (reference->group_tag == schema->group_tags[i])
			{
				found = true;
				break;
			}
		}

		if (!found)
		{
			error(_error_delayed, "validation:reference: bad group tag '%c%c%c%c'", GROUP_TAG_CHARACTERS(reference->group_tag));
			return false;
		}
	}

	absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(reference->index);

	if (!IN_RANGE(absolute_index, 0, tags_header->tag_count - 1))
	{
		error(_error_delayed, "validation:reference: tag index %d out of range", absolute_index);
		return false;
	}

	if (reference->index != tags_header->tag_instances[absolute_index].tag_index)
	{
		error(_error_delayed, "validation:reference: tag reference to index 0x%08x doesn't match target index 0x%08x", reference->index, tags_header->tag_instances[absolute_index].tag_index);
		return false;
	}

	if (reference->group_tag != tags_header->tag_instances[absolute_index].group_tag)
	{
		error(_error_delayed, "validation:reference: tag reference to group '%c%c%c%c' doesn't match target tag group '%c%c%c%c'",
			GROUP_TAG_CHARACTERS(reference->group_tag), GROUP_TAG_CHARACTERS(tags_header->tag_instances[absolute_index].group_tag));
		return false;
	}

	return true;
}

static bool validate_data(s_validation_field const *field, tag_data const *data, s_cache_file_header const *header, c_file_extent_list *read_only_extents, long *tag_data_offset)
{
	s_validation_data const *schema = (s_validation_data const *)field->definition;

	if (data->size == 0 || data->offset_from_base_address == 0)
	{
		return true;
	}

	s_file_extent extent;
	long expected_offset;

	if (data->size < 0)
	{
		error(_error_delayed, "validation:data: bogus size, %d", data->size);
		return false;
	}

	if (data->size > schema->maximum_size)
	{
		error(_error_delayed, "validation:data: size too large; actual %d bytes, max %d bytes", data->size, schema->maximum_size);
		return false;
	}

	extent.offset = data->offset_from_base_address;
	extent.size = align_up(data->size, 2);
	expected_offset = align_up(header->tag_virtual_base_address + *tag_data_offset, schema->alignment_bits);

	if (data->offset_from_base_address != expected_offset)
	{
		if (schema->writeable)
		{
			error(_error_delayed, "validation:data: invalid offset; writeable tag; expected 0x%08x, actual 0x%08x", expected_offset, data->offset_from_base_address);
			return false;
		}

		if (data->offset_from_base_address > expected_offset)
		{
			error(_error_delayed, "validation:data: invalid offset; read-only tag; expected 0x%08x, actual 0x%08x; not a valid sharing case", expected_offset, data->offset_from_base_address);
			return false;
		}

		if (data->offset_from_base_address < (long)header->tag_virtual_base_address)
		{
			error(_error_delayed, "validation:data: invalid offset, %d", data->offset_from_base_address);
			return false;
		}

		if (align_up(data->offset_from_base_address, schema->alignment_bits) != data->offset_from_base_address)
		{
			error(_error_delayed, "validation:data: invalid alignment; expected %d bit alignment; offset is 0x%08x", schema->alignment_bits, data->offset_from_base_address);
			return false;
		}

		if (!read_only_extents->contains(&extent))
		{
			error(_error_delayed, "validation:data: unrecognized shared tag memory extent; offset 0x%08x, size %d bytes", extent.offset, extent.size);
			return false;
		}
	}
	else
	{
		long next_offset = align_up(*tag_data_offset, schema->alignment_bits) + extent.size;

		if (next_offset > header->total_tags_size)
		{
			error(_error_delayed, "validation:data: tag data overrun; aligned size %d bytes, %d bytes remaining", next_offset - *tag_data_offset, header->total_tags_size - *tag_data_offset);
			return false;
		}

		*tag_data_offset = next_offset;

		if (!schema->writeable && !read_only_extents->add(&extent))
		{
			error(_error_delayed, "validation:data: out of memory adding read-only extent");
			return false;
		}
	}

	return true;
}

static bool validate_block(s_validation_field const *field, tag_block const *block, s_cache_file_header const *header, cache_file_tags_header *tags_header, c_file_extent_list *read_only_extents, s_block_element_offset *previous_offset, long *tag_data_offset)
{
	s_validation_block const *schema = (s_validation_block const *)field->definition;

	if (block->count == 0)
	{
		return true;
	}

	s_file_extent extent;
	long expected_offset;
	byte *elements;

	if (block->count > schema->maximum_element_count)
	{
		error(_error_delayed, "validation:block: element count too large; actual %d, max %d", block->count, schema->maximum_element_count);
		return false;
	}

	if (block->count < 0)
	{
		error(_error_delayed, "validation:block: bogus element count, %d", block->count);
		return false;
	}

	extent.offset = block->offset_from_base_address;
	extent.size = align_up(schema->element_size * block->count, 2);
	expected_offset = align_up(header->tag_virtual_base_address + *tag_data_offset, schema->alignment_bits);

	if (block->offset_from_base_address != expected_offset)
	{
		if (schema->writeable)
		{
			error(_error_delayed, "validation:block: invalid offset; writeable tag; expected 0x%08x, actual 0x%08x", expected_offset, block->offset_from_base_address);
			return false;
		}

		if (block->offset_from_base_address > expected_offset)
		{
			error(_error_delayed, "validation:block: invalid offset; read-only tag; expected 0x%08x, actual 0x%08x; not a valid sharing case", expected_offset, block->offset_from_base_address);
			return false;
		}

		if (block->offset_from_base_address < (long)header->tag_virtual_base_address)
		{
			error(_error_delayed, "validation:block: invalid offset, %d", block->offset_from_base_address);
			return false;
		}

		if (align_up(block->offset_from_base_address, schema->alignment_bits) != block->offset_from_base_address)
		{
			error(_error_delayed, "validation:block: invalid alignment; expected %d bit alignment; offset is 0x%08x", schema->alignment_bits, block->offset_from_base_address);
			return false;
		}

		if (!read_only_extents->contains(&extent))
		{
			error(_error_delayed, "validation:block: unrecognized shared tag memory extent; offset 0x%08x, size %d bytes", extent.offset, extent.size);
			return false;
		}
	}
	else
	{
		long next_offset = align_up(*tag_data_offset, schema->alignment_bits) + extent.size;

		if (next_offset > header->total_tags_size)
		{
			error(_error_delayed, "validation:block: tag data overrun; aligned size %d bytes, %d bytes remaining", next_offset - *tag_data_offset, header->total_tags_size - *tag_data_offset);
			return false;
		}

		*tag_data_offset = next_offset;

		if (!schema->writeable && !read_only_extents->add(&extent))
		{
			error(_error_delayed, "validation:block: out of memory adding read-only extent");
			return false;
		}
	}

	elements = (byte *)tags_header + (block->offset_from_base_address - header->tag_virtual_base_address);

	for (long i = 0; i < block->count; i++)
	{
		byte *element = elements + schema->element_size * i;

		if (!validate_block_element(schema, element, header, tags_header, read_only_extents, previous_offset, tag_data_offset))
		{
			error(_error_delayed, "validation:block: invalid block element at index %d", i);
			return false;
		}
	}

	return true;
}

static bool validate_block_element(s_validation_block const *block, byte *element, s_cache_file_header const *header, cache_file_tags_header *tags_header, c_file_extent_list *read_only_extents, s_block_element_offset *previous_offset, long *tag_data_offset)
{
	s_block_element_offset current_offset;

	current_offset.offset = header->tag_virtual_base_address - (long)tags_header + (long)element;
	current_offset.previous = previous_offset;

	if (block->field_count > 0)
	{
		for (long i = 0; i < block->field_count; i++)
		{
			s_validation_field const *field = &block->fields[i];
			byte *data = element + field->offset;

			match_assert(THIS_FILE, 956, field->offset<block->element_size);

			switch (field->type)
			{
			case _validation_field_data:
				if (!validate_data(field, (tag_data const *)data, header, read_only_extents, tag_data_offset))
				{
					error(_error_delayed, "validation:block_element: data@%d is invalid", field->offset);
					return false;
				}
				break;
			case _validation_field_block:
				if (!validate_block(field, (tag_block const *)data, header, tags_header, read_only_extents, &current_offset, tag_data_offset))
				{
					error(_error_delayed, "validation:block_element: block@%d is invalid", field->offset);
					return false;
				}
				break;
			case _validation_field_reference:
				if (!validate_reference(field, (tag_reference const *)data, tags_header))
				{
					error(_error_delayed, "validation:block_element: reference@%d is invalid", field->offset);
					return false;
				}
				break;
			case _validation_field_enum:
				if (!validate_enum(field, data))
				{
					error(_error_delayed, "validation:block_element: enum@%d is invalid", field->offset);
					return false;
				}
				break;
			case _validation_field_char_block_index:
			case _validation_field_short_block_index:
			case _validation_field_long_block_index:
				if (!validate_block_index(field, data, header, tags_header, &current_offset))
				{
					error(_error_delayed, "validation:block_element: block_index(%d)@%d is invalid", field->type, field->offset);
					return false;
				}
				break;
			case _validation_field_unchecked:
				if (!validate_unchecked(field, data))
				{
					return false;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 1011);
			}
		}
	}

	return true;
}

static bool validate_tag(cache_file_tag_instance const *instance, cache_file_tags_header const *shared_tags_header, s_cache_file_header const *header, cache_file_tags_header *tags_header, c_file_extent_list *read_only_extents, long *tag_data_offset)
{
	long absolute_index;

	if (instance->tag_index == NONE)
	{
		return instance->group_tag == NONE ? true : false;
	}

	absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(instance->tag_index);

	if (absolute_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
	{
		cache_file_tag_instance const *shared_instance;

		if (absolute_index >= shared_tags_header->tag_count)
		{
			error(_error_delayed, "validation: out of range shared tag reference from local index");
			return false;
		}

		shared_instance = &shared_tags_header->tag_instances[absolute_index];

		if (shared_instance->group_tag != instance->group_tag)
		{
			error(_error_delayed, "validation: mismatched group tag in local index shared tag reference");
			return false;
		}

		if (shared_instance->tag_index != instance->tag_index)
		{
			error(_error_delayed, "validation: tag index in local index doesn't exactly match shared tag index");
			return false;
		}

		if (instance->size != 0)
		{
			error(_error_delayed, "validation: shared tag size shouldn't have any data in local tag storage");
			return false;
		}

		return true;
	}

	s_validation_group const *group = NULL;
	s_file_extent extent;
	long expected_offset;

	for (unsigned long i = 0; i < NUMBEROF(g_validation_groups); i++)
	{
		if (g_validation_groups[i]->group_tag == instance->group_tag)
		{
			group = g_validation_groups[i];
			break;
		}
	}

	if (group == NULL)
	{
		error(_error_delayed, "validation: tag group '%c%c%c%c' is not permitted by the validation rules", GROUP_TAG_CHARACTERS(instance->group_tag));
		return false;
	}

	extent.offset = instance->offset_from_base_address;
	extent.size = align_up(group->root_block->element_size, 2);
	expected_offset = align_up(header->tag_virtual_base_address + *tag_data_offset, group->root_block->alignment_bits);

	if (instance->offset_from_base_address != expected_offset)
	{
		if (group->root_block->writeable)
		{
			error(_error_delayed, "validation: '%c%c%c%c' tag at invalid offset; writeable tag; expected 0x%08x, actual 0x%08x",
				GROUP_TAG_CHARACTERS(instance->group_tag), expected_offset, instance->offset_from_base_address);
			return false;
		}

		if (instance->offset_from_base_address > expected_offset)
		{
			error(_error_delayed, "validation: '%c%c%c%c' at invalid offset; read-only tag; expected 0x%08x, actual 0x%08x; not a valid sharing case",
				GROUP_TAG_CHARACTERS(instance->group_tag), expected_offset, instance->offset_from_base_address);
			return false;
		}

		if (instance->offset_from_base_address < (long)header->tag_virtual_base_address)
		{
			error(_error_delayed, "validation: '%c%c%c%c' at invalid offset, %d", GROUP_TAG_CHARACTERS(instance->group_tag), instance->offset_from_base_address);
			return false;
		}

		if (align_up(instance->offset_from_base_address, group->root_block->alignment_bits) != instance->offset_from_base_address)
		{
			error(_error_delayed, "validation: '%c%c%c%c' root block has invalid alignment; expected %d bit alignment; offset is 0x%08x",
				GROUP_TAG_CHARACTERS(instance->group_tag), group->root_block->alignment_bits, instance->offset_from_base_address);
			return false;
		}

		if (!read_only_extents->contains(&extent))
		{
			error(_error_delayed, "validation: '%c%c%c%c' root block using unrecognized shared tag memory extent; offset 0x%08x, size %d bytes",
				GROUP_TAG_CHARACTERS(instance->group_tag), extent.offset, extent.size);
			return false;
		}
	}
	else
	{
		long next_offset = align_up(*tag_data_offset, group->root_block->alignment_bits) + extent.size;

		if (next_offset > header->total_tags_size)
		{
			error(_error_delayed, "validation: '%c%c%c%c' root block overruns tag data; aligned size %d bytes, %d bytes remaining",
				GROUP_TAG_CHARACTERS(instance->group_tag), next_offset - *tag_data_offset, header->total_tags_size - *tag_data_offset);
			return false;
		}

		*tag_data_offset = next_offset;

		if (!group->root_block->writeable && !read_only_extents->add(&extent))
		{
			error(_error_delayed, "validation: out of memory adding read-only extent for '%c%c%c%c' root block", GROUP_TAG_CHARACTERS(instance->group_tag));
			return false;
		}
	}

	byte *element = (byte *)tags_header + (instance->offset_from_base_address - header->tag_virtual_base_address);

	if (!validate_block_element(group->root_block, element, header, tags_header, read_only_extents, NULL, tag_data_offset))
	{
		error(_error_delayed, "validation: '%c%c%c%c' root block element is invalid", GROUP_TAG_CHARACTERS(instance->group_tag));
		return false;
	}

	return true;
}

static bool validate_tags(cache_file_tags_header *tags_header, cache_file_tags_header const *shared_tags_header, s_cache_file_header const *header)
{
	long tag_data_offset = header->tags_header_size;
	c_file_extent_list read_only_extents;

	for (long i = 0; i < tags_header->tag_count; i++)
	{
		if (tags_header->tag_instances[i].tag_index != NONE && DATUM_INDEX_TO_ABSOLUTE_INDEX(tags_header->tag_instances[i].tag_index) != i)
		{
			error(_error_delayed, "validation: tag at index %d has bad tag index 0x%08x", i, tags_header->tag_instances[i].tag_index);
			return false;
		}

		if (!validate_tag(&tags_header->tag_instances[i], shared_tags_header, header, tags_header, &read_only_extents, &tag_data_offset))
		{
			error(_error_delayed, "validation: failed to validate tag at absolute index %d", i);
			return false;
		}
	}

	return true;
}

/* from here on the map that is being validated and the shared one are read through these functions */
static void *validation_tag_get(long tag_index, unsigned long group_tag, long size)
{
	long absolute_index;
	s_file_extent extent;

	match_assert(THIS_FILE, 1263, g_local_tags_header!=NULL);
	match_assert(THIS_FILE, 1264, g_shared_tags_header!=NULL);

	absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

	if (!IN_RANGE(absolute_index, 0, g_local_tags_header->tag_count - 1))
	{
		return NULL;
	}

	if (g_local_tags_header->tag_instances[absolute_index].tag_index != tag_index)
	{
		return NULL;
	}

	if (g_local_tags_header->tag_instances[absolute_index].group_tag != group_tag)
	{
		return NULL;
	}

	extent.size = size;

	if (absolute_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
	{
		extent.offset = g_shared_tags_header->tag_instances[absolute_index].offset_from_base_address;

		if (!extent_within(&g_shared_tags_extent, &extent))
		{
			return NULL;
		}

		return offset_pointer(g_shared_tag_data, extent.offset - (g_shared_headers[_shared_resource_database_type_multiplayer].total_tags_size - g_shared_headers[_shared_resource_database_type_multiplayer].tag_data_size));
	}

	extent.offset = g_local_tags_header->tag_instances[absolute_index].offset_from_base_address;

	if (!extent_within(&g_local_tags_extent, &extent))
	{
		return NULL;
	}

	return g_tags_base_address + extent.offset;
}

static void *validation_block_get_element(long index, tag_block const *block, unsigned long size)
{
	s_file_extent block_extent;
	s_file_extent element_extent;

	block_extent.offset = block->offset_from_base_address;
	block_extent.size = block->count * size;

	if (!extent_within(&g_shared_tags_extent, &block_extent) && !extent_within(&g_local_tags_extent, &block_extent))
	{
		return NULL;
	}

	match_assert(THIS_FILE, 1329, size<0x10000000);

	element_extent.offset = index * size + block->offset_from_base_address;
	element_extent.size = size;

	if (!extent_within(&block_extent, &element_extent))
	{
		return NULL;
	}

	return g_tags_base_address + element_extent.offset;
}

#define VALIDATION_BLOCK_GET_ELEMENT(block, index, type) ((type *)validation_block_get_element(index, block, sizeof(type)))
#define VALIDATION_TAG_GET(group_tag, index, type) ((type *)validation_tag_get(index, group_tag, sizeof(type)))

void validation_tag_iterator_new(s_validation_tag_iterator *iterator, unsigned long group_tag)
{
	iterator->absolute_index = NONE;
	iterator->group_tag = group_tag;
}

long validation_tag_iterator_next(s_validation_tag_iterator *iterator)
{
	long tag_index = NONE;

	while (iterator->absolute_index < g_local_tags_header->tag_count)
	{
		iterator->absolute_index++;

		if (g_local_tags_header->tag_instances[iterator->absolute_index].group_tag == iterator->group_tag)
		{
			tag_index = g_local_tags_header->tag_instances[iterator->absolute_index].tag_index;
			break;
		}
	}

	return tag_index;
}

void *validation_data_get_address(tag_data const *data, long offset, long size)
{
	s_file_extent extent;

	extent.offset = data->offset_from_base_address;
	extent.size = size;

	if (!extent_within(&g_shared_tags_extent, &extent) && !extent_within(&g_local_tags_extent, &extent))
	{
		return NULL;
	}

	return g_tags_base_address + extent.offset;
}

static bool validate_header_extents(s_cache_file_header const *header)
{
	s_file_extent cache_file_extent = { 0 };
	s_file_extent tag_data_extent = { 0, 0 };
	s_file_extent tag_instances_extent = { 0, 0 };
	s_file_extent string_id_extent = { 0, 0 };
	s_file_extent low_detail_texture_extent = { 0, 0 };
	s_file_extent geometry_extent = { 0, 0 };

	cache_file_extent.offset = 0;
	cache_file_extent.size = header->size;

	if (header->tag_virtual_base_address != k_map_file_tags_virtual_base)
	{
		error(_error_delayed, "validation: bad tags virtual base (0x%08x)", header->tag_virtual_base_address);
		return false;
	}

	if (header->shared_tag_dependencies_offset != NONE || header->shared_tag_dependencies_size != 0)
	{
		error(_error_delayed, "validation: detected the presence of a shared tag dependency graph; this should only exist in the multiplayer shared cache file");
		return false;
	}

	s_file_extent total_tags_extent = { 0, header->total_tags_size };

	if (header->total_tags_size > k_maximum_map_file_tags_size)
	{
		error(_error_delayed, "validation: total tag size is way too big (%d bytes)", header->total_tags_size);
		return false;
	}

	if (!extent_within(&cache_file_extent, &total_tags_extent))
	{
		error(_error_delayed, "validation: bad total tag size");
		return false;
	}

	total_tags_extent.size = cache_file_round_up_read_size(total_tags_extent.size);

	if (!extent_within(&cache_file_extent, &total_tags_extent))
	{
		error(_error_delayed, "validation: bad rounded up tags extent");
		return false;
	}

	tag_data_extent.offset = header->tags_offset;
	tag_data_extent.size = header->tag_data_size;

	if (!extent_within(&cache_file_extent, &tag_data_extent))
	{
		error(_error_delayed, "validation: bad tag data extent");
		return false;
	}

	tag_data_extent.size = cache_file_round_up_read_size(tag_data_extent.size);

	if (!extent_within(&cache_file_extent, &tag_data_extent))
	{
		error(_error_delayed, "validation: rounded up bad tag data extent");
		return false;
	}

	tag_instances_extent.offset = tag_data_extent.offset + tag_data_extent.size;
	tag_instances_extent.size = header->tags_header_size;

	if (!extent_within(&cache_file_extent, &tag_instances_extent))
	{
		error(_error_delayed, "validation: bad tag instances extent");
		return false;
	}

	tag_instances_extent.size = cache_file_round_up_read_size(tag_instances_extent.size);

	if (!extent_within(&cache_file_extent, &tag_instances_extent))
	{
		error(_error_delayed, "validation: bad tag instances extent");
		return false;
	}

	if (tag_instances_extent.size + tag_data_extent.size > total_tags_extent.size)
	{
		error(_error_delayed, "validation: bad total tags size relative to tag data and instance size");
		return false;
	}

	string_id_extent.offset = header->string_id_buffers_offset;
	string_id_extent.size = 0;

	if (!extent_within(&cache_file_extent, &string_id_extent))
	{
		error(_error_delayed, "validation: bad string id offset");
		return false;
	}

	s_file_extent string_id_index_extent = { header->string_id_index_offset, header->string_id_count };

	if (!extent_within(&cache_file_extent, &string_id_index_extent))
	{
		error(_error_delayed, "validation: bad string id index extent (partial)");
		return false;
	}

	string_id_index_extent.size = cache_file_round_up_read_size(string_id_index_extent.size * sizeof(long));

	if (!extent_within(&cache_file_extent, &string_id_index_extent))
	{
		error(_error_delayed, "validation: bad string id index extent (full)");
		return false;
	}

	s_file_extent string_id_data_extent = { header->string_id_data_offset, header->string_id_data_count };

	if (!extent_within(&cache_file_extent, &string_id_data_extent))
	{
		error(_error_delayed, "validation: bad string id data extent");
		return false;
	}

	string_id_data_extent.size = cache_file_round_up_read_size(string_id_data_extent.size);

	if (!extent_within(&cache_file_extent, &string_id_data_extent))
	{
		error(_error_delayed, "validation: bad rounded up string id data extent");
		return false;
	}

	if (extents_overlap(&string_id_index_extent, &string_id_data_extent))
	{
		error(_error_delayed, "validation: string id index extent overlaps string id data extent");
		return false;
	}

	if (string_id_data_extent.offset < string_id_index_extent.offset)
	{
		error(_error_delayed, "validation: string id index extent is after string id data extent??");
		return false;
	}

	string_id_extent.size = header->string_id_data_offset - header->string_id_buffers_offset + header->string_id_data_count;
	match_assert(THIS_FILE, 1560, extent_within(&cache_file_extent, &string_id_extent));

	low_detail_texture_extent.offset = header->low_detail_texture_offset;
	low_detail_texture_extent.size = header->low_detail_texture_byte_count;

	if (!extent_within(&cache_file_extent, &low_detail_texture_extent))
	{
		error(_error_delayed, "validation: bad low detail texture extent");
		return false;
	}

	low_detail_texture_extent.size = cache_file_round_up_read_size(low_detail_texture_extent.size);

	if (!extent_within(&cache_file_extent, &low_detail_texture_extent))
	{
		error(_error_delayed, "validation: bad rounded up low detail texture extent");
		return false;
	}

	geometry_extent.offset = header->geometry_data_offset;
	geometry_extent.size = header->geometry_data_size;

	if (!extent_within(&cache_file_extent, &geometry_extent))
	{
		error(_error_delayed, "validation: bad geometry data extent");
		return false;
	}

	geometry_extent.size = cache_file_round_up_read_size(geometry_extent.size);

	if (!extent_within(&cache_file_extent, &geometry_extent))
	{
		error(_error_delayed, "validation: bad rounded up geometry data extent");
		return false;
	}

	s_file_extent header_extent = { 0, sizeof(long) };
	s_file_extent extents[] =
	{
		header_extent,
		tag_data_extent,
		tag_instances_extent,
		string_id_extent,
		low_detail_texture_extent,
		geometry_extent
	};

	if (!extents_disjoint(extents, NUMBEROF(extents)))
	{
		error(_error_delayed, "validation: overlap between header/tags/string id/low detail texture extents");
		return false;
	}

	return true;
}

static bool validate_tags_header(s_cache_file_header const *header, cache_file_tags_header const *tags_header)
{
	if (tags_header->signature != 'tags')
	{
		error(_error_delayed, "validation: tags header signature is wrong");
		return false;
	}

	if (!IN_RANGE(tags_header->tag_group_count, 0, header->tags_header_size) || tags_header->tag_group_count * sizeof(s_cache_file_tag_group) + sizeof(cache_file_tags_header) > (unsigned long)header->tags_header_size)
	{
		error(_error_delayed, "validation: bogus tag group count");
		return false;
	}

	if (!IN_RANGE(tags_header->tag_count, 1, k_maximum_map_file_tag_instance_count) ||
		tags_header->tag_count * sizeof(cache_file_tag_instance) + sizeof(cache_file_tags_header) + tags_header->tag_group_count * sizeof(s_cache_file_tag_group) > (unsigned long)header->tags_header_size)
	{
		error(_error_delayed, "validation: bogus tag instance count");
		return false;
	}

	return true;
}

static bool load_shared_tag_instances(s_cache_file_header *header, s_shared_tag_dependency_info *dependency_info, cache_file_tags_header *tags_header, long maximum_tags_size)
{
	bool success;
	void *dependency_buffer = NULL;
	long tag_groups_size;
	long total_tags_size;
	long tag_instances_size;
	s_file_extent tag_instances_extent;
	s_file_extent index_extent;
	s_file_extent groups_extent;

	match_assert_return(THIS_FILE, 1705, header);
	match_assert_return(THIS_FILE, 1706, dependency_info);

	success = false;
	csmemset(dependency_info, 0, sizeof(*dependency_info));

	if (!shared_cache_file_blocking_read(_shared_resource_database_type_multiplayer, NONE, 0, sizeof(*header), header, true))
	{
		error(_error_delayed, "validation: failed to load multiplayer shared cache file header");
		goto failed;
	}

	if (header->shared_tag_dependencies_offset == NONE)
	{
		error(_error_delayed, "multiplayer shared cache file doesn't have its tag dependency graph!! AAAAaaaaggghh!!!");
		goto failed;
	}

	if (header->shared_tag_dependencies_size < 0 || header->shared_tag_dependencies_size > k_maximum_shared_tag_dependencies_size)
	{
		error(_error_log, "multiplayer shared cache file tag dependency graph size is suspect");
		goto failed;
	}

	dependency_buffer = match_malloc(THIS_FILE, 1743, cache_file_round_up_read_size(header->shared_tag_dependencies_size));

	if (dependency_buffer == NULL)
	{
		error(_error_log, "failed to allocate buffer for shared tag dependencies");
		goto failed;
	}

	dependency_info->header = (s_shared_tag_dependency_header *)dependency_buffer;

	if (!shared_cache_file_blocking_read(_shared_resource_database_type_multiplayer, NONE, header->shared_tag_dependencies_offset, cache_file_round_up_read_size(header->shared_tag_dependencies_size), dependency_buffer, true))
	{
		error(_error_log, "error reading shared tag dependency graph");
		goto failed;
	}

	dependency_info->ranges = (s_shared_tag_dependency_range *)(dependency_info->header + 1);
	dependency_info->dependencies = (long *)(dependency_info->ranges + dependency_info->header->range_count);

	total_tags_size = cache_file_round_up_read_size(header->total_tags_size);

	if (total_tags_size > maximum_tags_size)
	{
		error(_error_delayed, "validation: multiplayer shared total tags size won't fit below custom map tags (%d bytes)", total_tags_size);
		goto failed;
	}

	if (!IN_RANGE(header->tags_header_size, (long)sizeof(cache_file_tags_header), total_tags_size))
	{
		error(_error_delayed, "validation: shared tag instances size is too large");
		goto failed;
	}

	tag_instances_size = cache_file_round_up_read_size(header->tags_header_size);

	if (!IN_RANGE(tag_instances_size, (long)sizeof(cache_file_tags_header), total_tags_size))
	{
		error(_error_delayed, "validation: rounded up shared tag instances size is too large");
		goto failed;
	}

	if (!IN_RANGE(header->tags_offset, 0, k_maximum_shared_map_file_size - 1))
	{
		error(_error_delayed, "validation: shared tags offset is bogus (%d) -- do we need to up the multiplayer shared cache file size limit?", header->tags_offset);
		goto failed;
	}

	if (!shared_cache_file_blocking_read(_shared_resource_database_type_multiplayer, NONE, header->tags_offset, tag_instances_size, tags_header, true))
	{
		error(_error_delayed, "validation: failed to load shared tag instances");
		goto failed;
	}

	if (!IN_RANGE(tags_header->tag_group_count, 0, (long)(LONG_MAX / sizeof(s_cache_file_tag_group))))
	{
		error(_error_delayed, "validation: shared tag_group_count is totally bogus");
		goto failed;
	}

	if (!IN_RANGE(tags_header->tag_count, 0, (long)(LONG_MAX / sizeof(cache_file_tag_instance))))
	{
		error(_error_delayed, "validation: shared tag_instance_count is totally bogus");
		goto failed;
	}

	tag_groups_size = tags_header->tag_group_count * sizeof(s_cache_file_tag_group);
	tag_instances_extent.offset = 0;
	tag_instances_extent.size = tag_instances_size;
	groups_extent.offset = sizeof(cache_file_tags_header);
	groups_extent.size = tag_groups_size;

	if (!extent_within(&tag_instances_extent, &groups_extent))
	{
		error(_error_delayed, "validation: shared tag group index falls outside shared tag instance extent");
		goto failed;
	}

	index_extent.offset = tag_groups_size + sizeof(cache_file_tags_header);
	index_extent.size = tags_header->tag_count * sizeof(cache_file_tag_instance);

	if (!extent_within(&tag_instances_extent, &index_extent))
	{
		error(_error_delayed, "validation: shared tag instance index falls outside shared tag instance extent");
		goto failed;
	}

	tags_header->tag_groups = (s_cache_file_tag_group *)(tags_header + 1);
	tags_header->tag_instances = (cache_file_tag_instance *)((byte *)tags_header->tag_groups + tag_groups_size);

	success = true;
	goto done;

failed:
	if (dependency_buffer)
	{
		match_free(THIS_FILE, 1870, dependency_buffer);
	}

done:
	return success;
}

static bool load_shared_headers(void)
{
	if (!shared_cache_file_blocking_read(_shared_resource_database_type_ui, NONE, 0, sizeof(s_cache_file_header), &g_shared_headers[_shared_resource_database_type_ui], true))
	{
		error(_error_delayed, "validation: failed to load mainmenu.map cache file header.");
		return false;
	}

	if (!shared_cache_file_blocking_read(_shared_resource_database_type_multiplayer, NONE, 0, sizeof(s_cache_file_header), &g_shared_headers[_shared_resource_database_type_multiplayer], true))
	{
		error(_error_delayed, "validation: failed to load shared.map cache file header.");
		return false;
	}

	g_shared_tag_data = new byte[g_shared_headers[_shared_resource_database_type_multiplayer].tag_data_size];

	if (g_shared_tag_data == NULL)
	{
		error(_error_delayed, "validation: failed to allocate %x bytes for shared tag data extent", g_shared_tags_extent.size);
		return false;
	}

	if (!shared_cache_file_blocking_read(
		_shared_resource_database_type_multiplayer,
		NONE,
		g_shared_headers[_shared_resource_database_type_multiplayer].tags_offset + (g_shared_headers[_shared_resource_database_type_multiplayer].total_tags_size - g_shared_headers[_shared_resource_database_type_multiplayer].tag_data_size),
		g_shared_headers[_shared_resource_database_type_multiplayer].tag_data_size,
		g_shared_tag_data,
		true))
	{
		error(_error_delayed, "validation: failed to load shared.map cache file tag data. aieee!");
		return false;
	}

	return true;
}

static bool validate_shared_tags(cache_file_tags_header const *shared_tags_header, cache_file_tags_header const *tags_header, s_shared_tag_dependency_info const *dependency_info)
{
	for (long i = FIRST_SHARED_TAG_INSTANCE_INDEX; i < tags_header->tag_count; i++)
	{
		cache_file_tag_instance const *instance = &tags_header->tag_instances[i];
		cache_file_tag_instance const *shared_instance;

		if (i >= shared_tags_header->tag_count)
		{
			error(_error_delayed, "validation: referenced shared tag at absolute index %d is not in shared.map", i);
			return false;
		}

		shared_instance = &shared_tags_header->tag_instances[i];

		if (instance->tag_index != NONE)
		{
			long first_dependency_index;
			long last_dependency_index;

			if (shared_instance->tag_index != instance->tag_index)
			{
				error(_error_delayed, "validation: shared tag at absolute index %d has mismatched tag index 0x%08x; should be 0x%08x", i, instance->tag_index, shared_instance->tag_index);
				return false;
			}

			if (DATUM_INDEX_TO_ABSOLUTE_INDEX(instance->tag_index) != i)
			{
				error(_error_delayed, "validation: shared tag at absolute index %d has mismatched tag index 0x%08x", i, instance->tag_index);
				return false;
			}

			if (i - FIRST_SHARED_TAG_INSTANCE_INDEX >= dependency_info->header->range_count)
			{
				error(_error_delayed, "validation: shared tag at absolute index %d does not have shared tag dependency info", i);
				return false;
			}

			first_dependency_index = dependency_info->ranges[i - FIRST_SHARED_TAG_INSTANCE_INDEX].first_dependency_index;
			last_dependency_index = first_dependency_index + dependency_info->ranges[i - FIRST_SHARED_TAG_INSTANCE_INDEX].dependency_count;

			if (first_dependency_index != NONE && first_dependency_index != last_dependency_index)
			{
				for (long j = first_dependency_index; j < last_dependency_index; j++)
				{
					long tag_index = dependency_info->dependencies[j];
					long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

					match_assert(THIS_FILE, 1996, absolute_index>=FIRST_SHARED_TAG_INSTANCE_INDEX);
					match_assert(THIS_FILE, 1997, absolute_index<shared_tags_header->tag_count);

					if (absolute_index >= tags_header->tag_count)
					{
						error(_error_delayed, "validation: missing dependency 0x%08x is outside the range of tag indices that were included in the cache file", tag_index);
						return false;
					}

					if (tags_header->tag_instances[absolute_index].tag_index != tag_index)
					{
						error(_error_delayed, "validation: shared dependency 0x%08x of tag at absolute index %d is missing or mismatched", tag_index, i);
						return false;
					}
				}
			}
		}
	}

	return true;
}

static unsigned long mopp_code_checksum(unsigned long checksum, tag_data const *data)
{
	unsigned long truncated_size = data->size & ~3;
	unsigned long count;
	unsigned long const *address;

	match_assert(THIS_FILE, 2019, (int)truncated_size == data->size);

	count = truncated_size / sizeof(unsigned long);
	address = (unsigned long const *)validation_data_get_address(data, 0, truncated_size);

	for (unsigned long i = 0; i < count; i++)
	{
		checksum ^= address[i];
	}

	return checksum;
}

/* Havok runs these as programs, so they must be those that the tools built */
static bool validate_mopp_codes(s_cache_file_header const *header)
{
	s_validation_tag_iterator iterator;
	unsigned long checksum = 0;
	long tag_index;

	validation_tag_iterator_new(&iterator, STRUCTURE_BSP_TAG);
	while ((tag_index = validation_tag_iterator_next(&iterator)) != NONE)
	{
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) < FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			structure_bsp *bsp = VALIDATION_TAG_GET(STRUCTURE_BSP_TAG, tag_index, structure_bsp);

			if (bsp == NULL)
			{
				return false;
			}

			checksum = mopp_code_checksum(checksum, &bsp->structure_physics.mopp_code);
			checksum = mopp_code_checksum(checksum, &bsp->structure_physics.breakable_surface_mopp_code);

			for (long cluster_index = 0; cluster_index < bsp->clusters.count; cluster_index++)
			{
				structure_cluster *cluster = VALIDATION_BLOCK_GET_ELEMENT(&bsp->clusters, cluster_index, structure_cluster);

				checksum = mopp_code_checksum(checksum, &cluster->collision_mopp_code);

				if (cluster->cluster_data.count != 0)
				{
					structure_cluster_data *cluster_data = VALIDATION_BLOCK_GET_ELEMENT(&cluster->cluster_data, 0, structure_cluster_data);

					if (cluster_data)
					{
						checksum = mopp_code_checksum(checksum, &cluster_data->section.visibility_mopp_code);
					}
				}
			}
		}
	}

	validation_tag_iterator_new(&iterator, PHYSICS_MODEL_DEFINITION_TAG);
	while ((tag_index = validation_tag_iterator_next(&iterator)) != NONE)
	{
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) < FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			s_physics_model_definition *physics_model = VALIDATION_TAG_GET(PHYSICS_MODEL_DEFINITION_TAG, tag_index, s_physics_model_definition);

			if (physics_model == NULL)
			{
				return false;
			}

			checksum = mopp_code_checksum(checksum, &physics_model->mopp_codes);
		}
	}

	validation_tag_iterator_new(&iterator, COLLISION_MODEL_DEFINITION_TAG);
	while ((tag_index = validation_tag_iterator_next(&iterator)) != NONE)
	{
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) < FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			collision_model_definition *collision_model = VALIDATION_TAG_GET(COLLISION_MODEL_DEFINITION_TAG, tag_index, collision_model_definition);

			for (long region_index = 0; region_index < collision_model->regions.count; region_index++)
			{
				collision_model_region *region = VALIDATION_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

				for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
				{
					collision_model_permutation *permutation = VALIDATION_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, collision_model_permutation);

					for (long bsp_index = 0; bsp_index < permutation->bsp_physics.count; bsp_index++)
					{
						s_collision_bsp_physics_definition *bsp_physics = VALIDATION_BLOCK_GET_ELEMENT(&permutation->bsp_physics, bsp_index, s_collision_bsp_physics_definition);

						checksum = mopp_code_checksum(checksum, &bsp_physics->mopp_code_data);
					}
				}
			}
		}
	}

	validation_tag_iterator_new(&iterator, RENDER_MODEL_DEFINITION_TAG);
	while ((tag_index = validation_tag_iterator_next(&iterator)) != NONE)
	{
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) < FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			render_model_definition *render_model = VALIDATION_TAG_GET(RENDER_MODEL_DEFINITION_TAG, tag_index, render_model_definition);

			for (long section_index = 0; section_index < render_model->sections.count; section_index++)
			{
				render_model_section *section = VALIDATION_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

				for (long data_index = 0; data_index < section->section_data.count; data_index++)
				{
					render_model_section_data *section_data = VALIDATION_BLOCK_GET_ELEMENT(&section->section_data, data_index, render_model_section_data);

					checksum = mopp_code_checksum(checksum, &section_data->section.visibility_mopp_code);
				}
			}
		}
	}

	validation_tag_iterator_new(&iterator, STRUCTURE_LIGHTMAP_TAG);
	while ((tag_index = validation_tag_iterator_next(&iterator)) != NONE)
	{
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) < FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			structure_lightmap *lightmap = VALIDATION_TAG_GET(STRUCTURE_LIGHTMAP_TAG, tag_index, structure_lightmap);

			for (long group_index = 0; group_index < lightmap->groups.count; group_index++)
			{
				structure_lightmap_group *group = VALIDATION_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group);

				for (long cluster_index = 0; cluster_index < group->clusters.count; cluster_index++)
				{
					lightmap_geometry_section *cluster = VALIDATION_BLOCK_GET_ELEMENT(&group->clusters, cluster_index, lightmap_geometry_section);

					for (long data_index = 0; data_index < cluster->section_data.count; data_index++)
					{
						geometry_section *section = VALIDATION_BLOCK_GET_ELEMENT(&cluster->section_data, data_index, geometry_section);

						checksum = mopp_code_checksum(checksum, &section->visibility_mopp_code);
					}
				}

				for (long poop_index = 0; poop_index < group->poop_definitions.count; poop_index++)
				{
					lightmap_geometry_section *poop = VALIDATION_BLOCK_GET_ELEMENT(&group->poop_definitions, poop_index, lightmap_geometry_section);

					for (long data_index = 0; data_index < poop->section_data.count; data_index++)
					{
						geometry_section *section = VALIDATION_BLOCK_GET_ELEMENT(&poop->section_data, data_index, geometry_section);

						checksum = mopp_code_checksum(checksum, &section->visibility_mopp_code);
					}
				}
			}
		}
	}

	return checksum == header->structure_checksum;
}

/* the next five are those of bitmaps.cpp with other limits */
static bool validation_bitmap_format_type_valid_width(short format, short type, short width)
{
	return width > 0 && width <= k_maximum_validation_bitmap_width;
}

static bool validation_bitmap_format_type_valid_height(short format, short type, short height)
{
	return height > 0 && height <= k_maximum_validation_bitmap_height;
}

static bool validation_bitmap_format_type_valid_depth(short format, short type, short depth)
{
	return depth > 0 && depth <= k_maximum_validation_bitmap_depth && (depth == 1 || type == _bitmap_type_3d);
}

bool validation_bitmap_format_is_compressed(short format)
{
	bool compressed = false;

	switch (format)
	{
	case _bitmap_format_dxt1:
	case _bitmap_format_dxt3:
	case _bitmap_format_dxt5:
		compressed = true;
		break;
	}

	return compressed;
}

bool validation_bitmap_verify(bitmap_data const *bitmap, bool import)
{
	bool success = true;

	match_assert(THIS_FILE, 2415, bitmap);

	if (bitmap->signature != k_bitmap_signature)
	{
		error(_error_silent, "### ERROR bitmap @%p invalid signature", bitmap);
		success = false;
	}

	if (!VALID_BITS(bitmap->flags, k_bitmap_flag_count))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid flags", bitmap);
		success = false;
	}

	if (!(bitmap->type >= 0 && bitmap->type < k_bitmap_type_count))
	{
		error(_error_silent, "### ERROR bitmap @%p type %d out of range", bitmap, bitmap->type);
		success = false;
	}

	if (!validation_bitmap_format_type_valid_width(bitmap->format, bitmap->type, bitmap->width))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid width %d", bitmap, bitmap->width);
		success = false;
	}

	if (!validation_bitmap_format_type_valid_height(bitmap->format, bitmap->type, bitmap->height))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid height %d", bitmap, bitmap->height);
		success = false;
	}

	if (!validation_bitmap_format_type_valid_depth(bitmap->format, bitmap->type, bitmap->depth))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid height %d", bitmap, bitmap->depth);
		success = false;
	}

	if (bitmap->mipmap_count < 0
		|| bitmap->mipmap_count > floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth))))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid mipmap count %d", bitmap, bitmap->mipmap_count);
		success = false;
	}

	if (TEST_BIT(bitmap->flags, _bitmap_linear_bit))
	{
		if (bitmap->mipmap_count != 0 && bitmap->mipmap_count != 1)
		{
			error(_error_silent, "### ERROR linear bitmap @%p (#%dx#%d) should not have mip levels", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (validation_bitmap_format_is_compressed(bitmap->format))
		{
			error(_error_silent, "### ERROR linear bitmap @%p (#%dx#%d) should not be compressed", bitmap, bitmap->width, bitmap->height);
			success = false;
		}
	}

	if (success && import)
	{
		if (bitmap->format != _bitmap_format_a8r8g8b8)
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should be A8R8G8B8", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (!bitmap->base_address)
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) has no pixels", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (bitmap->mipmap_count != 0)
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should have mipmap_count == 0", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should not have _bitmap_compressed_bit set", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (TEST_BIT(bitmap->flags, _bitmap_palettized_bit))
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should not have _bitmap_palettized_bit set", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (TEST_BIT(bitmap->flags, _bitmap_swizzled_bit))
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should not have _bitmap_swizzled_bit set", bitmap, bitmap->width, bitmap->height);
			success = false;
		}
	}

	return success;
}

#define VALIDATE_GESTALT_BLOCK(block) \
	if (gestalt->block.count > k_maximum_custom_gestalt_block_count) \
	{ \
		error(_error_delayed, "validation: custom gestalt %s count %i > %i", #block, gestalt->block.count, k_maximum_custom_gestalt_block_count); \
		goto done; \
	}

#define VALIDATE_SOUND_INDEX(index, block) \
	if (sound->index != NONE && !VALID_INDEX(sound->index, gestalt->block.count)) \
	{ \
		error(_error_delayed, "validation: sound tag %i has invalid %s (%i, %i)", tag_index, #index, sound->index, gestalt->block.count); \
		goto done; \
	}

static bool validate_sound_gestalt(s_sound_cache_file_gestalt_definition const *gestalt)
{
	bool success = false;
	long pitch_range_index;
	long permutation_index;
	long chunk_index;

	VALIDATE_GESTALT_BLOCK(pitch_ranges);
	VALIDATE_GESTALT_BLOCK(permutations);
	VALIDATE_GESTALT_BLOCK(chunks);
	VALIDATE_GESTALT_BLOCK(playback_parameters);
	VALIDATE_GESTALT_BLOCK(scale_parameters);
	VALIDATE_GESTALT_BLOCK(import_names);
	VALIDATE_GESTALT_BLOCK(pitch_range_parameters);
	VALIDATE_GESTALT_BLOCK(custom_playbacks);
	VALIDATE_GESTALT_BLOCK(encoded_pitch_range_permutation_flags);
	VALIDATE_GESTALT_BLOCK(promotions);
	VALIDATE_GESTALT_BLOCK(extra_infos);

	pitch_range_index = 0;
	permutation_index = 0;
	chunk_index = 0;

	for (; pitch_range_index < gestalt->pitch_ranges.count; pitch_range_index++)
	{
		s_cache_file_sound_pitch_range *pitch_range = VALIDATION_BLOCK_GET_ELEMENT(&gestalt->pitch_ranges, pitch_range_index, s_cache_file_sound_pitch_range);
		long i = 0;

		if (pitch_range->first_permutation_index != permutation_index || pitch_range->first_permutation_index + pitch_range->permutation_count > gestalt->permutations.count)
		{
			error(_error_delayed, "validation: permutation index corruption found in pitch_range %i.  (%i != %i) || (%i > %i)",
				pitch_range_index, pitch_range->first_permutation_index, permutation_index, pitch_range->first_permutation_index + pitch_range->permutation_count, gestalt->permutations.count);
			goto done;
		}

		for (; permutation_index < gestalt->permutations.count && i < pitch_range->permutation_count; i++, permutation_index++)
		{
			s_cache_file_sound_permutation *permutation = VALIDATION_BLOCK_GET_ELEMENT(&gestalt->permutations, permutation_index, s_cache_file_sound_permutation);
			long j = 0;

			if (permutation->first_chunk_index != chunk_index || permutation->first_chunk_index + permutation->chunk_count > gestalt->chunks.count)
			{
				error(_error_delayed, "validation: chunk index corruption found permutation %i.  (%i != %i) || (%i > %i)",
					permutation_index, permutation->first_chunk_index, chunk_index, permutation->first_chunk_index + permutation->chunk_count, gestalt->chunks.count);
				goto done;
			}

			if (permutation->import_name_index != NONE && (permutation->import_name_index > gestalt->import_names.count || permutation->import_name_index < 0))
			{
				error(_error_delayed, "validation: import name index is bogus (%i:%i)", permutation_index, permutation->import_name_index);
				goto done;
			}

			for (; chunk_index < gestalt->chunks.count && j < permutation->chunk_count; j++, chunk_index++)
			{
				s_sound_permutation_chunk *chunk = VALIDATION_BLOCK_GET_ELEMENT(&gestalt->chunks, chunk_index, s_sound_permutation_chunk);
				e_shared_resource_database_type type = cache_file_offset_get_shared_type(chunk->file_offset);
				long file_offset = cache_file_offset_make_not_shared(chunk->file_offset);
				s_cache_file_header const *header;
				s_file_extent sound_extent;
				s_file_extent chunk_extent;

				if (type == _shared_resource_database_type_single_player)
				{
					error(_error_delayed, "validation: chunk %i referenced into single_player_shared", chunk_index);
					goto done;
				}

				if (chunk->get_sample_size() % 36 != 0)
				{
					error(_error_delayed, "validation: chunk %i had a sample size that was not a multiple of 36.", chunk_index);
					goto done;
				}

				header = g_local_header;
				if (type != _shared_resource_database_type_none)
				{
					header = &g_shared_headers[type];
				}

				chunk_extent.offset = file_offset;
				chunk_extent.size = chunk->get_sample_size();
				sound_extent.offset = sizeof(long);
				sound_extent.size = header->geometry_data_offset - sizeof(long);

				if (!extent_within(&sound_extent, &chunk_extent))
				{
					error(_error_delayed, "validation: chunk %i was not within the legal part of the cache file (%i, %i) - (%i)", chunk_index, chunk->file_offset, chunk->get_sample_size(), header->geometry_data_offset);
					goto done;
				}
			}
		}
	}

	if (pitch_range_index != gestalt->pitch_ranges.count)
	{
		error(_error_delayed, "did not finish iterating through pitch_ranges.");
		goto done;
	}

	if (permutation_index != gestalt->permutations.count)
	{
		error(_error_delayed, "did not finish iterating through permutations.");
		goto done;
	}

	if (chunk_index != gestalt->chunks.count)
	{
		error(_error_delayed, "did not finish iterating through chunks.");
		goto done;
	}

	for (long i = 0; i < g_local_tags_header->tag_count && i < FIRST_SHARED_TAG_INSTANCE_INDEX; i++)
	{
		cache_file_tag_instance const *instance = &g_local_tags_header->tag_instances[i];

		if (instance->group_tag == SOUND_DEFINITION_TAG)
		{
			long tag_index = instance->tag_index;
			s_cache_file_sound_definition *sound = VALIDATION_TAG_GET(SOUND_DEFINITION_TAG, tag_index, s_cache_file_sound_definition);

			VALIDATE_SOUND_INDEX(playback_index, playback_parameters);
			VALIDATE_SOUND_INDEX(scale_index, scale_parameters);
			VALIDATE_SOUND_INDEX(first_pitch_range_index, pitch_ranges);
			VALIDATE_SOUND_INDEX(first_pitch_range_index, pitch_ranges);
			VALIDATE_SOUND_INDEX(first_pitch_range_index+sound->pitch_range_count-1, pitch_ranges);
			VALIDATE_SOUND_INDEX(promotion_index, promotions);
			VALIDATE_SOUND_INDEX(custom_playback_index, custom_playbacks);
			VALIDATE_SOUND_INDEX(promotion_index, promotions);
			VALIDATE_SOUND_INDEX(extra_info_index, extra_infos);
		}
	}

	success = true;

done:
	return success;
}

static bool validate_bitmaps(s_cache_file_header const *header)
{
	bool success = false;
	long bitmap_count = 0;

	for (long i = FIRST_SHARED_TAG_INSTANCE_INDEX; i < g_local_tags_header->tag_count; i++)
	{
		if (g_local_tags_header->tag_instances[i].group_tag == BITMAP_GROUP_TAG)
		{
			struct bitmap_group *group = VALIDATION_TAG_GET(BITMAP_GROUP_TAG, g_local_tags_header->tag_instances[i].tag_index, struct bitmap_group);

			bitmap_count += group->bitmaps.count;

			if (group->bitmaps.count > k_maximum_bitmaps_per_group)
			{
				error(_error_delayed, "validation: bitmap index %i has too many bitmap_data structs: %i", g_local_tags_header->tag_instances[i].tag_index, group->bitmaps.count);
				goto done;
			}

			if (bitmap_count > k_maximum_simultaneous_bitmaps)
			{
				error(_error_delayed, "validation: bitmap index %i popped max simultaneous bitmap_data limit", g_local_tags_header->tag_instances[i].tag_index);
				goto done;
			}
		}
	}

	for (long i = 0; i < g_local_tags_header->tag_count && i < FIRST_SHARED_TAG_INSTANCE_INDEX; i++)
	{
		if (g_local_tags_header->tag_instances[i].group_tag == BITMAP_GROUP_TAG)
		{
			struct bitmap_group *group = VALIDATION_TAG_GET(BITMAP_GROUP_TAG, g_local_tags_header->tag_instances[i].tag_index, struct bitmap_group);

			bitmap_count += group->bitmaps.count;

			if (group->bitmaps.count > k_maximum_bitmaps_per_group)
			{
				error(_error_delayed, "validation: bitmap %i has too many bitmap_data structs: %i", g_local_tags_header->tag_instances[i].tag_index, group->bitmaps.count);
				goto done;
			}

			if (bitmap_count > k_maximum_simultaneous_bitmaps)
			{
				error(_error_delayed, "validation: bitmap %i popped max simultaneous bitmap_data limit", g_local_tags_header->tag_instances[i].tag_index);
				goto done;
			}

			for (long bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				bitmap_data *bitmap = VALIDATION_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
				e_shared_resource_database_type type;
				s_cache_file_header const *pixels_header;
				s_file_extent pixels_extent;
				s_file_extent bitmap_extent;

				if (!validation_bitmap_verify(bitmap, false))
				{
					error(_error_delayed, "validation: bitmap %i failed bitmap_verify on bitmap_data %i", g_local_tags_header->tag_instances[i].tag_index, bitmap_index);
					goto done;
				}

				type = cache_file_offset_get_shared_type(bitmap->cache_pixels_offset[0]);
				bitmap_extent.offset = cache_file_offset_make_not_shared(bitmap->cache_pixels_offset[0]);

				if (type == _shared_resource_database_type_single_player)
				{
					error(_error_delayed, "validation: bitmap %i bitmap_data %i referenced single_player_shared", g_local_tags_header->tag_instances[i].tag_index, bitmap_index);
					goto done;
				}

				pixels_header = header;
				if (type != _shared_resource_database_type_none)
				{
					pixels_header = &g_shared_headers[type];
				}

				pixels_extent.offset = pixels_header->geometry_data_offset + pixels_header->geometry_data_size;
				pixels_extent.size = pixels_header->tags_offset - pixels_extent.offset;
				bitmap_extent.size = bitmap->pixels_size[0];

				if (!extent_within(&pixels_extent, &bitmap_extent))
				{
					error(_error_delayed, "validation: bitmap %i bitmap_data %i's compressed data is not in a legal part of the cache file!", g_local_tags_header->tag_instances[i].tag_index, bitmap_index);
					goto done;
				}
			}
		}
	}

	success = true;

done:
	return success;
}

bool validate_map_file(map_descriptor *map_descriptor)
{
	match_assert(THIS_FILE, 2677, map_descriptor!=NULL);

	bool success = false;
	s_file_handle file_handle = { NULL };
	s_cache_file_header header;
	byte *tags_buffer = NULL;
	long file_size_high = 0;
	unsigned long file_size_low = 0;
	s_shared_tag_dependency_info dependency_info = { NULL };
	s_cache_file_header shared_header;
	cache_file_tags_header *tags_header;
	cache_file_tags_header *shared_tags_header;
	long absolute_index;
	long shared_sound_gestalt_tag_index;
	long shared_tag_count;

	error(_error_delayed, "validation: validating map \"%S\"", map_descriptor->file_path);

	if (!cache_file_open_handle(map_descriptor->file_path, &header, &file_handle, false))
	{
		error(_error_delayed, "validation: failed to open map file");
		goto cleanup;
	}

	if (!cache_file_header_verify_and_version(&header, "", true, false))
	{
		error(_error_delayed, "validation: header verification failed");
		goto cleanup;
	}

	if (!cache_file_get_size(&file_handle, &file_size_high, &file_size_low))
	{
		error(_error_delayed, "validation: failed to read file size from OS");
		goto cleanup;
	}

	if (file_size_high != 0 || file_size_low < k_minimum_map_file_size || file_size_low > k_maximum_map_file_size)
	{
		error(_error_delayed, "validation: file size is out of bounds");
		goto cleanup;
	}

	if (header.size != file_size_low)
	{
		error(_error_delayed, "validation: header says file size is %d, OS says %d", header.size, file_size_low);
		goto cleanup;
	}

	if (!validate_header_extents(&header))
	{
		error(_error_delayed, "validation: bad extents in cache file header");
		goto cleanup;
	}

	header.total_tags_size = cache_file_round_up_read_size(header.total_tags_size);

	if (!load_shared_headers())
	{
		error(_error_delayed, "validation: failed to read in shared header files.");
		goto cleanup;
	}

	/* as in the game, the shared tags lie below those of the map */
	tags_buffer = (byte *)match_malloc(THIS_FILE, 2745, header.tag_virtual_base_address + header.total_tags_size);

	if (tags_buffer == NULL)
	{
		error(_error_delayed, "validation: failed to allocate memory for tag instances, size %d", header.total_tags_size);
		goto cleanup;
	}

	if (!cache_file_blocking_read_from_file(&file_handle, NONE, header.tags_offset, cache_file_round_up_read_size(header.tags_header_size), offset_pointer(tags_buffer, header.tag_virtual_base_address), true))
	{
		error(_error_delayed, "validation: failed to read tag instances");
		goto cleanup;
	}

	if (!cache_file_blocking_read_from_file(&file_handle, NONE, header.tags_offset + header.tags_header_size, cache_file_round_up_read_size(header.tag_data_size), offset_pointer(tags_buffer, header.tag_virtual_base_address - header.tag_data_size + header.total_tags_size), true))
	{
		error(_error_delayed, "validation: failed to read tag data");
		goto cleanup;
	}

	tags_header = (cache_file_tags_header *)offset_pointer(tags_buffer, header.tag_virtual_base_address);

	if (!validate_tags_header(&header, tags_header))
	{
		error(_error_delayed, "validation: tags_header is bogus");
		goto cleanup;
	}

	tags_header->tag_groups = (s_cache_file_tag_group *)offset_pointer(tags_buffer, header.tag_virtual_base_address + sizeof(cache_file_tags_header));
	tags_header->tag_instances = (cache_file_tag_instance *)offset_pointer(tags_buffer, header.tag_virtual_base_address + tags_header->tag_group_count * sizeof(s_cache_file_tag_group) + sizeof(cache_file_tags_header));

	if (tags_header->scenario_tag_index == NONE)
	{
		error(_error_delayed, "validation: scenario tag index is NONE");
		goto cleanup;
	}

	absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tags_header->scenario_tag_index);

	if (!IN_RANGE(absolute_index, 0, tags_header->tag_count - 1))
	{
		error(_error_delayed, "validation: bad scenario tag index");
		goto cleanup;
	}

	if (absolute_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
	{
		error(_error_delayed, "validation: scenario tag must not be a shared tag");
		goto cleanup;
	}

	cache_file_tag_instance *instance = &tags_header->tag_instances[absolute_index];

	if (instance->group_tag != SCENARIO_GROUP_TAG)
	{
		error(_error_delayed, "validation: scenario tag index doesn't point to a scenario tag");
		goto cleanup;
	}

	s_file_extent tag_data_extent;
	s_file_extent scenario_extent;

	scenario_extent.offset = instance->offset_from_base_address;
	scenario_extent.size = sizeof(struct scenario);
	tag_data_extent.offset = header.tags_header_size + header.tag_virtual_base_address;
	tag_data_extent.size = header.tag_data_size;

	if (!extent_within(&tag_data_extent, &scenario_extent))
	{
		error(_error_delayed, "validation: scenario tag isn't inside tag data");
		goto cleanup;
	}

	if (tags_header->game_globals_tag_index == NONE)
	{
		error(_error_delayed, "validation: game globals tag index is NONE");
		goto cleanup;
	}

	absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tags_header->game_globals_tag_index);

	if (!IN_RANGE(absolute_index, 0, tags_header->tag_count - 1))
	{
		error(_error_delayed, "validation: bad game globals tag index");
		goto cleanup;
	}

	if (absolute_index < FIRST_SHARED_TAG_INSTANCE_INDEX)
	{
		error(_error_delayed, "validation: game globals must be a shared tag");
		goto cleanup;
	}

	if (tags_header->tag_instances[absolute_index].group_tag != GAME_GLOBALS_DEFINITION_TAG)
	{
		error(_error_delayed, "validation: game globals tag index doesn't point to a game globals tag");
		goto cleanup;
	}

	if (header.custom_sound_gestalt_index != NONE)
	{
		absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(header.custom_sound_gestalt_index);

		if (!IN_RANGE(absolute_index, 0, tags_header->tag_count - 1))
		{
			error(_error_delayed, "validation: bad custom sound gestalt tag index");
			goto cleanup;
		}

		if (absolute_index >= FIRST_SHARED_TAG_INSTANCE_INDEX)
		{
			error(_error_delayed, "validation: custom sound gestalt must not be a shared tag");
			goto cleanup;
		}

		if (tags_header->tag_instances[absolute_index].group_tag != SOUND_CACHE_FILE_GESTALT_TAG)
		{
			error(_error_delayed, "validation: custom sound gestalt tag index doesn't point to a sound gestalt tag");
			goto cleanup;
		}
	}

	shared_tags_header = (cache_file_tags_header *)tags_buffer;

	if (!load_shared_tag_instances(&shared_header, &dependency_info, shared_tags_header, header.tag_virtual_base_address))
	{
		csmemset(&dependency_info, 0, sizeof(dependency_info));
		error(_error_delayed, "validation: failed to load multiplayer shared tag instances");
		goto cleanup;
	}

	shared_tags_header->tag_groups = (s_cache_file_tag_group *)offset_pointer(tags_buffer, sizeof(cache_file_tags_header));
	shared_tags_header->tag_instances = (cache_file_tag_instance *)offset_pointer(tags_buffer, shared_tags_header->tag_group_count * sizeof(s_cache_file_tag_group) + sizeof(cache_file_tags_header));

	if (!validate_shared_tags(shared_tags_header, tags_header, &dependency_info))
	{
		error(_error_delayed, "validation: this cache file is missing dependencies for some of the shared tags it references");
		goto cleanup;
	}

	if (!validate_tags(tags_header, shared_tags_header, &header))
	{
		error(_error_delayed, "validation: failed to verify tags");
		goto cleanup;
	}

	g_local_tags_extent.offset = header.tag_virtual_base_address;
	g_tags_base_address = tags_buffer;
	g_local_tags_header = tags_header;
	g_shared_tags_header = shared_tags_header;
	g_local_tags_extent.size = header.total_tags_size;
	g_shared_tags_extent.offset = 0;
	g_shared_tags_extent.size = shared_header.total_tags_size;

	shared_sound_gestalt_tag_index = NONE;
	shared_tag_count = shared_tags_header->tag_count;
	g_local_header = &header;

	for (long i = FIRST_SHARED_TAG_INSTANCE_INDEX; i < shared_tag_count; i++)
	{
		if (shared_tags_header->tag_instances[i].group_tag == SOUND_CACHE_FILE_GESTALT_TAG)
		{
			shared_sound_gestalt_tag_index = shared_tags_header->tag_instances[i].tag_index;
			match_assert(THIS_FILE, 2964, DATUM_INDEX_TO_ABSOLUTE_INDEX(shared_sound_gestalt_tag_index)==i);

			if (!IN_RANGE(i, 0, tags_header->tag_count - 1))
			{
				error(_error_delayed, "validation: sound gestalt tag index 0x%08x is out of range for this map file", shared_sound_gestalt_tag_index);
			}

			if (tags_header->tag_instances[i].group_tag != SOUND_CACHE_FILE_GESTALT_TAG)
			{
				error(_error_delayed, "validation: sound gestalt tag index 0x%08x doesn't point to a sound gestalt tag; verify that you built the map using the correct shared.map", shared_sound_gestalt_tag_index);
				goto cleanup;
			}

			if (tags_header->tag_instances[i].tag_index != shared_sound_gestalt_tag_index)
			{
				error(_error_delayed, "validation: sound gestalt tag at index %d has invalid index 0x%08x, expected 0x%08x", i, tags_header->tag_instances[i].tag_index, shared_sound_gestalt_tag_index);
				goto cleanup;
			}

			break;
		}
	}

	if (shared_sound_gestalt_tag_index == NONE)
	{
		error(_error_delayed, "validation: custom map did not reference shared sound gestalt.  That's Bogus.");
		goto cleanup;
	}

	if (header.custom_sound_gestalt_index != NONE)
	{
		if (!validate_sound_gestalt(VALIDATION_TAG_GET(SOUND_CACHE_FILE_GESTALT_TAG, header.custom_sound_gestalt_index, s_sound_cache_file_gestalt_definition)))
		{
			error(_error_delayed, "validation: custom sound gestalt is fonky.");
			goto cleanup;
		}
	}

	if (!validate_bitmaps(&header))
	{
		error(_error_delayed, "validation: found a bogus texture.");
		goto cleanup;
	}

	struct scenario *scenario = VALIDATION_TAG_GET(SCENARIO_GROUP_TAG, tags_header->scenario_tag_index, struct scenario);

	if (scenario == NULL)
	{
		error(_error_delayed, "validation: metadata: failed to get scenario tag");
		goto cleanup;
	}

	s_scenario_level_data *level_data = VALIDATION_BLOCK_GET_ELEMENT(&scenario->level_data, 0, s_scenario_level_data);

	if (level_data == NULL)
	{
		error(_error_delayed, "validation: metadata: failed to get level data from scenario");
		goto cleanup;
	}

	s_multiplayer_ui_level_definition *level_definition = VALIDATION_BLOCK_GET_ELEMENT(&level_data->multiplayer_levels, 0, s_multiplayer_ui_level_definition);

	if (level_definition == NULL)
	{
		error(_error_delayed, "validation: metadata: failed to get level definition from level data");
		goto cleanup;
	}

	csmemcpy(map_descriptor->maximum_teams, level_definition->maximum_teams, sizeof(map_descriptor->maximum_teams));
	csmemset(map_descriptor->name, 0, sizeof(map_descriptor->name));
	csmemset(map_descriptor->description, 0, sizeof(map_descriptor->description));
	wcsncpy_s(map_descriptor->name, level_definition->name[_language_english], NUMBEROF(map_descriptor->name));

	if (!wchar_string_is_valid_utf16(map_descriptor->name) || wchar_string_has_special_character(map_descriptor->name) || wcsstr(map_descriptor->name, L"|") != NULL)
	{
		error(_error_delayed, "validation: metadata: map name is invalid");
		goto cleanup;
	}

	for (long i = 0; i < k_language_count; i++)
	{
		wchar_string_escape(map_descriptor->description[i], NUMBEROF(map_descriptor->description[i]), level_definition->description[i], NUMBEROF(level_definition->description[i]));

		if (!wchar_string_is_valid_utf16(map_descriptor->description[i]) || wchar_string_has_special_character(map_descriptor->description[i]))
		{
			error(_error_delayed, "validation: metadata: map description is invalid");
			goto cleanup;
		}
	}

	if (level_definition->bitmap.index != NONE)
	{
		struct bitmap_group *group = VALIDATION_TAG_GET(BITMAP_GROUP_TAG, level_definition->bitmap.index, struct bitmap_group);

		if (group == NULL)
		{
			error(_error_delayed, "validation: metadata: failed to get thumbnail bitmap group; level definition says there is a thumbnail");
			goto cleanup;
		}

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap = VALIDATION_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);

			if (bitmap == NULL)
			{
				error(_error_delayed, "validation: metadata: failed to get first bitmap from thumbnail bitmap group; bitmap group says there is at least one bitmap");
				goto cleanup;
			}

			map_descriptor->compressed_thumbnail = new bitmap_data;

			if (map_descriptor->compressed_thumbnail)
			{
				*map_descriptor->compressed_thumbnail = *bitmap;
				map_descriptor->compressed_thumbnail->usage = _bitmap_cache_usage_environment_lightmap;
				map_descriptor->compressed_thumbnail->base_address = new byte[cache_file_round_up_read_size(map_descriptor->compressed_thumbnail->pixels_size[0])];

				if (map_descriptor->compressed_thumbnail->base_address)
				{
					bool bSuccess = cache_file_blocking_read_from_file(
						&file_handle,
						map_descriptor->compressed_thumbnail->tag_index,
						map_descriptor->compressed_thumbnail->cache_pixels_offset[0],
						cache_file_round_up_read_size(map_descriptor->compressed_thumbnail->pixels_size[0]),
						map_descriptor->compressed_thumbnail->base_address,
						true);

					match_assert(THIS_FILE, 3110, bSuccess);

					if (!bSuccess)
					{
						delete[] (byte *)map_descriptor->compressed_thumbnail->base_address;
						delete map_descriptor->compressed_thumbnail;
						map_descriptor->compressed_thumbnail = NULL;
					}
				}
				else
				{
					delete map_descriptor->compressed_thumbnail;
					map_descriptor->compressed_thumbnail = NULL;
				}
			}
		}
	}

	if (!validate_mopp_codes(&header))
	{
		error(_error_delayed, "validation: invalid Havok MOPP data");
		goto cleanup;
	}

	success = true;

cleanup:
	if (dependency_info.header)
	{
		match_free(THIS_FILE, 3145, dependency_info.header);
		csmemset(&dependency_info, 0, sizeof(dependency_info));
	}

	if (tags_buffer)
	{
		match_free(THIS_FILE, 3151, tags_buffer);
	}

	if (file_handle.handle)
	{
		cache_file_close_handle(&file_handle);
	}

	if (g_shared_tag_data)
	{
		delete[] g_shared_tag_data;
		g_shared_tag_data = NULL;
	}

	g_tags_base_address = NULL;
	g_local_tags_header = NULL;
	g_shared_tags_header = NULL;
	csmemset(&g_local_tags_extent, 0, sizeof(g_local_tags_extent));
	csmemset(&g_shared_tags_extent, 0, sizeof(g_shared_tags_extent));
	g_local_header = NULL;

	return success;
}
