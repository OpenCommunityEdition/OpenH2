/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "game/multiplayer_game_hopper.h"
#include "input/controllers.h"
#include "input/input.h"
#include "interface/screens/screen_delegate_squad_leader.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/screens/screen_squad_settings.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_logic.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_cheater.h"
#include "networking/online/voice_xbox.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "saved_games/playlist.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "text/font_group.h"
#include "text/text_group.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_multiplayer_pregame_lobby.cpp"

enum
{
	k_maximum_quick_options = 5,
	k_countdown_seconds_with_sound = 3,
	k_accelerated_countdown_seconds = 3,
	k_matchmaking_result_display_milliseconds = 3000,
	k_automation_gather_timeout_milliseconds = 20000
};

/* the numbers of the text and bitmap widgets in the screen's tag that are the same for every pane */
enum
{
	_lobby_text_button_key = 1,
	_lobby_text_game_start_status,
	_lobby_text_gametype_name,
	_lobby_text_quick_options_header,

	_lobby_bitmap_map = 2,
	_lobby_bitmap_gametype = 4,
	_lobby_bitmap_difficulty = 4,
	_lobby_bitmap_player_emblems = 5,
	_lobby_bitmap_player_voices = 21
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
	_lobby_coop_text_online_help = 43
};

enum
{
	_lobby_button_start_game = 0,
	_lobby_button_game_setup,
	k_number_of_lobby_buttons
};

/* the sprites of a player's voice bitmap */
enum
{
	_voice_sprite_talking = 0,
	_voice_sprite_silent,
	_voice_sprite_no_voice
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

enum
{
	_lobby_online_help_closed = 0,
	_lobby_online_help_invite_only,
	_lobby_online_help_custom,
	_lobby_online_help_matchmaking
};

/* ---------- prototypes */

static int __cdecl sort_network_player_indices_by_team(void const *a, void const *b);
static bool current_map_and_game_valid();
static bool set_default_map_and_game();
static long get_maximum_teams();
static bool should_strobe(e_session_game_start_status status);
static void user_backing_out(e_controller_index controller_index);
static void delay_or_cancel_countdown_if_running(e_controller_index controller_index);
static void sign_out_now(e_controller_index controller_index);
static void sign_out_confirm(e_controller_index controller_index);
static void show_cant_leave_because_of_guests(e_controller_index controller_index);
static void sign_out_completed(e_controller_index controller_index, bool success);
static void sign_out_choose_new_party_leader(e_controller_index controller_index, bool only_one_other_machine);
static bool sign_out_confirmed(e_controller_index controller_index);
static bool sign_out_confirmed_and_pick_new_leader_automatically(e_controller_index controller_index);
static bool can_change_teams(s_game_variant const *variant);

/* ---------- globals */

bool c_screen_multiplayer_pregame_lobby::m_next_game_is_quickmatch = false;
bool c_screen_multiplayer_pregame_lobby::m_local_box_canceled_matchmaking = false;

/* ---------- code */

c_screen_widget *c_screen_multiplayer_pregame_lobby::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_multiplayer_pregame_lobby *screen = UI_NEW(THIS_FILE, 81)
		c_screen_multiplayer_pregame_lobby(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 82, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_multiplayer_pregame_lobby::c_screen_multiplayer_pregame_lobby(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_multiplayer_pregame_lobby, channel, window_index, controller_mask),
	m_start_game_button(_lobby_button_start_game, controller_mask),
	m_game_setup_button(_lobby_button_game_setup, controller_mask),
	m_buttons_were_enabled(true),
	m_last_focused_button_was_start(true),
	m_last_could_change_teams(false),
	m_sign_in_canceled_during_countdown(false),
	m_desired_team_modes(),
	m_quick_option_strings(),
	m_last_countdown_timer(NONE),
	m_countdown_start_time(0),
	m_flavor_items_pane_index(0),
	m_needs_default_map_and_game(false),
	m_start_game_button_slot(this, &c_screen_multiplayer_pregame_lobby::button_clicked),
	m_game_setup_button_slot(this, &c_screen_multiplayer_pregame_lobby::button_clicked),
	m_automation_gathering(false),
	m_automation_gather_start_time(0),
	m_available_squads_initialized(false),
	m_last_available_squad_index(NONE),
	m_matchmaking_result_display_start_time(0)
{
	match_assert(
		THIS_FILE,
		114,
		IN_RANGE(user_interface_controller_get_signed_in_controller_count(), 1, k_number_of_controllers));
	match_assert(
		THIS_FILE,
		115,
		IN_RANGE(user_interface_controller_get_signed_in_non_guest_controller_count(), 1, k_number_of_controllers));
}

void c_screen_multiplayer_pregame_lobby::initialize_game_settings()
{
	if (user_interface_is_active_mode_matchmaking())
	{
		if (user_interface_squad_is_leader() &&
			m_next_game_is_quickmatch &&
			user_interface_can_play_in_hopper(user_interface_get_playlist_hopper()))
		{
			user_interface_squad_set_hopper(user_interface_get_playlist_hopper());
			if (!user_interface_squad_start_countdown_timer(
				user_interface_controller_get_first_signed_in_controller(_signed_in_controller_option_any),
				k_accelerated_countdown_seconds,
				k_accelerated_countdown_seconds))
			{
				user_interface_play_sound(_user_interface_sound_effect_error);
			}
		}
	}
	else if (!current_map_and_game_valid())
	{
		m_needs_default_map_and_game = true;
	}
}

void c_screen_multiplayer_pregame_lobby::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	c_button_widget *buttons[k_number_of_lobby_buttons] = { &m_start_game_button, &m_game_setup_button };
	s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons), buttons, NULL, 0 } } };

	setup_from_tag(tag_index, &layout_map);

	connect(&m_start_game_button.m_pressed_signal, &m_start_game_button_slot);
	connect(&m_game_setup_button.m_pressed_signal, &m_game_setup_button_slot);

	m_available_squads_initialized = false;
	m_automation_gathering = false;
	m_automation_gather_start_time = 0;
	m_last_available_squad_index = NONE;

	c_user_interface_widget::initialize();
	transfer_focus_to_child(&m_start_game_button);

	if ((parameters->m_flags & FLAG(_screen_widget_setup_going_backward_bit)) == 0 && !user_interface_automation_is_active())
	{
		initialize_game_settings();
	}

	user_interface_precache_numeric_characters(_large_body_text_font);
	m_next_game_is_quickmatch = false;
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
		show_matchmaking_result();
	}

	fix_teams_if_nescessary(variant);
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
}

void c_screen_multiplayer_pregame_lobby::update_header_and_button_key(
	e_active_multiplayer_mode mode,
	s_game_variant const *variant,
	long network_player_indices[k_network_maximum_players_per_session],
	long local_player_indices[k_number_of_controllers],
	long network_player_count,
	bool is_leader)
{
	match_assert(THIS_FILE, 406, user_interface_is_active_mode_coop() == (m_flavor_items_pane_index==_pane_coop_game));

	c_text_widget *text_widget = try_and_get_nth_text_widget(_lobby_text_button_key);
	if (text_widget != NULL)
	{
		string_id header_string;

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
		else if (is_leader)
		{
			if (can_change_teams(variant))
			{
				header_string = _string_id_button_key_squad_leader_teams_enabled;
			}
			else
			{
				header_string = _string_id_button_key_squad_leader_teams_disabled;
			}
		}
		else if (can_change_teams(variant))
		{
			header_string = _string_id_button_key_peon_teams_enabled;
		}
		else
		{
			header_string = _string_id_button_key_peon_teams_disabled;
		}

		text_widget->set_string_from_string_id(header_string);
	}
}

void c_screen_multiplayer_pregame_lobby::update_game_start_status_text(
	e_active_multiplayer_mode mode,
	s_game_variant const *variant,
	long network_player_indices[k_network_maximum_players_per_session],
	long local_player_indices[k_number_of_controllers],
	long network_player_count,
	bool is_leader)
{
	string_id string = _string_id_empty_string;
	short widget_index;
	bool missing_map_locally = false;
	bool missing_map_remotely = false;
	bool downloadable = false;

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
	if (text_widget != NULL)
	{
		e_session_game_start_status status = user_interface_get_session_game_start_status(NULL);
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
					if (user_interface_squad_is_player_leader(delaying_player))
					{
						string = _string_id_countdown_canceled;
					}
					else
					{
						string = _string_id_countdown_delayed_by_player;
					}
				}
				else if (user_interface_squad_is_countdown_delayed_for_precaching())
				{
					if (user_interface_is_active_mode_coop())
					{
						string = _string_id_loading_large_content;
					}
					else
					{
						string = _string_id_precaching;
					}
				}
				else if (is_leader)
				{
					string = _string_id_game_start_countdown_in_progress;
				}
				else
				{
					string = _string_id_game_start_countdown_in_progress_not_leader;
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
				string = _string_id_not_squad_leader;
			}
			break;
		default:
			string = get_game_start_status_string_id(status);
			if (string == _string_id_missing_content)
			{
				e_network_game_hopper hopper = user_interface_squad_get_hopper();
				e_map_id missing_map;
				if (hopper != _network_game_hopper_none)
				{
					missing_map_locally = multiplayer_game_hopper_get_missing_map(hopper, &missing_map);
				}
				else
				{
					missing_map_locally = user_interface_group_game_map_failed_to_load(&missing_map);
				}
				downloadable = multiplayer_game_hopper_map_is_downloadable(missing_map);
				if (!missing_map_locally)
				{
					missing_map_remotely = true;
				}
			}
			break;
		}

		if (status == _session_game_start_status_ready)
		{
			match_assert(THIS_FILE, 586, string == _string_id_game_start_when_you_get_off_your_ass);
			if (user_interface_squad_get_player_count() > user_interface_squad_get_best_host_estimated_maximum_player_count())
			{
				string = get_local_string_id(_lobby_string_list_general, _lobby_string_too_many_players_for_host);
			}
		}

		wchar_t const *message = NULL;
		if (missing_map_locally)
		{
			message = multiplayer_game_hopper_get_missing_map_message(true, downloadable);
		}
		else if (missing_map_remotely)
		{
			message = multiplayer_game_hopper_get_missing_map_message(false, downloadable);
		}

		if (message)
		{
			text_widget->set_string(message);
		}
		else
		{
			text_widget->set_string_from_string_id(string);
		}
		text_widget->get_text()->set_pulsate(should_strobe(status));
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
	short pcr_text_index;
	long const k_quick_option_count = k_maximum_quick_options;
	short quick_option_widget_indices[k_maximum_quick_options];
	short gametype_index;
	short options_header_index;
	short gametype_icon_index;

	switch (m_flavor_items_pane_index)
	{
	case _pane_multiplayer_game:
		for (long i = 0; i < k_quick_option_count; i++)
		{
			quick_option_widget_indices[i] = static_cast<short>(i + _lobby_multiplayer_text_quick_options);
		}
		gametype_index = _lobby_text_gametype_name;
		options_header_index = _lobby_text_quick_options_header;
		gametype_icon_index = _lobby_bitmap_gametype;
		pcr_text_index = _lobby_multiplayer_text_postgame_statistics;
		break;
	case _pane_coop_game:
		for (long i = 0; i < k_quick_option_count; i++)
		{
			quick_option_widget_indices[i] = NONE;
		}
		gametype_index = NONE;
		options_header_index = NONE;
		gametype_icon_index = NONE;
		pcr_text_index = _lobby_coop_text_postgame_statistics;
		break;
	case _pane_matchmaking_game:
		for (long i = 0; i < k_quick_option_count; i++)
		{
			quick_option_widget_indices[i] = static_cast<short>(i + _lobby_multiplayer_text_quick_options);
		}
		gametype_index = _lobby_text_gametype_name;
		options_header_index = _lobby_text_quick_options_header;
		gametype_icon_index = _lobby_bitmap_gametype;
		pcr_text_index = _lobby_multiplayer_text_postgame_statistics;
		break;
	default:
		for (long i = 0; i < k_quick_option_count; i++)
		{
			quick_option_widget_indices[i] = NONE;
		}
		gametype_index = NONE;
		options_header_index = NONE;
		gametype_icon_index = NONE;
		pcr_text_index = NONE;
		break;
	}

	c_text_widget *value_widgets[k_maximum_quick_options];
	for (long i = 0; i < k_quick_option_count; i++)
	{
		value_widgets[i] = try_and_get_nth_text_widget(quick_option_widget_indices[i]);
	}

	c_text_widget *gametype_name_widget = try_and_get_nth_text_widget(_lobby_text_gametype_name);
	c_text_widget *title_text = try_and_get_nth_text_widget(_lobby_text_quick_options_header);
	c_bitmap_widget *gametype_bitmap_widget = try_and_get_nth_bitmap_widget(_lobby_bitmap_gametype);
	c_text_widget *pcr_text_widget = try_and_get_nth_text_widget(pcr_text_index);

	if (variant != NULL)
	{
		s_user_interface_screen_widget_definition const *definition = get_screen_definition();
		if (gametype_name_widget != NULL)
		{
			gametype_name_widget->set_visible(true);
		}
		if (title_text != NULL)
		{
			title_text->set_string_from_string_id(_string_id_gametype_format);
		}
		set_gametype_bitmap_sprite_index(variant, gametype_bitmap_widget);

		if (definition != NULL)
		{
			c_static_wchar_string<256> separator;
			if (definition->string_list.index != NONE)
			{
				string_id separator_id = c_screen_widget::get_local_string_id_from_screen_definition(definition, _lobby_string_list_general, _lobby_string_quick_option_separator);
				string_list_get_normal_string(definition->string_list.index, separator_id, &separator);
			}

			for (long i = 0; i < k_quick_option_count; i++)
			{
				update_quick_options_values(variant, value_widgets[i], i, &separator, &m_quick_option_strings[i]);
			}
		}
	}

	if (pcr_text_widget != NULL)
	{
		pcr_text_widget->set_visible(user_interface_get_multiplayer_postgame_statistics_valid());
	}
}

void c_screen_multiplayer_pregame_lobby::update_map_bitmap()
{
	c_bitmap_widget *bitmap_widget = NULL;

	if (user_interface_is_active_mode_matchmaking())
	{
		bitmap_widget = try_and_get_nth_bitmap_widget(_lobby_bitmap_map);
		if (bitmap_widget != NULL)
		{
			bitmap_widget->set_bitmap(NULL);
		}
	}
	else
	{
		bool map_status;
		e_campaign_id campaign_id;
		e_map_id map_id;
		map_status = user_interface_game_settings_get_map(&campaign_id, &map_id);
		if (map_status)
		{
			long bitmap_tag_index = 0;
			if (user_interface_is_active_mode_coop())
			{
				s_campaign_ui_level_definition const *level = levels_get_ui_campaign_map(campaign_id, map_id);
				if (level != NULL)
				{
					bitmap_tag_index = level->bitmap.index;
					bitmap_widget = try_and_get_nth_bitmap_widget(_lobby_bitmap_map);
				}
			}
			else
			{
				s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(map_id);
				if (level != NULL)
				{
					bitmap_tag_index = level->bitmap.index;
					bitmap_widget = try_and_get_nth_bitmap_widget(_lobby_bitmap_map);
				}
			}

			if (bitmap_widget != NULL)
			{
				bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_tag_index, 0);
				bitmap_widget->set_bitmap(bitmap);
			}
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
		match_assert(THIS_FILE, 858, IN_RANGE(difficulty, 0, k_campaign_difficulty_levels_count));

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
			if (bungienet_user == _bungienet_user_cheater && !test_cheater_show_bnet_logo)
			{
				bungienet_user = _bungienet_user_none;
			}

			representation.clear();
			representation.set_player_name(player_data->name);
			representation.set_skill_level(player_data->displayed_skill);
			representation.set_player_appearance(&player_data->appearance);
			representation.set_bungienet_user(bungienet_user);

			if (!user_interface_is_active_mode_matchmaking() &&
				!is_coop_mode &&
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
					match_assert(THIS_FILE, 951, IN_RANGE(i, 0, k_number_of_controllers-1));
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

	match_assert(THIS_FILE, 989, displayed_nework_player_count<=network_player_count);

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
				match_assert(THIS_FILE, 1005, 0<=i && i<k_number_of_controllers);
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
		!user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_dialog, _console_window))
	{
		bool in_squad_and_session = user_interface_squad_set_game_setup_changing(false);
		match_assert(THIS_FILE, 1171, in_squad_and_session);
	}
}

void c_screen_multiplayer_pregame_lobby::show_matchmaking_result()
{
	e_life_cycle_matchmaking_result result = user_interface_matchmaking_get_result_for_display();

	if (m_matchmaking_result_display_start_time == 0)
	{
		e_ui_error error = _ui_error_unknown;
		switch (result)
		{
		case _life_cycle_matchmaking_result_none:
		case _life_cycle_matchmaking_result_success:
		case _life_cycle_matchmaking_result_in_progress:
			break;
		case _life_cycle_matchmaking_result_map_load_failure:
			error = _ui_error_matchmaking_failure_missing_content;
			break;
		case _life_cycle_matchmaking_result_aborted:
			error = _ui_error_matchmaking_failure_aborted;
			break;
		case _life_cycle_matchmaking_result_membership_changed:
		case _life_cycle_matchmaking_result_no_longer_group_host:
		case _life_cycle_matchmaking_result_squad_host_changed:
			error = _ui_error_matchmaking_failure_membership_changed;
			break;
		default:
			error = _ui_error_matchmaking_failure_generic;
			break;
		}

		if (error != _ui_error_unknown)
		{
			if (error == _ui_error_matchmaking_failure_aborted && m_local_box_canceled_matchmaking)
			{
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_gameshell_dialog,
					error,
					_console_window,
					get_controller_mask(),
					NULL,
					NULL);
			}
			m_matchmaking_result_display_start_time = user_interface_milliseconds();
		}
	}
	else if (user_interface_squad_is_leader() &&
		result != _life_cycle_matchmaking_result_none &&
		user_interface_milliseconds() - m_matchmaking_result_display_start_time >= k_matchmaking_result_display_milliseconds)
	{
		user_interface_matchmaking_clear_result();
	}

	if (user_interface_squad_is_leader() &&
		user_interface_matchmaking_get_result_for_display() == _life_cycle_matchmaking_result_none)
	{
		m_matchmaking_result_display_start_time = 0;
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
				else if (user_interface_get_active_multiplayer_mode() != _active_multiplayer_mode_xbox_live_matchmaking)
				{
					text_widget->set_string_from_tag_local_string_list(_lobby_string_list_online_help, _lobby_online_help_custom);
				}
				else
				{
					text_widget->set_string_from_tag_local_string_list(_lobby_string_list_online_help, _lobby_online_help_matchmaking);
				}
			}
		}
	}
}

void c_screen_multiplayer_pregame_lobby::update_quick_options_values(
	s_game_variant const *variant,
	c_text_widget *widget,
	long option_index,
	c_static_wchar_string<256> *separator,
	c_static_wchar_string<256> *option_text)
{
	c_static_wchar_string<256> name_string;
	c_static_wchar_string<256> value_string;

	match_assert(THIS_FILE, 1331, variant!=NULL);
	match_assert(THIS_FILE, 1332, option_text!=NULL);

	e_game_engine_setting setting;
	switch (variant->game_engine_index)
	{
	case _game_engine_type_ctf:
		setting = _game_engine_setting_quick_options_ctf;
		break;
	case _game_engine_type_slayer:
		setting = _game_engine_setting_quick_options_slayer;
		break;
	case _game_engine_type_oddball:
		setting = _game_engine_setting_quick_options_oddball;
		break;
	case _game_engine_type_king:
		setting = _game_engine_setting_quick_options_king;
		break;
	case _game_engine_type_juggernaut:
		setting = _game_engine_setting_quick_options_juggernaut;
		break;
	case _game_engine_type_territories:
		setting = _game_engine_setting_quick_options_territories;
		break;
	case _game_engine_type_assault:
		setting = _game_engine_setting_quick_options_assault;
		break;
	default:
		setting = _game_engine_setting_none;
		break;
	}

	s_variant_setting_edit_reference const *edit_reference = get_variant_setting_edit_reference(setting);
	if (edit_reference != NULL && option_index >= 0 && option_index < edit_reference->editing_options.count)
	{
		tag_reference const *option = static_cast<tag_reference const *>(edit_reference->editing_options.address) + option_index;
		if (option->index != NONE)
		{
			s_text_value_pair_definition const *pair_definition = static_cast<s_text_value_pair_definition const *>(tag_get(TEXT_VALUE_PAIR_DEFINITION_TAG, option->index));
			long value = get_text_value_pair_value_from_variant_parameter_value(variant, pair_definition->parameter);
			s_text_value_pair_reference_new const *pair_reference = get_text_value_pair_by_value(pair_definition, value);

			string_list_get_normal_string(pair_definition->string_list.index, pair_definition->title_text, &name_string);
			if (pair_reference != NULL)
			{
				string_list_get_normal_string(pair_definition->string_list.index, pair_reference->text, &value_string);
			}
		}
	}

	if (widget != NULL && name_string.length() > 0)
	{
		option_text->print(L"%s%s%s", name_string.get_string(), separator->get_string(), value_string.get_string());
		widget->set_string(option_text->get_string());
		widget->set_visible(true);
	}
}

void c_screen_multiplayer_pregame_lobby::set_gametype_bitmap_sprite_index(
	s_game_variant const *variant,
	c_bitmap_widget *widget)
{
	match_assert(THIS_FILE, 1392, variant!=NULL);

	short sprite_frame;
	switch (variant->game_engine_index)
	{
	case _game_engine_type_ctf:
		sprite_frame = _gametype_sprite_ctf;
		break;
	case _game_engine_type_slayer:
		sprite_frame = _gametype_sprite_slayer;
		break;
	case _game_engine_type_oddball:
		sprite_frame = _gametype_sprite_oddball;
		break;
	case _game_engine_type_king:
		sprite_frame = _gametype_sprite_king;
		break;
	case _game_engine_type_juggernaut:
		sprite_frame = _gametype_sprite_juggernaut;
		break;
	case _game_engine_type_territories:
		sprite_frame = _gametype_sprite_territories;
		break;
	case _game_engine_type_assault:
		sprite_frame = _gametype_sprite_assault;
		break;
	default:
		sprite_frame = _gametype_sprite_unknown;
		break;
	}

	if (widget != NULL)
	{
		widget->set_current_sprite_frame(sprite_frame);
		widget->set_visible(true);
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
	match_assert(THIS_FILE, 1475, event!=NULL);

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
						toggle_change_teams_mode_for_controller(event->controller, true);
						handled = true;
					}
					break;
				case _controller_component_button_white:
					display_previous_game_statistics(event->controller);
					break;
				default:
					break;
				}
				break;
			case _event_type_tab_left:
				if (m_desired_team_modes[event->controller].active)
				{
					change_desired_team_for_controller(event->controller, -1);
					handled = true;
				}
				break;
			case _event_type_tab_right:
				if (m_desired_team_modes[event->controller].active)
				{
					change_desired_team_for_controller(event->controller, 1);
					handled = true;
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

bool c_screen_multiplayer_pregame_lobby::handle_automation_event(s_event_record *event)
{
	bool handled = false;
	bool is_leader = user_interface_squad_is_leader();

	match_assert(THIS_FILE, 1626, event!=NULL);
	match_assert(THIS_FILE, 1627, event->type==_event_type_automation);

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
				e_network_game_hopper desired_hopper = user_interface_get_automation_hopper_type();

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

				bool clan_based = false;
				s_clan_identifier clan_id;
				if (can_proceed && desired_hopper != _network_game_hopper_none)
				{
					c_hopper_configuration const *hopper_config = multiplayer_game_hoppers_get_hopper_configuration(desired_hopper);
					if (hopper_config != NULL)
					{
						if (hopper_config->is_clan_based())
						{
							clan_based = user_interface_squad_is_clan_based(&clan_id);
							if (!clan_based)
							{
								NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: bad automation settings, hopper is clan based but squad is not"));
								can_proceed = false;
							}
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: bad automation settings, hopper configuration is unavailable"));
						can_proceed = false;
					}
				}

				if (can_proceed && is_leader && event->event_value == _automation_mode_matchmaking && desired_local_player_count < desired_network_player_count)
				{
					if (!m_automation_gathering)
					{
						if (!user_interface_join_squad_active() &&
							user_interface_squad_get_player_count() < desired_network_player_count)
						{
							s_transport_secure_address local_secure_address;
							bool have_local_address = transport_secure_address_get(&local_secure_address, NULL);

							if (!m_available_squads_initialized)
							{
								user_interface_available_squads_initialize(true);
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
									if (status->current_public_players + status->open_public_slot_count != desired_network_player_count)
									{
										suitable = false;
									}
									if (status->open_public_slot_count < desired_local_player_count)
									{
										suitable = false;
									}
									if (clan_based && (!status->clan_based || csmemcmp(&clan_id, &status->clan_identifier, sizeof(s_clan_identifier)) != 0))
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

							if (squad_index == NONE && user_interface_available_squads_is_search_complete())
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
							match_assert(THIS_FILE, 1877, players_to_boot>0);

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
					if (desired_hopper != _network_game_hopper_none)
					{
						s_game_variant_playlist playlist;
						if (multiplayer_game_hopper_load_from_disk(desired_hopper, &playlist))
						{
							if (playlist.number_of_entries > 0)
							{
								if (IN_RANGE(event->event_value, _automation_mode_xbox_live_auto, _automation_mode_matchmaking))
								{
									user_interface_set_playlist_to_live_hopper(&playlist, desired_hopper);
								}
								else
								{
									console_printf("playlist support removed");
								}
								if (user_interface_squad_get_hopper() != desired_hopper)
								{
									user_interface_squad_set_hopper(desired_hopper);
								}
							}
							else
							{
								NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: playlist is not valid"));
								can_proceed = false;
							}
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("matchmaking:automation: failed to retrieve desired playlist from disk"));
							can_proceed = false;
						}
					}
					else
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
							e_network_game_hopper hopper = user_interface_get_automation_hopper_type();
							if (user_interface_squad_get_player_count() == desired_network_player_count &&
								user_interface_can_play_in_hopper(hopper))
							{
								if (user_interface_squad_get_start_mode() != _network_game_start_mode_matchmaking)
								{
									user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_matchmaking);
								}
								ready_to_start = true;
							}
						}
						else if (event->event_value == _automation_mode_system_link_manual ||
							event->event_value == _automation_mode_system_link_auto_join ||
							event->event_value == _automation_mode_xbox_live_manual ||
							event->event_value == _automation_mode_xbox_live_auto_join)
						{
						}
						else
						{
							long local_count;
							long network_count;
							long i;
							for (i = local_count = network_count = 0; i < k_network_maximum_players_per_session; i++)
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
	match_assert(THIS_FILE, 2122, 0<=controller_index && controller_index<k_number_of_controllers);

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
	match_assert(THIS_FILE, 2163, 0<=controller_index && controller_index<k_number_of_controllers);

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

void c_screen_multiplayer_pregame_lobby::update_buttons()
{
	if (!get_current_animation_transitioning_out())
	{
		bool leader = user_interface_squad_is_leader();
		bool buttons_enabled = user_interface_squad_is_leader() &&
			!anyone_is_changing_teams() &&
			!user_interface_squad_in_or_after_countdown() &&
			user_interface_squad_can_set_game_settings();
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

		if (leader)
		{
			m_start_game_button.set_visible(true);
			m_game_setup_button.set_visible(true);
			if (text_widget != NULL)
			{
				text_widget->set_visible(false);
			}
		}
		else
		{
			m_start_game_button.set_visible(false);
			m_game_setup_button.set_visible(false);
			if (text_widget != NULL)
			{
				text_widget->set_visible(true);
			}
		}

		if (buttons_enabled != m_buttons_were_enabled)
		{
			if (user_interface_squad_is_leader())
			{
				if (buttons_enabled)
				{
					if (m_last_focused_button_was_start)
					{
						transfer_focus_to_child(&m_start_game_button);
					}
					else
					{
						transfer_focus_to_child(&m_game_setup_button);
					}
				}
				else
				{
					m_last_focused_button_was_start = m_start_game_button.has_focus();
					set_focus(true);
				}
			}
			else
			{
				set_focus(true);
			}

			m_buttons_were_enabled = buttons_enabled;
		}
	}
}

void c_screen_multiplayer_pregame_lobby::safeguard_sign_in_during_countdown()
{
	if (user_interface_squad_in_or_after_countdown() &&
		(user_interface_is_screen_active_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_single_player_profile_select) ||
		user_interface_is_screen_active_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_gamertag_select) ||
		user_interface_is_screen_active_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_gamertag_passcode_entry)))
	{
		if (!m_sign_in_canceled_during_countdown)
		{
			user_interface_dispose_screen_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_single_player_profile_select);
			user_interface_dispose_screen_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_gamertag_select);
			user_interface_dispose_screen_on_channel(_user_interface_channel_gameshell_dialog, _console_window, _screen_gamertag_passcode_entry);
			user_interface_play_sound(_user_interface_sound_effect_error);
			m_sign_in_canceled_during_countdown = true;
		}
	}
	else
	{
		m_sign_in_canceled_during_countdown = false;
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
	if (user_interface_controller_is_player_profile_valid(event->controller) && user_interface_squad_is_leader())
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
					match_assert(THIS_FILE, 2363, in_squad_and_session);
					delay_or_cancel_countdown_if_running(event->controller);
					parameters.initialize(
						FLAG(event->controller),
						_user_interface_channel_gameshell_dialog,
						_console_window,
						&c_screen_squad_settings::load);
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

static bool current_map_and_game_valid()
{
	bool valid = false;
	s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();
	e_campaign_id campaign_id;
	e_map_id map_id;
	bool map_valid = user_interface_game_settings_get_map(&campaign_id, &map_id);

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
	bool should_restore = false;

	switch (user_interface_get_active_multiplayer_mode())
	{
	case _active_multiplayer_mode_splitscreen_custom:
		should_restore = true;
		break;
	case _active_multiplayer_mode_system_link_custom:
		should_restore = true;
		break;
	case _active_multiplayer_mode_xbox_live_custom:
		should_restore = true;
		break;
	default:
		break;
	}

	if (should_restore)
	{
		user_interface_game_settings_restore_preferred_map_and_game();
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
		user_interface_game_settings_get_map(&campaign_id, &map_id);
		s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(map_id);
		if (level != NULL &&
			game_variant->game_engine_index >= _game_engine_type_ctf &&
			game_variant->game_engine_index <= _game_engine_type_assault)
		{
			maximum_teams = level->maximum_teams[game_variant->game_engine_index];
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
	long local_non_guest_count = user_interface_controller_get_signed_in_non_guest_controller_count();
	long machine_count = user_interface_squad_get_machine_count();

	match_assert(THIS_FILE, 2576, IN_RANGE(local_non_guest_count, 1, k_number_of_controllers));

	if (user_interface_controller_xbox_live_is_guest_account(controller_index))
	{
		sign_out_now(controller_index);
	}
	else if (local_non_guest_count == 1)
	{
		if (machine_count > 1)
		{
			if (user_interface_squad_is_leader())
			{
				sign_out_choose_new_party_leader(controller_index, machine_count == 2);
			}
			else
			{
				delay_or_cancel_countdown_if_running(controller_index);
				if (user_interface_controller_get_signed_in_guest_count(controller_index) > 0)
				{
					show_cant_leave_because_of_guests(controller_index);
				}
				else
				{
					sign_out_confirm(controller_index);
				}
			}
		}
		else
		{
			sign_out_now(controller_index);
		}
	}
	else if (user_interface_controller_get_signed_in_guest_count(controller_index) > 0)
	{
		show_cant_leave_because_of_guests(controller_index);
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
	bool guest = user_interface_controller_xbox_live_is_guest_account(controller_index);
	long local_non_guest_count = user_interface_controller_get_signed_in_non_guest_controller_count();

	match_assert(THIS_FILE, 2645, IN_RANGE(local_non_guest_count, 1, 4));

	if (local_non_guest_count == 1 && !guest)
	{
		user_interface_leave_squad_and_show_progress(controller_index);
	}
	else
	{
		match_assert(THIS_FILE, 2653, user_interface_controller_get_signed_in_guest_count(controller_index) == 0);
		c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(controller_index);
		sign_in_setup->sign_out(&sign_out_completed);
	}
}

static void sign_out_confirm(e_controller_index controller_index)
{
	if (user_interface_controller_get_signed_in_controller_count() == 1)
	{
		display_confirmation_dialog(
			_user_interface_channel_gameshell_dialog,
			_console_window,
			FLAG(controller_index),
			&sign_out_confirmed,
			_ui_error_confirm_leave_lobby);
	}
	else
	{
		match_assert(THIS_FILE, 2677, user_interface_controller_get_signed_in_guest_count(controller_index) == 0);
		c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(controller_index);
		sign_in_setup->sign_out_confirm(_ui_error_confirm_leave_lobby, &sign_out_completed);
	}
}

static void show_cant_leave_because_of_guests(e_controller_index controller_index)
{
	display_error_dialog_ok(
		_user_interface_channel_gameshell_dialog,
		_ui_error_cant_sign_out_master_with_guests,
		_console_window,
		FLAG(controller_index),
		NULL,
		NULL);
}

static void sign_out_completed(e_controller_index controller_index, bool success)
{
	delay_or_cancel_countdown_if_running(controller_index);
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
	delay_or_cancel_countdown_if_running(controller_index);
	user_interface_leave_squad_and_show_progress(controller_index);
	return true;
}

static bool sign_out_confirmed_and_pick_new_leader_automatically(e_controller_index controller_index)
{
	delay_or_cancel_countdown_if_running(controller_index);
	user_interface_squad_delegate_leadership(NONE);
	user_interface_leave_squad_and_show_progress(controller_index);
	return true;
}

static bool can_change_teams(s_game_variant const *variant)
{
	return variant != NULL &&
		variant->game_engine_flags.test(_game_engine_teams_enabled_bit) &&
		user_interface_is_active_mode_custom();
}
