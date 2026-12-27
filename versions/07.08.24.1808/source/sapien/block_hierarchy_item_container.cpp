/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_hierarchy_item_container.h"

#include "sapien/assert_cast.h"
#include "sapien/bit_vector.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/node_information_facade.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\block_hierarchy_item_container.cpp"

/* ---------- code */

block_hierarchy_item_container::block_hierarchy_item_container(WTL::CTreeItem const &parent_item, HTREEITEM insert_after, hierarchy_item_base *parent, node_information_facade *parent_facade, node_information_factory *factory, unsigned long flags) :
	hierarchy_item_container(parent_item, parent, parent_facade, factory, flags, false, insert_after)
{
	tree_item.SetImage(I_IMAGECALLBACK, I_IMAGECALLBACK);
	tree_item.SetText(LPSTR_TEXTCALLBACK);
}

void block_hierarchy_item_container::on_update(CTreelistviewView &view, bit_vector const &selected_items)
{
	match_line_base(23);

	match_assert(THIS_FILE, __LINE__Var + 2, selected_items.size()==1 && selected_items.get_flag(0));

	tree_item.SetText(LPSTR_TEXTCALLBACK);
	hierarchy_item_container::on_update(view, selected_items);
}

new_hierarchy_item *block_hierarchy_item_container::find_node(dword const *path, long path_length)
{
	new_hierarchy_item *result = NULL;

	if (path_length > 0)
	{
		field_information_extractor *extractor = node_info->get_field_extractor();
		block_element_field_extractor *element_extractor = assert_cast<block_element_field_extractor *>(extractor);

		if (path[0] == element_extractor->get_index())
		{
			result = this;

			if (path_length > 1)
			{
				long item_index;
				long item_count = items.size();
				new_hierarchy_item *node = NULL;

				for (item_index = 0; item_index < item_count && !node; item_index++)
				{
					node = items[item_index]->find_node(path + 1, path_length - 1);
				}

				result = node;
			}
		}
	}

	return result;
}

dword *block_hierarchy_item_container::save_node_path(dword *path, long path_length)
{
	dword *path_end = save_node_path_internal(path, path_length, parent);

	path_length = path_end ? path_length - (path_end - path) : 0;

	if (path_length > 0 && path_end)
	{
		field_information_extractor *extractor = node_info->get_field_extractor();
		block_element_field_extractor *element_extractor = assert_cast<block_element_field_extractor *>(extractor);

		*path_end = element_extractor->get_index();
		path_end++;
	}

	return path_end;
}

void block_hierarchy_item_container::on_delete_node()
{
	delete_child_nodes();
	parent->remove_child_node(this);
}

void block_hierarchy_item_container::delete_child_nodes()
{
	dynamic_array_wrapper<hierarchy_item_base *>::iterator item, last;

	for (item = items.begin(), last = items.end(); item != last; ++item)
	{
		(*item)->on_delete_node();
	}
}

void block_hierarchy_item_container::invalidate_name()
{
	tree_item.SetText(LPSTR_TEXTCALLBACK);
}

void block_hierarchy_item_container::reset_data()
{
	match_line_base(111);

	match_assert(THIS_FILE, __LINE__Var + 1, FALSE);
}

void block_hierarchy_item_container::set_index(long element_index)
{
	match_line_base(118);

	field_information_extractor *field_extractor = node_info->get_field_extractor();

	match_assert(THIS_FILE, __LINE__Var + 3, dynamic_cast<block_element_field_extractor*>(field_extractor));

	static_cast<block_element_field_extractor *>(field_extractor)->set_index(element_index);
	invalidate_name();
	hierarchy_item_container::reset_data();
}

void block_hierarchy_item_container::get_node_name(wchar_t *name, long maximum_length)
{
	match_line_base(131);

	field_information_extractor *field_extractor = node_info->get_field_extractor();

	match_assert(THIS_FILE, __LINE__Var + 3, name);
	match_assert(THIS_FILE, __LINE__Var + 5, dynamic_cast<block_element_field_extractor*>(field_extractor));

	static_cast<block_element_field_extractor *>(field_extractor)->get_name(name, maximum_length);
}
