#ifndef __USER_INTERFACE_GROUP_WIDGET_H__
#define __USER_INTERFACE_GROUP_WIDGET_H__
#pragma once

/* ---------- headers */

#include "interface/user_interface_widget.h"

/* ---------- forward declarations */

class c_bitmap_widget;
class c_hud_widget;
class c_player_widget;
class c_text_widget;
struct s_bitmap_block_reference;
struct s_hud_block_reference;
struct s_list_item_skin_definition;
struct s_player_block_reference;
struct s_text_block_reference;

/* ---------- classes */

class c_group_widget : public c_user_interface_widget
{
public:
	void setup_from_skin(point2d const *bottom_left, s_list_item_skin_definition const *skin);
	void compute_bounds(rectangle2d *item_bounds);

protected:
	c_group_widget(e_widget_type type, short controller_mask);

	virtual c_user_interface_text *get_text()
	{
		return NULL;
	}

	c_bitmap_widget *add_bitmap_block_from_tag_block_reference(s_bitmap_block_reference *reference);
	c_text_widget *add_text_block_from_tag_block_reference(short tag_block_index, s_text_block_reference *reference);
	c_hud_widget *add_hud_block_from_tag_block_reference(s_hud_block_reference *reference);
	c_player_widget *add_player_block_from_tag_block_reference(point2d const *bottom_left, long player_index, s_player_block_reference *reference);
};

#endif // __USER_INTERFACE_GROUP_WIDGET_H__
