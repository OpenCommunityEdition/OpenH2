#ifndef __USER_INTERFACE_WIDGET_TAB_VIEW_H__
#define __USER_INTERFACE_WIDGET_TAB_VIEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_widget.h"

/* ---------- classes */

/* shows its children, which are the panes of a screen, one at a time */
class c_tab_view_widget : public c_user_interface_widget
{
public:
	c_tab_view_widget(short controller_mask);
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual bool handle_event(s_event_record *event);

protected:
	c_user_interface_widget *m_active_tab;
};

#endif // __USER_INTERFACE_WIDGET_TAB_VIEW_H__
