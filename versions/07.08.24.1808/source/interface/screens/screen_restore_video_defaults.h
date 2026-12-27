#ifndef __SCREEN_RESTORE_VIDEO_DEFAULTS_H__
#define __SCREEN_RESTORE_VIDEO_DEFAULTS_H__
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

enum e_restore_video_defaults_item
{
	_restore_video_defaults_use_default = 0,
	_restore_video_defaults_use_current,
	k_number_of_restore_video_defaults_items
};

/* ---------- classes */

class c_restore_video_defaults_setting_edit_list : public c_list_widget
{
public:
	c_restore_video_defaults_setting_edit_list(short controller_mask);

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

	void set_in_game(bool in_game)
	{
		m_in_game = in_game;
	}

private:
	c_list_item_widget m_list_items[k_number_of_restore_video_defaults_items];
	bool m_in_game;
	c_slot2<c_restore_video_defaults_setting_edit_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_restore_video_defaults_setting_menu : public c_screen_with_menu
{
public:
	c_screen_restore_video_defaults_setting_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_restore_video_defaults_setting_menu, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_restore_video_defaults_setting_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_restore_video_defaults.h", 57)
			c_screen_restore_video_defaults_setting_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_restore_video_defaults.h", 58, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_restore_video_defaults_setting_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_restore_video_defaults.h", 67)
			c_screen_restore_video_defaults_setting_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_restore_video_defaults.h", 68, screen != NULL);
		screen->set_allocated(true);
		screen->set_in_game(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	void set_in_game(bool in_game)
	{
		m_list.set_in_game(in_game);
	}

private:
	c_restore_video_defaults_setting_edit_list m_list;
};

#endif // __SCREEN_RESTORE_VIDEO_DEFAULTS_H__
