#ifndef __SCREEN_MAIN_MENU_H__
#define __SCREEN_MAIN_MENU_H__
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

#define SCREEN_MAIN_MENU_H "..\\..\\source\\interface\\screens\\screen_main_menu.h"

enum e_main_menu_item
{
	_main_menu_item_campaign = 0,
	_main_menu_item_xbox_live,
	_main_menu_item_splitscreen,
	_main_menu_item_system_link,
	_main_menu_item_settings,
	k_number_of_main_menu_items
};

/* ---------- classes */

class c_main_menu_list : public c_list_widget
{
public:
	c_main_menu_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_main_menu_items;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record * const &event, long const &datum_index);
	void campaign(s_event_record * const &event);
	void xbox_live(s_event_record * const &event);
	void splitscreen(s_event_record * const &event);
	void system_link(s_event_record * const &event);
	void settings(s_event_record * const &event);

private:
	c_list_item_widget m_list_items[k_number_of_main_menu_items];
	c_slot2<c_main_menu_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_main_menu : public c_screen_with_menu
{
public:
	c_screen_main_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_main_menu, channel, window_index, controller_mask, &m_main_menu_list),
		m_main_menu_list(controller_mask),
		m_controller_that_desires_to_play_live(k_no_controller)
	{
	}

	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void post_initialize();
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_main_menu *screen = UI_NEW(SCREEN_MAIN_MENU_H, 70) c_screen_main_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_MAIN_MENU_H, 71, screen != NULL);

		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

	bool handle_automation_event(s_event_record *event);

	void set_controller_that_desires_to_play_live(e_controller_index controller)
	{
		m_controller_that_desires_to_play_live = controller;
	}

private:
	c_main_menu_list m_main_menu_list;
	e_controller_index m_controller_that_desires_to_play_live;
};

#endif // __SCREEN_MAIN_MENU_H__
