#ifndef __NODE_INFORMATION_FACTORY_BASE_H__
#define __NODE_INFORMATION_FACTORY_BASE_H__
#pragma once

/* ---------- headers */

#include "node_information_factory.h"
#include "utility_wrappers.h"

/* ---------- types */

class node_information_factory_base : public node_information_factory
{
public:
	node_information_factory_base(node_information_factory *const parent);

	virtual void add_child_factory(node_information_factory *factory);

protected:
	dynamic_array_wrapper<node_information_factory *> m_child_factories;
};

#endif // __NODE_INFORMATION_FACTORY_BASE_H__
