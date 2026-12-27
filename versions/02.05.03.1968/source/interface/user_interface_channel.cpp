/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_channel.cpp"

enum
{
	k_maximum_rendered_widgets_per_window = 256
};

/* ---------- macros */

#define RECTANGLE_WIDTH(rectangle) ((rectangle)->x1 - (rectangle)->x0)
#define RECTANGLE_HEIGHT(rectangle) ((rectangle)->y1 - (rectangle)->y0)

/* ---------- types */

struct s_depth_sorted_widget
{
	c_user_interface_widget *widget;
	real depth;
};

/* ---------- prototypes */

static void user_interface_channel_render_internal(rectangle2d const *bounds, c_screen_widget *screen);
static void add_widgets_to_render_list_recursive(c_user_interface_widget *widget, s_depth_sorted_widget render_list[], long *render_count);
static int __cdecl widget_depth_sort_proc(void const *a, void const *b);
static void delete_widget_children_recursive(c_user_interface_widget *widget);

/* ---------- public code */

c_user_interface_channel::c_user_interface_channel() :
	m_window_index(_console_window),
	m_active_screen(NULL),
	m_incoming_screen(NULL),
	m_outgoing_screen(NULL),
	m_focused_widget(NULL)
{
}

void c_user_interface_channel::initialize()
{
	m_active_screen = NULL;
	m_incoming_screen = NULL;
	csmemset(&m_incoming_screen_parameters, 0, sizeof(m_incoming_screen_parameters));
	m_outgoing_screen = NULL;
	m_focused_widget = NULL;
}

void c_user_interface_channel::dispose()
{
	dispose_from_old_map();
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
	m_focused_widget = NULL;
}

void c_user_interface_channel::update()
{
	if (m_incoming_screen != NULL)
	{
		bool going_backward = TEST_BIT(m_incoming_screen_parameters.flags, _screen_widget_setup_going_backward_bit);
		match_assert(THIS_FILE, 100, m_incoming_screen->get_render_window()==m_window_index);
		m_incoming_screen->pre_initialize();
		m_incoming_screen->set_focus(true);
		m_incoming_screen->initialize(&m_incoming_screen_parameters);
		m_incoming_screen->set_driving_controllers_recursive(m_incoming_screen_parameters.controller_mask);
		m_incoming_screen->post_initialize();
		if (going_backward)
		{
			m_incoming_screen->set_current_animation_from_tag_recursive(_widget_animation_state_intro_going_backward);
			m_incoming_screen->deserialize(&m_incoming_screen_parameters.state);
		}
		else
		{
			m_incoming_screen->set_current_animation_from_tag_recursive(_widget_animation_state_intro_going_forward);
		}

		if (m_active_screen != NULL)
		{
			if (m_outgoing_screen != NULL)
			{
				user_interface_dispose_screen_internal(m_outgoing_screen);
			}
			m_outgoing_screen = m_active_screen;
			if (going_backward)
			{
				m_outgoing_screen->set_current_animation_from_tag_recursive(_widget_animation_state_outro_going_backward);
			}
			else
			{
				m_outgoing_screen->set_current_animation_from_tag_recursive(_widget_animation_state_outro_going_forward);
			}
		}

		m_active_screen = m_incoming_screen;
		m_incoming_screen = NULL;

		if (!m_active_screen->has_focus())
		{
			match_warn(THIS_FILE, 154, "###WARNING: screen widget with no focused children, this may or may not be a problem");
			m_active_screen->set_focus(true);
		}
	}

	if (m_incoming_screen != NULL)
	{
		m_incoming_screen->update();
	}
	if (m_active_screen != NULL)
	{
		m_active_screen->update();
	}
	if (m_outgoing_screen != NULL)
	{
		m_outgoing_screen->update();
	}
}

void c_user_interface_channel::render(rectangle2d const *bounds)
{
	match_assert(THIS_FILE, 183, bounds!=NULL);
	match_assert(THIS_FILE, 184, RECTANGLE_WIDTH(bounds)>0);
	match_assert(THIS_FILE, 185, RECTANGLE_HEIGHT(bounds)>0);

	if (m_outgoing_screen != NULL)
	{
		user_interface_channel_render_internal(bounds, m_outgoing_screen);
	}
	if (m_active_screen != NULL)
	{
		user_interface_channel_render_internal(bounds, m_active_screen);
	}
	if (m_incoming_screen != NULL)
	{
		user_interface_channel_render_internal(bounds, m_incoming_screen);
	}
}

bool c_user_interface_channel::process_one_event(s_event_record *event)
{
	match_assert(THIS_FILE, 211, event!=NULL);
	match_assert(THIS_FILE, 212, 0<=event->controller && event->controller<k_number_of_controllers);
	match_assert(THIS_FILE, 213, can_handle_events());

	return TEST_BIT(m_focused_widget->get_controller_mask(), event->controller) ? m_focused_widget->handle_event(event) : false;
}

void c_user_interface_channel::go_forward(c_screen_widget *new_screen, s_screen_widget_setup_parameters *parameters)
{
	match_assert(THIS_FILE, 224, new_screen!=NULL);
	match_assert(THIS_FILE, 225, parameters!=NULL);
	match_vassert(THIS_FILE, 227, m_incoming_screen==NULL, "already transitioning to a new ui screen");

	m_incoming_screen = new_screen;
	csmemcpy(&m_incoming_screen_parameters, parameters, sizeof(m_incoming_screen_parameters));
}

void c_user_interface_channel::go_backward()
{
	match_assert(THIS_FILE, 238, m_active_screen!=NULL);

	if (!m_active_screen->get_current_animation_transitioning_out())
	{
		m_active_screen->set_current_animation_from_tag_recursive(_widget_animation_state_outro_going_backward);
	}
}

c_user_interface_process *c_user_interface_channel::get_active_process()
{
	match_vassert(THIS_FILE, 254, false, "only the gameshell screen channel is allowed to manage processes");

	return NULL;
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
	if (m_focused_widget != NULL && (m_focused_widget == screen || m_focused_widget->get_parent_screen() == screen))
	{
		m_focused_widget = NULL;
	}

	match_assert(THIS_FILE, 283, screen->allocated());
	screen->dispose();
	delete_widget_children_recursive(screen);
	ui_track_delete(screen);
}

void c_user_interface_channel::force_transition_out()
{
	if (m_active_screen != NULL)
	{
		m_active_screen->set_current_animation_from_tag_recursive(_widget_animation_state_outro_going_forward);
	}
}

bool c_user_interface_channel::can_handle_events()
{
	bool can_handle = false;

	if (m_focused_widget != NULL)
	{
		c_screen_widget *parent_screen = m_focused_widget->get_type() == _widget_type_screen ? (c_screen_widget *)m_focused_widget : m_focused_widget->get_parent_screen();

		if (parent_screen != NULL && !parent_screen->get_current_animation_transitioning_out() && !parent_screen->get_current_animation_transitioning_in())
		{
			can_handle = true;
		}
	}

	return can_handle;
}

/* ---------- private code */

static void user_interface_channel_render_internal(rectangle2d const *bounds, c_screen_widget *screen)
{
	long count = 0;
	s_depth_sorted_widget render_list[k_maximum_rendered_widgets_per_window];

	add_widgets_to_render_list_recursive(screen, render_list, &count);

	if (count > 0)
	{
		qsort(render_list, count, sizeof(s_depth_sorted_widget), widget_depth_sort_proc);
	}

	real near_clip = user_interface_get_near_clip_plane_distance() - user_interface_get_projection_plane_distance();
	real far_clip = user_interface_get_far_clip_plane_distance() - user_interface_get_projection_plane_distance();

	for (long i = 0; i < count; i++)
	{
		if (near_clip <= render_list[i].depth && render_list[i].depth <= far_clip)
		{
			render_list[i].widget->render(bounds);
		}
	}
}

static void add_widgets_to_render_list_recursive(c_user_interface_widget *widget, s_depth_sorted_widget render_list[], long *render_count)
{
	if (widget->should_render())
	{
		for (c_user_interface_widget *child = widget->get_children(); child != NULL; child = child->get_next())
		{
			add_widgets_to_render_list_recursive(child, render_list, render_count);
		}

		if (*render_count < k_maximum_rendered_widgets_per_window)
		{
			render_list[*render_count].widget = widget;
			render_list[*render_count].depth = widget->get_rendered_depth();
			(*render_count)++;
		}
		else
		{
			match_vwarn(THIS_FILE, 355, false, "unable to render all widgets - need to increase the value of k_maximum_rendered_widgets_per_window");
		}
	}
}

static int __cdecl widget_depth_sort_proc(void const *a, void const *b)
{
	int result;
	real const epsilon = 0.001f;
	s_depth_sorted_widget const *lhs = (s_depth_sorted_widget const *)a;
	s_depth_sorted_widget const *rhs = (s_depth_sorted_widget const *)b;
	e_widget_type type_a = lhs->widget->get_type();
	e_widget_type type_b = rhs->widget->get_type();

	if (ABS(lhs->depth - rhs->depth) <= epsilon)
	{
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
	else if (lhs->depth < rhs->depth)
	{
		result = 1;
	}
	else if (lhs->depth > rhs->depth)
	{
		result = -1;
	}
	else
	{
		result = 0;
	}

	return result;
}

static void delete_widget_children_recursive(c_user_interface_widget *widget)
{
	c_user_interface_widget *child = widget->get_children();

	while (child != NULL)
	{
		c_user_interface_widget *next = child->get_next();

		delete_widget_children_recursive(child);
		if (child->allocated())
		{
			ui_track_delete(child);
		}
		child = next;
	}
}
