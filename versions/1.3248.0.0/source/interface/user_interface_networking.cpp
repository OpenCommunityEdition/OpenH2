#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_networking.cpp"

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

static long get_another_squad_member();

/* ---------- globals */

static s_user_interface_networking_globals g_user_interface_networking_globals;

/* ---------- public code */

e_active_multiplayer_mode user_interface_get_active_multiplayer_mode();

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

bool user_interface_available_squads_initialize(bool system_link, s_network_search_criteria const *criteria)
{
	return network_search_start(system_link, k_maximum_available_squads, criteria);
}

void user_interface_available_squads_dispose()
{
	network_search_stop();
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
	match_assert(THIS_FILE, 529, out_name_buffer!=NULL);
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

bool user_interface_join_squad_active()
{
	return network_life_cycle_is_join_in_progress();
}

void user_interface_join_available_squad(long available_squad_index, e_controller_index controller_index)
{
	match_assert(THIS_FILE, 737, user_interface_available_squad_exists(available_squad_index));
	user_interface_join_squad_from_status(user_interface_available_squad_get_status(available_squad_index), controller_index);
}

void user_interface_join_squad_from_status(s_network_squad_status_data const *status, e_controller_index controller_index);

void user_interface_join_squad_terminate()
{
	network_life_cycle_join_abort();
}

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

bool user_interface_squad_is_hosted_by_server()
{
	return user_interface_squad_is_dedicated();
}

bool user_interface_squad_get_server_xuid(unsigned __int64 *server_xuid)
{
	return network_squad_session_get_server_xuid(server_xuid);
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
			match_assert(THIS_FILE, 1177, player_index>=0 && player_index<k_network_maximum_players_per_session);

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

bool user_interface_squad_local_peer_failed_precaching(long *map_id)
{
	return false;
}

e_session_game_start_status user_interface_get_session_game_start_status(real *progress);

bool user_interface_game_settings_set_custom_map(s_map_id const *map_id)
{
	bool success = network_squad_session_set_custom_map(map_id);

	if (success)
	{
		global_preferences_set_last_used_custom_game_map_id(map_id);
	}

	return success;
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
				match_assert(THIS_FILE, 1958, countdown_timer>=0);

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

	match_assert(THIS_FILE, 2010, countdown_timer>=0);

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

bool user_interface_game_settings_get_map(s_halo_guid *campaign_id, s_halo_guid *map_id, s_map_id const **custom_map_id)
{
	wchar_t const *scenario_path = NULL;
	bool result = false;

	result = network_life_cycle_get_map(campaign_id, map_id, &scenario_path, custom_map_id);

	return result;
}

s_game_variant const *user_interface_game_settings_get_game_variant()
{
	s_game_variant const *result = NULL;

	result = network_life_cycle_get_game_variant();

	return result;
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

bool user_interface_networking_player_in_current_session(s_player_identifier const *player)
{
	match_assert(THIS_FILE, 2331, player!=NULL);

	return network_life_cycle_is_player_in_session(player);
}

bool user_interface_squad_is_player_valid(long session_player_index)
{
	bool valid = false;

	if (session_player_index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(session_player_index);
		dword player_valid_flags;

		match_assert(THIS_FILE, 2376, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);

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
		match_assert(THIS_FILE, 2426, local_peer_index>=0 && local_peer_index<peer_count);

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			long test_player_index = peers[local_peer_index].user_player_indices[user_index];

			if (test_player_index != NONE)
			{
				match_assert(THIS_FILE, 2433, test_player_index>=0 && test_player_index<k_network_maximum_players_per_session);
				match_assert(THIS_FILE, 2434, TEST_BIT(player_valid_flags, test_player_index));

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

bool user_interface_squad_is_local_player(long player_index);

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

long user_interface_session_get_player_index(s_player_identifier const *identifier, c_network_session const *session);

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

bool user_interface_network_get_live_connection_info(s_transport_qos_result *qos_result, e_online_nat_type *nat_type, long *estimated_bandwidth_bps, long *max_machine_count)
{
	return network_session_interface_get_live_connection_info(qos_result, nat_type, estimated_bandwidth_bps, max_machine_count);
}

void user_interface_networking_set_xbox_voluntarily_left_session(bool left)
{
	g_user_interface_networking_globals.xbox_voluntarily_left_session = left;
}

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

			match_assert(THIS_FILE, 2904, peer != NONE);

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

void user_interface_networking_get_network_adapter_name(long adapter_index, wchar_t *string, unsigned long string_count)
{
	network_configuration_get_adapter_display_name(adapter_index, string, string_count);
}

void user_interface_try_to_join_squad(s_network_squad_status_data const *status, e_controller_index controller_index);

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

void user_interface_simulation_describe_status(string_id *status_string, real *progress)
{
	match_assert(THIS_FILE, 1236, status_string!=NULL);
	match_assert(THIS_FILE, 1237, progress!=NULL);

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

long user_interface_networking_get_network_adapter_count(void)
{
	return network_configuration_get_adapter_count();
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

bool user_interface_squad_is_countdown_delayed_for_precaching()
{
	bool delayed_for_precache = false;

	if (network_squad_session_get_countdown_delayed_reason() == _network_game_countdown_delayed_reason_precache)
	{
		delayed_for_precache = true;
	}

	return delayed_for_precache;
}

bool user_interface_squad_local_map_is_precached()
{
	e_network_session_map_status map_status = network_life_cycle_get_local_map_precache_status(NULL);

	return map_status == _network_session_map_status_precached || map_status == _network_session_map_status_loaded;
}

bool user_interface_network_player_is_in_squad(s_player_identifier const *identifier)
{
	bool player_in_squad = false;

	match_assert(THIS_FILE, 2583, identifier!=NULL);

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

bool user_interface_squad_are_player_stats_available(long player_index)
{
	bool valid = false;

	if (player_index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
		dword player_valid_flags;

		match_assert(THIS_FILE, 2398, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);

		if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, NULL))
		{
			valid = (absolute_index >= 0 && absolute_index < k_network_maximum_players_per_session);
			valid = valid && TEST_BIT(player_valid_flags, absolute_index);
		}
	}

	return valid;
}
