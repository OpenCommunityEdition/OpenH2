#ifndef __SCREEN_SELECTED_SAVED_GAME_FILE_ACTIONS_H__
#define __SCREEN_SELECTED_SAVED_GAME_FILE_ACTIONS_H__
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

enum e_saved_game_file_action
{
	_saved_game_file_action_edit = 0,
	_saved_game_file_action_rename,
	_saved_game_file_action_delete,
	k_number_of_saved_game_file_actions
};

/* ---------- classes */

class c_saved_game_file_actions_list : public c_list_widget
{
public:
	c_saved_game_file_actions_list(short controller_mask);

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
	void edit_player_profile(e_controller_index controller_index);
	void rename_player_profile(e_controller_index controller_index);
	void delete_player_profile(e_controller_index controller_index);
	void edit_variant(e_controller_index controller_index);
	void rename_variant(e_controller_index controller_index);
	void delete_variant(e_controller_index controller_index);
	void edit_playlist(e_controller_index controller_index);
	void rename_playlist(e_controller_index controller_index);
	void delete_playlist(e_controller_index controller_index);

	void set_saved_game_file_type(long saved_game_file_type)
	{
		m_saved_game_file_type = saved_game_file_type;
	}

private:
	long m_saved_game_file_type;
	c_list_item_widget m_list_items[k_number_of_saved_game_file_actions];
	c_slot2<c_saved_game_file_actions_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_saved_game_file_actions : public c_screen_with_menu
{
public:
	c_screen_saved_game_file_actions(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual bool handle_event(s_event_record *event);
	virtual void post_initialize();
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	static c_screen_widget *load_for_player_profile(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_multiplayer_variant(c_screen_widget_setup_parameters *parameters);

	void set_saved_game_file_type(long saved_game_file_type)
	{
		m_saved_game_file_type = saved_game_file_type;
		m_list.set_saved_game_file_type(saved_game_file_type);
	}

private:
	long m_saved_game_file_type;
	c_saved_game_file_actions_list m_list;
};

#endif // __SCREEN_SELECTED_SAVED_GAME_FILE_ACTIONS_H__
