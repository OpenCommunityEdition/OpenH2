/* ---------- headers */

#include "stdafx.h"
#include "sapien/scenario_object_node_information_factory.h"

#include "sapien/generic_node_information.h"

/* ---------- code */

scenario_object_node_information_factory::scenario_object_node_information_factory(node_information_helper *helper, block_field_extractor_factory *extractor_factory, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data) :
	block_node_information_factory(extractor_factory, initialization_data, constant_data),
	helper(helper)
{
}

void scenario_object_node_information_factory::populate_new_node_info(generic_node_information_facade *information)
{
	information->add_helper(helper);
}
