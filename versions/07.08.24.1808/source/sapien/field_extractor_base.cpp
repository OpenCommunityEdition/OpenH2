#include "stdafx.h"

/* ---------- headers */

#include "sapien/field_extractor_base.h"

#include "sapien/selection_updater.h"

#include "tag_files/tag_groups.h"

#include <algorithm>
#include <functional>
#include <typeinfo>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\field_extractor_base.cpp"

/* ---------- code */

field_extractor_base::field_extractor_base(field_information_extractor *parent) :
	parent(parent)
{
}

field_extractor_base::~field_extractor_base()
{
	match_line_base(17);

	match_assert(THIS_FILE, __LINE__Var + 11, child_extractors.size()==0);

	if (parent)
	{
		parent->remove_child_info(this);
	}
}

long field_extractor_base::get_tag_index()
{
	return parent ? parent->get_tag_index() : NONE;
}

tag_field const *field_extractor_base::get_fields()
{
	return parent ? parent->get_fields() : NULL;
}

void *field_extractor_base::get_address()
{
	return parent ? parent->get_address() : NULL;
}

bool field_extractor_base::can_display_field(tag_field const *field)
{
	return true;
}

bool field_extractor_base::can_display_field_data(tag_field const *field, void const *address, bit_vector const &selection)
{
	return true;
}

bool field_extractor_base::can_edit_field_data(tag_field const *field, void const *address, bit_vector const &selection)
{
	return true;
}

tag_block_interface *field_extractor_base::resolve_block_reference(tag_block_definition const *definition)
{
	return parent ? parent->resolve_block_reference(definition) : NULL;
}

tag_block_interface *field_extractor_base::get_tag_block()
{
	return parent ? parent->get_tag_block() : NULL;
}

__int64 field_extractor_base::get_tag_offset()
{
	return parent ? parent->get_tag_offset() : NONE;
}

void field_extractor_base::set_selection(select_item_transaction const &transaction)
{
}

void field_extractor_base::update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection)
{
	if (field)
	{
		switch (field->type)
		{
		case _field_block:
		case _field_data:
			break;
		default:
			/* the address is const in the declaration, but it is where the data goes */
			updater.update(field, (void *)address);
			break;
		}
	}
}

void field_extractor_base::initialize_for_new_map()
{
	std::for_each(child_extractors.begin(), child_extractors.end(), std::mem_fun(&field_information_extractor::initialize_for_new_map));
}

void field_extractor_base::reset()
{
	std::for_each(child_extractors.begin(), child_extractors.end(), std::mem_fun(&field_information_extractor::reset));
}

void field_extractor_base::dispose_from_old_map()
{
	std::for_each(child_extractors.begin(), child_extractors.end(), std::mem_fun(&field_information_extractor::dispose_from_old_map));
}

field_information_extractor *field_extractor_base::get_parent()
{
	return parent;
}

void field_extractor_base::add_child_info(field_information_extractor *child)
{
	child_extractors.push_back(child);
}

void field_extractor_base::remove_child_info(field_information_extractor *child)
{
	field_information_extractor **begin = child_extractors.begin();
	field_information_extractor **iterator = std::find(begin, child_extractors.end(), child);

	if (iterator != child_extractors.end())
	{
		child_extractors.delete_element(iterator - begin);
	}
}

bool field_extractor_base::can_edit()
{
	return false;
}

bool field_extractor_base::can_display()
{
	return (typeid(*this) != typeid(field_extractor_base)) != 0;
}

void field_extractor_base::activate()
{
}

void field_extractor_base::deactivate()
{
}
