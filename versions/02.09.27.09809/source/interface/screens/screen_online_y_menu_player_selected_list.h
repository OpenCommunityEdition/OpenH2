#ifndef __SCREEN_ONLINE_Y_MENU_PLAYER_SELECTED_LIST_H__
#define __SCREEN_ONLINE_Y_MENU_PLAYER_SELECTED_LIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"
#include "networking/network_game_definitions.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

enum
{
	k_player_selected_list_item_count = 6
};

/* ---------- forward declarations */

enum e_player_selection_type;
struct s_halo_state_data;

/* ---------- classes */

class c_online_menu_player_selected_list : public c_list_widget
{
public:
	c_online_menu_player_selected_list(short controller_mask);
	virtual void initialize();
	virtual void update();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_player_selected_list_item_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void populate_list();
	void option_selected(s_event_record * const &event_record, long const &datum_index);
	void send_message(s_event_record * const &event_record, bool *close_screen);
	void accept_friend_request(s_event_record * const &event_record, bool *close_screen);
	void decline_friend_request(s_event_record * const &event_record, bool *close_screen);
	void view_message(s_event_record * const &event_record, bool *close_screen);
	static bool confirm_quit_campaign_callback(e_controller_index controller_index);
	void join_squad(s_event_record * const &event_record, bool *close_screen);
	void transfer_squad_leadership(s_event_record * const &event_record, bool *close_screen);
	void send_feedback(s_event_record * const &event_record, bool *close_screen);
	void send_game_invite(s_event_record * const &event_record, bool *close_screen);
	void cancel_game_invite(s_event_record * const &event_record, bool *close_screen);
	void send_friend_request(s_event_record * const &event_record, bool *close_screen);
	void cancel_friend_request(s_event_record * const &event_record, bool *close_screen);
	void end_friendship(s_event_record * const &event_record, bool *close_screen);
	void send_clan_request(s_event_record * const &event_record, bool *close_screen);
	void boot_from_clan(s_event_record * const &event_record, bool *close_screen);
	void cancel_clan_request(s_event_record * const &event_record, bool *close_screen);
	void set_mute(s_event_record * const &event_record, bool *close_screen);
	void unset_mute(s_event_record * const &event_record, bool *close_screen);
	void change_clan_privileges(s_event_record * const &event_record, bool *close_screen);
	void boot_from_squad(s_event_record * const &event_record, bool *close_screen);

	e_player_selection_type get_selection_type() const
	{
		return m_selection_type;
	}

	void set_selection_type(e_player_selection_type selection_type)
	{
		m_selection_type = selection_type;
	}

private:
	c_list_item_widget m_list_items[k_player_selected_list_item_count];
	c_slot2<c_online_menu_player_selected_list, s_event_record *, long> m_option_selected_slot;
	e_player_selection_type m_selection_type;
	bool m_list_populated;
};

class c_screen_online_player_selected_dialog : public c_screen_with_menu
{
public:
	c_screen_online_player_selected_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_online_player_selected_dialog();
	virtual void update();
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	static c_screen_widget *view_message_internal(long controller_mask, e_player_selection_type selection_type);
	static c_screen_widget *load_display_message_or_player_selected(c_screen_widget_setup_parameters *parameters, e_player_selection_type selection_type);
	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_friend(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_clanmate(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_player(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_pcr(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_internal(c_screen_widget_setup_parameters *parameters, e_player_selection_type selection_type);
	static c_screen_widget *load_display_message_or_player_selected_friend(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_display_message_or_player_selected_clanmate(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_display_message_or_player_selected_player(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_display_message_or_player_selected_pcr(c_screen_widget_setup_parameters *parameters);

	e_player_selection_type get_selection_type() const
	{
		return m_selection_type;
	}

	void set_selection_type(e_player_selection_type selection_type)
	{
		m_selection_type = selection_type;
		m_list.set_selection_type(selection_type);
	}

protected:
	void update_presence_state();
	void format_status_text_for_online_user(_XONLINE_FRIEND const *online_friend);
	void format_status_text_for_online_mgs(_XONLINE_FRIEND const *online_friend, s_halo_state_data const *friend_state_data);
	void format_status_text_for_online_halo(_XONLINE_FRIEND const *online_friend, s_halo_state_data const *friend_state_data);
	bool get_time_string(c_static_wchar_string<256> *status_string, s_halo_state_data const *friend_state_data);
	void format_status_text_for_offline_user();

private:
	c_online_menu_player_selected_list m_list;
	long m_find_friend_session_task;
	long m_query_session_qos_index;
	s_network_squad_status_data m_squad_status_data;
	long m_player_scroll_offset;
	unsigned long m_last_scroll_time;
	unsigned long m_last_qos_time;
	bool m_squad_status_valid;
	bool m_player_online;
	bool m_player_is_friend_or_clanmate;
	bool m_player_is_in_session;
	e_player_selection_type m_selection_type;
};

#endif // __SCREEN_ONLINE_Y_MENU_PLAYER_SELECTED_LIST_H__
