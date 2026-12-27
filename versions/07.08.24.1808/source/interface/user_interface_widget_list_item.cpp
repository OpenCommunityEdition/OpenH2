/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_group_widget.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_widget_list_item.cpp"

/* ---------- globals */

bool g_play_list_item_selection_sound = true;

/* ---------- public code */

c_list_item_widget::c_list_item_widget() :
	c_group_widget(_widget_type_list_item, 0),
	m_data_index(NONE),
	m_intro_animation_delay_milliseconds(0),
	m_selectable(true),
	m_focused_signal(),
	m_selected_signal()
{
	m_type = _widget_type_list_item;
	m_enabled = true;
}

void c_list_item_widget::update()
{
	match_assert(THIS_FILE, 36, get_parent()!=NULL);
	match_assert(THIS_FILE, 37, get_parent()->get_type()==_widget_type_list);

	c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());
	e_list_item_skin skin = parent_list->get_skin();
	parent_list->format_item(this, skin);
	update_child_bitmaps_based_on_focused_state();
	c_user_interface_widget::update();
}

bool c_list_item_widget::handle_event(s_event_record *event)
{
	bool handled = false;

	if (get_parent()->get_type() == _widget_type_list)
	{
		bool pressed = event->type == _event_type_button_press &&
			(event->component == _controller_component_button_a || event->component == _controller_component_button_start);
		bool clicked = event->type == _event_type_mouse_click;

		if (pressed || (clicked && has_focus(_user_interface_focus_controller)))
		{
			if (m_data_index != NONE && m_selectable)
			{
				m_selected_signal.send(event);
				get_parent()->handle_event(event);

				if (g_play_list_item_selection_sound)
				{
					user_interface_play_sound(_user_interface_sound_effect_selection);
				}

				g_play_list_item_selection_sound = true;
				handled = true;
			}
		}
		else if (clicked && !has_focus(_user_interface_focus_controller))
		{
			if (m_data_index != NONE && m_selectable)
			{
				match_assert(THIS_FILE, 91, get_parent_screen());

				if (get_parent_screen()->get_focused_child() != NULL)
				{
					c_user_interface_widget *focused_child = get_parent_screen()->get_focused_child();

					focused_child->set_focus(_user_interface_focus_controller, false);
				}

				get_parent_screen()->handle_list_item_event(event);
				set_focus(_user_interface_focus_controller, true);

				if (get_parent() != NULL && get_parent()->get_type() == _widget_type_list)
				{
					static_cast<c_list_widget *>(get_parent())->send_highlighted_signal_for_item(this);
				}

				c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());

				if (parent_list != NULL && parent_list->get_select_items_on_focus())
				{
					handle_event(event);
				}
			}

			handled = true;
		}
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}

bool c_list_item_widget::should_render()
{
	bool result = contains_valid_data() && c_user_interface_widget::should_render();
	return result;
}

bool c_list_item_widget::contains_valid_data()
{
	return get_data_index() != NONE;
}

void c_list_item_widget::received_focus(e_user_interface_focus focus)
{
	match_assert(THIS_FILE, 145, get_parent()!=NULL);
	match_assert(THIS_FILE, 146, get_parent()->get_type()==_widget_type_list);

	if (!get_current_animation_transitioning() && m_selectable)
	{
		c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());
		e_list_item_animation list_item_animation;

		switch (focus)
		{
		case _user_interface_focus_controller:
			list_item_animation = has_focus(_user_interface_focus_mouse) ? _list_item_animation_mouse_to_controller_focus : _list_item_animation_received_focus;
			break;
		case _user_interface_focus_mouse:
			if (has_focus(_user_interface_focus_controller))
			{
				return;
			}
			list_item_animation = _list_item_animation_mouse_focus;
			break;
		default:
			match_unreachable(THIS_FILE, 224);
			break;
		}

		s_single_animation_reference *animation_reference = parent_list->get_list_item_animation(list_item_animation);
		match_assert(THIS_FILE, 232, animation_reference!=NULL);

		s_widget_animation animation;
		animation.state = _widget_animation_state_idle;
		animation.keyframes = TAG_BLOCK_GET_ELEMENT(&animation_reference->keyframes, 0, s_animation_keyframe_reference);
		animation.number_of_keyframes = (short)animation_reference->keyframes.count;
		animation.current_keyframe_index = 0;
		animation.direction = 1;
		animation.flags = 0;
		animation.delay_milliseconds = 0;
		animation.loop_mode = _widget_animation_loop_mode_none;
		animation.start_time = 0;
		animation.delayed_start_time = 0;
		animation.period_milliseconds = animation_reference->period_milliseconds;
		animation.current_position.x = animation.current_position.y = animation.current_position.z = 0.0f;
		animation.current_alpha = 1.0f;
		set_current_animation_recursive(&animation);
	}

	m_focused_signal.send();
}

void c_list_item_widget::lost_focus(e_user_interface_focus focus)
{
	if (!get_current_animation_transitioning() && get_parent() != NULL)
	{
		match_assert(THIS_FILE, 268, get_parent()->get_type()==_widget_type_list);

		c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());
		short scroll_direction = parent_list->get_scroll_direction(); /* the game reads it in this file, but nothing uses the result: the place is a guess */

		if (get_previous() == NULL && user_interface_milliseconds() - m_current_animation.delayed_start_time <= 1)
		{
			s_widget_animation animation;
			csmemset(&animation, 0, sizeof(animation));
			animation.state = _widget_animation_state_idle;
			animation.direction = 1;
			animation.loop_mode = _widget_animation_loop_mode_none;
			set_current_animation_recursive(&animation);
		}
		else
		{
			e_list_item_animation list_item_animation;

			switch (focus)
			{
			case _user_interface_focus_controller:
				list_item_animation = has_focus(_user_interface_focus_mouse) ? _list_item_animation_controller_to_mouse_focus : _list_item_animation_lost_focus;
				break;
			case _user_interface_focus_mouse:
				if (has_focus(_user_interface_focus_controller))
				{
					return;
				}
				list_item_animation = _list_item_animation_lost_mouse_focus;
				break;
			default:
				match_unreachable(THIS_FILE, 312);
				break;
			}

			s_single_animation_reference *animation_reference = parent_list->get_list_item_animation(list_item_animation);
			match_assert(THIS_FILE, 320, animation_reference!=NULL);

			s_widget_animation animation;
			csmemset(&animation, 0, sizeof(animation));
			animation.state = _widget_animation_state_idle;
			animation.keyframes = TAG_BLOCK_GET_ELEMENT(&animation_reference->keyframes, 0, s_animation_keyframe_reference);
			animation.number_of_keyframes = (short)animation_reference->keyframes.count;
			animation.current_keyframe_index = 0;
			animation.direction = 1;
			animation.flags = 0;
			animation.delay_milliseconds = 0;
			animation.loop_mode = _widget_animation_loop_mode_none;
			animation.start_time = 0;
			animation.delayed_start_time = 0;
			animation.period_milliseconds = animation_reference->period_milliseconds;
			animation.current_position.x = animation.current_position.y = animation.current_position.z = 0.0f;
			animation.current_alpha = 1.0f;
			set_current_animation_recursive(&animation);
		}
	}
}

bool c_list_item_widget::can_receive_mouse_focus()
{
	c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());

	return parent_list != NULL ? parent_list->get_list_can_receive_mouse_focus() : false;
}

void c_list_item_widget::update_child_bitmaps_based_on_focused_state()
{
	if (get_parent() != NULL && get_parent()->get_type() == _widget_type_list)
	{
		c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());
		short sprite_frame = parent_list->list_item_is_focused_item(this) ? 0 : (parent_list->list_item_preceeds_focused_item(this) ? 1 : 2);

		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			if (child->get_type() == _widget_type_bitmap)
			{
				c_bitmap_widget *bitmap = static_cast<c_bitmap_widget *>(child);
				if (bitmap->set_sprite_frame_based_on_relative_list_position())
				{
					bitmap->set_current_sprite_frame(sprite_frame);
				}
			}
		}
	}
}
