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

#define THIS_FILE "\\halo2\\main\\source\\interface\\user_interface_widget_list_item.cpp"

/* ---------- public code */

c_list_item_widget::c_list_item_widget() :
	c_group_widget(_widget_type_list_item, 0),
	m_data_index(NONE),
	m_intro_animation_delay_milliseconds(0),
	m_focused_signal(),
	m_selected_signal()
{
	m_type = _widget_type_list_item;
	m_enabled = true;
}

void c_list_item_widget::update()
{
	match_assert(THIS_FILE, 33, get_parent()!=NULL);
	match_assert(THIS_FILE, 34, get_parent()->get_type()==_widget_type_list);

	c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());
	e_list_item_skin skin = parent_list->get_skin();
	parent_list->format_item(this, skin);
	update_child_bitmaps_based_on_focused_state();
	c_user_interface_widget::update();
}

bool c_list_item_widget::handle_event(s_event_record *event)
{
	bool handled = false;
	bool parent_is_list = get_parent()->get_type() == _widget_type_list;

	if (parent_is_list &&
		event->type == _event_type_button_press &&
		(event->component == _controller_component_button_a || event->component == _controller_component_button_start))
	{
		m_selected_signal.send(event);
		user_interface_play_sound(_user_interface_sound_effect_selection);
		get_parent()->handle_event(event);
		handled = true;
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

void c_list_item_widget::received_focus()
{
	match_assert(THIS_FILE, 92, get_parent()!=NULL);
	match_assert(THIS_FILE, 93, get_parent()->get_type()==_widget_type_list);

	if (!get_current_animation_transitioning())
	{
		c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());
		s_single_animation_reference *animation_reference = parent_list->get_list_item_animation(_list_item_animation_received_focus);
		match_assert(THIS_FILE, 101, animation_reference!=NULL);

		s_widget_animation animation;
		animation.state = _widget_animation_state_idle;
		animation.keyframes = (s_animation_keyframe_reference *)animation_reference->keyframes.address;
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

void c_list_item_widget::lost_focus()
{
	if (!get_current_animation_transitioning() && get_parent() != NULL)
	{
		match_assert(THIS_FILE, 135, get_parent()->get_type()==_widget_type_list);

		c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());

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
			s_single_animation_reference *animation_reference = parent_list->get_list_item_animation(_list_item_animation_lost_focus);
			match_assert(THIS_FILE, 156, animation_reference!=NULL);

			s_widget_animation animation;
			csmemset(&animation, 0, sizeof(animation));
			animation.state = _widget_animation_state_idle;
			animation.keyframes = (s_animation_keyframe_reference *)animation_reference->keyframes.address;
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
