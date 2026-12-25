#ifndef __SCREEN_ONLINE_Y_MENU_FRIENDS_LIST_H__
#define __SCREEN_ONLINE_Y_MENU_FRIENDS_LIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "networking/online/online.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

enum
{
	k_friends_list_item_count = 8,
	k_maximum_spam_recipients = 100
};

/* ---------- forward declarations */

struct s_message_summary;
struct s_online_menu_friend_datum;

/* ---------- classes */

class c_base_online_list : public c_list_widget
{
public:
	c_base_online_list(short controller_mask);
	virtual ~c_base_online_list();
	virtual s_message_summary const *get_message_summaries(long *count) = 0;

	void format_player_entry(bool is_friends_list, bool is_placeholder, c_list_item_widget *item, s_online_menu_friend_datum *datum);

protected:
	e_controller_index m_controller_index;
	wchar_t m_gamertag_buffer[XONLINE_GAMERTAG_SIZE];
};

class c_friends_list : public c_base_online_list
{
public:
	c_friends_list(short controller_mask);
	virtual void initialize();
	virtual void update();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_friends_list_item_count;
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
	c_list_item_widget m_list_items[k_friends_list_item_count];
	long m_last_friend_count;
	s_xuid m_spam_recipients[k_maximum_spam_recipients];
	c_slot2<c_friends_list, s_event_record *, long> m_player_selected_slot;
};

#endif // __SCREEN_ONLINE_Y_MENU_FRIENDS_LIST_H__
