/* ---------- headers */

#include "stdafx.h"
#include "sapien/scenario_object_node_information_factory.h"
#include "sapien/generic_node_information.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\scenario_object_node_information_factory.cpp"

/* ---------- code */

scenario_object_node_information_factory::scenario_object_node_information_factory(node_information_helper *new_helper, block_field_extractor_base_factory *block_extractor_factory, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data) :
	block_node_information_factory(block_extractor_factory, initialization_data, constant_data),
	helper(new_helper)
{
	match_line_base(10);
	match_assert(THIS_FILE, __LINE__Var + 4, helper);
}

scenario_object_node_information_factory::scenario_object_node_information_factory(node_information_helper *new_helper, block_field_extractor_base_factory *block_extractor_factory, node_information_constant_data const &block_constant_data, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data) :
	block_node_information_factory(block_extractor_factory, block_constant_data, initialization_data, constant_data),
	helper(new_helper)
{
	match_line_base(23);
	match_assert(THIS_FILE, __LINE__Var + 4, helper);
}

void scenario_object_node_information_factory::populate_new_node_info(generic_node_information_facade *node_info)
{
	node_info->add_helper(helper);
}
