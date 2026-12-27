#ifndef __SCREEN_MULTIPLAYER_PREGAME_LOBBY_H__
#define __SCREEN_MULTIPLAYER_PREGAME_LOBBY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_text_entry.h"
#include "interface/user_interface_widget_window.h"
#include "main/levels.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_pregame_lobby_quick_option_count = 6,
	k_long_user_interface_text_length = 1024,
	k_pregame_lobby_text_chat_message_length = 121
};

/* the sprites of the gametype bitmaps in the lobby, the matchmaking screen and the squad browser */
enum
{
	_gametype_sprite_slayer = 0,
	_gametype_sprite_king = 1,
	_gametype_sprite_oddball = 3,
	_gametype_sprite_juggernaut = 4,
	_gametype_sprite_ctf = 6,
	_gametype_sprite_assault = 7,
	_gametype_sprite_territories = 8,
	_gametype_sprite_unknown = 10
};

/* ---------- forward declarations */

class c_bitmap_widget;
class c_screen_error_dialog;
class c_text_widget;
struct s_game_variant;

/* ---------- classes */

/* The names of these three classes come from the type information; no assertion shows in which header they stand. */
class c_long_user_interface_text : public c_user_interface_text
{
public:
	c_long_user_interface_text() :
		m_string()
	{
	}

	virtual void set_string(wchar_t const *string)
	{
		m_string.set(string);
		string_updated();
	}

	virtual void append_string(wchar_t const *string)
	{
		m_string.append(string);
		string_updated();
	}

	virtual wchar_t const *get_string()
	{
		return m_string.get_string();
	}

private:
	c_static_wchar_string<k_long_user_interface_text_length> m_string;
};

class c_long_text_widget : public c_text_widget
{
public:
	c_long_text_widget(short controller_mask) :
		c_text_widget(controller_mask),
		m_text()
	{
	}

	virtual c_user_interface_text *get_text()
	{
		return &m_text;
	}


private:
	c_long_user_interface_text m_text;
};

class c_text_entry_widget_for_pregame_lobby : public c_text_entry_widget
{
public:
	c_text_entry_widget_for_pregame_lobby(short button_index, short controller_mask) :
		c_text_entry_widget(button_index, controller_mask)
	{
	}

	virtual bool handle_event(s_event_record *event);
	virtual void received_focus(e_user_interface_focus focus);
	virtual void lost_focus(e_user_interface_focus focus);
	virtual void unknown23();
};

class c_screen_multiplayer_pregame_lobby : public c_screen_widget
{
public:
	enum e_flavor_items_pane
	{
		_pane_multiplayer_game = 0,
		_pane_coop_game,
		_pane_matchmaking_game
	};

	struct s_desired_team_mode
	{
		s_desired_team_mode() :
			active(false),
			team_index(NONE)
		{
		}

		bool active;
		short team_index;
	};

	c_screen_multiplayer_pregame_lobby(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void post_initialize();
	virtual void dispose();
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void post_render(rectangle2d const *window_bounds);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_multiplayer_pregame_lobby::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_xbox_live(c_screen_widget_setup_parameters *parameters);
	static void map_download_dialog_closed();
	static bool map_download_dialog_update(c_screen_error_dialog *dialog, e_ui_error error);
	static void validate_game_variant(s_game_variant const *variant);
	static void validate_custom_map(s_map_id const *custom_map_id);
	static void set_custom_map(s_map_id const *custom_map_id);
	static void set_game_variant(s_game_variant const *variant);
	static void set_replace_invalid_map_and_variant(bool replace);

	static void next_game_is_quickmatch()
	{
		m_next_game_is_quickmatch = true;
	}

	static void set_local_box_canceled_matchmaking(bool canceled)
	{
		m_local_box_canceled_matchmaking = canceled;
	}

	void button_clicked(s_event_record *const &event, short const &button_index);
	void change_desired_team_for_controller(e_controller_index controller_index, long direction);
	bool current_game_can_accept_another_player();
	void display_previous_game_statistics(e_controller_index controller_index);
	void fix_teams_if_nescessary(s_game_variant const *variant);
	c_user_interface_widget *get_focused_widget(c_user_interface_widget *default_widget);
	bool handle_automation_event(s_event_record *event);
	bool handle_text_chat_mouse_event(s_event_record *event);
	void initialize_game_settings();
	void monitor_countdown_timer_status(bool is_leader);
	void safeguard_sign_in_during_countdown();
	void select_correct_flavor_items_pane();
	void show_map_download_dialog();
	void start_game(e_controller_index controller_index);
	void text_entry_finished();
	void toggle_change_teams_mode_for_controller(e_controller_index controller_index, bool active);
	void update_buttons();
	void update_coop_data_fields(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_game_player_listing(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_game_setup_changing();
	void update_game_start_status_text(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_header_and_button_key(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_map_bitmap();
	void update_map_download_bitmaps(long network_player_indices[], long network_player_count);
	void update_map_download_status();
	void update_quick_options_data_fields(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_single_box_online_help_text();
	void update_text_chat();
	void update_squad_permission_text(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);

	bool anyone_is_changing_teams()
	{
		return m_desired_team_modes[_controller0].active ||
			m_desired_team_modes[_controller1].active ||
			m_desired_team_modes[_controller2].active ||
			m_desired_team_modes[_controller3].active;
	}

	static void set_text_chat_message_entered()
	{
		m_text_chat_message_entered = true;
	}

	static wchar_t m_text_chat_message[k_pregame_lobby_text_chat_message_length];
	static bool m_text_chat_message_entered;

protected:
	static bool m_next_game_is_quickmatch;
	static bool m_local_box_canceled_matchmaking;
	static c_screen_multiplayer_pregame_lobby *the_lobby;

private:
	c_button_widget m_start_game_button;
	c_button_widget m_game_setup_button;
	c_button_widget m_find_game_button;
	c_text_entry_widget_for_pregame_lobby m_text_entry;
	c_button_widget m_player_list_button;
	bool m_buttons_were_enabled;
	c_user_interface_widget *m_last_focused_widget;
	c_long_text_widget m_text_chat_log;
	bool m_last_could_change_teams;
	bool m_sign_in_screens_disposed;
	bool m_text_chat_allowed;
	s_desired_team_mode m_desired_team_modes[k_number_of_controllers];
	c_static_wchar_string<512> m_quick_option_strings[k_pregame_lobby_quick_option_count];
	long m_last_countdown_timer;
	unsigned long m_countdown_start_time;
	short m_flavor_items_pane_index;
	bool m_needs_default_map_and_game;
	c_slot2<c_screen_multiplayer_pregame_lobby, s_event_record *, short> m_start_game_button_slot;
	c_slot2<c_screen_multiplayer_pregame_lobby, s_event_record *, short> m_game_setup_button_slot;
	c_slot2<c_screen_multiplayer_pregame_lobby, s_event_record *, short> m_find_game_button_slot;
	c_slot2<c_screen_multiplayer_pregame_lobby, s_event_record *, short> m_text_entry_slot;
	c_slot2<c_screen_multiplayer_pregame_lobby, s_event_record *, short> m_player_list_button_slot;
	bool m_automation_gathering;
	unsigned long m_automation_gather_start_time;
	bool m_available_squads_initialized;
	long m_last_available_squad_index;
	unsigned long m_matchmaking_result_display_start_time;
	e_map_id m_last_map_id;
	s_map_id m_last_custom_map_id;
	bool m_map_changed;
	bool m_map_download_dialog_shown;
	long m_map_download_bitmap_frames;
	long m_map_download_bitmap_sprite;
	rectangle2d m_start_game_button_bounds;
	rectangle2d m_player_list_button_bounds;
};

#endif // __SCREEN_MULTIPLAYER_PREGAME_LOBBY_H__
