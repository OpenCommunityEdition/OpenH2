#ifndef __SCREEN_CUSTOM_GAME_MENU_H__
#define __SCREEN_CUSTOM_GAME_MENU_H__
#pragma once

/* ---------- headers */

#include "interface/signal_slot.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"
#include "saved_games/saved_game_files.h"

/* ---------- constants */

enum
{
	k_custom_game_profile_list_item_count = 15,
	k_maximum_custom_game_profiles = 4197
};

/* ---------- classes */

class c_custom_game_profile_list : public c_list_widget
{
public:
	struct s_displayed_profile
	{
		long datum_index;
	};

	c_custom_game_profile_list(short controller_mask);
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
	virtual void update();

	void try_setting_list_to_last_used_variant();
	void populate_custom_game_profile_list_contents();
	void reset_custom_game_profile_list_contents();
	void custom_game_profile_selected(s_event_record *const &event, long const &datum_index);

	void set_saved_game_file_type(e_saved_game_file_type saved_game_file_type)
	{
		m_saved_game_file_type = saved_game_file_type;
	}

	void set_editing(bool editing)
	{
		m_editing = editing;
	}

	void set_editing_playlist(bool editing_playlist)
	{
		m_editing_playlist = editing_playlist;
	}

	void set_for_player_search(bool for_player_search)
	{
		m_for_player_search = for_player_search;
	}

private:
	void reset_game_list_internal();

protected:
	c_list_item_widget m_list_items[k_custom_game_profile_list_item_count];
	c_static_array<s_displayed_profile, k_maximum_custom_game_profiles> m_displayed_profiles;
	e_saved_game_file_type m_saved_game_file_type;
	long m_unknown49A0;
	long m_last_edit_variant_index;
	bool m_editing;
	bool m_editing_playlist;
	bool m_for_player_search; /* the variant goes into the search of the player profile */
	bool m_refresh_list;
	c_slot2<c_custom_game_profile_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_custom_game_profile_select : public c_screen_with_menu
{
public:
	c_screen_custom_game_profile_select(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual void pre_initialize()
	{
		m_list.set_saved_game_file_type(m_saved_game_file_type);
		m_list.set_editing(m_editing);
		m_list.set_editing_playlist(m_editing_playlist);
		c_screen_widget::pre_initialize();
	}

	virtual void update();
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	void set_saved_game_file_type(e_saved_game_file_type saved_game_file_type)
	{
		m_saved_game_file_type = saved_game_file_type;
	}

	void set_editing(bool editing)
	{
		m_editing = editing;
	}

	void set_editing_playlist(bool editing_playlist)
	{
		m_editing_playlist = editing_playlist;
	}

	void set_for_player_search(bool for_player_search)
	{
		m_list.set_for_player_search(for_player_search);
	}

	static c_screen_widget *load_for_editing_slayer(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_play_slayer(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_playlist_slayer(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_koth(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_play_koth(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_playlist_koth(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_oddball(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_play_oddball(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_playlist_oddball(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_juggernaut(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_play_juggernaut(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_playlist_juggernaut(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_ctf(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_play_ctf(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_playlist_ctf(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_assault(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_play_assault(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_playlist_assault(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_territories(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_play_territories(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_editing_playlist_territories(c_screen_widget_setup_parameters *parameters);

protected:
	void update_variant_description_text();

private:
	c_custom_game_profile_list m_list;
	e_saved_game_file_type m_saved_game_file_type;
	bool m_editing;
	bool m_editing_playlist;
};

#endif // __SCREEN_CUSTOM_GAME_MENU_H__
