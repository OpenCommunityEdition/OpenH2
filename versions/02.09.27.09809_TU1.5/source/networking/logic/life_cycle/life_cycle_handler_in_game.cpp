/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/multiplayer_game_hopper.h"
#include "main/levels.h"
#include "main/main_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_in_game.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "simulation/simulation.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\life_cycle\\life_cycle_handler_in_game.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_in_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	bool requires_group_session = false;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_in_game,
		requires_squad_session,
		requires_group_session);
}

void c_life_cycle_state_handler_in_game::dispose()
{
	c_life_cycle_state_handler::dispose();
}

bool c_life_cycle_state_handler_in_game::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending() && squad_session->established())
	{
		if (squad_session->session_mode() == _network_session_mode_in_game)
		{
			if (simulation_aborted())
			{
				if (squad_session->is_host())
				{
					NETWORK_EVENT(_network_event_level_message, ("lifecycle: simulation aborted, host returning squad to idle"));
					squad_session->session_mode_transition(_network_session_mode_idle);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("lifecycle: simulation aborted, peer must leave squad"));
					squad_session->leave_session();
				}
				handled = true;
			}
			else
			{
				if (squad_session->is_host())
				{
					if (game_is_finished_immediate())
					{
						squad_session->session_mode_transition(_network_session_mode_post_game);
						handled = true;
					}
					else if (squad_session->get_end_game())
					{
						game_won();
					}
				}

				if (game_in_progress() && game_options_get()->game_instance == m_game_instance)
				{
					e_campaign_id campaign_id = _campaign_id_none;
					e_map_id session_map_id = _map_id_none;
					char const *session_scenario_path = NULL;
					if (squad_session->get_map(&campaign_id, &session_map_id, &session_scenario_path))
					{
						game_options const *options = game_options_get();
						if (options->campaign_id != campaign_id || options->map_id != session_map_id)
						{
							load_map_and_set_game_instance(squad_session);
						}
					}
				}
			}
		}
		else if (squad_session->session_mode() == _network_session_mode_post_game)
		{
			manager->request_state_change(_life_cycle_state_post_game, 0, NULL);
		}
		else
		{
			manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
		}
	}

	return handled;
}

void c_life_cycle_state_handler_in_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 132, entry_data_size==0);
	match_assert(THIS_FILE, 133, entry_data==NULL);

	c_life_cycle_state_handler::enter(from, 0, NULL);
	load_map_and_set_game_instance(session);
}

void c_life_cycle_state_handler_in_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);

	if (game_in_progress() && game_options_get()->game_instance == m_game_instance)
	{
		simulation_end();
	}
}

void c_life_cycle_state_handler_in_game::load_map_and_set_game_instance(
	c_network_session *squad_session)
{
	match_assert(THIS_FILE, 163, squad_session);

	if (load_map(squad_session, false))
	{
		m_game_instance = game_options_get()->game_instance;
	}
	else if (squad_session->is_host())
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle: failed to load map, host returning squad to idle"));
		squad_session->session_mode_transition(_network_session_mode_idle);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("lifecycle: failed to load map, peer must leave squad"));
		squad_session->leave_session();
	}
}

bool c_life_cycle_state_handler_in_game::load_map(
	c_network_session *session,
	bool is_match)
{
	bool load_success = false;
	bool inputs_valid = true;

	match_assert(THIS_FILE, 198, !session->disconnected());
	match_assert(THIS_FILE, 199, !session->leaving_session());
	match_assert(THIS_FILE, 200, session->session_mode()==_network_session_mode_in_game);

	bool host = false;
	e_campaign_id campaign_id = _campaign_id_none;
	e_map_id map_id = _map_id_none;
	char const *scenario_path = NULL;
	dword random_seed = session->get_random_seed();
	unsigned __int64 game_instance = session->get_game_instance();
	s_game_variant const *variant = session->get_game_variant();
	short campaign_difficulty = session->get_campaign_difficulty();
	long simulation_protocol = session->get_simulation_protocol();
	e_network_game_hopper hopper = _network_game_hopper_none;
	game_machine_options const *machine_options = NULL;
	game_player_options const *player_options = NULL;
	s_transport_unique_identifier local_machine_identifier;
	long player_count = 0;
	long machine_count = 0;
	long session_class = session->session_class();

	session->get_map(&campaign_id, &map_id, &scenario_path);
	session->get_initial_participants(&machine_options, &player_options);

	match_assert(THIS_FILE, 229, campaign_difficulty==NONE || (campaign_difficulty>=0 && campaign_difficulty<k_campaign_difficulty_levels_count));

	if (is_match)
	{
		hopper = session->get_hopper();
		if (hopper == _network_game_hopper_none)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:global: can not load map, hopper is set to none for matchmade game"));
			inputs_valid = false;
		}
		else
		{
			match_assert(THIS_FILE, 241, hopper>=0&&hopper<k_maximum_hoppers);
		}
	}

	if (map_id == _map_id_none)
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:global: can not load map, map id is none"));
		inputs_valid = false;
	}

	if (scenario_path == NULL || scenario_path[0] == '\0')
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:global: can not load map, scenario path is %s", scenario_path == NULL ? "null" : "empty"));
		inputs_valid = false;
	}

	if (variant == NULL)
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:global: can not load map, variant is null"));
		inputs_valid = false;
	}

	if (machine_options == NULL || player_options == NULL)
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:global: can not load map, initial participants not found"));
		inputs_valid = false;
	}
	else
	{
		dword player_mask = 0;
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (player_options[player_index].valid)
			{
				SET_FLAG(player_mask, player_index, true);
			}
		}

		if (machine_options->machine_valid_mask == 0 || player_mask == 0)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:global: can not load map, machine/player array [0x%04X/0x%04X] is empty", machine_options->machine_valid_mask, player_mask));
			inputs_valid = false;
		}
	}

	if (simulation_protocol < 0 || simulation_protocol >= k_network_game_simulation_protocol_count)
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:global: can not load map, simulation protocol [%d] is invalid", simulation_protocol));
		inputs_valid = false;
	}

	long local_peer_index;
	if (inputs_valid)
	{
		long host_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, &host_peer_index);
		match_assert(THIS_FILE, 304, membership!=NULL);
		match_assert(THIS_FILE, 305, local_peer_index>=0 && local_peer_index<membership->peer_count);
		match_assert(THIS_FILE, 306, host_peer_index>=0 && host_peer_index<membership->peer_count);
		match_assert(THIS_FILE, 307, session->get_session_membership_update_number()!=NONE);

		host = (local_peer_index == host_peer_index);
		transport_secure_address_extract_identifier(&membership->peers[local_peer_index].secure_address, &local_machine_identifier);
		player_count = membership->player_count;
		machine_count = membership->peer_count;
	}

	if (inputs_valid && campaign_difficulty != NONE)
	{
		if (player_count > 2)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:global: can not load map, campaign game with too many players [%d]", player_count));
			inputs_valid = false;
		}
		if (machine_count > 1)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:global: can not load map, campaign game with too many machines [%d]", machine_count));
			inputs_valid = false;
		}
	}

	if (inputs_valid)
	{
		long game_simulation;
		switch (simulation_protocol)
		{
		case _network_game_simulation_protocol_local:
			game_simulation = _game_simulation_local;
			break;
		case _network_game_simulation_protocol_synchronous:
			game_simulation = host ? _game_simulation_synchronous_server : _game_simulation_synchronous_client;
			break;
		case _network_game_simulation_protocol_distributed:
			game_simulation = host ? _game_simulation_distributed_server : _game_simulation_distributed_client;
			break;
		default:
			match_unreachable(THIS_FILE, 370);
			break;
		}

		game_options options;
		game_options_new(&options);
		options.campaign_id = campaign_id;
		options.map_id = map_id;
		csstrnzcpy(options.scenario_path, scenario_path, sizeof(options.scenario_path));
		options.game_simulation = game_simulation;
		switch (session_class)
		{
		case _network_session_class_offline:
			options.game_network_type = _game_network_type_offline;
			break;
		case _network_session_class_system_link:
			options.game_network_type = _game_network_type_system_link;
			break;
		case _network_session_class_xbox_live:
			options.game_network_type = _game_network_type_xbox_live;
			break;
		}
		options.game_instance = game_instance;
		options.random_seed = random_seed;
		if (campaign_difficulty != NONE)
		{
			options.game_mode = _game_mode_campaign;
			options.campaign_difficulty = campaign_difficulty;
			options.campaign_is_cooperative = player_count > 1;
			options.campaign_allow_persistent_storage = false;
		}
		else
		{
			options.game_mode = _game_mode_multiplayer;
			options.game_variant = *variant;
			options.hopper = hopper;
		}
		csmemcpy(&options.machines, machine_options, sizeof(options.machines));
		csmemcpy(options.players, player_options, sizeof(options.players));
		options.machines.local_machine_exists = true;
		options.machines.local_machine_identifier = *(s_machine_identifier *)&local_machine_identifier;
		options.dump_machine_index = local_peer_index;
		options.dump_object_log = network_globals.debug_object_logs;
		options.dump_random_seeds = network_globals.dump_random_seeds;

		network_time_lock(false);
		if (game_options_verify(&options))
		{
			if (main_game_change_immediate(&options))
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:global: MAP-LOAD (%d:%s) succeeded", options.map_id, options.scenario_path));
				load_success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:global: map load '%s' failed", options.scenario_path));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:global: map load '%s' failed, game options are invalid", options.scenario_path));
		}
		network_time_lock(true);
	}

	return load_success;
}
