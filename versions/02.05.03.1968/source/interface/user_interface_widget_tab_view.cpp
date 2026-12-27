/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_tab_view.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_widget_tab_view.cpp"

enum
{
	k_tabs_per_width = 5,
	k_tab_height = 20
};

/* ---------- public code */

c_tab_view_widget::c_tab_view_widget(short controller_mask) :
	c_user_interface_widget(_widget_type_tab_view, controller_mask),
	m_active_tab(NULL)
{
}

void c_tab_view_widget::update()
{
	short i = 0;

	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		match_assert(THIS_FILE, 33, i++<k_maximum_number_of_window_panes);

		if (child->has_focus())
		{
			match_assert(THIS_FILE, 39, child->get_type() == _widget_type_screen);
			m_active_tab = child;
		}
	}
}

void c_tab_view_widget::render(rectangle2d const *window_bounds)
{
	rectangle2d bounds;
	rectangle2d tab_bounds;

	get_unprojected_bounds(&bounds);

	short tab_width = (bounds.x1 - bounds.x0) / k_tabs_per_width;
	real depth = get_rendered_depth();
	real_argb_color color = { 1.0f, 1.0f, 1.0f, 1.0f };

	tab_bounds.x0 = bounds.x0 + (tab_width >> 1);
	tab_bounds.y0 = bounds.y0 + k_tab_height;
	tab_bounds.x1 = tab_bounds.x0 + tab_width;
	tab_bounds.y1 = tab_bounds.y0 + k_tab_height;

	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		color.alpha = child == m_active_tab ? 1.0f : 0.5f;
		frame_rectangle2d(&tab_bounds, depth, &color, window_bounds);
		child->get_text()->render(&tab_bounds, &tab_bounds, depth, color.alpha, window_bounds);
		offset_rectangle2d(&tab_bounds, tab_width, 0);
	}
}

bool c_tab_view_widget::handle_event(s_event_record *event)
{
	bool handled = false;
	c_user_interface_widget *new_active_tab;

	switch (event->type)
	{
	case _event_type_tab_left:
		if (m_active_tab != NULL)
		{
			new_active_tab = m_active_tab->get_previous();

			if (new_active_tab == NULL)
			{
				new_active_tab = m_active_tab;
			}

			if (new_active_tab != m_active_tab)
			{
				transfer_focus_to_child(new_active_tab);
			}
		}
		handled = true;
		break;
	case _event_type_tab_right:
		if (m_active_tab != NULL)
		{
			new_active_tab = m_active_tab->get_next();

			if (new_active_tab == NULL)
			{
				new_active_tab = m_active_tab;
			}

			if (new_active_tab != m_active_tab)
			{
				transfer_focus_to_child(new_active_tab);
			}
		}
		handled = true;
		break;
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}
