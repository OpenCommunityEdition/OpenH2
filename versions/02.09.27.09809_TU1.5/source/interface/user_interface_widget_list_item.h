#ifndef __USER_INTERFACE_WIDGET_LIST_ITEM_H__
#define __USER_INTERFACE_WIDGET_LIST_ITEM_H__
#pragma once

/* ---------- headers */

#include "interface/signal_slot.h"
#include "interface/user_interface_group_widget.h"

/* ---------- classes */

class c_list_item_widget : public c_group_widget
{
public:
	c_list_item_widget();
	virtual void update();

	virtual long get_intro_animation_delay_milliseconds()
	{
		return m_intro_animation_delay_milliseconds;
	}

	virtual bool handle_event(s_event_record *event);
	virtual void received_focus();
	virtual void lost_focus();
	virtual bool should_render();
	virtual bool contains_valid_data();

	void update_child_bitmaps_based_on_focused_state();

	long get_data_index()
	{
		return m_data_index;
	}

	void set_data_index(long data_index)
	{
		m_data_index = data_index;
	}

	void set_intro_animation_delay_milliseconds(long intro_animation_delay_milliseconds)
	{
		m_intro_animation_delay_milliseconds = intro_animation_delay_milliseconds;
	}

protected:
	long m_data_index;
	long m_intro_animation_delay_milliseconds;
	c_signal0 m_focused_signal;
	c_signal1<s_event_record *> m_selected_signal;
};

#endif // __USER_INTERFACE_WIDGET_LIST_ITEM_H__
