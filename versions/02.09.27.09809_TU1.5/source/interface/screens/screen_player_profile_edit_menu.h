#ifndef __SCREEN_PLAYER_PROFILE_EDIT_MENU_H__
#define __SCREEN_PLAYER_PROFILE_EDIT_MENU_H__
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

enum e_player_profile_edit_menu_item
{
	_player_profile_edit_menu_item_controller_settings = 0,
	_player_profile_edit_menu_item_multiplayer_settings,
	_player_profile_edit_menu_item_voice_through_tv,
	_player_profile_edit_menu_item_voice_mask,
	_player_profile_edit_menu_item_appear_offline,
	_player_profile_edit_menu_item_subtitles,
	k_number_of_player_profile_edit_menu_items
};

/* ---------- classes */

class c_player_profile_edit_list : public c_list_widget
{
public:
	c_player_profile_edit_list(short controller_mask);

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

private:
	c_list_item_widget m_list_items[k_number_of_player_profile_edit_menu_items];
	c_slot2<c_player_profile_edit_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_player_profile_edit : public c_screen_with_menu
{
public:
	c_screen_player_profile_edit(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_player_profile_edit, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_sign_in_after_edit(false)
	{
	}

	virtual bool handle_event(s_event_record *event);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_player_profile_edit::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_player_profile_edit *screen = UI_NEW("..\\..\\source\\interface\\screens\\screen_player_profile_edit_menu.h", 62)
			c_screen_player_profile_edit(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("..\\..\\source\\interface\\screens\\screen_player_profile_edit_menu.h", 63, screen != NULL);
		screen->set_allocated(true);
		screen->set_sign_in_after_edit(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_edit(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_player_profile_edit *screen = UI_NEW("..\\..\\source\\interface\\screens\\screen_player_profile_edit_menu.h", 73)
			c_screen_player_profile_edit(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("..\\..\\source\\interface\\screens\\screen_player_profile_edit_menu.h", 74, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

protected:
	void set_sign_in_after_edit(bool sign_in_after_edit)
	{
		m_sign_in_after_edit = sign_in_after_edit;
	}

private:
	c_player_profile_edit_list m_list;
	bool m_sign_in_after_edit;
};

#endif // __SCREEN_PLAYER_PROFILE_EDIT_MENU_H__
