#ifndef __USER_INTERFACE_WIDGET_LIST_ITEM_H__
#define __USER_INTERFACE_WIDGET_LIST_ITEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_widget.h"
#include "math/integer_math.h"

/* ---------- forward declarations */

class c_bitmap_widget;
class c_text_widget;
struct s_bitmap_block_reference;
struct s_list_item_skin_definition;
struct s_text_block_reference;

/* ---------- classes */

class c_list_item_widget : public c_user_interface_widget
{
public:
	c_list_item_widget();
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual bool handle_event(s_event_record *event);
	virtual void received_focus();
	virtual void lost_focus();
	virtual bool should_render();
	virtual bool contains_valid_data();

	void setup_from_skin(point2d *bottom_left, s_list_item_skin_definition *skin);
	void compute_bounds(rectangle2d *item_bounds);
	c_bitmap_widget *add_bitmap_block_from_tag_block_reference(s_bitmap_block_reference *reference);
	c_text_widget *add_text_block_from_tag_block_reference(s_text_block_reference *reference);

	long get_data_index()
	{
		return m_data_index;
	}

	void set_data_index(long data_index)
	{
		m_data_index = data_index;
	}

protected:
	long m_data_index;

public:
	c_signal0 m_focused_signal;
	c_signal1<s_event_record *> m_selected_signal;
};

#endif // __USER_INTERFACE_WIDGET_LIST_ITEM_H__
