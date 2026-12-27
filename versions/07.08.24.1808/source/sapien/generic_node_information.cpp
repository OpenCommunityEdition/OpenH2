/* ---------- headers */

#include "stdafx.h"
#include "sapien/generic_node_information.h"
#include "sapien/block_field_extractor.h"
#include "sapien/editor.h"
#include "sapien/node_information_helper.h"
#include "sapien/selection_user_interface.h"

#include <algorithm>

#include <boost/bind.hpp>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\generic_node_information.cpp"

/* ---------- code */

generic_node_information_facade::generic_node_information_facade(node_information_instance_data const &instance_data, node_information_constant_data const &constant_data) :
	node_information_instance_data(instance_data),
	node_information_constant_data(constant_data)
{
}

generic_node_information_facade::~generic_node_information_facade()
{
	std::for_each(helpers.begin(), helpers.end(), boost::bind(&node_information_helper::destroy, _1, this));
}

void generic_node_information_facade::reset()
{
	std::for_each(helpers.begin(), helpers.end(), boost::bind(&node_information_helper::reset, _1, this));

	if (get_field_extractor())
	{
		extractor->reset();
	}
}

void generic_node_information_facade::activate()
{
	std::for_each(helpers.begin(), helpers.end(), boost::bind(&node_information_helper::activate, _1, this));

	if (get_field_extractor())
	{
		extractor->activate();
	}

	if (get_user_interface())
	{
		user_interface->activate();
	}
}

void generic_node_information_facade::deactivate()
{
	std::for_each(helpers.begin(), helpers.end(), boost::bind(&node_information_helper::deactivate, _1, this));

	if (get_field_extractor())
	{
		extractor->deactivate();
	}

	if (get_user_interface())
	{
		user_interface->deactivate();
	}
}

field_information_extractor *generic_node_information_facade::get_field_extractor()
{
	return extractor.get();
}

selection_user_interface *generic_node_information_facade::get_user_interface()
{
	return !editor_globals.no_render ? user_interface.get() : NULL;
}

visual_node_info *generic_node_information_facade::get_visual_info()
{
	return visual_info.get();
}

char const *generic_node_information_facade::get_node_name()
{
	return node_name;
}

long generic_node_information_facade::get_node_visual_type()
{
	return visual_type;
}

unsigned long generic_node_information_facade::get_node_tag()
{
	return node_tag;
}

void generic_node_information_facade::initialize_for_new_map()
{
	if (get_field_extractor())
	{
		extractor->initialize_for_new_map();
	}
}

void generic_node_information_facade::dispose_from_old_map()
{
	if (get_field_extractor())
	{
		extractor->dispose_from_old_map();
	}
}

void generic_node_information_facade::update_data(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &items)
{
	if (get_field_extractor())
	{
		extractor->update(field, address, updater, items);
	}
}

long generic_node_information_facade::add_item()
{
	block_field_extractor_base *block_extractor = dynamic_cast<block_field_extractor_base *>(get_field_extractor());

	return block_extractor ? block_extractor->add_item() : NONE;
}

void generic_node_information_facade::set_selection(select_item_transaction const &transaction)
{
	if (get_field_extractor())
	{
		extractor->set_selection(transaction);
	}
}

void generic_node_information_facade::delete_selected_items(delete_item_transaction const &transaction)
{
	block_field_extractor_base *block_extractor = dynamic_cast<block_field_extractor_base *>(get_field_extractor());

	if (block_extractor)
	{
		block_extractor->delete_selection(transaction);
	}
}

long generic_node_information_facade::get_count()
{
	block_field_extractor_base *block_extractor = dynamic_cast<block_field_extractor_base *>(get_field_extractor());

	return block_extractor ? block_extractor->get_count() : 1;
}

bool generic_node_information_facade::can_edit()
{
	return get_field_extractor() ? extractor->can_edit() : false;
}

bool generic_node_information_facade::can_display()
{
	return get_field_extractor() ? extractor->can_display() : false;
}

bool generic_node_information_facade::should_enumerate_blocks()
{
	return TEST_FLAG(edit_flags, 0);
}

bool generic_node_information_facade::is_block()
{
	return dynamic_cast<block_field_extractor_base *>(get_field_extractor()) != NULL;
}

void generic_node_information_facade::add_helper(node_information_helper *helper)
{
	match_line_base(30);

	match_assert(THIS_FILE, __LINE__Var + 1, helper);

	helpers.push_back(helper);
}
