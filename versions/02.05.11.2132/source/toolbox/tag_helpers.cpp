/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\toolbox\\tag_helpers.cpp"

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
	tag_field const *field;

	for (field = fields; field->type != _field_terminator; field++)
	{
		if (field->type == _field_block)
		{
			tag_block_definition const *block_definition = (tag_block_definition const *)field->definition;

			if (find_recursive(block_definition->current_field_set->field_ptr, block_definition) && !found)
			{
				found = true;
				blocks->new_element() = definition;
			}
		}
		else if (!found && BIT_VECTOR_TEST_FLAG(valid_field_bit_vector, field->type))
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

	match_assert(THIS_FILE, 110, top+1==(long)scan_state_stack.size());
	match_assert(THIS_FILE, 111, top+1==(long)block_indices.size());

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

	match_assert(THIS_FILE, 191, top+1==(long)scan_state_stack.size());
	match_assert(THIS_FILE, 192, top+1==(long)block_indices.size());

	return found;
}

void recursive_field_iterator::add_scan_type(short type)
{
	match_assert(THIS_FILE, 199, top==0);
	match_assert(THIS_FILE, 200, type!=_field_block);

	tag_field_scan_state_add_field_type(&scan_state_stack.element(0), type);
	scan_types.new_element() = type;
}

void recursive_field_iterator::add_all_scan_types(void)
{
	match_assert(THIS_FILE, 210, top==0);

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

/* with the largest elements of all blocks below; nothing calls it */
long tag_block_get_max_element_size(tag_block_definition const *definition)
{
	long size = definition->current_field_set->element_size;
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

c_auto_tag_reference::c_auto_tag_reference(void)
{
	name = (char *)match_malloc(THIS_FILE, 329, 1);
	name_length = 0;
}

c_auto_tag_reference::~c_auto_tag_reference(void)
{
	match_free(THIS_FILE, 335, name);
}
