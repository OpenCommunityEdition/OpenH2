/* ---------- headers */

#include "stdafx.h"
#include "sapien/organizer_node.h"

#include "sapien/hierarchy_item_container.h"
#include "sapien/node_information_factory.h"

/* ---------- code */

organizer_node::organizer_node(hierarchy_item_container *in_container, dynamic_array_wrapper<node_information_factory *> const &factories) :
	hierarchy_contained_item(in_container)
{
	long factory_count = factories.size();

	for (long index = 0; index < factory_count; index++)
	{
		if (factories[index]->can_create())
		{
			child_containers.push_back(new hierarchy_item_container(container->tree_item, this, container->node_info.get(), factories[index], NONE, true));
		}
	}
}

organizer_node::~organizer_node()
{
	long child_count = child_containers.size();

	for (long index = 0; index < child_count; index++)
	{
		delete child_containers[index];
		child_containers[index] = NULL;
	}

	child_containers.resize(0);
}

new_hierarchy_item *organizer_node::find_node(dword const *path, long path_length)
{
	new_hierarchy_item *node = NULL;

	if (path_length)
	{
		long child_count = child_containers.size();

		for (long index = 0; index < child_count && !node; index++)
		{
			node = child_containers[index]->find_node(path, path_length);
		}
	}

	return node;
}

void organizer_node::reset_data(CTreelistviewView &view)
{
	long child_count = child_containers.size();

	for (long index = 0; index < child_count; index++)
	{
		child_containers[index]->reset_data(view);
	}
}
