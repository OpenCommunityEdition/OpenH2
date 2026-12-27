#ifndef __SCREEN_ONLINE_Y_MENU_RECENT_PLAYERS_LIST_H__
#define __SCREEN_ONLINE_Y_MENU_RECENT_PLAYERS_LIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"

/* ---------- constants */

enum
{
	k_recent_players_list_item_count = 8
};

/* ---------- forward declarations */

struct s_message_summary;
struct s_xuid;

/* ---------- classes */

class c_recent_players_list : public c_list_widget
{
public:
	c_recent_players_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_recent_players_list_item_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void player_selected(s_event_record * const &event_record, long const &datum_index);
	s_message_summary const *get_message_summaries(long *count);

	void set_controller_index(e_controller_index controller_index)
	{
		m_controller_index = controller_index;
		m_controller_mask = FLAG(controller_index);
	}

protected:
	dword get_user_presence_flags_from_friends_data(s_xuid *player_xuid);

private:
	e_controller_index m_controller_index;
	c_list_item_widget m_list_items[k_recent_players_list_item_count];
	c_slot2<c_recent_players_list, s_event_record *, long> m_player_selected_slot;
};

#endif // __SCREEN_ONLINE_Y_MENU_RECENT_PLAYERS_LIST_H__
