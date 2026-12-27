#ifndef __SCENARIO_OBJECT_NODE_HELPER_H__
#define __SCENARIO_OBJECT_NODE_HELPER_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"
#include "sapien/node_information_helper.h"

/* ---------- types */

class scenario_object_collection;
class scenario_object_collection_helper;
class scenario_object_picker_container;

/* Shows the elements of a node's block as objects in the game view. */
class scenario_object_node_helper : public node_information_helper
{
public:
	scenario_object_node_helper(boost::shared_ptr<scenario_object_collection_helper> &helper, boost::shared_ptr<scenario_object_collection> &collection, boost::shared_ptr<scenario_object_picker_container> const &pickers);
	scenario_object_node_helper(boost::shared_ptr<scenario_object_collection_helper> &helper, boost::shared_ptr<scenario_object_collection> &collection, boost::shared_ptr<scenario_object_picker_container> const &pickers, node_information_helper *next_helper);

	virtual void reset(node_information_facade *facade);
	virtual void activate(node_information_facade *facade);
	virtual void deactivate(node_information_facade *owner);

	virtual void destroy(node_information_facade *facade)
	{
	}

private:
	boost::shared_ptr<scenario_object_collection_helper> &helper;
	boost::shared_ptr<scenario_object_collection> &collection;
	boost::shared_ptr<scenario_object_picker_container> pickers;
	node_information_helper *next_helper;
};

#endif // __SCENARIO_OBJECT_NODE_HELPER_H__
