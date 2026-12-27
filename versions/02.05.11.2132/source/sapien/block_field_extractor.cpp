/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_field_extractor.h"

#include "math/real_math.h"
#include "sapien/assert_cast.h"
#include "sapien/bit_vector.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/editor.h"
#include "sapien/editor_can_edit.h"
#include "sapien/item_transactions.h"
#include "sapien/multiselect_update_object.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE "block_field_extractor.cpp"

/* ---------- prototypes */

/* in tag_groups.cpp; its header lacks it */
long tag_field_max_string_size(tag_field const *field);

/* ---------- globals */

static multiselect_update_object multiselect_object;

/* ---------- code */

block_field_extractor::block_field_extractor(field_information_extractor *in_parent, unsigned long in_active_commands, long in_block_offset, block_constant_data const &in_block_data) :
	field_extractor_base(in_parent),
	active_commands(in_active_commands),
	block_offset(in_block_offset),
	block_data(in_block_data),
	block_interface(in_parent->get_tag_block())
{
	match_assert(THIS_FILE, 35, block_data.definition);
}

void block_field_extractor::activate()
{
	multiselect_object.reset(&block_interface);
	multiselect_object.set_selection(NONE, bit_vector(0));

	if (block_data.initialize_function)
	{
		block_data.initialize_function(multiselect_object.get_address());
	}

	bool editable = can_edit();
	unsigned long commands = active_commands;

	if (!editable)
	{
		commands &= ~0xB;
	}

	editor_set_active_commands(commands);
}

void block_field_extractor::deactivate()
{
	editor_set_active_commands(0);
}

long block_field_extractor::get_count()
{
	return block_interface.count();
}

tag_field const *block_field_extractor::get_fields()
{
	return block_data.definition->current_field_set->field_ptr;
}

void *block_field_extractor::get_address()
{
	return multiselect_object.get_address();
}

bool block_field_extractor::can_display_field_data(tag_field const *field, void const *data, bit_vector const &selection)
{
	return multiselect_object.can_display_field_data(field, data);
}

tag_block_interface *block_field_extractor::resolve_block_reference(tag_block_definition const *definition)
{
	return block_interface.resolve_block_reference(definition);
}

tag_block_interface *block_field_extractor::get_tag_block()
{
	return &block_interface;
}

void *block_field_extractor::get_element_address(long index)
{
	return block_interface.get_element(index);
}

void block_field_extractor::get_name(long index, char *name, long maximum_length)
{
	block_interface.get_element_name(index, name, maximum_length);
}

long block_field_extractor::add_item()
{
	long index = NONE;

	if (can_edit())
	{
		index = block_interface.add_element();

		if (index != NONE)
		{
			void *element = get_element_address(index);

			multiselect_object.initialize_new_element(element);

			if (block_data.name_function)
			{
				block_interface.set_element_name(index, block_data.name_function);
			}
			else if (block_data.name_offset != NONE)
			{
				char name[256];
				void *name_address = offset_pointer(element, block_data.name_offset);

				csnzprintf(name, sizeof(name), "%s_%d", block_data.name, index);
				tag_field_set_string(block_data.name_field, name_address, name, false);
			}
		}

		field_extractor_base::reset();
	}

	return index;
}

void block_field_extractor::delete_selection(delete_item_transaction const &transaction)
{
	match_assert(THIS_FILE, 132, transaction.deleted_items.size()==get_count());
	block_interface.delete_elements(transaction.deleted_items);
}

void block_field_extractor::set_selection(select_item_transaction const &transaction)
{
	match_assert(THIS_FILE, 140, transaction.current_selected_items.size()==get_count());
	multiselect_object.set_selection(transaction.focus_index, transaction.current_selected_items);
}

void block_field_extractor::update(tag_field const *field, void const *address, void *data, bit_vector const &selection)
{
	if (field)
	{
		match_assert(THIS_FILE, 153, address);
		get_fields();
		multiselect_object.update_selection(field, address, data, selection);
	}
	else if (selection.set_flag_count() == 1)
	{
		multiselect_object.set_selection(selection.first_set_flag(), selection);
	}
}

void block_field_extractor::initialize_for_new_map()
{
	tag_block *new_block = (tag_block *)offset_pointer(parent->get_address(), block_offset);

	block_interface.reset_block(new_block);
	field_extractor_base::initialize_for_new_map();
}

void block_field_extractor::verify()
{
	tag_block *new_block = (tag_block *)offset_pointer(parent->get_address(), block_offset);

	match_assert(THIS_FILE, 178, new_block);
	match_assert(THIS_FILE, 179, new_block->definition==block_data.definition);
	match_assert(THIS_FILE, 181, block_interface.matches_real_block(new_block));
}

void block_field_extractor::reset()
{
	tag_block *new_block = (tag_block *)offset_pointer(parent->get_address(), block_offset);

	match_assert(THIS_FILE, 191, new_block);
	match_assert(THIS_FILE, 192, new_block->definition==block_data.definition);
	block_interface.reset_block(new_block);
	field_extractor_base::reset();
}

void block_field_extractor::dispose_from_old_map()
{
	multiselect_object.reset(NULL);
	field_extractor_base::dispose_from_old_map();
}

void block_field_extractor::add_child_info(field_information_extractor *child)
{
	field_extractor_base::add_child_info(assert_cast<block_element_field_extractor *>(child));
}

bool block_field_extractor::can_edit()
{
	return editor_can_edit_block(block_interface.get_tag_index(), block_interface.get_definition());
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
}

block_field_extractor *block_field_extractor_factory::create(field_information_extractor *parent)
{
	/* The definition is known as soon as there is a parent whose fields can be searched for the block. */
	if (!block_data.definition)
	{
		tag_field const *fields = parent->get_fields();
		tag_field_scan_state scan;

		tag_field_scan_state_new(&scan, fields, NULL);
		tag_field_scan_state_add_field_type(&scan, _field_block);

		while (tag_field_scan(&scan))
		{
			match_assert(THIS_FILE, 272, scan.field->type==_field_block);

			if (scan.offset - scan.size == block_offset)
			{
				block_data.definition = (tag_block_definition const *)scan.field->definition;
				block_data.name = scan.field->name;
				break;
			}
		}

		match_assert(THIS_FILE, 282, block_data.definition);

		if (block_data.definition)
		{
			/* Addresses that start at 1 instead of 0, because the scanner takes no NULL. */
			tag_field const *element_fields = block_data.definition->current_field_set->field_ptr;
			c_tag_field_scanner scanner(element_fields, pointer_from_address(1));

			scanner.add_all_scan_types();

			while (scanner.next())
			{
				char const *name = scanner.name();

				if (name && strchr(name, '^') && tag_field_max_string_size(scanner.field()) != NONE)
				{
					block_data.name_offset = address_from_pointer(scanner.address()) - 1;
					block_data.name_field = scanner.field();
					break;
				}
			}
		}
	}

	block_field_extractor *extractor = new block_field_extractor(parent, active_commands, block_offset, block_data);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	return extractor;
}
