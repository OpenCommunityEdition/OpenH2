/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_table_view_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_widget_list.cpp"

/* ---------- code */

c_list_widget::c_list_widget(short controller_mask) :
	c_user_interface_widget(_widget_type_list, controller_mask),
	m_list_data(NULL),
	m_list_reference(NULL),
	m_list_items_wrap(false),
	m_item_highlighted_signal(),
	m_item_selected_signal()
{
}

void c_list_widget::initialize(void)
{
	if (m_list_reference == NULL && get_type() == _widget_type_list)
	{
		s_list_reference default_reference;
		default_reference.flags = 0;
		default_reference.skin_index = _list_item_skin_default;
		default_reference.number_of_visible_items = (short)get_number_of_visible_list_items();
		default_reference.bottom_left.x = -50;
		default_reference.bottom_left.y = 0;
		setup_from_tag_block(&default_reference, false);
		m_list_reference = NULL;
	}

	c_user_interface_widget::initialize();
	update_list_item_indices();

	if (!has_focus() && get_children() != NULL)
	{
		transfer_focus_to_child(get_children());
	}
}

void c_list_widget::setup_from_tag_block(s_list_reference *list_reference, bool remove_extra_items)
{
	c_screen_widget *parent_screen = get_parent_screen();
	c_user_interface_widget *menu_item = get_children();

	match_assert(THIS_FILE, 74, list_reference!=NULL);
	match_assert(THIS_FILE, 75, parent_screen != NULL);

	m_list_reference = list_reference;

	s_list_item_skin_definition *list_skin = user_interface_get_list_item_skin(list_reference->skin_index);
	match_vassert(THIS_FILE, 79, list_skin != NULL, "list referenced a skin that does not exist");

	point2d bottom_left = list_reference->bottom_left;
	for (long k = 0; k < list_reference->number_of_visible_items; k++)
	{
		if (menu_item == NULL)
		{
			error(_error_silent, "more visible list items specified in list skin that this list expected!");
			break;
		}

		match_assert(THIS_FILE, 90, menu_item->get_type()==_widget_type_list_item);
		c_list_item_widget *list_item = static_cast<c_list_item_widget *>(menu_item);
		rectangle2d bounds;
		list_item->setup_from_skin(&bottom_left, list_skin);
		list_item->compute_bounds(&bounds);
		bottom_left.y += bounds.y1 - bounds.y0;
		menu_item = list_item->get_next();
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
	else
	{
		match_vassert(THIS_FILE, 116, menu_item==NULL, "fewer visible list items in this list's skin than what the code expected; talk to stefan!");
	}
}

s_single_animation_reference *c_list_widget::get_list_item_animation(e_list_item_animation animation)
{
	s_list_item_skin_definition *skin_definition;

	if (m_list_reference != NULL)
	{
		skin_definition = user_interface_get_list_item_skin(m_list_reference->skin_index);
		match_vassert(THIS_FILE, 131, skin_definition != NULL, "list referenced a skin that does not exist");
	}
	else
	{
		skin_definition = user_interface_get_list_item_skin(_list_item_skin_default);
		match_vassert(THIS_FILE, 136, skin_definition != NULL, "no default list skin was available");
	}

	match_vassert(THIS_FILE, 139, animation < skin_definition->item_animations.count, "list skin is missing a required list item animation");

	s_single_animation_reference *result = &static_cast<s_single_animation_reference *>(skin_definition->item_animations.address)[animation];
	return result;
}

void c_list_widget::transfer_focus_to_child(c_user_interface_widget *child)
{
	c_user_interface_widget::transfer_focus_to_child(child);

	if (child != NULL)
	{
		long child_index = child->get_sibling_index();
		m_item_highlighted_signal.send(child_index);
	}
}

bool c_list_widget::handle_event(s_event_record *event)
{
	bool handled = false;

	switch (event->type)
	{
	case _event_type_tab_up:
		advance_list(-1);
		handled = true;
		break;

	case _event_type_tab_down:
		advance_list(1);
		handled = true;
		break;

	case _event_type_button_press:
		switch (event->component)
		{
		case _controller_component_button_a:
		case _controller_component_button_start:
			c_user_interface_widget *focused = get_focused_child();
			if (focused != NULL)
			{
				long data_index = get_list_item_data_index(focused);
				m_item_selected_signal.send(event, data_index);
			}
			else
			{
				match_assert(THIS_FILE, 195, get_children()==NULL);
			}
			handled = true;
			break;
		}
		break;
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}

void c_list_widget::received_focus(void)
{
	transfer_focus_to_child(get_children());
}

e_list_item_skin c_list_widget::get_skin(void)
{
	e_list_item_skin skin = m_list_reference != NULL ? static_cast<e_list_item_skin>(m_list_reference->skin_index) : _list_item_skin_default;
	return skin;
}

void c_list_widget::update_list_item_indices(void)
{
	if (m_list_data != NULL)
	{
		long data_index = data_next_index(m_list_data, NONE);
		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			if (data_index == NONE)
			{
				match_warn(THIS_FILE, 242, "list widget has more visible items than list data");
			}

			switch (child->get_type())
			{
			case _widget_type_list_item:
				{
					c_list_item_widget *list_item = static_cast<c_list_item_widget *>(child);
					list_item->set_data_index(data_index);
				}
				break;

			case _widget_type_table_view_list_row:
				{
					c_table_view_list_row_widget *list_row = static_cast<c_table_view_list_row_widget *>(child);
					list_row->set_data_index(data_index);
				}
				break;

			default:
				match_unreachable(THIS_FILE, 261);
				break;
			}

			data_index = data_next_index(m_list_data, data_index);
		}
	}
}

void c_list_widget::insert_item(c_user_interface_widget *item)
{
	match_assert(THIS_FILE, 274, item != NULL);
	add_child_widget(item);
}

void c_list_widget::remove_item(c_user_interface_widget *item)
{
	c_user_interface_widget *previous = item->get_previous();
	c_user_interface_widget *next = item->get_next();

	remove_one_child(item);
	update_list_item_indices();

	if (item->has_focus())
	{
		if (next != NULL)
		{
			transfer_focus_to_child(next);
		}
		else if (previous != NULL)
		{
			transfer_focus_to_child(previous);
		}
		else
		{
			c_user_interface_widget *parent = get_parent();
			match_assert(THIS_FILE, 304, parent!=NULL);
			parent->transfer_focus_to_child(this);
		}
	}
}

void c_list_widget::remove_all_items(void)
{
	while (get_children() != NULL)
	{
		remove_item(get_children());
	}
}

long c_list_widget::get_number_of_visible_list_items(void)
{
	long count = 0;
	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		count++;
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
			match_assert(THIS_FILE, 346, (test->get_type()==_widget_type_list_item) || (test->get_type()==_widget_type_table_view_list_row));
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
		bool item_moved = false;
		bool blocked = false;

		if (SGN(direction) >= 0)
		{
			if (focused->get_next() != NULL)
			{
				bool can_focus_next = true;
				if (focused->get_next()->get_type() == _widget_type_list_item)
				{
					c_list_item_widget *list_item = static_cast<c_list_item_widget *>(focused->get_next());
					can_focus_next = list_item->contains_valid_data();
					if (!can_focus_next)
					{
						blocked = true;
					}
				}

				if (can_focus_next)
				{
					transfer_focus_to_child(focused->get_next());
					item_moved = true;
				}
			}
		}
		else if (focused->get_previous() != NULL)
		{
			bool can_focus_previous = true;
			if (focused->get_previous()->get_type() == _widget_type_list_item)
			{
				c_list_item_widget *list_item = static_cast<c_list_item_widget *>(focused->get_previous());
				can_focus_previous = list_item->contains_valid_data();
				if (!can_focus_previous)
				{
					blocked = true;
				}
			}

			if (can_focus_previous)
			{
				transfer_focus_to_child(focused->get_previous());
				item_moved = true;
			}
		}

		if (!item_moved && !blocked)
		{
			long (*next_index_proc)(s_data_array *, long) = list_items_wrap() ?
				(SGN(direction) >= 0 ? circular_data_next_index : circular_data_previous_index) :
				(SGN(direction) >= 0 ? linear_data_next_index : linear_data_previous_index);
			long data_index;
			bool at_end_of_list = false;

			if (!list_items_wrap())
			{
				switch (focused->get_type())
				{
				case _widget_type_list_item:
					{
						c_list_item_widget *list_item = static_cast<c_list_item_widget *>(focused);
						data_index = next_index_proc(m_list_data, list_item->get_data_index());
						at_end_of_list = data_index == NONE;
					}
					break;

				case _widget_type_table_view_list_row:
					break;

				default:
					match_unreachable(THIS_FILE, 445);
					break;
				}
			}

			if (!at_end_of_list)
			{
				for (focused = get_children(); focused != NULL; focused = focused->get_next())
				{
					switch (focused->get_type())
					{
					case _widget_type_list_item:
						{
							c_list_item_widget *list_item = static_cast<c_list_item_widget *>(focused);
							data_index = next_index_proc(m_list_data, list_item->get_data_index());
							match_vassert(THIS_FILE, 463, data_index!=NONE, "list widget has more visible items than list data");
							list_item->set_data_index(data_index);
						}
						break;

					case _widget_type_table_view_list_row:
						break;

					default:
						match_unreachable(THIS_FILE, 469);
						break;
					}
				}
			}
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
	long result;

	match_assert(THIS_FILE, 522, item!=NULL);

	switch (item->get_type())
	{
	case _widget_type_list_item:
		{
			c_list_item_widget *list_item = static_cast<c_list_item_widget *>(item);
			result = list_item->get_data_index();
		}
		break;

	case _widget_type_table_view_list_row:
		{
			c_table_view_list_row_widget *list_row = static_cast<c_table_view_list_row_widget *>(item);
			result = list_row->get_data_index();
		}
		break;

	default:
		match_unreachable(THIS_FILE, 538);
		result = NONE;
		break;
	}

	return result;
}

long c_list_widget::get_focused_item_index(void)
{
	c_user_interface_widget *focused_item = get_focused_child();
	long result;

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

		case _widget_type_table_view_list_row:
			{
				c_table_view_list_row_widget *list_row = static_cast<c_table_view_list_row_widget *>(focused_item);
				result = list_row->get_data_index();
			}
			break;

		default:
			match_unreachable(THIS_FILE, 566);
			result = NONE;
			break;
		}
	}
	else
	{
		result = NONE;
	}

	return result;
}

void c_list_widget::set_focused_item_index(long index)
{
	c_user_interface_widget *focused_child = get_focused_child();
	long data_index;
	long (*next_index_proc)(s_data_array *, long) = list_items_wrap() ? circular_data_next_index : linear_data_next_index;
	long (*prev_index_proc)(s_data_array *, long) = list_items_wrap() ? circular_data_previous_index : linear_data_previous_index;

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

		case _widget_type_table_view_list_row:
			{
				c_table_view_list_row_widget *list_row = static_cast<c_table_view_list_row_widget *>(focused_child);
				list_row->set_data_index(index);
			}
			break;

		default:
			match_unreachable(THIS_FILE, 604);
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

			case _widget_type_table_view_list_row:
				{
					c_table_view_list_row_widget *list_row = static_cast<c_table_view_list_row_widget *>(child);
					list_row->set_data_index(data_index);
				}
				break;

			default:
				match_unreachable(THIS_FILE, 626);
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

			case _widget_type_table_view_list_row:
				{
					c_table_view_list_row_widget *list_row = static_cast<c_table_view_list_row_widget *>(child);
					list_row->set_data_index(data_index);
				}
				break;

			default:
				match_unreachable(THIS_FILE, 649);
				break;
			}
		}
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
	match_assert(THIS_FILE, 675, m_list_data!=NULL);
	match_assert(THIS_FILE, 676, datum_index!=NONE);
	return datum_get(m_list_data, datum_index);
}

long c_list_widget::circular_data_next_index(s_data_array *data, long index)
{
	match_assert(THIS_FILE, 687, data!=NULL);

	long result = data_next_index(data, index);
	if (result == NONE)
	{
		result = data_next_index(data, NONE);
		if (result == index)
		{
			result = NONE;
		}
	}

	return result;
}

long c_list_widget::circular_data_previous_index(s_data_array *data, long index)
{
	match_assert(THIS_FILE, 705, data!=NULL);

	long result = data_previous_index(data, index);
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

	return result;
}

long c_list_widget::linear_data_next_index(s_data_array *data, long index)
{
	match_assert(THIS_FILE, 729, data!=NULL);
	return index != NONE ? data_next_index(data, index) : NONE;
}

long c_list_widget::linear_data_previous_index(s_data_array *data, long index)
{
	match_assert(THIS_FILE, 737, data!=NULL);
	return index != NONE ? data_previous_index(data, index) : NONE;
}
