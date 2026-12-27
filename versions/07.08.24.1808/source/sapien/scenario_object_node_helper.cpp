/* ---------- headers */

#include "stdafx.h"
#include "sapien/scenario_object_node_helper.h"
#include "sapien/assert_cast.h"
#include "sapien/create_tool_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/node_information_facade.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/tag_block_interface.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\scenario_object_node_helper.cpp"

/* ---------- globals */

node_information_facade *g_active_node_info;

/* ---------- code */

scenario_object_node_helper::scenario_object_node_helper(boost::shared_ptr<scenario_object_collection_helper> &helper, boost::shared_ptr<scenario_object_collection> &collection, boost::shared_ptr<scenario_object_picker_container> const &pickers) :
	helper(helper),
	collection(collection),
	pickers(pickers),
	next_helper(NULL)
{
}

scenario_object_node_helper::scenario_object_node_helper(boost::shared_ptr<scenario_object_collection_helper> &helper, boost::shared_ptr<scenario_object_collection> &collection, boost::shared_ptr<scenario_object_picker_container> const &pickers, node_information_helper *next_helper) :
	helper(helper),
	collection(collection),
	pickers(pickers),
	next_helper(next_helper)
{
}

void scenario_object_node_helper::reset(node_information_facade *facade)
{
	if (g_active_node_info == facade)
	{
		create_tool_interface *create_tool = facade->get_user_interface() ? assert_cast<create_tool_interface *>(facade->get_user_interface()) : NULL;
		field_information_extractor *field_extractor = facade->get_field_extractor();
		tag_block_interface *block = field_extractor->get_tag_block();

		collection->set_block_information(field_extractor, block, helper.get(), pickers.get());

		if (create_tool)
		{
			create_tool->set_object_collection(collection.get());
			create_tool->reset();
		}
	}

	if (next_helper)
	{
		next_helper->reset(facade);
	}
}

void scenario_object_node_helper::activate(node_information_facade *facade)
{
	match_line_base(62);
	match_assert(THIS_FILE, __LINE__Var + 1, g_active_node_info==NULL);

	g_active_node_info = facade;
	reset(facade);
}

void scenario_object_node_helper::deactivate(node_information_facade *owner)
{
	match_line_base(73);
	match_assert(THIS_FILE, __LINE__Var + 1, g_active_node_info==owner);

	g_active_node_info = NULL;
}
