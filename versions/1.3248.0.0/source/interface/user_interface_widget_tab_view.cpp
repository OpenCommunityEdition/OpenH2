#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_tab_view.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_widget_tab_view.cpp"

/* ---------- public code */

c_tab_view_widget::c_tab_view_widget(short controller_mask) :
	c_user_interface_widget(_widget_type_tab_view, controller_mask),
	m_active_tab(NULL)
{
}

void c_tab_view_widget::initialize()
{
	if (get_children() != NULL)
	{
		match_assert(THIS_FILE, 29, get_children()->get_type()==_widget_type_screen);
		m_active_tab = static_cast<c_screen_widget *>(get_children());
		if (m_active_tab != NULL)
		{
			match_assert(THIS_FILE, 34, m_active_tab->get_type()==_widget_type_screen);
		}
	}

	c_user_interface_widget::initialize();
}

bool c_tab_view_widget::handle_event(s_event_record *event)
{
	bool handled = false;

	switch (event->type)
	{
	case _event_type_tab_left:
		if (m_active_tab != NULL)
		{
			c_user_interface_widget *new_active_tab = m_active_tab;
			do
			{
				if (new_active_tab->get_previous() != NULL)
				{
					new_active_tab = new_active_tab->get_previous();
				}
				else
				{
					while (new_active_tab->get_next() != NULL)
					{
						new_active_tab = new_active_tab->get_next();
					}
				}
			}
			while (new_active_tab != NULL && !new_active_tab->get_visible());

			if (new_active_tab != NULL && new_active_tab != m_active_tab)
			{
				match_assert(THIS_FILE, 73, new_active_tab->get_type()==_widget_type_screen);
				transfer_focus_to_child(new_active_tab);
				m_active_tab = static_cast<c_screen_widget *>(new_active_tab);
			}
		}
		user_interface_play_sound(_user_interface_sound_effect_tab_view_tabbing);
		handled = true;
		break;

	case _event_type_tab_right:
		if (m_active_tab != NULL)
		{
			c_user_interface_widget *new_active_tab = m_active_tab;
			do
			{
				if (new_active_tab->get_next() != NULL)
				{
					new_active_tab = new_active_tab->get_next();
				}
				else
				{
					while (new_active_tab->get_previous() != NULL)
					{
						new_active_tab = new_active_tab->get_previous();
					}
				}
			}
			while (new_active_tab != NULL && !new_active_tab->get_visible());

			if (new_active_tab != NULL && new_active_tab != m_active_tab)
			{
				match_assert(THIS_FILE, 104, new_active_tab->get_type()==_widget_type_screen);
				transfer_focus_to_child(new_active_tab);
				m_active_tab = static_cast<c_screen_widget *>(new_active_tab);
			}
		}
		user_interface_play_sound(_user_interface_sound_effect_tab_view_tabbing);
		handled = true;
		break;
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}
