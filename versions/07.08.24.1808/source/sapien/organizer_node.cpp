/* ---------- headers */

#include "stdafx.h"
#include "sapien/organizer_node.h"

#include "sapien/field_information_extractor.h"
#include "sapien/hierarchy_item_container.h"
#include "sapien/node_information_facade.h"
#include "sapien/node_information_factory.h"

/* ---------- constants */

enum
{
	/* the views in which the containers below an organizer appear: all but one */
	k_child_view_types = 0x17F
};

/* ---------- code */

organizer_node::organizer_node(hierarchy_item_container *in_container, dynamic_array_wrapper<node_information_factory *> const &factories) :
	hierarchy_contained_item(in_container)
{
	long factory_count = factories.size();

	for (long index = 0; index < factory_count; index++)
	{
		if (factories[index]->can_create())
		{
			child_containers.push_back(new hierarchy_item_container(container->tree_item, this, container->node_info.get(), factories[index], k_child_view_types, true, TVI_LAST));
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
		long index;
		long child_count = child_containers.size();

		for (index = 0; index < child_count && !node; index++)
		{
			node = child_containers[index]->find_node(path, path_length);
		}
	}

	return node;
}

void organizer_node::reset_data()
{
	long child_count = child_containers.size();

	for (long index = 0; index < child_count; index++)
	{
		child_containers[index]->reset_data();
	}
}

void organizer_node::dispose_data(CTreelistviewView &view)
{
	long child_count = child_containers.size();

	for (long index = 0; index < child_count; index++)
	{
		child_containers[index]->dispose_data(view);
	}
}

c_try_and_get_organizer_node::c_try_and_get_organizer_node(hierarchy_item_container *in_container, dynamic_array_wrapper<node_information_factory *> const &factories) :
	hierarchy_contained_item(in_container),
	factories(factories)
{
}

c_try_and_get_organizer_node::~c_try_and_get_organizer_node()
{
	delete_child_containers();
}

void c_try_and_get_organizer_node::create_child_containers()
{
	long factory_count = factories.size();

	for (long index = 0; index < factory_count; index++)
	{
		if (factories[index]->can_create())
		{
			child_containers.push_back(new hierarchy_item_container(container->tree_item, this, container->node_info.get(), factories[index], k_child_view_types, true, TVI_LAST));
		}
	}
}

void c_try_and_get_organizer_node::delete_child_containers()
{
	long child_count = child_containers.size();

	for (long index = 0; index < child_count; index++)
	{
		delete child_containers[index];
		child_containers[index] = NULL;
	}

	child_containers.resize(0);
}

new_hierarchy_item *c_try_and_get_organizer_node::find_node(dword const *path, long path_length)
{
	new_hierarchy_item *node = NULL;

	if (path_length)
	{
		long index;
		long child_count = child_containers.size();

		for (index = 0; index < child_count && !node; index++)
		{
			node = child_containers[index]->find_node(path, path_length);
		}
	}

	return node;
}

void c_try_and_get_organizer_node::reset_data()
{
	field_information_extractor *extractor = container->node_info->get_field_extractor();

	if (extractor && (extractor->get_address() || !extractor->get_parent()))
	{
		if (!child_containers.size())
		{
			create_child_containers();
		}
	}
	else
	{
		delete_child_containers();
	}

	long child_count = child_containers.size();

	for (long index = 0; index < child_count; index++)
	{
		child_containers[index]->reset_data();
	}
}

void c_try_and_get_organizer_node::dispose_data(CTreelistviewView &view)
{
	delete_child_containers();
}
