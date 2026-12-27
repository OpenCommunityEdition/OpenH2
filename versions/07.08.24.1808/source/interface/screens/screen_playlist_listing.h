#ifndef __SCREEN_PLAYLIST_LISTING_H__
#define __SCREEN_PLAYLIST_LISTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "saved_games/playlist.h"

/* ---------- constants */

enum
{
	k_playlist_list_item_count = 16,
	k_maximum_shrunken_playlist_entries = 13
};

/* ---------- classes */

/* As much of a s_game_variant_playlist as is kept for the lists that are visible. */
struct s_shrunken_playlist
{
	long unknown0;
	wchar_t name[k_playlist_name_length];
	long number_of_entries;
	s_game_variant_playlist_entry entry[k_maximum_shrunken_playlist_entries];
};

union u_playlist_index
{
	u_playlist_index() :
		saved_game_index(NONE)
	{
	}

	long saved_game_index;
	e_network_game_hopper hopper_type;
};

class c_playlist_list : public c_list_widget
{
public:
	struct s_cached_playlist_profile
	{
		s_cached_playlist_profile() :
			index()
		{
		}

		bool xbox_live_playlist;
		u_playlist_index index;
		s_shrunken_playlist playlist;
	};

	c_playlist_list(short controller_mask);
	virtual void initialize();
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void playlist_selected(s_event_record *const &event, long const &datum_index);
	void try_setting_list_to_last_used_playlist();
	void populate_playlist_list_contents();
	void update_cached_playlists();
	s_shrunken_playlist const *get_cached_playlist(bool xbox_live_playlist, u_playlist_index index);
	s_shrunken_playlist const *get_focused_playlist();

	void set_display_xbox_live_hoppers(bool display_xbox_live_hoppers)
	{
		m_display_xbox_live_hoppers = display_xbox_live_hoppers;
	}

	void set_display_user_hoppers(bool display_user_hoppers)
	{
		m_display_user_hoppers = display_user_hoppers;
	}

	void set_editing(bool editing)
	{
		m_editing = editing;
	}

protected:
	void hopper_selected(e_controller_index controller_index, e_network_game_hopper hopper);

private:
	c_list_item_widget m_list_items[k_playlist_list_item_count];
	s_cached_playlist_profile m_displayed_playlist[k_playlist_list_item_count];
	bool m_display_xbox_live_hoppers;
	bool m_display_user_hoppers;
	bool m_editing;
	long m_editing_playlist_index;
	c_slot2<c_playlist_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_playlist_listing : public c_screen_with_menu
{
public:
	enum e_version
	{
		_version_online_play = 0,
		_version_editing,
		_version_offline_play
	};

	c_screen_playlist_listing(e_user_interface_channel channel, e_window_index window_index, short controller_mask, e_version version) :
		c_screen_with_menu(_screen_none, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_version(version)
	{
	}

	virtual void update();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		switch (m_version)
		{
		case _version_online_play:
			return &c_screen_playlist_listing::load_for_online_play;
		case _version_editing:
			return &c_screen_playlist_listing::load_for_editing;
		case _version_offline_play:
			return &c_screen_playlist_listing::load_for_offline_play;
		default:
			return NULL;
		}
	}

	static c_screen_widget *load_for_online_play(c_screen_widget_setup_parameters *parameters)
	{
		e_screen_id screen_id = (parameters->m_channel == _user_interface_channel_gameshell_dialog) ?
			_screen_playlist_listing_online_game_options :
			_screen_playlist_listing_online;
		c_screen_playlist_listing *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_playlist_listing.h", 159)
			c_screen_playlist_listing(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _version_online_play);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_playlist_listing.h", 164, screen != NULL);
		screen->set_allocated(true);
		screen->m_list.set_display_xbox_live_hoppers(true);
		screen->m_list.set_display_user_hoppers(false);
		screen->m_list.set_editing(false);
		screen->set_id(screen_id);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_editing(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_playlist_listing *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_playlist_listing.h", 177)
			c_screen_playlist_listing(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _version_editing);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_playlist_listing.h", 182, screen != NULL);
		screen->set_allocated(true);
		screen->m_list.set_display_xbox_live_hoppers(false);
		screen->m_list.set_display_user_hoppers(true);
		screen->m_list.set_editing(true);
		screen->set_id(_screen_playlist_listing_edit);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_offline_play(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_playlist_listing *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_playlist_listing.h", 195)
			c_screen_playlist_listing(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _version_offline_play);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_playlist_listing.h", 200, screen != NULL);
		screen->set_allocated(true);
		screen->m_list.set_display_xbox_live_hoppers(false);
		screen->m_list.set_display_user_hoppers(true);
		screen->m_list.set_editing(false);
		screen->set_id(_screen_playlist_listing_offline);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_playlist_list m_list;
	byte unknown2E87C[0x100];
	e_version m_version;
};

#endif // __SCREEN_PLAYLIST_LISTING_H__
