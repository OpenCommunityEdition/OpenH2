/* ---------- headers */

#include "stdafx.h"
#include "sapien/info_node.h"

/* ---------- code */

info_node::info_node(hierarchy_item_container *container) :
	hierarchy_contained_item(container)
{
}

void info_node::on_node_set_focus(CTreelistviewView &view)
{
}

void info_node::on_node_lose_focus(CTreelistviewView &view)
{
}
