#ifndef __NODE_INFORMATION_FACTORY_DATA_H__
#define __NODE_INFORMATION_FACTORY_DATA_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"

/* ---------- types */

class node_information_factory;
class field_extractor_factory;
class selection_user_interface;
class visual_node_info;

struct node_factory_initialization_data
{
	node_factory_initialization_data();
	node_factory_initialization_data(const node_factory_initialization_data &data);
	~node_factory_initialization_data();

	node_factory_initialization_data &set_parent(node_information_factory &parent_factory);
	node_factory_initialization_data &set_parent(node_information_factory *parent_factory);
	node_factory_initialization_data &set_extractor(field_extractor_factory *extractor);
	node_factory_initialization_data &set_extractor(const boost::shared_ptr<field_extractor_factory> &extractor);
	node_factory_initialization_data &set_user_interface(selection_user_interface *user_interface);
	node_factory_initialization_data &set_user_interface(const boost::shared_ptr<selection_user_interface> &user_interface);
	node_factory_initialization_data &set_visual_info(visual_node_info *visual_info);
	node_factory_initialization_data &set_visual_info(const boost::shared_ptr<visual_node_info> &visual_info);
	node_factory_initialization_data &set_view_types(unsigned long view_types);

	node_information_factory *parent_factory;
	boost::shared_ptr<field_extractor_factory> extractor_factory;
	boost::shared_ptr<selection_user_interface> user_interface;
	boost::shared_ptr<visual_node_info> visual_info;
	unsigned long view_types;
};

#endif // __NODE_INFORMATION_FACTORY_DATA_H__
