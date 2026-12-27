/* ---------- headers */

#include "stdafx.h"
#include "node_information_factory_base.h"

/* ---------- code */

node_information_factory_base::node_information_factory_base(node_information_factory *const parent)
{
	if (parent)
	{
		parent->add_child_factory(this);
	}
}

void node_information_factory_base::add_child_factory(node_information_factory *factory)
{
	m_child_factories.push_back(factory);
}
