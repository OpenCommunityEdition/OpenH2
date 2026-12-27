/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_scenario_palette.h"

#include "math/real_math.h"
#include "memory/array.h"
#include "objects/object_placement.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_save.h"
#include "sapien/scenario_block_field_extractor.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"
#include "toolbox/array_helpers.h"
#include "toolbox/tag_helpers.h"

#include <map>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_scenario_palette.cpp"

// the std::fill below is not the one of int but that of an unnamed enumeration, which block_list_view_node uses as well: this name is made up
enum
{
	k_no_block_element_references = 0
};

/* ---------- prototypes */

__int64 editor_get_max_element_size(tag_block_definition const *definition);
void tag_block_references_iterate(long tag_index, tag_block *referenced_block, void (*proc)(tag_field const *field, void *address, tag_block *referenced_block, long tag_index, void *context), void *context);

static void count_block_element_reference(tag_field const *field, void *address, tag_block *referenced_block, long tag_index, void *context);

/* ---------- globals */

static std::map<tag_block_definition const *, __int64> max_element_sizes;

/* ---------- code */

void editor_delete_palette_entry(tag_block *block, long index, long tag_index)
{
	bit_vector deleted_items(block->count);

	deleted_items.set_flag(index, true);
	editor_delete_block_elements(tag_index, block, deleted_items);
}

void editor_reorder_block_elements(long tag_index, tag_block *block, long const *old_index_to_new_index_map, long count)
{
	e_object_type object_type;

	tag_block_indexes_adjust(tag_index, block, (long *)old_index_to_new_index_map, count);
	object_type = object_type_from_block(block);

	if (object_type != NONE)
	{
		object_placement_reindex_scenario_datums(object_type, (long *)old_index_to_new_index_map, count);
	}
}

void editor_delete_block_elements(long tag_index, tag_block *block, bit_vector const &deleted_items)
{
	match_line_base(29);

	if (deleted_items.first_set_flag() != NONE)
	{
		match_assert(THIS_FILE, __LINE__Var + 3, deleted_items.size()==block->count);

		tag_block_delete_elements_and_adjust_indexes(tag_index, block, deleted_items.get_bits_direct());

		e_object_type object_type = object_type_from_block(block);

		if (object_type != NONE)
		{
			array_template<long> index_buffer;

			index_buffer.resize(deleted_items.size());
			build_old_to_new_index_map(deleted_items.get_bits_direct(), index_buffer.get_elements(), index_buffer.size());
			object_placement_reindex_scenario_datums(object_type, index_buffer.get_elements(), index_buffer.size());
		}

		editor_set_modified(tag_index, true);
	}
}

static void count_block_element_reference(tag_field const *field, void *address, tag_block *referenced_block, long tag_index, void *context)
{
	match_line_base(58);

	match_assert(THIS_FILE, __LINE__Var + 1, context);

	long block_index = tag_field_get_block_index(field, address);
	dynamic_array_wrapper<long> &block_element_references = *(dynamic_array_wrapper<long> *)context;

	if (IN_RANGE(block_index, 0, block_element_references.size() - 1))
	{
		block_element_references[block_index]++;
	}
}

void editor_get_block_element_references(long tag_index, tag_block *block, dynamic_array_wrapper<long> *out_block_element_references)
{
	match_line_base(75);

	match_assert(THIS_FILE, __LINE__Var + 1, out_block_element_references);

	out_block_element_references->resize(block->count);
	std::fill(out_block_element_references->begin(), out_block_element_references->end(), k_no_block_element_references);
	tag_block_references_iterate(tag_index, block, count_block_element_reference, out_block_element_references);
}

__int64 editor_get_max_element_size(tag_block_definition const *definition)
{
	__int64 &size = max_element_sizes[definition];

	if (!size)
	{
		size = tag_block_get_max_element_size(definition);
	}

	return size;
}
