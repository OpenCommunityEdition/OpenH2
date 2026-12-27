/* ---------- headers */

#include "stdafx.h"
#include "sapien/scenario_object_node_helper.h"
#include "sapien/assert_cast.h"
#include "sapien/create_tool_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/node_information_facade.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/tag_block_interface.h"

/* ---------- code */

scenario_object_node_helper::scenario_object_node_helper(boost::shared_ptr<scenario_object_collection_helper> &helper, boost::shared_ptr<scenario_object_collection> &collection, boost::shared_ptr<scenario_object_picker_container> const &pickers) :
	helper(helper),
	collection(collection),
	pickers(pickers),
	referenced_block(NULL)
{
}

void scenario_object_node_helper::reset(node_information_facade *facade)
{
	create_tool_interface *create_tool = facade->get_user_interface() ? assert_cast<create_tool_interface *>(facade->get_user_interface()) : NULL;
	tag_block_interface *block = facade->get_field_extractor()->get_tag_block();

	if (referenced_block)
	{
		block->resolve_block_reference(referenced_block);
	}
	collection->set_block_information(block, helper.get(), pickers.get());
	if (create_tool)
	{
		create_tool->set_object_collection(collection.get());
	}
}

void scenario_object_node_helper::activate(node_information_facade *facade)
{
	reset(facade);
}
