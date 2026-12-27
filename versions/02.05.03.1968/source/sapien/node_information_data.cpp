/* ---------- headers */

#include "sapien/node_information_data.h"

#include "sapien/field_information_extractor.h"

/* ---------- code */

node_information_constant_data::node_information_constant_data() :
	edit_flags(0)
{
}

node_information_constant_data::node_information_constant_data(const node_information_constant_data &data) :
	node_tag(data.node_tag),
	node_name(data.node_name),
	visual_type(data.visual_type),
	edit_flags(data.edit_flags)
{
}

node_information_constant_data::~node_information_constant_data()
{
}

node_information_constant_data &node_information_constant_data::set_node_tag(unsigned long node_tag)
{
	this->node_tag = node_tag;

	return *this;
}

node_information_constant_data &node_information_constant_data::set_node_name(const char *node_name)
{
	this->node_name = node_name;

	return *this;
}

node_information_constant_data &node_information_constant_data::set_visual_type(long visual_type)
{
	this->visual_type = visual_type;

	return *this;
}

node_information_constant_data &node_information_constant_data::set_edit_flags(unsigned long edit_flags)
{
	this->edit_flags = edit_flags;

	return *this;
}

node_information_instance_data::node_information_instance_data()
{
}

node_information_instance_data::node_information_instance_data(const node_information_instance_data &data) :
	extractor(data.extractor),
	user_interface(data.user_interface),
	visual_info(data.visual_info)
{
}

node_information_instance_data::~node_information_instance_data()
{
}

node_information_instance_data &node_information_instance_data::set_user_interface(const boost::shared_ptr<selection_user_interface> &user_interface)
{
	this->user_interface = user_interface;

	return *this;
}

node_information_instance_data &node_information_instance_data::set_visual_info(const boost::shared_ptr<visual_node_info> &visual_info)
{
	this->visual_info = visual_info;

	return *this;
}

node_information_instance_data &node_information_instance_data::set_extractor(field_information_extractor *extractor)
{
	this->extractor.reset(extractor);

	return *this;
}
