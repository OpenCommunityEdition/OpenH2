#ifndef __CLUSTERPAINT_TOOL_IMPLEMENTATION_H__
#define __CLUSTERPAINT_TOOL_IMPLEMENTATION_H__
#pragma once

/* ---------- headers */

#include "sapien/clusterpaint_tool_interface.h"

/* ---------- classes */

class clusterpaint_tool_implementation :
	public clusterpaint_tool_interface
{
public:
	virtual void activate();
	virtual void deactivate();
	virtual void render();
	virtual void update(bit_vector const &invalid_items);
	virtual void reset();
	virtual void on_new_item(new_item_transaction const &transaction);
	virtual void on_delete_selected_items(delete_item_transaction const &transaction);
	virtual void on_set_selection(select_item_transaction const &transaction);
	virtual void on_activate_selection(select_item_transaction const &transaction);
	virtual void on_kill_focus();
	virtual void on_left_button_down(point2d const &point);
	virtual void on_left_button_up(point2d const &point);
	virtual void on_right_button_down(point2d const &point);
	virtual void on_right_button_up(point2d const &point);
	virtual void on_mouse_move(point2d const &point);
	virtual void on_key_down(int key);

	virtual void set_data(long palette_index, tag_block_interface *palette, cluster_palette_index_helper *palette_index_helper);

private:
	long m_palette_index;
	tag_block_interface *m_palette;
	cluster_palette_index_helper *m_palette_index_helper;
};

#endif // __CLUSTERPAINT_TOOL_IMPLEMENTATION_H__
