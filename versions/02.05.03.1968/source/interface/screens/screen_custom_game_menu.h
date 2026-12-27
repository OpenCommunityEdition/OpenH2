#ifndef __SCREEN_CUSTOM_GAME_MENU_H__
#define __SCREEN_CUSTOM_GAME_MENU_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_custom_game_profile_list_item_count = 5,
	k_maximum_displayed_custom_game_profiles = 30,
	k_displayed_custom_game_profile_name_length = 128
};

/* ---------- forward declarations */

class c_list_item_widget;

/* ---------- classes */

class c_custom_game_profile_list : public c_list_widget
{
public:
	c_custom_game_profile_list(short controller_mask);
	virtual void initialize();
	virtual void dispose();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void populate_custom_game_profile_list_contents();
	void custom_game_profile_selected(s_event_record *const &event, long const &datum_index);
	void advance_to_pregame_lobby_screen();

protected:
	c_list_item_widget *m_list_items[k_custom_game_profile_list_item_count];
	wchar_t displayed_profile_names[k_maximum_displayed_custom_game_profiles][k_displayed_custom_game_profile_name_length];
	c_slot2<c_custom_game_profile_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_custom_game_profile_select : public c_screen_widget
{
public:
	c_screen_custom_game_profile_select(e_user_interface_channel channel, e_window_index window_index);
	virtual void allocate_interactive_child_widget_objects();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

protected:
	c_custom_game_profile_list *m_list;
};

#endif // __SCREEN_CUSTOM_GAME_MENU_H__
