#ifndef __NEW_HIERARCHY_ITEMS_H__
#define __NEW_HIERARCHY_ITEMS_H__
#pragma once

/* ---------- types */

class generic_node_information_factory;
class new_hierarchy_item;

/* ---------- prototypes */

generic_node_information_factory *get_entire_hierarchy();

new_hierarchy_item *create_hierarchy(WTL::CTreeViewCtrlEx &tree_view);
void destroy_hierarchy(new_hierarchy_item *hierarchy);

#endif // __NEW_HIERARCHY_ITEMS_H__
