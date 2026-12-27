/* ---------- headers */

#include "stdafx.h"
#include "node_information_factory_data.h"
#include "sapien/field_information_extractor.h"
#include "sapien/selection_user_interface.h"
#include "sapien/visual_node_info.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\node_information_factory_data.cpp"

/* ---------- code */

node_factory_initialization_data &node_factory_initialization_data::set_parent(node_information_factory &parent_factory)
{
	this->parent_factory = &parent_factory;

	return *this;
}

node_factory_initialization_data &node_factory_initialization_data::set_parent(node_information_factory *parent_factory)
{
	match_line_base(32);

	match_assert(THIS_FILE, __LINE__Var + 1, parent_factory==NULL);

	return *this;
}

node_factory_initialization_data &node_factory_initialization_data::set_view_types(unsigned long view_types)
{
	this->view_types = view_types;

	return *this;
}

node_factory_initialization_data::~node_factory_initialization_data()
{
}

node_factory_initialization_data::node_factory_initialization_data()
	: parent_factory(NULL), view_types(0)
{
}

node_factory_initialization_data::node_factory_initialization_data(const node_factory_initialization_data &data)
	: parent_factory(data.parent_factory), extractor_factory(data.extractor_factory), user_interface(data.user_interface), visual_info(data.visual_info), view_types(data.view_types)
{
}

node_factory_initialization_data &node_factory_initialization_data::set_extractor(const boost::shared_ptr<field_extractor_factory> &extractor)
{
	extractor_factory = extractor;

	return *this;
}

node_factory_initialization_data &node_factory_initialization_data::set_user_interface(const boost::shared_ptr<selection_user_interface> &user_interface)
{
	this->user_interface = user_interface;

	return *this;
}

node_factory_initialization_data &node_factory_initialization_data::set_visual_info(const boost::shared_ptr<visual_node_info> &visual_info)
{
	this->visual_info = visual_info;

	return *this;
}

node_factory_initialization_data &node_factory_initialization_data::set_extractor(field_extractor_factory *extractor)
{
	extractor_factory.reset(extractor);

	return *this;
}

node_factory_initialization_data &node_factory_initialization_data::set_user_interface(selection_user_interface *user_interface)
{
	this->user_interface.reset(user_interface);

	return *this;
}

node_factory_initialization_data &node_factory_initialization_data::set_visual_info(visual_node_info *visual_info)
{
	this->visual_info.reset(visual_info);

	return *this;
}
