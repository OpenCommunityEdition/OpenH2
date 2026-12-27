#ifndef __USER_INTERFACE_WIDGET_TAB_VIEW_H__
#define __USER_INTERFACE_WIDGET_TAB_VIEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget.h"

/* ---------- classes */

class c_tab_view_widget : public c_user_interface_widget
{
public:
	c_tab_view_widget(short controller_mask);
	virtual void initialize();
	virtual bool handle_event(s_event_record *event);

	virtual c_user_interface_text *get_text()
	{
		return NULL;
	}

	c_screen_widget *get_active_tab()
	{
		return m_active_tab;
	}

	bool screen_is_active_tab(c_screen_widget const *screen)
	{
		return screen != NULL && screen == m_active_tab;
	}

	void set_active_tab(c_screen_widget *active_tab)
	{
		m_active_tab = active_tab;
	}

protected:
	c_screen_widget *m_active_tab;
};

#endif // __USER_INTERFACE_WIDGET_TAB_VIEW_H__
