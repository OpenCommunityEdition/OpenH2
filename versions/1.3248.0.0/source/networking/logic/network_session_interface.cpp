#include "mcc/vista.h"

/*
NETWORK_SESSION_INTERFACE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "shell/halo_guid.h"
#include "cseries/cseries_errors.h"
#ifndef TAG_BUILD
#include "memory/crc.h" /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "cache/cache_files.h"
#include "cseries/sort.h"
#include "data_mining/data_mining.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/players.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/loading.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/messages/network_messages.h"
#include "networking/network_configuration.h"
#include "networking/network_connectivity_model.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_map_download.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_nat.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_ui.h"
#include "networking/session/network_session_virtual_couch.h"
#include "networking/session/network_session_vote_state.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "text/unicode.h"

/* ---------- constants */

#undef memcmp
#undef memcpy
#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\network_session_interface.cpp"

enum
{
	k_network_latency_minimum_msec = 50,
	k_network_latency_maximum_msec = 2000,
};

enum e_network_session_interface_user_state
{
	_network_session_interface_user_state_none = 0,
	_network_session_interface_user_state_waiting,
	_network_session_interface_user_state_needs_add,
	_network_session_interface_user_state_add_failed,
	_network_session_interface_user_state_needs_properties,
	_network_session_interface_user_state_properties_changed,
	_network_session_interface_user_state_ready,
	k_network_session_interface_user_state_count,
};

/* ---------- types */

struct s_player_status
{
	long player_index;
	long player_score;
	long team_score;
	s_player_identifier identifier;
	s_player_configuration configuration;
};

struct s_network_session_interface_user
{
	bool user_exists;
	s_player_identifier user_identifier;
	e_controller_index controller_index;
	s_player_configuration player_data;
	dword player_voice_settings;
	dword player_text_chat;
	dword user_add_timestamp[k_network_maximum_sessions];
	dword user_update_timestamp[k_network_maximum_sessions];
	dword user_remove_timestamp[k_network_maximum_sessions];
	bool user_add_failed[k_network_maximum_sessions];
};

struct s_network_session_interface_globals
{
	bool initialized;
	wchar_t machine_name[16];
	wchar_t session_name[32];
	bool live_service_qos_valid;
	s_transport_qos_result live_service_qos_result;
	e_online_nat_type live_nat_type;
	long live_estimated_bandwidth_bps;
	long live_max_machine_count;
	e_network_session_map_status current_map_status;
	long current_map_progress_percentage;
	byte unknownA4[4];
	s_network_session_interface_user users[k_number_of_users];
	long session_connection_identifier[k_network_maximum_sessions];
	dword peer_update_timestamp[k_network_maximum_sessions];
	long membership_update_number[k_network_maximum_sessions];
	s_game_variant variant[k_network_maximum_sessions];
	byte unknown_after_variant[0x28];
	c_network_session_manager *session_manager;
};

static_assert(sizeof(s_network_session_interface_globals) == 0x630, "s_network_session_interface_globals");

/* ---------- prototypes */

/* The shared shell flag that permits the host to change session parameters. */
bool shell_flag_14(void);
bool levels_get_multiplayer_team_count(s_halo_guid const &mcc_map_id, long game_engine_index, long *team_count);

bool compare_player_status(void const *a, void const *b, void const *unused);
void network_session_interface_update_local_state();
void network_session_update_peer_properties(c_network_session *session, s_network_session_peer const *peer);
void network_session_calculate_peer_connectivity(c_network_session *session, s_network_session_peer_connectivity *connectivity);
void network_session_update_user_addition(c_network_session *session, long user_index, long player_index, s_network_session_player const *player);
void network_session_update_user_removal(c_network_session *session, long user_index, long player_index, s_network_session_player const *player);
void network_session_update_user_properties(c_network_session *session, long user_index, long player_index, s_network_session_player const *player);
void network_session_check_properties(c_network_session *session);

/* ---------- globals */

/* what the map of the session is, for the files that copy maps in advance; the names are ours */
static e_map_id g_current_map_id = _map_id_none;
static long g_available_team_count = NONE;
static bool g_current_map_failed_to_load;

static s_network_session_interface_globals session_interface_globals;

/* ---------- code */

bool network_session_interface_initialize(
	c_network_session_manager *session_manager)
{
	memset(&session_interface_globals, 0, sizeof(session_interface_globals));
	session_interface_globals.session_manager = session_manager;
	session_interface_globals.initialized = true;
	return session_interface_globals.initialized;
}

void network_session_interface_dispose()
{
	memset(&session_interface_globals, 0, sizeof(session_interface_globals));
}

void network_session_interface_update()
{
	c_network_session *session = NULL;
	match_assert(THIS_FILE, 194, session_interface_globals.initialized);

	network_session_interface_update_local_state();

	for (long session_index = 0; session_index < k_network_maximum_sessions; session_index++)
	{
		session = session_interface_globals.session_manager->get_session(session_index);
		if (!session->disconnected())
		{
			network_session_update_properties(session);
		}
	}
}

void network_session_interface_reset(
	long session_index)
{
	match_assert(THIS_FILE, 217, session_index>=0 && session_index<k_network_maximum_sessions);

	session_interface_globals.peer_update_timestamp[session_index] = 0;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		session_interface_globals.users[user_index].user_add_timestamp[session_index] = 0;
		session_interface_globals.users[user_index].user_update_timestamp[session_index] = 0;
		session_interface_globals.users[user_index].user_remove_timestamp[session_index] = 0;
		session_interface_globals.users[user_index].user_add_failed[session_index] = false;
	}
}

bool network_squad_session_is_joinable()
{
	bool is_joinable = false;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		s_network_session_membership const *session_membership = session->get_session_membership(NULL, NULL);
		is_joinable = session->get_privacy_mode() == _network_game_privacy_open || session->get_privacy_mode() == _network_game_privacy_gold_only;
		is_joinable = is_joinable && session_membership->player_count < session->get_maximum_player_count();
		is_joinable = is_joinable && session->get_campaign_difficulty() == NONE;
	}

	return is_joinable;
}

bool network_squad_session_get_membership(
	long *update_number,
	long *local_peer_index,
	long *host_peer_index,
	long *leader_peer_index,
	long *peer_count,
	s_network_session_peer const **peers,
	long *player_count,
	dword *player_valid_flags,
	s_network_session_player const **players)
{
	c_network_session *session = NULL;
	bool success = false;

	if (network_life_cycle_in_squad_session(&session))
	{
		success = network_session_get_membership(
			session,
			update_number,
			local_peer_index,
			host_peer_index,
			leader_peer_index,
			peer_count,
			peers,
			player_count,
			player_valid_flags,
			players);
	}

	return success;
}

long network_squad_session_get_maximum_player_count()
{
	long maximum_player_count = k_network_maximum_players_per_session;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		maximum_player_count = session->get_maximum_player_count();
	}

	return maximum_player_count;
}

bool network_squad_session_set_maximum_player_count(
	long maximum_player_count)
{
	bool success = false;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		success = session->host_parameters_set_maximum_player_count(maximum_player_count);
	}

	return success;
}

bool network_squad_session_is_clan_based(
	s_clan_identifier *clan_identifier)
{
	bool clan_based = false;
	c_network_session *session = NULL;

	match_assert(THIS_FILE, 308, clan_identifier!=NULL);

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);
		clan_based = matchmaking_is_squad_clan_based(membership, clan_identifier, NULL, NULL);
	}

	return clan_based;
}

long network_squad_session_get_best_host_estimated_maximum_player_count()
{
	long maximum_player_count = 0;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		long host_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(NULL, &host_peer_index);
		matchmaking_calculate_best_possible_host(host_peer_index, membership, NULL, NULL, NULL, &maximum_player_count);
	}

	return maximum_player_count;
}

bool network_life_cycle_get_membership(
	long *update_number,
	long *local_peer_index,
	long *host_peer_index,
	long *leader_peer_index,
	long *peer_count,
	s_network_session_peer const **peers,
	long *player_count,
	dword *player_valid_flags,
	s_network_session_player const **players)
{
	c_network_session *session = NULL;
	bool success = false;

	if (network_life_cycle_in_session(&session))
	{
		success = network_session_get_membership(
			session,
			update_number,
			local_peer_index,
			host_peer_index,
			leader_peer_index,
			peer_count,
			peers,
			player_count,
			player_valid_flags,
			players);
	}

	return success;
}

bool network_squad_session_can_set_game_settings()
{
	c_network_session *session = NULL;
	bool can_set_game_settings = false;

	if (network_life_cycle_in_squad_session(&session) &&
		session->established() &&
		(session->is_leader() || (session->is_host() && shell_flag_14())) &&
		(session->session_mode() == _network_session_mode_idle || session->session_mode() == _network_session_mode_between_game))
	{
		can_set_game_settings = true;
	}

	return can_set_game_settings;
}

bool network_squad_session_set_coop_game_options(
	s_halo_guid const &campaign_id,
	s_halo_guid const &mcc_map_id,
	wchar_t const *scenario_path,
	game_player_options const *players)
{
	bool success = false;
	c_network_session *session = NULL;

	NETWORK_EVENT(_network_event_level_message, ("h2a2: network_squad_session_set_coop_game_options"));

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		if (session->is_leader())
		{
			if (mcc_map_id.IsNotNull() && scenario_path && scenario_path[0])
			{
				success = session->leader_request_parameters_set_map(campaign_id, mcc_map_id, scenario_path);
				success &= session->host_parameters_set_persistent_players(players);
			}
		}
		else
		{
			success = true;
		}
	}

	return success;
}

bool network_squad_session_set_start_mode(
	e_network_game_start_mode start_mode)
{
	bool success = false;

	if (network_squad_session_can_set_game_settings())
	{
		c_network_session *session = NULL;
		bool in_squad_session = network_life_cycle_in_squad_session(&session);
		match_assert(THIS_FILE, 444, in_squad_session);

		success = session->leader_request_parameters_set_start_mode(start_mode);
		match_assert(THIS_FILE, 447, success);
	}
	else
	{
		error(_error_silent, "network_squad_session_set_start_mode cannot set game settings, ignoring");
	}

	return success;
}

bool network_squad_session_set_custom_map(
	s_map_id const *map_id)
{
	bool success = false;

	match_assert(THIS_FILE, 464, map_id!=NULL);
	match_assert(THIS_FILE, 465, map_id->map_name[0]!=L'\0');

	if (network_squad_session_can_set_game_settings())
	{
		c_network_session *session = NULL;
		bool in_squad_session = network_life_cycle_in_squad_session(&session);
		match_assert(THIS_FILE, 474, in_squad_session);

		success = session->leader_request_parameters_set_custom_map(map_id);
		match_assert(THIS_FILE, 477, success);

		success = success && session->leader_request_parameters_set_countdown_timer(false, 0, false, _network_game_countdown_delayed_reason_none, NULL);
		match_assert(THIS_FILE, 481, success);
	}
	else
	{
		error(_error_silent, "network_squad_session_set_map_secure cannot set game settings, ignoring");
	}

	return success;
}

bool network_squad_session_set_next_games(
	char const *scenario_path,
	s_network_game_description const *next_games,
	long next_game_count)
{
	bool success = false;

	if (network_squad_session_can_set_game_settings())
	{
		c_network_session *session = NULL;
		bool in_squad_session = network_life_cycle_in_squad_session(&session);
		match_assert(THIS_FILE, 542, in_squad_session);

		success = session->leader_request_parameters_set_next_games(scenario_path, next_games, next_game_count);
		match_assert(THIS_FILE, 545, success);

		if (next_game_count > 0)
		{
			long simulation_protocol = game_engine_variant_get_simulation_protocol(&next_games[0].variant);

			success = success && session->leader_request_parameters_set_simulation_protocol(simulation_protocol);
			match_assert(THIS_FILE, 553, success);
		}
	}
	else
	{
		error(_error_silent, "network_squad_session_set_next_games cannot set game settings, ignoring %s", scenario_path);
	}

	return success;
}

bool network_squad_session_set_game_variant(
	s_game_variant const *variant,
	s_mcc_game_variant const *mcc_variant)
{
	bool success = false;

	if (network_squad_session_can_set_game_settings())
	{
		c_network_session *session = NULL;
		bool in_squad_session = network_life_cycle_in_squad_session(&session);
		match_assert(THIS_FILE, 580, in_squad_session);

		long simulation_protocol;
		if (network_globals.distributed_simulation_forced)
		{
			simulation_protocol = _network_game_simulation_protocol_distributed;
		}
		else if (network_globals.distributed_simulation_disabled)
		{
			simulation_protocol = _network_game_simulation_protocol_synchronous;
		}
		else if (session->session_class() == _network_session_class_offline)
		{
			simulation_protocol = _network_game_simulation_protocol_local;
		}
		else if (variant == NULL)
		{
			simulation_protocol = _network_game_simulation_protocol_synchronous;
		}
		else
		{
			simulation_protocol = game_engine_variant_get_simulation_protocol(variant);
		}

		success = session->leader_request_parameters_set_variant(variant, mcc_variant);
		match_assert(THIS_FILE, 617, success);

		success = success && session->leader_request_parameters_set_simulation_protocol(simulation_protocol);
		match_assert(THIS_FILE, 620, success);

		success = success && session->leader_request_parameters_set_countdown_timer(false, 0, false, _network_game_countdown_delayed_reason_none, NULL);
		match_assert(THIS_FILE, 624, success);
	}
	else
	{
		error(_error_silent, "network_squad_session_set_game_variant cannot set game settings, ignoring");
	}

	return success;
}

bool network_squad_session_teams_enabled(
	c_network_session *session)
{
	match_assert(THIS_FILE, 639, session!=NULL);

	s_game_variant const *variant = session->get_game_variant();
	if (variant == NULL)
	{
		return false;
	}

	return variant->game_engine_flags.test(_game_engine_teams_enabled_bit);
}

#pragma inline_depth(0)
bool network_squad_session_teams_enabled()
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return network_squad_session_teams_enabled(session);
	}

	return false;
}
#pragma inline_depth()

/* overrides what the map and the variant allow */

word network_squad_session_get_available_teams(
	c_network_session *session)
{
	match_assert(THIS_FILE, 678, session!=NULL);

	word available_teams = 0;

	bool in_progress = game_in_progress();
	long team_count;

	if (in_progress || g_available_team_count != NONE)
	{
		if (g_available_team_count != NONE)
		{
			team_count = g_available_team_count;
			available_teams = 0;
			for (short team_index = 0; team_index < team_count; team_index++)
			{
				available_teams |= FLAG(team_index);
			}
		}
		else if (game_is_ui_shell())
		{
			team_count = k_multiplayer_team_count;
			s_game_variant const *variant = session->get_game_variant();

			if (variant != NULL && variant->game_engine_index != _game_engine_type_none)
			{
				match_assert(THIS_FILE, 702, IN_RANGE(variant->game_engine_index, k_first_usable_game_engine_type, k_last_usable_game_engine_type));

				if (session->map_is_custom())
				{
					s_map_id const *custom_map_id = NULL;
					s_multiplayer_map_level_definition level;

					if (session->get_custom_map_id(&custom_map_id) &&
						levels_get_multiplayer_level_from_map_id(custom_map_id, &level))
					{
						team_count = level.maximum_teams[variant->game_engine_index];
					}
				}
				else
				{
					s_halo_guid campaign_id = {};
					s_halo_guid mcc_map_id = {};
					wchar_t const *scenario_path;

					if (session->get_map(&campaign_id, &mcc_map_id, &scenario_path))
					{
						match_assert(THIS_FILE, 733, mcc_map_id.IsNotNull());

						if (!levels_get_multiplayer_team_count(mcc_map_id, variant->game_engine_index, &team_count))
						{
							match_vassert(THIS_FILE, 740, false, "network_squad_session_get_available_teams could not retrieve level definition");
						}
					}
				}

				available_teams = 0;
				for (short team_index = 0; team_index < team_count; team_index++)
				{
					available_teams |= FLAG(team_index);
				}
			}
		}
		else if (game_is_multiplayer())
		{
			available_teams = game_engine_get_available_teams();
		}
		else
		{
			available_teams = MASK(k_multiplayer_team_count);
		}
	}

	return available_teams;
}

word network_squad_session_get_available_teams()
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return network_squad_session_get_available_teams(session);
	}

	return 0;
}

long network_squad_session_get_smallest_team(
	word available_team_mask)
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->get_smallest_team(available_team_mask);
	}

	return 0;
}

#pragma inline_depth(0)
bool network_squad_session_in_game()
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->session_mode() == _network_session_mode_in_game;
	}

	return false;
}
#pragma inline_depth()

bool network_squad_session_set_xuids(
	long xuid_count,
	unsigned __int64 const *xuids)
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->couch_host_request_set_xuids(xuid_count, xuids);
	}

	return false;
}

bool network_squad_session_get_xsession_info(
	s_xsession_info const **xsession_info)
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->get_xsession_info(xsession_info);
	}

	return false;
}

bool network_squad_session_get_xuids(
	long *xuid_count,
	unsigned __int64 const **xuids)
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->get_xuids(xuid_count, xuids);
	}

	return false;
}

wchar_t const *network_squad_session_get_server_name()
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->get_session_name();
	}

	return NULL;
}

bool network_squad_session_set_campaign_difficulty(
	short campaign_difficulty)
{
	bool success = false;

	match_assert(THIS_FILE, 1015, campaign_difficulty==NONE || (campaign_difficulty>=0 && campaign_difficulty<k_campaign_difficulty_levels_count));

	if (network_squad_session_can_set_game_settings())
	{
		c_network_session *session = NULL;
		bool in_squad_session = network_life_cycle_in_squad_session(&session);
		match_assert(THIS_FILE, 1024, in_squad_session);

		success = session->leader_request_parameters_set_campaign_difficulty(campaign_difficulty);
		match_assert(THIS_FILE, 1027, success);

		success = success && session->leader_request_parameters_set_countdown_timer(false, 0, false, _network_game_countdown_delayed_reason_none, NULL);
		match_assert(THIS_FILE, 1031, success);
	}

	return success;
}

e_network_game_start_mode network_squad_session_get_start_mode()
{
	c_network_session *session = NULL;
	e_network_game_start_mode start_mode = _network_game_start_mode_none;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		start_mode = session->get_start_mode();
	}

	return start_mode;
}

bool network_squad_session_set_privacy_mode(
	long privacy_mode)
{
	c_network_session *session = NULL;
	bool success = false;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		success = session->leader_request_parameters_set_privacy_mode(privacy_mode);
	}

	return success;
}

long network_squad_session_get_privacy_mode()
{
	c_network_session *session = NULL;
	long privacy_mode = _network_game_privacy_open;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		privacy_mode = session->get_privacy_mode();
	}

	return privacy_mode;
}

s_network_ui_state const *network_squad_session_get_ui_state()
{
	c_network_session *session = NULL;
	s_network_ui_state const *ui_state = NULL;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		ui_state = session->get_ui_state();
	}

	return ui_state;
}

bool network_squad_session_delegate_leadership(
	long player_index)
{
	c_network_session *squad_session = NULL;
	bool delegated = false;

	match_assert(THIS_FILE, 1122, player_index>=0 && player_index<k_maximum_players);

	long local_peer_index;
	long leader_peer_index;
	long peer_count;
	s_network_session_peer const *peers;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_life_cycle_in_squad_session(&squad_session) &&
		network_squad_session_get_membership(NULL, &local_peer_index, NULL, &leader_peer_index, &peer_count, &peers, NULL, &player_valid_flags, &players))
	{
		if (local_peer_index == leader_peer_index)
		{
			if (TEST_BIT(player_valid_flags, player_index))
			{
				s_network_session_player const *player = &players[player_index];
				if (player->peer_index != local_peer_index)
				{
					match_assert(THIS_FILE, 1135, player->peer_index>=0 && player->peer_index<peer_count);
					if (squad_session->leader_request_delegate_leadership(&peers[player->peer_index].secure_address))
					{
						delegated = true;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("networking:logic:squad: failed to delegate leadership to player [#%d] peer [#%d]", player_index, player->peer_index));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("networking:logic:squad: can't delegate leadership to player [#%d], they are on our local machine [peer #%d]", player_index, local_peer_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:logic:squad: can't delegate leadership to invalid player index [#%d]", player_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:logic:squad: can't delegate leadership, we are not leader of our squad"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:logic:squad: can't delegate leadership, no established squad session exists"));
	}

	return delegated;
}

void network_session_calculate_peer_connectivity(
	c_network_session *session,
	s_network_session_peer_connectivity *connectivity)
{
	c_network_observer *observer = NULL;
	long peer_index;
	long latency_count = 0;
	long latency_array[k_network_maximum_machines_per_session];
	long latency_maximum = INT_MIN;
	long latency_minimum = INT_MAX;

	match_assert(THIS_FILE, 1369, connectivity);

	network_life_cycle_get_observer(&observer);
	match_assert(THIS_FILE, 1373, observer!=NULL);
	match_assert(THIS_FILE, 1377, session->established());

	long local_peer_index;
	s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, NULL);
	match_assert(THIS_FILE, 1379, membership!=NULL);

	memset(connectivity, 0, sizeof(*connectivity));

	for (peer_index = 0; peer_index < membership->peer_count; peer_index++)
	{
		bool has_probe = false;

		if (peer_index == local_peer_index)
		{
			has_probe = true;
		}
		else
		{
			s_transport_qos_result qos_result;
			long observer_channel = session->get_peer_observer_channel(peer_index);
			if (observer_channel != NONE && observer->observer_channel_connected(session->observer_owner(), observer_channel))
			{
				if (observer->observer_channel_get_qos_result(session->observer_owner(), observer_channel, &qos_result))
				{
					long latency_msec = PIN(qos_result.ping_msec_median, k_network_latency_minimum_msec, k_network_latency_maximum_msec);
					match_assert(THIS_FILE, 1408, latency_count<NUMBEROF(latency_array));

					latency_array[latency_count++] = latency_msec;
					latency_maximum = MAX(latency_maximum, latency_msec);
					latency_minimum = MIN(latency_minimum, latency_msec);
				}
				has_probe = true;
			}
		}

		if (has_probe)
		{
			connectivity->connectivity_mask |= FLAG(peer_index);
		}
	}

	if (latency_count > 0)
	{
		match_assert(THIS_FILE, 1424, connectivity->latency_maximum_msec>=0);
		match_assert(THIS_FILE, 1425, connectivity->latency_maximum_msec>=connectivity->latency_minimum_msec);

		connectivity->latency_minimum_msec = latency_minimum;
		connectivity->latency_maximum_msec = latency_maximum;
		connectivity->latency_estimate_msec = network_bandwidth_compute_average(latency_count, latency_array);
	}
}

void network_session_interface_set_local_name(
	wchar_t const *machine_name,
	wchar_t const *session_name)
{
	match_assert(THIS_FILE, 1446, machine_name);
	match_assert(THIS_FILE, 1447, session_name);
	match_assert(THIS_FILE, 1448, session_interface_globals.initialized);

	ustrnzcpy(session_interface_globals.machine_name, machine_name, NUMBEROF(session_interface_globals.machine_name));
	ustrnzcpy(session_interface_globals.session_name, session_name, NUMBEROF(session_interface_globals.session_name));
}

long network_session_interface_add_local_user(
	s_player_identifier const *user_identifier)
{
	long user_index = NONE;
	long check_user_index;

	match_assert(THIS_FILE, 1464, user_identifier);
	match_assert(THIS_FILE, 1465, memcmp(user_identifier, g_zero_buffer, sizeof(*user_identifier))!=0);

	for (check_user_index = 0; check_user_index < k_number_of_users; check_user_index++)
	{
		if (!session_interface_globals.users[check_user_index].user_exists)
		{
			user_index = check_user_index;
			break;
		}
	}

	match_assert(THIS_FILE, 1479, user_index>=0 && user_index<k_number_of_users);

	{
		s_player_identifier blank_identifier = { 0 };
		match_assert(THIS_FILE, 1486, user_identifier);
		match_assert(THIS_FILE, 1487, memcmp(user_identifier, &blank_identifier, sizeof(*user_identifier))!=0);
	}

	memset(&session_interface_globals.users[user_index], 0, sizeof(session_interface_globals.users[user_index]));
	session_interface_globals.users[user_index].player_data.team_index = NONE;
	session_interface_globals.users[user_index].user_exists = true;
	session_interface_globals.users[user_index].user_identifier = *user_identifier;

	NETWORK_EVENT(_network_event_level_message, ("networking:logic:session: local user %d set player identifier=%s", user_index, player_identifier_get_string(user_identifier)));

	return user_index;
}

void network_session_interface_remove_local_user(
	long user_index)
{
	match_assert(THIS_FILE, 1507, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 1508, session_interface_globals.users[user_index].user_exists);

	memset(&session_interface_globals.users[user_index], 0, sizeof(session_interface_globals.users[user_index]));
}

long network_session_interface_get_local_user_state(
	c_network_session *session,
	long user_index)
{
	long user_state = NONE;

	match_assert(THIS_FILE, 1521, session);
	match_assert(THIS_FILE, 1522, user_index>=0 && user_index<k_number_of_users);

	if (session_interface_globals.users[user_index].user_exists)
	{
		long local_peer_index;
		long peer_count;
		s_network_session_peer const *peers;
		long player_count;
		dword player_valid_flags;
		s_network_session_player const *players;

		if (network_session_get_membership(session, NULL, &local_peer_index, NULL, NULL, &peer_count, &peers, &player_count, &player_valid_flags, &players))
		{
			match_assert(THIS_FILE, 1537, local_peer_index>=0 && local_peer_index<peer_count);

			long player_index = peers[local_peer_index].user_player_indices[user_index];
			if (player_index != NONE)
			{
				s_network_session_player const *player = &players[player_index];
				match_assert(THIS_FILE, 1545, player_index>=0 && player_index<k_network_maximum_players_per_session);
				match_assert(THIS_FILE, 1546, TEST_BIT(player_valid_flags, player_index));
				match_assert(THIS_FILE, 1547, player->peer_index==local_peer_index);
				match_assert(THIS_FILE, 1548, player->peer_user_index==user_index);

				if (player->controller_index != k_no_controller)
				{
					if (player->controller_index == session_interface_globals.users[user_index].controller_index &&
						memcmp(&player->desired_player_data, &session_interface_globals.users[user_index].player_data, sizeof(s_player_configuration)) == 0 &&
						player->player_voice_settings == session_interface_globals.users[user_index].player_voice_settings &&
						player->player_text_chat == session_interface_globals.users[user_index].player_text_chat)
					{
						user_state = _network_session_interface_user_state_ready;
					}
					else
					{
						user_state = _network_session_interface_user_state_properties_changed;
					}
				}
				else
				{
					user_state = _network_session_interface_user_state_needs_properties;
				}
			}
			else if (session_interface_globals.users[user_index].user_add_failed[session->session_index()])
			{
				user_state = _network_session_interface_user_state_add_failed;
			}
			else
			{
				user_state = _network_session_interface_user_state_needs_add;
			}
		}
		else
		{
			user_state = _network_session_interface_user_state_waiting;
		}
	}
	else
	{
		user_state = _network_session_interface_user_state_none;
	}

	return user_state;
}

bool network_session_interface_get_local_user_identifier(
	long user_index,
	s_player_identifier *user_identifier)
{
	bool success = false;

	match_assert(THIS_FILE, 1611, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 1612, user_identifier);

	if (session_interface_globals.users[user_index].user_exists)
	{
		*user_identifier = session_interface_globals.users[user_index].user_identifier;
		success = true;
	}

	return success;
}

bool network_session_interface_get_local_user_properties(
	long user_index,
	e_controller_index *controller_index,
	s_player_configuration *player_data,
	dword *player_voice_settings,
	dword *player_text_chat)
{
	bool success = false;

	match_assert(THIS_FILE, 1632, user_index>=0 && user_index<k_number_of_users);

	if (session_interface_globals.users[user_index].user_exists)
	{
		if (controller_index != NULL)
		{
			*controller_index = session_interface_globals.users[user_index].controller_index;
		}
		if (player_data != NULL)
		{
			*player_data = session_interface_globals.users[user_index].player_data;
		}
		if (player_voice_settings != NULL)
		{
			*player_voice_settings = session_interface_globals.users[user_index].player_voice_settings;
		}
		if (player_text_chat != NULL)
		{
			*player_text_chat = session_interface_globals.users[user_index].player_text_chat;
		}
		success = true;
	}

	return success;
}

void network_session_interface_set_local_user_identifier(
	long user_index,
	s_player_identifier const *user_identifier)
{
	match_assert(THIS_FILE, 1650, 0<=user_index && user_index<k_number_of_users);
	match_assert(THIS_FILE, 1651, user_identifier!=NULL);

	memcpy(&session_interface_globals.users[user_index].user_identifier, user_identifier, sizeof(*user_identifier));

	NETWORK_EVENT(_network_event_level_message, ("networking:logic:session: local user %d set user identifier=%s", user_index, player_identifier_get_string(&session_interface_globals.users[user_index].user_identifier)));
}

void network_session_interface_set_local_user_properties(
	long user_index,
	e_controller_index controller_index,
	s_player_configuration const *p_data,
	dword player_voice_settings,
	dword player_text_chat)
{
	match_assert(THIS_FILE, 1668, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 1669, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 1670, p_data);
	match_assert(THIS_FILE, 1672, ustrlen(p_data->name)<=NUMBEROF(p_data->name));
	match_assert(THIS_FILE, 1674, player_appearance_valid(&p_data->appearance));
	match_assert(THIS_FILE, 1676, session_interface_globals.users[user_index].user_exists);

	session_interface_globals.users[user_index].controller_index = controller_index;
	session_interface_globals.users[user_index].player_data = *p_data;
	session_interface_globals.users[user_index].player_voice_settings = player_voice_settings;
	session_interface_globals.users[user_index].player_text_chat = player_text_chat;
}

void network_session_interface_set_live_service_qos(
	s_transport_qos_result const *qos_result,
	e_online_nat_type nat_type)
{
	match_assert(THIS_FILE, 1690, qos_result);

	session_interface_globals.live_service_qos_valid = true;
	memcpy(&session_interface_globals.live_service_qos_result, qos_result, sizeof(*qos_result));
	session_interface_globals.live_nat_type = nat_type;
	session_interface_globals.live_estimated_bandwidth_bps = network_bandwidth_get_estimated_bandwidth_bps(NULL);
	session_interface_globals.live_max_machine_count = network_bandwidth_get_estimated_host_capacity_machines();

	NETWORK_EVENT(_network_event_level_message, (
		"networking:logic:session: service qos %d/%d %d/%d %.1f/%.1f nat %d est bw/machines %.1f/%d",
		qos_result->probes_sent,
		qos_result->probes_received,
		qos_result->ping_msec_minimum,
		qos_result->ping_msec_median,
		((real)qos_result->bandwidth_downstream_bps) / 1024.0f,
		((real)qos_result->bandwidth_upstream_bps) / 1024.0f,
		nat_type,
		((real)session_interface_globals.live_estimated_bandwidth_bps) / 1024.0f,
		session_interface_globals.live_max_machine_count));
}

bool network_session_interface_get_live_connection_info(
	s_transport_qos_result *qos_result,
	e_online_nat_type *nat_type,
	long *estimated_bandwidth_bps,
	long *max_machine_count)
{
	bool success = false;

	match_assert(THIS_FILE, 1713, qos_result);
	match_assert(THIS_FILE, 1714, nat_type);
	match_assert(THIS_FILE, 1715, max_machine_count);

	if (session_interface_globals.live_service_qos_valid)
	{
		memcpy(qos_result, &session_interface_globals.live_service_qos_result, sizeof(*qos_result));
		*nat_type = session_interface_globals.live_nat_type;
		*estimated_bandwidth_bps = session_interface_globals.live_estimated_bandwidth_bps;
		*max_machine_count = session_interface_globals.live_max_machine_count;
		success = true;
	}

	return success;
}

bool network_squad_session_set_countdown_timer(
	bool timer_running,
	long countdown_timer,
	e_network_game_countdown_delayed_reason delayed_reason,
	long user_index,
	bool countdown_locked)
{
	c_network_session *session = NULL;
	bool success = false;

	match_assert(THIS_FILE, 1741, countdown_timer>=0);
	match_assert(THIS_FILE, 1742, user_index>=0 && user_index<k_number_of_users);

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		s_network_session_interface_user *user = &session_interface_globals.users[user_index];
		if (user->user_exists || session->is_dedicated())
		{
			match_assert(THIS_FILE, 1751, session);
			if (session->leader_request_parameters_set_countdown_timer(timer_running, countdown_timer, countdown_locked, delayed_reason, &user->user_identifier))
			{
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:logic:session: countdown timer request [%s, %d] failed", timer_running ? "start" : "stop", countdown_timer));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:logic:session: countdown-timer responsible user [#%d] does not exist", user_index));
		}
	}

	return success;
}

bool network_life_cycle_get_map(
	s_halo_guid *mcc_campaign_id,
	s_halo_guid *mcc_map_id,
	wchar_t const **scenario_path,
	s_map_id const **custom_map_id)
{
	c_network_session *session = NULL;
	bool success = false;

	match_assert(THIS_FILE, 1784, mcc_campaign_id);
	match_assert(THIS_FILE, 1785, mcc_map_id);
	match_assert(THIS_FILE, 1786, scenario_path);
	match_assert(THIS_FILE, 1787, custom_map_id);

	if (network_life_cycle_in_session(&session) && session->established())
	{
		if (session->map_is_custom())
		{
			*mcc_campaign_id = k_empty_campaign_id;
			*mcc_map_id = k_empty_map_id;
			*scenario_path = NULL;
			success = session->get_custom_map_id(custom_map_id);
		}
		else
		{
			*custom_map_id = NULL;
			success = session->get_map(mcc_campaign_id, mcc_map_id, scenario_path);
		}
	}

	return success;
}

s_game_variant const *network_life_cycle_get_game_variant()
{
	c_network_session *session = NULL;
	s_game_variant const *variant = NULL;

	if (network_life_cycle_in_session(&session) && session->established())
	{
		variant = session->get_game_variant();
	}

	return variant;
}

short network_life_cycle_get_campaign_difficulty()
{
	c_network_session *session = NULL;
	short campaign_difficulty = NONE;

	if (network_life_cycle_in_session(&session) && session->established())
	{
		campaign_difficulty = session->get_campaign_difficulty();
	}

	return campaign_difficulty;
}

long network_squad_session_get_countdown_timer()
{
	c_network_session *session = NULL;
	long countdown_timer = NONE;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		countdown_timer = session->get_countdown_timer();
	}

	return countdown_timer;
}

e_network_game_countdown_delayed_reason network_squad_session_get_countdown_delayed_reason()
{
	e_network_game_countdown_delayed_reason delayed_reason = _network_game_countdown_delayed_reason_none;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		delayed_reason = session->get_countdown_delayed_reason();
	}

	return delayed_reason;
}

long network_squad_session_get_countdown_delayed_culprit()
{
	c_network_session *session = NULL;
	long culprit_player_index = NONE;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		s_player_identifier const *delaying_player = session->get_countdown_delayed_culprit();
		if (delaying_player != NULL)
		{
			s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);
			long test_player_index;
			match_assert(THIS_FILE, 1890, membership!=NULL);

			for (test_player_index = 0; test_player_index < k_network_maximum_players_per_session; test_player_index++)
			{
				if (TEST_BIT(membership->player_valid_flags, test_player_index))
				{
					if (memcmp(&membership->players[test_player_index].player_identifier, delaying_player, sizeof(*delaying_player)) == 0)
					{
						culprit_player_index = test_player_index;
						break;
					}
				}
			}
		}
	}

	return culprit_player_index;
}

wchar_t const *network_squad_session_get_session_name()
{
	c_network_session *session = NULL;
	wchar_t const *session_name = NULL;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);
		match_assert(THIS_FILE, 1970, membership!=NULL);
		match_assert(THIS_FILE, 1971, membership->leader_peer_index>=0 && membership->leader_peer_index<membership->peer_count);

		session_name = membership->peers[membership->leader_peer_index].properties.peer_session_name;
	}

	return session_name;
}

bool network_life_cycle_get_secure_identifier(
	s_transport_secure_identifier *id,
	s_transport_secure_key *key)
{
	c_network_session *session = NULL;
	bool success = false;

	if (network_life_cycle_in_session(&session))
	{
		match_assert(THIS_FILE, 1990, session);
		if (session->established())
		{
			success = session->get_secure_key(id, key, NULL, NULL);
		}
	}

	return success;
}

#pragma inline_depth(0)
long network_squad_session_get_session_class()
{
	c_network_session *session = NULL;
	long session_class = NONE;

	if (network_life_cycle_in_squad_session(&session))
	{
		match_assert(THIS_FILE, 2008, session);
		if (session->established())
		{
			session_class = session->session_class();
		}
	}

	return session_class;
}
#pragma inline_depth()

bool network_session_class_is_online(
	long session_class)
{
	return session_class == _network_session_class_xbox_live;
}

bool network_squad_session_is_dedicated()
{
	bool dedicated = false;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		match_assert(THIS_FILE, 2032, session);
		if (session->established())
		{
			dedicated = session->is_dedicated();
		}
	}

	return dedicated;
}

bool network_squad_session_get_server_xuid(
	unsigned __int64 *server_xuid)
{
	bool success = false;
	c_network_session *session = NULL;

	match_assert(THIS_FILE, 2047, server_xuid != NULL);

	if (network_life_cycle_in_squad_session(&session))
	{
		match_assert(THIS_FILE, 2051, session);
		if (session->established() && session->is_dedicated())
		{
			*server_xuid = session->get_session_membership(NULL, NULL)->server_xuid;
			success = true;
		}
	}

	return success;
}

bool network_life_cycle_is_player_in_session(
	s_player_identifier const *identifier)
{
	bool result = false;
	c_network_session *session = NULL;

	match_assert(THIS_FILE, 2074, identifier!=NULL);

	if (network_life_cycle_in_session(&session) && session->established())
	{
		long local_peer_index;
		long host_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, &host_peer_index);

		for (unsigned long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(membership->player_valid_flags, player_index))
			{
				if (online_users_are_identical((s_xuid const *)&membership->players[player_index].player_identifier, (s_xuid const *)identifier, true))
				{
					result = true;
					break;
				}
			}
		}
	}

	return result;
}

long network_life_cycle_get_player_index(
	s_player_identifier const *identifier)
{
	long result = NONE;
	c_network_session *session = NULL;

	match_assert(THIS_FILE, 2105, identifier!=NULL);

	if (network_life_cycle_in_session(&session) && session->established())
	{
		long local_peer_index;
		long host_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, &host_peer_index);

		for (unsigned long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(membership->player_valid_flags, player_index))
			{
				if (online_users_are_identical((s_xuid const *)&membership->players[player_index].player_identifier, (s_xuid const *)identifier, true))
				{
					result = player_index;
					break;
				}
			}
		}
	}

	return result;
}

s_transport_secure_identifier const *network_squad_session_get_gateway_session_id()
{
	s_transport_secure_identifier const *session_id = NULL;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		session_id = session->get_gateway_session();
	}

	return session_id;
}

bool compare_player_status(
	void const *a,
	void const *b,
	void const *unused)
{
	s_player_status const *status_a = (s_player_status const *)a;
	s_player_status const *status_b = (s_player_status const *)b;

	if (status_a->team_score < status_b->team_score)
	{
		return true;
	}
	if (status_a->team_score > status_b->team_score)
	{
		return false;
	}
	if (status_a->player_score < status_b->player_score)
	{
		return true;
	}
	if (status_a->player_score > status_b->player_score)
	{
		return false;
	}
	if (status_a->player_index < status_b->player_index)
	{
		return false;
	}
	if (status_a->player_index > status_b->player_index)
	{
		return true;
	}
	return false;
}

bool network_squad_session_send_text_chat(
	s_network_text_chat_message *message)
{
	bool success = false;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		success = session->send_text_chat(message);
	}

	return success;
}

e_network_session_map_status network_life_cycle_get_local_map_precache_status(
	long *progress_percentage)
{
	if (progress_percentage != NULL)
	{
		*progress_percentage = session_interface_globals.current_map_progress_percentage;
	}

	return session_interface_globals.current_map_status;
}

e_network_session_map_status network_life_cycle_get_global_map_precache_status(
	long *out_progress_percentage,
	e_network_session_map_status *local_status)
{
	c_network_session *session = NULL;
	e_network_session_map_status status = _network_session_map_status_none;
	long progress_percentage = 0;

	if (local_status != NULL)
	{
		*local_status = _network_session_map_status_none;
	}

	if (network_life_cycle_in_session(&session) && session->established())
	{
		long local_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, NULL);

		match_assert(THIS_FILE, 2546, local_peer_index>=0 && local_peer_index<membership->peer_count);

		status = _network_session_map_status_loaded;
		progress_percentage = 100;
		if (local_status != NULL)
		{
			*local_status = membership->peers[local_peer_index].properties.peer_map_status;
		}

		bool downloading = false;
		for (long peer_index = 0; peer_index < membership->peer_count; peer_index++)
		{
			if (membership->peers[peer_index].properties.peer_map_status == _network_session_map_status_failed)
			{
				status = _network_session_map_status_failed;
				progress_percentage = 0;
				break;
			}
			else if (membership->peers[peer_index].properties.peer_map_status == _network_session_map_status_loaded)
			{
				continue;
			}
			else if (membership->peers[peer_index].properties.peer_map_status == _network_session_map_status_downloading)
			{
				downloading = true;
			}
			else if (membership->peers[peer_index].properties.peer_map_status == _network_session_map_status_precached)
			{
				if (status == _network_session_map_status_loaded)
				{
					status = _network_session_map_status_precached;
				}
				continue;
			}
			else if (membership->peers[peer_index].properties.peer_map_status == _network_session_map_status_precaching)
			{
				status = _network_session_map_status_precaching;
				progress_percentage = MIN(progress_percentage, membership->peers[peer_index].properties.peer_map_progress_percentage);
			}
		}

		if (downloading && status != _network_session_map_status_failed)
		{
			status = _network_session_map_status_downloading;
		}
	}

	if (out_progress_percentage != NULL)
	{
		*out_progress_percentage = progress_percentage;
	}

	return status;
}

bool network_session_get_membership(
	c_network_session const *session,
	long *update_number,
	long *local_peer_index,
	long *host_peer_index,
	long *leader_peer_index,
	long *peer_count,
	s_network_session_peer const **peers,
	long *player_count,
	dword *player_valid_flags,
	s_network_session_player const **players)
{
	bool success = false;

	match_assert(THIS_FILE, 2895, session);

	if (session->established())
	{
		long current_local_peer_index;
		long current_host_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(&current_local_peer_index, &current_host_peer_index);
		long current_update_number = session->get_session_membership_update_number();

		match_assert(THIS_FILE, 2903, membership);
		match_assert(THIS_FILE, 2904, current_local_peer_index>=0 && current_local_peer_index<membership->peer_count);
		match_assert(THIS_FILE, 2905, current_host_peer_index>=0 && current_host_peer_index<membership->peer_count);
		match_assert(THIS_FILE, 2906, membership->leader_peer_index>=0 && membership->leader_peer_index<membership->peer_count);
		match_assert(THIS_FILE, 2907, current_update_number!=NONE);

		if (update_number != NULL)
		{
			*update_number = current_update_number;
		}
		if (local_peer_index != NULL)
		{
			*local_peer_index = current_local_peer_index;
		}
		if (host_peer_index != NULL)
		{
			*host_peer_index = current_host_peer_index;
		}
		if (leader_peer_index != NULL)
		{
			*leader_peer_index = membership->leader_peer_index;
		}
		if (peer_count != NULL)
		{
			*peer_count = membership->peer_count;
		}
		if (peers != NULL)
		{
			*peers = membership->peers;
		}
		if (player_count != NULL)
		{
			*player_count = membership->player_count;
		}
		if (player_valid_flags != NULL)
		{
			*player_valid_flags = membership->player_valid_flags;
		}
		if (players != NULL)
		{
			*players = membership->players;
		}

		success = true;
	}

	return success;
}

void network_session_update_properties(
	c_network_session *session)
{
	match_assert(THIS_FILE, 2928, session);

	long connection_identifier = session->get_connection_identifier();
	long session_index = session->session_index();
	e_network_session_type session_type = session->session_type();

	if (connection_identifier != session_interface_globals.session_connection_identifier[session_index])
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:logic:session: %s session connection identifier %d -> %d, resetting state",
			c_network_session::get_type_string(session_type),
			session_interface_globals.session_connection_identifier[session_index],
			connection_identifier));

		network_session_interface_reset(session_index);
		session_interface_globals.session_connection_identifier[session_index] = connection_identifier;
	}

	if (session->established() && !session->leaving_session())
	{
		long user_index;
		long local_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, NULL);

		match_assert(THIS_FILE, 2959, membership);
		match_assert(THIS_FILE, 2960, local_peer_index>=0 && local_peer_index<membership->peer_count);

		s_network_session_peer const *peer = &membership->peers[local_peer_index];

		if (session->is_leader() && session->session_type() == _network_session_type_squad)
		{
			e_language current_language = get_current_language();
			if (current_language != session->get_language())
			{
				session->leader_request_parameters_set_language(current_language);
			}
		}

		network_session_update_peer_properties(session, peer);

		for (user_index = 0; user_index < k_number_of_users; user_index++)
		{
			long user_state = network_session_interface_get_local_user_state(session, user_index);
			long player_index = peer->user_player_indices[user_index];
			s_network_session_player const *player = NULL;

			if (player_index != NONE)
			{
				match_assert(THIS_FILE, 2986, player_index>=0 && player_index<k_network_maximum_players_per_session);
				player = &membership->players[player_index];
			}

			switch (user_state)
			{
			case _network_session_interface_user_state_waiting:
			case _network_session_interface_user_state_add_failed:
			case _network_session_interface_user_state_ready:
				break;
			case _network_session_interface_user_state_needs_add:
				network_session_update_user_addition(session, user_index, player_index, player);
				break;
			case _network_session_interface_user_state_needs_properties:
			case _network_session_interface_user_state_properties_changed:
				network_session_update_user_properties(session, user_index, player_index, player);
				break;
			case _network_session_interface_user_state_none:
				network_session_update_user_removal(session, user_index, player_index, player);
				break;
			default:
				match_unreachable(THIS_FILE, 3015);
				break;
			}
		}

		if (session->is_host())
		{
			network_session_check_properties(session);
		}
	}
}

void network_session_update_user_removal(
	c_network_session *session,
	long user_index,
	long player_index,
	s_network_session_player const *player)
{
	s_network_session_interface_user *user = &session_interface_globals.users[user_index];

	match_assert(THIS_FILE, 3207, session);
	match_assert(THIS_FILE, 3208, user_index>=0 && user_index<k_number_of_users);

	long session_index = session->session_index();

	if (player_index != NONE)
	{
		match_assert(THIS_FILE, 3214, player_index>=0 && player_index<k_network_maximum_players_per_session);
		match_assert(THIS_FILE, 3215, player);

		if (network_time_since(user->user_remove_timestamp[session_index]) >= g_network_configuration.session_interface.user_removal_interval_msec ||
			user->user_remove_timestamp[session_index] == 0)
		{
			if (session->peer_request_player_remove(user_index))
			{
				user->user_remove_timestamp[session_index] = network_time_get();
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:logic:session: user removal request failed"));
			}
		}
	}
}

void network_session_update_user_properties(
	c_network_session *session,
	long user_index,
	long player_index,
	s_network_session_player const *player)
{
	s_network_session_interface_user *user = &session_interface_globals.users[user_index];

	match_assert(THIS_FILE, 3244, session);
	match_assert(THIS_FILE, 3245, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 3246, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 3247, player);

	long session_index = session->session_index();

	if (network_time_since(user->user_update_timestamp[session_index]) >= g_network_configuration.session_interface.user_properties_interval_msec ||
		user->user_update_timestamp[session_index] == 0)
	{
		if (session->peer_request_player_desired_properties_update(user_index, user->controller_index, &user->player_data, user->player_voice_settings, user->player_text_chat))
		{
			user->user_update_timestamp[session_index] = network_time_get();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:logic:session: player properties request failed"));
		}
	}
}
