/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_hierarchy_filter_container.h"

#include "sapien/assert_cast.h"
#include "sapien/filtered_block_field_extractor.h"
#include "sapien/node_information_facade.h"

/* ---------- constants */

#define THIS_FILE ".\\block_hierarchy_filter_container.cpp"

/* ---------- code */

c_block_hierarchy_filter_container::c_block_hierarchy_filter_container(WTL::CTreeItem const &parent_item, HTREEITEM insert_after, hierarchy_item_base *parent, node_information_facade *parent_facade, node_information_factory *factory, unsigned long flags) :
	hierarchy_item_container(parent_item, parent, parent_facade, factory, flags, true, insert_after)
{
}

new_hierarchy_item *c_block_hierarchy_filter_container::find_node(dword const *path, long path_length)
{
	new_hierarchy_item *result = NULL;

	if (path_length > 0 && *path == assert_cast<c_filtered_block_field_extractor *>(node_info->get_field_extractor())->get_folder_id())
	{
		if (path_length > 1)
		{
			new_hierarchy_item *item = NULL;
			long item_count = items.size();

			for (long item_index = 0; item_index < item_count && !item; item_index++)
			{
				item = items[item_index]->find_node(path + 1, path_length - 1);
			}

			result = item;
		}
		else
		{
			result = this;
		}
	}

	return result;
}

dword *c_block_hierarchy_filter_container::save_node_path(dword *path, long path_length)
{
	dword *path_end = save_node_path_internal(path, path_length, parent);

	if (path_end && path_length - (path_end - path) > 0)
	{
		*path_end++ = assert_cast<c_filtered_block_field_extractor *>(node_info->get_field_extractor())->get_folder_id();
	}

	return path_end;
}

void c_block_hierarchy_filter_container::get_node_name(char *name, long maximum_length)
{
	field_information_extractor *extractor = node_info->get_field_extractor();

	match_assert(THIS_FILE, 89, name);

	assert_cast<c_filtered_block_field_extractor *>(extractor)->get_folder_name(name, maximum_length);
}

void c_block_hierarchy_filter_container::set_filter_value(long filter_value)
{
	assert_cast<c_filtered_block_field_extractor *>(node_info->get_field_extractor())->set_filter_value(filter_value);
	reset_data();
}
