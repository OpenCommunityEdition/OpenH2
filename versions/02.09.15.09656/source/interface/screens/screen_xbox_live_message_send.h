#ifndef __SCREEN_XBOX_LIVE_MESSAGE_SEND_H__
#define __SCREEN_XBOX_LIVE_MESSAGE_SEND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "networking/online/online_messaging_xbox.h"

/* ---------- constants */

enum e_message_spam_type
{
	_message_spam_type_none = 0,
	_message_spam_type_friends,
	_message_spam_type_clan
};

enum e_xbox_live_message_send_item
{
	_xbox_live_message_send_item_send = 0,
	_xbox_live_message_send_item_text_attachment,
	_xbox_live_message_send_item_voice_attachment,
	k_number_of_xbox_live_message_send_items
};

/* ---------- forward declarations */

struct s_xuid;

/* ---------- classes */

class c_xbox_live_message_send_list : public c_list_widget
{
public:
	c_xbox_live_message_send_list(short controller_mask);
	virtual ~c_xbox_live_message_send_list();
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

	void item_selected(s_event_record *const &event, long const &datum_index);
	void add_text_attachment(s_event_record *const &event);
	void add_voice_attachment(s_event_record *const &event);
	void send_message(s_event_record *const &event);

	void set_message_type(e_online_message_type message_type)
	{
		m_message_type = message_type;
	}

	void set_use_gamertag(bool use_gamertag)
	{
		m_use_gamertag = use_gamertag;
	}

	e_online_message_type get_message_type()
	{
		return m_message_type;
	}

	bool get_use_gamertag()
	{
		return m_use_gamertag;
	}

	wchar_t const *get_message_text()
	{
		return m_message_text;
	}

	dword get_voice_buffer_duration_milliseconds()
	{
		return m_voice_buffer_duration_milliseconds;
	}

	long get_message_task_index()
	{
		return m_message_task_index;
	}

	void set_spam_list(s_xuid const *spam_recipient_xuids, long spam_recipient_count)
	{
		m_spam_recipient_xuids = spam_recipient_xuids;
		m_spam_recipient_count = spam_recipient_count;
	}

protected:
	void set_default_text();

private:
	c_list_item_widget m_list_items[k_number_of_xbox_live_message_send_items];
	e_online_message_type m_message_type;
	c_online_message_send *m_message;
	wchar_t m_message_text[k_maximum_text_attachment_length];
	byte m_voice_buffer[k_maximum_voice_attachment_size];
	dword m_voice_buffer_size;
	dword m_voice_buffer_duration_milliseconds;
	s_xuid const *m_spam_recipient_xuids;
	long m_spam_recipient_count;
	long m_message_task_index;
	bool m_use_gamertag;
	c_slot2<c_xbox_live_message_send_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_xbox_live_message_send : public c_screen_with_menu
{
public:
	c_screen_xbox_live_message_send(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	static c_screen_xbox_live_message_send *allocate(c_screen_widget_setup_parameters *parameters, e_online_message_type message_type, bool use_gamertag);
	static c_screen_widget *load_for_friend_request(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_clan_request(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_friend_request_by_gamertag(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_clan_request_by_gamertag(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_game_invite(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_chatter(c_screen_widget_setup_parameters *parameters);

	bool going_away()
	{
		return m_going_away;
	}

	void go_away()
	{
		m_going_away = true;
	}

	void set_send_to_entire_friends_list(s_xuid const *friend_xuids, long friend_count)
	{
		m_spam_type = _message_spam_type_friends;
		m_list.set_spam_list(friend_xuids, friend_count);
	}

	void set_send_to_entire_clan_list(s_xuid const *clan_member_xuids, long clan_member_count)
	{
		m_spam_type = _message_spam_type_clan;
		m_list.set_spam_list(clan_member_xuids, clan_member_count);
	}

protected:
	void set_message_type(e_online_message_type message_type)
	{
		m_list.set_message_type(message_type);
	}

	void set_use_gamertag(bool use_gamertag)
	{
		m_list.set_use_gamertag(use_gamertag);
	}

private:
	c_xbox_live_message_send_list m_list;
	bool m_going_away;
	e_message_spam_type m_spam_type;
};

#endif // __SCREEN_XBOX_LIVE_MESSAGE_SEND_H__
