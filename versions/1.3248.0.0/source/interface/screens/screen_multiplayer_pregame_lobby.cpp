#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/system_headers.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "ime/ime_interface.h"
#include "input/controllers.h"
#include "interface/screens/screen_delegate_squad_leader.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_find_game_menu.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/screens/screen_squad_settings.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_custom_map_text.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_text_chat_receiver.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_text_entry.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/multiplayer_map_names.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_map_download.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_strings.h"
#include "networking/online/voice_xbox.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/xlive_interface.h"
#include "networking/session/network_session_vote_state.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_multiplayer_pregame_lobby.cpp"

enum
{
	k_countdown_seconds_with_sound = 3,
	k_accelerated_countdown_seconds = 3,
	k_automation_gather_timeout_milliseconds = 20000,
	k_tab_key_code = 9,
	k_text_chat_line_count = 8,
	k_map_download_bitmap_first_sprite = 2,
	k_map_download_bitmap_last_sprite = 12,
	k_map_download_bitmap_frames_per_sprite = 3,
	k_xbox_live_not_leader_text_top = 400,
	k_xbox_live_not_leader_text_bottom = 320
};

/* the error dialog for a custom map whose name Xbox Live refuses; the name is ours */
enum
{
	_ui_error_custom_map_name_refused = 287
};

/* e_bungienet_user has no name for it; that it means a cheater follows from the test in networking/online/online_cheater.cpp */
enum
{
	k_bungienet_user_cheater = 4
};

/* the numbers of the text and bitmap widgets in the screen's tag that are the same for every pane */
enum
{
	_lobby_text_button_key = 1,
	_lobby_text_game_start_status,
	_lobby_text_gametype_name,
	_lobby_text_quick_options_header,
	_lobby_text_text_chat_log = 50,
	_lobby_text_map_download_status,
	_lobby_text_vote_status,
	_lobby_text_vote_tally,
	_lobby_text_vote_countdown,
	_lobby_text_dedicated_server_leader,

	_lobby_bitmap_map = 2,
	_lobby_bitmap_gametype = 4,
	_lobby_bitmap_difficulty = 4,
	_lobby_bitmap_player_emblems = 5,
	_lobby_bitmap_player_voices = 21,
	_lobby_bitmap_text_chat_scroll_up = 39,
	_lobby_bitmap_text_chat_scroll_down,
	_lobby_bitmap_xbox_live,
	_lobby_bitmap_map_downloads
};

/* text widgets of the multiplayer and matchmaking panes */
enum
{
	_lobby_multiplayer_text_quick_options = 6,
	_lobby_multiplayer_text_squad_permission = 12,
	_lobby_multiplayer_text_player_skills = 13,
	_lobby_multiplayer_text_player_names = 29,
	_lobby_multiplayer_text_not_leader = 45,
	_lobby_multiplayer_text_postgame_statistics = 47,
	_lobby_multiplayer_text_online_help = 48,
	_lobby_matchmaking_text_online_help = 49
};

/* text widgets of the cooperative campaign pane */
enum
{
	_lobby_coop_text_squad_permission = 7,
	_lobby_coop_text_player_skills = 8,
	_lobby_coop_text_player_names = 24,
	_lobby_coop_text_not_leader = 40,
	_lobby_coop_text_postgame_statistics = 42,
	_lobby_coop_text_online_help = 43,
	_lobby_coop_text_text_chat_log = 44
};

enum
{
	_lobby_button_start_game = 0,
	_lobby_button_game_setup,
	_lobby_button_find_game,
	_lobby_button_player_list,
	_lobby_button_text_entry
};

/* What is known about a game variant or custom map whose name Xbox Live has to accept first. */
enum e_name_validation_state
{
	_name_validation_none = 0,
	_name_validation_in_progress,
	_name_validation_done
};

/* the sprites of a player's voice bitmap */
enum
{
	_voice_sprite_talking = 0,
	_voice_sprite_silent,
	_voice_sprite_no_voice
};

/* the special widgets that only this screen has */
enum
{
	_special_widget_text_chat_scroll_up = _special_widget_dedicated_server + 1,
	_special_widget_text_chat_scroll_down
};

/* the string lists of the screen's tag */
enum
{
	_lobby_string_list_general = 0,
	_lobby_string_list_online_help
};

enum
{
	_lobby_string_quick_option_separator = 0,
	_lobby_string_too_many_players_for_host = 3
};

/* what became of a vote; the names are ours */
enum
{
	_vote_decision_none = 0,
	_vote_decision_passed,
	_vote_decision_denied,
	_vote_decision_canceled
};

enum
{
	_lobby_online_help_closed = 0,
	_lobby_online_help_invite_only,
	_lobby_online_help_custom,
	_lobby_online_help_matchmaking
};

/* ---------- prototypes */

/* These functions have no header yet; their names are ours where no other file has them. */
void parse_squad_leader_string(e_utf32 character, c_static_wchar_string<512> *text); /* interface/user_interface_text.cpp */
bool user_interface_is_xbox_live_lobby(void);
void user_interface_set_xbox_live_lobby(bool xbox_live_lobby);

int __cdecl sort_network_player_indices_by_team(void const *a, void const *b);
static void delay_or_cancel_countdown_if_running(e_controller_index controller_index);
bool sign_out_confirmed(e_controller_index controller_index);
bool sign_out_confirmed_and_pick_new_leader_automatically(e_controller_index controller_index);
bool map_missing_confirmed(e_controller_index controller_index);
static bool can_change_teams(s_game_variant const *variant);

/* ---------- globals */

bool c_screen_multiplayer_pregame_lobby::m_next_game_is_quickmatch = false;
bool c_screen_multiplayer_pregame_lobby::m_local_box_canceled_matchmaking = false;
wchar_t c_screen_multiplayer_pregame_lobby::m_text_chat_message[k_pregame_lobby_text_chat_message_length];
bool c_screen_multiplayer_pregame_lobby::m_text_chat_message_entered = false;
c_screen_multiplayer_pregame_lobby *c_screen_multiplayer_pregame_lobby::the_lobby = NULL;

static wchar_t const *player_list_button_text[k_language_count] =
{
	L"PLAYERS",
	L"\x30d7\x30ec\x30a4\x30e4\x30fc",
	L"SPIELER",
	L"JOUEURS",
	L"JUGADORES",
	L"GIOCATORI",
	L"\xd50c\xb808\xc774\xc5b4",
	L"\x73a9\x5bb6",
	L"PLAYERS"
};

/* The game variant and the custom map that were chosen last, while Xbox Live looks at their names. */
static s_game_variant g_validated_game_variant;
static s_map_id const *g_validated_custom_map_id;
static bool g_validated_game_variant_valid;
static bool g_validated_custom_map_valid;
static long g_custom_map_validation_state = _name_validation_none;
static long g_game_variant_validation_state = _name_validation_none;
static bool g_replace_invalid_map_and_variant = false;

/* networking/online/online_cheater.cpp */
extern bool g_cheater_test_enabled;

static e_ballot_type g_last_ballot_type = _ballot_type_none;

/* ---------- code */

c_screen_widget *c_screen_multiplayer_pregame_lobby::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_multiplayer_pregame_lobby *__restrict screen = UI_NEW(THIS_FILE, 121)
		c_screen_multiplayer_pregame_lobby(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 122, screen != NULL);
	the_lobby = screen;
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	user_interface_set_xbox_live_lobby(false);
	return screen;
}

c_screen_multiplayer_pregame_lobby::c_screen_multiplayer_pregame_lobby(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_multiplayer_pregame_lobby, channel, window_index, controller_mask),
	m_start_game_button(_lobby_button_start_game, controller_mask),
	m_game_setup_button(_lobby_button_game_setup, controller_mask),
	m_find_game_button(_lobby_button_find_game, controller_mask),
	m_text_entry(_lobby_button_text_entry, controller_mask),
	m_player_list_button(_lobby_button_player_list, controller_mask),
	m_buttons_were_enabled(true),
	m_last_focused_widget(&m_start_game_button),
	m_text_chat_log(controller_mask),
	m_last_could_change_teams(false),
	m_sign_in_screens_disposed(false),
	m_text_chat_allowed(false),
	m_desired_team_modes(),
	m_quick_option_strings(),
	m_last_countdown_timer(NONE),
	m_countdown_start_time(0),
	m_flavor_items_pane_index(0),
	m_needs_default_map_and_game(false),
	m_start_game_button_slot(this, &c_screen_multiplayer_pregame_lobby::button_clicked),
	m_game_setup_button_slot(this, &c_screen_multiplayer_pregame_lobby::button_clicked),
	m_find_game_button_slot(this, &c_screen_multiplayer_pregame_lobby::button_clicked),
	m_text_entry_slot(this, &c_screen_multiplayer_pregame_lobby::button_clicked),
	m_player_list_button_slot(this, &c_screen_multiplayer_pregame_lobby::button_clicked),
	m_automation_gathering(false),
	m_automation_gather_start_time(0),
	m_available_squads_initialized(false),
	m_last_available_squad_index(NONE),
	m_matchmaking_result_display_start_time(0)
{
	match_assert(
		THIS_FILE,
		202,
		_tmpl_IN_RANGE<int>(user_interface_controller_get_signed_in_controller_count(), 1, k_number_of_controllers));
	match_assert(
		THIS_FILE,
		203,
		_tmpl_IN_RANGE<int>(user_interface_controller_get_signed_in_non_guest_controller_count(), 1, k_number_of_controllers));
}

void c_screen_multiplayer_pregame_lobby::dispose()
{
	if (m_available_squads_initialized)
	{
		user_interface_available_squads_dispose();
		m_available_squads_initialized = false;
	}

	c_user_interface_widget::dispose();
}

int __cdecl sort_network_player_indices_by_team(void const *a, void const *b)
{
	long const *a_index = static_cast<long const *>(a);
	long const *b_index = static_cast<long const *>(b);
	s_player_configuration const *player_a = user_interface_squad_get_player_data(*a_index);
	s_player_configuration const *player2 = user_interface_squad_get_player_data(*b_index);

	if (player_a->team_index > player2->team_index)
	{
		return 1;
	}
	else if (player_a->team_index < player2->team_index)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

void c_screen_multiplayer_pregame_lobby::select_correct_flavor_items_pane()
{
	short pane_index;
	e_active_multiplayer_mode active_mode = user_interface_get_active_multiplayer_mode();

	switch (active_mode)
	{
	case _active_multiplayer_mode_splitscreen_coop:
		pane_index = _pane_coop_game;
		break;
	case _active_multiplayer_mode_splitscreen_custom:
		pane_index = _pane_multiplayer_game;
		break;
	case _active_multiplayer_mode_system_link_coop:
		pane_index = _pane_coop_game;
		break;
	case _active_multiplayer_mode_system_link_custom:
		pane_index = _pane_multiplayer_game;
		break;
	case _active_multiplayer_mode_xbox_live_coop:
		pane_index = _pane_coop_game;
		break;
	case _active_multiplayer_mode_xbox_live_custom:
		pane_index = _pane_multiplayer_game;
		break;
	case _active_multiplayer_mode_xbox_live_matchmaking:
		pane_index = _pane_matchmaking_game;
		break;
	default:
		pane_index = m_flavor_items_pane_index;
		break;
	}

	if (pane_index != m_flavor_items_pane_index)
	{
		long new_pane = pane_index;
		update_flavor_items_for_list_item_index(new_pane);
		m_flavor_items_pane_index = pane_index;
	}

	m_special_widgets[_special_widget_dedicated_server] = try_and_get_nth_bitmap_widget(_lobby_bitmap_xbox_live);
	if (m_special_widgets[_special_widget_dedicated_server] != NULL)
	{
		m_special_widgets[_special_widget_dedicated_server]->set_visible(user_interface_squad_session_class_is_xbox_live());
	}
}

void c_screen_multiplayer_pregame_lobby::update_squad_permission_text(
	e_active_multiplayer_mode mode,
	s_game_variant const *variant,
	long network_player_indices[k_network_maximum_players_per_session],
	long local_player_indices[k_number_of_controllers],
	long network_player_count,
	bool is_leader)
{
	short widget_index;

	switch (m_flavor_items_pane_index)
	{
	case _pane_multiplayer_game:
		widget_index = _lobby_multiplayer_text_squad_permission;
		break;
	case _pane_coop_game:
		widget_index = _lobby_coop_text_squad_permission;
		break;
	case _pane_matchmaking_game:
		widget_index = _lobby_multiplayer_text_squad_permission;
		break;
	default:
		widget_index = NONE;
		break;
	}

	c_text_widget *text_widget = try_and_get_nth_text_widget(widget_index);
	if (text_widget != NULL)
	{
		if (user_interface_is_active_mode_splitscreen())
		{
			text_widget->set_visible(false);
		}
		else
		{
			text_widget->set_visible(true);
			switch (user_interface_squad_get_join_permission())
			{
			case _permission_game_open:
				text_widget->set_string_from_string_id(_string_id_open);
				break;
			case _permission_game_gold_only:
				text_widget->set_string_from_string_id(_string_id_open);
				break;
			case _permission_game_invite:
				text_widget->set_string_from_string_id(_string_id_invitation_only);
				break;
			case _permission_game_closed:
				text_widget->set_string_from_string_id(_string_id_closed);
				break;
			default:
				break;
			}
		}
	}
}

void c_screen_multiplayer_pregame_lobby::update_quick_options_data_fields(
	e_active_multiplayer_mode mode,
	s_game_variant const *variant,
	long network_player_indices[k_network_maximum_players_per_session],
	long local_player_indices[k_number_of_controllers],
	long network_player_count,
	bool is_leader)
{
	update_game_variant_data_fields(
		variant,
		_lobby_multiplayer_text_quick_options,
		_lobby_text_gametype_name,
		_lobby_text_quick_options_header,
		_lobby_bitmap_gametype,
		_lobby_multiplayer_text_postgame_statistics,
		_lobby_string_list_general,
		_lobby_string_quick_option_separator);
}

void c_screen_multiplayer_pregame_lobby::update_coop_data_fields(
	e_active_multiplayer_mode mode,
	s_game_variant const *variant,
	long network_player_indices[k_network_maximum_players_per_session],
	long local_player_indices[k_number_of_controllers],
	long network_player_count,
	bool is_leader)
{
	c_text_widget *postgame_stats_text = try_and_get_nth_text_widget(_lobby_coop_text_postgame_statistics);
	c_bitmap_widget *difficulty_bitmap = try_and_get_nth_bitmap_widget(_lobby_bitmap_difficulty);

	if (postgame_stats_text != NULL)
	{
		postgame_stats_text->set_visible(user_interface_get_multiplayer_postgame_statistics_valid());
	}

	if (difficulty_bitmap != NULL)
	{
		short difficulty = user_interface_game_settings_get_campaign_difficulty();
		match_assert(THIS_FILE, 1266, IN_RANGE(difficulty, 0, k_campaign_difficulty_levels_count));

		long local_bitmap_index = NONE;
		switch (difficulty)
		{
		case _campaign_difficulty_level_easy:
			local_bitmap_index = 0;
			break;
		case _campaign_difficulty_level_normal:
			local_bitmap_index = 1;
			break;
		case _campaign_difficulty_level_hard:
			local_bitmap_index = 2;
			break;
		case _campaign_difficulty_level_impossible:
			local_bitmap_index = 3;
			break;
		default:
			break;
		}

		if (local_bitmap_index != NONE)
		{
			difficulty_bitmap->set_bitmap_from_tag_local_bitmap(0, local_bitmap_index);
		}
	}
}

void c_screen_multiplayer_pregame_lobby::update_single_box_online_help_text()
{
	short widget_index;

	switch (m_flavor_items_pane_index)
	{
	case _pane_multiplayer_game:
		widget_index = _lobby_multiplayer_text_online_help;
		break;
	case _pane_coop_game:
		widget_index = _lobby_coop_text_online_help;
		break;
	case _pane_matchmaking_game:
		widget_index = _lobby_matchmaking_text_online_help;
		break;
	default:
		widget_index = NONE;
		break;
	}

	if (widget_index != NONE)
	{
		c_text_widget *text_widget = try_and_get_nth_text_widget(widget_index);
		if (text_widget != NULL)
		{
			bool show_help = user_interface_squad_session_class_is_xbox_live() &&
				user_interface_squad_get_machine_count() <= 1;
			text_widget->set_visible(show_help);

			if (show_help)
			{
				e_squad_join_permission permission = user_interface_squad_get_join_permission();
				if (permission == _permission_game_closed)
				{
					text_widget->set_string_from_tag_local_string_list(_lobby_string_list_online_help, _lobby_online_help_closed);
				}
				else if (permission == _permission_game_invite)
				{
					text_widget->set_string_from_tag_local_string_list(_lobby_string_list_online_help, _lobby_online_help_invite_only);
				}
				else if (user_interface_get_active_multiplayer_mode() == _active_multiplayer_mode_xbox_live_matchmaking)
				{
					text_widget->set_string_from_tag_local_string_list(_lobby_string_list_online_help, _lobby_online_help_matchmaking);
				}
				else
				{
					text_widget->set_visible(false);
				}
			}
		}
	}
}

void c_screen_multiplayer_pregame_lobby::monitor_countdown_timer_status(bool is_leader)
{
	if (user_interface_squad_in_or_after_countdown())
	{
		long previous_timer = m_last_countdown_timer;
		m_last_countdown_timer = user_interface_squad_get_countdown_timer();
		if (m_last_countdown_timer >= 0 && m_last_countdown_timer <= k_countdown_seconds_with_sound && m_last_countdown_timer != previous_timer)
		{
			user_interface_play_sound(_user_interface_sound_effect_pregame_countdown_timer);
			if (m_last_countdown_timer == k_countdown_seconds_with_sound)
			{
				m_countdown_start_time = user_interface_milliseconds();
			}
		}
	}
	else
	{
		m_last_countdown_timer = NONE;
	}

	if (is_leader)
	{
		switch (user_interface_get_session_game_start_status(NULL))
		{
		case _session_game_start_status_precaching:
		case _session_game_start_status_ready:
		case _session_game_start_status_countdown:
			break;
		default:
			for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
				controller != k_no_controller;
				controller = user_interface_controller_get_next_controller(controller))
			{
				if (user_interface_controller_get_user_index(controller) != NONE)
				{
					delay_or_cancel_countdown_if_running(controller);
					break;
				}
			}
			break;
		}
	}
}

void c_screen_multiplayer_pregame_lobby::toggle_change_teams_mode_for_controller(e_controller_index controller_index, bool active)
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();
	match_assert(THIS_FILE, 2427, 0<=controller_index && controller_index<k_number_of_controllers);

	if (active)
	{
		if (can_change_teams(variant))
		{
			long player_index = user_interface_squad_get_player_at_local_controller(controller_index);
			if (player_index != NONE)
			{
				s_player_configuration const *player_data = user_interface_squad_get_player_data(player_index);
				m_desired_team_modes[controller_index].team_index = player_data->team_index;
				m_desired_team_modes[controller_index].active = true;
			}
			else
			{
				console_printf("no such player?");
				m_desired_team_modes[controller_index].active = false;
				m_desired_team_modes[controller_index].team_index = NONE;
			}
		}
	}
	else
	{
		m_desired_team_modes[controller_index].active = false;
		if (can_change_teams(variant))
		{
			user_interface_controller_set_desired_team_index(controller_index, m_desired_team_modes[controller_index].team_index);
			user_interface_controller_update_network_properties(controller_index);
		}
	}
}

void c_screen_multiplayer_pregame_lobby::text_entry_finished()
{
	if (user_interface_squad_is_leader())
	{
		transfer_focus_to_child(&m_start_game_button);
	}
	else
	{
		set_focus(_user_interface_focus_controller, true);
		m_text_entry.set_focus(_user_interface_focus_controller, false);
	}
}

void c_screen_multiplayer_pregame_lobby::safeguard_sign_in_during_countdown()
{
	if (user_interface_squad_in_or_after_countdown() &&
		(user_interface_is_screen_active_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_single_player_profile_select) ||
		user_interface_is_screen_active_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_gamertag_select) ||
		user_interface_is_screen_active_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_gamertag_passcode_entry)))
	{
		if (!m_sign_in_screens_disposed)
		{
			user_interface_dispose_screen_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_single_player_profile_select);
			user_interface_dispose_screen_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_gamertag_select);
			user_interface_dispose_screen_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_gamertag_passcode_entry);
			user_interface_play_sound(_user_interface_sound_effect_error);
			m_sign_in_screens_disposed = true;
		}
	}
	else
	{
		m_sign_in_screens_disposed = false;
	}
}

void c_screen_multiplayer_pregame_lobby::button_clicked(s_event_record *const &event, short const &button_index)
{
	if (button_index == _lobby_button_text_entry && m_text_chat_allowed)
	{
		wcscpy_s(m_text_chat_message, NUMBEROF(m_text_chat_message), m_text_entry.get_text()->get_string());

		if (get_current_language() != _language_korean && get_current_language() != _language_japanese)
		{
			virtual_keyboard_invoke(event->controller, _context_text_chat_message, m_text_chat_message, NUMBEROF(m_text_chat_message));
		}
	}
	else if (button_index == _lobby_button_player_list)
	{
		user_interface_squad_show_player_list();
	}
	else if (user_interface_controller_is_player_profile_valid(event->controller) && user_interface_squad_is_leader())
	{
		if (m_desired_team_modes[event->controller].active)
		{
			toggle_change_teams_mode_for_controller(event->controller, false);
		}

		if (user_interface_squad_can_set_game_settings())
		{
			switch (button_index)
			{
			case _lobby_button_start_game:
				{
					e_session_game_start_status status = user_interface_get_session_game_start_status(NULL);
					if (status == _session_game_start_status_ready)
					{
						start_game(event->controller);
					}
				}
				break;
			case _lobby_button_game_setup:
				{
					c_screen_widget_setup_parameters parameters;
					bool in_squad_and_session = user_interface_squad_set_game_setup_changing(true);
					match_assert(THIS_FILE, 3131, in_squad_and_session);
					delay_or_cancel_countdown_if_running(event->controller);
					parameters.initialize_full(
						FLAG(_screen_widget_setup_clear_history_bit),
						FLAG(event->controller),
						_user_interface_channel_online_menu,
						_console_window,
						NULL,
						&c_screen_squad_settings::load);
					parameters.load();
				}
				break;
			case _lobby_button_find_game:
				{
					c_screen_widget_setup_parameters parameters;
					parameters.initialize_full(
						FLAG(_screen_widget_setup_clear_history_bit),
						FLAG(event->controller),
						_user_interface_channel_online_menu,
						_console_window,
						NULL,
						&c_screen_find_game_menu::load);
					parameters.load();
				}
				break;
			default:
				break;
			}
		}
	}
}

void c_screen_multiplayer_pregame_lobby::start_game(e_controller_index controller_index)
{
	if (user_interface_squad_in_or_after_countdown())
	{
		user_interface_squad_start_countdown_timer(controller_index, get_initial_countdown_timer(), k_accelerated_countdown_seconds);
	}
	else
	{
		bool started = user_interface_squad_start_countdown_timer(controller_index, get_initial_countdown_timer(), k_accelerated_countdown_seconds);
		if (!started)
		{
			user_interface_play_sound(_user_interface_sound_effect_error);
		}
	}
}

void c_screen_multiplayer_pregame_lobby::display_previous_game_statistics(e_controller_index controller_index)
{
	if (user_interface_get_multiplayer_postgame_statistics_valid())
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize(
			FLAG(controller_index),
			_user_interface_channel_gameshell_dialog,
			_console_window,
			&c_screen_pcr::load_for_pregame);
		parameters.load();
	}
}

bool c_screen_multiplayer_pregame_lobby::current_game_can_accept_another_player()
{
	bool result = user_interface_squad_get_open_player_slot_count() > 0;
	return result;
}

static void delay_or_cancel_countdown_if_running(e_controller_index controller_index)
{
	user_interface_squad_stop_countdown_timer(controller_index, get_initial_countdown_timer());
}

bool sign_out_confirmed(e_controller_index controller_index)
{
	network_map_download_cancel();
	delay_or_cancel_countdown_if_running(controller_index);
	user_interface_leave_squad_and_show_progress(controller_index);
	user_interface_get_text_chat_receiver()->clear();
	return true;
}

bool sign_out_confirmed_and_pick_new_leader_automatically(e_controller_index controller_index)
{
	network_map_download_cancel();
	delay_or_cancel_countdown_if_running(controller_index);
	user_interface_squad_delegate_leadership(NONE);
	user_interface_leave_squad_and_show_progress(controller_index);
	return true;
}

bool map_missing_confirmed(e_controller_index controller_index)
{
	user_interface_leave_squad_and_show_progress(controller_index);
	return true;
}

void c_screen_multiplayer_pregame_lobby::validate_custom_map(s_map_id const *custom_map_id)
{
	g_validated_custom_map_valid = false;
	g_validated_custom_map_id = custom_map_id;
	g_custom_map_validation_state = _name_validation_in_progress;
}

void c_screen_multiplayer_pregame_lobby::set_custom_map(s_map_id const *custom_map_id)
{
	if (!user_interface_game_settings_set_custom_map(custom_map_id))
	{
		error(_error_silent, "### ERROR unable to change map in game settings");
	}
}

static bool can_change_teams(s_game_variant const *variant)
{
	return variant != NULL &&
		variant->game_engine_flags.test(_game_engine_teams_enabled_bit) &&
		user_interface_is_active_mode_custom();
}

/* Nobody calls these in the game; the names are ours. */

void c_screen_multiplayer_pregame_lobby::post_render(rectangle2d const *window_bounds)
{
	c_screen_widget::post_render(window_bounds);
}

void c_screen_multiplayer_pregame_lobby::set_replace_invalid_map_and_variant(bool replace)
{
	g_replace_invalid_map_and_variant = replace;
}
