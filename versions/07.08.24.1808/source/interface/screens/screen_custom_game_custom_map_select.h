#ifndef __SCREEN_CUSTOM_GAME_CUSTOM_MAP_SELECT_H__
#define __SCREEN_CUSTOM_GAME_CUSTOM_MAP_SELECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"

/* ---------- constants */

enum
{
	k_custom_game_custom_map_list_item_count = 14,
	k_maximum_custom_maps_in_list = 50
};

/* ---------- classes */

/* The maps that the user has copied to the maps folder. The other list, that of the maps of the game, is in screen_custom_game_map_select.h. */
class c_custom_game_custom_map_list : public c_list_widget
{
public:
	c_custom_game_custom_map_list(short controller_mask);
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
	virtual void custom_map_selected(s_event_record *const &event, long const &datum_index);

	void try_setting_list_to_last_used_map();

	void set_editing_playlist(bool editing_playlist)
	{
		m_editing_playlist = editing_playlist;
	}

	void set_for_player_search(bool for_player_search)
	{
		m_for_player_search = for_player_search;
	}

private:
	c_list_item_widget m_list_items[k_custom_game_custom_map_list_item_count];
	bool m_editing_playlist;
	c_slot2<c_custom_game_custom_map_list, s_event_record *, long> m_item_selected_slot;
	bool m_for_player_search; /* the map goes into the search of the player profile */
};

#endif // __SCREEN_CUSTOM_GAME_CUSTOM_MAP_SELECT_H__
