#ifndef __SCREEN_DELEGATE_SQUAD_LEADER_H__
#define __SCREEN_DELEGATE_SQUAD_LEADER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_squad_leader_player_list_item_count = 4
};

/* ---------- classes */

class c_squad_leader_player_list : public c_list_widget
{
public:
	c_squad_leader_player_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void populate_player_list_contents();
	void player_selected(s_event_record *const &event, long const &datum_index);

	void set_join_target_online_friend_squad_upon_delegation(bool join_target_online_friend_squad_upon_delegation)
	{
		m_join_target_online_friend_squad_upon_delegation = join_target_online_friend_squad_upon_delegation;
	}

private:
	c_list_item_widget m_list_items[k_squad_leader_player_list_item_count];
	bool m_join_target_online_friend_squad_upon_delegation;
	c_slot2<c_squad_leader_player_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_squad_leader_player_select : public c_screen_widget
{
public:
	c_screen_squad_leader_player_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	void set_join_target_online_friend_squad_upon_delegation(bool join_target_online_friend_squad_upon_delegation)
	{
		m_player_list.set_join_target_online_friend_squad_upon_delegation(join_target_online_friend_squad_upon_delegation);
	}

private:
	c_squad_leader_player_list m_player_list;
};

#endif // __SCREEN_DELEGATE_SQUAD_LEADER_H__
