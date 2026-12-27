#ifndef __USER_INTERFACE_WIDGET_H__
#define __USER_INTERFACE_WIDGET_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"

/* ---------- constants */

enum e_widget_type
{
	_widget_type_screen = 0,
	_widget_type_list,
	_widget_type_list_item,
	_widget_type_button,
	_widget_type_group,
	_widget_type_tab_view,
	_widget_type_text,
	_widget_type_model,
	_widget_type_bitmap,
	_widget_type_hud,
	_widget_type_player,
	k_number_of_widget_types
};

/* A screen plays another intro when it is entered by going back, and another outro when it is left by going back. */
enum e_widget_animation_state
{
	_widget_animation_state_none = NONE,
	_widget_animation_state_intro_going_forward,
	_widget_animation_state_intro_going_backward,
	_widget_animation_state_outro_going_backward,
	_widget_animation_state_outro_going_forward,
	_widget_animation_state_idle
};

enum e_widget_animation_flags
{
	_widget_animation_transitioning_in_bit = 0,
	_widget_animation_transitioning_out_bit,
	_widget_animation_idle_bit,
	_widget_animation_dont_auto_advance_keyframes_bit
};

enum e_widget_animation_loop_mode
{
	_widget_animation_loop_mode_none = 0,
	_widget_animation_loop_mode_loop,
	_widget_animation_loop_mode_bounce_once,
	_widget_animation_loop_mode_bounce
};

enum
{
	k_maximum_player_widgets_per_screen = 16
};

/* ---------- forward declarations */

enum e_user_interface_channel;
enum e_window_index;
enum string_id;
class c_bitmap_widget;
class c_hud_widget;
class c_model_widget;
class c_player_widget;
class c_player_widget_representation;
class c_screen_widget;
class c_text_widget;
class c_user_interface_text;

/* ---------- types */

struct s_animation_keyframe_reference
{
	long flags;
	real alpha;
	real_point3d position;
};

struct s_widget_animation
{
	e_widget_animation_state state;
	s_animation_keyframe_reference *keyframes;
	short number_of_keyframes;
	short current_keyframe_index;
	short direction;
	short flags;
	long delay_milliseconds;
	e_widget_animation_loop_mode loop_mode;
	long start_time;
	long delayed_start_time;
	long period_milliseconds;
	real_point3d current_position;
	real current_alpha;
};

class c_user_interface_widget
{
public:
	c_user_interface_widget(e_widget_type type, short controller_mask);
	virtual ~c_user_interface_widget();
	virtual void initialize();
	virtual void dispose();
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual void get_mouse_region(rectangle2d *mouse_region_out);
	virtual void set_current_animation_recursive(s_widget_animation const *animation);
	virtual long get_intro_animation_delay_milliseconds();
	virtual rectangle2d *get_unprojected_bounds(rectangle2d *unprojected_bounds);
	virtual void transfer_focus_to_child(c_user_interface_widget *child);
	virtual void transfer_focus_to_next_sibling();
	virtual void transfer_focus_to_previous_sibling();
	virtual bool handle_event(s_event_record *event);
	virtual e_user_interface_channel get_channel();
	virtual e_window_index get_render_window();
	virtual void received_focus(e_user_interface_focus focus);
	virtual void lost_focus(e_user_interface_focus focus);
	virtual c_user_interface_widget *get_widget_at_point(point2d const *point);

	virtual bool can_receive_mouse_focus()
	{
		return false;
	}

	virtual c_user_interface_text *get_text() = 0;
	virtual bool should_render();

	void add_child_widget(c_user_interface_widget *child);
	void animate(unsigned long current_time);
	bool can_determine_channel();
	bool can_handle_events();
	void compute_caret_bounds(rectangle2d const *window_bounds, short caret_index, rectangle2d *caret_bounds, bool scroll_to_caret);
	void delete_all_children();
	bool get_animation(short animation_index, e_widget_animation_state state, s_widget_animation *animation);
	void get_bounds(rectangle2d *bounds);
	c_user_interface_widget *get_deepest_focused_child();
	long get_new_serialization_id();
	c_screen_widget *get_parent_screen();
	real_rectangle2d *get_real_projected_bounds(rectangle2d const *window_bounds, real_rectangle2d *projected_bounds);
	real_rectangle2d *get_real_unprojected_bounds(real_rectangle2d *unprojected_bounds);
	real get_render_alpha();
	real get_rendered_depth();
	c_user_interface_widget *get_widget_from_serialization_id(long serialization_id);
	bool has_focus(e_user_interface_focus focus);
	bool mouse_can_focus_at_point(point2d const *point);
	bool point_in_mouse_region(point2d const *point);
	bool point_in_unprojected_bounds(point2d const *point);
	void remove_one_child(c_user_interface_widget *child);
	void render_caret(rectangle2d const *window_bounds, long caret_index, long vertical_offset, bool scroll_to_caret);
	void set_accepts_events(bool accepts_events);
	void set_bounds(rectangle2d const *new_bounds);
	void set_current_animation(s_widget_animation const *animation);
	void set_current_animation_from_tag_recursive(e_widget_animation_state state);
	void set_driving_controllers_recursive(short controller_mask);
	void set_focus(bool focus);
	void set_focus(e_user_interface_focus focus, bool focused);
	void set_nth_text_widget_string(long n, wchar_t const *string);
	void set_nth_text_widget_string_from_string_id(long n, string_id id);
	void set_nth_widget_of_type_visible(e_widget_type type, short n, bool visible);
	c_bitmap_widget *try_and_get_nth_bitmap_widget(long n);
	c_hud_widget *try_and_get_nth_hud_widget(long n);
	c_model_widget *try_and_get_nth_model_widget(long n);
	c_player_widget *try_and_get_nth_player_widget(long n);
	c_text_widget *try_and_get_nth_text_widget(long n);
	c_user_interface_widget *try_and_get_nth_widget_of_type(e_widget_type type, short n, bool recursive);
	void update_player_widgets(c_player_widget_representation const *representations, long player_count);
	bool widget_animation_delay_in_effect();
	bool widget_has_other_interface_overlayed();

	bool allocated()
	{
		return m_allocated;
	}

	c_user_interface_widget *get_children()
	{
		return m_children;
	}

	short get_controller_mask()
	{
		return m_controller_mask;
	}

	real get_current_animated_alpha()
	{
		return m_current_animation.current_alpha;
	}

	void set_current_animated_alpha(real alpha)
	{
		m_current_animation.current_alpha = alpha;
	}

	void get_current_animated_position(real_point3d *position)
	{
		*position = m_current_animation.current_position;
	}

	short get_animation_index()
	{
		return m_animation_index;
	}

	bool get_current_animation_transitioning()
	{
		return get_current_animation_transitioning_out() || get_current_animation_transitioning_in();
	}

	bool get_current_animation_transitioning_in()
	{
		return TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_in_bit) ? true : false;
	}

	bool get_current_animation_transitioning_out()
	{
		return TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_out_bit) ? true : false;
	}

	e_controller_index get_first_responding_controller()
	{
		if (TEST_BIT(get_controller_mask(), _controller0))
		{
			return _controller0;
		}
		else if (TEST_BIT(get_controller_mask(), _controller1))
		{
			return _controller1;
		}
		else if (TEST_BIT(get_controller_mask(), _controller2))
		{
			return _controller2;
		}
		else if (TEST_BIT(get_controller_mask(), _controller3))
		{
			return _controller3;
		}
		else
		{
			return k_no_controller;
		}
	}

	c_user_interface_widget *get_focused_child()
	{
		c_user_interface_widget *child;
		for (child = get_children(); child != NULL && !child->has_focus(); child = child->get_next())
		{
		}
		return child;
	}

	bool has_focus()
	{
		return has_focus(_user_interface_focus_controller);
	}

	c_user_interface_widget *get_head_linked_widget()
	{
		c_user_interface_widget *head;
		for (head = this; head->get_previous() != NULL; head = head->get_previous())
		{
		}
		return head;
	}

	c_user_interface_widget *get_next()
	{
		return m_next;
	}

	c_user_interface_widget *get_parent()
	{
		return m_parent;
	}

	c_user_interface_widget *get_previous()
	{
		return m_previous;
	}

	short get_render_depth_bias()
	{
		return m_render_depth_bias;
	}

	long get_serialization_id()
	{
		return m_serialization_id;
	}

	long get_tag_block_index() const
	{
		return m_tag_block_index;
	}

	c_user_interface_widget *get_tail_linked_widget()
	{
		c_user_interface_widget *tail;
		for (tail = this; tail->get_next() != NULL; tail = tail->get_next())
		{
		}
		return tail;
	}

	real_rgb_color get_tint_color()
	{
		return m_tint_color;
	}

	e_widget_type get_type()
	{
		return m_type;
	}

	bool get_visible()
	{
		return m_visible;
	}

	void set_allocated(bool allocated)
	{
		m_allocated = allocated;
	}

	void set_animation_flag(short flag, bool value)
	{
		SET_FLAG(m_current_animation.flags, flag, value);
	}

	void set_animation_index(short animation_index)
	{
		m_animation_index = animation_index;
	}

	/* for a widget that was copied from another one; the name is ours */
	void clear_links()
	{
		m_previous = NULL;
		m_next = NULL;
		m_parent = NULL;
		m_children = NULL;
	}

	void set_parent(c_user_interface_widget *parent)
	{
		m_parent = parent;
	}

	void set_render_depth_bias(short render_depth_bias)
	{
		m_render_depth_bias = render_depth_bias;
	}

	void set_tag_block_index(short tag_block_index)
	{
		m_tag_block_index = tag_block_index;
	}

	void set_tint_color(real_rgb_color const &tint_color)
	{
		m_tint_color = tint_color;
	}

	void set_visible(bool visible)
	{
		m_visible = visible;
	}

protected:
	e_widget_type m_type;
	short m_controller_mask;
	short m_tag_block_index;
	long m_serialization_id;
	c_user_interface_widget *m_parent;
	c_user_interface_widget *m_children;
	c_user_interface_widget *m_next;
	c_user_interface_widget *m_previous;
	rectangle2d m_bounds;
	real_rgb_color m_tint_color;
	s_widget_animation m_current_animation;
	short m_animation_index;
	short m_render_depth_bias;
	bool m_allocated;
	bool m_enabled;
	bool m_visible;
	bool m_accepts_events;
};

/* ---------- inline functions */

inline bool c_user_interface_widget::widget_animation_delay_in_effect(void)
{
	return (unsigned long)m_current_animation.delayed_start_time > user_interface_milliseconds();
}

#endif // __USER_INTERFACE_WIDGET_H__
