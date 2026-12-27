#ifndef __USER_INTERFACE_WIDGET_LIST_H__
#define __USER_INTERFACE_WIDGET_LIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_widget.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- constants */

enum e_list_reference_flags
{
	_list_reference_items_wrap_bit = 0,
	_list_reference_can_receive_mouse_focus_bit
};

/* the skins are the list item skins of the interface globals tag; the code itself uses only the first one */
enum e_list_item_skin
{
	_list_item_skin_default = 0
};

enum e_list_item_animation
{
	_list_item_animation_received_focus = 0,
	_list_item_animation_lost_focus,
	_list_item_animation_unfocused,
	_list_item_animation_mouse_focus,
	_list_item_animation_lost_mouse_focus,
	_list_item_animation_mouse_to_controller_focus,
	_list_item_animation_controller_to_mouse_focus
};

/* ---------- forward declarations */

enum string_id;
class c_list_item_widget;
struct s_single_animation_reference;

/* ---------- types */

struct s_list_reference
{
	unsigned long flags;
	short skin_index;
	short number_of_visible_items;
	point2d bottom_left;
	short animation_index;
	short intro_animation_delay_milliseconds;
	tag_block unused;              /* s_text_value_pair_reference_UNUSED */
};

/* What c_list_widget::format_text_item needs the items of a list to begin with. */
struct s_list_item_datum : s_datum_header
{
	short value;
};

struct s_format_text_item_table
{
	short value;
	string_id text;
};

class c_list_widget : public c_user_interface_widget
{
public:
	c_list_widget(short controller_mask);
	virtual void initialize();
	virtual void dispose();
	virtual void update();
	virtual void render(rectangle2d const *window_bounds);
	virtual long get_intro_animation_delay_milliseconds()
	{
		return m_intro_animation_delay_milliseconds;
	}

	virtual bool handle_event(s_event_record *event);
	virtual void received_focus(e_user_interface_focus focus);
	virtual c_user_interface_text *get_text()
	{
		return NULL;
	}

	virtual void pre_initialize();
	virtual c_list_item_widget *get_list_item_array() = 0;
	virtual long get_list_item_array_count() = 0;
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin) = 0;
	virtual bool list_item_is_focused_item(c_user_interface_widget *item);

	static long circular_data_next_index(s_data_array *data, long index);
	static long circular_data_previous_index(s_data_array *data, long index);
	static long linear_data_next_index(s_data_array *data, long index);
	static long linear_data_previous_index(s_data_array *data, long index);

	void advance_list(char direction);
	bool advance_page(bool up, long item_count);
	bool format_text_item(c_list_item_widget *item, e_list_item_skin skin, long text_widget_index, s_format_text_item_table const *table, long table_count);
	long get_focused_item_index();
	long get_item_position(c_user_interface_widget *item);
	s_list_reference const *get_list_definition();
	s_single_animation_reference *get_list_item_animation(e_list_item_animation animation);
	long get_list_item_data_index(c_user_interface_widget *item);
	void *get_list_item_datum(long datum_index);
	c_user_interface_widget *get_list_item_widget_from_item_data_index(long data_index);
	c_user_interface_widget *get_nth_list_item(long n);
	long get_number_of_list_items();
	long get_number_of_list_items_with_valid_datums();
	e_list_item_skin get_skin();
	void insert_item(c_user_interface_widget *item);
	bool handle_mouse_button_press();
	bool list_has_more_items_down();
	bool list_has_more_items_up();
	bool list_item_follows_focused_item(c_user_interface_widget *item);
	bool list_item_preceeds_focused_item(c_user_interface_widget *item);
	void remove_all_items();
	void remove_highlight_from_all_items(e_user_interface_focus ht);
	void remove_focused_item_datum_from_data_array();
	void remove_item(c_user_interface_widget *item);
	void reset_list_item_indices();
	long scroll_item_to_position(c_user_interface_widget *item, long position);
	void restore_focused_list_item_by_absolute_index(short absolute_index);
	void restore_focused_list_item_by_datum_index(long datum_index);
	void send_highlighted_signal_for_item(c_user_interface_widget *item);
	void set_focused_item_index(long index);
	void setup_from_tag_block(bool remove_extra_items);

	s_data_array *get_list_data()
	{
		return m_list_data;
	}

	bool get_list_can_receive_mouse_focus()
	{
		return m_list_can_receive_mouse_focus;
	}

	bool get_list_datums_wrap()
	{
		return m_list_datums_wrap;
	}

	bool get_list_flavor_descriptions_come_from_panes()
	{
		return m_list_flavor_descriptions_come_from_panes;
	}

	bool get_list_items_wrap()
	{
		return m_list_items_wrap;
	}

	/* the direction that advance_list was called with last */
	short get_scroll_direction()
	{
		return m_scroll_direction;
	}

	bool get_select_items_on_focus()
	{
		return m_select_items_on_focus;
	}

	void set_select_items_on_focus(bool select_items_on_focus)
	{
		m_select_items_on_focus = select_items_on_focus;
	}

	void set_list_flavor_descriptions_come_from_panes(bool list_flavor_descriptions_come_from_panes)
	{
		m_list_flavor_descriptions_come_from_panes = list_flavor_descriptions_come_from_panes;
	}

	void set_scroll_direction(short scroll_direction)
	{
		m_scroll_direction = scroll_direction;
	}

protected:
	s_data_array *m_list_data;
	short m_up_arrow_highlight_frames;
	short m_down_arrow_highlight_frames;
	long m_intro_animation_delay_milliseconds;
	short m_scroll_direction;
	real_rectangle2d m_up_arrow_bounds;
	real_rectangle2d m_down_arrow_bounds;
	bool m_up_arrow_visible;
	bool m_down_arrow_visible;
	bool m_select_items_on_focus;
	bool m_list_items_wrap;
	bool m_list_can_receive_mouse_focus;
	bool m_list_datums_wrap;
	bool m_list_flavor_descriptions_come_from_panes;
	bool m_owns_list_data;

public:
	c_signal1<long> m_item_highlighted_signal;
	c_signal2<s_event_record *, long> m_item_selected_signal;
};

#endif // __USER_INTERFACE_WIDGET_LIST_H__
