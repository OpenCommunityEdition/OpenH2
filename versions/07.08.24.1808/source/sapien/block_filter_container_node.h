#ifndef __BLOCK_FILTER_CONTAINER_NODE_H__
#define __BLOCK_FILTER_CONTAINER_NODE_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"
#include "sapien/block_field_extractor_base.h"
#include "sapien/hierarchy_item_base.h"

/* ---------- types */

class block_node_information_factory;
class c_block_hierarchy_filter_container;

/* Shows a block in containers of its own, one for each folder. */
class c_block_filter_container_node : public hierarchy_contained_item
{
public:
	c_block_filter_container_node(hierarchy_item_container *container, block_field_extractor_base *extractor, block_node_information_factory *factory);
	virtual ~c_block_filter_container_node();

	virtual new_hierarchy_item *find_node(dword const *path, long path_length);
	virtual dword *save_node_path(dword *path, long path_length);
	virtual void reset_data();
	virtual void dispose_data(CTreelistviewView &view);
	virtual HTREEITEM get_last_tree_item();

	virtual void navigate_to_folder(long folder_index);

private:
	struct s_folder
	{
		tag_field const *field;
		long filter_value;

		/* nothing in this class sets or reads it */
		long unused;

		c_block_hierarchy_filter_container *container;
	};

	void update_folders();

	/* the names of these two are guesses */
	void insert_folder(HTREEITEM insert_after, long folder_index, s_field_filter const &filter, long filter_value);
	void set_folder_filter_value(s_folder *folder, long filter_value);

	/* set by nobody here */
	long m_unused;

	/* for each filter the index of its first folder, NONE if it has none, and the number of its folders */
	array_template<s_field_filter> m_filters;
	array_template<long> m_first_folder_indices;
	array_template<long> m_folder_counts;

	block_node_information_factory *m_factory;
	block_field_extractor_base *m_extractor;
	array_template<s_folder> m_folders;
};

#endif // __BLOCK_FILTER_CONTAINER_NODE_H__
