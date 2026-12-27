/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_field_extractor_base.h"

#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/editor.h"
#include "sapien/editor_can_edit.h"
#include "sapien/item_transactions.h"
#include "sapien/multiselect_update_object.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_group_editing.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\block_field_extractor_base.cpp"

/* ---------- prototypes */

static bool field_filter_compare(s_field_filter const *a, s_field_filter const *b, void const *compare_data);

/* ---------- globals */

extern tag_block_definition g_scenario_editor_folder_block;

static multiselect_update_object multiselect_object;

/* ---------- code */

block_field_extractor_base::block_field_extractor_base(field_information_extractor *in_parent) :
	field_extractor_base(in_parent)
{
}

static bool field_filter_compare(s_field_filter const *a, s_field_filter const *b, void const *compare_data)
{
	return a->priority > b->priority;
}

long block_field_extractor_base::get_count()
{
	return get_tag_block()->count();
}

tag_field const *block_field_extractor_base::get_fields()
{
	return get_block_definition()->current_field_set->field_ptr;
}

void *block_field_extractor_base::get_address()
{
	return multiselect_object.get_address();
}

bool block_field_extractor_base::can_display_field_data(tag_field const *field, void const *data, bit_vector const &selection)
{
	return multiselect_object.can_display_field_data(field, data);
}

tag_block_interface *block_field_extractor_base::resolve_block_reference(tag_block_definition const *definition)
{
	return get_tag_block()->resolve_block_reference(definition);
}

void *block_field_extractor_base::get_element_address(long index)
{
	return get_tag_block()->get_element(index);
}

void block_field_extractor_base::get_name(long index, wchar_t *name, long maximum_length)
{
	get_tag_block()->get_element_name(index, name, maximum_length);
}

void block_field_extractor_base::get_field_value_name(long index, tag_field const *field, long field_offset, wchar_t *name, long maximum_length)
{
	get_tag_block()->get_field_value_name(index, field, field_offset, name, maximum_length);
}

long block_field_extractor_base::add_item()
{
	long index = NONE;

	if (can_edit())
	{
		index = get_tag_block()->add_element();

		if (index != NONE)
		{
			void *element = get_element_address(index);

			multiselect_object.initialize_new_element(element);
			initialize_new_element(index, element);
		}

		field_extractor_base::reset();
	}

	return index;
}

void block_field_extractor_base::delete_selection(delete_item_transaction const &transaction)
{
	match_line_base(209);

	match_assert(THIS_FILE, __LINE__Var + 1, transaction.deleted_items.size()==get_count());

	get_tag_block()->delete_elements(transaction.deleted_items);
}

void block_field_extractor_base::set_selection(select_item_transaction const &transaction)
{
	match_line_base(217);

	match_assert(THIS_FILE, __LINE__Var + 1, transaction.current_selected_items.size()==get_count());

	multiselect_object.set_selection(transaction.focus_index, transaction.current_selected_items, true);
}

void block_field_extractor_base::update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection)
{
	match_line_base(228);

	if (field)
	{
		match_assert(THIS_FILE, __LINE__Var + 3, address);

		multiselect_object.update_selection(field, address, updater, selection);
	}
	else
	{
		multiselect_object.set_selection(selection.first_set_flag(), selection, false);
	}
}

void block_field_extractor_base::dispose_from_old_map()
{
	multiselect_object.reset(NULL);
	field_extractor_base::dispose_from_old_map();
}

void block_field_extractor_base::add_child_info(field_information_extractor *child)
{
	if (dynamic_cast<block_element_field_extractor *>(child))
	{
		field_extractor_base::add_child_info(child);
	}
}

bool block_field_extractor_base::can_edit()
{
	return editor_can_edit_block(get_tag_block()->get_tag_index(), get_tag_block());
}

void block_field_extractor_base::deactivate()
{
	multiselect_object.reset(NULL);
	editor_set_active_commands(0);
}

c_generic_block_field_extractor::c_generic_block_field_extractor(field_information_extractor *in_parent, unsigned long active_commands) :
	block_field_extractor_base(in_parent),
	m_block_interface(in_parent->get_tag_block()),
	m_active_commands(active_commands)
{
}

void block_field_extractor_base::activate()
{
	multiselect_object.reset(get_tag_block());
	multiselect_object.set_selection(NONE, bit_vector(0), false);
	initialize_new_element(NONE, multiselect_object.get_address());

	unsigned long commands = get_active_commands();

	editor_set_active_commands(can_edit() ? commands : commands & ~0xB);
}

void block_field_extractor_base::verify()
{
}

bool block_field_extractor_base::can_display_element(long index)
{
	return true;
}

void block_field_extractor_base::get_filters(array_template<s_field_filter> *filters)
{
	filters->clear();

	/* the scanner takes no NULL */
	void *base_address = offset_pointer((void *)NULL, 1);
	c_tag_field_scanner filter_field_scanner(get_fields(), base_address);

	filter_field_scanner.add_all_scan_types();

	while (filter_field_scanner.next())
	{
		if ((filter_field_scanner.id() == 'filt' || filter_field_scanner.id() == 'fil*') && filter_field_scanner.field()[1].type != _field_terminator)
		{
			s_field_filter new_filter;

			new_filter.field = filter_field_scanner.field() + 1;
			new_filter.offset = pointer_difference(base_address, filter_field_scanner.address());
			new_filter.priority = (long)filter_field_scanner.definition();
			*filters->get_new_element() = new_filter;
		}
	}

	filters->sort(field_filter_compare, NULL);
}

void block_field_extractor_base::get_folder_filters(array_template<s_field_filter> *filters)
{
	filters->clear();

	/* the scanner takes no NULL */
	void *base_address = offset_pointer((void *)NULL, 1);
	c_tag_field_scanner filter_field_scanner(get_fields(), base_address);

	filter_field_scanner.add_all_scan_types();

	while (filter_field_scanner.next())
	{
		if ((filter_field_scanner.id() == 'filx' || filter_field_scanner.id() == 'fil*') && filter_field_scanner.field()[1].type != _field_terminator)
		{
			tag_field const *filter_field = filter_field_scanner.field() + 1;
			s_field_filter new_filter;

			new_filter.field = filter_field;
			new_filter.offset = pointer_difference(base_address, filter_field_scanner.address());
			new_filter.priority = (long)filter_field_scanner.definition();
			*filters->get_new_element() = new_filter;
		}
		else if (tag_field_get_base_type(filter_field_scanner.field()) == _tag_field_type_block_index && filter_field_scanner.definition() == &g_scenario_editor_folder_block)
		{
			s_field_filter new_filter;

			new_filter.field = filter_field_scanner.field();
			new_filter.offset = pointer_difference(base_address, filter_field_scanner.address());
			new_filter.priority = LONG_MIN;
			*filters->get_new_element() = new_filter;
		}
		else if (filter_field_scanner.id() == 'cflt')
		{
			s_field_filter new_filter;

			new_filter.field = filter_field_scanner.field();
			new_filter.offset = NONE;
			new_filter.priority = NONE;
			*filters->get_new_element() = new_filter;
		}
	}

	filters->sort(field_filter_compare, NULL);
}
