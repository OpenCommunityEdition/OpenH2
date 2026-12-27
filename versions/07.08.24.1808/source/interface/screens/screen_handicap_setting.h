#ifndef __SCREEN_HANDICAP_SETTING_H__
#define __SCREEN_HANDICAP_SETTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

#define SCREEN_HANDICAP_SETTING_H "e:\\h2v\\main\\source\\interface\\screens\\screen_handicap_setting.h"

/* ---------- classes */

class c_handicap_setting_edit_list : public c_list_widget
{
public:
	c_handicap_setting_edit_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_user_interface_controller_handicap_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record * const &event, long const &datum_index);

private:
	c_list_item_widget m_list_items[k_user_interface_controller_handicap_count];
	c_slot2<c_handicap_setting_edit_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_handicap_setting_menu : public c_screen_with_menu
{
public:
	c_screen_handicap_setting_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_handicap_setting_menu, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual void post_initialize()
	{
		e_controller_index controller = get_first_responding_controller();
		user_interface_controller_handicap handicap = _user_interface_controller_handicap_none;

		if (controller != k_no_controller)
		{
			handicap = user_interface_controller_get_handicap(controller);
		}

		m_list.restore_focused_list_item_by_absolute_index(static_cast<short>(handicap));

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_widget *screen = UI_NEW(SCREEN_HANDICAP_SETTING_H, 60) c_screen_handicap_setting_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_HANDICAP_SETTING_H, 61, screen != NULL);

		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

private:
	c_handicap_setting_edit_list m_list;
};

#endif // __SCREEN_HANDICAP_SETTING_H__
