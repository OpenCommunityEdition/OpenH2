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

#define THIS_FILE "..\\interface\\screens\\screen_multiplayer_pregame_lobby.cpp"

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

static int __cdecl sort_network_player_indices_by_team(void const *a, void const *b);
static bool current_map_and_game_valid();
static bool set_default_map_and_game();
static long get_maximum_teams();
static bool should_strobe(e_session_game_start_status status);
static void user_backing_out(e_controller_index controller_index);
static void delay_or_cancel_countdown_if_running(e_controller_index controller_index);
static void sign_out_now(e_controller_index controller_index);
static void sign_out_confirm(e_controller_index controller_index);
static void sign_out_choose_new_party_leader(e_controller_index controller_index, bool only_one_other_machine);
static bool sign_out_confirmed(e_controller_index controller_index);
static bool sign_out_confirmed_and_pick_new_leader_automatically(e_controller_index controller_index);
static bool map_download_confirmed(e_controller_index controller_index);
static bool map_download_overwrite_confirmed(e_controller_index controller_index);
static bool map_missing_confirmed(e_controller_index controller_index);
static bool map_download_declined(e_controller_index controller_index);
static bool map_download_error_confirmed(e_controller_index controller_index);
static bool member_content_disabled_confirmed(e_controller_index controller_index);
static void clear_game_variant_validation();
static void clear_custom_map_validation();
static bool update_game_variant_validation();
static bool update_custom_map_validation();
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

c_screen_widget *c_screen_multiplayer_pregame_lobby::load_for_xbox_live(c_screen_widget_setup_parameters *parameters)
{
	c_screen_multiplayer_pregame_lobby *__restrict screen = UI_NEW(THIS_FILE, 157)
		c_screen_multiplayer_pregame_lobby(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 158, screen != NULL);
	the_lobby = screen;
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	user_interface_set_xbox_live_lobby(true);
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

void c_screen_multiplayer_pregame_lobby::initialize_game_settings()
{
	if (!current_map_and_game_valid())
	{
		m_needs_default_map_and_game = true;
	}

	if (user_interface_squad_session_class_is_xbox_live() && user_interface_squad_is_leader())
	{
		e_campaign_id campaign_id;
		e_map_id map_id;
		s_map_id const *custom_map_id = NULL;
		s_game_variant const *variant = user_interface_game_settings_get_game_variant();

		user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id);

		if (custom_map_id != NULL)
		{
			validate_custom_map(custom_map_id);
			set_replace_invalid_map_and_variant(true);
		}

		if (!TEST_BIT(variant->flags, _game_variant_built_in_bit))
		{
			validate_game_variant(variant);
			set_replace_invalid_map_and_variant(true);
		}
	}
}

void c_screen_multiplayer_pregame_lobby::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	bool text_chat_allowed = user_interface_guide_get()->has_communications_privilege();
	m_text_chat_allowed = text_chat_allowed;
	if (!text_chat_allowed)
	{
		m_text_entry.set_visible(false);
		m_text_chat_log.set_visible(false);
	}

	c_button_widget *buttons_with_players_and_text_entry[] = { &m_start_game_button, &m_game_setup_button, &m_find_game_button, &m_player_list_button, &m_text_entry };
	c_button_widget *buttons_with_players[] = { &m_start_game_button, &m_game_setup_button, &m_find_game_button, &m_player_list_button };
	c_button_widget *buttons_with_text_entry[] = { &m_start_game_button, &m_game_setup_button, &m_text_entry };
	c_button_widget *buttons[] = { &m_start_game_button, &m_game_setup_button };


	if (text_chat_allowed)
	{
		if (!user_interface_is_xbox_live_lobby())
		{
			s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons_with_text_entry), buttons_with_text_entry, NULL, 0 } } };
			setup_from_tag(tag_index, &layout_map);
		}
		else
		{
			s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons_with_players_and_text_entry), buttons_with_players_and_text_entry, NULL, 0 } } };
			setup_from_tag(tag_index, &layout_map);
		}
	}
	else
	{
		if (!user_interface_is_xbox_live_lobby())
		{
			s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons), buttons, NULL, 0 } } };
			setup_from_tag(tag_index, &layout_map);
		}
		else
		{
			s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons_with_players), buttons_with_players, NULL, 0 } } };
			setup_from_tag(tag_index, &layout_map);
		}
	}

	if (user_interface_is_xbox_live_lobby())
	{
		m_player_list_button.set_string(player_list_button_text[get_current_language()]);
		m_player_list_button.get_bounds(&m_player_list_button_bounds);
		m_start_game_button.get_bounds(&m_start_game_button_bounds);
	}

	connect(&m_start_game_button.m_pressed_signal, &m_start_game_button_slot);
	connect(&m_game_setup_button.m_pressed_signal, &m_game_setup_button_slot);
	connect(&m_find_game_button.m_pressed_signal, &m_find_game_button_slot);
	if (m_text_chat_allowed)
	{
		connect(&m_text_entry.m_pressed_signal, &m_text_entry_slot);
	}
	connect(&m_player_list_button.m_pressed_signal, &m_player_list_button_slot);
	m_text_entry.clear();

	m_available_squads_initialized = false;
	m_automation_gathering = false;
	m_automation_gather_start_time = 0;
	m_last_available_squad_index = NONE;

	c_user_interface_widget::initialize();

	if (user_interface_squad_is_leader())
	{
		transfer_focus_to_child(&m_start_game_button);
		m_last_focused_widget = &m_start_game_button;
	}
	else
	{
		set_focus(_user_interface_focus_controller, true);
		m_last_focused_widget = NULL;
	}

	if ((parameters->m_flags & FLAG(_screen_widget_setup_going_backward_bit)) == 0 && !user_interface_automation_is_active())
	{
		initialize_game_settings();
	}

	user_interface_precache_numeric_characters(_large_body_text_font);
	m_next_game_is_quickmatch = false;

	user_interface_get_text_chat_receiver()->clear();
	user_interface_get_text_chat_receiver()->set_changed();

	m_last_map_id = _map_id_none;
	csmemset(&m_last_custom_map_id, 0, sizeof(m_last_custom_map_id));
	m_map_changed = true;
	m_map_download_dialog_shown = false;
	m_map_download_bitmap_frames = 0;
	m_map_download_bitmap_sprite = k_map_download_bitmap_first_sprite;

	c_text_widget *text_widget = try_and_get_nth_text_widget(_lobby_text_text_chat_log);
	if (text_widget != NULL && m_text_chat_allowed)
	{
		rectangle2d bounds;
		real_argb_color color;

		text_widget->get_unprojected_bounds(&bounds);
		color.alpha = 1.0f;
		color.rgb = text_widget->get_text()->get_color();
		add_child_widget(&m_text_chat_log);
		m_text_chat_log.setup_without_tag_block(
			FLAG(_text_block_left_justify_text_bit),
			text_widget->get_animation_index(),
			&color,
			text_widget->get_text()->get_font(),
			&bounds);
		m_text_chat_log.disable_escape_characters();
	}

	clear_custom_map_validation();
	clear_game_variant_validation();
}

void c_screen_multiplayer_pregame_lobby::post_initialize()
{
	m_special_widgets[_special_widget_text_chat_scroll_up] = try_and_get_nth_bitmap_widget(_lobby_bitmap_text_chat_scroll_up);
	m_special_widgets[_special_widget_text_chat_scroll_down] = try_and_get_nth_bitmap_widget(_lobby_bitmap_text_chat_scroll_down);

	if (!m_text_chat_allowed)
	{
		m_special_widgets[_special_widget_text_chat_scroll_up]->set_visible(false);
		m_special_widgets[_special_widget_text_chat_scroll_down]->set_visible(false);
	}

	c_text_widget *text_widget = try_and_get_nth_text_widget(_lobby_text_map_download_status);
	if (text_widget != NULL)
	{
		rectangle2d bounds;

		text_widget->get_bounds(&bounds);
		bounds.y1 = 2 * bounds.y1 - bounds.y0;
		text_widget->set_bounds(&bounds);
	}

	c_screen_widget::post_initialize();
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

void c_screen_multiplayer_pregame_lobby::update()
{
	e_active_multiplayer_mode multiplayer_mode = user_interface_get_active_multiplayer_mode();
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();
	bool is_leader = user_interface_squad_is_leader();
	bool is_coop_mode = user_interface_is_active_mode_coop();

	if (variant != NULL && variant->game_engine_index == _game_engine_type_none)
	{
		variant = NULL;
	}

	if (m_needs_default_map_and_game && set_default_map_and_game())
	{
		m_needs_default_map_and_game = false;
	}

	if (g_custom_map_validation_state == _name_validation_in_progress && update_custom_map_validation())
	{
		if (g_validated_custom_map_valid)
		{
			set_custom_map(g_validated_custom_map_id);
		}
		else if (user_interface_squad_is_leader())
		{
			if (!g_replace_invalid_map_and_variant)
			{
				display_error_dialog_ok(_user_interface_channel_gameshell_dialog, _ui_error_profane_map_name, _console_window, NONE, NULL, NULL);
			}
			else
			{
				user_interface_game_settings_set_default_map();
			}
		}

		clear_custom_map_validation();
	}

	if (g_game_variant_validation_state == _name_validation_in_progress && update_game_variant_validation())
	{
		if (g_validated_game_variant_valid)
		{
			set_game_variant(&g_validated_game_variant);
		}
		else if (user_interface_squad_is_leader())
		{
			if (!g_replace_invalid_map_and_variant)
			{
				display_error_dialog_ok(_user_interface_channel_gameshell_dialog, _ui_error_profane_variant_name, _console_window, NONE, NULL, NULL);
			}
			else
			{
				user_interface_game_settings_set_default_game_variant();
			}
		}

		clear_game_variant_validation();
	}

	set_driving_controllers_recursive(user_interface_controller_get_signed_in_controllers_mask());
	m_controller_mask = NONE;

	if (!can_change_teams(variant))
	{
		for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
			controller != k_no_controller;
			controller = user_interface_controller_get_next_controller(controller))
		{
			m_desired_team_modes[controller].active = false;
			m_desired_team_modes[controller].team_index = NONE;
		}
	}

	long local_player_indices[k_number_of_controllers];
	for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
		controller != k_no_controller;
		controller = user_interface_controller_get_next_controller(controller))
	{
		local_player_indices[controller] = user_interface_squad_get_player_at_local_controller(controller);
	}

	long network_player_indices[k_network_maximum_players_per_session];
	csmemset(network_player_indices, NONE, sizeof(network_player_indices));

	long network_player_count = 0;
	long test_player_index;
	for (test_player_index = network_player_count; test_player_index < k_network_maximum_players_per_session; test_player_index++)
	{
		if (user_interface_squad_is_player_valid(test_player_index))
		{
			network_player_indices[network_player_count++] = test_player_index;
		}
	}

	if (!is_coop_mode && variant != NULL && variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
	{
		qsort(network_player_indices, network_player_count, sizeof(long), sort_network_player_indices_by_team);
	}

	safeguard_sign_in_during_countdown();
	monitor_countdown_timer_status(is_leader);

	if (multiplayer_mode != _active_multiplayer_mode_none)
	{
		select_correct_flavor_items_pane();
		update_buttons();
		update_text_chat();
		update_header_and_button_key(multiplayer_mode, variant, network_player_indices, local_player_indices, network_player_count, is_leader);
		update_game_start_status_text(multiplayer_mode, variant, network_player_indices, local_player_indices, network_player_count, is_leader);
		update_squad_permission_text(multiplayer_mode, variant, network_player_indices, local_player_indices, network_player_count, is_leader);
		if (is_coop_mode)
		{
			update_coop_data_fields(multiplayer_mode, variant, network_player_indices, local_player_indices, network_player_count, is_leader);
		}
		else
		{
			update_quick_options_data_fields(multiplayer_mode, variant, network_player_indices, local_player_indices, network_player_count, is_leader);
		}
		update_map_bitmap();
		update_single_box_online_help_text();
		update_game_player_listing(multiplayer_mode, variant, network_player_indices, local_player_indices, network_player_count, is_leader);
		update_game_setup_changing();
	}

	e_campaign_id campaign_id;
	e_map_id map_id = _map_id_none;
	s_map_id const *custom_map_id = NULL;

	m_map_changed = false;
	if (user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id))
	{
		if (map_id != m_last_map_id)
		{
			m_map_changed = true;
		}

		if (map_id == _map_id_none)
		{
			match_assert(THIS_FILE, 683, custom_map_id);
			if (csmemcmp(&custom_map_id->hash, &m_last_custom_map_id.hash, sizeof(custom_map_id->hash)) != 0 ||
				wcscmp(custom_map_id->map_name, m_last_custom_map_id.map_name) != 0)
			{
				m_map_changed = true;
			}
		}

		m_last_map_id = map_id;

		if (map_id == _map_id_none && custom_map_id != NULL && !user_interface_guide_get()->has_user_created_content_privilege())
		{
			network_map_download_cancel();
			bool immediate = user_interface_squad_get_machine_count() <= 1;
			user_interface_leave_squad(immediate);
			display_error_dialog_ok_with_text(
				_user_interface_channel_gameshell_dialog,
				_ui_error_generic,
				_console_window,
				NONE,
				member_content_disabled_confirmed,
				NULL,
				NULL,
				custom_map_get_member_content_disabled_text());
		}

		if (custom_map_id != NULL)
		{
			csmemcpy(&m_last_custom_map_id, custom_map_id, sizeof(m_last_custom_map_id));
		}
		else
		{
			csmemset(&m_last_custom_map_id, 0, sizeof(m_last_custom_map_id));
		}
	}

	update_map_download_status();
	fix_teams_if_nescessary(variant);

	if (user_interface_squad_session_class_is_xbox_live())
	{
		t_xuid server = 0;
		c_panorama_favorites *favorites = user_interface_favorites_get();

		if (user_interface_squad_get_server_xuid(&server) && favorites->is_favorite(&server))
		{
			update_dedicated_server_bitmap(true);
		}
		else
		{
			update_dedicated_server_bitmap(false);
		}
	}

	update_map_download_bitmaps(network_player_indices, network_player_count);
	c_user_interface_widget::update();
}

static int __cdecl sort_network_player_indices_by_team(void const *a, void const *b)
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

void c_screen_multiplayer_pregame_lobby::post_render(rectangle2d const *window_bounds)
{
	c_screen_widget::post_render(window_bounds);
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

void c_screen_multiplayer_pregame_lobby::update_header_and_button_key(
	e_active_multiplayer_mode mode,
	s_game_variant const *variant,
	long network_player_indices[k_network_maximum_players_per_session],
	long local_player_indices[k_number_of_controllers],
	long network_player_count,
	bool is_leader)
{
	match_assert(THIS_FILE, 809, user_interface_is_active_mode_coop() == (m_flavor_items_pane_index==_pane_coop_game));

	c_text_widget *text_widget = try_and_get_nth_text_widget(_lobby_text_button_key);
	if (text_widget != NULL)
	{
		string_id header_string;

		text_widget->get_text()->set_string(L"");

		if (user_interface_squad_in_or_after_countdown())
		{
			if (is_leader)
			{
				header_string = _string_id_button_key_countdown_in_progress_cancel;
			}
			else
			{
				header_string = _string_id_button_key_countdown_in_progress;
			}
		}
		else
		{
			if (user_interface_squad_session_class_is_xbox_live())
			{
				t_xuid server = 0;

				if (user_interface_squad_get_server_xuid(&server))
				{
					text_widget->set_string_from_string_id(user_interface_favorites_get()->is_favorite(&server) ? _string_id_y_remove_favorite : _string_id_y_add_favorite);
				}
			}

			bool teams_enabled = can_change_teams(variant);
			if (is_leader)
			{
				header_string = teams_enabled ? _string_id_button_key_squad_leader_teams_enabled : _string_id_button_key_squad_leader_teams_disabled;
			}
			else
			{
				header_string = teams_enabled ? _string_id_button_key_peon_teams_enabled : _string_id_button_key_peon_teams_disabled;
			}
		}

		text_widget->append_string_from_string_id(header_string);
	}

	build_button_key_widgets();
}

void c_screen_multiplayer_pregame_lobby::update_game_start_status_text(
	e_active_multiplayer_mode mode,
	s_game_variant const *variant,
	long network_player_indices[k_network_maximum_players_per_session],
	long local_player_indices[k_number_of_controllers],
	long network_player_count,
	bool is_leader)
{
	string_id vote_result_string = _string_id_empty_string;
	string_id vote_string = _string_id_empty_string;
	bool local_player_misses_map = false;
	bool other_player_misses_map = false;
	bool new_map = false;
	e_ballot_type ballot_type;
	long kicked_player_index;
	wchar_t const *match_variant;
	wchar_t const *match_map;
	long decision = _vote_decision_none;
	long sponsor_player_index;
	short votes_for;
	short votes_against;
	short votes_pending;
	long time_remaining;
	short widget_index;

	switch (m_flavor_items_pane_index)
	{
	case _pane_multiplayer_game:
		widget_index = _lobby_text_game_start_status;
		break;
	case _pane_coop_game:
		widget_index = _lobby_text_game_start_status;
		break;
	case _pane_matchmaking_game:
		widget_index = _lobby_text_game_start_status;
		break;
	default:
		widget_index = NONE;
		break;
	}

	c_text_widget *text_widget = try_and_get_nth_text_widget(widget_index);
	c_text_widget *vote_status_text_block = try_and_get_nth_text_widget(_lobby_text_vote_status);
	c_text_widget *vote_tally_text_block = try_and_get_nth_text_widget(_lobby_text_vote_tally);
	c_text_widget *vote_countdown_text_block = try_and_get_nth_text_widget(_lobby_text_vote_countdown);

	if (text_widget != NULL)
	{
		if (!network_squad_session_get_vote_state(
			&ballot_type,
			&kicked_player_index,
			&match_variant,
			&match_map,
			&decision,
			&sponsor_player_index,
			&votes_for,
			&votes_against,
			&votes_pending,
			&time_remaining))
		{
			match_vassert(THIS_FILE, 939, false, "ballot_type && decision may be undefined");
			return;
		}

		bool no_vote = ballot_type == _ballot_type_none;

		if (no_vote && decision == _vote_decision_none)
		{
			g_last_ballot_type = _ballot_type_none;
		}

		if (!no_vote)
		{
			text_widget->set_visible(false);

			switch (ballot_type)
			{
			case _ballot_type_none:
				break;
			case _ballot_type_unknown1:
				vote_string = _string_id_current_vote_proposal_skip;
				break;
			case _ballot_type_unknown2:
				vote_string = _string_id_current_vote_proposal_rematch;
				break;
			case _ballot_type_custom_match:
				vote_string = _string_id_current_vote_proposal_match;
				break;
			case _ballot_type_boot_player:
				vote_string = _string_id_current_vote_proposal_boot;
				break;
			default:
				match_unreachable(THIS_FILE, 963);
				break;
			}

			match_assert(THIS_FILE, 966, vote_status_text_block);
			vote_status_text_block->set_string_from_string_id(vote_string);
			vote_status_text_block->set_visible(true);

			match_assert(THIS_FILE, 972, vote_tally_text_block);
			vote_tally_text_block->set_string_from_string_id(_string_id_yes_votes);
			vote_tally_text_block->set_visible(true);

			if (ballot_type != _ballot_type_none)
			{
				g_last_ballot_type = ballot_type;
				match_assert(THIS_FILE, 984, vote_countdown_text_block);
				vote_countdown_text_block->set_string_from_string_id(_string_id_vote_time_remaining);
				vote_countdown_text_block->set_visible(true);
			}
		}
		else
		{
			string_id string = _string_id_empty_string;
			wchar_t const *missing_map_text = NULL;
			e_session_game_start_status status = user_interface_get_session_game_start_status(NULL);

			text_widget->set_visible(true);
			match_assert(THIS_FILE, 996, vote_status_text_block);
			vote_status_text_block->set_visible(false);
			match_assert(THIS_FILE, 999, vote_tally_text_block);
			vote_tally_text_block->set_visible(false);
			match_assert(THIS_FILE, 1002, vote_countdown_text_block);
			vote_countdown_text_block->set_visible(false);

			if (user_interface_squad_local_map_is_precached())
			{
				m_map_download_dialog_shown = false;
			}

			switch (status)
			{
			case _session_game_start_status_need_teams:
				if (user_interface_is_active_mode_coop())
				{
					string = _string_id_coop_takes_two;
				}
				else
				{
					long maximum_teams = get_maximum_teams();
					switch (maximum_teams)
					{
					case 2:
						string = _string_id_need_2_teams;
						break;
					case 3:
						string = _string_id_need_3_teams;
						break;
					case 4:
						string = _string_id_need_4_teams;
						break;
					case 5:
						string = _string_id_need_5_teams;
						break;
					case 6:
						string = _string_id_need_6_teams;
						break;
					case 7:
						string = _string_id_need_7_teams;
						break;
					case 8:
						string = _string_id_need_8_teams;
						break;
					default:
						string = _string_id_need_2_teams;
						break;
					}
				}
				break;
			case _session_game_start_status_countdown:
				{
					long delaying_player = user_interface_squad_get_countdown_delaying_player();
					if (delaying_player != NONE)
					{
						string = user_interface_squad_is_player_leader(delaying_player) ? _string_id_countdown_canceled : _string_id_countdown_delayed_by_player;
					}
					else if (user_interface_squad_is_countdown_delayed_for_precaching())
					{
						string = user_interface_is_active_mode_coop() ? _string_id_loading_large_content : _string_id_precaching;
					}
					else
					{
						string = is_leader ? _string_id_game_start_countdown_in_progress : _string_id_game_start_countdown_in_progress_not_leader;
					}
				}
				break;
			case _session_game_start_status_not_leader:
				if (user_interface_squad_get_game_setup_changing())
				{
					string = _string_id_waiting_on_squad_leader;
				}
				else
				{
					string = user_interface_squad_is_hosted_by_server() ? _string_id_not_squad_leader : _string_id_party_leader;
				}
				break;
			default:
				if (status == _session_game_start_status_local_map_load_failure)
				{
					show_map_download_dialog();
				}
				string = get_game_start_status_string_id(status);
				if (string == _string_id_missing_content)
				{
					long map_id;

					local_player_misses_map = user_interface_squad_local_peer_failed_precaching(&map_id);
					new_map = multiplayer_map_is_new((e_map_id)map_id);
					if (!local_player_misses_map)
					{
						other_player_misses_map = true;
					}
				}
				break;
			}

			if (status == _session_game_start_status_ready)
			{
				match_assert(THIS_FILE, 1120, string == _string_id_game_start_when_you_get_off_your_ass);
				if (user_interface_squad_get_player_count() > user_interface_squad_get_best_host_estimated_maximum_player_count())
				{
					string = get_local_string_id(_lobby_string_list_general, _lobby_string_too_many_players_for_host);
				}
			}

			if (local_player_misses_map)
			{
				missing_map_text = multiplayer_map_get_missing_map_text(true, new_map);
			}
			else if (other_player_misses_map)
			{
				missing_map_text = multiplayer_map_get_missing_map_text(false, new_map);
			}

			if (missing_map_text != NULL)
			{
				text_widget->set_string(missing_map_text);
			}
			else
			{
				text_widget->set_string_from_string_id(string);
			}

			text_widget->get_text()->set_pulsate(should_strobe(status));
		}
	}

	if (decision != _vote_decision_none)
	{
		if (decision != _vote_decision_canceled)
		{
			switch (g_last_ballot_type)
			{
			case _ballot_type_none:
				vote_result_string = _string_id_current_vote_proposal_no_proposal;
				break;
			case _ballot_type_unknown1:
				if (decision == _vote_decision_passed)
				{
					vote_result_string = _string_id_skip_vote_passed;
				}
				else if (decision == _vote_decision_denied)
				{
					vote_result_string = _string_id_skip_vote_denied;
				}
				break;
			case _ballot_type_unknown2:
				if (decision == _vote_decision_passed)
				{
					vote_result_string = _string_id_rematch_vote_passed;
				}
				else if (decision == _vote_decision_denied)
				{
					vote_result_string = _string_id_rematch_vote_denied;
				}
				break;
			case _ballot_type_custom_match:
				if (decision == _vote_decision_passed)
				{
					vote_result_string = _string_id_custom_match_vote_passed;
				}
				else if (decision == _vote_decision_denied)
				{
					vote_result_string = _string_id_custom_match_vote_denied;
				}
				break;
			case _ballot_type_boot_player:
				if (decision == _vote_decision_passed)
				{
					vote_result_string = _string_id_boot_vote_passed;
				}
				else if (decision == _vote_decision_denied)
				{
					vote_result_string = _string_id_boot_vote_denied;
				}
				break;
			default:
				match_unreachable(THIS_FILE, 1208);
				break;
			}
		}
		else
		{
			vote_result_string = _string_id_vote_result_canceled;
		}

		match_assert(THIS_FILE, 1214, vote_countdown_text_block);
		vote_countdown_text_block->set_string_from_string_id(vote_result_string);
		vote_countdown_text_block->set_visible(true);
	}

	if (user_interface_squad_is_hosted_by_server())
	{
		c_text_widget *leader_text = try_and_get_nth_text_widget(_lobby_text_dedicated_server_leader);

		leader_text->set_string_from_string_id(_string_id_server_party_leader);
		update_dedicated_server_bitmap(true);

		if (user_interface_is_xbox_live_lobby())
		{
			rectangle2d bounds;

			leader_text->get_bounds(&bounds);
			bounds.y0 = k_xbox_live_not_leader_text_top;
			bounds.y1 = k_xbox_live_not_leader_text_bottom;
			leader_text->set_bounds(&bounds);
		}
	}
	else
	{
		c_text_widget *leader_text = try_and_get_nth_text_widget(_lobby_multiplayer_text_not_leader);

		leader_text->set_string_from_string_id(_string_id_party_leader);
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

void c_screen_multiplayer_pregame_lobby::update_map_bitmap()
{
	e_campaign_id campaign_id;
	e_map_id map_id;
	s_map_id const *custom_map_id;

	if (user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id))
	{
		c_bitmap_widget *bitmap_widget = NULL;
		bitmap_data *bitmap = NULL;

		if (user_interface_is_active_mode_coop())
		{
			match_assert(THIS_FILE, 1341, custom_map_id==NULL);

			s_campaign_ui_level_definition const *level = levels_get_ui_campaign_map(campaign_id, map_id);
			if (level != NULL)
			{
				if (level->bitmap.index != 0)
				{
					bitmap = bitmap_group_try_and_get_bitmap(level->bitmap.index, 0);
				}
				bitmap_widget = try_and_get_nth_bitmap_widget(_lobby_bitmap_map);
			}
		}
		else
		{
			bitmap_widget = try_and_get_nth_bitmap_widget(_lobby_bitmap_map);

			if (custom_map_id == NULL)
			{
				s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(map_id);
				if (level != NULL && level->bitmap.index != 0)
				{
					bitmap = bitmap_group_try_and_get_bitmap(level->bitmap.index, 0);
				}
			}
			else
			{
				s_multiplayer_map_level_definition level;
				if (levels_get_multiplayer_level_from_map_id(custom_map_id, &level))
				{
					bitmap = level.bitmap;
				}
			}
		}

		if (bitmap_widget != NULL)
		{
			bitmap_widget->set_bitmap(bitmap);
		}
	}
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
		match_assert(THIS_FILE, 1411, IN_RANGE(difficulty, 0, k_campaign_difficulty_levels_count));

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

void c_screen_multiplayer_pregame_lobby::update_game_player_listing(
	e_active_multiplayer_mode mode,
	s_game_variant const *variant,
	long network_player_indices[k_network_maximum_players_per_session],
	long local_player_indices[k_number_of_controllers],
	long network_player_count,
	bool is_leader)
{
	long displayed_nework_player_count = network_player_count;
	bool is_coop_mode = user_interface_is_active_mode_coop();
	short emblem_icon_index;
	short speaker_widget_index;
	c_text_widget *current_text;
	short skill_widget_index;
	short name_widget_index;
	c_bitmap_widget *player_bitmap;

	if (mode != _active_multiplayer_mode_none)
	{
		c_static_array<c_player_widget_representation, k_network_maximum_players_per_session> representations;

		for (long player_entry_index = 0; player_entry_index < network_player_count; player_entry_index++)
		{
			s_player_configuration const *player_data = user_interface_squad_get_player_data(network_player_indices[player_entry_index]);
			c_player_widget_representation &representation = representations[player_entry_index];
			e_bungienet_user bungienet_user = static_cast<e_bungienet_user>(player_data->bungienet_user_role);

			/* the cheaters of the game show only while the test for them is on */
			if (bungienet_user == k_bungienet_user_cheater && !g_cheater_test_enabled)
			{
				bungienet_user = _bungienet_user_none;
			}

			representation.clear();
			representation.set_player_name(player_data->name);
			representation.set_skill_level(player_data->displayed_skill);
			representation.set_player_appearance(&player_data->appearance);
			representation.set_bungienet_user(bungienet_user);

			if (!is_coop_mode &&
				variant != NULL &&
				variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
			{
				if (player_data->team_index >= 0 && player_data->team_index < k_multiplayer_team_count)
				{
					representation.set_team_index(player_data->team_index);
					representation.set_observer(false);
				}
				else if (player_data->team_index == _game_team_none)
				{
					representation.set_team_index(player_data->team_index);
					representation.set_observer(true);
				}
			}

			for (long i = 0; i < k_number_of_controllers; i++)
			{
				if (network_player_indices[player_entry_index] == local_player_indices[i])
				{
					match_assert(THIS_FILE, 1503, IN_RANGE(i, 0, k_number_of_controllers-1));
					e_controller_index controller = static_cast<e_controller_index>(i);
					if (m_desired_team_modes[controller].active)
					{
						representation.set_team_index(m_desired_team_modes[controller].team_index);
						representation.set_observer(m_desired_team_modes[controller].team_index == _game_team_none);

						string_id override_string;
						switch (m_desired_team_modes[controller].team_index)
						{
						case _multiplayer_team_red:
							override_string = _string_id_team0;
							break;
						case _multiplayer_team_blue:
							override_string = _string_id_team1;
							break;
						case _multiplayer_team_green:
							override_string = _string_id_team2;
							break;
						case _multiplayer_team_yellow:
							override_string = _string_id_team3;
							break;
						case _multiplayer_team_purple:
							override_string = _string_id_team4;
							break;
						case _multiplayer_team_orange:
							override_string = _string_id_team5;
							break;
						case _multiplayer_team_brown:
							override_string = _string_id_team6;
							break;
						case _multiplayer_team_grey:
							override_string = _string_id_team7;
							break;
						case _game_team_none:
							override_string = _string_id_observers;
							break;
						default:
							override_string = _string_id_empty_string;
							break;
						}
						representation.set_player_name_override(override_string);
					}
					break;
				}
			}
		}

		update_player_widgets(representations.get_elements(), network_player_count);
	}
	else
	{
		update_player_widgets(NULL, 0);
		displayed_nework_player_count = 0;
	}

	match_assert(THIS_FILE, 1541, displayed_nework_player_count<=network_player_count);

	for (long player_entry_index = 0; player_entry_index < displayed_nework_player_count; player_entry_index++)
	{
		s_player_configuration const *squad_player = user_interface_squad_get_player_data(network_player_indices[player_entry_index]);
		long player_team = NONE;
		e_controller_index local_controller = k_no_controller;
		bool is_obs = false;

		for (long i = 0; i < k_number_of_controllers; i++)
		{
			if (network_player_indices[player_entry_index] == local_player_indices[i])
			{
				match_assert(THIS_FILE, 1557, 0<=i && i<k_number_of_controllers);
				local_controller = static_cast<e_controller_index>(i);
				break;
			}
		}

		switch (m_flavor_items_pane_index)
		{
		case _pane_multiplayer_game:
			name_widget_index = static_cast<short>(player_entry_index + _lobby_multiplayer_text_player_names);
			skill_widget_index = static_cast<short>(player_entry_index + _lobby_multiplayer_text_player_skills);
			emblem_icon_index = static_cast<short>(player_entry_index + _lobby_bitmap_player_emblems);
			speaker_widget_index = static_cast<short>(player_entry_index + _lobby_bitmap_player_voices);
			break;
		case _pane_coop_game:
			name_widget_index = static_cast<short>(player_entry_index + _lobby_coop_text_player_names);
			skill_widget_index = static_cast<short>(player_entry_index + _lobby_coop_text_player_skills);
			emblem_icon_index = static_cast<short>(player_entry_index + _lobby_bitmap_player_emblems);
			speaker_widget_index = static_cast<short>(player_entry_index + _lobby_bitmap_player_voices);
			break;
		case _pane_matchmaking_game:
			name_widget_index = static_cast<short>(player_entry_index + _lobby_multiplayer_text_player_names);
			skill_widget_index = static_cast<short>(player_entry_index + _lobby_multiplayer_text_player_skills);
			emblem_icon_index = static_cast<short>(player_entry_index + _lobby_bitmap_player_emblems);
			speaker_widget_index = static_cast<short>(player_entry_index + _lobby_bitmap_player_voices);
			break;
		default:
			name_widget_index = NONE;
			skill_widget_index = NONE;
			emblem_icon_index = NONE;
			speaker_widget_index = NONE;
			break;
		}

		real_rgb_color player_colors[4];
		if (!is_coop_mode &&
			variant != NULL &&
			variant->game_engine_flags.test(_game_engine_teams_enabled_bit) &&
			squad_player->team_index >= 0 &&
			squad_player->team_index < k_multiplayer_team_count)
		{
			player_team = squad_player->team_index;
			is_obs = (player_team == _game_team_none);
		}
		network_get_player_colors(static_cast<short>(player_team), is_obs, &squad_player->appearance, player_colors);

		current_text = try_and_get_nth_text_widget(name_widget_index);
		if (current_text != NULL)
		{
			current_text->set_visible(false);
		}
		current_text = try_and_get_nth_text_widget(skill_widget_index);
		if (current_text != NULL)
		{
			current_text->set_visible(false);
		}
		player_bitmap = try_and_get_nth_bitmap_widget(emblem_icon_index);
		if (player_bitmap != NULL)
		{
			player_bitmap->set_visible(false);
		}
		player_bitmap = try_and_get_nth_bitmap_widget(speaker_widget_index);
		if (player_bitmap != NULL)
		{
			bool has_voice = false;
			bool is_talking = false;
			short sprite_frame = _voice_sprite_talking;

			has_voice = voice_player_has_voice_device(network_player_indices[player_entry_index]);
			is_talking = has_voice && voice_player_is_talking(network_player_indices[player_entry_index]);

			if (is_talking)
			{
				sprite_frame = _voice_sprite_talking;
			}
			else if (has_voice)
			{
				sprite_frame = _voice_sprite_silent;
			}
			else
			{
				sprite_frame = _voice_sprite_no_voice;
			}

			player_bitmap->set_current_sprite_frame(sprite_frame);
			player_bitmap->set_visible(true);
		}
	}

	for (long i = displayed_nework_player_count; i < k_network_maximum_players_per_session; i++)
	{
		switch (m_flavor_items_pane_index)
		{
		case _pane_multiplayer_game:
			name_widget_index = static_cast<short>(i + _lobby_multiplayer_text_player_names);
			skill_widget_index = static_cast<short>(i + _lobby_multiplayer_text_player_skills);
			emblem_icon_index = static_cast<short>(i + _lobby_bitmap_player_emblems);
			speaker_widget_index = static_cast<short>(i + _lobby_bitmap_player_voices);
			break;
		case _pane_coop_game:
			name_widget_index = static_cast<short>(i + _lobby_coop_text_player_names);
			skill_widget_index = static_cast<short>(i + _lobby_coop_text_player_skills);
			emblem_icon_index = static_cast<short>(i + _lobby_bitmap_player_emblems);
			speaker_widget_index = static_cast<short>(i + _lobby_bitmap_player_voices);
			break;
		case _pane_matchmaking_game:
			name_widget_index = static_cast<short>(i + _lobby_multiplayer_text_player_names);
			skill_widget_index = static_cast<short>(i + _lobby_multiplayer_text_player_skills);
			emblem_icon_index = static_cast<short>(i + _lobby_bitmap_player_emblems);
			speaker_widget_index = static_cast<short>(i + _lobby_bitmap_player_voices);
			break;
		default:
			name_widget_index = NONE;
			skill_widget_index = NONE;
			emblem_icon_index = NONE;
			speaker_widget_index = NONE;
			break;
		}

		set_nth_widget_of_type_visible(_widget_type_text, name_widget_index, false);
		set_nth_widget_of_type_visible(_widget_type_text, skill_widget_index, false);
		set_nth_widget_of_type_visible(_widget_type_bitmap, emblem_icon_index, false);
		set_nth_widget_of_type_visible(_widget_type_bitmap, speaker_widget_index, false);
		set_nth_widget_of_type_visible(_widget_type_hud, static_cast<short>(i), false);
	}
}

void c_screen_multiplayer_pregame_lobby::update_game_setup_changing()
{
	if (user_interface_squad_is_leader() &&
		user_interface_squad_get_game_setup_changing() &&
		!user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, _console_window))
	{
		bool in_squad_and_session = user_interface_squad_set_game_setup_changing(false);
		match_assert(THIS_FILE, 1725, in_squad_and_session);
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

bool c_screen_multiplayer_pregame_lobby::handle_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 1881, event!=NULL);

	if (user_interface_squad_exists() &&
		!user_interface_active_on_channel_in_any_window(_user_interface_channel_game_error))
	{
		if (user_interface_controller_is_player_profile_valid(event->controller))
		{
			switch (event->type)
			{
			case _event_type_button_press:
				switch (event->component)
				{
				case _controller_component_button_b:
				case _controller_component_button_back:
					if (m_desired_team_modes[event->controller].active)
					{
						m_desired_team_modes[event->controller].active = false;
						m_desired_team_modes[event->controller].team_index = NONE;
					}
					else if (user_interface_squad_is_leader() && user_interface_squad_in_or_after_countdown())
					{
						delay_or_cancel_countdown_if_running(event->controller);
					}
					else
					{
						user_backing_out(event->controller);
					}
					handled = true;
					break;
				case _controller_component_button_a:
				case _controller_component_button_start:
					if (m_desired_team_modes[event->controller].active)
					{
						toggle_change_teams_mode_for_controller(event->controller, false);
						handled = true;
					}
					else if (user_interface_squad_in_or_after_countdown())
					{
						start_game(event->controller);
					}
					break;
				case _controller_component_button_x:
					if (m_desired_team_modes[event->controller].active)
					{
						toggle_change_teams_mode_for_controller(event->controller, false);
						handled = true;
					}
					else if (user_interface_squad_in_or_after_countdown() &&
						user_interface_squad_stop_countdown_timer(event->controller, get_initial_countdown_timer()))
					{
						handled = true;
					}
					else
					{
						m_last_focused_widget = get_focused_widget(NULL);
						set_focus(_user_interface_focus_controller, true);
						toggle_change_teams_mode_for_controller(event->controller, true);
						handled = true;
					}
					break;
				case _controller_component_button_y:
					if (user_interface_squad_session_class_is_xbox_live() && user_interface_squad_is_dedicated())
					{
						t_xuid server = 0;

						if (user_interface_squad_get_server_xuid(&server))
						{
							user_interface_change_favorite(&server);
						}
					}
					handled = true;
					break;
				case _controller_component_button_white:
					display_previous_game_statistics(event->controller);
					break;
				default:
					break;
				}
				break;
			case _event_type_tab_up:
				if (m_desired_team_modes[event->controller].active)
				{
					handled = true;
				}
				else
				{
					c_user_interface_widget *focused_widget = get_focused_widget(NULL);

					if (focused_widget == &m_find_game_button)
					{
						if (m_start_game_button.get_visible())
						{
							transfer_focus_to_child(&m_start_game_button);
						}
					}
					else if (focused_widget == &m_player_list_button)
					{
						if (m_game_setup_button.get_visible())
						{
							transfer_focus_to_child(&m_game_setup_button);
						}
					}
					else if (focused_widget == &m_start_game_button)
					{
						if (m_text_chat_allowed)
						{
							transfer_focus_to_child(&m_text_entry);
						}
					}
					else if (focused_widget == &m_game_setup_button)
					{
						if (m_text_chat_allowed)
						{
							transfer_focus_to_child(&m_text_entry);
						}
					}
					else if (focused_widget == &m_text_entry)
					{
						if (m_player_list_button.get_visible() && m_player_list_button.can_handle_events())
						{
							transfer_focus_to_child(&m_player_list_button);
						}
						else if (m_game_setup_button.get_visible())
						{
							transfer_focus_to_child(&m_game_setup_button);
						}
					}
					else if (!m_text_chat_allowed)
					{
						if (m_player_list_button.get_visible() && m_player_list_button.can_handle_events())
						{
							transfer_focus_to_child(&m_player_list_button);
						}
						else if (m_game_setup_button.get_visible())
						{
							transfer_focus_to_child(&m_game_setup_button);
						}
					}
					else
					{
						transfer_focus_to_child(&m_text_entry);
					}
					handled = true;
				}
				break;
			case _event_type_tab_left:
				if (m_desired_team_modes[event->controller].active)
				{
					change_desired_team_for_controller(event->controller, -1);
					handled = true;
				}
				else if (get_focused_widget(NULL) == &m_text_entry &&
					(!m_player_list_button.get_visible() || !m_player_list_button.can_handle_events()))
				{
					transfer_focus_to_child(&m_game_setup_button);
				}
				else if (m_text_chat_allowed)
				{
					transfer_focus_to_child(&m_text_entry);
				}
				break;
			case _event_type_tab_right:
				if (m_desired_team_modes[event->controller].active)
				{
					change_desired_team_for_controller(event->controller, 1);
					handled = true;
				}
				else if (m_text_chat_allowed)
				{
					transfer_focus_to_child(&m_text_entry);
				}
				break;
			case _event_type_tab_down:
				if (m_desired_team_modes[event->controller].active)
				{
					handled = true;
				}
				else
				{
					c_user_interface_widget *focused_widget = get_focused_widget(NULL);

					if (focused_widget == &m_start_game_button)
					{
						if (m_find_game_button.get_visible())
						{
							transfer_focus_to_child(&m_find_game_button);
						}
						else if (m_text_chat_allowed)
						{
							transfer_focus_to_child(&m_text_entry);
						}
					}
					else if (focused_widget == &m_game_setup_button)
					{
						if (m_player_list_button.get_visible() && m_player_list_button.can_handle_events())
						{
							transfer_focus_to_child(&m_player_list_button);
						}
						else if (m_text_chat_allowed)
						{
							transfer_focus_to_child(&m_text_entry);
						}
					}
					else if (focused_widget == &m_find_game_button || focused_widget == &m_player_list_button)
					{
						if (m_text_chat_allowed)
						{
							transfer_focus_to_child(&m_text_entry);
						}
					}
					else if (focused_widget == &m_text_entry && m_text_chat_allowed)
					{
						if (m_game_setup_button.get_visible())
						{
							transfer_focus_to_child(&m_game_setup_button);
						}
					}
					else if (!m_text_chat_allowed)
					{
						if (m_player_list_button.get_visible() && m_player_list_button.can_handle_events())
						{
							transfer_focus_to_child(&m_player_list_button);
						}
						else if (m_game_setup_button.get_visible())
						{
							transfer_focus_to_child(&m_game_setup_button);
						}
					}
					else
					{
						transfer_focus_to_child(&m_text_entry);
					}
					handled = true;
				}
				break;
			case _event_type_mouse_click:
				handled = handle_text_chat_mouse_event(event);
				if (m_text_chat_allowed && m_text_entry.has_focus())
				{
					m_text_entry.set_focus(_user_interface_focus_controller, false);
					set_focus(_user_interface_focus_controller, true);
				}
				break;
			case _event_type_character:
				if (event->component == k_tab_key_code)
				{
					display_previous_game_statistics(event->controller);
				}
				break;
			case _event_type_automation:
				handled = handle_automation_event(event);
				break;
			default:
				break;
			}
		}
		else
		{
			handled = true;
			if (event->type == _event_type_button_press)
			{
				switch (event->component)
				{
				case _controller_component_button_a:
				case _controller_component_button_start:
					{
						bool can_sign_in = current_game_can_accept_another_player() &&
							!user_interface_squad_in_or_after_countdown() &&
							user_interface_get_session_game_mode() == _session_game_mode_pregame;
						if (can_sign_in)
						{
							bool online = online_connection_established();
							user_interface_controller_sign_in(event->controller, online);
						}
						else
						{
							user_interface_play_sound(_user_interface_sound_effect_error);
						}
					}
					break;
				default:
					break;
				}
			}
		}

		if (!handled)
		{
			handled = c_screen_widget::handle_event(event);
		}
	}
	else
	{
		handled = true;
	}

	return handled;
}

bool c_screen_multiplayer_pregame_lobby::handle_text_chat_mouse_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_mouse_click && m_text_chat_allowed)
	{
		point2d cursor = { 0 };

		user_interface_get_cursor_position(&cursor);

		c_user_interface_widget *scroll_up = m_special_widgets[_special_widget_text_chat_scroll_up];
		if (scroll_up != NULL && scroll_up->point_in_unprojected_bounds(&cursor))
		{
			event->type = _event_type_scroll_up;
			handled = true;
		}

		c_user_interface_widget *scroll_down = m_special_widgets[_special_widget_text_chat_scroll_down];
		if (!handled && scroll_down != NULL && scroll_down->point_in_unprojected_bounds(&cursor))
		{
			event->type = _event_type_scroll_down;
			handled = true;
		}

		if (handled)
		{
			m_text_entry.handle_event(event);
		}

		return handled;
	}

	return false;
}

bool c_screen_multiplayer_pregame_lobby::handle_automation_event(s_event_record *event)
{
	bool handled = false;
	bool is_leader = user_interface_squad_is_leader();

	match_assert(THIS_FILE, 2220, event!=NULL);
	match_assert(THIS_FILE, 2221, event->type==_event_type_automation);

	if (!user_interface_squad_in_or_after_countdown())
	{
		s_game_variant const *variant = user_interface_game_settings_get_game_variant();
		bool teams_enabled = variant != NULL ? variant->game_engine_flags.test(_game_engine_teams_enabled_bit) : false;
		if (teams_enabled)
		{
			for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
				controller != k_no_controller;
				controller = user_interface_controller_get_next_controller(controller))
			{
				long player_index = user_interface_squad_get_player_at_local_controller(controller);
				if (player_index != NONE && user_interface_squad_is_player_valid(player_index))
				{
					long desired_team = user_interface_get_automation_desired_team_index_for_controller(controller);
					if (desired_team == NONE)
					{
						desired_team = (player_index & 1) != 0 ? 1 : 0;
					}
					user_interface_controller_set_desired_team_index(controller, desired_team);
					user_interface_controller_update_network_properties(controller);
				}
			}
		}

		switch (event->event_value)
		{
		case _automation_mode_splitscreen_multiplayer:
			{
				s_event_record simulated_event;
				csmemcpy(&simulated_event, event, sizeof(s_event_record));
				simulated_event.type = _event_type_button_press;
				button_clicked(&simulated_event, _lobby_button_start_game);
			}
			break;
		case _automation_mode_system_link_auto:
		case _automation_mode_system_link_auto_host:
		case _automation_mode_system_link_auto_join:
		case _automation_mode_system_link_manual:
		case _automation_mode_xbox_live_auto:
		case _automation_mode_xbox_live_auto_host:
		case _automation_mode_xbox_live_auto_join:
		case _automation_mode_xbox_live_manual:
		case _automation_mode_matchmaking:
			{
				bool can_proceed = true;
				long desired_local_player_count = user_interface_get_automation_desired_local_user_count();
				long desired_network_player_count = user_interface_get_automation_desired_network_game_player_count();

				if (can_proceed)
				{
					if (can_proceed && desired_local_player_count > desired_network_player_count)
					{
						NETWORK_EVENT(_network_event_level_error, (
							"matchmaking:automation: bad automation settings, desired local player > network player count ([%d]/[%d])",
							desired_local_player_count,
							desired_network_player_count));
						can_proceed = false;
					}
					if (can_proceed && desired_network_player_count > k_network_maximum_players_per_session)
					{
						NETWORK_EVENT(_network_event_level_error, (
							"matchmaking:automation: bad automation settings, desired network player count too large ([%d])",
							desired_network_player_count));
						can_proceed = false;
					}
				}

				if (can_proceed && is_leader && event->event_value == _automation_mode_matchmaking && desired_local_player_count < desired_network_player_count)
				{
					if (!m_automation_gathering &&
						!user_interface_join_squad_active() &&
						user_interface_squad_get_player_count() < desired_network_player_count)
					{
						s_transport_secure_address local_secure_address;
						bool have_local_address = transport_secure_address_get(&local_secure_address, NULL);

						if (!m_available_squads_initialized)
						{
							user_interface_available_squads_initialize(true, NULL);
							m_available_squads_initialized = true;
						}

						long squad_index = user_interface_available_squads_iterate(m_last_available_squad_index);
						while (squad_index != NONE)
						{
							s_network_squad_status_data const *status = user_interface_available_squad_get_status(squad_index);
							s_available_session *session = user_interface_available_squad_get(squad_index);
							if (session != NULL && session->connect_established && session->status_data_valid)
							{
								bool suitable = true;
								if (!network_build_is_compatible(status->executable_type, status->executable_version, status->compatible_version))
								{
									suitable = false;
								}
								if (!have_local_address || transport_secure_address_compare(&status->host_address, &local_secure_address))
								{
									suitable = false;
								}
								if (status->open_public_slot_count + status->current_public_players != desired_network_player_count)
								{
									suitable = false;
								}
								if (status->open_public_slot_count < desired_local_player_count)
								{
									suitable = false;
								}
								if (suitable)
								{
									user_interface_join_available_squad(squad_index, event->controller);
									m_last_available_squad_index = squad_index;
									break;
								}
							}
							squad_index = user_interface_available_squads_iterate(squad_index);
						}

						if (squad_index == NONE)
						{
							if (user_interface_available_squads_is_search_complete())
							{
								NETWORK_EVENT(_network_event_level_message, (
									"matchmaking:automation: failed to find squad gathering %d players (we have %d local players) ... switching to gathering",
									desired_network_player_count,
									desired_local_player_count));
								m_automation_gathering = true;
								m_automation_gather_start_time = network_time_get();
							}
						}
					}

					if (m_automation_gathering && network_time_since(m_automation_gather_start_time) >= k_automation_gather_timeout_milliseconds)
					{
						NETWORK_EVENT(_network_event_level_message, (
							"matchmaking:automation: failed to gather squad of %d players (currently have %d players) ... switching to searching",
							desired_network_player_count,
							user_interface_squad_get_player_count()));
						m_automation_gathering = false;
					}

					if (m_automation_gathering)
					{
						if (m_available_squads_initialized)
						{
							user_interface_available_squads_dispose();
							m_available_squads_initialized = false;
						}

						if (user_interface_squad_get_maximum_player_count() != desired_network_player_count)
						{
							if (!user_interface_squad_set_maximum_player_count(desired_network_player_count))
							{
								NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: failed to set maximum player count"));
								can_proceed = false;
							}
						}

						if (user_interface_squad_get_player_count() > desired_network_player_count)
						{
							long players_to_boot = user_interface_squad_get_player_count() - desired_network_player_count;
							match_assert(THIS_FILE, 2435, players_to_boot>0);

							for (long i = 0; i < k_network_maximum_players_per_session; i++)
							{
								if (user_interface_squad_is_player_valid(i) &&
									!user_interface_squad_is_local_player(i) &&
									user_interface_squad_boot_player(i))
								{
									players_to_boot--;
									if (players_to_boot == 0)
									{
										break;
									}
								}
							}

							if (players_to_boot > 0)
							{
								NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: failed boot enough players"));
								can_proceed = false;
							}
						}
					}
				}

				if (can_proceed && is_leader)
				{
					s_game_variant variant;
					build_default_game_variant(&variant, user_interface_get_automation_variant_type());
					if (user_interface_game_settings_set_game_variant(&variant))
					{
						e_map_id map_id = user_interface_get_automation_variant_map_id();
						if (!user_interface_game_settings_set_map(_campaign_id_none, map_id))
						{
							NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: failed to set mp map to the desired one"));
							can_proceed = false;
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: failed to set variant to the desired one"));
						can_proceed = false;
					}
				}

				if (can_proceed && is_leader)
				{
					bool ready_to_start = false;
					wchar_t const *desired_session_name = user_interface_get_automation_desired_network_session_name();
					if (desired_session_name == NULL || desired_session_name[0] == L'\0')
					{
						NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: desired session name was not specified"));
						can_proceed = false;
					}
					else if (!user_interface_set_squad_name(NULL, desired_session_name))
					{
						NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: failed to set desired session name"));
						can_proceed = false;
					}

					if (can_proceed)
					{
						if (event->event_value == _automation_mode_matchmaking)
						{
							match_vassert(THIS_FILE, 2509, 0, "0 && \"code removal in progress\"");
						}
						else if (event->event_value == _automation_mode_system_link_manual ||
							event->event_value == _automation_mode_system_link_auto_join ||
							event->event_value == _automation_mode_xbox_live_manual ||
							event->event_value == _automation_mode_xbox_live_auto_join)
						{
						}
						else
						{
							long network_count = 0;
							long local_count = 0;
							for (long i = 0; i < k_network_maximum_players_per_session; i++)
							{
								if (user_interface_squad_is_player_valid(i))
								{
									if (user_interface_squad_is_local_player(i))
									{
										local_count++;
									}
									network_count++;
								}
							}

							if (local_count < desired_local_player_count)
							{
								NETWORK_EVENT(_network_event_level_error, (
									"matchmaking:automation: not enough local players to start the game ([%d]/[%d])",
									local_count,
									desired_local_player_count));
							}
							else if (network_count < desired_network_player_count)
							{
								NETWORK_EVENT(_network_event_level_error, (
									"matchmaking:automation: not enough network players to start the game ([%d]/[%d])",
									network_count,
									desired_network_player_count));
							}
							else
							{
								switch (user_interface_get_session_game_start_status(NULL))
								{
								case _session_game_start_status_no_map_selected:
									{
										NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: can't start game, no map selected"));
										ready_to_start = false;
									}
									break;
								case _session_game_start_status_map_load_failure:
									{
										NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: can't start game, map load failed"));
										ready_to_start = false;
									}
									break;
								case _session_game_start_status_need_teams:
									{
										NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: can't start game, need teams"));
										ready_to_start = false;
									}
									break;
								case _session_game_start_status_not_leader:
									{
										NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: can't start game, not leader"));
										ready_to_start = false;
									}
									break;
								case _session_game_start_status_join_in_progress:
								case _session_game_start_status_countdown:
									ready_to_start = false;
									break;
								default:
									ready_to_start = true;
									break;
								}
							}
						}
					}

					if (ready_to_start)
					{
						s_event_record simulated_event;
						csmemcpy(&simulated_event, event, sizeof(s_event_record));
						simulated_event.type = _event_type_button_press;
						button_clicked(&simulated_event, _lobby_button_start_game);
					}
				}
			}
			break;
		default:
			console_printf("unhandled automation type");
			break;
		}
	}

	return handled;
}

void c_screen_multiplayer_pregame_lobby::toggle_change_teams_mode_for_controller(e_controller_index controller_index, bool active)
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();
	match_assert(THIS_FILE, 2622, 0<=controller_index && controller_index<k_number_of_controllers);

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

void c_screen_multiplayer_pregame_lobby::change_desired_team_for_controller(e_controller_index controller_index, long direction)
{
	match_assert(THIS_FILE, 2664, 0<=controller_index && controller_index<k_number_of_controllers);

	if (m_desired_team_modes[controller_index].active)
	{
		long new_team = m_desired_team_modes[controller_index].team_index + direction;
		long total_teams = get_maximum_teams();
		s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();
		long min_team_index = 0;

		if (game_variant != NULL && game_variant->game_engine_flags.test(_game_engine_observers_bit))
		{
			min_team_index = NONE;
		}

		if (new_team < min_team_index)
		{
			new_team = total_teams - 1;
		}
		else if (new_team >= total_teams)
		{
			new_team = min_team_index;
		}

		m_desired_team_modes[controller_index].team_index = static_cast<short>(new_team);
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

void c_screen_multiplayer_pregame_lobby::update_text_chat()
{
	if (m_text_chat_allowed)
	{
		c_text_widget *text_widget = NULL;

		if (!get_current_animation_transitioning_out())
		{
			switch (m_flavor_items_pane_index)
			{
			case _pane_multiplayer_game:
				text_widget = try_and_get_nth_text_widget(_lobby_text_text_chat_log);
				break;
			case _pane_coop_game:
				text_widget = try_and_get_nth_text_widget(_lobby_coop_text_text_chat_log);
				break;
			case _pane_matchmaking_game:
				text_widget = try_and_get_nth_text_widget(_lobby_text_text_chat_log);
				break;
			}
		}

		user_interface_get_text_chat_receiver()->set_line_count(k_text_chat_line_count);
		user_interface_get_text_chat_receiver()->update();

		string_id notification = user_interface_get_text_chat_receiver()->get_and_clear_notification();
		if (notification != _string_id_invalid)
		{
			c_text_widget *text_block = try_and_get_nth_text_widget(_lobby_text_vote_status);
			match_assert(THIS_FILE, 2734, text_block);
			text_block->set_string_from_string_id(notification);
			text_block->set_visible(false);
			user_interface_get_text_chat_receiver()->add_notification(text_block->get_text()->get_string());
		}

		if (text_widget != NULL)
		{
			user_interface_get_text_chat_receiver()->update_text_widget(&m_text_chat_log);
			text_widget->set_visible(false);
		}

		if (m_text_chat_message_entered)
		{
			m_text_entry.get_text()->set_string(m_text_chat_message);
			m_text_entry.send();
			m_text_entry.clear();
			m_text_chat_message_entered = false;
		}

		if (m_text_entry.has_focus())
		{
			bool ime_composing = c_ime_interface::exists() ? c_ime_interface::get()->is_composing() : true;

			if (!ime_composing && c_ime_interface::exists())
			{
				c_ime_interface::get()->activate(get_channel(), get_render_window());
			}
		}
	}
}

c_user_interface_widget *c_screen_multiplayer_pregame_lobby::get_focused_widget(c_user_interface_widget *default_widget)
{
	if (m_start_game_button.has_focus())
	{
		return &m_start_game_button;
	}

	if (m_game_setup_button.has_focus())
	{
		return &m_game_setup_button;
	}

	if (m_find_game_button.has_focus())
	{
		return &m_find_game_button;
	}

	if (m_player_list_button.has_focus())
	{
		return &m_player_list_button;
	}

	if (m_text_chat_allowed && m_text_entry.has_focus())
	{
		return &m_text_entry;
	}

	return default_widget;
}

void c_screen_multiplayer_pregame_lobby::update_buttons()
{
	if (!get_current_animation_transitioning_out())
	{
		bool leader = user_interface_squad_is_leader();
		bool buttons_enabled = !anyone_is_changing_teams() && !user_interface_squad_in_or_after_countdown();
		c_text_widget *text_widget = NULL;

		switch (m_flavor_items_pane_index)
		{
		case _pane_multiplayer_game:
			text_widget = try_and_get_nth_text_widget(_lobby_multiplayer_text_not_leader);
			break;
		case _pane_coop_game:
			text_widget = try_and_get_nth_text_widget(_lobby_coop_text_not_leader);
			break;
		case _pane_matchmaking_game:
			text_widget = try_and_get_nth_text_widget(_lobby_multiplayer_text_not_leader);
			break;
		default:
			break;
		}

		if (text_widget != NULL && user_interface_is_xbox_live_lobby())
		{
			rectangle2d bounds;

			text_widget->get_bounds(&bounds);
			bounds.y0 = k_xbox_live_not_leader_text_top;
			bounds.y1 = k_xbox_live_not_leader_text_bottom;
			text_widget->set_bounds(&bounds);
		}

		if (user_interface_is_xbox_live_lobby())
		{
			m_player_list_button.set_visible(true);
			m_player_list_button.set_accepts_events(user_interface_squad_get_player_count() > 1);
			if (user_interface_squad_is_leader())
			{
				m_player_list_button.set_bounds(&m_player_list_button_bounds);
			}
			else
			{
				m_player_list_button.set_bounds(&m_start_game_button_bounds);
			}
		}
		else
		{
			m_player_list_button.set_visible(false);
			m_player_list_button.set_accepts_events(false);
		}

		if (leader)
		{
			m_start_game_button.set_visible(true);
			m_game_setup_button.set_visible(true);
			if (user_interface_is_xbox_live_lobby() && user_interface_squad_is_leader())
			{
				m_find_game_button.set_visible(true);
			}
			else
			{
				m_find_game_button.set_visible(false);
			}
			m_start_game_button.set_accepts_events(true);
			m_game_setup_button.set_accepts_events(true);
			m_find_game_button.set_accepts_events(true);
			if (text_widget != NULL)
			{
				text_widget->set_visible(false);
			}

			c_user_interface_widget *focused_widget = get_focused_widget(NULL);
			if (focused_widget != NULL && !focused_widget->can_handle_events())
			{
				focused_widget->set_focus(_user_interface_focus_controller, false);
				match_assert(THIS_FILE, 2867, m_start_game_button.can_handle_events());
				m_start_game_button.set_focus(_user_interface_focus_controller, true);
			}
		}
		else
		{
			m_start_game_button.set_visible(false);
			m_game_setup_button.set_visible(false);
			m_find_game_button.set_visible(false);
			m_start_game_button.set_accepts_events(false);
			m_game_setup_button.set_accepts_events(false);
			m_find_game_button.set_accepts_events(false);
			if (text_widget != NULL)
			{
				text_widget->set_visible(true);
			}

			c_user_interface_widget *focused_widget = get_focused_widget(NULL);
			if (focused_widget != NULL && !focused_widget->can_handle_events())
			{
				focused_widget->set_focus(_user_interface_focus_controller, false);
				set_focus(_user_interface_focus_controller, true);
			}
		}

		if (buttons_enabled != m_buttons_were_enabled)
		{
			if (user_interface_squad_is_leader())
			{
				if (buttons_enabled)
				{
					transfer_focus_to_child(m_last_focused_widget);
				}
			}
			else if (buttons_enabled && m_last_focused_widget != NULL)
			{
				transfer_focus_to_child(m_last_focused_widget);
			}
			else
			{
				if (!buttons_enabled)
				{
					if (m_text_chat_allowed && m_text_entry.has_focus())
					{
						m_last_focused_widget = &m_text_entry;
					}
					else
					{
						m_last_focused_widget = NULL;
					}
				}

				if (!m_text_entry.has_focus())
				{
					set_focus(_user_interface_focus_controller, true);
				}
			}

			m_buttons_were_enabled = buttons_enabled;
		}
	}
}

void c_screen_multiplayer_pregame_lobby::update_map_download_bitmaps(long network_player_indices[], long network_player_count)
{
	for (long i = 0; i < k_network_maximum_players_per_session; i++)
	{
		c_bitmap_widget *bitmap_widget = try_and_get_nth_bitmap_widget(i + _lobby_bitmap_map_downloads);
		if (bitmap_widget != NULL)
		{
			bitmap_widget->set_visible(false);
		}
	}

	for (long i = 0; i < network_player_count; i++)
	{
		long player_index = network_player_indices[i];
		long sprite;

		if (user_interface_squad_is_player_valid(player_index) && user_interface_squad_is_player_downloading_map(player_index))
		{
			sprite = m_map_download_bitmap_sprite;
		}
		else
		{
			sprite = 0;
		}

		c_bitmap_widget *bitmap_widget = try_and_get_nth_bitmap_widget(i + _lobby_bitmap_map_downloads);
		if (bitmap_widget != NULL)
		{
			bitmap_widget->set_visible(true);
			bitmap_widget->set_current_sprite_frame((short)sprite);
		}
	}

	m_map_download_bitmap_frames++;
	if (m_map_download_bitmap_frames >= k_map_download_bitmap_frames_per_sprite)
	{
		m_map_download_bitmap_sprite++;
		if (m_map_download_bitmap_sprite > k_map_download_bitmap_last_sprite)
		{
			m_map_download_bitmap_sprite = k_map_download_bitmap_first_sprite;
		}
		m_map_download_bitmap_frames = 0;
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

void c_screen_multiplayer_pregame_lobby::fix_teams_if_nescessary(s_game_variant const *variant)
{
	if (m_last_could_change_teams != can_change_teams(variant))
	{
		for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
			controller != k_no_controller;
			controller = user_interface_controller_get_next_controller(controller))
		{
			long max_teams = 1;
			if (variant != NULL && variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
			{
				if (variant->maximum_allowable_teams == 0)
				{
					max_teams = k_multiplayer_team_count;
				}
				else
				{
					max_teams = variant->maximum_allowable_teams;
				}
			}
			m_desired_team_modes[controller].team_index = static_cast<short>(user_interface_controller_get_desired_team_index(controller) % max_teams);
			toggle_change_teams_mode_for_controller(controller, false);
		}
	}
	m_last_could_change_teams = can_change_teams(variant);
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

void c_screen_multiplayer_pregame_lobby::map_download_dialog_closed()
{
	match_assert(THIS_FILE, 3223, the_lobby);

	if (the_lobby != NULL)
	{
		the_lobby->m_map_download_dialog_shown = false;
	}
}

bool c_screen_multiplayer_pregame_lobby::map_download_dialog_update(c_screen_error_dialog *dialog, e_ui_error error)
{
	if (the_lobby->m_map_changed)
	{
		map_download_dialog_closed();
		return true;
	}

	return false;
}

void c_screen_multiplayer_pregame_lobby::show_map_download_dialog()
{
	if (!user_interface_squad_is_leader() && !m_map_download_dialog_shown)
	{
		m_map_download_dialog_shown = true;

		switch (user_interface_squad_get_map_download_status())
		{
		case _squad_map_download_status_available:
			{
				wchar_t message[512];
				c_static_wchar_string<512> leader_name;

				parse_squad_leader_string(_unicode_utf32_identifier_character, &leader_name);
				csnzprintf(message, NUMBEROF(message), custom_map_get_download_confirmation_text(), leader_name.get_string(), leader_name.get_string());
				display_error_dialog_ok_cancel_with_text(
					_user_interface_channel_gameshell_dialog,
					_ui_error_want_to_download_map,
					_console_window,
					NONE,
					map_download_confirmed,
					map_download_declined,
					map_download_dialog_update,
					NULL,
					NULL,
					message);
			}
			break;
		case _squad_map_download_status_not_xbox_live:
			display_error_dialog_ok(_user_interface_channel_gameshell_dialog, _ui_error_lan_fail_download_map, _console_window, NONE, map_download_declined, NULL);
			break;
		case _squad_map_download_status_no_multiplayer_privilege:
			display_error_dialog_ok(_user_interface_channel_gameshell_dialog, _ui_error_not_gold_no_map_download, _console_window, NONE, map_download_declined, NULL);
			break;
		case _squad_map_download_status_in_game:
			display_error_dialog_ok(_user_interface_channel_gameshell_dialog, _ui_error_map_download_in_game, _console_window, NONE, map_download_declined, NULL);
			break;
		case _squad_map_download_status_map_name_not_verified:
			m_map_download_dialog_shown = false;
			break;
		case _squad_map_download_status_map_name_rejected:
			display_error_dialog_ok(_user_interface_channel_gameshell_dialog, (e_ui_error)_ui_error_custom_map_name_refused, _console_window, NONE, map_download_declined, NULL);
			break;
		case _squad_map_download_status_no_custom_map:
			display_error_dialog_ok(_user_interface_channel_gameshell_dialog, _ui_error_map_missing, _console_window, NONE, map_download_declined, NULL);
			break;
		default:
			match_unreachable(THIS_FILE, 3317);
			break;
		}
	}
}

void c_screen_multiplayer_pregame_lobby::update_map_download_status()
{
	e_ui_error error = _ui_error_none;

	switch (network_map_download_get_status())
	{
	case _map_download_result_in_progress:
	case _map_download_result_success:
		break;
	case _map_download_result_connection_lost:
	case _map_download_result_internal_error:
		error = _ui_error_map_download_connection_lost;
		break;
	case _map_download_result_file_exists:
		error = _ui_error_map_download_collision;
		break;
	case _map_download_result_file_error:
	case _map_download_result_map_invalid:
	case _map_download_result_path_error:
		error = _ui_error_map_download_disk_write_error;
		break;
	case _map_download_result_cancelled:
		network_map_download_clear_status();
		break;
	default:
		match_assert(THIS_FILE, 3357, false);
		network_map_download_clear_status();
		break;
	}

	if (error != _ui_error_none)
	{
		if (error == _ui_error_map_download_collision)
		{
			display_error_dialog_ok_cancel(
				_user_interface_channel_gameshell_dialog,
				error,
				_console_window,
				NONE,
				map_download_overwrite_confirmed,
				map_download_declined,
				NULL);
		}
		else
		{
			display_error_dialog_ok(_user_interface_channel_gameshell_dialog, error, _console_window, NONE, map_download_error_confirmed, NULL);
		}
		network_map_download_clear_status();
	}

	c_text_widget *text_widget = try_and_get_nth_text_widget(_lobby_text_map_download_status);
	if (text_widget != NULL)
	{
		long progress = network_map_download_get_progress();
		wchar_t message[512];
		c_static_wchar_string<512> leader_name;

		parse_squad_leader_string(_unicode_utf32_identifier_character, &leader_name);
		csnzprintf(message, NUMBEROF(message), custom_map_get_download_progress_text(), leader_name.get_string(), progress);
		text_widget->set_string(message);
		text_widget->set_visible(progress > 0 && progress < 100);
	}
}

static bool current_map_and_game_valid()
{
	bool valid = false;
	e_campaign_id campaign_id;
	e_map_id map_id;
	s_map_id const *custom_map_id = NULL;
	s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();
	bool map_valid = user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id);

	if (map_valid && game_variant != NULL)
	{
		if (campaign_id != _campaign_id_none)
		{
			valid = true;
		}
		else if (game_variant->game_engine_index >= _game_engine_type_ctf && game_variant->game_engine_index <= _game_engine_type_assault)
		{
			valid = true;
		}
	}

	return valid;
}

static bool set_default_map_and_game()
{
	bool result = true;

	switch (user_interface_get_active_multiplayer_mode())
	{
	case _active_multiplayer_mode_splitscreen_custom:
	case _active_multiplayer_mode_system_link_custom:
	case _active_multiplayer_mode_xbox_live_custom:
		result = user_interface_game_settings_restore_preferred_map_and_game();
		break;
	default:
		break;
	}

	return result;
}

static long get_maximum_teams()
{
	long maximum_teams = 1;

	if (current_map_and_game_valid())
	{
		s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();
		e_campaign_id campaign_id;
		e_map_id map_id;
		s_map_id const *custom_map_id;

		user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id);

		if (custom_map_id == NULL)
		{
			s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(map_id);
			if (level != NULL &&
				game_variant->game_engine_index >= _game_engine_type_ctf &&
				game_variant->game_engine_index <= _game_engine_type_assault)
			{
				maximum_teams = level->maximum_teams[game_variant->game_engine_index];
			}
		}
		else
		{
			s_multiplayer_map_level_definition level;
			if (levels_get_multiplayer_level_from_map_id(custom_map_id, &level) &&
				game_variant->game_engine_index >= _game_engine_type_ctf &&
				game_variant->game_engine_index <= _game_engine_type_assault)
			{
				maximum_teams = level.maximum_teams[game_variant->game_engine_index];
			}
		}
	}

	maximum_teams = MAX(maximum_teams, 1);
	return maximum_teams;
}

static bool should_strobe(e_session_game_start_status status)
{
	bool strobe = false;

	switch (status)
	{
	case _session_game_start_status_no_map_selected:
	case _session_game_start_status_map_load_failure:
	case _session_game_start_status_local_map_load_failure:
	case _session_game_start_status_need_teams:
	case _session_game_start_status_not_in_squad:
	case _session_game_start_status_invalid_hopper:
	case _session_game_start_status_levels_not_found:
	case _session_game_start_status_level_spread_exceeded:
	case _session_game_start_status_squad_too_small:
	case _session_game_start_status_squad_too_large:
	case _session_game_start_status_players_without_clan:
	case _session_game_start_status_players_of_different_clan:
	case _session_game_start_status_host_bandwidth_low:
	case _session_game_start_status_missing_content:
	case _session_game_start_status_guest_not_allowed:
	case _session_game_start_status_bn_user_restriction:
		strobe = true;
		break;
	default:
		break;
	}

	return strobe;
}

static void user_backing_out(e_controller_index controller_index)
{
	long machine_count = user_interface_squad_get_machine_count();

	if (machine_count > 1)
	{
		if (user_interface_squad_is_leader())
		{
			sign_out_choose_new_party_leader(controller_index, machine_count == 2);
		}
		else
		{
			delay_or_cancel_countdown_if_running(controller_index);
			sign_out_confirm(controller_index);
		}
	}
	else
	{
		sign_out_now(controller_index);
	}
}

static void delay_or_cancel_countdown_if_running(e_controller_index controller_index)
{
	user_interface_squad_stop_countdown_timer(controller_index, get_initial_countdown_timer());
}

static void sign_out_now(e_controller_index controller_index)
{
	network_map_download_cancel();
	user_interface_leave_squad_and_show_progress(controller_index);
}

static void sign_out_confirm(e_controller_index controller_index)
{
	display_confirmation_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		FLAG(controller_index),
		&sign_out_confirmed,
		_ui_error_confirm_leave_lobby);
}

static void sign_out_choose_new_party_leader(e_controller_index controller_index, bool only_one_other_machine)
{
	if (only_one_other_machine)
	{
		display_confirmation_dialog(
			_user_interface_channel_gameshell_dialog,
			_console_window,
			FLAG(controller_index),
			&sign_out_confirmed_and_pick_new_leader_automatically,
			_ui_error_confirm_leave_lobby);
	}
	else
	{
		load_console_dialog(FLAG(controller_index), &c_screen_squad_leader_player_select::load);
	}
}

static bool sign_out_confirmed(e_controller_index controller_index)
{
	network_map_download_cancel();
	delay_or_cancel_countdown_if_running(controller_index);
	user_interface_leave_squad_and_show_progress(controller_index);
	user_interface_get_text_chat_receiver()->clear();
	return true;
}

static bool sign_out_confirmed_and_pick_new_leader_automatically(e_controller_index controller_index)
{
	network_map_download_cancel();
	delay_or_cancel_countdown_if_running(controller_index);
	user_interface_squad_delegate_leadership(NONE);
	user_interface_leave_squad_and_show_progress(controller_index);
	return true;
}

static bool map_download_confirmed(e_controller_index controller_index)
{
	network_map_download_start(0);
	return true;
}

static bool map_download_overwrite_confirmed(e_controller_index controller_index)
{
	network_map_download_start(FLAG(_map_download_overwrite_bit));
	return true;
}

static bool map_missing_confirmed(e_controller_index controller_index)
{
	user_interface_leave_squad_and_show_progress(controller_index);
	return true;
}

static bool map_download_declined(e_controller_index controller_index)
{
	display_error_dialog_ok_with_text(
		_user_interface_channel_gameshell_dialog,
		_ui_error_lan_fail_download_map,
		_console_window,
		NONE,
		map_missing_confirmed,
		NULL,
		L"",
		custom_map_get_block_member_content_text());
	return true;
}

static bool map_download_error_confirmed(e_controller_index controller_index)
{
	c_screen_multiplayer_pregame_lobby::map_download_dialog_closed();
	return true;
}

static bool member_content_disabled_confirmed(e_controller_index controller_index)
{
	return true;
}

void c_screen_multiplayer_pregame_lobby::validate_game_variant(s_game_variant const *variant)
{
	g_validated_game_variant_valid = false;
	csmemcpy(&g_validated_game_variant, variant, sizeof(g_validated_game_variant));
	g_game_variant_validation_state = _name_validation_in_progress;
}

void c_screen_multiplayer_pregame_lobby::validate_custom_map(s_map_id const *custom_map_id)
{
	g_validated_custom_map_valid = false;
	g_validated_custom_map_id = custom_map_id;
	g_custom_map_validation_state = _name_validation_in_progress;
}

static void clear_game_variant_validation()
{
	g_validated_game_variant_valid = false;
	csmemset(&g_validated_game_variant, 0, sizeof(g_validated_game_variant));
	g_game_variant_validation_state = _name_validation_none;
}

static void clear_custom_map_validation()
{
	g_validated_custom_map_valid = false;
	g_validated_custom_map_id = NULL;
	g_custom_map_validation_state = _name_validation_none;
}

static bool update_game_variant_validation()
{
	bool done = false;

	if (g_game_variant_validation_state == _name_validation_in_progress)
	{
		bool valid = false;

		if (online_string_verify(g_validated_game_variant.name, &valid))
		{
			g_validated_game_variant_valid = valid;
			g_game_variant_validation_state = _name_validation_done;
			done = true;
		}
	}
	else
	{
		done = true;
	}

	return done;
}

static bool update_custom_map_validation()
{
	bool done = false;

	if (g_custom_map_validation_state == _name_validation_in_progress)
	{
		bool valid = false;

		if (online_string_verify(g_validated_custom_map_id->map_name, &valid))
		{
			g_validated_custom_map_valid = valid;
			g_custom_map_validation_state = _name_validation_done;
			done = true;
		}
	}
	else
	{
		done = true;
	}

	return done;
}

void c_screen_multiplayer_pregame_lobby::set_custom_map(s_map_id const *custom_map_id)
{
	if (!user_interface_game_settings_set_custom_map(custom_map_id))
	{
		error(_error_silent, "### ERROR unable to change map in game settings");
	}
}

void c_screen_multiplayer_pregame_lobby::set_game_variant(s_game_variant const *variant)
{
	if (!user_interface_game_settings_set_game_variant(variant))
	{
		error(_error_silent, "unable to set game variant - no game server?!");
	}
}

void c_screen_multiplayer_pregame_lobby::set_replace_invalid_map_and_variant(bool replace)
{
	g_replace_invalid_map_and_variant = replace;
}

static bool can_change_teams(s_game_variant const *variant)
{
	return variant != NULL &&
		variant->game_engine_flags.test(_game_engine_teams_enabled_bit) &&
		user_interface_is_active_mode_custom();
}

#ifndef TAG_BUILD
/* Nobody calls these in the game; the names are ours. */
bool multiplayer_pregame_lobby_unused0(void)
{
	return false;
}
#endif
