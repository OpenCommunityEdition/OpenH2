#ifndef __SCREEN_MULTIPLAYER_VIDEO_SETTINGS_MENU_H__
#define __SCREEN_MULTIPLAYER_VIDEO_SETTINGS_MENU_H__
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

enum e_multiplayer_video_settings_menu_item
{
	_multiplayer_video_settings_menu_item_display_mode = 0,
	_multiplayer_video_settings_menu_item_resolution,
	_multiplayer_video_settings_menu_item_brightness_level,
	_multiplayer_video_settings_menu_item_gamma,
	_multiplayer_video_settings_menu_item_anti_aliasing,
	_multiplayer_video_settings_menu_item_safe_area,
	_multiplayer_video_settings_menu_item_restore_defaults,
	k_number_of_multiplayer_video_settings_menu_items
};

/* Less than there are settings: the list scrolls. */
enum
{
	k_multiplayer_video_settings_list_item_count = 5
};

/* ---------- classes */

class c_multiplayer_video_settings_list : public c_list_widget
{
public:
	c_multiplayer_video_settings_list(short controller_mask);
	virtual ~c_multiplayer_video_settings_list();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record *const &event, long const &datum_index);

private:
	c_list_item_widget m_list_items[k_multiplayer_video_settings_list_item_count];
	c_slot2<c_multiplayer_video_settings_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_multiplayer_video_settings : public c_screen_with_menu
{
public:
	c_screen_multiplayer_video_settings(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_multiplayer_video_settings, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual bool handle_event(s_event_record *event);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_multiplayer_video_settings::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_multiplayer_video_settings *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_multiplayer_video_settings_menu.h", 56)
			c_screen_multiplayer_video_settings(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_multiplayer_video_settings_menu.h", 57, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_multiplayer_video_settings_list m_list;
};

#endif // __SCREEN_MULTIPLAYER_VIDEO_SETTINGS_MENU_H__
