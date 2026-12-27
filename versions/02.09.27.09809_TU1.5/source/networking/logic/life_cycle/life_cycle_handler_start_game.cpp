/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "math/random_math.h"
#include "memory/static_arrays.h"
#include "networking/logic/life_cycle/life_cycle_handler_start_game.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/logic_matchmaking_composition.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/online/online_account_xbox.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_handler_start_game.cpp"

/* ---------- prototypes */

bool session_has_enough_teams_with_valid_hosts(c_network_session *session);

/* ---------- public code */

void c_life_cycle_state_handler_start_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	bool requires_group_session = false;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_start_game,
		requires_squad_session,
		requires_group_session);
}

void c_life_cycle_state_handler_start_game::dispose()
{
	c_life_cycle_state_handler::dispose();
}

bool c_life_cycle_state_handler_start_game::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending() && squad_session->established())
	{
		if (squad_session->session_mode() == _network_session_mode_in_game)
		{
			manager->request_state_change(_life_cycle_state_in_game, 0, NULL);
		}
		else if (squad_session->session_mode() == _network_session_mode_setup)
		{
			bool start_game = true;
			start_game = start_game && squad_session->is_host();
			start_game = start_game && setup_initial_participants(squad_session);
			start_game = start_game && check_host(
				squad_session,
				&m_require_random_delegation,
				&m_attempted_delegation,
				&m_host_migration_failed,
				false,
				false);
			if (start_game)
			{
				squad_session->host_parameters_stop_countdown_timer();
				squad_session->session_mode_transition(_network_session_mode_in_game);
				handled = true;
			}
		}
		else
		{
			manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
		}
	}

	return handled;
}

void c_life_cycle_state_handler_start_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	match_assert(THIS_FILE, 89, entry_data_size==0);
	match_assert(THIS_FILE, 90, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
	set_unique_game_parameters(squad_session);
	m_attempted_delegation = false;
	m_require_random_delegation = false;
	m_host_migration_failed = false;
}

void c_life_cycle_state_handler_start_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
}

void c_life_cycle_state_handler_start_game::set_unique_game_parameters(
	c_network_session *session)
{
	if (session->is_host() && session->session_mode() == _network_session_mode_setup)
	{
		dword random_seed = generate_random_seed();
		unsigned __int64 game_instance;
		transport_secure_random(sizeof(game_instance), (byte *)&game_instance);
		session->host_parameters_set_game_instance(game_instance);
		session->host_parameters_set_random_seed(random_seed);
		session->host_parameters_clear_end_game();
		session->host_parameters_set_initial_participants(NULL, NULL);
	}
}

bool c_life_cycle_state_handler_start_game::check_host(
	c_network_session *session,
	bool *require_random_delegation,
	bool *attempted_delegation,
	bool *host_migration_failed,
	bool check_team_connectivity,
	bool check_host_ban)
{
	match_assert(THIS_FILE, 143, require_random_delegation!=NULL);
	match_assert(THIS_FILE, 144, attempted_delegation!=NULL);
	match_assert(THIS_FILE, 145, host_migration_failed!=NULL);

	if (session->is_host())
	{
		bool allow_host_delegation = true;
		if (g_network_configuration.unknown17d5)
		{
			check_host_ban = false;
		}
		if (g_network_configuration.unknown17d4)
		{
			check_team_connectivity = false;
		}

		if (!network_bandwidth_get_online_network_environment())
		{
			allow_host_delegation = false;
		}
		if (network_globals.skip_host_delegation || !allow_host_delegation)
		{
			return true;
		}
		if (session->delegating_host() || !session->host_established())
		{
			return false;
		}

		if (!*attempted_delegation)
		{
			bool randomize_selection = *require_random_delegation;
			*require_random_delegation = false;
			*attempted_delegation = true;
			if (session->host_delegate_host(NONE, randomize_selection))
			{
				NETWORK_EVENT(_network_event_level_message, ("logic:session: attempting to delegated host"));
				return false;
			}
			NETWORK_EVENT(_network_event_level_error, ("logic:session: failed to delegate host"));
		}

		bool team_connectivity_failed = check_team_connectivity && !session_has_enough_teams_with_valid_hosts(session);
		bool host_banned = check_host_ban && session->get_local_host_banned();
		if (host_banned)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"logic:session: host migration failed due to host ban on %.16I64x",
				online_get_machine_id()));
		}
		if (team_connectivity_failed)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"logic:session: host migration failed due to potential bridge on %.16I64x",
				online_get_machine_id()));
		}

		bool host_valid = !host_banned && !team_connectivity_failed;
		*host_migration_failed = !host_valid;
		return host_valid;
	}
	*attempted_delegation = false;
	return false;
}

bool session_has_enough_teams_with_valid_hosts(c_network_session *session)
{
	bool result = false;
	match_assert(THIS_FILE, 272, session);
	dword connected_peers = session->get_fully_connected_peer_mask();
	s_network_session_membership const *session_membership = session->get_session_membership(NULL, NULL);
	match_assert(THIS_FILE, 277, session_membership);

	if (connected_peers != 0)
	{
		word team_peer_masks[k_maximum_teams] = { 0 };
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (TEST_BIT(session_membership->player_valid_flags, player_index))
			{
				s_network_session_player const *player = &session_membership->players[player_index];
				if (TEST_BIT(connected_peers, player->peer_index))
				{
					long team_index = player->current_player_data.team_index;
					if (team_index >= 0 && team_index < k_maximum_teams)
					{
						team_peer_masks[team_index] |= (word)FLAG(player->peer_index);
					}
				}
			}
		}

		long valid_team_count = 0;
		for (long team_index = 0; team_index < k_maximum_teams; team_index++)
		{
			if (team_peer_masks[team_index] != 0)
			{
				valid_team_count++;
			}
		}

		if (valid_team_count >= 2)
		{
			result = true;
		}
		else
		{
			result = false;
			NETWORK_EVENT(_network_event_level_warning, (
				"logic:session: not enough teams with valid hosts: %d, peers-conn %d",
				valid_team_count,
				connected_peers));
		}
	}

	return result;
}

bool c_life_cycle_state_handler_start_game::setup_initial_participants(
	c_network_session *session)
{
	bool result = false;
	if (session->host_established())
	{
		game_machine_options const *machine_options = NULL;
		game_player_options const *player_options = NULL;
		if (session->get_initial_participants(&machine_options, &player_options) &&
			machine_options != NULL &&
			player_options != NULL)
		{
			result = true;
		}
		else
		{
			s_network_session_membership const *session_membership = session->get_session_membership(NULL, NULL);
			e_network_game_hopper hopper = session->get_hopper();
			c_network_matchmaking_composition const *matchmaking_composition = session->get_matchmaking_composition();
			s_game_variant const *variant = session->get_game_variant();
			game_machine_options machine_options;
			game_player_options player_options[k_maximum_players];
			long session_player_index;
			csmemset(&machine_options, 0, sizeof(machine_options));
			csmemset(player_options, 0, sizeof(player_options));
			machine_options.machine_valid_mask = MASK(session_membership->peer_count);
			for (long peer_index = 0; peer_index < session_membership->peer_count; peer_index++)
			{
				match_assert(
					THIS_FILE,
					244,
					sizeof(struct s_machine_identifier)==sizeof(struct s_transport_unique_identifier));
				transport_secure_address_extract_identifier(
					&session_membership->peers[peer_index].secure_address,
					(s_transport_unique_identifier *)&machine_options.machine_identifiers[peer_index]);
			}
			for (session_player_index = 0; session_player_index < k_maximum_players; session_player_index++)
			{
				if (TEST_BIT(session_membership->player_valid_flags, session_player_index) &&
					session_membership->players[session_player_index].controller_index != NONE)
				{
					build_player_options(
						&session_membership->players[session_player_index],
						machine_options.machine_valid_mask,
						machine_options.machine_identifiers,
						variant,
						hopper,
						matchmaking_composition,
						session_player_index,
						&player_options[session_player_index]);
				}
			}
			bool success = session->host_parameters_set_initial_participants(&machine_options, player_options);
			match_assert(THIS_FILE, 396, success);
			if (session->get_campaign_difficulty() != NONE)
			{
				session->host_parameters_set_maximum_player_count(2);
				session->host_parameters_set_maximum_peer_count(1);
			}
			result = true;
		}
	}

	return result;
}

void c_life_cycle_state_handler_start_game::build_player_options(
	s_network_session_player const *player,
	dword machine_valid_mask,
	s_machine_identifier const *machine_identifiers,
	s_game_variant const *game_variant,
	e_network_game_hopper hopper,
	c_network_matchmaking_composition const *matchmaking_composition,
	long player_index,
	game_player_options *player_options)
{
	match_assert(THIS_FILE, 423, player);
	match_assert(THIS_FILE, 424, player_options);
	match_assert(THIS_FILE, 425, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 427, player->peer_index>=0 && player->peer_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 428, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
	match_assert(THIS_FILE, 429, player->controller_index>=0 && player->controller_index<k_number_of_controllers);

	player_options->valid = true;
	player_options->player_left_game = false;

	match_assert(THIS_FILE, 435, TEST_BIT(machine_valid_mask, player->peer_index));
	player_options->machine_identifier = machine_identifiers[player->peer_index];
	player_options->user_index = (short)player->peer_user_index;
	player_options->controller_index = player->controller_index;
	csmemcpy(&player_options->player_identifier, &player->player_identifier, sizeof(player_options->player_identifier));
	csmemcpy(&player_options->configuration, &player->current_player_data, sizeof(player_options->configuration));

	if (hopper != _network_game_hopper_none)
	{
		match_assert(THIS_FILE, 449, matchmaking_composition!=NULL);
		long composition_player_index = matchmaking_composition->find_player(&player->player_identifier);
		if (composition_player_index != NONE)
		{
			player_options->configuration.hopper = hopper;
			player_options->configuration.hopper_experience = matchmaking_composition->m_player_experiences[composition_player_index];
			player_options->configuration.hopper_skill_level = (short)matchmaking_composition->m_player_skill_levels[composition_player_index];
			player_options->configuration.hopper_adjusted_skill_level = (short)matchmaking_composition->get_player_adjusted_skill_level(composition_player_index, hopper);

			NETWORK_EVENT(_network_event_level_message, (
				"logic:session: load map player %d [%s] hopper %d skill %d/%d experience %d",
				player_index,
				player_identifier_get_string(&player->player_identifier),
				hopper,
				player_options->configuration.hopper_adjusted_skill_level,
				player_options->configuration.hopper_skill_level,
				player_options->configuration.hopper_experience));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"logic:session: player %d [%s] not found in matchmaking composition",
				player_index,
				player_identifier_get_string(&player->player_identifier)));
		}
	}

	if (game_variant == NULL)
	{
		return;
	}
	if (player_options->configuration.team_index == NONE)
	{
		return;
	}
	if (game_variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
	{
		player_options->configuration.team_index = PIN(player_options->configuration.team_index, 0, k_multiplayer_team_count - 1);
	}
	else
	{
		player_options->configuration.team_index = (char)player_index;
	}
}
