#ifndef __INFO_NODE_H__
#define __INFO_NODE_H__
#pragma once

/* ---------- headers */

#include "sapien/hierarchy_item_base.h"

/* ---------- types */

/* A contained node on which the focus has no effect. Nothing in the program creates one: only the name of the class is known (RTTI), that of the file is a guess. */
class info_node : public hierarchy_contained_item
{
public:
	info_node(hierarchy_item_container *container);

	virtual void on_node_set_focus(CTreelistviewView &view);
	virtual void on_node_lose_focus(CTreelistviewView &view);
};

#endif // __INFO_NODE_H__
