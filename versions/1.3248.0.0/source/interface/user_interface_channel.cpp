#include "mcc/vista.h"

/*
USER_INTERFACE_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "scenario/scenario.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_channel.cpp"

enum
{
	k_maximum_rendered_widgets_per_window = 512,

	/* the flags of parameters that wait for the tags to come back */
	k_tag_reload_setup_flags = SHRT_MAX
};

/* ---------- macros */

#define RECTANGLE_WIDTH(rectangle) ((rectangle)->x1 - (rectangle)->x0)
#define RECTANGLE_HEIGHT(rectangle) ((rectangle)->y1 - (rectangle)->y0)

/* ---------- types */

struct s_depth_sorted_widget
{
	c_user_interface_widget *widget;
	real depth;
	short render_depth_bias;
};

/* ---------- prototypes */

void add_widgets_to_render_list_recursive(
	c_user_interface_widget *root_widget,
	s_depth_sorted_widget render_list[],
	long *count);

/* ---------- public code */

void c_user_interface_channel::dispose()
{
	dispose_from_old_map();
}

void c_user_interface_channel::clear_focused_widgets()
{
	for (long focus = 0; focus < k_number_of_user_interface_focuses; focus++)
	{
		m_focused_widgets[focus] = NULL;
	}
}

void c_user_interface_channel::initialize_for_new_map()
{
}

void c_user_interface_channel::dispose_from_old_map()
{
	if (m_active_screen != NULL)
	{
		user_interface_dispose_screen_internal(m_active_screen);
		m_active_screen = NULL;
	}
	if (m_incoming_screen != NULL)
	{
		user_interface_dispose_screen_internal(m_incoming_screen);
		m_incoming_screen = NULL;
	}
	if (m_outgoing_screen != NULL)
	{
		user_interface_dispose_screen_internal(m_outgoing_screen);
		m_outgoing_screen = NULL;
	}
	clear_focused_widgets();
}

bool c_user_interface_channel::process_one_event(s_event_record *event)
{
	bool handled = false;

	if (can_handle_events_right_now())
	{
		match_assert(THIS_FILE, 326, event!=NULL);
		match_assert(THIS_FILE, 327, 0<=event->controller && event->controller<k_number_of_controllers);

		c_user_interface_widget *target;

		if (event->type != _event_type_mouse_click)
		{
			for (target = get_focused_widget(); target != NULL; target = target->get_parent())
			{
				if (TEST_BIT(target->get_controller_mask(), event->controller))
				{
					break;
				}
			}
		}
		else
		{
			point2d cursor_position;

			user_interface_get_cursor_position(&cursor_position);
			target = m_active_screen->get_widget_at_point(&cursor_position);
		}

		if (target != NULL)
		{
			handled = target->handle_event(event);
		}
		else if (m_active_screen->get_special_widget_at_cursor() != NULL)
		{
			handled = m_active_screen->handle_mouse_event(event);
		}
	}
	else
	{
		handled = true;
	}

	return handled;
}

bool c_user_interface_channel::update_mouse_focus()
{
	bool changed = false;
	bool has_focused_widget = false;
	bool cursor_on_focused_widget = false;

	get_mouse_focus_state(&has_focused_widget, &cursor_on_focused_widget);

	if (!cursor_on_focused_widget && can_handle_events_right_now())
	{
		if (has_focused_widget)
		{
			m_focused_widgets[_user_interface_focus_mouse]->set_focus(_user_interface_focus_mouse, false);
			set_focused_widget(_user_interface_focus_mouse, NULL);
			changed = true;
		}

		if (m_active_screen != NULL)
		{
			point2d cursor_position;

			user_interface_get_cursor_position(&cursor_position);

			c_user_interface_widget *widget = m_active_screen->get_widget_at_point(&cursor_position);

			if (widget != NULL && widget != m_active_screen)
			{
				widget->set_focus(_user_interface_focus_mouse, true);
				set_focused_widget(_user_interface_focus_mouse, widget);
				changed = true;
			}
		}
	}

	return changed;
}

void c_user_interface_channel::get_mouse_focus_state(bool *has_focused_widget, bool *cursor_on_focused_widget)
{
	c_user_interface_widget *focused_widget = m_focused_widgets[_user_interface_focus_mouse];

	if (focused_widget != NULL)
	{
		point2d cursor_position;

		user_interface_get_cursor_position(&cursor_position);
		*has_focused_widget = true;
		*cursor_on_focused_widget = focused_widget->mouse_can_focus_at_point(&cursor_position);
	}
	else
	{
		*has_focused_widget = false;
		*cursor_on_focused_widget = false;
	}
}

void c_user_interface_channel::go_backward()
{
	match_assert(THIS_FILE, 459, m_active_screen!=NULL);

	if (!m_active_screen->get_current_animation_transitioning_out())
	{
		m_active_screen->set_current_animation_from_tag_recursive(_widget_animation_state_outro_going_backward);
	}
}

void c_user_interface_channel::dispose_screen(c_screen_widget *screen)
{
	if (screen == m_active_screen)
	{
		m_active_screen = NULL;
	}
	if (screen == m_incoming_screen)
	{
		m_incoming_screen = NULL;
	}
	if (screen == m_outgoing_screen)
	{
		m_outgoing_screen = NULL;
	}
	for (long focus = 0; focus < k_number_of_user_interface_focuses; focus++)
	{
		if (m_focused_widgets[focus] != NULL && (m_focused_widgets[focus] == screen || m_focused_widgets[focus]->get_parent_screen() == screen))
		{
			m_focused_widgets[focus] = NULL;
		}
	}

	match_assert(THIS_FILE, 510, screen->allocated());
	if (screen->initialized())
	{
		screen->dispose();
	}
	ui_track_delete(screen);
}

void c_user_interface_channel::force_transition_out()
{
	if (m_active_screen != NULL)
	{
		m_active_screen->transition_out();
	}
}

bool c_user_interface_channel::can_handle_events_right_now()
{
	bool can_handle = false;

	if (get_focused_widget() != NULL)
	{
		c_screen_widget *parent_screen = get_focused_widget()->get_parent_screen();
		if (parent_screen != NULL &&
			parent_screen == m_active_screen &&
			!parent_screen->get_current_animation_transitioning_out() &&
			(parent_screen->can_handle_events_during_transitions() ||
				!parent_screen->get_current_animation_transitioning_in()))
		{
			can_handle = true;
		}
	}

	return can_handle;
}

bool c_user_interface_channel::responding_to_specific_controller(e_controller_index controller_index)
{
	bool responding = false;

	if (get_focused_widget() != NULL)
	{
		short controller_mask = get_focused_widget()->get_controller_mask();
		responding = TEST_BIT(controller_mask, controller_index);
	}

	return responding;
}

void c_user_interface_channel::dispose_outgoing_screens_immediately()
{
	if (m_outgoing_screen != NULL)
	{
		console_printf("disposing an outgoing screen to free up some memory");
		user_interface_dispose_screen_internal(m_outgoing_screen);
		m_outgoing_screen = NULL;
	}
}

void c_user_interface_channel::prepare_for_tag_reload()
{
	if (m_active_screen != NULL)
	{
		m_incoming_screen_parameters.initialize_with_flags(
			k_tag_reload_setup_flags,
			m_active_screen->get_controller_mask(),
			m_active_screen->get_channel(),
			m_active_screen->get_render_window(),
			m_active_screen->get_load_function());
	}
	dispose_from_old_map();
}

void c_user_interface_channel::recover_from_tag_load()
{
	if (m_incoming_screen_parameters.m_flags == k_tag_reload_setup_flags)
	{
		c_screen_widget_setup_parameters new_parameters;
		match_assert(THIS_FILE, 659, m_incoming_screen_parameters.m_load_function!=NULL);
		m_incoming_screen_parameters.m_flags = 0;
		new_parameters.initialize_full(
			m_incoming_screen_parameters.m_flags,
			m_incoming_screen_parameters.m_controller_mask,
			m_incoming_screen_parameters.m_channel,
			m_incoming_screen_parameters.m_window_index,
			&m_incoming_screen_parameters.m_state,
			m_incoming_screen_parameters.m_load_function);
		c_screen_widget *new_screen = m_incoming_screen_parameters.m_load_function(&new_parameters);
		go_forward(new_screen, &new_parameters);
	}
}

void c_user_interface_channel::set_focused_widget(e_user_interface_focus focus, c_user_interface_widget *widget)
{
	bool valid;

	if (widget == NULL)
	{
		valid = true;
	}
	else
	{
		c_screen_widget *parent_screen = widget->get_parent_screen();
		if (parent_screen != NULL)
		{
			if (parent_screen == m_active_screen)
			{
				valid = true;
			}
			else if (parent_screen == m_incoming_screen)
			{
				valid = true;
			}
			else if (widget->get_type() == _widget_type_screen)
			{
				valid = true;
			}
			else
			{
				valid = false;
			}
		}
		else if (widget->get_type() == _widget_type_screen)
		{
			valid = true;
		}
		else
		{
			valid = false;
		}
	}

	if (valid)
	{
		m_focused_widgets[focus] = widget;
	}
}

void c_user_interface_channel::transition_out()
{
	if (m_active_screen != NULL && !m_active_screen->get_current_animation_transitioning_out())
	{
		m_active_screen->transition_out();
	}
}

void c_channel_with_history::dispose_from_old_map()
{
	if (!m_preparing_for_tag_reload)
	{
		dispose_widget_stack();
	}
	c_user_interface_channel::dispose_from_old_map();
	m_preparing_for_tag_reload = false;
}

void c_channel_with_history::go_backward()
{
	go_backward_multiple(1);
}

short c_channel_with_history::go_backward_to_screen(e_screen_id screen_id)
{
	s_widget_stack_node *node = m_widget_stack;
	short number_of_steps = 1;

	for (; node != NULL; node = node->next, number_of_steps++)
	{
		if (node->screen_id == screen_id)
		{
			break;
		}
	}

	if (node != NULL)
	{
		match_assert(THIS_FILE, 965, number_of_steps>0);
		go_backward_multiple(number_of_steps);
	}
	else
	{
		number_of_steps = 0;
	}

	return number_of_steps;
}

void c_channel_with_history::prepare_for_tag_reload()
{
	m_preparing_for_tag_reload = true;
	c_user_interface_channel::prepare_for_tag_reload();
}

/* ---------- private code */

void add_widgets_to_render_list_recursive(
	c_user_interface_widget *root_widget,
	s_depth_sorted_widget render_list[],
	long *count)
{
	match_assert(THIS_FILE, 1049, root_widget);

	if (root_widget->should_render())
	{
		match_assert(THIS_FILE, 1052, count);

		for (c_user_interface_widget *child = root_widget->get_children(); child != NULL; child = child->get_next())
		{
			add_widgets_to_render_list_recursive(child, render_list, count);
		}

		if (VALID_INDEX(*count, k_maximum_rendered_widgets_per_window))
		{
			render_list[*count].widget = root_widget;
			render_list[*count].depth = root_widget->get_rendered_depth();
			render_list[*count].render_depth_bias = root_widget->get_render_depth_bias();
			(*count)++;
		}
		else
		{
			match_vwarn(
				THIS_FILE,
				1071,
				false,
				"unable to render all widgets - need to increase the value of k_maximum_rendered_widgets_per_window");
		}
	}
}

c_user_interface_channel::c_user_interface_channel() :
	m_window_index(_console_window),
	m_active_screen(NULL),
	m_incoming_screen(NULL),
	m_incoming_screen_parameters(),
	m_outgoing_screen(NULL)
{
	clear_focused_widgets();
}

c_channel_with_history::c_channel_with_history() :
	c_user_interface_channel(),
	m_widget_stack(NULL),
	m_transition_out_when_empty(false),
	m_preparing_for_tag_reload(false)
{
}

void c_user_interface_channel::set_unresponsive_to_controller(e_controller_index controller_index)
{
	if (get_focused_widget() != NULL)
	{
		c_screen_widget *parent_screen = get_focused_widget()->get_parent_screen();
		if (parent_screen != NULL)
		{
			short controller_mask = parent_screen->get_controller_mask();
			SET_FLAG(controller_mask, controller_index, false);
			parent_screen->set_driving_controllers_recursive(controller_mask);
		}
	}
}

long c_channel_with_history::get_history_stack_depth()
{
	long depth = 0;

	for (s_widget_stack_node *node = m_widget_stack; node != NULL; node = node->next)
	{
		depth++;
	}

	return depth;
}

int __cdecl widget_depth_sort_proc(void const *a, void const *b)
{
	real const eps = 0.001f;
	s_depth_sorted_widget const *first = (s_depth_sorted_widget const *)a;
	s_depth_sorted_widget const *second_widget = (s_depth_sorted_widget const *)b;
	int result;

	if (ABS(first->depth - second_widget->depth) <= eps)
	{
		if (first->render_depth_bias > second_widget->render_depth_bias)
		{
			result = 1;
		}
		else if (first->render_depth_bias < second_widget->render_depth_bias)
		{
			result = -1;
		}
		else
		{
			e_widget_type type_a = first->widget->get_type();
			e_widget_type type_b = second_widget->widget->get_type();
			if (type_a < type_b)
			{
				result = 1;
			}
			else if (type_a > type_b)
			{
				result = -1;
			}
			else
			{
				result = 0;
			}
		}
	}
	else if (first->depth < second_widget->depth)
	{
		result = 1;
	}
	else if (first->depth > second_widget->depth)
	{
		result = -1;
	}
	else
	{
		result = 0;
	}

	return result;
}
