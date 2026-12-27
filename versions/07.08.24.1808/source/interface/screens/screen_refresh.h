#ifndef __SCREEN_REFRESH_H__
#define __SCREEN_REFRESH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_maximum_visible_refresh_rates = 4
};

/* ---------- classes */

class c_refresh_edit_list : public c_list_widget
{
public:
	c_refresh_edit_list(short controller_mask, long resolution);
	virtual void initialize();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record *const &event, long const &datum_index);
	void get_refresh_rate_string(long refresh_rate_index, wchar_t *string, unsigned long string_count);

private:
	c_list_item_widget m_list_items[k_maximum_visible_refresh_rates];
	bool m_in_game;
	c_slot2<c_refresh_edit_list, s_event_record *, long> m_item_selected_slot;
	long m_resolution;
};

class c_screen_refresh_menu : public c_screen_with_menu
{
public:
	c_screen_refresh_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask, long resolution) :
		c_screen_with_menu(_screen_refresh_menu, channel, window_index, controller_mask, &m_edit_list),
		m_edit_list(controller_mask, resolution)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_refresh_menu::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_refresh_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_refresh.h", 58)
			c_screen_refresh_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, parameters->m_unknownC);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_refresh.h", 59, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_refresh_edit_list m_edit_list;
};

#endif // __SCREEN_REFRESH_H__
