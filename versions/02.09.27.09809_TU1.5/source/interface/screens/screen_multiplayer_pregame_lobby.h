#ifndef __SCREEN_MULTIPLAYER_PREGAME_LOBBY_H__
#define __SCREEN_MULTIPLAYER_PREGAME_LOBBY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum
{
	k_pregame_lobby_quick_option_count = 6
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
class c_text_widget;
struct s_game_variant;

/* ---------- classes */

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
	virtual void dispose();
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void post_render(rectangle2d const *window_bounds);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_multiplayer_pregame_lobby::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
	static void set_gametype_bitmap_sprite_index(s_game_variant const *variant, c_bitmap_widget *widget);
	static void update_quick_options_values(
		s_game_variant const *variant,
		c_text_widget *widget,
		long option_index,
		c_static_wchar_string<256> *separator,
		c_static_wchar_string<256> *option_text);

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
	bool handle_automation_event(s_event_record *event);
	void initialize_game_settings();
	void monitor_countdown_timer_status(bool is_leader);
	void safeguard_sign_in_during_countdown();
	void select_correct_flavor_items_pane();
	void show_matchmaking_result();
	void start_game(e_controller_index controller_index);
	void toggle_change_teams_mode_for_controller(e_controller_index controller_index, bool active);
	void update_buttons();
	void update_coop_data_fields(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_game_player_listing(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_game_setup_changing();
	void update_game_start_status_text(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_header_and_button_key(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_map_bitmap();
	void update_quick_options_data_fields(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);
	void update_single_box_online_help_text();
	void update_squad_permission_text(e_active_multiplayer_mode mode, s_game_variant const *variant, long network_player_indices[], long local_player_indices[], long network_player_count, bool is_leader);

	bool anyone_is_changing_teams()
	{
		return m_desired_team_modes[_controller0].active ||
			m_desired_team_modes[_controller1].active ||
			m_desired_team_modes[_controller2].active ||
			m_desired_team_modes[_controller3].active;
	}

protected:
	static bool m_next_game_is_quickmatch;
	static bool m_local_box_canceled_matchmaking;

private:
	c_button_widget m_start_game_button;
	c_button_widget m_game_setup_button;
	bool m_buttons_were_enabled;
	bool m_last_focused_button_was_start;
	bool m_last_could_change_teams;
	bool m_sign_in_canceled_during_countdown;
	s_desired_team_mode m_desired_team_modes[k_number_of_controllers];
	c_static_wchar_string<256> m_quick_option_strings[k_pregame_lobby_quick_option_count];
	long m_last_countdown_timer;
	unsigned long m_countdown_start_time;
	short m_flavor_items_pane_index;
	bool m_needs_default_map_and_game;
	c_slot2<c_screen_multiplayer_pregame_lobby, s_event_record *, short> m_start_game_button_slot;
	c_slot2<c_screen_multiplayer_pregame_lobby, s_event_record *, short> m_game_setup_button_slot;
	bool m_automation_gathering;
	unsigned long m_automation_gather_start_time;
	bool m_available_squads_initialized;
	long m_last_available_squad_index;
	unsigned long m_matchmaking_result_display_start_time;
};

#endif // __SCREEN_MULTIPLAYER_PREGAME_LOBBY_H__
