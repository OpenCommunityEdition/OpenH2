/* ---------- headers */

#include "stdafx.h"

#include "sapien/hierarchy_item_container.h"
#include "sapien/node_information_facade.h"
#include "sapien/visual_node_information.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\visual_node_information.cpp"

/* The pictures of the tree's image list. */
enum
{
	_node_image_closed_folder = 0,
	_node_image_open_folder,
	_node_image_item
};

/* ---------- code */

visual_node_information::visual_node_information(hierarchy_item_container *container) :
	hierarchy_contained_item(container)
{
}

void visual_node_information::on_node_get_disp_info(TVITEM &item, WTL::CTreeItem &tree_item)
{
	match_line_base(16);

	if (item.mask & (TVIF_IMAGE | TVIF_SELECTEDIMAGE))
	{
		switch (container->node_info->get_node_visual_type())
		{
			case 0:
				if (tree_item.GetState(TVIS_EXPANDED | TVIS_EXPANDEDONCE))
				{
					item.iImage = _node_image_open_folder;
					item.iSelectedImage = _node_image_open_folder;
				}
				else
				{
					item.iImage = _node_image_closed_folder;
					item.iSelectedImage = _node_image_open_folder;
				}
				break;

			case 1:
				item.iImage = _node_image_item;
				item.iSelectedImage = _node_image_item;
				break;

			default:
				match_unreachable(THIS_FILE, __LINE__Var + 24);
				break;
		}
	}

	if ((item.mask & TVIF_TEXT) && item.pszText != LPSTR_TEXTCALLBACK)
	{
		container->get_node_name(item.pszText, item.cchTextMax);
	}
}
