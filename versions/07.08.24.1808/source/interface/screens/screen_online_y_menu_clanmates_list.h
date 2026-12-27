#ifndef __SCREEN_ONLINE_Y_MENU_CLANMATES_LIST_H__
#define __SCREEN_ONLINE_Y_MENU_CLANMATES_LIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_online_y_menu_friends_list.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "networking/online/online.h"

/* ---------- constants */

enum
{
	k_clanmates_list_item_count = 8
};

/* ---------- classes */

class c_clanmates_list : public c_base_online_list
{
public:
	c_clanmates_list(short controller_mask);
	virtual void initialize();
	virtual void update();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_clanmates_list_item_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);
	virtual s_message_summary const *get_message_summaries(long *count);

	void player_selected(s_event_record * const &event_record, long const &datum_index);

	wchar_t *get_gamertag_buffer()
	{
		return m_gamertag_buffer;
	}

	s_xuid *get_spam_recipients()
	{
		return m_spam_recipients;
	}

	void set_controller_index(e_controller_index controller_index)
	{
		m_controller_index = controller_index;
		m_controller_mask = FLAG(controller_index);
	}

private:
	c_list_item_widget m_list_items[k_clanmates_list_item_count];
	long m_last_clan_member_count;
	s_xuid m_spam_recipients[k_maximum_spam_recipients];
	c_slot2<c_clanmates_list, s_event_record *, long> m_player_selected_slot;
};

#endif // __SCREEN_ONLINE_Y_MENU_CLANMATES_LIST_H__
