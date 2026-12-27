/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_tree_view_node.h"
#include "sapien/bit_vector.h"
#include "sapien/block_field_extractor.h"
#include "sapien/block_hierarchy_item_container.h"
#include "sapien/block_node_information_factory.h"
#include "sapien/item_transactions.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "block_tree_view_node.cpp"

enum
{
	TREE_NODE_PATH_TAG = 'tree'
};

/* ---------- code */

dword *block_tree_view_node::save_node_path(dword *path, long path_length)
{
	dword *result = save_node_path_internal(path, path_length, container);

	if (result && path_length - (result - path) > 0)
	{
		*result++ = TREE_NODE_PATH_TAG;
	}

	return result;
}

block_tree_view_node::block_tree_view_node(hierarchy_item_container *container, block_field_extractor *extractor, block_node_information_factory *factory) :
	hierarchy_contained_item(container),
	m_factory(factory),
	m_extractor(extractor),
	m_resetting(false)
{
}

block_tree_view_node::~block_tree_view_node()
{
	long count = child_items.size();

	for (long index = 0; index < count; index++)
	{
		delete child_items[index];
		child_items[index] = NULL;
	}

	child_items.resize(0);
}

new_hierarchy_item *block_tree_view_node::find_node(dword const *path, long path_length)
{
	new_hierarchy_item *result = NULL;

	if (path_length > 1 && *path == TREE_NODE_PATH_TAG)
	{
		long count = child_items.size();

		for (long index = 0; index < count && !result; index++)
		{
			result = child_items[index]->find_node(path + 1, path_length - 1);
		}
	}

	return result;
}

void block_tree_view_node::add_children(CTreelistviewView &view, long start_index, long count)
{
	match_assert(THIS_FILE, 78, start_index==child_items.size());

	child_items.resize(start_index + count);

	while (count)
	{
		count--;
		child_items[start_index] = m_factory->create_and_populate_block_hierarchy(container->tree_item, this, container->node_info.get(), start_index);
		child_items[start_index]->reset_data(view, start_index);
		start_index++;
	}
}

void block_tree_view_node::on_new_item(CTreelistviewView &view, new_item_transaction const &transaction)
{
	match_assert(THIS_FILE, 94, transaction.new_index==child_items.size());
	add_children(view, child_items.size(), 1);
	match_assert(THIS_FILE, 96, child_items.size()==transaction.new_index+1);

	TVITEM item;

	item.cChildren = child_items.size();
	item.hItem = container->tree_item.m_hTreeItem;
	item.mask = TVIF_HANDLE | TVIF_CHILDREN;
	container->tree_item.m_pTreeView->SetItem(&item);

	if (child_items.size())
	{
		container->tree_item.Expand(TVE_EXPAND);
	}
}

void block_tree_view_node::reset_data(CTreelistviewView &view)
{
	if (!m_resetting)
	{
		m_resetting = true;

		long old_count = child_items.size();
		long block_count = m_extractor->get_count();

		if (old_count > block_count)
		{
			for (long index = old_count - 1; index >= block_count; index--)
			{
				child_items[index]->on_delete_node(view);
			}
		}
		else if (old_count < block_count)
		{
			add_children(view, old_count, block_count - old_count);
		}

		match_assert(THIS_FILE, 164, child_items.size()==block_count);

		for (long child_index = 0; child_index < block_count; child_index++)
		{
			child_items[child_index]->reset_data(view, child_index);
		}

		m_resetting = false;
	}
}

void block_tree_view_node::remove_child(CTreelistviewView &view, long index)
{
	match_assert(THIS_FILE, 179, index>=0 && index<child_items.size());

	delete child_items[index];
	dynamic_array_delete_element(&child_items, index);
}

void block_tree_view_node::on_update(CTreelistviewView &view, bit_vector const &selected_items)
{
	for (long index = selected_items.first_set_flag(); index != NONE; index = selected_items.next_set_flag(index))
	{
		child_items[index]->tree_item.SetText(LPSTR_TEXTCALLBACK);
	}
}

void block_tree_view_node::on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction)
{
	for (long index = transaction.deleted_items.prev_set_flag(NONE); index != NONE; index = transaction.deleted_items.prev_set_flag(index))
	{
		remove_child(view, index);
	}

	reset_data(view);
}

void block_tree_view_node::remove_child_node(CTreelistviewView &view, new_hierarchy_item *child)
{
	match_assert(THIS_FILE, 130, dynamic_cast<block_hierarchy_item_container *>(child));

	remove_child(view, std::find(child_items.begin(), child_items.end(), child) - child_items.begin());
	reset_data(view);
}
