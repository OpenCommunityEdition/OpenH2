#ifndef __SCENARIO_OBJECT_NODE_INFORMATION_FACTORY_H__
#define __SCENARIO_OBJECT_NODE_INFORMATION_FACTORY_H__
#pragma once

/* ---------- headers */

#include "sapien/block_node_information_factory.h"

/* ---------- forward declarations */

class node_information_helper;

/* ---------- types */

/* A block_node_information_factory that gives its nodes a helper. */
class scenario_object_node_information_factory : public block_node_information_factory
{
public:
	scenario_object_node_information_factory(node_information_helper *helper, block_field_extractor_factory *extractor_factory, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data);

protected:
	virtual void populate_new_node_info(generic_node_information_facade *information);

private:
	node_information_helper *helper;
};

#endif // __SCENARIO_OBJECT_NODE_INFORMATION_FACTORY_H__
