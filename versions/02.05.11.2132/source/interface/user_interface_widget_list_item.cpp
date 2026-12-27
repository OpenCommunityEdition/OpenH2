/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_widget_list_item.cpp"

/* ---------- code */

c_list_item_widget::c_list_item_widget() :
	c_user_interface_widget(_widget_type_list_item, NONE),
	m_data_index(NONE),
	m_focused_signal(),
	m_selected_signal()
{
	m_type = _widget_type_list_item;
	m_enabled = true;
}

void c_list_item_widget::setup_from_skin(point2d *bottom_left, s_list_item_skin_definition *skin)
{
	match_assert(THIS_FILE, 35, bottom_left!=NULL);
	match_assert(THIS_FILE, 36, skin!=NULL);

	long i;
	for (i = 0; i < skin->bitmap_blocks.count; i++)
	{
		c_bitmap_widget *bitmap_widget = add_bitmap_block_from_tag_block_reference((s_bitmap_block_reference *)skin->bitmap_blocks.address + i);
		rectangle2d bounds;
		bitmap_widget->get_unprojected_bounds(&bounds);
		offset_rectangle2d(&bounds, 0, (short)ABS(bounds.y1 - bounds.y0));
		bitmap_widget->set_bounds(offset_rectangle2d(&bounds, bottom_left->x, bottom_left->y));
	}

	for (i = 0; i < skin->text_blocks.count; i++)
	{
		c_text_widget *text_widget = add_text_block_from_tag_block_reference((s_text_block_reference *)skin->text_blocks.address + i);
		rectangle2d bounds;
		text_widget->get_unprojected_bounds(&bounds);
		text_widget->set_bounds(offset_rectangle2d(&bounds, bottom_left->x, bottom_left->y));
	}
}

c_bitmap_widget *c_list_item_widget::add_bitmap_block_from_tag_block_reference(s_bitmap_block_reference *reference)
{
	match_assert(THIS_FILE, 65, reference!=NULL);
	c_bitmap_widget *widget = new(0, 0) c_bitmap_widget(reference);
	match_assert(THIS_FILE, 67, widget!=NULL);
	widget->set_allocated(true);
	add_child_widget(widget);
	return widget;
}

c_text_widget *c_list_item_widget::add_text_block_from_tag_block_reference(s_text_block_reference *reference)
{
	match_assert(THIS_FILE, 77, reference!=NULL);
	c_text_widget *widget = new(0, 0) c_text_widget();
	match_assert(THIS_FILE, 79, widget!=NULL);
	widget->set_allocated(true);
	add_child_widget(widget);
	widget->setup_from_tag_block(reference);
	widget->get_text()->set_string(L"<uninitialized text>");
	return widget;
}

void c_list_item_widget::update()
{
	match_assert(THIS_FILE, 95, get_parent()!=NULL);
	match_assert(THIS_FILE, 96, get_parent()->get_type()==_widget_type_list);

	c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());
	e_list_item_skin skin = parent_list->get_skin();
	parent_list->format_item(this, skin);
	c_user_interface_widget::update();
}

void c_list_item_widget::render(rectangle2d const *window_bounds)
{
	c_user_interface_widget::render(window_bounds);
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
	match_assert(THIS_FILE, 163, get_parent()!=NULL);
	match_assert(THIS_FILE, 164, get_parent()->get_type()==_widget_type_list);

	c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());
	s_single_animation_reference *animation_reference = parent_list->get_list_item_animation(_list_item_animation_received_focus);
	match_assert(THIS_FILE, 170, animation_reference!=NULL);

	s_widget_animation animation;
	animation.keyframes = (s_animation_keyframe_reference *)animation_reference->keyframes.address;
	animation.number_of_keyframes = (short)animation_reference->keyframes.count;
	animation.current_keyframe_index = 0;
	animation.direction = 1;
	animation.flags = 0;
	animation.delay_milliseconds = 0;
	animation.loop_mode = _widget_animation_loop_mode_none;
	animation.delayed_start_time = 0;
	animation.period_milliseconds = animation_reference->period_milliseconds;
	animation.current_position.x = animation.current_position.y = animation.current_position.z = 0.0f;
	animation.current_alpha = 1.0f;
	set_current_animation_recursive(&animation);

	m_focused_signal.send();
}

void c_list_item_widget::lost_focus()
{
	if (get_parent() != NULL)
	{
		match_assert(THIS_FILE, 199, get_parent()->get_type()==_widget_type_list);

		c_list_widget *parent_list = static_cast<c_list_widget *>(get_parent());

		if (get_previous() == NULL && user_interface_milliseconds() - m_current_animation.delayed_start_time <= 1)
		{
			s_widget_animation animation;
			csmemset(&animation, 0, sizeof(animation));
			animation.direction = 1;
			animation.loop_mode = _widget_animation_loop_mode_none;
			set_current_animation_recursive(&animation);
		}
		else
		{
			s_single_animation_reference *animation_reference = parent_list->get_list_item_animation(_list_item_animation_lost_focus);
			match_assert(THIS_FILE, 219, animation_reference!=NULL);

			s_widget_animation animation;
			animation.keyframes = (s_animation_keyframe_reference *)animation_reference->keyframes.address;
			animation.number_of_keyframes = (short)animation_reference->keyframes.count;
			animation.current_keyframe_index = 0;
			animation.direction = 1;
			animation.flags = 0;
			animation.delay_milliseconds = 0;
			animation.loop_mode = _widget_animation_loop_mode_none;
			animation.delayed_start_time = 0;
			animation.period_milliseconds = animation_reference->period_milliseconds;
			animation.current_position.x = animation.current_position.y = animation.current_position.z = 0.0f;
			animation.current_alpha = 1.0f;
			set_current_animation_recursive(&animation);
		}
	}
}

void c_list_item_widget::compute_bounds(rectangle2d *item_bounds)
{
	match_assert(THIS_FILE, 243, item_bounds!=NULL);

	item_bounds->x0 = SHORT_MAX;
	item_bounds->x1 = SHORT_MIN;
	item_bounds->y0 = SHORT_MIN;
	item_bounds->y1 = SHORT_MAX;

	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		match_assert(THIS_FILE, 257, child->get_type()==_widget_type_text || child->get_type()==_widget_type_bitmap);

		rectangle2d child_bounds;
		child->get_unprojected_bounds(&child_bounds);
		if (child_bounds.x0 < item_bounds->x0)
		{
			item_bounds->x0 = child_bounds.x0;
		}
		if (child_bounds.x1 > item_bounds->x1)
		{
			item_bounds->x1 = child_bounds.x1;
		}
		if (child_bounds.y0 > item_bounds->y0)
		{
			item_bounds->y0 = child_bounds.y0;
		}
		if (child_bounds.y1 < item_bounds->y1)
		{
			item_bounds->y1 = child_bounds.y1;
		}
	}

	short width = item_bounds->x1 - item_bounds->x0;
	short height = item_bounds->y0 - item_bounds->y1;
	if (width < 0 || height < 0)
	{
		csmemset(item_bounds, 0, sizeof(item_bounds));
	}
}
