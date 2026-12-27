#ifndef __NODE_INFORMATION_DATA_H__
#define __NODE_INFORMATION_DATA_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"

/* ---------- types */

class field_information_extractor;
class selection_user_interface;
class visual_node_info;

/* What is the same for every node that a factory makes. */
struct node_information_constant_data
{
	node_information_constant_data();
	node_information_constant_data(const node_information_constant_data &data);
	~node_information_constant_data();

	node_information_constant_data &set_node_tag(unsigned long node_tag);
	node_information_constant_data &set_node_name(const char *node_name);
	node_information_constant_data &set_visual_type(long visual_type);
	node_information_constant_data &set_edit_flags(unsigned long edit_flags);

	unsigned long node_tag;
	const char *node_name;
	long visual_type;
	unsigned long edit_flags;
};

/* What belongs to one node. */
struct node_information_instance_data
{
	node_information_instance_data();
	node_information_instance_data(const node_information_instance_data &data);
	~node_information_instance_data();

	node_information_instance_data &set_user_interface(const boost::shared_ptr<selection_user_interface> &user_interface);
	node_information_instance_data &set_visual_info(const boost::shared_ptr<visual_node_info> &visual_info);
	node_information_instance_data &set_extractor(field_information_extractor *extractor);

	boost::shared_ptr<field_information_extractor> extractor;
	boost::shared_ptr<selection_user_interface> user_interface;
	boost::shared_ptr<visual_node_info> visual_info;
};

#endif // __NODE_INFORMATION_DATA_H__
