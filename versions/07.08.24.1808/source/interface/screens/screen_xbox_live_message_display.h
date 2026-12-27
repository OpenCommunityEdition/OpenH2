#ifndef __SCREEN_XBOX_LIVE_MESSAGE_DISPLAY_H__
#define __SCREEN_XBOX_LIVE_MESSAGE_DISPLAY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/voice.h"

/* ---------- constants */

enum
{
	k_maximum_message_display_text_length = 1024
};

enum e_message_display_action
{
	_message_display_action_accept_friend_request = 0,
	_message_display_action_decline_friend_request,
	_message_display_action_decline_and_block_friend_request,
	_message_display_action_accept_clan_request,
	_message_display_action_decline_clan_request,
	_message_display_action_decline_and_block_clan_request,
	_message_display_action_accept_game_invite,
	_message_display_action_decline_game_invite,
	_message_display_action_accept_party_invite,
	_message_display_action_decline_party_invite,
	_message_display_action_skip_message,
	_message_display_action_reply_to_message,
	_message_display_action_delete_message,
	_message_display_action_send_feedback,
	k_number_of_message_display_actions
};

/* ---------- classes */

class c_xbox_live_message_display_list : public c_list_widget
{
public:
	c_xbox_live_message_display_list(short controller_mask);

	virtual ~c_xbox_live_message_display_list()
	{
		m_message_display_screen = NULL;
	}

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

	void item_selected(s_event_record *const &event, long const &datum_index);
	void set_current_message(s_message_summary const *message);
	void send_feedback(s_event_record *const &event);
	void reply_to_message(s_event_record *const &event);
	void play_voice_attachment(s_event_record *const &event);
	void accept_friend_request(s_event_record *const &event);
	void decline_friend_request(s_event_record *const &event);
	void decline_and_block_friend_request(s_event_record *const &event);
	void accept_clan_request(s_event_record *const &event);
	void decline_clan_request(s_event_record *const &event);
	void decline_and_block_clan_request(s_event_record *const &event);
	void accept_game_invite(s_event_record *const &event);
	void accept_game_invite_really(e_controller_index controller_index);
	void skip_message(s_event_record *const &event);
	void delete_message(s_event_record *const &event);
	void advance_to_next_message();

	s_message_summary const *get_current_message()
	{
		return m_current_message;
	}

protected:
	static bool confirm_block_friend_callback(e_controller_index controller_index);
	static bool confirm_block_clan_callback(e_controller_index controller_index);
	static bool confirm_quit_campaign_callback(e_controller_index controller_index);

	static c_xbox_live_message_display_list *m_message_display_screen;

private:
	c_list_item_widget m_list_items[k_number_of_message_display_actions];
	s_message_summary const *m_current_message;
	c_slot2<c_xbox_live_message_display_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_xbox_live_message_display : public c_screen_with_menu
{
public:
	c_screen_xbox_live_message_display(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void dispose();
	virtual void update();
	virtual void post_initialize();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_xbox_live_message_display::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_xbox_live_message_display *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_xbox_live_message_display.h", 137)
			c_screen_xbox_live_message_display(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		if (screen != NULL)
		{
			screen->set_allocated(true);
			user_interface_advance_to_screen(screen, parameters);
		}
		else
		{
			error(_error_silent, "c_screen_xbox_live_message_display::load failed to allocate memory for a new message");
		}
		return screen;
	}

	void update_details_task();
	void update_download_task();
	void display_next_message();
	void play_voice_attachment(e_controller_index controller_index);

	void set_selection_type(e_player_selection_type selection_type)
	{
		m_selection_type = selection_type;
	}

	void set_close_screen()
	{
		m_close_screen = true;
	}

	unsigned __int64 get_message_session_id() const
	{
		return m_message_session_id;
	}

private:
	c_xbox_live_message_display_list m_list;
	e_player_selection_type m_selection_type;
	s_message_summary m_messages[k_maximum_number_of_messages];
	long m_message_count;
	long m_current_message_index;
	long m_message_details_task;
	long m_message_data_download_task;
	wchar_t m_message_text[k_maximum_message_display_text_length];
	dword m_message_language;
	byte m_voice_data[k_maximum_voice_attachment_size];
	dword m_voice_data_size;
	bool m_has_voice_attachment;
	word m_voice_codec;
	dword m_voice_duration_milliseconds;
	unsigned __int64 m_message_session_id;
	e_voice_processing_mode m_previous_voice_processing_mode;
	bool m_close_screen;
};

#endif // __SCREEN_XBOX_LIVE_MESSAGE_DISPLAY_H__
