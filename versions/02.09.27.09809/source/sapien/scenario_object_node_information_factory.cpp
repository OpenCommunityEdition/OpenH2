/* ---------- headers */

#include "stdafx.h"
#include "sapien/scenario_object_node_information_factory.h"
#include "sapien/generic_node_information.h"

/* ---------- constants */

#define THIS_FILE ".\\scenario_object_node_information_factory.cpp"

/* ---------- code */

scenario_object_node_information_factory::scenario_object_node_information_factory(node_information_helper *helper, block_field_extractor_base_factory *block_extractor_factory, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data) :
	block_node_information_factory(block_extractor_factory, initialization_data, constant_data),
	helper(helper)
{
	match_assert(THIS_FILE, 14, helper);
}

void scenario_object_node_information_factory::populate_new_node_info(generic_node_information_facade *node_info)
{
	node_info->add_helper(helper);
}
