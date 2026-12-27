/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_group_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_widget_list.cpp"

enum
{
	k_arrow_highlight_frames = 5,

	/* the name in the assertion of remove_highlight_from_all_items */
	k_number_of_highlight_types = k_number_of_user_interface_focuses
};

/* ---------- private code */

/* the name is ours; without `inline`, or the compiler does not call it as in the original */
template<typename t_type>
void swap_values(t_type &a, t_type &b)
{
	t_type temporary_value = a;
	a = b;
	b = temporary_value;
}

/* ---------- public code */

c_list_widget::c_list_widget(short controller_mask) :
	c_user_interface_widget(_widget_type_list, controller_mask),
	m_list_data(NULL),
	m_up_arrow_highlight_frames(0),
	m_down_arrow_highlight_frames(0),
	m_intro_animation_delay_milliseconds(0),
	m_select_items_on_focus(false),
	m_list_items_wrap(false),
	m_list_can_receive_mouse_focus(false),
	m_list_datums_wrap(false),
	m_list_flavor_descriptions_come_from_panes(false),
	m_owns_list_data(true),
	m_item_highlighted_signal(),
	m_item_selected_signal()
{
}

void c_list_widget::pre_initialize()
{
	c_list_item_widget *list_items = get_list_item_array();
	long list_item_count = get_list_item_array_count();
	short controller_mask = get_controller_mask();

	for (long i = 0; i < list_item_count; i++)
	{
		list_items[i].set_driving_controllers_recursive(controller_mask);
		insert_item(&list_items[i]);
	}
}

void c_list_widget::initialize()
{
	c_user_interface_widget::initialize();
	reset_list_item_indices();

	if (!has_focus() && get_children() != NULL)
	{
		transfer_focus_to_child(get_children());
		send_highlighted_signal_for_item(get_children());
	}
}

void c_list_widget::dispose()
{
	if (m_owns_list_data && m_list_data != NULL)
	{
		data_dispose(m_list_data, THIS_FILE, 88);
		m_list_data = NULL;
	}

	c_user_interface_widget::dispose();
}

s_list_reference const *c_list_widget::get_list_definition()
{
	s_list_reference const *definition = NULL;
	c_screen_widget *parent = static_cast<c_screen_widget *>(get_parent());

	if (parent != NULL)
	{
		s_window_pane_reference const *pane = parent->get_pane_definition();
		if (pane != NULL && pane->lists.count > 0)
		{
			definition = TAG_BLOCK_GET_ELEMENT(&pane->lists, 0, s_list_reference);
		}
	}

	return definition;
}

void c_list_widget::setup_from_tag_block(bool remove_extra_items)
{
	pre_initialize();

	s_list_reference const *list_definition = get_list_definition();
	c_user_interface_widget *menu_item = get_children();

	match_assert(THIS_FILE, 130, get_parent_screen() != NULL);

	m_list_items_wrap = list_definition != NULL ? TEST_BIT(list_definition->flags, _list_reference_items_wrap_bit) : false;
	m_list_can_receive_mouse_focus = list_definition != NULL ? TEST_BIT(list_definition->flags, _list_reference_can_receive_mouse_focus_bit) : false;
	m_animation_index = list_definition != NULL ? (list_definition->animation_index - 1) : 0;
	m_intro_animation_delay_milliseconds = list_definition != NULL ? list_definition->intro_animation_delay_milliseconds : 0;

	if (list_definition != NULL)
	{
		short item_height = 0;
		short width = 0;
		s_list_item_skin_definition const *list_skin = user_interface_get_list_item_skin(list_definition->skin_index);
		match_vassert(THIS_FILE, 151, list_skin != NULL, "list referenced a skin that does not exist");

		point2d bottom_left = list_definition->bottom_left;
		rectangle2d item_bounds;
		long k;
		for (k = 0; k < list_definition->number_of_visible_items; k++)
		{
			if (menu_item == NULL)
			{
				break;
			}

			match_assert(THIS_FILE, 162, menu_item->get_type()==_widget_type_list_item);
			c_list_item_widget *item = static_cast<c_list_item_widget *>(menu_item);
			item->setup_from_skin(&bottom_left, list_skin);
			item->set_animation_index(m_animation_index);
			item->set_intro_animation_delay_milliseconds(m_intro_animation_delay_milliseconds);

			item->compute_bounds(&item_bounds);
			item->set_bounds(&item_bounds);
			width = item_bounds.x1 - item_bounds.x0;
			item_height = -(item_bounds.y1 - item_bounds.y0);
			bottom_left.y -= item_height;
			menu_item = item->get_next();
		}

		rectangle2d bounds;
		bounds.x0 = bottom_left.x;
		bounds.x1 = bounds.x0 + width;
		bounds.y0 = bottom_left.y;
		bounds.y1 = bounds.y0 + item_height * k;
		set_bounds(&bounds);
	}

	if (remove_extra_items)
	{
		while (menu_item != NULL)
		{
			c_user_interface_widget *next = menu_item->get_next();
			remove_item(menu_item);
			menu_item = next;
		}
	}
}

s_single_animation_reference *c_list_widget::get_list_item_animation(e_list_item_animation animation)
{
	s_list_reference const *definition = get_list_definition();
	s_list_item_skin_definition const *skin_definition;

	if (definition != NULL)
	{
		skin_definition = user_interface_get_list_item_skin(definition->skin_index);
		match_vassert(THIS_FILE, 210, skin_definition != NULL, "list referenced a skin that does not exist");
	}
	else
	{
		skin_definition = user_interface_get_list_item_skin(_list_item_skin_default);
		match_vassert(THIS_FILE, 215, skin_definition != NULL, "no default list skin was available");
	}

	match_vassert(THIS_FILE, 218, animation < skin_definition->item_animations.count, "list skin is missing a required list item animation");

	s_single_animation_reference *result = TAG_BLOCK_GET_ELEMENT(&skin_definition->item_animations, animation, s_single_animation_reference);
	return result;
}

void c_list_widget::update()
{
	if (list_has_more_items_up() && m_up_arrow_highlight_frames != 0)
	{
		m_up_arrow_highlight_frames--;
	}

	if (list_has_more_items_down() && m_down_arrow_highlight_frames != 0)
	{
		m_down_arrow_highlight_frames--;
	}

	c_user_interface_widget::update();
}

void c_list_widget::render(rectangle2d const *window_bounds)
{
	short x_offset;
	short y_offset;
	user_interface_splitscreen_title_safe_calculate_render_offsets(window_bounds, &x_offset, &y_offset);

	if (!get_current_animation_transitioning())
	{
		e_list_item_skin skin_index = get_skin();
		s_list_item_skin_definition const *skin = user_interface_get_list_item_skin(skin_index);
		if (skin != NULL)
		{
			long bitmap_frame = NONE;
			real alpha;
			unsigned long color;
			rectangle2d list_rect;
			real_rectangle2d dest_rect;
			real_rectangle2d source_rect;
			bitmap_data *bitmap;
			struct bitmap_group *bitmap_group;
			real depth;

			bitmap_group = static_cast<struct bitmap_group *>(tag_get(BITMAP_GROUP_TAG, skin->arrows_bitmap.index));
			bitmap = NULL;
			depth = get_rendered_depth();
			m_up_arrow_visible = false;
			m_down_arrow_visible = false;
			get_unprojected_bounds(&list_rect);

			if (skin->arrows_bitmap.index != NONE)
			{
				if (list_has_more_items_up())
				{
					bitmap_frame = 0;
					m_up_arrow_visible = true;
					if (m_up_arrow_highlight_frames != 0)
					{
						alpha = 1.0f;
					}
					else
					{
						alpha = 0.5f;
					}
					match_assert(THIS_FILE, 292, bitmap_group);
					bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_frame, bitmap_data);
					match_warn(THIS_FILE, 293, bitmap);
					if (bitmap != NULL)
					{
						long blend_function = 0;
						source_rect.x0 = source_rect.y0 = 0.0f;
						source_rect.x1 = (real)bitmap->width;
						source_rect.y1 = (real)bitmap->height;

						m_up_arrow_bounds.x0 = (real)(list_rect.x0 + skin->up_arrow_offset.x);
						m_up_arrow_bounds.x1 = m_up_arrow_bounds.x0 + (real)bitmap->width;
						m_up_arrow_bounds.y0 = (real)(list_rect.y1 + skin->up_arrow_offset.y);
						m_up_arrow_bounds.y1 = m_up_arrow_bounds.y0 - (real)bitmap->height;

						offset_real_rectangle2d(&m_up_arrow_bounds, (real)x_offset, (real)y_offset);
						dest_rect = m_up_arrow_bounds;
						user_interface_transform_real_rectangle2d(&dest_rect, depth, window_bounds);

						color = (real_to_long_round(alpha * 255.0f) << 24) | 0xFF0000 | 0x00FF00 | 0x0000FF;
						draw_bitmap(bitmap, &source_rect, &dest_rect, color, false, blend_function);
					}
				}

				if (list_has_more_items_down())
				{
					bitmap_frame = 1;
					m_down_arrow_visible = true;
					if (m_down_arrow_highlight_frames != 0)
					{
						alpha = 1.0f;
					}
					else
					{
						alpha = 0.5f;
					}
					match_assert(THIS_FILE, 338, bitmap_group);
					bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_frame, bitmap_data);
					if (bitmap != NULL)
					{
						long blend_function = 0;
						source_rect.x0 = source_rect.y0 = 0.0f;
						source_rect.x1 = (real)bitmap->width;
						source_rect.y1 = (real)bitmap->height;

						m_down_arrow_bounds.x0 = (real)(list_rect.x0 + skin->down_arrow_offset.x);
						m_down_arrow_bounds.x1 = m_down_arrow_bounds.x0 + (real)bitmap->width;
						m_down_arrow_bounds.y0 = (real)(list_rect.y1 + skin->down_arrow_offset.y);
						m_down_arrow_bounds.y1 = m_down_arrow_bounds.y0 - (real)bitmap->height;

						offset_real_rectangle2d(&m_down_arrow_bounds, (real)x_offset, (real)y_offset);
						dest_rect = m_down_arrow_bounds;
						user_interface_transform_real_rectangle2d(&dest_rect, depth, window_bounds);

						color = (real_to_long_round(alpha * 255.0f) << 24) | 0xFF0000 | 0x00FF00 | 0x0000FF;
						draw_bitmap(bitmap, &source_rect, &dest_rect, color, false, blend_function);
					}
				}
			}
		}
	}

	c_user_interface_widget::render(window_bounds);
}

bool c_list_widget::handle_event(s_event_record *event)
{
	bool handled = false;
	bool select_focused_item = false;

	switch (event->type)
	{
	case _event_type_tab_up:
	case _event_type_scroll_up:
		advance_list(-1);
		handled = true;
		break;

	case _event_type_tab_down:
	case _event_type_scroll_down:
		advance_list(1);
		handled = true;
		break;

	case _event_type_character:
		switch (event->component)
		{
		case VK_TAB:
			advance_list(1);
			handled = true;
			break;

		case VK_PRIOR:
			advance_page(true, NONE);
			handled = true;
			break;

		case VK_NEXT:
			advance_page(false, NONE);
			handled = true;
			break;
		}
		break;

	case _event_type_button_press:
		switch (event->component)
		{
		case _controller_component_button_left_trigger:
			advance_page(true, NONE);
			handled = true;
			break;

		case _controller_component_button_right_trigger:
			advance_page(false, NONE);
			handled = true;
			break;

		case _controller_component_button_a:
		case _controller_component_button_start:
			select_focused_item = true;
			break;
		}
		break;

	case _event_type_mouse_click:
		select_focused_item = true;
		break;
	}

	if (select_focused_item && !widget_has_other_interface_overlayed())
	{
		c_user_interface_widget *focused = get_focused_child();
		if (focused != NULL)
		{
			long data_index = get_list_item_data_index(focused);
			m_item_selected_signal.send(event, data_index);
		}
		else
		{
			match_assert(THIS_FILE, 457, get_children()==NULL);
		}
		handled = true;
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}

void c_list_widget::received_focus(e_user_interface_focus focus)
{
	if (focus == _user_interface_focus_controller)
	{
		transfer_focus_to_child(get_children());
		send_highlighted_signal_for_item(get_children());
	}
}

e_list_item_skin c_list_widget::get_skin()
{
	s_list_reference const *list_definition = get_list_definition();
	e_list_item_skin skin;
	if (list_definition != NULL)
	{
		skin = static_cast<e_list_item_skin>(list_definition->skin_index);
	}
	else
	{
		skin = _list_item_skin_default;
	}
	return skin;
}

void c_list_widget::reset_list_item_indices()
{
	if (m_list_data != NULL)
	{
		long data_index = data_next_index(m_list_data, NONE);
		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			switch (child->get_type())
			{
			case _widget_type_list_item:
				{
					c_list_item_widget *list_item = static_cast<c_list_item_widget *>(child);
					list_item->set_data_index(data_index);
				}
				break;

			default:
				match_unreachable(THIS_FILE, 645);
				break;
			}

			data_index = data_index != NONE ? data_next_index(m_list_data, data_index) : NONE;
		}
	}
}

void c_list_widget::insert_item(c_user_interface_widget *item)
{
	match_assert(THIS_FILE, 658, item != NULL);
	add_child_widget(item);
}

void c_list_widget::remove_item(c_user_interface_widget *item)
{
	c_user_interface_widget *previous = item->get_previous();
	c_user_interface_widget *next = item->get_next();

	remove_one_child(item);
	reset_list_item_indices();

	if (item->has_focus())
	{
		if (next != NULL)
		{
			transfer_focus_to_child(next);
			send_highlighted_signal_for_item(next);
		}
		else if (previous != NULL)
		{
			transfer_focus_to_child(previous);
			send_highlighted_signal_for_item(previous);
		}
		else
		{
			c_user_interface_widget *parent = get_parent();
			match_assert(THIS_FILE, 690, parent!=NULL);
			parent->transfer_focus_to_child(this);
		}
	}
}

void c_list_widget::remove_focused_item_datum_from_data_array()
{
	long focused_index = get_focused_item_index();
	long after_count;
	long num_valid_before = get_number_of_list_items_with_valid_datums();

	match_assert(THIS_FILE, 705, m_list_data!=NULL);

	if (focused_index != NONE)
	{
		datum_delete(m_list_data, focused_index);
		reset_list_item_indices();
		after_count = get_number_of_list_items_with_valid_datums();
		if (after_count < num_valid_before)
		{
			advance_list(-1);
		}
	}
	else
	{
		console_printf("remove_focused_item_datum_from_data_array() failed: no focused data index");
	}
}

void c_list_widget::remove_all_items()
{
	while (get_children() != NULL)
	{
		remove_item(get_children());
	}
}

void c_list_widget::remove_highlight_from_all_items(e_user_interface_focus ht)
{
	match_assert(THIS_FILE, 742, ht>=0 && ht<k_number_of_highlight_types);

	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		child->set_focus(ht, false);
		child->lost_focus(ht);
	}
}

long c_list_widget::get_number_of_list_items()
{
	long count = 0;
	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		count++;
	}
	return count;
}

long c_list_widget::get_number_of_list_items_with_valid_datums()
{
	long count = 0;
	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		switch (child->get_type())
		{
		case _widget_type_list_item:
			{
				c_list_item_widget *list_item = static_cast<c_list_item_widget *>(child);
				if (list_item->get_data_index() != NONE)
				{
					count++;
				}
			}
			break;

		default:
			count++;
			break;
		}
	}
	return count;
}

c_user_interface_widget *c_list_widget::get_nth_list_item(long n)
{
	c_user_interface_widget *result = NULL;
	for (c_user_interface_widget *test = get_children(); test != NULL; test = test->get_next())
	{
		if (n-- == 0)
		{
			match_assert(THIS_FILE, 804, test->get_type()==_widget_type_list_item);
			result = test;
			break;
		}
	}
	return result;
}

void c_list_widget::advance_list(char direction)
{
	c_user_interface_widget *focused = get_focused_child();
	if (focused != NULL)
	{
		c_list_item_widget *list_item;
		long start_index = get_focused_item_index();
		bool item_moved = false;
		bool blocked = false;

		set_scroll_direction(direction);

		if (SGN(direction) >= 0)
		{
			if (focused->get_next() != NULL)
			{
				bool can_focus_next = true;
				if (focused->get_next()->get_type() == _widget_type_list_item)
				{
					list_item = static_cast<c_list_item_widget *>(focused->get_next());
					can_focus_next = list_item->contains_valid_data();
					if (!can_focus_next)
					{
						if (get_list_items_wrap())
						{
							focused = get_children();
							list_item = static_cast<c_list_item_widget *>(focused);
							can_focus_next = list_item->contains_valid_data();
							if (can_focus_next)
							{
								transfer_focus_to_child(focused);
								can_focus_next = false;
								item_moved = true;
							}
						}
						else
						{
							blocked = true;
						}
					}
				}

				if (can_focus_next)
				{
					transfer_focus_to_child(focused->get_next());
					item_moved = true;
				}
			}
			else
			{
				long focused_data_index = get_focused_item_index();
				if (focused_data_index != NONE &&
					data_next_index(m_list_data, focused_data_index) == NONE &&
					!item_moved &&
					get_list_items_wrap())
				{
					focused = get_children();
					transfer_focus_to_child(focused);
					reset_list_item_indices();
					item_moved = true;
				}
			}

			m_up_arrow_highlight_frames = 0;
			m_down_arrow_highlight_frames = k_arrow_highlight_frames;
		}
		else
		{
			if (focused->get_previous() != NULL)
			{
				bool can_focus_prev = true;
				if (focused->get_previous()->get_type() == _widget_type_list_item)
				{
					c_list_item_widget *prev_item = static_cast<c_list_item_widget *>(focused->get_previous());
					can_focus_prev = prev_item->contains_valid_data();
					if (!can_focus_prev)
					{
						blocked = true;
					}
				}

				if (can_focus_prev)
				{
					transfer_focus_to_child(focused->get_previous());
					item_moved = true;
				}
			}
			else
			{
				long focused_data_index = get_focused_item_index();
				if (focused_data_index != NONE &&
					data_previous_index(m_list_data, focused_data_index) == NONE &&
					get_list_items_wrap())
				{
					long valid_count = get_number_of_list_items_with_valid_datums();
					if (valid_count > 0)
					{
						focused = get_nth_list_item(valid_count - 1);
						transfer_focus_to_child(focused);
						long data_index = data_last_index(m_list_data);
						while (data_index != NONE && focused != NULL)
						{
							list_item = static_cast<c_list_item_widget *>(focused);
							list_item->set_data_index(data_index);
							focused = focused->get_previous();
							data_index = data_previous_index(m_list_data, data_index);
						}
						item_moved = true;
					}
				}
			}

			m_up_arrow_highlight_frames = k_arrow_highlight_frames;
			m_down_arrow_highlight_frames = 0;
		}

		if (!item_moved && !blocked)
		{
			long (*next_index_proc)(s_data_array *, long) = get_list_datums_wrap() ?
				(SGN(direction) >= 0 ? circular_data_next_index : circular_data_previous_index) :
				(SGN(direction) >= 0 ? linear_data_next_index : linear_data_previous_index);
			long new_index;
			bool hit_end = false;

			if (!get_list_datums_wrap())
			{
				switch (focused->get_type())
				{
				case _widget_type_list_item:
					{
						c_list_item_widget *item = static_cast<c_list_item_widget *>(focused);
						new_index = next_index_proc(m_list_data, item->get_data_index());
						hit_end = new_index == NONE;
					}
					break;

				default:
					match_unreachable(THIS_FILE, 979);
					break;
				}
			}

			if (!hit_end)
			{
				for (focused = get_children(); focused != NULL; focused = focused->get_next())
				{
					switch (focused->get_type())
					{
					case _widget_type_list_item:
						{
							c_list_item_widget *item = static_cast<c_list_item_widget *>(focused);
							new_index = next_index_proc(m_list_data, item->get_data_index());
							match_vwarn(THIS_FILE, 997, new_index != NONE, "list widget has more visible items than list data");
							item->set_data_index(new_index);
						}
						break;

					default:
						match_unreachable(THIS_FILE, 1005);
						break;
					}
				}
			}
		}

		send_highlighted_signal_for_item(get_focused_child());

		long new_focused_index = get_focused_item_index();
		if (new_focused_index != NONE && new_focused_index != start_index)
		{
			user_interface_play_sound(_user_interface_sound_effect_cursor);
		}
	}
}

bool c_list_widget::list_item_is_focused_item(c_user_interface_widget *item)
{
	return get_focused_child() == item;
}

bool c_list_widget::list_item_preceeds_focused_item(c_user_interface_widget *item)
{
	bool result = false;

	if (!list_item_is_focused_item(item))
	{
		c_user_interface_widget *child = get_children();
		c_user_interface_widget *focused_item = get_focused_child();
		for (; child != NULL && child != focused_item; child = child->get_next())
		{
			result = (child == item);
			if (!result)
			{
				continue;
			}
			break;
		}
	}

	return result;
}

bool c_list_widget::list_item_follows_focused_item(c_user_interface_widget *item)
{
	bool result = false;

	if (!list_item_is_focused_item(item))
	{
		c_user_interface_widget *focused = get_focused_child();
		for (c_user_interface_widget *child = focused; child != NULL && !(result = (child == item)); child = child->get_next())
		{
		}
	}

	return result;
}

long c_list_widget::get_list_item_data_index(c_user_interface_widget *item)
{
	long result = NONE;

	match_assert(THIS_FILE, 1067, item!=NULL);

	switch (item->get_type())
	{
	case _widget_type_list_item:
		{
			c_list_item_widget *list_item = static_cast<c_list_item_widget *>(item);
			result = list_item->get_data_index();
		}
		break;

	default:
		match_unreachable(THIS_FILE, 1085);
		break;
	}

	return result;
}

long c_list_widget::get_focused_item_index()
{
	c_user_interface_widget *focused_item = get_focused_child();
	long result = NONE;

	if (focused_item != NULL)
	{
		switch (focused_item->get_type())
		{
		case _widget_type_list_item:
			{
				c_list_item_widget *list_item = static_cast<c_list_item_widget *>(focused_item);
				result = list_item->get_data_index();
			}
			break;

		default:
			match_unreachable(THIS_FILE, 1115);
			break;
		}
	}

	return result;
}

void c_list_widget::set_focused_item_index(long index)
{
	c_user_interface_widget *focused_child = get_focused_child();
	long data_index;
	long (*next_index_proc)(s_data_array *, long) = get_list_datums_wrap() ? circular_data_next_index : linear_data_next_index;
	long (*prev_index_proc)(s_data_array *, long) = get_list_datums_wrap() ? circular_data_previous_index : linear_data_previous_index;

	if (focused_child != NULL)
	{
		switch (focused_child->get_type())
		{
		case _widget_type_list_item:
			{
				c_list_item_widget *list_item = static_cast<c_list_item_widget *>(focused_child);
				list_item->set_data_index(index);
			}
			break;

		default:
			match_unreachable(THIS_FILE, 1151);
			break;
		}

		c_user_interface_widget *child;

		for (child = focused_child->get_next(), data_index = next_index_proc(m_list_data, index);
			child != NULL;
			child = child->get_next(), data_index = next_index_proc(m_list_data, data_index))
		{
			switch (child->get_type())
			{
			case _widget_type_list_item:
				{
					c_list_item_widget *list_item = static_cast<c_list_item_widget *>(child);
					list_item->set_data_index(data_index);
				}
				break;

			default:
				match_unreachable(THIS_FILE, 1175);
				break;
			}
		}

		for (child = focused_child->get_previous(), data_index = prev_index_proc(m_list_data, index);
			child != NULL;
			child = child->get_previous(), data_index = prev_index_proc(m_list_data, data_index))
		{
			switch (child->get_type())
			{
			case _widget_type_list_item:
				{
					c_list_item_widget *list_item = static_cast<c_list_item_widget *>(child);
					list_item->set_data_index(data_index);
				}
				break;

			default:
				match_unreachable(THIS_FILE, 1200);
				break;
			}
		}

		if (get_list_flavor_descriptions_come_from_panes())
		{
			c_screen_widget *parent_screen = get_parent_screen();
			if (parent_screen != NULL)
			{
				long focused_index = get_focused_item_index();
				if (focused_index != NONE)
				{
					parent_screen->update_flavor_items_for_list_item_index(focused_index);
				}
			}
		}
	}
}

void c_list_widget::restore_focused_list_item_by_datum_index(long datum_index)
{
	c_user_interface_widget *focused_item = get_list_item_widget_from_item_data_index(datum_index);
	if (focused_item == NULL)
	{
		long num_visible_items = get_number_of_list_items();
		long data_count = m_list_data != NULL ? m_list_data->actual_count : 0;
		if (data_count > num_visible_items)
		{
			long current_data_index = data_next_index(m_list_data, NONE);
			long index = 0;
			for (;
				current_data_index != NONE;
				current_data_index = data_next_index(m_list_data, current_data_index), index++)
			{
				if (current_data_index == datum_index)
				{
					focused_item = get_nth_list_item(index > num_visible_items - 1 ? num_visible_items - 1 : index);
					break;
				}
			}
		}
	}

	if (focused_item != NULL)
	{
		transfer_focus_to_child(focused_item);
		set_focused_item_index(datum_index);
	}
}

void c_list_widget::restore_focused_list_item_by_absolute_index(short absolute_index)
{
	match_assert(THIS_FILE, 1268, absolute_index>=0);

	long data_index;
	for (data_index = data_next_index(m_list_data, NONE);
		data_index != NONE;
		data_index = data_next_index(m_list_data, data_index))
	{
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index) == absolute_index)
		{
			break;
		}
	}

	if (data_index != NONE)
	{
		restore_focused_list_item_by_datum_index(data_index);
	}
}

c_user_interface_widget *c_list_widget::get_list_item_widget_from_item_data_index(long data_index)
{
	c_user_interface_widget *child;
	for (child = get_children(); child != NULL; child = child->get_next())
	{
		if (get_list_item_data_index(child) == data_index)
		{
			break;
		}
	}
	return child;
}

void *c_list_widget::get_list_item_datum(long datum_index)
{
	void *result;
	result = (m_list_data != NULL && datum_index != NONE) ? (result = datum_get(m_list_data, datum_index)) : NULL;
	return result;
}

void c_list_widget::send_highlighted_signal_for_item(c_user_interface_widget *item)
{
	long data_index = NONE;

	if (item != NULL)
	{
		switch (item->get_type())
		{
		case _widget_type_list_item:
			{
				c_list_item_widget *list_item = static_cast<c_list_item_widget *>(item);
				data_index = list_item->get_data_index();
			}
			break;

		default:
			match_unreachable(THIS_FILE, 1410);
			break;
		}
	}

	if (data_index != NONE)
	{
		m_item_highlighted_signal.send(data_index);
	}
}

bool c_list_widget::list_has_more_items_up()
{
	bool result = false;
	if (get_children() != NULL && m_list_data != NULL)
	{
		long first_index;
		switch (get_children()->get_type())
		{
		case _widget_type_list_item:
			{
				c_list_item_widget *list_item = static_cast<c_list_item_widget *>(get_children());
				first_index = list_item->get_data_index();
			}
			break;

		default:
			match_unreachable(THIS_FILE, 1448);
			break;
		}

		result = first_index != NONE && data_previous_index(m_list_data, first_index) != NONE;
	}

	return result;
}

bool c_list_widget::list_has_more_items_down()
{
	bool result = false;
	if (get_children() != NULL && m_list_data != NULL)
	{
		c_user_interface_widget *last_child = get_children();
		while (last_child->get_next() != NULL)
		{
			last_child = last_child->get_next();
		}

		long last_index;
		switch (last_child->get_type())
		{
		case _widget_type_list_item:
			{
				c_list_item_widget *list_item = static_cast<c_list_item_widget *>(last_child);
				last_index = list_item->get_data_index();
			}
			break;

		default:
			match_unreachable(THIS_FILE, 1486);
			break;
		}

		result = last_index != NONE && data_next_index(m_list_data, last_index) != NONE;
	}

	return result;
}

long c_list_widget::circular_data_next_index(s_data_array *data, long index)
{
	long result;
	if (data != NULL)
	{
		result = data_next_index(data, index);
		if (result == NONE)
		{
			result = data_next_index(data, NONE);
			if (result == index)
			{
				result = NONE;
			}
		}
	}
	else
	{
		result = NONE;
	}

	return result;
}

long c_list_widget::circular_data_previous_index(s_data_array *data, long index)
{
	long result;
	if (data != NULL)
	{
		result = data_previous_index(data, index);
		if (result == NONE)
		{
			long next_index = data_next_index(data, NONE);
			while (next_index != NONE)
			{
				result = next_index;
				next_index = data_next_index(data, next_index);
			}

			if (result == index)
			{
				result = NONE;
			}
		}
	}
	else
	{
		result = NONE;
	}

	return result;
}

long c_list_widget::linear_data_next_index(s_data_array *data, long index)
{
	long result;
	if (data != NULL && index != NONE)
	{
		result = data_next_index(data, index);
	}
	else
	{
		result = NONE;
	}

	return result;
}

long c_list_widget::linear_data_previous_index(s_data_array *data, long index)
{
	long result;
	if (data != NULL && index != NONE)
	{
		result = data_previous_index(data, index);
	}
	else
	{
		result = NONE;
	}

	return result;
}

bool c_list_widget::format_text_item(c_list_item_widget *item, e_list_item_skin skin, long text_widget_index, s_format_text_item_table const *table, long table_count)
{
	bool result = false;
	if (item != NULL)
	{
		c_text_widget *text_widget = item->try_and_get_nth_text_widget(text_widget_index);
		if (text_widget != NULL)
		{
			s_list_item_datum *datum = static_cast<s_list_item_datum *>(datum_try_and_get(m_list_data, item->get_data_index()));
			if (datum != NULL)
			{
				short value = datum->value;
				for (long i = 0; i < table_count; i++)
				{
					if (table[i].value == value)
					{
						text_widget->set_string_from_string_id(table[i].text);
						result = true;
						break;
					}
				}
			}
		}
	}

	return result;
}

/* the place of an item in the list, or that of the focused one */
long c_list_widget::get_item_position(c_user_interface_widget *item)
{
	long result = NONE;

	if (item == NULL)
	{
		item = get_focused_child();
	}

	long count = get_list_item_array_count();
	for (long i = 0; i < count; i++)
	{
		if (get_nth_list_item(i) == item)
		{
			result = i;
			break;
		}
	}

	return result;
}

long c_list_widget::scroll_item_to_position(c_user_interface_widget *item, long position)
{
	if (position >= 0 && position < get_list_item_array_count())
	{
		long old_position = get_item_position(item);
		if (old_position != NONE)
		{
			long distance = position - old_position;
			bool list_items_wrap = m_list_items_wrap;
			m_list_items_wrap = false;

			long old_data_index = get_focused_item_index();
			match_assert(THIS_FILE, 1655, old_data_index!=NONE);

			if (distance < 0)
			{
				while (get_focused_child() != NULL &&
					get_focused_child()->get_next() != NULL &&
					static_cast<c_list_item_widget *>(get_focused_child()->get_next())->contains_valid_data())
				{
					advance_list(1);
				}

				do
				{
					if (!list_has_more_items_down())
					{
						break;
					}
					advance_list(1);
				} while (++distance != 0);
			}
			else if (distance > 0)
			{
				while (get_focused_child() != NULL &&
					get_focused_child()->get_previous() != NULL &&
					static_cast<c_list_item_widget *>(get_focused_child()->get_previous())->contains_valid_data())
				{
					advance_list(-1);
				}

				do
				{
					if (!list_has_more_items_up())
					{
						break;
					}
					advance_list(-1);
				} while (--distance != 0);
			}

			m_list_items_wrap = list_items_wrap;
			restore_focused_list_item_by_datum_index(old_data_index);

			return distance;
		}
	}

	return NONE;
}

bool c_list_widget::handle_mouse_button_press()
{
	bool handled = false;
	point2d coords;
	real_point2d point;

	user_interface_get_cursor_position(&coords);
	point.x = coords.x;
	point.y = coords.y;

	s_list_reference const *definition = get_list_definition();
	if (definition == NULL)
	{
		return false;
	}

	long number_of_visible_items = definition->number_of_visible_items;
	bool list_items_wrap = m_list_items_wrap;
	m_list_items_wrap = false;

	if (m_up_arrow_visible)
	{
		if (m_up_arrow_bounds.x0 > m_up_arrow_bounds.x1)
		{
			swap_values(m_up_arrow_bounds.x0, m_up_arrow_bounds.x1);
		}
		if (m_up_arrow_bounds.y0 > m_up_arrow_bounds.y1)
		{
			swap_values(m_up_arrow_bounds.y0, m_up_arrow_bounds.y1);
		}
		if (point_in_rectangle2d(&point, &m_up_arrow_bounds))
		{
			advance_page(true, number_of_visible_items);
			handled = true;
		}
	}

	if (m_down_arrow_visible)
	{
		if (m_down_arrow_bounds.x0 > m_down_arrow_bounds.x1)
		{
			swap_values(m_down_arrow_bounds.x0, m_down_arrow_bounds.x1);
		}
		if (m_down_arrow_bounds.y0 > m_down_arrow_bounds.y1)
		{
			swap_values(m_down_arrow_bounds.y0, m_down_arrow_bounds.y1);
		}
		if (point_in_rectangle2d(&point, &m_down_arrow_bounds))
		{
			advance_page(false, number_of_visible_items);
			handled = true;
		}
	}

	m_list_items_wrap = list_items_wrap;

	return handled;
}

bool c_list_widget::advance_page(bool up, long item_count)
{
	s_event_record event;
	csmemset(&event, 0, sizeof(event));

	if (item_count == NONE)
	{
		s_list_reference const *definition = get_list_definition();
		if (definition == NULL)
		{
			return false;
		}
		item_count = definition->number_of_visible_items;
	}

	long focused_index = get_focused_item_index();
	if (focused_index == NONE)
	{
		return true;
	}

	long new_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(focused_index);
	long absolute_index = new_absolute_index;
	new_absolute_index += up ? -item_count : item_count;
	new_absolute_index = PIN(new_absolute_index, 0, m_list_data->actual_count - 1);
	long distance = abs(new_absolute_index - absolute_index);

	if (!up)
	{
		m_down_arrow_highlight_frames = k_arrow_highlight_frames;
	}

	char direction = up ? -1 : 1;
	if (distance <= 0)
	{
		return true;
	}

	/* the last step is an event, so that screens see it */
	distance--;
	while (distance-- != 0)
	{
		advance_list(direction);
	}

	event.type = up ? _event_type_tab_up : _event_type_tab_down;

	return handle_event(&event);
}
