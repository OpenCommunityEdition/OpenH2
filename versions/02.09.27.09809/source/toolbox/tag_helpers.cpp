/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\toolbox\\tag_helpers.cpp"

/* ---------- code */

recursive_field_finder::recursive_field_finder(unsigned long const *valid_field_bit_vector, array_template<tag_block_definition const *> *blocks) :
	blocks(blocks),
	valid_field_bit_vector(valid_field_bit_vector)
{
}

void recursive_field_finder::find(tag_field const *fields)
{
	find_recursive(fields, NULL);
	std::sort(blocks->begin(), blocks->end());
}

bool recursive_field_finder::find_recursive(tag_field const *fields, tag_block_definition const *definition)
{
	bool found = false;
	c_tag_field_scanner scanner(fields, NULL);

	scanner.add_all_scan_types();
	while (scanner.next())
	{
		if (scanner.type() == _field_block)
		{
			tag_block_definition const *block_definition = (tag_block_definition const *)scanner.definition();

			if (find_recursive(block_definition->current_field_set->field_ptr, block_definition) && !found)
			{
				found = true;
				blocks->new_element() = definition;
			}
		}
		else if (!found && BIT_VECTOR_TEST_FLAG(valid_field_bit_vector, scanner.type()))
		{
			found = true;
			blocks->new_element() = definition;
		}
	}

	return found;
}

recursive_field_iterator::recursive_field_iterator(long tag_index)
{
	tag_block *root_block = tag_get_root_block(tag_index);

	initialize(root_block->definition->current_field_set->field_ptr, tag_block_get_element(root_block, 0));
}

recursive_field_iterator::recursive_field_iterator(tag_field *fields, void *address)
{
	initialize(fields, address);
}

void recursive_field_iterator::initialize(tag_field *fields, void *address)
{
	scan_state_stack.new_element() = tag_field_scan_state();
	block_indices.new_element() = NONE;
	top = 0;
	blocks_found = false;
	tag_field_scan_state_new(&scan_state_stack.element(0), fields, address);
	tag_field_scan_state_add_field_type(&scan_state_stack.element(top), _field_block);
}

bool recursive_field_iterator::next(void)
{
	bool found;

	if (!blocks_found)
	{
		recursive_field_finder(scan_state_stack.element(top).type_masks, &blocks).find(scan_state_stack.element(top).fields);
		blocks_found = true;
	}

	match_assert(THIS_FILE, 111, top+1==(long)scan_state_stack.size());
	match_assert(THIS_FILE, 112, top+1==(long)block_indices.size());

	do
	{
		tag_field_scan_state *state = &scan_state_stack.element(top);

		found = tag_field_scan(state);

		if (found)
		{
			if (state->field->type == _field_block)
			{
				tag_block const *block = (tag_block const *)state->address;

				if (block->count && std::binary_search(blocks.begin(), blocks.end(), block->definition))
				{
					top++;
					scan_state_stack.new_element();
					block_indices.new_element() = 0;
					tag_field_scan_state_new(&scan_state_stack.element(top), block->definition->current_field_set->field_ptr, block->address);

					if (scan_types.element(0) != NONE)
					{
						unsigned long index;

						tag_field_scan_state_add_field_type(&scan_state_stack.element(top), _field_block);

						for (index = 0; index < scan_types.size(); index++)
						{
							tag_field_scan_state_add_field_type(&scan_state_stack.element(top), scan_types.element(index));
						}
					}
					else
					{
						tag_field_scan_state_add_all_field_types(&scan_state_stack.element(top));
					}
				}

				found = false;
			}
		}
		else
		{
			tag_field_scan_state const *parent_state = top > 0 ? &scan_state_stack.element(top - 1) : NULL;

			if (block_indices.element(top) != NONE && top > 0 && block_indices.element(top) + 1 < ((tag_block const *)parent_state->address)->count)
			{
				tag_block const *block = (tag_block const *)parent_state->address;

				block_indices.element(top)++;
				tag_field_scan_state_new(state, block->definition->current_field_set->field_ptr, tag_block_get_element(block, block_indices.element(top)));

				if (scan_types.element(0) != NONE)
				{
					unsigned long index;

					tag_field_scan_state_add_field_type(state, _field_block);

					for (index = 0; index < scan_types.size(); index++)
					{
						tag_field_scan_state_add_field_type(state, scan_types.element(index));
					}
				}
				else
				{
					tag_field_scan_state_add_all_field_types(state);
				}

				found = false;
			}
			else
			{
				block_indices.resize(top);
				scan_state_stack.resize(top);
				top--;
			}
		}
	}
	while (top != NONE && !found);

	match_assert(THIS_FILE, 192, top+1==(long)scan_state_stack.size());
	match_assert(THIS_FILE, 193, top+1==(long)block_indices.size());

	return found;
}

void recursive_field_iterator::add_scan_type(short type)
{
	match_assert(THIS_FILE, 200, top==0);
	match_assert(THIS_FILE, 201, type!=_field_block);

	tag_field_scan_state_add_field_type(&scan_state_stack.element(0), type);
	scan_types.new_element() = type;
}

void recursive_field_iterator::add_all_scan_types(void)
{
	match_assert(THIS_FILE, 211, top==0);

	tag_field_scan_state_add_all_field_types(&scan_state_stack.element(0));
	scan_types.new_element() = NONE;
}

tag_field_scan_state &recursive_field_iterator::get(void)
{
	return scan_state_stack.element(top);
}

tag_field_scan_state *recursive_field_iterator::get_parent(void)
{
	return top > 0 ? scan_state_stack.get_element(top - 1) : NULL;
}

tag_field_scan_state *recursive_field_iterator::get_parent(tag_field_scan_state *state)
{
	long index = state - scan_state_stack.begin();

	return state && index <= top && index > 0 ? scan_state_stack.get_element(index - 1) : NULL;
}

c_tag_field_scanner::c_tag_field_scanner(tag_field const *fields, void const *address)
{
	tag_field_scan_state_new(&m_state, fields, address);
}

void c_tag_field_scanner::set_scan_flags(unsigned long flags)
{
	m_state.flags = flags;
}

void c_tag_field_scanner::add_scan_type(short type)
{
	tag_field_scan_state_add_field_type(&m_state, type);
}

void c_tag_field_scanner::add_all_scan_types(void)
{
	tag_field_scan_state_add_all_field_types(&m_state);
}

bool c_tag_field_scanner::next(void)
{
	return tag_field_scan(&m_state);
}

tag_field const *c_tag_field_scanner::field(void) const
{
	return m_state.field;
}

void const *c_tag_field_scanner::address(void) const
{
	return m_state.address;
}

#ifdef TAG_BUILD

long c_tag_field_scanner::offset(void) const
{
	return m_state.base_address_offset;
}

#endif

char const *c_tag_field_scanner::name(void) const
{
	return m_state.field->name;
}

void const *c_tag_field_scanner::definition(void) const
{
	return m_state.field->definition;
}

short c_tag_field_scanner::type(void) const
{
	return m_state.field->type;
}

unsigned long c_tag_field_scanner::id(void) const
{
	return m_state.field->id;
}

/* with the largest elements of all blocks below */
__int64 tag_block_get_max_element_size(tag_block_definition const *definition)
{
	__int64 size = definition->current_field_set->element_size;
	tag_field_scan_state block_scanner;

	tag_field_scan_state_new(&block_scanner, definition->current_field_set->field_ptr, NULL);
	tag_field_scan_state_add_field_type(&block_scanner, _field_block);

	while (tag_field_scan(&block_scanner))
	{
		tag_block_definition const *block_definition = (tag_block_definition const *)block_scanner.field->definition;

		size += tag_block_get_max_element_size(block_definition) * block_definition->maximum_element_count;
	}

	return size;
}

bool tag_is_of_tag(unsigned long group_tag, unsigned long desired_group_tag)
{
	while (group_tag != NONE && group_tag != desired_group_tag)
	{
		tag_group *group = tag_group_get(group_tag);

		group_tag = group ? group->parent_tag : NONE;
	}

	return group_tag == desired_group_tag;
}

/* The offset counts every block of the tag as if it had all the elements that its definition allows. */
bool tag_find_block_from_offset(long tag_index, __int64 tag_offset, s_tag_block_offset_result *result)
{
	bool found = false;

	match_assert(THIS_FILE, 367, result);

	if (tag_offset != NONE)
	{
		__int64 offset = tag_offset;
		tag_block *block = tag_get_root_block(tag_index);
		long element_index = 0;
		__int64 block_offset = 0;
		__int64 field_offset = 0;

		while (offset >= 0 && block)
		{
			__int64 total_block_element_size = tag_block_get_max_element_size(block->definition);
			__int64 element_size = block->definition->current_field_set->element_size;
			__int64 max_block_count = block->definition->maximum_element_count;

			match_assert(THIS_FILE, 387, total_block_element_size*max_block_count>offset);

			element_index = (long)(offset / total_block_element_size);
			offset %= total_block_element_size;

			if (offset < element_size)
			{
				block_offset += field_offset;
				break;
			}

			block_offset += element_index * total_block_element_size + element_size;
			offset -= element_size;

			if (IN_RANGE(element_index, 0, block->count - 1))
			{
				void *element = tag_block_get_element(block, element_index);
				tag_field_scan_state block_scanner;

				tag_field_scan_state_new(&block_scanner, block->definition->current_field_set->field_ptr, element);
				tag_field_scan_state_add_field_type(&block_scanner, _field_block);
				__int64 skipped_size = 0;
				block = NULL;

				while (tag_field_scan(&block_scanner))
				{
					if (offset < 0)
					{
						break;
					}

					tag_block *child_block = (tag_block *)block_scanner.address;
					__int64 child_element_size = tag_block_get_max_element_size(child_block->definition);

					if (offset < child_element_size * child_block->definition->maximum_element_count)
					{
						block = child_block;
						block_offset += skipped_size;
						field_offset = (char *)block_scanner.address - (char *)element - skipped_size - element_size;
						break;
					}

					offset -= child_element_size * child_block->definition->maximum_element_count;
					skipped_size += child_element_size * child_block->definition->maximum_element_count;
				}
			}
			else
			{
				block = NULL;
			}
		}

		if (block)
		{
			result->block = block;
			result->element_index = element_index;
			result->block_offset = block_offset;
			result->element_offset = offset;
			found = true;
		}
	}

	return found;
}

c_auto_tag_reference::c_auto_tag_reference(void)
{
	name = tag_name_new("");
	name_length = 0;
}

c_auto_tag_reference::~c_auto_tag_reference(void)
{
	tag_name_delete(name);
	name = NULL;
}
