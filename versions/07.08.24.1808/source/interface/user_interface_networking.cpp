/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "game/game_engine_util.h"
#include "game/players.h"
#include "input/controllers.h"
#include "interface/online_processes/leave_squad_process.h"
#include "interface/screens/screen_bungie_news.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_matchmaking_progress.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_network_transition_progress.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/screens/screen_squad_join_progress_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_custom_map_text.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/main.h"
#include "main/main_game.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_search.h"
#include "networking/logic/network_session_interface.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_configuration.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_utilities.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_nat.h"
#include "networking/online/online_strings.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/xlive_interface.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_ui.h"
#include "networking/session/network_session_virtual_couch.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "simulation/simulation.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_networking.cpp"

enum
{
	k_maximum_available_squads = 200,
	k_initial_countdown_timer = 10
};

/* ---------- types */

struct s_user_interface_networking_globals
{
	bool xbox_voluntarily_left_session;
	bool xbox_booted_from_session;
};

/* ---------- prototypes */

void user_interface_initialize_coop_game_settings();
static void user_interface_recover_from_disconnection(e_session_game_mode current_mode, e_session_game_mode network_mode, e_screen_id current_screen);
static e_session_game_mode user_interface_get_current_user_interface_game_mode(e_screen_id screen_id);
static void user_interface_load_appropriate_screen(e_session_game_mode current_mode, e_screen_id current_screen, e_session_game_mode network_mode);
static char const *user_interface_get_session_game_mode_string(e_session_game_mode mode);
static long user_interface_local_player_count();
static long get_another_squad_member();

/* ---------- globals */

/* the title and the description of the guide's list of players; the names are ours */
static wchar_t const *k_player_list_titles[k_language_count] =
{
	L"Players",
	L"\x30d7\x30ec\x30a4\x30e4\x30fc",
	L"SPIELER",
	L"JOUEURS",
	L"JUGADORES",
	L"GIOCATORI",
	L"\xd50c\xb808\xc774\xc5b4",
	L"\x73a9\x5bb6",
	L"Players"
};

static wchar_t const *k_player_list_descriptions[k_language_count] =
{
	L"Select any player to see a gamercard or mute voice.",
	L"\x30b2\x30fc\x30de\x30fc\x30ab\x30fc\x30c9\x3092\x8868\x793a\x307e\x305f\x306f\x97f3\x58f0\x3092\x6d88\x97f3\x3057\x305f\x3044\x30d7\x30ec\x30a4\x30e4\x30fc\x3092\x9078\x629e\x3002",
	L"W\x00e4hlen Sie einen Spieler, um seine Spielerkarte zu sehen oder ihn stummzuschalten.",
	L"S\x00e9lectionner un joueur pour afficher sa carte de joueur ou le rendre muet.",
	L"Selecciona cualquier jugador para ver su tarjeta de jugador o silenciarlo.",
	L"Seleziona un giocatore qualsiasi per visualizzarne la Scheda giocatore.",
	L"\xac8c\xc774\xba38\xce74\xb4dc\xb97c \xbcf4\xac70\xb098 \xc74c\xc131 \xcc28\xb2e8\xd560 \xd50c\xb808\xc774\xc5b4\xb97c \xc120\xd0dd\xd569\xb2c8\xb2e4.",
	L"\x9078\x53d6\x73a9\x5bb6\x4ee5\x6aa2\x8996\x73a9\x5bb6\x5361\x6216\x975c\x97f3\x3002",
	L"Select any player to see a gamercard or mute voice"
};

static long g_last_matchmaking_status = 12;
static e_active_multiplayer_mode g_last_active_multiplayer_mode = _active_multiplayer_mode_none;
static s_xlive_player_list_user g_player_list_users[k_network_maximum_players_per_session];
static s_user_interface_networking_globals g_user_interface_networking_globals;
static bool g_player_list_active;
static s_xlive_overlapped g_player_list_overlapped;
static s_xlive_player_list_result g_player_list_result;
static wchar_t g_no_map_name[1];

/* ---------- public code */

void user_interface_networking_initialize()
{
	csmemset(&g_user_interface_networking_globals, 0, sizeof(g_user_interface_networking_globals));
}

void user_interface_networking_dispose()
{
	user_interface_join_squad_terminate();
	csmemset(&g_user_interface_networking_globals, 0, sizeof(g_user_interface_networking_globals));
}

e_active_multiplayer_mode user_interface_get_active_multiplayer_mode()
{
	e_active_multiplayer_mode active_mode = _active_multiplayer_mode_none;
	e_campaign_id campaign;
	s_map_id const *custom_map_id = NULL;
	long network_class = network_squad_session_get_session_class();
	s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();
	e_map_id map_id;

	if (!user_interface_game_settings_get_map(&campaign, &map_id, &custom_map_id))
	{
		campaign = _campaign_id_none;
		map_id = _map_id_none;
		custom_map_id = NULL;
	}

	switch (network_class)
	{
	case _network_session_class_offline:
	case _network_session_class_system_link:
		if (campaign != _campaign_id_none)
		{
			active_mode = (network_class == _network_session_class_offline) ? _active_multiplayer_mode_splitscreen_coop : _active_multiplayer_mode_system_link_coop;
		}
		else if (game_variant != NULL)
		{
			switch (game_variant->game_engine_index)
			{
			case _game_engine_type_ctf:
			case _game_engine_type_slayer:
			case _game_engine_type_oddball:
			case _game_engine_type_king:
			case _game_engine_type_juggernaut:
			case _game_engine_type_territories:
			case _game_engine_type_assault:
				active_mode = (network_class == _network_session_class_offline) ? _active_multiplayer_mode_splitscreen_custom : _active_multiplayer_mode_system_link_custom;
				break;
			}
		}
		break;

	case _network_session_class_xbox_live:
		{
			e_network_game_start_mode start_mode = user_interface_squad_get_start_mode();

			switch (start_mode)
			{
			case _network_game_start_mode_custom_game:
				if (campaign != _campaign_id_none)
				{
					active_mode = _active_multiplayer_mode_xbox_live_coop;
				}
				else if (game_variant != NULL)
				{
					switch (game_variant->game_engine_index)
					{
					case _game_engine_type_ctf:
					case _game_engine_type_slayer:
					case _game_engine_type_oddball:
					case _game_engine_type_king:
					case _game_engine_type_juggernaut:
					case _game_engine_type_territories:
					case _game_engine_type_assault:
						active_mode = _active_multiplayer_mode_xbox_live_custom;
						break;
					}
				}
				break;
			}
		}
		break;
	}

	return active_mode;
}

bool user_interface_is_this_active_mode_custom(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_splitscreen_custom ||
		mode == _active_multiplayer_mode_system_link_custom ||
		mode == _active_multiplayer_mode_xbox_live_custom;
}

bool user_interface_is_active_mode_custom()
{
	return user_interface_is_this_active_mode_custom(user_interface_get_active_multiplayer_mode());
}

bool user_interface_is_this_active_mode_matchmaking(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_xbox_live_matchmaking;
}

bool user_interface_is_active_mode_matchmaking()
{
	return user_interface_is_this_active_mode_matchmaking(user_interface_get_active_multiplayer_mode());
}

bool user_interface_is_this_active_mode_coop(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_splitscreen_coop ||
		mode == _active_multiplayer_mode_system_link_coop ||
		mode == _active_multiplayer_mode_xbox_live_coop;
}

bool user_interface_is_active_mode_coop()
{
	return user_interface_is_this_active_mode_coop(user_interface_get_active_multiplayer_mode());
}

bool user_interface_is_this_active_mode_splitscreen(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_splitscreen_coop ||
		mode == _active_multiplayer_mode_splitscreen_custom;
}

bool user_interface_is_active_mode_splitscreen()
{
	return user_interface_is_this_active_mode_splitscreen(user_interface_get_active_multiplayer_mode());
}

bool user_interface_is_this_active_mode_system_link(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_system_link_coop ||
		mode == _active_multiplayer_mode_system_link_custom;
}

bool user_interface_is_active_mode_system_link()
{
	return user_interface_is_this_active_mode_system_link(user_interface_get_active_multiplayer_mode());
}

bool user_interface_is_this_active_mode_xbox_live(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_xbox_live_coop ||
		mode == _active_multiplayer_mode_xbox_live_custom ||
		mode == _active_multiplayer_mode_xbox_live_matchmaking;
}

bool user_interface_is_active_mode_xbox_live()
{
	return user_interface_is_this_active_mode_xbox_live(user_interface_get_active_multiplayer_mode());
}

void user_interface_set_desired_multiplayer_mode(e_desired_multiplayer_mode desired_mode)
{
	bool restore_preferred = false;
	e_controller_index controller_index;

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		wchar_t const *player_name = user_interface_controller_get_player_profile_name(controller_index);

		if (player_name != NULL)
		{
			user_interface_set_squad_name(player_name, player_name);
			break;
		}
	}

	match_assert(THIS_FILE, 302, IN_RANGE(desired_mode, _desired_multiplayer_mode_none, _desired_multiplayer_mode_matchmaking));

	if (desired_mode == _desired_multiplayer_mode_coop)
	{
		user_interface_squad_set_start_mode(_network_game_start_mode_custom_game);
		user_interface_initialize_coop_game_settings();
	}
	else if (desired_mode == _desired_multiplayer_mode_custom)
	{
		user_interface_squad_set_start_mode(_network_game_start_mode_custom_game);
		restore_preferred = true;
	}

	if (restore_preferred)
	{
		user_interface_game_settings_restore_preferred_map_and_game();
	}
}

void user_interface_reset_game_settings()
{
	user_interface_clear_playlist();
	user_interface_set_selected_campaign_id(_campaign_id_none);
	user_interface_set_selected_campaign_map_id(_map_id_none);
	user_interface_set_selected_campaign_difficulty(NONE);

	if (user_interface_squad_is_leader())
	{
		user_interface_game_settings_set_game_variant(NULL);
	}
}

void user_interface_initialize_coop_game_settings()
{
	e_campaign_id campaign_id = _campaign_id_default;

	if (campaign_id != _campaign_id_none)
	{
		user_interface_set_selected_campaign_id(campaign_id);
		s_data_array *map_handles = levels_get_campaign_map_handles(campaign_id);

		if (map_handles != NULL)
		{
			s_campaign_runtime_level_definition const *level = NULL;
			e_map_id map_id = user_interface_get_last_campaign_level();

			if (map_id < _map_id_first_coop)
			{
				map_id = _map_id_first_coop;
			}

			if (levels_get_runtime_campaign_map(campaign_id, map_id) == NULL)
			{
				map_id = _map_id_first_coop;
			}

			level = levels_get_runtime_campaign_map(campaign_id, map_id);

			if (level != NULL)
			{
				user_interface_set_selected_campaign_map_id(level->map_id);
				user_interface_set_selected_campaign_difficulty(user_interface_get_selected_campaign_difficulty());
				user_interface_set_reload_from_persistent_storage(false);

				if (user_interface_squad_is_leader())
				{
					user_interface_game_settings_set_map(campaign_id, level->map_id);
					user_interface_game_settings_set_campaign_difficulty(_campaign_difficulty_level_normal);
				}
			}
			else
			{
				error(_error_silent, "failed to get last campaign level!");
			}
		}
		else
		{
			error(_error_silent, "failed to locate campaign level map handles for the active campaign!");
		}
	}
	else
	{
		error(_error_silent, "no single player campaign found!");
	}
}

void user_interface_select_network_screen()
{
	e_screen_id current_screen = user_interface_get_current_driving_screen();
	e_session_game_mode current_mode = user_interface_get_current_user_interface_game_mode(current_screen);
	e_session_game_mode network_game_mode = user_interface_get_session_game_mode();

	if (user_interface_get_bungie_news_active() && user_interface_is_active_mode_xbox_live())
	{
		user_interface_set_bungie_news_active(true);
	}

	if (!user_interface_guide_get()->get_joining_game())
	{
		user_interface_load_appropriate_screen(current_mode, current_screen, network_game_mode);
	}
	user_interface_recover_from_disconnection(current_mode, network_game_mode, current_screen);
}

bool user_interface_available_squads_initialize(bool system_link, s_network_search_criteria const *criteria)
{
	return network_search_start(system_link, k_maximum_available_squads, criteria);
}

void user_interface_available_squads_dispose()
{
	network_search_stop();
}

void user_interface_available_squads_set_active(bool active)
{
	network_search_active(active);
}

bool user_interface_available_squads_is_search_complete()
{
	return network_search_is_complete();
}

long user_interface_available_squads_iterate(long available_squad_index)
{
	long result_squad_index = NONE;
	long test_session_index = (available_squad_index == NONE) ? 0 : (available_squad_index + 1);

	while (test_session_index < network_search_session_count())
	{
		if (network_search_session(test_session_index) != NULL)
		{
			result_squad_index = test_session_index;
			break;
		}

		test_session_index++;
	}

	return result_squad_index;
}

bool user_interface_available_squad_exists(long available_squad_index)
{
	bool exists = false;

	if (network_search_session(available_squad_index) != NULL)
	{
		exists = true;
	}

	return exists;
}

s_network_squad_status_data const *user_interface_available_squad_get_status(long available_squad_index)
{
	s_network_squad_status_data const *result = NULL;
	s_available_session *session = network_search_session(available_squad_index);

	if (session != NULL)
	{
		s_network_squad_status_data const *status_data = &session->status_data;
		bool valid = true;

		valid = valid && status_data->player_count >= 0;
		valid = valid && status_data->player_count <= k_network_maximum_players_per_session;

		if (valid)
		{
			result = status_data;
		}
		else
		{
			error(_error_silent, "user_interface_available_squad_get_status: got invalid status_data");
		}
	}

	return result;
}

void user_interface_available_squad_get_squad_name(long available_squad_index, long name_buffer_length, wchar_t *out_name_buffer)
{
	match_assert(THIS_FILE, 552, out_name_buffer!=NULL);
	ustrnzcpy(out_name_buffer, L"", name_buffer_length);

	s_available_session *session = network_search_session(available_squad_index);

	if (session != NULL)
	{
		ustrnzcpy(out_name_buffer, session->status_data.session_name, name_buffer_length);
	}
}

bool user_interface_set_squad_name(wchar_t const *machine_name, wchar_t const *squad_name)
{
	wchar_t local_squad_name[32];
	wchar_t console_name[16];
	bool success;

	if (network_initialized())
	{
		if (network_get_machine_name(console_name, NUMBEROF(console_name)))
		{
		}
		else if (machine_name != NULL)
		{
			ustrnzcpy(console_name, machine_name, NUMBEROF(console_name));
		}
		else
		{
			usnzprintf(console_name, NUMBEROF(console_name), L"%S", transport_unique_identifier_get_string(transport_unique_identifier_get()));
		}

		ustrnzcpy(local_squad_name, squad_name, NUMBEROF(local_squad_name));
		network_session_interface_set_local_name(console_name, local_squad_name);
		success = true;
	}
	else
	{
		success = false;
	}

	return success;
}

s_available_session *user_interface_available_squad_get(long available_squad_index)
{
	return network_search_session(available_squad_index);
}

/* new in 2007: how many bars the list of games shows, 1 to 4, or 0 without an answer; the name is ours */
long user_interface_available_squad_get_connection_quality(long available_squad_index)
{
	long quality = 0;
	s_available_session *session = network_search_session(available_squad_index);

	if (session != NULL && session->qos_result.probes_sent > 0)
	{
		long ping_msec = session->qos_result.ping_msec_median;

		if (session->qos_successful && ping_msec >= 0 && ping_msec <= 300)
		{
			if (ping_msec > 200)
			{
				quality = 2;
			}
			else if (ping_msec > 100)
			{
				quality = 3;
			}
			else
			{
				quality = 4;
			}
		}
		else
		{
			quality = 1;
		}
	}

	return quality;
}

bool user_interface_join_squad_active()
{
	return network_life_cycle_is_join_in_progress();
}

void user_interface_join_available_squad(long available_squad_index, e_controller_index controller_index)
{
	match_assert(THIS_FILE, 752, user_interface_available_squad_exists(available_squad_index));
	user_interface_join_squad_from_status(user_interface_available_squad_get_status(available_squad_index), controller_index);
}

void user_interface_join_squad_from_status(s_network_squad_status_data const *status, e_controller_index controller_index)
{
	long local_player_count;
	s_player_identifier identifiers[k_number_of_users];
	wchar_t names[k_number_of_users][32];
	wchar_t const *name_pointers[k_number_of_users];

	user_interface_join_squad_abort();
	local_player_count = 0;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (network_session_interface_get_local_user_identifier(user_index, &identifiers[local_player_count]))
		{
			s_player_configuration player_data;

			if (network_session_interface_get_local_user_properties(user_index, NULL, &player_data, NULL, NULL))
			{
				wcsncpy_s(names[local_player_count], NUMBEROF(names[local_player_count]), player_data.name, _TRUNCATE);
				name_pointers[local_player_count] = names[local_player_count];
				local_player_count++;
			}
		}
	}

	match_assert(THIS_FILE, 786, local_player_count==user_interface_local_player_count());

	if (status != NULL)
	{
		user_interface_clear_multiplayer_game_statistics();

		if (network_session_class_is_online(status->session_class))
		{
			network_life_cycle_join_session(&status->session_id, &status->session_key, &status->host_address, status, local_player_count, identifiers, name_pointers);
		}
		else
		{
			network_life_cycle_join_game(status, local_player_count, identifiers, name_pointers);
		}

		user_interface_display_squad_join_progress_dialog();
	}
}

/* nothing calls it; the name is ours */
void user_interface_join_squad_by_xsession_info(s_xsession_info const *xsession_info, e_controller_index controller_index)
{
	if (user_interface_local_player_count() > 0)
	{
		s_player_identifier identifiers[k_number_of_users];
		wchar_t names[k_number_of_users][32];
		wchar_t const *name_pointers[k_number_of_users];
		long local_player_count = 0;

		user_interface_join_squad_abort();

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (network_session_interface_get_local_user_identifier(user_index, &identifiers[local_player_count]))
			{
				s_player_configuration player_data;

				if (network_session_interface_get_local_user_properties(user_index, NULL, &player_data, NULL, NULL))
				{
					wcsncpy_s(names[local_player_count], NUMBEROF(names[local_player_count]), player_data.name, _TRUNCATE);
					name_pointers[local_player_count] = names[local_player_count];
					local_player_count++;
				}
			}
		}

		match_assert(THIS_FILE, 846, local_player_count==user_interface_local_player_count());
		user_interface_clear_multiplayer_game_statistics();
		network_life_cycle_join_session(&xsession_info->session_id, &xsession_info->session_key, &xsession_info->host_address, NULL, local_player_count, identifiers, name_pointers);
		user_interface_display_squad_join_progress_dialog();
	}
	else
	{
		display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_join_failed_unknown_reason, _console_window, (short)FLAG(controller_index), NULL, NULL);
	}
}

/* the name is that of 2004, whose function had a friend of the online list in place of the session */
void user_interface_join_online_friend_squad(s_xsession_info const *xsession_info, e_controller_index controller_index, bool joining_via_invite)
{
	if (user_interface_local_player_count() > 0)
	{
		s_player_identifier identifiers[k_number_of_users];
		wchar_t names[k_number_of_users][32];
		wchar_t const *name_pointers[k_number_of_users];
		long local_player_count = 0;

		user_interface_join_squad_abort();

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (network_session_interface_get_local_user_identifier(user_index, &identifiers[local_player_count]))
			{
				s_player_configuration player_data;

				if (network_session_interface_get_local_user_properties(user_index, NULL, &player_data, NULL, NULL))
				{
					wcsncpy_s(names[local_player_count], NUMBEROF(names[local_player_count]), player_data.name, _TRUNCATE);
					name_pointers[local_player_count] = names[local_player_count];
					local_player_count++;
				}
			}
		}

		match_assert(THIS_FILE, 909, local_player_count==user_interface_local_player_count());
		user_interface_clear_multiplayer_game_statistics();
		network_life_cycle_join_invited_session(&xsession_info->session_id, &xsession_info->session_key, &xsession_info->host_address, local_player_count, identifiers, name_pointers, joining_via_invite);
		user_interface_display_squad_join_progress_dialog();
	}
	else
	{
		main_menu_set_pending_join(true, xsession_info, controller_index, joining_via_invite);
		display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_invite_requires_signin, _console_window, (short)FLAG(controller_index), main_menu_signin_to_join_callback, NULL);
	}
}

e_session_join_result user_interface_join_squad_get_result()
{
	e_session_join_result result;

	switch (network_life_cycle_join_result())
	{
	case _life_cycle_join_result_in_progress:
		result = _session_join_result_in_progress;
		break;
	case _life_cycle_join_result_aborted:
		result = _session_join_result_aborted;
		break;
	case _life_cycle_join_result_success:
		result = _session_join_result_success;
		break;
	case _life_cycle_join_result_failed_to_find_session:
		result = _session_join_result_failed_to_find_session;
		break;
	case _life_cycle_join_result_online_friend_qos_failed:
	case _life_cycle_join_result_qos_failed:
		result = _session_join_result_qos_failed;
		break;
	case _life_cycle_join_result_qos_decode_failed:
		result = _session_join_result_qos_decode_failed;
		break;
	case _life_cycle_join_result_not_enough_space:
		result = _session_join_result_not_enough_space;
		break;
	case _life_cycle_join_result_game_not_open:
		result = _session_join_result_game_not_open;
		break;
	case _life_cycle_join_result_incompatible_build:
		result = _session_join_result_incompatible_build;
		break;
	case _life_cycle_join_result_incompatible_session_class:
		result = _session_join_result_generic_error;
		break;
	case _life_cycle_join_result_unknown11:
		result = _session_join_result_incompatible_build;
		break;
	case _life_cycle_join_result_target_is_matchmaking:
		result = _session_join_result_target_is_in_matchmaking;
		break;
	case _life_cycle_join_result_target_is_joining:
		result = _session_join_result_target_is_in_matchmaking;
		break;
	case _life_cycle_join_result_live_game_unavailable:
		result = _session_join_result_live_game_unavailable;
		break;
	case _life_cycle_join_result_member_content_disabled:
		result = _session_join_result_member_content_disabled;
		break;
	case _life_cycle_join_result_generic_error:
		result = _session_join_result_generic_error;
		break;
	case _life_cycle_join_result_not_squad_leader:
	case _life_cycle_join_result_wrong_life_cycle_state:
	default:
		result = _session_join_result_generic_error;
		break;
	}

	return result;
}

void user_interface_join_squad_terminate()
{
	network_life_cycle_join_abort();
}

bool user_interface_matchmaking_initiate()
{
	user_interface_clear_multiplayer_game_statistics();

	return network_life_cycle_initiate_matchmaking();
}

/* a number of the matchmaker (networking/logic/logic_matchmaking) */
long user_interface_matchmaking_get_status()
{
	return network_life_cycle_get_matchmaking_status();
}

bool user_interface_matchmaking_in_progress()
{
	return network_life_cycle_matchmaking_in_progress();
}

bool user_interface_matchmaking_failed()
{
	return network_life_cycle_matchmaking_failed();
}

bool user_interface_matchmaking_aborted()
{
	return network_life_cycle_matchmaking_aborted();
}

bool user_interface_matchmaking_succeeded()
{
	return network_life_cycle_matchmaking_succeeded();
}

void user_interface_matchmaking_abort()
{
	network_life_cycle_abort_matchmaking();
}

void user_interface_join_squad_abort()
{
	network_life_cycle_join_abort();
}

bool user_interface_create_new_squad(bool offline, bool xbox_live)
{
	bool success = true;
	bool leave_group = true;

	user_interface_leave_squad(leave_group);
	user_interface_clear_multiplayer_game_statistics();

	if (offline && !xbox_live)
	{
		success = network_life_cycle_create_offline_squad();
	}
	else if (xbox_live)
	{
		success = network_life_cycle_create_xbox_live_squad(NULL, NULL);
	}
	else
	{
		success = network_life_cycle_create_system_link_squad();
	}

	return success;
}

void user_interface_leave_squad(bool immediate)
{
	network_life_cycle_leave_squad(immediate);
}

void user_interface_leave_squad_and_show_progress(e_controller_index controller_index)
{
	bool leave_group = user_interface_squad_get_machine_count() <= 1;

	user_interface_leave_squad(leave_group);
	user_interface_display_task_progress_dialog(NONE, controller_index, leave_squad_update_function, NULL, NULL);
}

bool user_interface_squad_exists()
{
	return network_life_cycle_squad_exists();
}

bool user_interface_squad_is_offline()
{
	bool offline = false;

	offline = network_life_cycle_squad_is_offline();

	return offline;
}

bool user_interface_squad_is_clan_based(s_clan_identifier *clan_identifier)
{
	return network_squad_session_is_clan_based(clan_identifier);
}

long user_interface_squad_get_maximum_player_count()
{
	return network_squad_session_get_maximum_player_count();
}

long user_interface_squad_get_best_host_estimated_maximum_player_count()
{
	return network_squad_session_get_best_host_estimated_maximum_player_count();
}

bool user_interface_squad_set_maximum_player_count(long maximum_player_count)
{
	return network_squad_session_set_maximum_player_count(maximum_player_count);
}

bool user_interface_squad_is_dedicated()
{
	return network_squad_session_is_dedicated();
}

wchar_t const *user_interface_squad_get_server_name()
{
	return network_squad_session_get_session_name();
}

/* the program has this second function with the same result; the name is ours */
bool user_interface_squad_is_hosted_by_server()
{
	return user_interface_squad_is_dedicated();
}

bool user_interface_squad_get_server_xuid(unsigned __int64 *server_xuid)
{
	return network_squad_session_get_server_xuid(server_xuid);
}

bool user_interface_squad_set_game_setup_changing(bool game_setup_changing)
{
	bool success = false;
	s_network_ui_state const *ui_state = network_squad_session_get_ui_state();

	if (ui_state != NULL)
	{
		s_network_ui_state new_ui_state = *ui_state;

		new_ui_state.game_setup_changing = game_setup_changing;

		if (network_squad_session_set_ui_state(&new_ui_state))
		{
			success = true;
		}
	}

	return success;
}

bool user_interface_squad_get_game_setup_changing()
{
	bool game_setup_changing = false;
	s_network_ui_state const *ui_state = network_squad_session_get_ui_state();

	if (ui_state != NULL)
	{
		game_setup_changing = ui_state->game_setup_changing;
	}

	return game_setup_changing;
}

long user_interface_squad_get_player_count()
{
	long player_count = 0;

	network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, &player_count, NULL, NULL);

	return player_count;
}

long user_interface_squad_get_machine_count()
{
	long peer_count = 0;

	network_squad_session_get_membership(NULL, NULL, NULL, NULL, &peer_count, NULL, NULL, NULL, NULL);

	return peer_count;
}

long user_interface_squad_get_local_player_count()
{
	long local_player_count = 0;
	long local_peer_index;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, &local_peer_index, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			match_assert(THIS_FILE, 1213, player_index>=0 && player_index<k_network_maximum_players_per_session);

			if (TEST_BIT(player_valid_flags, player_index) && players[player_index].peer_index == local_peer_index)
			{
				local_player_count++;
			}
		}
	}

	return local_player_count;
}

bool user_interface_squad_is_leader()
{
	return network_life_cycle_squad_is_leader();
}

long user_interface_squad_get_open_player_slot_count()
{
	long open_slot_count = 0;
	long player_count = 0;

	network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, &player_count, NULL, NULL);
	open_slot_count = k_network_maximum_players_per_session - player_count;

	return open_slot_count;
}

bool user_interface_squad_is_joinable()
{
	bool result = true;

	result = result && network_squad_session_is_joinable();
	result = result && user_interface_squad_get_open_player_slot_count() > 0;

	return result;
}

void user_interface_simulation_describe_status(string_id *status_string, real *progress)
{
	match_assert(THIS_FILE, 1272, status_string!=NULL);
	match_assert(THIS_FILE, 1273, progress!=NULL);

	e_simulation_status status = simulation_get_status();

	switch (status)
	{
	case _simulation_state_loading_map:
		*status_string = _string_id_network_loading_map;
		break;
	case _simulation_state_local_connection:
	case _simulation_state_running:
		*status_string = _string_id_network_running;
		break;
	case _simulation_state_peer_connecting:
	case _simulation_state_peer_session_joining:
		*status_string = _string_id_network_connecting;
		break;
	case _simulation_state_host_waiting_for_peers:
	case _simulation_state_peer_simulation_joining:
		*status_string = _string_id_network_joining;
		break;
	case _simulation_state_host_handoff:
	case _simulation_state_host_reestablish:
	case _simulation_state_peer_electing_new_host:
		*status_string = _string_id_network_reestablishing;
		break;
	case _simulation_state_host_leaving:
	case _simulation_state_peer_join_abort:
	case _simulation_state_peer_leaving:
		*status_string = _string_id_network_leaving;
		break;
	default:
		*status_string = _string_id_network_unknown;
		break;
	}

	*progress = 0.0f;
}

bool user_interface_squad_can_set_game_settings()
{
	return network_squad_session_can_set_game_settings();
}

void user_interface_squad_set_start_mode(e_network_game_start_mode start_mode)
{
	if (!network_squad_session_set_start_mode(start_mode))
	{
		console_printf("unable to set squad start mode");
	}
}

e_network_game_start_mode user_interface_squad_get_start_mode()
{
	return network_squad_session_get_start_mode();
}

void user_interface_squad_set_join_permission(e_squad_join_permission permission)
{
	long privacy_mode = _network_game_privacy_open;

	switch (permission)
	{
	case _permission_game_open:
		privacy_mode = _network_game_privacy_open;
		break;
	case _permission_game_gold_only:
		privacy_mode = _network_game_privacy_gold_only;
		break;
	case _permission_game_invite:
		privacy_mode = _network_game_privacy_invitation_only;
		break;
	case _permission_game_closed:
		privacy_mode = _network_game_privacy_closed;
		break;
	default:
		match_unreachable(THIS_FILE, 1372);
		break;
	}

	if (network_squad_session_set_privacy_mode(privacy_mode))
	{
	}
	else
	{
		console_printf("unable to set squad join permission");
	}
}

e_squad_join_permission user_interface_squad_get_join_permission()
{
	e_squad_join_permission permission = _permission_game_open;

	switch (network_squad_session_get_privacy_mode())
	{
	case _network_game_privacy_open:
		permission = _permission_game_open;
		break;
	case _network_game_privacy_gold_only:
		permission = _permission_game_gold_only;
		break;
	case _network_game_privacy_invitation_only:
		permission = _permission_game_invite;
		break;
	case _network_game_privacy_closed:
		permission = _permission_game_closed;
		break;
	default:
		match_unreachable(THIS_FILE, 1412);
		break;
	}

	return permission;
}

bool user_interface_squad_delegate_leadership(long player_index)
{
	bool delegated = false;

	if (user_interface_squad_is_leader())
	{
		if (player_index == NONE)
		{
			player_index = get_another_squad_member();
		}

		if (player_index != NONE &&
			user_interface_squad_is_player_valid(player_index) &&
			!user_interface_squad_is_local_player(player_index))
		{
			delegated = network_squad_session_delegate_leadership(player_index);
		}
	}

	return delegated;
}

bool user_interface_squad_end_game()
{
	bool game_end_request_made = false;

	if (user_interface_squad_is_leader())
	{
		game_end_request_made = network_squad_session_end_game();
	}

	return game_end_request_made;
}

bool user_interface_squad_boot_player(long session_player_index)
{
	bool booted = false;

	if (user_interface_squad_is_booting_allowed() &&
		user_interface_squad_is_player_valid(session_player_index) &&
		!user_interface_squad_is_local_player(session_player_index))
	{
		booted = network_squad_session_boot_player(session_player_index);
	}

	return booted;
}

bool user_interface_squad_is_booting_allowed()
{
	bool booting_allowed = false;

	if (network_initialized() && user_interface_squad_is_leader())
	{
		switch (network_life_cycle_get_state())
		{
		case _life_cycle_state_none:
		case _life_cycle_state_start_game:
		case _life_cycle_state_joining:
			booting_allowed = false;
			break;

		case _life_cycle_state_pre_game:
		case _life_cycle_state_in_game:
		case _life_cycle_state_post_game:
			booting_allowed = true;
			break;

		default:
			match_unreachable(THIS_FILE, 1496);
			break;
		}
	}

	return booting_allowed;
}

bool user_interface_squad_is_joining_allowed()
{
	bool result = false;

	if (network_initialized())
	{
		switch (network_life_cycle_get_state())
		{
		case _life_cycle_state_start_game:
		case _life_cycle_state_joining:
			result = false;
			break;

		case _life_cycle_state_none:
		case _life_cycle_state_pre_game:
		case _life_cycle_state_in_game:
		case _life_cycle_state_post_game:
			result = true;
			break;

		default:
			match_unreachable(THIS_FILE, 1526);
			break;
		}
	}

	return result;
}

e_session_game_mode user_interface_get_session_game_mode()
{
	e_session_game_mode game_mode = _session_game_mode_none;

	if (network_initialized())
	{
		switch (network_life_cycle_get_state())
		{
		case _life_cycle_state_none:
			game_mode = _session_game_mode_none;
			break;
		case _life_cycle_state_joining:
			game_mode = _session_game_mode_joining;
			break;
		case _life_cycle_state_pre_game:
			game_mode = _session_game_mode_pregame;
			break;
		case _life_cycle_state_matchmaking:
			game_mode = _session_game_mode_matchmaking;
			break;
		case _life_cycle_state_start_game:
			game_mode = _session_game_mode_pregame;
			break;
		case _life_cycle_state_in_game:
			game_mode = _session_game_mode_ingame;
			break;
		case _life_cycle_state_post_game:
			game_mode = _session_game_mode_postgame;
			break;
		default:
			match_unreachable(THIS_FILE, 1572);
			break;
		}
	}

	return game_mode;
}

/* this machine's copy of the map; always false in 2007, the name is ours */
bool user_interface_squad_local_peer_failed_precaching(long *map_id)
{
	return false;
}

/* the name is ours */
bool user_interface_squad_local_map_is_precached()
{
	e_network_session_map_status map_status = network_life_cycle_get_local_map_precache_status(NULL);

	return map_status == _network_session_map_status_precached || map_status == _network_session_map_status_loaded;
}

e_session_game_start_status user_interface_get_session_game_start_status(real *progress)
{
	e_session_game_start_status game_start_status = _session_game_start_status_none;
	e_session_game_mode game_mode = user_interface_get_session_game_mode();
	c_network_session *session = NULL;

	if (progress != NULL)
	{
		*progress = 0.0f;
	}

	if (game_mode == _session_game_mode_none || !network_life_cycle_in_squad_session(&session) || !session->established())
	{
		game_start_status = _session_game_start_status_none;
	}
	else if (game_mode != _session_game_mode_pregame)
	{
		game_start_status = _session_game_start_status_not_pregame;
	}
	else
	{
		game_start_status = _session_game_start_status_ready;

		e_active_multiplayer_mode active_mode = user_interface_get_active_multiplayer_mode();
		bool is_coop = (active_mode == _active_multiplayer_mode_splitscreen_coop ||
			active_mode == _active_multiplayer_mode_system_link_coop ||
			active_mode == _active_multiplayer_mode_xbox_live_coop);

		if (game_start_status == _session_game_start_status_ready)
		{
			long percentage;
			e_network_session_map_status map_status = network_life_cycle_get_global_map_precache_status(&percentage, NULL);
			real precache_progress = (real)PIN(percentage, 0, 100) * 0.01f;

			switch (map_status)
			{
			case _network_session_map_status_failed:
				if (network_life_cycle_get_local_map_precache_status(&percentage) == _network_session_map_status_failed)
				{
					game_start_status = _session_game_start_status_local_map_load_failure;
				}
				else
				{
					game_start_status = _session_game_start_status_map_load_failure;
				}
				break;

			case _network_session_map_status_downloading:
				game_start_status = _session_game_start_status_downloading_map;
				break;

			case _network_session_map_status_precaching:
				game_start_status = _session_game_start_status_precaching;
			case _network_session_map_status_precached:
				/* the original has a statement without code here, perhaps a macro for falling through */
				;
			case _network_session_map_status_loaded:
				if (progress != NULL)
				{
					*progress = precache_progress;
#ifdef DEBUG
					status_printf("session precache progress= %g (%d) (%s)",
						precache_progress,
						percentage,
						map_status == _network_session_map_status_precaching ? "_network_session_map_status_precaching" :
						map_status == _network_session_map_status_precached ? "_network_session_map_status_precached" :
						map_status == _network_session_map_status_loaded ? "_network_session_map_status_loaded" :
						"<unknown precache status>");
#endif
				}
				break;
			}
		}

		if (game_start_status == _session_game_start_status_ready || game_start_status == _session_game_start_status_precaching)
		{
			if (is_coop)
			{
				long local_player_count = 0;
				long player_count = 0;
				bool valid_coop = false;

				for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
				{
					if (user_interface_squad_is_player_valid(player_index))
					{
						player_count++;

						if (user_interface_squad_is_local_player(player_index))
						{
							local_player_count++;
						}
					}
				}

				valid_coop = (local_player_count == 2 && player_count == 2);

				if (!valid_coop)
				{
					game_start_status = _session_game_start_status_need_teams;
				}
			}
			else
			{
				s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();

				if (game_variant != NULL && game_variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
				{
					dword team_mask = 0;
					long team_count = 0;
					long maximum_teams = 1;
					e_campaign_id campaign_id;
					e_map_id map_id;
					s_map_id const *custom_map_id = NULL;

					user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id);

					if (custom_map_id == NULL)
					{
						s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(map_id);

						if (level_definition != NULL && game_variant->game_engine_index >= k_first_usable_game_engine_type && game_variant->game_engine_index <= k_last_usable_game_engine_type)
						{
							maximum_teams = level_definition->maximum_teams[game_variant->game_engine_index];
							maximum_teams = MAX(maximum_teams, 1);
						}
					}
					else
					{
						s_multiplayer_map_level_definition level_definition = { 0 };

						if (levels_get_multiplayer_level_from_map_id(custom_map_id, &level_definition) && game_variant->game_engine_index >= k_first_usable_game_engine_type && game_variant->game_engine_index <= k_last_usable_game_engine_type)
						{
							maximum_teams = level_definition.maximum_teams[game_variant->game_engine_index];
							maximum_teams = MAX(maximum_teams, 1);
						}
					}

					for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
					{
						if (user_interface_squad_is_player_valid(player_index))
						{
							s_player_configuration const *config = user_interface_squad_get_player_data(player_index);

							if (config != NULL && config->team_index >= 0 && config->team_index < k_maximum_teams && !TEST_BIT(team_mask, config->team_index))
							{
								SET_BIT(team_mask, config->team_index, true);
								team_count++;
							}
						}
					}

					if (team_count < 1 || team_count > maximum_teams)
					{
						game_start_status = _session_game_start_status_need_teams;
					}
				}
			}
		}

		if (game_start_status == _session_game_start_status_ready || game_start_status == _session_game_start_status_precaching)
		{
			long countdown_timer = network_squad_session_get_countdown_timer();

			if (countdown_timer >= 0)
			{
				game_start_status = _session_game_start_status_countdown;
			}
			else if (user_interface_squad_is_leader())
			{
				game_start_status = _session_game_start_status_ready;
			}
			else if (game_start_status == _session_game_start_status_ready)
			{
				game_start_status = _session_game_start_status_not_leader;
			}
		}
	}

	return game_start_status;
}

string_id get_game_start_status_string_id(e_session_game_start_status status)
{
	string_id result = _string_id_empty_string;

	switch (status)
	{
	case _session_game_start_status_need_teams:
	case _session_game_start_status_not_leader:
	case _session_game_start_status_countdown:
		match_display_assert(THIS_FILE, 1813, false, "this needs more info and must be handled higher up", true);
		break;

	case _session_game_start_status_none:
		result = _string_id_no_session;
		break;
	case _session_game_start_status_not_pregame:
		result = _string_id_not_pregame;
		break;
	case _session_game_start_status_no_map_selected:
		result = _string_id_no_map_selected;
		break;
	case _session_game_start_status_join_in_progress:
		result = _string_id_machine_joining;
		break;
	case _session_game_start_status_map_load_failure:
		result = _string_id_precaching_failed;
		break;
	case _session_game_start_status_downloading_map:
		result = _string_id_downloading_map;
		break;
	case _session_game_start_status_local_map_load_failure:
		{
			e_campaign_id campaign_id;
			e_map_id map_id;
			s_map_id const *custom_map_id = NULL;

			user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id);
			result = (custom_map_id != NULL) ? _string_id_precaching_failed_locally : _string_id_error_missing_default_map;
		}
		break;
	case _session_game_start_status_precaching:
		result = _string_id_precaching;
		break;
	case _session_game_start_status_ready:
		result = _string_id_game_start_when_you_get_off_your_ass;
		break;
	case _session_game_start_status_not_in_squad:
		result = _string_id_not_in_squad;
		break;
	case _session_game_start_status_invalid_hopper:
		result = _string_id_invalid_hopper;
		break;
	case _session_game_start_status_levels_not_found:
		result = _string_id_player_skill_levels_not_available;
		break;
	case _session_game_start_status_experience_not_found:
		result = _string_id_player_skill_levels_not_available;
		break;
	case _session_game_start_status_level_spread_exceeded:
		result = _string_id_skill_maximum_level_spread_exceeded;
		break;
	case _session_game_start_status_squad_too_small:
		result = _string_id_squad_too_small;
		break;
	case _session_game_start_status_squad_too_large:
		result = _string_id_squad_too_large;
		break;
	case _session_game_start_status_players_without_clan:
		result = _string_id_squad_not_clan_based;
		break;
	case _session_game_start_status_players_of_different_clan:
		result = _string_id_squad_with_multiple_clans;
		break;
	case _session_game_start_status_host_bandwidth_low:
		result = _string_id_host_bandwidth_too_low;
		break;
	case _session_game_start_status_missing_content:
		result = _string_id_missing_content;
		break;
	case _session_game_start_status_guest_not_allowed:
		result = _string_id_squad_can_not_contain_guests;
		break;
	case _session_game_start_status_player_is_joining:
		result = _string_id_machine_joining;
		break;
	case _session_game_start_status_bn_user_restriction:
		result = _string_id_bungienet_user_restriction;
		break;
	}

	return result;
}

bool user_interface_game_settings_set_map(e_campaign_id campaign_id, e_map_id map_id)
{
	bool success = false;
	char const *path = levels_get_path(campaign_id, map_id);

	if (path != NULL)
	{
		wchar_t wide_path[256];

		if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wide_path, NUMBEROF(wide_path)) == 0)
		{
			match_assert(THIS_FILE, 1911, false);
			return false;
		}

		success = network_squad_session_set_map(campaign_id, map_id, wide_path);

		if (success)
		{
			global_preferences_set_last_used_custom_game_map(map_id);
		}
	}

	return success;
}

bool user_interface_game_settings_set_custom_map(s_map_id const *map_id)
{
	bool success = network_squad_session_set_custom_map(map_id);

	if (success)
	{
		global_preferences_set_last_used_custom_game_map_id(map_id);
	}

	return success;
}

/* the name is ours */
bool user_interface_game_settings_set_default_map()
{
	bool success = false;
	e_map_id map_id = levels_get_default_multiplayer_map_id();

	if (map_id != _map_id_none)
	{
		success = user_interface_game_settings_set_map(_campaign_id_none, map_id);

		if (!success)
		{
			error(_error_silent, "failed to load default multiplayer map (id: %d)", map_id);
		}
	}

	return success;
}

bool user_interface_game_settings_set_game_variant(s_game_variant const *variant)
{
	bool success = false;
	bool variant_valid = false;

	if (variant != NULL)
	{
		variant_valid = (variant->game_engine_index == _game_engine_type_none || game_engine_variant_is_valid(variant));
		match_assert(THIS_FILE, 1935, variant_valid);
	}

	if (variant == NULL || variant_valid)
	{
		success = network_squad_session_set_game_variant(variant);

		if (success && variant != NULL)
		{
			user_interface_game_settings_set_campaign_difficulty(NONE);
			global_preferences_set_last_used_custom_game_variant(variant->name);
		}
	}
	else
	{
		error(_error_silent, "### ERROR user_interface_game_settings_set_game_variant: game settings failed to set game variant");
	}

	return success;
}

bool user_interface_game_settings_set_campaign_difficulty(short difficulty)
{
	bool result = false;

	result = network_squad_session_set_campaign_difficulty(difficulty);

	if (result && difficulty != NONE)
	{
		user_interface_game_settings_set_game_variant(NULL);
	}

	return result;
}

bool user_interface_squad_start_countdown_timer(e_controller_index controller_index, long countdown_timer, long accelerate_countdown_timer)
{
	e_session_game_start_status game_start_status = user_interface_get_session_game_start_status(NULL);
	long user_index = user_interface_controller_get_user_index(controller_index);
	bool success = false;

	if (user_index != NONE)
	{
		if (game_start_status == _session_game_start_status_ready)
		{
			if (network_life_cycle_squad_is_leader())
			{
				match_assert(THIS_FILE, 1995, countdown_timer>=0);

				if (network_squad_session_set_countdown_timer(true, countdown_timer, _network_game_countdown_delayed_reason_none, user_index, false))
				{
					success = true;
				}
				else
				{
					error(_error_silent, "### ERROR user_interface_game_settings_start_countdown_timer: game session failed to start countdown");
				}
			}
			else
			{
				error(_error_silent, "### ERROR user_interface_game_settings_start_countdown_timer: we are not the leader of our game session");
			}
		}
		else if (game_start_status == _session_game_start_status_countdown)
		{
			long current_countdown_timer = user_interface_squad_get_countdown_timer();

			if (current_countdown_timer > accelerate_countdown_timer)
			{
				if (network_squad_session_set_countdown_timer(true, current_countdown_timer - 1, _network_game_countdown_delayed_reason_none, user_index, false))
				{
					success = true;
				}
				else
				{
					error(_error_silent, "### ERROR user_interface_game_settings_start_countdown_timer: game session failed to accelerate countdown");
				}
			}
		}
		else
		{
			error(_error_silent, "###ERROR user_interface_game_settings_start_countdown_timer() failed: game_start_status==#%d", game_start_status);
		}
	}
	else
	{
		error(_error_silent, "### ERROR user_interface_game_settings_start_countdown_timer: must have a valid user to accelerate countdown");
	}

	return success;
}

bool user_interface_squad_stop_countdown_timer(e_controller_index controller_index, long countdown_timer)
{
	long user_index = user_interface_controller_get_user_index(controller_index);
	bool success = false;

	match_assert(THIS_FILE, 2047, countdown_timer>=0);

	if (user_index != NONE)
	{
		if (network_squad_session_get_countdown_timer() != NONE)
		{
			bool send_update = false;
			bool countdown_running;
			e_network_game_countdown_delayed_reason delayed_reason = _network_game_countdown_delayed_reason_none;

			if (network_life_cycle_squad_is_leader())
			{
				send_update = true;
				countdown_running = false;
			}
			else if (user_interface_get_session_game_start_status(NULL) == _session_game_start_status_countdown)
			{
				send_update = true;
				countdown_running = true;
				delayed_reason = _network_game_countdown_delayed_reason_player;
			}

			if (send_update)
			{
				if (network_squad_session_set_countdown_timer(countdown_running, countdown_timer, delayed_reason, user_index, false))
				{
					success = true;
				}
				else
				{
					error(_error_silent, "### ERROR user_interface_game_settings_delay_countdown_timer: game session failed to %s countdown", countdown_running ? "delay" : "stop");
				}
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR user_interface_game_settings_stop_countdown_timer: must have a valid user to stop countdown");
	}

	return success;
}

bool user_interface_game_settings_get_map(e_campaign_id *campaign_id, e_map_id *map_id, s_map_id const **custom_map_id)
{
	wchar_t const *scenario_path = NULL;
	bool result = false;

	result = network_life_cycle_get_map(campaign_id, map_id, &scenario_path, custom_map_id);

	return result;
}

bool user_interface_game_settings_restore_preferred_map_and_game()
{
	s_game_variant game_variant;
	bool map_set = false;
	bool variant_set = false;
	e_map_id map_id = global_preferences_get_last_used_custom_game_map();

	if (map_id != _map_id_none)
	{
		map_set = user_interface_game_settings_set_map(_campaign_id_none, map_id);
	}

	if (!map_set)
	{
		map_id = levels_get_default_multiplayer_map_id();

		if (map_id != _map_id_none)
		{
			map_set = user_interface_game_settings_set_map(_campaign_id_none, map_id);

			if (!map_set)
			{
				error(_error_silent, "failed to load default multiplayer map (id: %d)", map_id);
			}
		}
	}

	if (map_set)
	{
		long variant_index = global_preferences_get_last_used_custom_game_variant(&game_variant);

		if (variant_index != NONE)
		{
			variant_set = user_interface_game_settings_set_game_variant(&game_variant);
		}

		if (!variant_set)
		{
			build_default_game_variant(&game_variant, _game_variant_type_slayer);
			variant_set = user_interface_game_settings_set_game_variant(&game_variant);
			match_assert(THIS_FILE, 2155, variant_set);
		}
	}

	return map_set && variant_set;
}

/* the name is ours */
bool user_interface_game_settings_set_default_game_variant()
{
	s_game_variant game_variant;
	bool variant_set = false;

	build_default_game_variant(&game_variant, _game_variant_type_slayer);
	variant_set = user_interface_game_settings_set_game_variant(&game_variant);
	match_assert(THIS_FILE, 2169, variant_set);

	return variant_set;
}

s_game_variant const *user_interface_game_settings_get_game_variant()
{
	s_game_variant const *result = NULL;

	result = network_life_cycle_get_game_variant();

	return result;
}

/* The variant as it may be shown: when the online service has not allowed its name, variant_buffer gets a copy with another one, and the result is NULL. The names are ours. */
s_game_variant const *user_interface_game_settings_get_game_variant_for_display(s_game_variant *variant_buffer, bool *name_replaced)
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();

	*name_replaced = false;

	if (variant != NULL)
	{
		if (TEST_BIT(variant->flags, _game_variant_built_in_bit))
		{
			return variant;
		}

		bool name_allowed = false;

		if (user_interface_squad_session_class_is_xbox_live() && (!online_string_verify(variant->name, &name_allowed) || !name_allowed))
		{
			*variant_buffer = *variant;
			online_strings_censor_variant_name(variant_buffer->name, NUMBEROF(variant_buffer->name));
			*name_replaced = true;

			return NULL;
		}

		return variant;
	}

	return NULL;
}

/* the name of the map of a game in the status of a squad; the names are ours */
wchar_t const *user_interface_squad_status_get_map_name(s_network_squad_status_data const *status, long game_index, wchar_t *name_buffer, long name_buffer_length, bool *name_replaced)
{
	*name_replaced = false;

	if (status->games[game_index].map_id != _map_id_none)
	{
		s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(status->games[game_index].map_id);

		if (level != NULL)
		{
			return multiplayer_ui_level_definition_get_name(level);
		}
		else
		{
			return g_no_map_name;
		}
	}

	if (user_interface_squad_session_class_is_xbox_live() &&
		!TEST_BIT(status->strings_checked, game_index == 0 ? _network_squad_status_string_first_map_name_bit : _network_squad_status_string_second_map_name_bit))
	{
		online_strings_censor_map_name(name_buffer, name_buffer_length);
		*name_replaced = true;

		return NULL;
	}

	return status->games[game_index].custom_map_id.map_name;
}

short user_interface_game_settings_get_campaign_difficulty()
{
	short difficulty = network_life_cycle_get_campaign_difficulty();

	return difficulty;
}

long user_interface_squad_get_countdown_timer()
{
	e_session_game_start_status start_status = user_interface_get_session_game_start_status(NULL);
	long countdown_timer = 0;

	if (start_status == _session_game_start_status_countdown)
	{
		countdown_timer = network_squad_session_get_countdown_timer();
		countdown_timer = MAX(countdown_timer, 0);
	}

	return countdown_timer;
}

long user_interface_squad_get_countdown_delaying_player()
{
	long delaying_player_index = NONE;

	delaying_player_index = network_squad_session_get_countdown_delayed_culprit();

	return delaying_player_index;
}

bool user_interface_squad_is_countdown_delayed_for_precaching()
{
	bool delayed_for_precache = false;

	if (network_squad_session_get_countdown_delayed_reason() == _network_game_countdown_delayed_reason_precache)
	{
		delayed_for_precache = true;
	}

	return delayed_for_precache;
}

bool user_interface_squad_in_or_after_countdown()
{
	e_life_cycle_state life_cycle_state = _life_cycle_state_none;
	e_session_game_start_status start_status = user_interface_get_session_game_start_status(NULL);
	bool result = false;

	if (network_initialized())
	{
		life_cycle_state = network_life_cycle_get_state();
	}

	if (start_status == _session_game_start_status_countdown)
	{
		result = true;
	}
	else if (life_cycle_state == _life_cycle_state_in_game || life_cycle_state == _life_cycle_state_start_game)
	{
		result = true;
	}

	return result;
}

bool user_interface_squad_session_class_is_xbox_live()
{
	return network_session_class_is_online(network_squad_session_get_session_class());
}

bool user_interface_networking_player_in_current_session(s_player_identifier const *player)
{
	match_assert(THIS_FILE, 2367, player!=NULL);

	return network_life_cycle_is_player_in_session(player);
}

void user_interface_reset_networking_to_pregame()
{
	if (network_life_cycle_squad_is_leader())
	{
		if (network_life_cycle_set_pre_game_state())
		{
		}
		else
		{
			error(_error_silent, "### ERROR user_interface_reset_networking_to_pregame: failed to return networking to pregame mode");
		}
	}
	else
	{
		error(_error_silent, "### ERROR user_interface_reset_networking_to_pregame: we are not the leader of a custom game");
	}
}

bool user_interface_squad_is_player_valid(long session_player_index)
{
	bool valid = false;

	if (session_player_index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(session_player_index);
		dword player_valid_flags;

		match_assert(THIS_FILE, 2410, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);

		if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, NULL))
		{
			valid = (absolute_index >= 0 && absolute_index < k_network_maximum_players_per_session);
			valid = valid && TEST_BIT(player_valid_flags, absolute_index);
		}
	}

	return valid;
}

bool user_interface_squad_are_player_stats_available(long player_index)
{
	bool valid = false;

	if (player_index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
		dword player_valid_flags;

		match_assert(THIS_FILE, 2432, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);

		if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, NULL))
		{
			valid = (absolute_index >= 0 && absolute_index < k_network_maximum_players_per_session);
			valid = valid && TEST_BIT(player_valid_flags, absolute_index);
		}
	}

	return valid;
}

long user_interface_squad_get_player_at_local_controller(e_controller_index controller_index)
{
	long player_index = NONE;
	long local_peer_index;
	long peer_count;
	s_network_session_peer const *peers;
	long player_count;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, &local_peer_index, NULL, NULL, &peer_count, &peers, &player_count, &player_valid_flags, &players))
	{
		match_assert(THIS_FILE, 2460, local_peer_index>=0 && local_peer_index<peer_count);

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			long test_player_index = peers[local_peer_index].user_player_indices[user_index];

			if (test_player_index != NONE)
			{
				match_assert(THIS_FILE, 2467, test_player_index>=0 && test_player_index<k_network_maximum_players_per_session);
				match_assert(THIS_FILE, 2468, TEST_BIT(player_valid_flags, test_player_index));

				if (players[test_player_index].controller_index == controller_index)
				{
					player_index = test_player_index;
					break;
				}
			}
		}
	}

	return player_index;
}

s_player_configuration const *user_interface_squad_get_player_data(long player_index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	s_player_configuration const *player_data = NULL;

	match_assert(THIS_FILE, 2492, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 2493, user_interface_squad_is_player_valid(player_index));

	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		if (TEST_BIT(player_valid_flags, absolute_index))
		{
			player_data = &players[absolute_index].current_player_data;
		}
	}

	return player_data;
}

bool user_interface_squad_is_local_player(long player_index)
{
	bool local_player = false;
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 2515, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 2516, user_interface_squad_is_player_valid(player_index));

	long local_peer_index;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, &local_peer_index, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		if (TEST_BIT(player_valid_flags, absolute_index) && players[absolute_index].peer_index == local_peer_index)
		{
			local_player = true;
		}
	}

	return local_player;
}

bool user_interface_squad_is_player_leader(long player_index)
{
	bool squad_leader = false;
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 2542, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 2543, user_interface_squad_is_player_valid(player_index));

	long leader_peer_index;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, NULL, NULL, &leader_peer_index, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		if (TEST_BIT(player_valid_flags, absolute_index) && players[absolute_index].peer_index == leader_peer_index)
		{
			squad_leader = true;
		}
	}

	return squad_leader;
}

short user_interface_squad_get_leader_absolute_index()
{
	short result = NONE;
	long leader_peer_index;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, NULL, NULL, &leader_peer_index, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		for (short player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(player_valid_flags, player_index) && players[player_index].peer_index == leader_peer_index)
			{
				result = player_index;
				break;
			}
		}
	}

	return result;
}

unsigned __int64 user_interface_squad_get_player_xuid(long player_index)
{
	unsigned __int64 xuid = 0;
	c_network_session *session = NULL;

	network_life_cycle_in_session(&session);
	s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);

	if (membership == NULL)
	{
		return 0;
	}

	csmemcpy(&xuid, &membership->players[player_index].player_identifier, sizeof(xuid));

	return xuid;
}

/* whether the privileges of the user allow text and voice with this player; the name is ours */
bool user_interface_squad_can_communicate_with_player(long player_index)
{
	if (!user_interface_squad_session_class_is_xbox_live())
	{
		return true;
	}

	if (player_index != user_interface_squad_get_player_at_local_controller(_controller0))
	{
		int privilege;

		XUserCheckPrivilege(0, _xlive_privilege_communications, &privilege);

		if (!privilege)
		{
			XUserCheckPrivilege(0, _xlive_privilege_communications_friends_only, &privilege);

			if (!privilege)
			{
				return false;
			}

			t_xuid xuid = user_interface_squad_get_player_xuid(player_index);

			if (xuid != 0 && !user_interface_friends_get()->is_friend(&xuid))
			{
				return false;
			}
		}
	}

	return true;
}

bool user_interface_network_player_is_in_squad(s_player_identifier const *identifier)
{
	bool player_in_squad = false;

	match_assert(THIS_FILE, 2593, identifier!=NULL);

	dword squad_player_valid_flags;
	s_network_session_player const *squad_players;

	if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &squad_player_valid_flags, &squad_players))
	{
		for (long test_player_index = 0; test_player_index < k_network_maximum_players_per_session && !player_in_squad; test_player_index++)
		{
			if (TEST_BIT(squad_player_valid_flags, test_player_index))
			{
				s_player_identifier const *player_identifier = &squad_players[test_player_index].player_identifier;

				player_in_squad = online_users_are_identical((s_xuid const *)player_identifier, (s_xuid const *)identifier, true);
			}
		}
	}

	return player_in_squad;
}

long user_interface_session_get_player_index(s_player_identifier const *identifier, c_network_session const *session)
{
	long result = NONE;

	match_assert(THIS_FILE, 2620, identifier!=NULL);
	match_assert(THIS_FILE, 2621, session!=NULL);

	if (session != NULL && identifier != NULL && session->established())
	{
		s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);

		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(membership->player_valid_flags, player_index))
			{
				s_player_identifier const *player_identifier = &membership->players[player_index].player_identifier;

				if (online_users_are_identical((s_xuid const *)player_identifier, (s_xuid const *)identifier, true))
				{
					result = player_index;
					break;
				}
			}
		}
	}

	return result;
}

long user_interface_network_player_get_player_index(s_player_identifier const *identifier)
{
	long result = NONE;
	c_network_session *session = NULL;

	if (network_life_cycle_in_session(&session))
	{
		result = user_interface_session_get_player_index(identifier, session);
	}

	return result;
}

long user_interface_squad_get_player_index(s_player_identifier const *identifier)
{
	long player_index = NONE;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		player_index = user_interface_session_get_player_index(identifier, session);
	}

	return player_index;
}

long get_initial_countdown_timer()
{
	long timer;

	if (user_interface_squad_get_machine_count() > 1)
	{
		timer = k_initial_countdown_timer;
	}
	else
	{
		timer = k_initial_countdown_timer;
	}

	return timer;
}

void user_interface_network_update_live_service_qos(s_transport_qos_result const *qos_result, e_online_nat_type nat_type)
{
	match_assert(THIS_FILE, 2749, qos_result);
	match_assert(THIS_FILE, 2750, nat_type>=0 && nat_type<k_online_nat_type_count);

	error(_error_silent,
		"qos to live service: probes %d/%d ping min/med %d/%d bw dn/up %.1f/%.1f NAT type %d",
		qos_result->probes_sent,
		qos_result->probes_received,
		qos_result->ping_msec_minimum,
		qos_result->ping_msec_median,
		((real)qos_result->bandwidth_downstream_bps) / 1024.0f,
		((real)qos_result->bandwidth_upstream_bps) / 1024.0f,
		nat_type);

	data_mine_insert_qos_service(qos_result, nat_type);
	network_bandwidth_notify_live_service_qos_measurement(qos_result);
	network_session_interface_set_live_service_qos(qos_result, nat_type);
}

bool user_interface_network_get_live_connection_info(s_transport_qos_result *qos_result, e_online_nat_type *nat_type, long *estimated_bandwidth_bps, long *max_machine_count)
{
	return network_session_interface_get_live_connection_info(qos_result, nat_type, estimated_bandwidth_bps, max_machine_count);
}

void user_interface_networking_set_xbox_booted_from_session(bool booted)
{
	g_user_interface_networking_globals.xbox_booted_from_session = booted;
}

void user_interface_networking_set_xbox_voluntarily_left_session(bool left)
{
	g_user_interface_networking_globals.xbox_voluntarily_left_session = left;
}

/* the name is ours */
bool user_interface_squad_get_map_file_name(wchar_t *name, long maximum_character_count)
{
	bool success = false;
	c_network_session *session = NULL;

	if (network_life_cycle_in_session(&session))
	{
		success = session->get_map_file_path(name, maximum_character_count);
	}

	return success;
}

/* whether a player who lacks the custom map of the squad may load it from the server */
e_squad_map_download_status user_interface_squad_get_map_download_status()
{
	e_squad_map_download_status status = _squad_map_download_status_available;

	if (network_squad_session_get_session_class() != _network_session_class_xbox_live)
	{
		status = _squad_map_download_status_not_xbox_live;
	}
	else if (!user_interface_guide_get()->has_multiplayer_privilege())
	{
		status = _squad_map_download_status_no_multiplayer_privilege;
	}
	else if (network_squad_session_in_game())
	{
		status = _squad_map_download_status_in_game;
	}
	else
	{
		e_campaign_id campaign_id;
		e_map_id map_id;
		s_map_id const *custom_map_id = NULL;

		if (user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id))
		{
			if (map_id == _map_id_none && custom_map_id != NULL)
			{
				bool name_allowed = false;

				if (online_string_verify(custom_map_id->map_name, &name_allowed))
				{
					if (!name_allowed)
					{
						status = _squad_map_download_status_map_name_rejected;
					}
				}
				else
				{
					status = _squad_map_download_status_map_name_not_verified;
				}
			}
			else
			{
				status = _squad_map_download_status_no_custom_map;
			}
		}
	}

	return status;
}

/* the name is ours */
bool user_interface_squad_is_player_downloading_map(long player_index)
{
	bool downloading = false;

	if (user_interface_squad_is_player_valid(player_index))
	{
		long peer_count;
		s_network_session_peer const *peers;
		long player_count;
		s_network_session_player const *players;

		if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, &peer_count, &peers, &player_count, NULL, &players))
		{
			long peer = players[player_index].peer_index;

			match_assert(THIS_FILE, 2871, peer != NONE);

			if (peers[peer].properties.peer_map_status == _network_session_map_status_downloading)
			{
				downloading = true;
			}
		}
	}

	return downloading;
}

void user_interface_networking_enumerate_network_adapters(void)
{
	network_configuration_enumerate_adapters();
}

long user_interface_networking_get_network_adapter_count(void)
{
	return network_configuration_get_adapter_count();
}

long user_interface_networking_get_network_adapter_index(void)
{
	return network_configuration_get_adapter_index();
}

void user_interface_networking_select_network_adapter(long adapter_index)
{
	network_configuration_select_adapter(adapter_index);
}

void user_interface_networking_get_network_adapter_name(long adapter_index, wchar_t *string, unsigned long string_count)
{
	network_configuration_get_adapter_display_name(adapter_index, string, string_count);
}

/* the guide's list of the other players in the squad; the name is ours */
void user_interface_squad_show_player_list()
{
	c_network_session *session = NULL;

	if (!g_player_list_active && network_life_cycle_in_squad_session(&session) && session->established())
	{
		long local_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, NULL);

		match_assert(THIS_FILE, 3690, membership);

		long player_count = 0;

		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(membership->player_valid_flags, player_index) && membership->players[player_index].peer_index != local_peer_index)
			{
				g_player_list_users[player_count].xuid = *(t_xuid const *)&membership->players[player_index].player_identifier;
				g_player_list_users[player_count].custom_text[0] = 0;
				player_count++;
			}
		}

		if (player_count != 0)
		{
			csmemset(&g_player_list_overlapped, 0, sizeof(g_player_list_overlapped));
			csmemset(&g_player_list_result, 0, sizeof(g_player_list_result));

			if (XShowCustomPlayerListUI(
				0,
				0,
				k_player_list_titles[get_current_language()],
				k_player_list_descriptions[get_current_language()],
				NULL,
				0,
				g_player_list_users,
				player_count,
				NULL,
				NULL,
				&g_player_list_result,
				&g_player_list_overlapped) == 0)
			{
				g_player_list_active = true;
			}
		}
	}
}

/* the name is ours */
void user_interface_squad_update_player_list()
{
	if (g_player_list_active && !xlive_overlapped_is_pending(&g_player_list_overlapped))
	{
		g_player_list_active = false;
	}
}

/* joins when the user may, and says why not otherwise; the names are ours */
void user_interface_try_to_join_squad(s_network_squad_status_data const *status, e_controller_index controller_index)
{
	bool success = false;

	if (status != NULL)
	{
		short open_slot_count = status->open_private_slot_count + status->open_public_slot_count;

		if (open_slot_count > 0)
		{
			bool open = status->session_privacy_mode == _network_game_privacy_open;
			bool invitation_only_server = status->server_hosted && status->session_privacy_mode == _network_game_privacy_invitation_only;
			bool gold_only = status->session_privacy_mode == _network_game_privacy_gold_only;
			bool gold_allowed = gold_only && user_interface_guide_get()->has_multiplayer_privilege();
			bool gold_missing = gold_only && !user_interface_guide_get()->has_multiplayer_privilege();
			bool map_allowed = status->games[0].map_id != _map_id_none || user_interface_guide_get()->has_user_created_content_privilege();

			if ((open || invitation_only_server || gold_allowed) && map_allowed)
			{
				success = true;
			}
			else if (gold_missing)
			{
				display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_join_gold_game_not_allowed, _console_window, user_interface_controller_get_signed_in_controllers_mask(), NULL, NULL);
			}
			else if (!open)
			{
				display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_join_locked_game_not_allowed, _console_window, user_interface_controller_get_signed_in_controllers_mask(), NULL, NULL);
			}
			else if (!map_allowed)
			{
				display_error_dialog_ok_with_text(_user_interface_channel_game_error, _ui_error_join_locked_game_not_allowed, _console_window, user_interface_controller_get_signed_in_controllers_mask(), NULL, NULL, NULL, custom_map_get_member_content_disabled_text());
			}
		}
		else
		{
			display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_join_game_full, _console_window, user_interface_controller_get_signed_in_controllers_mask(), NULL, NULL);
		}
	}

	if (success)
	{
		user_interface_join_squad_from_status(status, controller_index);
	}
	else
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
}

void user_interface_try_to_join_available_squad(long available_squad_index, e_controller_index controller_index)
{
	if (available_squad_index != NONE && user_interface_available_squad_exists(available_squad_index))
	{
		user_interface_try_to_join_squad(user_interface_available_squad_get_status(available_squad_index), controller_index);
	}
	else
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
}

/* ---------- private code */

static void user_interface_recover_from_disconnection(e_session_game_mode current_mode, e_session_game_mode network_mode, e_screen_id current_screen)
{
	e_active_multiplayer_mode active_mode;

	if (network_mode != _session_game_mode_none)
	{
		active_mode = user_interface_get_active_multiplayer_mode();

		if (active_mode != _active_multiplayer_mode_none)
		{
			g_last_active_multiplayer_mode = active_mode;
		}
	}
	else
	{
		if (main_game_change_in_progress())
		{
			return;
		}

		short signed_in_mask = user_interface_controller_get_signed_in_controllers_mask();
		bool load_main_menu;
		bool load_syslink;
		load_syslink = false;
		load_main_menu = false;
		c_screen_widget_setup_parameters setup_params;

		active_mode = g_last_active_multiplayer_mode;
		g_last_active_multiplayer_mode = _active_multiplayer_mode_none;

		switch (current_mode)
		{
		case _session_game_mode_none:
			break;

		case _session_game_mode_ingame:
			if (simulation_aborted() || (game_is_networked() && !game_is_playback()))
			{
				if (g_user_interface_networking_globals.xbox_voluntarily_left_session)
				{
					network_connection_lost_return_to_main_menu(k_no_controller);
				}
				else
				{
					e_ui_error error_code = _ui_error_none;
					bool display_ok_cancel = false;
					bool (*ok_callback)(e_controller_index controller_index) = network_connection_lost_return_to_main_menu;
					bool (*cancel_button_callback)(e_controller_index controller_index) = NULL;

					if (g_user_interface_networking_globals.xbox_booted_from_session)
					{
						error_code = _ui_error_booted_from_session;
						g_user_interface_networking_globals.xbox_booted_from_session = false;
					}
					else
					{
						switch (active_mode)
						{
						case _active_multiplayer_mode_splitscreen_coop:
						case _active_multiplayer_mode_splitscreen_custom:
							network_connection_lost_return_to_main_menu(k_no_controller);
							break;

						case _active_multiplayer_mode_system_link_coop:
						case _active_multiplayer_mode_system_link_custom:
							error_code = _ui_error_system_link_connection_lost;
							break;

						case _active_multiplayer_mode_xbox_live_coop:
						case _active_multiplayer_mode_xbox_live_custom:
						case _active_multiplayer_mode_xbox_live_matchmaking:
							if (online_connection_established())
							{
								error_code = _ui_error_connection_to_host_lost;
							}
							else
							{
								error_code = _ui_error_xblive_connection_to_xbox_live_lost;
								display_ok_cancel = true;
								ok_callback = xbox_live_logon_failure_proceed_to_trouble_shooter;
								cancel_button_callback = xbox_live_logon_failure_default_callback;
							}
							break;
						}
					}

					if (error_code != _ui_error_none && !user_interface_dialog_error_active(_user_interface_channel_game_error, _console_window, error_code))
					{
						if (display_ok_cancel)
						{
							display_error_dialog_ok_cancel(_user_interface_channel_game_error, error_code, _console_window, user_interface_controller_get_signed_in_controllers_mask(), ok_callback, cancel_button_callback, NULL);
						}
						else
						{
							match_assert(THIS_FILE, 2998, cancel_button_callback==NULL);
							display_error_dialog_ok(_user_interface_channel_game_error, error_code, _console_window, user_interface_controller_get_signed_in_controllers_mask(), ok_callback, NULL);
						}
					}
				}
			}
			break;

		case _session_game_mode_browsing:
			break;

		case _session_game_mode_pregame:
			{
				bool handled = false;

				switch (active_mode)
				{
				case _active_multiplayer_mode_splitscreen_coop:
				case _active_multiplayer_mode_splitscreen_custom:
					match_unreachable(THIS_FILE, 3032);
					break;

				case _active_multiplayer_mode_system_link_coop:
				case _active_multiplayer_mode_system_link_custom:
					if (current_screen == _screen_multiplayer_pregame_lobby)
					{
						handled = user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_network_squad_browser);

						if (!handled)
						{
							handled = user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_main_menu);

							if (!handled)
							{
								load_syslink = true;
								handled = true;
							}
						}
					}
					break;

				case _active_multiplayer_mode_xbox_live_coop:
				case _active_multiplayer_mode_xbox_live_custom:
					if (current_screen == _screen_multiplayer_pregame_lobby)
					{
						handled = true;
					}
					break;

				case _active_multiplayer_mode_xbox_live_matchmaking:
					if (current_screen == _screen_multiplayer_pregame_lobby)
					{
						handled = user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_xbox_live_main_menu);
					}
					else if (active_mode == _active_multiplayer_mode_xbox_live_matchmaking &&
						(current_screen == _screen_playlist_listing_online || current_screen == _screen_playlist_listing_online_game_options || current_screen == _screen_playlist_listing_offline))
					{
						handled = true;
					}
					break;
				}

				if (handled)
				{
					break;
				}
			}
			// fall through

		case _session_game_mode_postgame:
			if (current_screen == _screen_postgame_statistics)
			{
				switch (active_mode)
				{
				case _active_multiplayer_mode_splitscreen_coop:
				case _active_multiplayer_mode_splitscreen_custom:
					match_unreachable(THIS_FILE, 3098);
					break;

				case _active_multiplayer_mode_system_link_coop:
				case _active_multiplayer_mode_system_link_custom:
					load_syslink = true;
					break;

				case _active_multiplayer_mode_xbox_live_coop:
				case _active_multiplayer_mode_xbox_live_custom:
				case _active_multiplayer_mode_xbox_live_matchmaking:
					load_main_menu = true;
					break;
				}
				break;
			}
			// fall through

		default:
			error(_error_silent, "networking has gone down, trying to recover UI");
			load_main_menu = true;
			break;
		}

		if (load_syslink)
		{
			setup_params.initialize_with_flags(
				FLAG(_screen_widget_setup_going_backward_bit) | FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
				signed_in_mask, _user_interface_channel_gameshell_screen, _console_window, c_screen_network_squad_browser::load_for_system_link);
			setup_params.load();
		}
		else if (load_main_menu)
		{
			if (online_connection_established())
			{
				setup_params.initialize_with_flags(
					FLAG(_screen_widget_setup_going_backward_bit) | FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
					signed_in_mask, _user_interface_channel_gameshell_screen, _console_window, c_screen_bungie_news::load);
				setup_params.load();
			}
			else
			{
				user_interface_controller_sign_out_all();
				user_interface_enter_game_shell(_main_menu_entry_point_default);
			}
		}
	}
}

static e_session_game_mode user_interface_get_current_user_interface_game_mode(e_screen_id screen_id)
{
	e_session_game_mode mode = _session_game_mode_none;

	if (game_in_progress() && !game_is_ui_shell())
	{
		mode = _session_game_mode_ingame;
	}
	else
	{
		e_active_multiplayer_mode active_mode = user_interface_get_active_multiplayer_mode();

		switch (screen_id)
		{
		case _screen_network_squad_browser:
		case _screen_filter_select:
			mode = _session_game_mode_browsing;
			break;

		case _screen_matchmaking_progress:
			mode = _session_game_mode_matchmaking;
			break;

		case _screen_multiplayer_pregame_lobby:
		case _screen_squad_settings:
		case _screen_squad_game_settings:
		case _screen_squad_privacy_settings:
			mode = _session_game_mode_pregame;
			break;

		case _screen_playlist_map_select:
		case _screen_custom_game_map_select:
			switch (active_mode)
			{
			case _active_multiplayer_mode_none:
				mode = _session_game_mode_none;
				break;
			default:
				mode = _session_game_mode_pregame;
				break;
			}
			break;

		case _screen_custom_game_menu:
		case _screen_slayer_quick_options:
		case _screen_king_of_the_hill_quick_options:
		case _screen_oddball_quick_options:
		case _screen_juggernaut_quick_options:
		case _screen_capture_the_flag_quick_options:
		case _screen_assault_quick_options:
		case _screen_territories_quick_options:
			mode = _session_game_mode_pregame;
			break;

		case _screen_custom_game_profile_select_editing:
		case _screen_game_engine_category:
		case _screen_game_engine_category_play:
		case _screen_custom_game_profile_select_play:
			switch (active_mode)
			{
			case _active_multiplayer_mode_none:
				mode = _session_game_mode_none;
				break;
			default:
				mode = _session_game_mode_pregame;
				break;
			}
			break;

		case _screen_playlist_listing_edit:
			mode = _session_game_mode_none;
			break;

		case _screen_playlist_listing_online:
		case _screen_playlist_listing_online_game_options:
			mode = _session_game_mode_none;
			break;

		case _screen_playlist_listing_offline:
			mode = _session_game_mode_pregame;
			break;

		case _screen_postgame_statistics:
			mode = _session_game_mode_postgame;
			break;
		}
	}

	return mode;
}

static void user_interface_load_appropriate_screen(e_session_game_mode current_mode, e_screen_id current_screen, e_session_game_mode network_mode)
{
	if (current_mode == _session_game_mode_ingame && simulation_starting_up() && game_is_networked() && !game_is_playback())
	{
		if (current_screen != _screen_network_transition_progress)
		{
			load_console_screen(user_interface_controller_get_signed_in_controllers_mask(), c_screen_network_transition_progress::load);
		}
	}
	else if (network_mode != _session_game_mode_none && network_mode != current_mode)
	{
		bool handled = false;

		if (current_mode == _session_game_mode_ingame)
		{
			switch (network_mode)
			{
			case _session_game_mode_unused4:
				handled = true;
				break;

			case _session_game_mode_postgame:
				main_menu_launch_postgame();
				handled = true;
				break;

			default:
				main_menu_launch();
				handled = true;
				break;
			}
		}
		else if (network_mode == _session_game_mode_ingame)
		{
		}
		else if ((user_interface_matchmaking_failed() || user_interface_matchmaking_aborted()) &&
			g_last_matchmaking_status != user_interface_matchmaking_get_status())
		{
			g_last_matchmaking_status = user_interface_matchmaking_get_status();
			handled = true;
		}
		else if (user_interface_matchmaking_in_progress())
		{
			handled = true;
		}
		else
		{
			switch (network_mode)
			{
			case _session_game_mode_joining:
				{
					long matchmaking_status = user_interface_matchmaking_get_status();

					bool joining_match = matchmaking_status >= 7 && matchmaking_status <= 10;

					if (!joining_match && current_screen != _screen_squad_join_progress_dialog && current_screen != _screen_matchmaking_progress)
					{
						load_console_screen(user_interface_controller_get_signed_in_controllers_mask(), c_screen_squad_join_progress_dialog::load);
					}
					handled = true;
				}
				break;

			case _session_game_mode_browsing:
				if (current_mode == _session_game_mode_browsing)
				{
					handled = true;
				}
				break;

			case _session_game_mode_matchmaking:
				if (current_screen != _screen_matchmaking_progress && current_screen != _screen_bungie_news)
				{
					load_console_screen(user_interface_controller_get_signed_in_controllers_mask(), c_screen_matchmaking_progress::load);
				}
				handled = true;
				break;

			case _session_game_mode_pregame:
				{
					bool should_load = false;

					switch (current_mode)
					{
					case _session_game_mode_browsing:
						should_load = true;
						break;
					case _session_game_mode_postgame:
						should_load = true;
						break;
					case _session_game_mode_none:
						should_load = true;
						break;
					}

					should_load &= (user_interface_controller_get_signed_in_controller_count() > 0);

					if (should_load)
					{
						c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *);

						if (user_interface_is_this_active_mode_xbox_live(user_interface_get_active_multiplayer_mode()))
						{
							user_interface_go_back_multiple(_user_interface_channel_online_menu, _console_window, 2);
							load_function = c_screen_multiplayer_pregame_lobby::load_for_xbox_live;
						}
						else
						{
							load_function = c_screen_multiplayer_pregame_lobby::load;
						}

						load_console_screen(NONE, load_function);
						handled = true;
					}
				}
				break;

			case _session_game_mode_unused4:
				handled = true;
				break;

			case _session_game_mode_postgame:
				if (user_interface_is_this_active_mode_xbox_live(user_interface_get_active_multiplayer_mode()))
				{
					user_interface_go_back(_user_interface_channel_online_menu, _console_window);
				}
				user_interface_load_postgame_stats();
				handled = true;
				break;
			}
		}

		if (!handled)
		{
			error(_error_silent, "networking in mode %s but we can't get there, goodbye!", user_interface_get_session_game_mode_string(network_mode));
			user_interface_leave_squad(false);
		}
	}
	else if (current_screen != _screen_press_start_introduction && current_screen != _screen_esrb_warning &&
		!main_startup_sequence_pending() && !bink_playback_active() &&
		game_in_progress() && game_is_ui_shell() &&
		user_interface_controller_get_signed_in_controller_count() == 0)
	{
		main_menu_launch();
	}
}

static char const *user_interface_get_session_game_mode_string(e_session_game_mode mode)
{
	char const *result = "<unknown mode>";

	switch (mode)
	{
	case _session_game_mode_none:
		result = "none";
		break;
	case _session_game_mode_joining:
		result = "joining";
		break;
	case _session_game_mode_browsing:
		result = "browsing";
		break;
	case _session_game_mode_pregame:
		result = "pregame";
		break;
	case _session_game_mode_ingame:
		result = "ingame";
		break;
	case _session_game_mode_postgame:
		result = "postgame";
		break;
	case _session_game_mode_matchmaking:
		result = "matchmaking";
		break;
	}

	return result;
}

static long user_interface_local_player_count()
{
	long user_count = 0;

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_is_player_profile_valid(controller_index))
		{
			user_count++;
		}
	}

	return user_count;
}

static long get_another_squad_member()
{
	long another_member_index = NONE;

	for (long test_player_index = 0; test_player_index < k_network_maximum_players_per_session; test_player_index++)
	{
		if (user_interface_squad_is_player_valid(test_player_index) && !user_interface_squad_is_local_player(test_player_index))
		{
			another_member_index = test_player_index;
			break;
		}
	}

	return another_member_index;
}
