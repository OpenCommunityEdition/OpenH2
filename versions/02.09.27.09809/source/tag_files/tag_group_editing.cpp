/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"

#include <malloc.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_group_editing.cpp"

enum
{
	k_maximum_string_id_length = 127
};

/* ---------- types */

/* called for every field that refers to elements of a block */
typedef void (*block_reference_proc)(tag_field const *field, void *address, tag_block *block, long element_index, void *context);

struct s_block_index_adjustment
{
	long const *new_indexes;
	long count;
};

/* ---------- prototypes */

static tag_block *tag_block_index_resolve_recursive(tag_block *block, tag_field const *field, void const *block_index_reference);
static tag_block *tag_block_index_resolve_recursive_with_reference(tag_block *block, tag_field const *field, void const *block_index_reference, tag_block *parent_block, long depth, long *reference_depth, long *best_depth, bool *found_reference);
static void tag_block_references_iterate_recursive(tag_block *block, long tag_index, tag_block *referenced_block, block_reference_proc proc, void *context, bool inside_parent_element, bool *found_block, bool *block_exists_in_tag);
void tag_block_references_iterate(long tag_index, tag_block *referenced_block, block_reference_proc proc, void *context);
static void adjust_block_reference(tag_field const *field, void *address, tag_block *block, long element_index, void *context);
static byte *tag_block_get_element_address(tag_block const *block, long element_index);

/* ---------- public code */

tag_block *tag_block_index_resolve(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address)
{
	if ((field->type == _field_char_block_index_custom_search || field->type == _field_short_block_index_custom_search || field->type == _field_long_block_index_custom_search) && field->definition)
	{
		match_assert(THIS_FILE, 48, parent_element_address<=block_index_reference);

		return ((s_block_index_custom_search_definition const *)field->definition)->search(tag_index, field, block_index_reference, parent_element_address);
	}

	return tag_block_index_resolve_recursive(tag_get_root_block(tag_index), field, block_index_reference);
}

tag_block *tag_block_index_resolve_with_reference(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address, tag_block *parent_block)
{
	long index_levels_down;
	long last_level_down;
	bool found_index;

	if ((field->type == _field_char_block_index_custom_search || field->type == _field_short_block_index_custom_search || field->type == _field_long_block_index_custom_search) && field->definition)
	{
		return ((s_block_index_custom_search_definition const *)field->definition)->search(tag_index, field, block_index_reference, parent_element_address);
	}

	index_levels_down = 0;
	last_level_down = NONE;
	found_index = false;

	return tag_block_index_resolve_recursive_with_reference(tag_get_root_block(tag_index), field, block_index_reference, parent_block, 0, &index_levels_down, &last_level_down, &found_index);
}

void tag_block_indexes_adjust(long tag_index, tag_block *block, long *new_indexes, long count)
{
	s_block_index_adjustment adjust_context = { new_indexes, count };

	tag_block_references_iterate(tag_index, block, adjust_block_reference, &adjust_context);
}

void tag_block_references_iterate(long tag_index, tag_block *referenced_block, block_reference_proc proc, void *context)
{
	tag_block *root_block = tag_get_root_block(tag_index);
	bool found_block = false;
	bool block_exists_in_tag = false;

	tag_block_references_iterate_recursive(root_block, tag_index, referenced_block, proc, context, false, &found_block, &block_exists_in_tag);
	match_assert(THIS_FILE, 119, found_block || !block_exists_in_tag);
}

bool tag_block_reorder_elements(tag_block *in_block, long const *old_block_index_to_new_block_index_map, long count)
{
	bool success = false;
	unsigned long *used_indexes;

	match_assert(THIS_FILE, 132, in_block);
	match_assert(THIS_FILE, 133, old_block_index_to_new_block_index_map || in_block->count==0);
	match_assert(THIS_FILE, 134, count==in_block->count);

	used_indexes = (unsigned long *)match_malloc(THIS_FILE, 138, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long));
	if (used_indexes != NULL)
	{
		long index;

		/* the map has to be a permutation */
		success = true;
		csmemset(used_indexes, 0, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(long));
		for (index = 0; index < count; index++)
		{
			long new_index = old_block_index_to_new_block_index_map[index];

			if (!IN_RANGE(new_index, 0, count - 1) || BIT_VECTOR_TEST_FLAG(used_indexes, new_index))
			{
				success = false;
				break;
			}

			BIT_VECTOR_SET_FLAG(used_indexes, new_index, true);
		}

		match_free(THIS_FILE, 160, used_indexes);

		if (success)
		{
			success = false;

			long element_size = in_block->definition->current_field_set->element_size;
			byte *new_elements = (byte *)match_malloc(THIS_FILE, 170, count * element_size);

			if (new_elements != NULL)
			{
				for (index = 0; index < count; index++)
				{
					long new_index = old_block_index_to_new_block_index_map[index];

					csmemcpy(new_elements + new_index * element_size, tag_block_get_element(in_block, index), element_size);
				}

				csmemcpy(in_block->address, new_elements, count * element_size);
				success = true;
				match_free(THIS_FILE, 186, new_elements);
			}
		}
	}

	return success;
}

long tag_block_insert_element_and_adjust_indexes(long tag_index, tag_block *block, long index)
{
	long new_element_index;

	match_assert(THIS_FILE, 198, tag_index!=NONE);
	match_assert(THIS_FILE, 199, block);

	new_element_index = tag_block_insert_element(block, index);
	if (new_element_index != NONE)
	{
		long old_count = block->count - 1;
		long *new_indexes = (long *)_alloca(old_count * sizeof(long));

		for (long old_index = 0; old_index < old_count; old_index++)
		{
			new_indexes[old_index] = old_index + (old_index >= new_element_index);
		}

		tag_block_indexes_adjust(tag_index, block, new_indexes, old_count);
	}

	return new_element_index;
}

void tag_block_delete_elements_and_adjust_indexes(long tag_index, tag_block *block, unsigned long const *deleted_items_bit_vector)
{
	long count;
	long *new_indexes;
	long deleted_count;

	match_assert(THIS_FILE, 224, tag_index!=NONE);
	match_assert(THIS_FILE, 225, block);
	match_assert(THIS_FILE, 226, deleted_items_bit_vector || block->count==0);

	count = block->count;
	new_indexes = (long *)_alloca(count * sizeof(long));

	deleted_count = 0;
	for (long index = 0; index < count; index++)
	{
		if (BIT_VECTOR_TEST_FLAG(deleted_items_bit_vector, index))
		{
			deleted_count++;
			new_indexes[index] = NONE;
		}
		else
		{
			new_indexes[index] = index - deleted_count;
		}
	}

	tag_block_indexes_adjust(tag_index, block, new_indexes, count);
	tag_block_delete_elements(block, deleted_items_bit_vector);
}

void tag_block_delete_element_and_adjust_indexes(long tag_index, tag_block *block, long index)
{
	long count;
	long *new_indexes;
	long deleted_count;

	match_assert(THIS_FILE, 264, tag_index!=NONE);
	match_assert(THIS_FILE, 265, block);
	match_assert(THIS_FILE, 266, index>=0&&index<block->count);

	count = block->count;
	new_indexes = (long *)_alloca(count * sizeof(long));

	deleted_count = 0;
	for (long old_index = 0; old_index < count; old_index++)
	{
		if (index == old_index)
		{
			deleted_count++;
			new_indexes[old_index] = NONE;
		}
		else
		{
			new_indexes[old_index] = old_index - deleted_count;
		}
	}

	tag_block_indexes_adjust(tag_index, block, new_indexes, count);
	tag_block_delete_element(block, index);
}

void tag_block_delete_all_elements_and_adjust_indexes(long tag_index, tag_block *block)
{
	long count;
	long *new_indexes;

	match_assert(THIS_FILE, 304, tag_index!=NONE);
	match_assert(THIS_FILE, 305, block);

	count = block->count;
	new_indexes = (long *)_alloca(count * sizeof(long));
	csmemset(new_indexes, NONE, count * sizeof(long));

	tag_block_indexes_adjust(tag_index, block, new_indexes, count);
	tag_block_delete_all_elements(block);
}

/* ---------- private code */

static byte *tag_block_get_element_address(tag_block const *block, long element_index)
{
	return (byte *)block->address + element_index * block->definition->current_field_set->element_size;
}

/* The block that a reference means is the one inside the same element as the reference. */
static void tag_block_references_iterate_recursive(tag_block *block, long tag_index, tag_block *referenced_block, block_reference_proc proc, void *context, bool inside_parent_element, bool *found_block, bool *block_exists_in_tag)
{
	long element_size = block->definition->current_field_set->element_size;

	for (long element_index = 0; element_index < block->count; element_index++)
	{
		byte *element = tag_block_get_element_address(block, element_index);
		bool parent_element = inside_parent_element ||
			(!*found_block && IN_RANGE((byte *)referenced_block, element, element + element_size));
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, element);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_char_block_index_custom_search);
		tag_field_scan_state_add_field_type(&state, _field_short_block_index_custom_search);
		tag_field_scan_state_add_field_type(&state, _field_long_block_index_custom_search);
		if (parent_element)
		{
			tag_field_scan_state_add_field_type(&state, _field_char_block_index);
			tag_field_scan_state_add_field_type(&state, _field_short_block_index);
			tag_field_scan_state_add_field_type(&state, _field_long_block_index);
			tag_field_scan_state_add_field_type(&state, _field_long_block_flags);
			tag_field_scan_state_add_field_type(&state, _field_word_block_flags);
			tag_field_scan_state_add_field_type(&state, _field_byte_block_flags);
		}

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
			case _field_block:
				if (referenced_block == state.address)
				{
					*block_exists_in_tag = true;
				}
				tag_block_references_iterate_recursive((tag_block *)state.address, tag_index, referenced_block, proc, context, parent_element, found_block, block_exists_in_tag);
				break;
			case _field_long_block_flags:
			case _field_word_block_flags:
			case _field_byte_block_flags:
			case _field_char_block_index:
			case _field_short_block_index:
			case _field_long_block_index:
				if (parent_element && tag_field_matches_block_definition(state.field, referenced_block->definition))
				{
					proc(state.field, state.address, block, element_index, context);
				}
				break;
			case _field_char_block_index_custom_search:
			case _field_short_block_index_custom_search:
			case _field_long_block_index_custom_search:
				if (tag_field_matches_block_definition(state.field, referenced_block->definition) &&
					tag_block_index_resolve_with_reference(tag_index, state.field, state.address, element, block) == referenced_block)
				{
					proc(state.field, state.address, block, element_index, context);
				}
				break;
			}
		}

		*found_block = *found_block || parent_element;
	}
}

static void adjust_block_reference(tag_field const *field, void *address, tag_block *block, long element_index, void *context)
{
	s_block_index_adjustment const *adjustment = (s_block_index_adjustment const *)context;

	match_assert(THIS_FILE, 441, context);

	switch (tag_field_get_base_type(field))
	{
	case _tag_field_type_block_index:
	case _tag_field_type_custom_block_index:
	{
		long index = tag_field_get_block_index(field, address);
		long new_index = NONE;

		if (VALID_INDEX(index, adjustment->count))
		{
			new_index = adjustment->new_indexes[index];
		}

		tag_field_set_block_index(field, address, new_index);
		break;
	}
	case _tag_field_type_flags:
	{
		unsigned long flags = tag_field_get_flags(field, address);
		unsigned long new_flags = 0;

		for (long index = 0; index < adjustment->count; index++)
		{
			if (TEST_FLAG(flags, index) && adjustment->new_indexes[index] != NONE)
			{
				new_flags |= FLAG(adjustment->new_indexes[index]);
			}
		}

		tag_field_set_flags(field, address, new_flags);
		break;
	}
	default:
		match_vassert(THIS_FILE, 480, false, "invalid block reference type");
	}
}

static tag_block *tag_block_index_resolve_recursive(tag_block *block, tag_field const *field, void const *block_index_reference)
{
	tag_block *result = NULL;
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		bool found_reference = false;
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
			tag_block_get_element_address(block, element_index));
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_char_block_index);
		tag_field_scan_state_add_field_type(&state, _field_short_block_index);
		tag_field_scan_state_add_field_type(&state, _field_long_block_index);

		while (tag_field_scan(&state) && !result)
		{
			switch (state.field->type)
			{
				case _field_block:
					if (state.field->definition == field->definition)
					{
						result = (tag_block *)state.address;
					}
					else
					{
						result = tag_block_index_resolve_recursive((tag_block *)state.address, field, block_index_reference);
					}
					break;
				case _field_char_block_index:
				case _field_short_block_index:
				case _field_long_block_index:
					if (state.address == block_index_reference)
					{
						found_reference = true;
					}
					break;
			}
		}

		if (found_reference && result)
		{
			break;
		}
	}

	return result;
}

static tag_block *tag_block_index_resolve_recursive_with_reference(tag_block *block, tag_field const *field, void const *block_index_reference, tag_block *parent_block, long depth, long *reference_depth, long *best_depth, bool *found_reference)
{
	tag_block *result = NULL;

	if (block->address)
	{
		long element_index = block->count;

		if (!*found_reference)
		{
			for (element_index = 0; element_index < block->count; element_index++)
			{
				tag_field_scan_state state;

				tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
					tag_block_get_element_address(block, element_index));
				tag_field_scan_state_add_field_type(&state, _field_block);
				tag_field_scan_state_add_field_type(&state, _field_char_block_index);
				tag_field_scan_state_add_field_type(&state, _field_short_block_index);
				tag_field_scan_state_add_field_type(&state, _field_long_block_index);

				while (!*found_reference && tag_field_scan(&state))
				{
					switch (state.field->type)
					{
						case _field_block:
						{
							tag_block *child_block = (tag_block *)state.address;

							if (parent_block && parent_block == child_block)
							{
								(*reference_depth)++;
								*found_reference = true;
							}
							else
							{
								(*reference_depth)++;
								result = tag_block_index_resolve_recursive_with_reference(child_block, field, block_index_reference, parent_block, depth + 1, reference_depth, best_depth, found_reference);
								(*reference_depth)--;
							}
							break;
						}
						case _field_char_block_index:
						case _field_short_block_index:
						case _field_long_block_index:
							if (state.address == block_index_reference)
							{
								*found_reference = true;
							}
							break;
					}
				}

				if (*found_reference)
				{
					break;
				}
			}
		}

		match_assert(THIS_FILE, 605, element_index>=0 && element_index<=block->count);

		if (*found_reference && !result && element_index != block->count)
		{
			tag_field_scan_state state;

			tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
				tag_block_get_element_address(block, element_index));
			tag_field_scan_state_add_field_type(&state, _field_block);

			while (tag_field_scan(&state) && !result)
			{
				if (state.field->type == _field_block)
				{
					if (state.field->definition == field->definition && *reference_depth > *best_depth)
					{
						result = (tag_block *)state.address;
						*best_depth = *reference_depth;
					}
					else
					{
						result = tag_block_index_resolve_recursive_with_reference((tag_block *)state.address, field, block_index_reference, parent_block, depth + 1, reference_depth, best_depth, found_reference);
					}
				}
			}
		}

		*reference_depth = MIN(*reference_depth, depth);
	}

	return result;
}

/* ---------- fields */

void *tag_field_copy(tag_field const *field, void *field_address, void const *new_value)
{
	switch (field->type)
	{
	case _field_block:
		tag_block_resize((tag_block *)field_address, 0);
		duplicate_recursive_tag_block_elements((tag_block const *)new_value, (tag_block *)field_address);
		break;
	case _field_data:
	{
		tag_data const *source_data = (tag_data const *)new_value;
		tag_data *destination_data = (tag_data *)field_address;

		if (source_data->address && tag_data_resize(destination_data, source_data->size))
		{
			csmemcpy(destination_data->address, source_data->address, source_data->size);
		}
		break;
	}
	case _field_tag_reference:
	{
		tag_reference const *source_reference = (tag_reference const *)new_value;
		tag_reference *destination_reference = (tag_reference *)field_address;

		tag_reference_set(destination_reference, source_reference->group_tag, source_reference->name);
		destination_reference->index = source_reference->index;
		break;
	}
	case _field_struct:
		match_halt(THIS_FILE, 688);
		break;
	default:
		csmemcpy(field_address, new_value, tag_field_size(field));
		break;
	}

	return field_address;
}

bool tag_field_matches_block_definition(tag_field const *field, tag_block_definition const *block_definition)
{
	bool result;

	match_assert(THIS_FILE, 703, field);
	match_assert(THIS_FILE, 704, block_definition);

	result = false;
	switch (field->type)
	{
	case _field_long_block_flags:
	case _field_word_block_flags:
	case _field_byte_block_flags:
	case _field_char_block_index:
	case _field_short_block_index:
	case _field_long_block_index:
		result = field->definition == block_definition;
		break;
	case _field_char_block_index_custom_search:
	case _field_short_block_index_custom_search:
	case _field_long_block_index_custom_search:
	{
		s_block_index_custom_search_definition const *definition = (s_block_index_custom_search_definition const *)field->definition;

		if (definition)
		{
			result = definition->match(field, block_definition);
		}
		break;
	}
	default:
		match_vassert(THIS_FILE, 733, false, "tried to match a block_definition to a non-block-index field");
	}

	return result;
}

long tag_field_get_block_index(tag_field const *field, void const *address)
{
	long index;

	match_assert(THIS_FILE, 743, address);

	index = NONE;
	switch (field->type)
	{
	case _field_char_block_index:
	case _field_char_block_index_custom_search:
		index = *(char const *)address;
		break;
	case _field_short_block_index:
	case _field_short_block_index_custom_search:
		index = *(short const *)address;
		break;
	case _field_long_block_index:
	case _field_long_block_index_custom_search:
		index = *(long const *)address;
		break;
	default:
		match_vassert(THIS_FILE, 764, false, "tried to get the index of a non-block-index field");
	}

	return index;
}

void tag_field_set_block_index(tag_field const *field, void *address, long index)
{
	match_assert(THIS_FILE, 775, address);

	switch (field->type)
	{
	case _field_char_block_index:
	case _field_char_block_index_custom_search:
		if (index == NONE || (index >= 0 && index <= CHAR_MAX))
		{
			*(char *)address = (char)index;
		}
		else
		{
			match_vassert(THIS_FILE, 789, false, "index out of bounds for a char block index");
		}
		break;
	case _field_short_block_index:
	case _field_short_block_index_custom_search:
		if (index == NONE || (index >= 0 && index <= SHORT_MAX))
		{
			*(short *)address = (short)index;
		}
		else
		{
			match_vassert(THIS_FILE, 804, false, "index out of bounds for a short block index");
		}
		break;
	case _field_long_block_index:
	case _field_long_block_index_custom_search:
		if (index == NONE || index >= 0)
		{
			*(long *)address = index;
		}
		else
		{
			match_vassert(THIS_FILE, 818, false, "index out of bounds for a long block index");
		}
		break;
	default:
		match_vassert(THIS_FILE, 824, false, "tried to set the index on a non-block-index field");
	}
}

long tag_field_get_enum(tag_field const *field, void const *address)
{
	long value;

	match_assert(THIS_FILE, 834, address);

	value = NONE;
	switch (field->type)
	{
	case _field_char_enum:
		value = *(byte const *)address;
		break;
	case _field_enum:
		value = *(word const *)address;
		break;
	case _field_long_enum:
		value = *(long const *)address;
		break;
	default:
		match_vassert(THIS_FILE, 852, false, "tried to get the enum of a non-enum field");
	}

	return value;
}

void tag_field_set_enum(tag_field const *field, void *address, long new_value)
{
	match_assert(THIS_FILE, 863, address);

	switch (field->type)
	{
	case _field_char_enum:
		match_assert(THIS_FILE, 868, IN_RANGE(new_value, 0, UNSIGNED_CHAR_MAX));
		*(byte *)address = (byte)new_value;
		break;
	case _field_enum:
		match_assert(THIS_FILE, 873, IN_RANGE(new_value, 0, UNSIGNED_SHORT_MAX));
		*(word *)address = (word)new_value;
		break;
	case _field_long_enum:
		*(long *)address = new_value;
		break;
	default:
		match_vassert(THIS_FILE, 882, false, "tried to set the enum of a non-enum field");
	}
}

long tag_field_max_string_size(tag_field const *field)
{
	long size = NONE;

	switch (field->type)
	{
	case _field_string:
		size = TAG_STRING_LENGTH;
		break;
	case _field_long_string:
		size = TAG_FILE_NAME_LENGTH;
		break;
	case _field_string_id:
		size = k_maximum_string_id_length;
		break;
	case _field_old_string_id:
		size = k_maximum_string_id_length;
		break;
	}

	return size;
}

void tag_field_get_string(tag_field const *field, void const *address, char *out_string, long out_string_size)
{
	match_assert(THIS_FILE, 918, field);
	match_assert(THIS_FILE, 919, address);
	match_assert(THIS_FILE, 920, out_string);

	switch (field->type)
	{
	case _field_string:
	case _field_long_string:
		csstrnzcpy(out_string, (char const *)address, out_string_size);
		break;
	case _field_string_id:
		if (out_string_size >= k_maximum_string_id_length)
		{
			string_id_get_string(*(string_id const *)address, out_string);
		}
		else
		{
			match_vassert(THIS_FILE, 936, false, "buffer for string_id is too small");
		}
		break;
	case _field_old_string_id:
		if (out_string_size >= k_maximum_string_id_length)
		{
			string_id_get_string(((c_old_string_id const *)address)->m_id, out_string);
		}
		else
		{
			match_vassert(THIS_FILE, 947, false, "buffer for string_id is too small");
		}
		break;
	default:
		match_vassert(THIS_FILE, 952, false, "trying to get a string from a non-string field");
	}
}

void tag_field_set_string(tag_field const *field, void *address, char const *in_string)
{
	match_assert(THIS_FILE, 963, field);
	match_assert(THIS_FILE, 964, address);
	match_assert(THIS_FILE, 965, in_string);

	switch (field->type)
	{
	case _field_string:
		csstrnzcpy((char *)address, in_string, TAG_STRING_LENGTH + 1);
		break;
	case _field_long_string:
		csstrnzcpy((char *)address, in_string, TAG_FILE_NAME_LENGTH + 1);
		break;
	case _field_string_id:
		*(string_id *)address = string_id_new(in_string);
		break;
	case _field_old_string_id:
		((c_old_string_id *)address)->set_string(in_string);
		break;
	default:
		match_vassert(THIS_FILE, 986, false, "trying to set a string for a non-string field");
	}
}

char const *tag_field_get_string_const(tag_field const *field, void const *address)
{
	char const *string = NULL;

	match_assert(THIS_FILE, 998, field);
	match_assert(THIS_FILE, 999, address);

	switch (field->type)
	{
	case _field_string:
	case _field_long_string:
		string = (char const *)address;
		break;
	case _field_string_id:
		string = string_id_get_string_const(*(string_id const *)address);
		break;
	case _field_old_string_id:
		string = string_id_get_string_const(((c_old_string_id const *)address)->m_id);
		break;
	default:
		match_vassert(THIS_FILE, 1017, false, "trying to get a string from a non-string field");
	}

	return string;
}

unsigned long tag_field_get_flags(tag_field const *field, void const *address)
{
	unsigned long flags;

	match_assert(THIS_FILE, 1027, field);
	match_assert(THIS_FILE, 1028, address);

	flags = 0;
	switch (field->type)
	{
	case _field_byte_flags:
	case _field_byte_block_flags:
		flags = *(byte const *)address;
		break;
	case _field_word_flags:
	case _field_word_block_flags:
		flags = *(word const *)address;
		break;
	case _field_long_flags:
	case _field_long_block_flags:
		flags = *(unsigned long const *)address;
		break;
	default:
		match_vassert(THIS_FILE, 1049, false, "trying to retrieve flags for a non-flag field");
	}

	return flags;
}

void tag_field_set_flags(tag_field const *field, void *address, unsigned long flags)
{
	match_assert(THIS_FILE, 1060, field);
	match_assert(THIS_FILE, 1061, address);

	switch (field->type)
	{
	case _field_byte_flags:
	case _field_byte_block_flags:
		*(byte *)address = (byte)flags;
		break;
	case _field_word_flags:
	case _field_word_block_flags:
		*(word *)address = (word)flags;
		break;
	case _field_long_flags:
	case _field_long_block_flags:
		*(unsigned long *)address = flags;
		break;
	default:
		match_vassert(THIS_FILE, 1081, false, "trying to retrieve flags for a non-flag field");
	}
}

bool tag_field_test_flag(tag_field const *field, void const *address, long bit)
{
	return TEST_FLAG(tag_field_get_flags(field, address), bit);
}

void tag_field_set_flag(tag_field const *field, void *address, long bit, bool value)
{
	unsigned long flags = tag_field_get_flags(field, address);

	SET_FLAG(flags, bit, value);
	tag_field_set_flags(field, address, flags);
}

real tag_field_get_real(tag_field const *field, void const *address, long index)
{
	real value = 0.0f;

	switch (field->type)
	{
	case _field_real:
		if (index == 0)
		{
			real_definition const *definition = (real_definition const *)field->definition;

			if (definition)
			{
				value = definition->convert_to_shown(*(real const *)address);
			}
			else
			{
				value = *(real const *)address;
			}
		}
		else
		{
			match_vassert(THIS_FILE, 1132, false, "trying to get a real with an index!=0 on a _field_real");
		}
		break;
	case _field_real_bounds:
		if (IN_RANGE(index, 0, 1))
		{
			real_definition const *definition = (real_definition const *)field->definition;

			if (definition)
			{
				value = definition->convert_to_shown(((real const *)address)[index]);
			}
			else
			{
				value = ((real const *)address)[index];
			}
		}
		else
		{
			match_vassert(THIS_FILE, 1151, false, "trying to get a real with an index out of range on a _field_real_bounds");
		}
		break;
	default:
		match_vassert(THIS_FILE, 1156, false, "trying to get a real from a non-real field");
	}

	return value;
}

void tag_field_set_real(tag_field const *field, void *address, long index, real value)
{
	switch (field->type)
	{
	case _field_real:
		if (index == 0)
		{
			real_definition const *definition = (real_definition const *)field->definition;

			if (definition)
			{
				*(real *)address = definition->convert_from_shown(value);
			}
			else
			{
				*(real *)address = value;
			}
		}
		else
		{
			match_vassert(THIS_FILE, 1185, false, "trying to set a real with an index!=0 on a _field_real");
		}
		break;
	case _field_real_bounds:
		if (IN_RANGE(index, 0, 1))
		{
			real_definition const *definition = (real_definition const *)field->definition;

			if (definition)
			{
				((real *)address)[index] = definition->convert_from_shown(value);
			}
			else
			{
				((real *)address)[index] = value;
			}
		}
		else
		{
			match_vassert(THIS_FILE, 1204, false, "trying to get a real with an index out of range on a _field_real_bounds");
		}
		break;
	default:
		match_vassert(THIS_FILE, 1209, false, "trying to set a real from a non-real field");
	}
}

void tag_field_get_color(tag_field const *field, void const *address, real_argb_color *color)
{
	switch (field->type)
	{
	case _field_real_rgb_color:
		color->alpha = 1.0f;
		color->rgb = *(real_rgb_color const *)address;
		break;
	case _field_real_argb_color:
		*color = *(real_argb_color const *)address;
		break;
	case _field_real_hsv_color:
		color->alpha = 1.0f;
		real_hsv_color_to_real_rgb_color((real_hsv_color const *)address, &color->rgb);
		break;
	case _field_real_ahsv_color:
		color->alpha = ((real_ahsv_color const *)address)->alpha;
		real_hsv_color_to_real_rgb_color(&((real_ahsv_color const *)address)->hsv, &color->rgb);
		break;
	case _field_rgb_color:
	case _field_argb_color:
		pixel32_to_real_argb_color(*(unsigned long const *)address, color);
		break;
	default:
		match_vassert(THIS_FILE, 1247, false, "trying to get a color from a non-color field");
		*color = *global_real_argb_black;
		break;
	}
}

void tag_field_set_color(tag_field const *field, void *address, real_argb_color const *color)
{
	switch (field->type)
	{
	case _field_real_rgb_color:
		*(real_rgb_color *)address = color->rgb;
		break;
	case _field_real_argb_color:
		*(real_argb_color *)address = *color;
		break;
	case _field_real_hsv_color:
		real_rgb_color_to_real_hsv_color(&color->rgb, (real_hsv_color *)address);
		break;
	case _field_real_ahsv_color:
		((real_ahsv_color *)address)->alpha = color->alpha;
		real_rgb_color_to_real_hsv_color(&color->rgb, &((real_ahsv_color *)address)->hsv);
		break;
	case _field_rgb_color:
		*(unsigned long *)address = real_rgb_color_to_pixel32(&color->rgb);
		break;
	case _field_argb_color:
		*(unsigned long *)address = real_argb_color_to_pixel32(color);
		break;
	default:
		match_vassert(THIS_FILE, 1282, false, "trying to set a color on a non-color field");
	}
}

e_tag_field_base_type tag_field_get_base_type(tag_field const *field)
{
	e_tag_field_base_type value_type = _tag_field_type_other;

	switch (field->type)
	{
	case _field_char_integer:
	case _field_short_integer:
	case _field_long_integer:
		value_type = _tag_field_type_integer;
		break;
	case _field_char_enum:
	case _field_enum:
	case _field_long_enum:
		value_type = _tag_field_type_enum;
		break;
	case _field_char_block_index:
	case _field_short_block_index:
	case _field_long_block_index:
		value_type = _tag_field_type_block_index;
		break;
	case _field_char_block_index_custom_search:
	case _field_short_block_index_custom_search:
	case _field_long_block_index_custom_search:
		value_type = _tag_field_type_custom_block_index;
		break;
	case _field_rgb_color:
	case _field_argb_color:
	case _field_real_rgb_color:
	case _field_real_argb_color:
	case _field_real_hsv_color:
	case _field_real_ahsv_color:
		value_type = _tag_field_type_color;
		break;
	case _field_long_flags:
	case _field_word_flags:
	case _field_byte_flags:
	case _field_long_block_flags:
	case _field_word_block_flags:
	case _field_byte_block_flags:
		value_type = _tag_field_type_flags;
		break;
	case _field_real:
	case _field_real_bounds:
		value_type = _tag_field_type_real;
		break;
	case _field_string:
	case _field_long_string:
	case _field_string_id:
	case _field_old_string_id:
		value_type = _tag_field_type_string;
		break;
	}

	return value_type;
}

long tag_field_get_integer(tag_field const *field, void const *address)
{
	long value = NONE;

	switch (field->type)
	{
	case _field_char_integer:
	case _field_char_enum:
	case _field_char_block_index:
	case _field_char_block_index_custom_search:
		value = *(char const *)address;
		break;
	case _field_short_integer:
	case _field_enum:
	case _field_short_block_index:
	case _field_short_block_index_custom_search:
		value = *(short const *)address;
		break;
	case _field_long_integer:
	case _field_long_enum:
	case _field_long_block_index:
	case _field_long_block_index_custom_search:
		value = *(long const *)address;
		break;
	default:
		match_vassert(THIS_FILE, 1383, false, "trying to get a long from a field that cannot be implicitly converted to an integer");
	}

	return value;
}

/* the element whose first field, a string, is this string id */
long tag_block_find_element_by_string_id(tag_block const *block, string_id string)
{
	tag_field const *first_field = block->definition->current_field_set->field_ptr;

	match_assert(THIS_FILE, 1395, tag_field_get_base_type(first_field)==_tag_field_type_string);

	long result = NONE;

	for (long element_index = 0; element_index < block->count; element_index++)
	{
		void const *element = tag_block_get_element(block, element_index);


		switch (first_field->type)
		{
		case _field_string:
		case _field_long_string:
		{
			char const *field_string = tag_field_get_string_const(first_field, element);

			if (!strcmp(field_string, string_id_get_string_const(string)))
			{
				result = element_index;
				goto done;
			}
			break;
		}
		case _field_string_id:
			if (*(string_id const *)element == string)
			{
				result = element_index;
				goto done;
			}
			break;
		case _field_old_string_id:
			if (((c_old_string_id const *)element)->m_id == string)
			{
				result = element_index;
				goto done;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 1443);
		}
	}

done:
	return result;
}

long tag_block_find_or_add_element_by_string_id(tag_block *block, string_id string)
{
	long element_index = tag_block_find_element_by_string_id(block, string);

	if (element_index == NONE)
	{
		element_index = tag_block_add_element(block);
		if (element_index != NONE)
		{
			tag_field const *first_field = block->definition->current_field_set->field_ptr;
			void *element;

			match_assert(THIS_FILE, 1464, tag_field_get_base_type(first_field)==_tag_field_type_string);
			element = tag_block_get_element(block, element_index);
			tag_field_set_string(first_field, element, string_id_get_string_const(string));
		}
	}

	return element_index;
}

void dump_loaded_tags(void)
{
	char filename[256];
	FILE *tag_dump_file;

	csnzprintf(filename, sizeof(filename), "tag_dump_%s.txt", scenario_get_name());
	tag_dump_file = fopen(filename, "w");
	if (tag_dump_file != NULL)
	{
		tag_iterator iterator;

		tag_iterator_new(&iterator, NONE);
		for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
		{
			tag_group const *group = tag_group_get(tag_get_group_tag(tag_index));

			fprintf(tag_dump_file, "%s.%s\n", tag_get_name(tag_index), group->name);
		}

		fclose(tag_dump_file);
	}
}
