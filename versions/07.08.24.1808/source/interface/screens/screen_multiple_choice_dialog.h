#ifndef __SCREEN_MULTIPLE_CHOICE_DIALOG_H__
#define __SCREEN_MULTIPLE_CHOICE_DIALOG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

enum
{
	k_multiple_choice_list_item_count = 4
};

/* ---------- types */

/* returns whether the dialog goes away */
typedef bool (*t_multiple_choice_item_selected_callback)(e_controller_index controller_index, short item_index);

/* ---------- classes */

class c_multiple_choice_list : public c_list_widget
{
public:
	c_multiple_choice_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		long count;
		if (m_list_data != NULL)
		{
			count = MIN(m_list_data->actual_count, NUMBEROF(m_list_items));
		}
		else
		{
			count = NUMBEROF(m_list_items);
		}
		return count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record *const &event, long const &datum_index);
	void set_multiple_choice_item_count_and_labels(long count, string_id *const labels);

	void set_item_selected_callback(t_multiple_choice_item_selected_callback item_selected_callback)
	{
		m_item_selected_callback = item_selected_callback;
	}

private:
	c_list_item_widget m_list_items[k_multiple_choice_list_item_count];
	t_multiple_choice_item_selected_callback m_item_selected_callback;
	c_slot2<c_multiple_choice_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_multiple_choice_dialog : public c_screen_with_menu
{
public:
	c_screen_multiple_choice_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_multiple_choice_dialog, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_message(_string_id_empty_string)
	{
	}

	virtual void post_initialize()
	{
		short const message_widget_index = 2;
		c_text_widget *text = try_and_get_nth_text_widget(message_widget_index);

		if (text != NULL)
		{
			text->set_string_from_string_id(m_message);
		}

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_multiple_choice_dialog::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_multiple_choice_dialog *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_multiple_choice_dialog.h", 78)
			c_screen_multiple_choice_dialog(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_multiple_choice_dialog.h", 79, screen!=NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	void set_message(string_id message)
	{
		m_message = message;
	}

	void set_item_selected_callback(t_multiple_choice_item_selected_callback item_selected_callback)
	{
		m_list.set_item_selected_callback(item_selected_callback);
	}

	void set_multiple_choice_item_count_and_labels(long count, string_id *const labels)
	{
		m_list.set_multiple_choice_item_count_and_labels(count, labels);
	}

private:
	c_multiple_choice_list m_list;
	string_id m_message;
};

/* ---------- prototypes */

void display_multiple_choice_dialog(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask,
	t_multiple_choice_item_selected_callback item_selected_callback,
	string_id message,
	long item_count,
	string_id item_labels[]);

#endif // __SCREEN_MULTIPLE_CHOICE_DIALOG_H__
