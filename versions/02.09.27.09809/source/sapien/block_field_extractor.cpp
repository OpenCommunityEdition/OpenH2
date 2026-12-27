/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_field_extractor.h"

#include "math/real_math.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE ".\\block_field_extractor.cpp"

/* ---------- prototypes */

/* in editor_scenario_palette.cpp, which keeps the sizes it has calculated */
__int64 editor_get_max_element_size(tag_block_definition const *definition);

/* ---------- code */

block_field_extractor::block_field_extractor(field_information_extractor *in_parent, unsigned long in_active_commands, long in_block_offset, block_constant_data const &in_block_data) :
	c_generic_block_field_extractor(in_parent, in_active_commands),
	block_offset(in_block_offset),
	block_data(in_block_data)
{
	match_assert(THIS_FILE, 22, block_data.definition);
}

void block_field_extractor::initialize_for_new_map()
{
	m_block_interface.reset_block((tag_block *)offset_pointer(parent->get_address(), block_offset));
	c_generic_block_field_extractor::initialize_for_new_map();
}

void block_field_extractor::verify()
{
	tag_block *new_block = (tag_block *)offset_pointer(parent->get_address(), block_offset);

	match_assert(THIS_FILE, 35, new_block);
	match_assert(THIS_FILE, 36, new_block->definition==block_data.definition);
	match_assert(THIS_FILE, 38, m_block_interface.matches_real_block(new_block));
}

void block_field_extractor::reset()
{
	tag_block *new_block = (tag_block *)offset_pointer(parent->get_address(), block_offset);

	match_assert(THIS_FILE, 48, new_block);
	match_assert(THIS_FILE, 49, new_block->definition==block_data.definition);

	s_tag_block_offset_result result;
	bool found_block = tag_find_block_from_offset(get_tag_index(), get_tag_offset(), &result);

	match_assert(THIS_FILE, 53, found_block);
	match_assert(THIS_FILE, 54, new_block==result.block);

	m_block_interface.reset_block(new_block);
	c_generic_block_field_extractor::reset();
}

void block_field_extractor::initialize_new_element(long index, void *element)
{
	if (index != NONE)
	{
		if (block_data.name_function)
		{
			m_block_interface.set_element_name(index, block_data.name_function);
		}
		else if (block_data.name_offset != NONE)
		{
			char name[256];
			void *name_address = offset_pointer(element, block_data.name_offset);

			csnzprintf(name, sizeof(name), "%s_%d", block_data.name, index);
			tag_field_set_string(block_data.name_field, name_address, name);
		}
	}

	if (block_data.initialize_function)
	{
		block_data.initialize_function(index, element);
	}
}

__int64 block_field_extractor::get_tag_offset()
{
	return get_parent()->get_tag_offset() + block_data.parent_tag_offset;
}

tag_block_definition const *block_field_extractor::get_block_definition()
{
	match_assert(THIS_FILE, 99, block_data.definition!=NULL);

	return block_data.definition;
}

block_field_extractor_factory::block_field_extractor_factory(unsigned long active_commands, long block_offset, block_element_initialize_function initialize_function, block_element_name_function name_function) :
	active_commands(active_commands),
	block_offset(block_offset)
{
	block_data.definition = NULL;
	block_data.name_offset = NONE;
	block_data.name = NULL;
	block_data.name_field = NULL;
	block_data.initialize_function = initialize_function;
	block_data.name_function = name_function;
	block_data.parent_tag_offset = NONE;
}

void block_field_extractor_factory::initialize_block_data(field_information_extractor *parent)
{
	/* The definition is known as soon as there is a parent whose fields can be searched for the block. */
	if (!block_data.definition)
	{
		match_assert(THIS_FILE, 139, block_data.parent_tag_offset==NONE);

		block_data.parent_tag_offset = 0;

		tag_field const *fields = parent->get_fields();
		tag_field_scan_state scan;

		tag_field_scan_state_new(&scan, fields, NULL);
		tag_field_scan_state_add_field_type(&scan, _field_block);

		while (tag_field_scan(&scan))
		{
			match_assert(THIS_FILE, 149, scan.field->type==_field_block);

			tag_block_definition const *definition = (tag_block_definition const *)scan.field->definition;

			if (scan.next_offset - scan.size == block_offset)
			{
				block_data.definition = definition;
				block_data.name = scan.field->name;
			}

			/* the blocks before this one lie between it and the element */
			if (!block_data.definition)
			{
				block_data.parent_tag_offset += editor_get_max_element_size(definition) * definition->maximum_element_count;
			}
		}

		match_assert(THIS_FILE, 164, block_data.definition);
		match_assert(THIS_FILE, 165, block_data.parent_tag_offset!=NONE);

		block_data.parent_tag_offset += scan.next_offset;

		if (block_data.definition)
		{
			/* Addresses that start at 1 instead of 0, because the scanner takes no NULL. */
			tag_field const *element_fields = block_data.definition->current_field_set->field_ptr;
			c_tag_field_scanner name_field_scanner(element_fields, pointer_from_address(1));

			name_field_scanner.add_all_scan_types();

			while (name_field_scanner.next())
			{
				char const *name = name_field_scanner.name();

				if (name && strchr(name, '^') && tag_field_max_string_size(name_field_scanner.field()) != NONE)
				{
					block_data.name_offset = address_from_pointer(name_field_scanner.address()) - 1;
					block_data.name_field = name_field_scanner.field();
					break;
				}
			}
		}
	}

	match_assert(THIS_FILE, 191, block_data.parent_tag_offset!=NONE);
}

block_field_extractor *block_field_extractor_factory::create(field_information_extractor *parent)
{
	initialize_block_data(parent);

	block_field_extractor *extractor = new block_field_extractor(parent, active_commands, block_offset, block_data);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	return extractor;
}
