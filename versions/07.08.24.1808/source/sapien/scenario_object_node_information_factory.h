#ifndef __SCENARIO_OBJECT_NODE_INFORMATION_FACTORY_H__
#define __SCENARIO_OBJECT_NODE_INFORMATION_FACTORY_H__
#pragma once

/* ---------- headers */

#include "sapien/block_node_information_factory.h"

/* ---------- types */

class node_information_helper;

/* Makes the node of a block whose elements are placed in the game view: the helper follows what happens to it. */
class scenario_object_node_information_factory : public block_node_information_factory
{
public:
	scenario_object_node_information_factory(node_information_helper *new_helper, block_field_extractor_base_factory *block_extractor_factory, node_information_constant_data const &block_constant_data, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data);
	scenario_object_node_information_factory(node_information_helper *new_helper, block_field_extractor_base_factory *block_extractor_factory, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data);

protected:
	virtual void populate_new_node_info(generic_node_information_facade *node_info);

private:
	node_information_helper *helper;
};

#endif // __SCENARIO_OBJECT_NODE_INFORMATION_FACTORY_H__
