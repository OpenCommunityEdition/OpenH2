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

#define THIS_FILE "..\\interface\\user_interface_channel.cpp"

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
static int __cdecl widget_depth_sort_proc(void const *a, void const *b);
void supablur(real amount);

/* ---------- public code */

c_user_interface_channel::c_user_interface_channel() :
	m_window_index(_console_window),
	m_active_screen(NULL),
	m_incoming_screen(NULL),
	m_incoming_screen_parameters(),
	m_outgoing_screen(NULL)
{
	clear_focused_widgets();
}

void c_user_interface_channel::initialize()
{
	m_active_screen = NULL;
	m_incoming_screen = NULL;
	csmemset(&m_incoming_screen_parameters, 0, sizeof(m_incoming_screen_parameters));
	m_outgoing_screen = NULL;
	clear_focused_widgets();
}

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

void c_user_interface_channel::update()
{
	if (global_d3d_device && FAILED(global_d3d_device->TestCooperativeLevel()))
	{
		rasterizer_globals.device_lost = true;
		return;
	}

	if (m_incoming_screen != NULL)
	{
		bool going_backward = TEST_BIT(m_incoming_screen_parameters.m_flags, _screen_widget_setup_going_backward_bit);
		match_assert(THIS_FILE, 131, m_incoming_screen->get_render_window()==m_window_index);
		m_incoming_screen->pre_initialize();
		m_incoming_screen->set_focus(_user_interface_focus_controller, true);
		m_incoming_screen->initialize(&m_incoming_screen_parameters);
		m_incoming_screen->post_initialize();
		m_incoming_screen->build_button_key_widgets();
		if (going_backward)
		{
			m_incoming_screen->set_current_animation_from_tag_recursive(_widget_animation_state_intro_going_backward);
			m_incoming_screen->deserialize(&m_incoming_screen_parameters.m_state);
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
			if (m_active_screen != NULL)
			{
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
		}

		m_active_screen = m_incoming_screen;
		m_incoming_screen = NULL;

		if (!get_active_screen()->has_focus())
		{
			get_active_screen()->set_focus(_user_interface_focus_controller, true);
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
	s_user_interface_shared_globals const *tag_globals = user_interface_shared_tag_globals_try_and_get();
	short scenario_type = user_interface_get_loaded_scenario_type();
	bool apply_blur = false;
	bool overlay_enabled = false;
	real overlay_alpha = 0.0f;

	match_assert(THIS_FILE, 226, bounds!=NULL);
	match_assert(THIS_FILE, 227, RECTANGLE_WIDTH(bounds)>0);
	match_assert(THIS_FILE, 228, RECTANGLE_HEIGHT(bounds)>0);

	if (m_outgoing_screen != NULL && m_outgoing_screen->screen_overlays_other_interface())
	{
		overlay_alpha += m_outgoing_screen->get_transitional_overlay_alpha_from_current_animation();
		apply_blur = true;
	}
	if (m_active_screen != NULL && m_active_screen->screen_overlays_other_interface())
	{
		overlay_alpha += m_active_screen->get_transitional_overlay_alpha_from_current_animation();
		apply_blur = true;
	}
	if (m_incoming_screen != NULL && m_incoming_screen->screen_overlays_other_interface())
	{
		overlay_alpha += m_incoming_screen->get_transitional_overlay_alpha_from_current_animation();
		apply_blur = true;
	}

	overlay_enabled = apply_blur;
	switch (scenario_type)
	{
	case _scenario_type_solo:
	case _scenario_type_multiplayer:
		if (!apply_blur && m_active_screen != NULL)
		{
			overlay_alpha += m_active_screen->get_transitional_overlay_alpha_from_current_animation();
			overlay_enabled = m_active_screen->get_id() != _screen_fade_to_black;
		}
		apply_blur = false;
		break;
	}

	overlay_alpha = PIN(overlay_alpha, 0.0f, 1.0f);

	unsigned long tint_color;
	if (tag_globals != NULL)
	{
		tint_color =
			(real_to_long_round(tag_globals->overlayed_interface_color.alpha * overlay_alpha * 255.0f) << 24) |
			(real_to_long_round(tag_globals->overlayed_interface_color.red * 255.0f) << 16) |
			(real_to_long_round(tag_globals->overlayed_interface_color.green * 255.0f) << 8) |
			real_to_long_round(tag_globals->overlayed_interface_color.blue * 255.0f);
	}
	else
	{
		tint_color = (real_to_long_round((real)(overlay_alpha * 0.75 * 255.0)) << 24) | 0x0F;
	}

	if (overlay_enabled)
	{
		user_interface_render_quad_in_viewport(bounds, tint_color);
	}
	if (apply_blur)
	{
		supablur(overlay_alpha);
	}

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
	bool handled = false;

	if (can_handle_events_right_now())
	{
		match_assert(THIS_FILE, 334, event!=NULL);
		match_assert(THIS_FILE, 335, 0<=event->controller && event->controller<k_number_of_controllers);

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

void c_user_interface_channel::go_forward(c_screen_widget *new_screen, c_screen_widget_setup_parameters *parameters)
{
	match_assert(THIS_FILE, 440, new_screen!=NULL);
	match_assert(THIS_FILE, 441, parameters!=NULL);

	if (m_incoming_screen == new_screen)
	{
		m_incoming_screen = NULL;
	}
	if (m_incoming_screen != NULL)
	{
		user_interface_dispose_screen_internal(m_incoming_screen);
		m_incoming_screen = NULL;
	}
	match_vassert(THIS_FILE, 456, m_incoming_screen==NULL, "already transitioning to a new ui screen");

	m_incoming_screen = new_screen;
	csmemcpy(&m_incoming_screen_parameters, parameters, sizeof(m_incoming_screen_parameters));
}

void c_user_interface_channel::go_backward()
{
	match_assert(THIS_FILE, 467, m_active_screen!=NULL);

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

	match_assert(THIS_FILE, 518, screen->allocated());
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

bool c_user_interface_channel::responding_to_specific_controller_and_not_any_controller(e_controller_index controller_index)
{
	bool responding = false;

	if (get_focused_widget() != NULL)
	{
		short controller_mask = get_focused_widget()->get_controller_mask();
		responding = controller_mask != NONE && TEST_BIT(controller_mask, controller_index);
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
		match_assert(THIS_FILE, 667, m_incoming_screen_parameters.m_load_function!=NULL);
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

void c_user_interface_channel::user_interface_channel_render_internal(rectangle2d const *bounds, c_screen_widget *root_widget)
{
	match_assert(THIS_FILE, 763, root_widget);

	long count = 0;
	s_depth_sorted_widget render_list[k_maximum_rendered_widgets_per_window];
	add_widgets_to_render_list_recursive(root_widget, render_list, &count);

	if (count > 0)
	{
		qsort(render_list, count, sizeof(s_depth_sorted_widget), widget_depth_sort_proc);
	}

	root_widget->pre_render(bounds);

	real near_clip = user_interface_get_near_clip_plane_distance() - user_interface_get_projection_plane_distance();
	real far_clip = user_interface_get_far_clip_plane_distance() - user_interface_get_projection_plane_distance();

	for (long i = 0; i < count; i++)
	{
		if (near_clip <= render_list[i].depth && render_list[i].depth <= far_clip)
		{
			render_list[i].widget->render(bounds);
		}
	}

	root_widget->post_render(bounds);
}

c_channel_with_history::c_channel_with_history() :
	c_user_interface_channel(),
	m_widget_stack(NULL),
	m_transition_out_when_empty(false),
	m_preparing_for_tag_reload(false)
{
}

void c_channel_with_history::initialize()
{
	m_widget_stack = NULL;
	c_user_interface_channel::initialize();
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

void c_channel_with_history::go_forward(c_screen_widget *new_screen, c_screen_widget_setup_parameters *parameters)
{
	c_screen_widget *old_screen = m_active_screen;

	if (old_screen != NULL)
	{
		bool save_to_history =
			!TEST_BIT(parameters->m_flags, _screen_widget_setup_no_history_bit) &&
			!TEST_BIT(parameters->m_flags, _screen_widget_setup_clear_history_bit);

		match_assert(THIS_FILE, 855, old_screen->get_channel()==new_screen->get_channel());

		if (save_to_history)
		{
			c_screen_widget_setup_parameters history_parameters;
			history_parameters.initialize_with_flags(
				FLAG(_screen_widget_setup_no_history_bit),
				old_screen->get_controller_mask(),
				old_screen->get_channel(),
				old_screen->get_render_window(),
				old_screen->get_load_function());
			old_screen->serialize(&history_parameters.m_state);
			push_widget(&history_parameters, old_screen->get_id());
		}
	}

	if (TEST_BIT(parameters->m_flags, _screen_widget_setup_clear_history_bit))
	{
		dispose_widget_stack();
	}

	c_user_interface_channel::go_forward(new_screen, parameters);
}

void c_channel_with_history::go_backward()
{
	go_backward_multiple(1);
}

void c_channel_with_history::go_backward_multiple(short number_of_steps)
{
	c_screen_widget_setup_parameters parameters;

	while (number_of_steps > 1)
	{
		if (m_widget_stack != NULL)
		{
			pop_widget(&parameters);
		}
		number_of_steps--;
	}

	if (m_widget_stack != NULL)
	{
		pop_widget(&parameters);
		SET_FLAG(parameters.m_flags, _screen_widget_setup_going_backward_bit, true);
		SET_FLAG(parameters.m_flags, _screen_widget_setup_no_history_bit, true);
		match_assert(THIS_FILE, 917, parameters.m_load_function!=NULL);
		c_screen_widget *new_screen = parameters.load();
		match_assert(THIS_FILE, 922, new_screen!=NULL);
		match_assert(THIS_FILE, 923, m_incoming_screen==new_screen);
	}
	else if (m_transition_out_when_empty && m_active_screen != NULL)
	{
		if (m_outgoing_screen != NULL)
		{
			user_interface_dispose_screen_internal(m_outgoing_screen);
			m_outgoing_screen = NULL;
		}
		if (m_active_screen != NULL)
		{
			m_outgoing_screen = m_active_screen;
			if (true)
			{
				m_outgoing_screen->set_current_animation_from_tag_recursive(_widget_animation_state_outro_going_backward);
			}
			else
			{
				m_outgoing_screen->set_current_animation_from_tag_recursive(_widget_animation_state_outro_going_forward);
			}
		}
	}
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
		match_assert(THIS_FILE, 973, number_of_steps>0);
		go_backward_multiple(number_of_steps);
	}
	else
	{
		number_of_steps = 0;
	}

	return number_of_steps;
}

void c_channel_with_history::push_widget(c_screen_widget_setup_parameters *parameters, e_screen_id screen_id)
{
	s_widget_stack_node *node = UI_NEW(THIS_FILE, 988) s_widget_stack_node();
	if (node != NULL)
	{
		csmemcpy(&node->parameters, parameters, sizeof(node->parameters));
		node->next = m_widget_stack;
		node->screen_id = screen_id;
		m_widget_stack = node;
	}
}

void c_channel_with_history::pop_widget(c_screen_widget_setup_parameters *parameters)
{
	match_assert(THIS_FILE, 1006, m_widget_stack!=NULL);

	s_widget_stack_node *node = m_widget_stack;
	csmemcpy(parameters, &node->parameters, sizeof(node->parameters));
	m_widget_stack = node->next;
	ui_track_delete(node);
}

void c_channel_with_history::dispose_widget_stack()
{
	while (m_widget_stack != NULL)
	{
		c_screen_widget_setup_parameters parameters;
		pop_widget(&parameters);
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
	match_assert(THIS_FILE, 1057, root_widget);

	if (root_widget->should_render())
	{
		match_assert(THIS_FILE, 1060, count);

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
				1079,
				false,
				"unable to render all widgets - need to increase the value of k_maximum_rendered_widgets_per_window");
		}
	}
}

static int __cdecl widget_depth_sort_proc(void const *a, void const *b)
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

void supablur(real amount)
{
	real const filter_scale = 1.0f;
	real const filter_box_factor = 1.0f;
	real const max_factor = 0.25f;
	IDirect3DSurface9 *back_buffer = NULL;

	global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back_buffer);
	global_d3d_device->StretchRect(back_buffer, NULL, rasterizer_get_target_surface(_rasterizer_target_convolution0, 0), NULL, D3DTEXF_LINEAR);

	real blur_amount = 2.75f * amount;
	long output_target = rasterizer_supablur(
		blur_amount,
		filter_scale,
		filter_box_factor,
		_rasterizer_target_convolution0,
		_rasterizer_target_convolution1,
		NONE,
		NONE,
		true,
		false,
		max_factor,
		0.0f);

	global_d3d_device->StretchRect(rasterizer_get_target_surface((short)output_target, 0), NULL, back_buffer, NULL, D3DTEXF_LINEAR);
	back_buffer->Release();
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
}
