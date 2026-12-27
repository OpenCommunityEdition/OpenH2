/* ---------- headers */

#include "stdafx.h"
#include "sapien/filtered_block_field_extractor.h"

#include "math/real_math.h"
#include "sapien/assert_cast.h"
#include "sapien/bit_vector.h"
#include "sapien/item_transactions.h"
#include "tag_files/editor_block_filter.h"
#include "tag_files/tag_group_editing.h"

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\filtered_block_field_extractor.cpp"

/* ---------- code */

unsigned long c_filtered_block_field_extractor::get_folder_id()
{
	return (unsigned long)m_field_filter.field ^ m_filter_value;
}

tag_block_interface *c_filtered_block_field_extractor::get_tag_block()
{
	return m_block_parent->get_tag_block();
}

long c_filtered_block_field_extractor::add_item()
{
	long index = m_block_parent->add_item();

	if (index != NONE)
	{
		initialize_new_element(index, m_block_parent->get_element_address(index));
	}

	return index;
}

void c_filtered_block_field_extractor::delete_selection(delete_item_transaction const &transaction)
{
	m_block_parent->delete_selection(transaction);
}

void c_filtered_block_field_extractor::set_selection(select_item_transaction const &transaction)
{
	m_block_parent->set_selection(transaction);
}

void c_filtered_block_field_extractor::update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection)
{
	m_block_parent->update(field, address, updater, selection);
}

bool c_filtered_block_field_extractor::can_display_field_data(tag_field const *field, void const *data, bit_vector const &selection)
{
	return m_block_parent->can_display_field_data(field, data, selection);
}

unsigned long c_filtered_block_field_extractor::get_filter_tag()
{
	return m_field_filter.field->id;
}

tag_block_definition const *c_filtered_block_field_extractor::get_block_definition()
{
	return m_block_parent->get_block_definition();
}

unsigned long c_filtered_block_field_extractor::get_active_commands()
{
	return m_block_parent->get_active_commands();
}

void c_filtered_block_field_extractor::initialize_new_element(long index, void *element)
{
	match_line_base(104);

	m_block_parent->initialize_new_element(index, element);

	if (m_field_filter.field->id == EDITOR_BLOCK_FILTER_ID)
	{
		c_editor_block_filter *folder_filter = (c_editor_block_filter *)m_field_filter.field->definition;

		match_assert(THIS_FILE, __LINE__Var + 6, folder_filter);

		folder_filter->element_set_value(element, m_filter_value);
	}
	else
	{
		switch (tag_field_get_base_type(m_field_filter.field))
		{
		case _tag_field_type_block_index:
			tag_field_set_block_index(m_field_filter.field, offset_pointer(element, m_field_filter.offset), m_filter_value);
			break;
		case _tag_field_type_enum:
			tag_field_set_enum(m_field_filter.field, offset_pointer(element, m_field_filter.offset), m_filter_value);
			break;
		case _tag_field_type_flags:
			tag_field_set_flag(m_field_filter.field, offset_pointer(element, m_field_filter.offset), m_filter_value, true);
			break;
		}
	}
}

bool c_filtered_block_field_extractor::can_display_element(long index)
{
	match_line_base(147);

	void *element = m_block_parent->get_element_address(index);
	bool visible = m_block_parent->can_display_element(index);

	if (visible)
	{
		if (m_field_filter.field->id == EDITOR_BLOCK_FILTER_ID)
		{
			c_editor_block_filter *folder_filter = (c_editor_block_filter *)m_field_filter.field->definition;

			match_assert(THIS_FILE, __LINE__Var + 10, folder_filter);

			visible = folder_filter->element_has_value(element, m_filter_value);
		}
		else
		{
			switch (tag_field_get_base_type(m_field_filter.field))
			{
			case _tag_field_type_block_index:
			case _tag_field_type_enum:
				visible = m_filter_value == tag_field_get_integer(m_field_filter.field, offset_pointer(element, m_field_filter.offset));
				break;
			case _tag_field_type_flags:
				visible = tag_field_test_flag(m_field_filter.field, offset_pointer(element, m_field_filter.offset), m_filter_value);
				break;
			}
		}
	}

	return visible;
}

void c_filtered_block_field_extractor::get_folder_name(wchar_t *name, long maximum_length)
{
	match_line_base(183);

	if (m_field_filter.field->id == EDITOR_BLOCK_FILTER_ID)
	{
		c_editor_block_filter *folder_filter = (c_editor_block_filter *)m_field_filter.field->definition;

		match_assert(THIS_FILE, __LINE__Var + 4, folder_filter);

		folder_filter->get_value_name(m_filter_value, name, maximum_length);
	}
	else
	{
		switch (tag_field_get_base_type(m_field_filter.field))
		{
		case _tag_field_type_block_index:
			{
				tag_block_interface *block_interface = resolve_block_reference((tag_block_definition const *)m_field_filter.field->definition);

				if (block_interface)
				{
					block_interface->get_element_name(m_filter_value, name, maximum_length);
				}
				else
				{
					csstrnzcpy(name, L"", maximum_length);
				}
			}
			break;
		case _tag_field_type_enum:
			{
				enum_definition const *definition = (enum_definition const *)m_field_filter.field->definition;

				if (IN_RANGE(m_filter_value, 0, definition->count - 1))
				{
					csstrnzcpy(name, c_string_resource(definition->strings[m_filter_value]).c_str(), maximum_length);
				}
				else
				{
					csstrnzcpy(name, c_string_resource(557).c_str(), maximum_length);
				}
			}
			break;
		case _tag_field_type_flags:
			{
				flags_definition const *definition = (flags_definition const *)m_field_filter.field->definition;

				if (IN_RANGE(m_filter_value, 0, definition->count - 1))
				{
					csstrnzcpy(name, c_string_resource(definition->strings[m_filter_value]).c_str(), maximum_length);
				}
				else
				{
					csstrnzcpy(name, c_string_resource(557).c_str(), maximum_length);
				}
			}
			break;
		default:
			match_vassert(THIS_FILE, __LINE__Var + 58, false, "unfilterable field used as filter");
			break;
		}
	}
}

void c_filtered_block_field_extractor::set_filter_value(long filter_value)
{
	m_filter_value = filter_value;
}

void c_filtered_block_field_extractor::activate()
{
	m_block_parent->activate();
}

void c_filtered_block_field_extractor::deactivate()
{
	m_block_parent->deactivate();
}

void c_filtered_block_field_extractor_factory::set_next_filter(s_field_filter const &field_filter, long filter_value)
{
	m_next_field_filter = field_filter;
	m_next_filter_value = filter_value;
}

c_filtered_block_field_extractor::c_filtered_block_field_extractor(block_field_extractor_base *block_parent, s_field_filter const &field_filter, long filter_value) :
	block_field_extractor_base(block_parent),
	m_block_parent(block_parent),
	m_field_filter(field_filter),
	m_filter_value(filter_value)
{
	match_line_base(16);

	match_assert(THIS_FILE, __LINE__Var + 6, m_block_parent);
}

c_filtered_block_field_extractor_factory::c_filtered_block_field_extractor_factory() :
	m_next_filter_value(NONE)
{
	csmemset(&m_next_field_filter, 0, sizeof(m_next_field_filter));
}

field_information_extractor *c_filtered_block_field_extractor_factory::create(field_information_extractor *parent)
{
	match_line_base(285);

	match_assert(THIS_FILE, __LINE__Var + 1, m_next_field_filter.field!=NULL);

	c_filtered_block_field_extractor *extractor = new c_filtered_block_field_extractor(assert_cast<block_field_extractor_base *>(parent), m_next_field_filter, m_next_filter_value);

	csmemset(&m_next_field_filter, 0, sizeof(m_next_field_filter));
	m_next_filter_value = NONE;

	return extractor;
}
