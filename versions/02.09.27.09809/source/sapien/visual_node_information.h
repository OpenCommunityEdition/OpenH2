#ifndef __VISUAL_NODE_INFORMATION_H__
#define __VISUAL_NODE_INFORMATION_H__
#pragma once

/* ---------- headers */

#include "sapien/hierarchy_item_base.h"

/* ---------- types */

/* A contained node with an icon and a name. */
class visual_node_information : public hierarchy_contained_item
{
public:
	visual_node_information(hierarchy_item_container *container);

	virtual void on_node_get_disp_info(TVITEM &item, WTL::CTreeItem &tree_item);
};

#endif // __VISUAL_NODE_INFORMATION_H__
