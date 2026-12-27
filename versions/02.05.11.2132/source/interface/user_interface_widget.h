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
	_widget_type_table_view,
	_widget_type_list_item,
	_widget_type_table_view_list_row,
	_widget_type_table_view_list_cell,
	_widget_type_button,
	_widget_type_group,
	_widget_type_tab_view,
	_widget_type_text,
	_widget_type_callout,
	_widget_type_model,
	_widget_type_bitmap,
	_widget_type_shape,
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

/* ---------- forward declarations */

enum e_user_interface_channel;
class c_screen_widget;
class c_user_interface_text;
struct s_event_record;

/* ---------- types */

struct s_animation_keyframe_reference
{
	long flags;
	real alpha;
	real_point3d position;
};

struct s_widget_animation
{
	s_animation_keyframe_reference *keyframes;
	short number_of_keyframes;
	short current_keyframe_index;
	short direction;
	short flags;
	long delay_milliseconds;
	e_widget_animation_loop_mode loop_mode;
	long delayed_start_time;
	long period_milliseconds;
	real_point3d current_position;
	real current_alpha;
};

struct s_widget_animation_definition
{
	long flags;
	long intro_period_milliseconds;
	tag_block intro_keyframes;     /* s_animation_keyframe_reference */
	byte unknown14[0x10];
	long outro_period_milliseconds;
	tag_block outro_keyframes;     /* s_animation_keyframe_reference */
	byte unknown34[0x10];
	long idle_period_milliseconds;
	short idle_loop_mode;
	short unknown4A;
	tag_block idle_keyframes;      /* s_animation_keyframe_reference */
	byte unknown58[0x10];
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
	virtual long get_intro_animation_delay_milliseconds();
	virtual void set_string(wchar_t *string);
	virtual void transfer_focus_to_child(c_user_interface_widget *child);
	virtual bool handle_event(s_event_record *event);
	virtual e_user_interface_channel get_channel();
	virtual void received_focus();
	virtual void lost_focus();
	virtual void set_driving_controllers_recursive(short controller_mask);

	virtual c_user_interface_text *get_text()
	{
		match_assert("..\\..\\source\\interface\\user_interface_internal.h", 217, !"override this function in your subclass");
		return NULL;
	}

	virtual bool should_render();
	virtual real get_render_alpha();

	void add_child_widget(c_user_interface_widget *child);
	void animate(unsigned long current_time);
	bool can_determine_channel();
	bool can_handle_events();
	void get_animation(short animation_index, e_widget_animation_state state, s_widget_animation *animation);
	c_user_interface_widget *get_deepest_focused_child();
	long get_new_serialization_id();
	rectangle2d *get_projected_bounds(rectangle2d const *window_bounds, rectangle2d *projected_bounds);
	real_rectangle2d *get_real_projected_bounds(rectangle2d const *window_bounds, real_rectangle2d *projected_bounds);
	real get_rendered_depth();
	rectangle2d *get_unprojected_bounds(rectangle2d *unprojected_bounds);
	c_user_interface_widget *get_widget_from_serialization_id(long serialization_id);
	bool has_focus();
	void remove_one_child(c_user_interface_widget *child);
	void set_bounds(rectangle2d *new_bounds);
	void set_current_animation(s_widget_animation const *animation);
	void set_current_animation_from_tag_recursive(e_widget_animation_state state);
	void set_current_animation_recursive(s_widget_animation const *animation);
	void set_focus(bool focus);
	void transfer_focus_to_next_sibling();
	void transfer_focus_to_previous_sibling();
	c_user_interface_widget *try_and_get_nth_widget_of_type(e_widget_type type, short n, bool recursive);
	bool widget_animation_delay_in_effect();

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

	void get_current_animated_position(real_point3d *position)
	{
		*position = m_current_animation.current_position;
	}

	short get_animation_index()
	{
		return m_animation_index;
	}

	bool get_current_animation_transitioning_in()
	{
		return TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_in_bit) ? true : false;
	}

	bool get_current_animation_transitioning_out()
	{
		return TEST_BIT(m_current_animation.flags, _widget_animation_transitioning_out_bit) ? true : false;
	}

	c_user_interface_widget *get_focused_child()
	{
		c_user_interface_widget *child;
		for (child = get_children(); child != NULL && !child->has_focus(); child = child->get_next())
		{
		}
		return child;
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

	c_screen_widget *get_parent_screen()
	{
		c_user_interface_widget *parent;
		for (parent = get_parent(); parent != NULL && parent->get_type() != _widget_type_screen; parent = parent->get_parent())
		{
		}
		return (c_screen_widget *)parent;
	}

	c_user_interface_widget *get_previous()
	{
		return m_previous;
	}

	e_window_index get_render_window()
	{
		return m_render_window;
	}

	long get_serialization_id()
	{
		return m_serialization_id;
	}

	short get_sibling_index()
	{
		short index = 0;
		for (c_user_interface_widget *sibling = get_previous(); sibling != NULL; sibling = sibling->get_previous())
		{
			index++;
		}
		return index;
	}

	c_user_interface_widget *get_tail_linked_widget()
	{
		c_user_interface_widget *tail;
		for (tail = this; tail->get_next() != NULL; tail = tail->get_next())
		{
		}
		return tail;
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

	void set_parent(c_user_interface_widget *parent)
	{
		m_parent = parent;
	}

	void set_tint_color(real_rgb_color tint_color)
	{
		m_tint_color = tint_color;
	}

	void set_visible(bool visible)
	{
		m_visible = visible;
	}

protected:
	e_widget_type m_type;
	e_window_index m_render_window;
	short m_controller_mask;
	long m_serialization_id;
	c_user_interface_widget *m_parent;
	c_user_interface_widget *m_children;
	c_user_interface_widget *m_next;
	c_user_interface_widget *m_previous;
	rectangle2d m_bounds;
	real_rgb_color m_tint_color;
	s_widget_animation m_current_animation;
	short m_animation_index;
	bool m_allocated;
	bool m_enabled;
	bool m_visible;
};

#endif // __USER_INTERFACE_WIDGET_H__
