/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/players.h"
#include "input/controllers.h"
#include "main/loading.h"
#include "networking/delivery/network_channel.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_state_procs.h"
#include "simulation/simulation.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_watcher.h"
#include "simulation/simulation_world.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\simulation_watcher.cpp"

/* ---------- public code */

void c_simulation_watcher::initialize_watcher(c_simulation_world *world)
{
	match_assert(THIS_FILE, 31, world);
	match_assert(THIS_FILE, 32, m_world==NULL);

	m_world = world;
	m_session = NULL;
	m_observer = NULL;
	reset_tracking_arrays();
}

void c_simulation_watcher::destroy_watcher()
{
	if (m_observer != NULL)
	{
		m_observer->deregister_owner(_network_observer_owner_simulation, this);
		m_observer = NULL;
	}
	m_session = NULL;
	m_world = NULL;
}

void c_simulation_watcher::reset_tracking_arrays()
{
	m_machine_last_local_membership_update_number = NONE;
	m_machine_last_membership_update_number = NONE;
	m_player_last_local_membership_update_number = NONE;
	m_machine_valid_mask = 0;
	m_local_machine_index = NONE;
	csmemset(m_machine_identifiers, 0, sizeof(m_machine_identifiers));
	m_machine_update_pending = false;
	simulation_player_collection_clear(&m_player_collection);
	m_player_collection_machine_valid_mask = 0;
	csmemset(m_player_collection_machine_identifiers, 0, sizeof(m_player_collection_machine_identifiers));

	NETWORK_EVENT(_network_event_level_message, ("simulation:watcher: tracking arrays reset"));

	m_changes_pending_acknowledgement = true;
}

#ifdef OPENH2_NATIVE
/* port: each machine must have a distinct identifier before the watcher assigns slots. */
static bool simulation_peer_machines_valid(
	long peer_count,
	s_network_session_peer const *peers,
	s_machine_identifier const *previous_identifiers)
{
	if (!peers || peer_count <= 0 || peer_count > k_network_maximum_machines_per_session || peer_count > k_maximum_machines)
		return false;

	s_transport_unique_identifier identifiers[k_maximum_machines];
	for (long i = 0; i < peer_count; i++)
	{
		transport_secure_address_extract_identifier(&peers[i].secure_address, &identifiers[i]);
		if (previous_identifiers)
		{
			if (csmemcmp(&identifiers[i], &previous_identifiers[i], sizeof(identifiers[i])) != 0)
				return false;
			continue;
		}

		for (long j = 0; j < i; j++)
		{
			if (csmemcmp(&identifiers[i], &identifiers[j], sizeof(identifiers[i])) == 0)
				return false;
		}
	}
	return true;
}
#endif

void c_simulation_watcher::setup_connection()
{
	match_assert(THIS_FILE, 95, m_session==NULL);

	if ((game_is_campaign() || game_is_multiplayer()) && !game_is_playback())
	{
		c_network_session *session = NULL;
		if (network_initialized() && network_life_cycle_in_game_session(&session) && session->get_session_membership_unsafe(NULL, NULL) != NULL)
		{
			m_session = session;
		}
	}

	if (m_session != NULL)
	{
		c_network_observer *observer = NULL;
		long local_peer_index;
		long host_peer_index;

		match_assert(THIS_FILE, 118, m_world!=NULL);

		s_network_session_membership const *membership = m_session->get_session_membership_unsafe(&local_peer_index, &host_peer_index);
#ifdef OPENH2_NATIVE
		/* port: refuse an inconsistent roster before registering the observer. */
		if (!network_session_membership_players_valid(membership, local_peer_index) ||
			host_peer_index < 0 || host_peer_index >= membership->peer_count ||
			!simulation_peer_machines_valid(membership->peer_count, membership->peers, NULL))
		{
			m_session = NULL;
			return;
		}
#endif
		match_assert(THIS_FILE, 123, membership!=NULL);

		network_life_cycle_get_observer(&observer);
		match_assert(THIS_FILE, 127, observer!=NULL);

		m_observer = observer;
		m_observer->register_owner(_network_observer_owner_simulation, this);

		{
			unsigned long machine_valid_mask = MASK(membership->peer_count);
			s_machine_identifier machine_identifiers[k_maximum_machines];
			long peer_index;

			csmemset(machine_identifiers, 0, sizeof(machine_identifiers));
			for (peer_index = 0; peer_index < membership->peer_count; peer_index++)
			{
				match_assert(THIS_FILE, 141, sizeof(struct s_machine_identifier)==sizeof(struct s_transport_unique_identifier));
				transport_secure_address_extract_identifier(&membership->peers[peer_index].secure_address, (s_transport_unique_identifier *)&machine_identifiers[peer_index]);
			}

			match_assert(THIS_FILE, 145, host_peer_index>=0 && host_peer_index<membership->peer_count);

			m_machine_last_local_membership_update_number = m_session->get_local_session_membership_update_number();
			m_machine_last_membership_update_number = membership->update_number;
			m_machine_valid_mask = machine_valid_mask;
			m_local_machine_index = local_peer_index;
			csmemcpy(m_machine_identifiers, machine_identifiers, sizeof(m_machine_identifiers));
		}

		m_world->set_machine_identifier(&m_machine_identifiers[m_local_machine_index]);
		m_world->set_machine_index(m_local_machine_index);

		NETWORK_EVENT(_network_event_level_message, ("simulation:watcher: setup_connection initial machines 0x%08X (local #%d)", m_machine_valid_mask, m_local_machine_index));

		m_machine_update_pending = true;
		m_changes_pending_acknowledgement = true;
	}
	else
	{
		game_options const *options = game_options_get();
		m_machine_valid_mask = options->machines.machine_valid_mask;
		csmemcpy(m_machine_identifiers, options->machines.machine_identifiers, sizeof(m_machine_identifiers));
		m_machine_update_pending = false;
		m_local_machine_index = NONE;
		if (options->machines.local_machine_exists)
		{
			for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
			{
				if (TEST_BIT(m_machine_valid_mask, machine_index) && csmemcmp(&m_machine_identifiers[machine_index], &options->machines.local_machine_identifier, sizeof(s_machine_identifier)) == 0)
				{
					match_assert(THIS_FILE, 196, m_local_machine_index==NONE);
					m_local_machine_index = machine_index;
				}
			}
		}
		if (m_local_machine_index != NONE)
		{
			m_world->set_machine_identifier(&m_machine_identifiers[m_local_machine_index]);
			m_world->set_machine_index(m_local_machine_index);
		}
	}
}

bool c_simulation_watcher::maintain_connection()
{
	bool success = true;

	if (m_world != NULL)
	{
		if (m_world->is_local() || m_world->is_playback())
		{
			// local and playback worlds have no connection to maintain
		}
		else if (network_life_cycle_game_is_in_progress())
		{
			if (m_session != NULL && !m_session->disconnected())
			{
				bool session_stable = false;
				if (m_session->is_host())
				{
					session_stable = m_session->host_established();
				}
				else
				{
					session_stable = m_session->established();
				}

				if (session_stable)
				{
					bool session_host = m_session->is_host();
					if (!session_host && m_world->is_authority())
					{
						success = m_world->relinquish_authority();
					}
					else if (session_host && !m_world->is_authority())
					{
						success = m_world->claim_authority();
					}

					if (success && m_session->leaving_session())
					{
						if (session_host)
						{
							m_world->change_state_handoff();
						}
						else
						{
							m_world->change_state_leaving();
						}
					}

					if (success)
					{
						long local_peer_index;
						long host_peer_index;
						s_network_session_membership const *membership = m_session->get_session_membership(&local_peer_index, &host_peer_index);
#ifdef OPENH2_NATIVE
						/* port: check both session slots before resolving the host address. */
						if (!network_session_membership_players_valid(membership, local_peer_index) ||
							host_peer_index < 0 || host_peer_index >= membership->peer_count)
							return false;
#endif
						match_assert(THIS_FILE, 281, host_peer_index>=0 && host_peer_index<membership->peer_count);
						s_transport_secure_address const *host_address = &membership->peers[host_peer_index].secure_address;

						if (update_machines(host_address, m_session->get_local_session_membership_update_number(), membership->update_number, local_peer_index, membership->peer_count, membership->peers))
						{
							if (m_world->is_authority())
							{
								success = maintain_simulation_authority(m_session, local_peer_index, membership->peer_count, membership->peers);
							}
							else
							{
								success = maintain_simulation_client(host_peer_index);
							}

							if (!success)
							{
								NETWORK_EVENT(_network_event_level_warning, ("simulation:watcher: maintain_connection: %s simulation connection lost", m_world->is_authority() ? "authority" : "client"));
							}
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("simulation:watcher: maintain_connection: unable to update machines to match session peers"));
							success = false;
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("simulation:watcher: maintain_connection: unable to %s authority to match session host status", session_host ? "claim" : "relinquish"));
						success = false;
					}
				}
				else
				{
					m_world->disconnect();
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:watcher: maintain_connection: no longer in game session"));
				success = false;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:watcher: maintain_connection: network game no longer in process, life cycle state %d", network_life_cycle_get_state()));
			success = false;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("simulation:watcher: maintain_connection: simulation world does not exist"));
		success = false;
	}

	return success;
}

void c_simulation_watcher::handle_new_gamestate(unsigned long game_state_proc_flags)
{
	if (!TEST_BIT(game_state_proc_flags, _flush_networking_bit))
	{
		long local_machine_index = NONE;
		s_machine_identifier local_machine_identifier;
		unsigned long gamestate_machine_valid_mask;
		s_machine_identifier gamestate_machine_identifiers[k_maximum_machines];

		players_get_machines(&gamestate_machine_valid_mask, gamestate_machine_identifiers);
		m_world->get_machine_identifier(&local_machine_identifier);
		for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
		{
			if (TEST_BIT(gamestate_machine_valid_mask, test_machine_index) && csmemcmp(&gamestate_machine_identifiers[test_machine_index], &local_machine_identifier, sizeof(s_machine_identifier)) == 0)
			{
				match_assert(THIS_FILE, 373, local_machine_index==NONE);
				local_machine_index = test_machine_index;
			}
		}

		if (local_machine_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:watcher: handle_new_gamestate: simulation world machine not found in gamestate"));
			players_set_local_machine(NULL);
		}
		else
		{
			match_assert(THIS_FILE, 391, local_machine_index>=0 && local_machine_index<k_maximum_machines);
			match_assert(THIS_FILE, 392, TEST_BIT(gamestate_machine_valid_mask, local_machine_index));
			players_set_local_machine(&gamestate_machine_identifiers[local_machine_index]);
		}

		m_machine_update_pending = true;
	}
	else
	{
		s_machine_identifier gamestate_machine_identifier;
		bool gamestate_machine_exists = players_get_local_machine(&gamestate_machine_identifier);

		m_machine_valid_mask = FLAG(0);
		m_local_machine_index = 0;
		csmemset(m_machine_identifiers, 0, sizeof(m_machine_identifiers));
		if (gamestate_machine_exists)
		{
			m_machine_identifiers[m_local_machine_index] = gamestate_machine_identifier;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:watcher: handle_new_gamestate: no active machine, unable to determine local machine index"));
		}

		m_world->set_machine_identifier(&m_machine_identifiers[m_local_machine_index]);
		m_world->set_machine_index(m_local_machine_index);
		players_set_machines(m_machine_valid_mask, m_machine_identifiers);
		players_set_local_machine(&m_machine_identifiers[m_local_machine_index]);
		m_machine_update_pending = false;
	}

	handle_player_creation();
}

void c_simulation_watcher::handle_player_creation()
{
	simulation_player_collection_clear(&m_player_collection);
	simulation_player_collection_build(&m_player_collection);
	simulation_player_collection_verify(&m_player_collection);
	players_get_machines(&m_player_collection_machine_valid_mask, m_player_collection_machine_identifiers);

	NETWORK_EVENT(_network_event_level_message, ("simulation:watcher: handle_player_creation (players 0x%04X/0x%04X machines 0x%04X)", m_player_collection.player_valid_mask, simulation_player_collection_get_in_game_mask(&m_player_collection), m_player_collection_machine_valid_mask));

	m_player_last_local_membership_update_number = NONE;
	m_changes_pending_acknowledgement = true;
	if (m_world->is_authority())
	{
		m_world->deactivate_all_players();
	}
}

void c_simulation_watcher::handle_player_leave_game(long player_index)
{
	match_assert(THIS_FILE, 480, m_world);

	if (m_world->is_authority() && m_world->player_exists(player_index, NULL))
	{
		m_world->mark_player_pending_deletion(player_index);
	}
}

bool c_simulation_watcher::need_to_generate_updates() const
{
	bool generate_updates = false;

	if (m_world != NULL && m_world->runs_simulation())
	{
		if (m_machine_update_pending)
		{
			generate_updates = true;
		}

		if (m_session != NULL && m_session->established() && m_session->session_mode() == _network_session_mode_in_game)
		{
			long host_peer_index;
			s_network_session_membership const *membership = m_session->get_session_membership(NULL, &host_peer_index);
			match_assert(THIS_FILE, 521, host_peer_index>=0 && host_peer_index<membership->peer_count);

			if (m_player_last_local_membership_update_number != m_session->get_local_session_membership_update_number())
			{
				generate_updates = true;
			}
		}
	}

	return generate_updates;
}

void c_simulation_watcher::generate_machine_update(bool *machine_update_valid, simulation_machine_update *machine_update)
{
	match_assert(THIS_FILE, 541, machine_update_valid);
	match_assert(THIS_FILE, 542, machine_update);
	match_assert(THIS_FILE, 543, m_world);
	match_assert(THIS_FILE, 544, m_world->runs_simulation());

	*machine_update_valid = false;
	if (m_machine_update_pending)
	{
		machine_update->machine_valid_mask = m_machine_valid_mask;
		csmemcpy(machine_update->machine_identifiers, m_machine_identifiers, sizeof(machine_update->machine_identifiers));
		apply_machines_to_players();
		*machine_update_valid = true;
		m_machine_update_pending = false;
	}
}

void c_simulation_watcher::generate_player_updates(long *player_update_count, long maximum_player_update_count, simulation_player_update *player_updates)
{
	match_assert(THIS_FILE, 583, player_update_count);
	match_assert(THIS_FILE, 584, maximum_player_update_count>0);
	match_assert(THIS_FILE, 585, player_updates);
	match_assert(THIS_FILE, 587, m_world);
	match_assert(THIS_FILE, 588, m_world->runs_simulation());

	long previous_update_count = *player_update_count;
	match_assert(THIS_FILE, 591, previous_update_count>=0 && previous_update_count<=maximum_player_update_count);
	match_assert(THIS_FILE, 595, m_player_collection_machine_valid_mask==m_machine_valid_mask);
	match_assert(THIS_FILE, 596, memcmp(m_player_collection_machine_identifiers, m_machine_identifiers, sizeof(m_player_collection_machine_identifiers))==0);

	simulation_player_collection_verify(&m_player_collection);

	if (m_session != NULL && m_session->established() && m_session->session_mode() == _network_session_mode_in_game)
	{
		long host_peer_index;
		s_network_session_membership const *membership = m_session->get_session_membership(NULL, &host_peer_index);
#ifdef OPENH2_NATIVE
		/* port: player updates use the current host and each player's owning machine. */
		if (!network_session_membership_players_valid(membership, host_peer_index))
			return;
#endif
		match_assert(THIS_FILE, 610, host_peer_index>=0 && host_peer_index<membership->peer_count);

		if (m_player_last_local_membership_update_number != m_session->get_local_session_membership_update_number())
		{
			s_player_collection previous_collection = m_player_collection;
			s_machine_identifier peer_machine_identifiers[k_network_maximum_machines_per_session];
			unsigned long unable_to_create_player_mask = 0;

			for (long peer_index = 0; peer_index < membership->peer_count; peer_index++)
			{
				transport_secure_address_extract_identifier(&membership->peers[peer_index].secure_address, (s_transport_unique_identifier *)&peer_machine_identifiers[peer_index]);
			}

			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				s_player_collection_player const *collection_player = &m_player_collection.players[player_index];
				if (TEST_BIT(m_player_collection.player_valid_mask, player_index) && !collection_player->left_game &&
					player_update_must_leave_game(player_index, collection_player, membership->peer_count, peer_machine_identifiers, membership->player_valid_flags, membership->players))
				{
					simulation_player_update *player_update = player_update_allocate(player_update_count, maximum_player_update_count, player_updates);
					simulation_player_update_generate_left_game(player_update, &m_player_collection, player_index, &collection_player->identifier);
					handle_player_leave_game(player_index);
				}
			}

			for (long network_player_index = 0; network_player_index < k_network_maximum_players_per_session; network_player_index++)
			{
				if (TEST_BIT(membership->player_valid_flags, network_player_index))
				{
					s_network_session_player const *network_player = &membership->players[network_player_index];
					s_player_collection_player const *collection_player = &m_player_collection.players[network_player_index];

					if (!TEST_BIT(m_player_collection.player_valid_mask, network_player_index) || collection_player->left_game)
					{
						bool create_player = true;

						match_assert(THIS_FILE, 679, network_player->peer_index>=0 && network_player->peer_index<membership->peer_count);
						s_machine_identifier const *machine_identifier = &peer_machine_identifiers[network_player->peer_index];

						if (network_player->controller_index == NONE)
						{
							create_player = false;
						}
						else
						{
							for (long test_player_index = 0; test_player_index < k_maximum_players; test_player_index++)
							{
								if (TEST_BIT(m_player_collection.player_valid_mask, test_player_index))
								{
									s_player_collection_player const *test_player = &m_player_collection.players[test_player_index];
									if (!test_player->left_game &&
										csmemcmp(&test_player->machine_identifier, machine_identifier, sizeof(test_player->machine_identifier)) == 0 &&
										(test_player->user_index == network_player->peer_user_index || test_player->controller_index == network_player->controller_index))
									{
										create_player = false;
										break;
									}
								}
							}
						}

						if (create_player)
						{
							bool remove_existing_player;
							long swap_player_index;

							player_update_find_swap_location(&m_player_collection, network_player_index, &network_player->player_identifier, &swap_player_index, &remove_existing_player);
							if (swap_player_index != NONE && swap_player_index != network_player_index)
							{
								simulation_player_update *player_update = player_update_allocate(player_update_count, maximum_player_update_count, player_updates);
								simulation_player_update_generate_swap(player_update, &m_player_collection, network_player_index, swap_player_index);
							}

							if (remove_existing_player)
							{
								simulation_player_update *player_update = player_update_allocate(player_update_count, maximum_player_update_count, player_updates);
								simulation_player_update_generate_remove(player_update, &m_player_collection, network_player_index);
							}

							{
								simulation_player_update *player_update = player_update_allocate(player_update_count, maximum_player_update_count, player_updates);
								simulation_player_update_generate_add(player_update, &m_player_collection, network_player_index, &network_player->player_identifier, machine_identifier, network_player->peer_user_index, network_player->controller_index, &network_player->current_player_data);
							}
						}
						else
						{
							SET_BIT(unable_to_create_player_mask, network_player_index, true);
						}
					}
					else
					{
						match_assert(THIS_FILE, 764, TEST_BIT(m_player_collection.player_valid_mask, network_player_index));
						match_assert(THIS_FILE, 765, !collection_player->left_game);
						match_assert(THIS_FILE, 762, memcmp(&collection_player->identifier, &network_player->player_identifier, sizeof(collection_player->identifier))==0);
						match_assert(THIS_FILE, 763, memcmp(&collection_player->machine_identifier, &peer_machine_identifiers[network_player->peer_index], sizeof(collection_player->machine_identifier))==0);
						match_assert(THIS_FILE, 764, collection_player->user_index==network_player->peer_user_index);

						if (csmemcmp(&network_player->current_player_data, &collection_player->configuration_data, sizeof(network_player->current_player_data)) != 0)
						{
							simulation_player_update *player_update = player_update_allocate(player_update_count, maximum_player_update_count, player_updates);
							simulation_player_update_generate_configuration(player_update, &m_player_collection, network_player_index, &network_player->player_identifier, &network_player->current_player_data);
						}
					}
				}
			}

			simulation_player_collection_verify(&m_player_collection);

			{
				e_network_event_level event_level = (*player_update_count > previous_update_count) ? _network_event_level_message : _network_event_level_status;
				NETWORK_EVENT(event_level, ("simulation:watcher: generate_player_updates (local membership #%d -> #%d (players 0x%04X), %d updates, players 0x%04X/0x%04X -> 0x%04X/0x%04X [unable-to-create 0x%04X])",
					m_player_last_local_membership_update_number, m_session->get_local_session_membership_update_number(), membership->player_valid_flags, *player_update_count - previous_update_count,
					previous_collection.player_valid_mask, simulation_player_collection_get_in_game_mask(&previous_collection),
					m_player_collection.player_valid_mask, simulation_player_collection_get_in_game_mask(&m_player_collection), unable_to_create_player_mask));
			}

			m_player_last_local_membership_update_number = m_session->get_local_session_membership_update_number();
			m_changes_pending_acknowledgement = *player_update_count > previous_update_count;
		}
	}

	match_assert(THIS_FILE, 801, *player_update_count<=maximum_player_update_count);
}

bool c_simulation_watcher::get_pending_acknowledgement(bool force_acknowledgement, unsigned long *machine_valid_mask, s_machine_identifier *machine_identifiers, unsigned long *player_valid_mask, unsigned long *player_in_game_mask, s_player_identifier *player_identifiers)
{
	bool result = false;

	match_assert(THIS_FILE, 818, m_world);
	match_assert(THIS_FILE, 819, !m_world->is_authority());
	match_assert(THIS_FILE, 821, machine_valid_mask);
	match_assert(THIS_FILE, 822, machine_identifiers);
	match_assert(THIS_FILE, 823, player_valid_mask);
	match_assert(THIS_FILE, 824, player_in_game_mask);
	match_assert(THIS_FILE, 825, player_identifiers);

	if (force_acknowledgement || m_changes_pending_acknowledgement)
	{
		*machine_valid_mask = m_machine_valid_mask;
		csmemcpy(machine_identifiers, m_machine_identifiers, sizeof(m_machine_identifiers));
		*player_valid_mask = m_player_collection.player_valid_mask;
		*player_in_game_mask = simulation_player_collection_get_in_game_mask(&m_player_collection);
		csmemset(player_identifiers, 0, sizeof(s_player_identifier) * k_maximum_players);
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (TEST_BIT(m_player_collection.player_valid_mask, player_index))
			{
				player_identifiers[player_index] = m_player_collection.players[player_index].identifier;
			}
		}
		m_changes_pending_acknowledgement = false;
		result = true;
	}

	return result;
}

char const *c_simulation_watcher::get_acknowledgement_status(long buffer_length, char *buffer) const
{
	bool membership_valid = false;
	long session_update_number = NONE;
	unsigned long valid_network_player_mask = 0;
	long peer_count = 0;

	match_assert(THIS_FILE, 866, buffer);

	if (m_session != NULL && m_session->established() && m_session->session_mode() == _network_session_mode_in_game)
	{
		s_network_session_membership const *membership = m_session->get_session_membership(NULL, NULL);
		session_update_number = membership->update_number;
		valid_network_player_mask = membership->player_valid_flags;
		peer_count = membership->peer_count;
		membership_valid = true;
	}

	csnzprintf(buffer, buffer_length, "players #%d/0x%04X/0x%04X(m0x%04X) machines #%d/0x%04X session #%d/p0x%04X/m0x%04X",
		m_player_last_local_membership_update_number,
		m_player_collection.player_valid_mask,
		simulation_player_collection_get_in_game_mask(&m_player_collection),
		m_player_collection_machine_valid_mask,
		m_machine_last_local_membership_update_number,
		m_machine_valid_mask,
		session_update_number,
		valid_network_player_mask,
		MASK(peer_count));

	return buffer;
}

long c_simulation_watcher::get_machine_index_by_identifier(s_machine_identifier const *remote_machine_identifier) const
{
	long machine_index = NONE;

	match_assert(THIS_FILE, 895, remote_machine_identifier);

	for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
	{
		if (TEST_BIT(m_machine_valid_mask, test_machine_index) && csmemcmp(&m_machine_identifiers[test_machine_index], remote_machine_identifier, sizeof(s_machine_identifier)) == 0)
		{
			match_assert(THIS_FILE, 902, machine_index==NONE);
			machine_index = test_machine_index;
		}
	}

	return machine_index;
}

unsigned long c_simulation_watcher::get_player_in_game_mask() const
{
	return simulation_player_collection_get_in_game_mask(&m_player_collection);
}

unsigned long c_simulation_watcher::get_machine_valid_mask() const
{
	return m_machine_valid_mask;
}

bool c_simulation_watcher::boot_machine(s_machine_identifier const *machine_identifier, bool notify) const
{
	bool success = false;

	long boot_peer_index = m_session->find_peer_by_machine_identifier(machine_identifier);
	if (boot_peer_index != NONE)
	{
		success = m_session->host_boot_machine(boot_peer_index, notify);
	}

	return success;
}

void c_simulation_watcher::boot_machines(unsigned long machine_mask, bool notify) const
{
	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		if (TEST_BIT(m_machine_valid_mask, machine_index) && TEST_BIT(machine_mask, machine_index))
		{
			boot_machine(&m_machine_identifiers[machine_index], notify);
		}
	}
}

bool c_simulation_watcher::in_online_networked_session() const
{
	bool in_online_session = false;

	if (m_session != NULL && m_session->session_class() == _network_session_class_xbox_live)
	{
		s_network_session_membership const *membership = m_session->get_session_membership_unsafe(NULL, NULL);
		if (membership != NULL && membership->peer_count > 1)
		{
			in_online_session = true;
		}
	}

	return in_online_session;
}

bool c_simulation_watcher::get_player_is_in_game(long player_index, s_player_identifier const *player_identifier) const
{
	bool player_in_game = false;

	match_assert(THIS_FILE, 1000, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 1001, player_identifier);

	if (TEST_BIT(m_player_collection.player_valid_mask, player_index))
	{
		s_player_collection_player const *player = &m_player_collection.players[player_index];
		if (csmemcmp(player_identifier, &player->identifier, sizeof(s_player_identifier)) == 0 && !player->left_game)
		{
			player_in_game = true;
		}
	}

	return player_in_game;
}

bool c_simulation_watcher::get_machine_is_host(s_machine_identifier const *machine_identifier) const
{
	bool is_host = false;

	match_assert(THIS_FILE, 1023, machine_identifier);

	if (m_session != NULL && get_machine_index_by_identifier(machine_identifier) != NONE && m_session->established())
	{
		long host_peer_index;
		s_network_session_membership const *membership = m_session->get_session_membership(NULL, &host_peer_index);
		s_machine_identifier host_machine_identifier;

		match_assert(THIS_FILE, 1040, membership);
		match_assert(THIS_FILE, 1041, host_peer_index>=0 && host_peer_index<membership->peer_count);

		transport_secure_address_extract_identifier(&membership->peers[host_peer_index].secure_address, (s_transport_unique_identifier *)&host_machine_identifier);
		if (csmemcmp(machine_identifier, &host_machine_identifier, sizeof(s_machine_identifier)) == 0)
		{
			is_host = true;
		}
	}

	return is_host;
}

bool c_simulation_watcher::get_machine_connectivity(s_machine_identifier const *machine_identifier) const
{
	bool connectivity = false;

	match_assert(THIS_FILE, 1063, machine_identifier);

	if (m_observer != NULL && get_machine_index_by_identifier(machine_identifier) != NONE)
	{
		long observer_channel_index = m_observer->observer_channel_find_by_machine_identifier(_network_observer_owner_simulation, (s_transport_unique_identifier const *)machine_identifier);
		if (observer_channel_index != NONE && m_observer->observer_channel_connected(_network_observer_owner_simulation, observer_channel_index))
		{
			connectivity = true;
		}
	}

	return connectivity;
}

simulation_player_update *c_simulation_watcher::player_update_allocate(long *player_update_count, long maximum_player_update_count, simulation_player_update *player_updates) const
{
	match_assert(THIS_FILE, 1091, player_update_count);
	match_assert(THIS_FILE, 1092, *player_update_count>=0 && *player_update_count<maximum_player_update_count);
	match_assert(THIS_FILE, 1093, player_updates);

	(*player_update_count)++;
	return &player_updates[*player_update_count - 1];
}

bool c_simulation_watcher::player_update_must_leave_game(long player_index, s_player_collection_player const *player, long network_machine_count, s_machine_identifier const *network_machine_identifiers, unsigned long valid_network_player_mask, s_network_session_player const *network_players) const
{
	bool player_must_leave_game = true;

	match_assert(THIS_FILE, 1111, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 1112, player);
	match_assert(THIS_FILE, 1113, !player->left_game);
	match_assert(THIS_FILE, 1114, network_machine_identifiers);
	match_assert(THIS_FILE, 1115, network_players);

	if (TEST_BIT(valid_network_player_mask, player_index))
	{
		s_network_session_player const *network_player = &network_players[player_index];
		match_assert(THIS_FILE, 1122, network_player->peer_index>=0 && network_player->peer_index<network_machine_count);

		if (csmemcmp(&player->identifier, &network_player->player_identifier, sizeof(player->identifier)) != 0)
		{
			// the player in this slot has changed
		}
		else if (csmemcmp(&player->machine_identifier, &network_machine_identifiers[network_player->peer_index], sizeof(player->machine_identifier)) != 0)
		{
			// the player has moved to another machine
		}
		else if (player->user_index != network_player->peer_user_index || player->controller_index != network_player->controller_index)
		{
			// the player has moved to another user or controller
		}
		else
		{
			player_must_leave_game = false;
		}
	}

	return player_must_leave_game;
}

void c_simulation_watcher::player_update_find_swap_location(s_player_collection const *players, long add_player_index, s_player_identifier const *add_player_identifier, long *swap_player_index, bool *remove_existing_player) const
{
	long matching_player_absolute_index = NONE;

	match_assert(THIS_FILE, 1158, players);
	match_assert(THIS_FILE, 1159, add_player_index>=0 && add_player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 1160, add_player_identifier);
	match_assert(THIS_FILE, 1161, swap_player_index);
	match_assert(THIS_FILE, 1162, remove_existing_player);

	*remove_existing_player = TEST_BIT(players->player_valid_mask, add_player_index);
	*swap_player_index = NONE;

	for (long test_player_index = 0; test_player_index < k_maximum_players; test_player_index++)
	{
		if (TEST_BIT(players->player_valid_mask, test_player_index))
		{
			s_player_collection_player const *test_player = &players->players[test_player_index];
			if (test_player->left_game && csmemcmp(&test_player->identifier, add_player_identifier, sizeof(test_player->identifier)) == 0)
			{
				match_assert(THIS_FILE, 1185, matching_player_absolute_index==NONE);
				matching_player_absolute_index = test_player_index;
			}
		}
	}

	if (matching_player_absolute_index == add_player_index)
	{
		s_player_collection_player const *add_player = &players->players[add_player_index];
		match_assert(THIS_FILE, 1197, TEST_BIT(players->player_valid_mask, add_player_index));
		match_assert(THIS_FILE, 1198, add_player->left_game);
		match_assert(THIS_FILE, 1199, memcmp(&add_player->identifier, add_player_identifier, sizeof(add_player->identifier))==0);
		*remove_existing_player = false;
	}
	else if (matching_player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1208, !TEST_BIT(players->player_valid_mask, add_player_index) || players->players[add_player_index].left_game);
		match_assert(THIS_FILE, 1209, TEST_BIT(players->player_valid_mask, matching_player_absolute_index));
		match_assert(THIS_FILE, 1210, players->players[matching_player_absolute_index].left_game);
		*swap_player_index = matching_player_absolute_index;
		*remove_existing_player = false;
	}
	else if (TEST_BIT(players->player_valid_mask, add_player_index) && players->players[add_player_index].left_game)
	{
		long swap_player_left_game_time = LONG_MAX;
		long test_player_index;

		for (test_player_index = 0; test_player_index < k_maximum_players; test_player_index++)
		{
			if (!TEST_BIT(players->player_valid_mask, test_player_index))
			{
				*swap_player_index = test_player_index;
				*remove_existing_player = false;
				break;
			}

			s_player_collection_player const *test_player = &players->players[test_player_index];
			if (test_player->left_game && test_player->left_game_time < swap_player_left_game_time)
			{
				*swap_player_index = test_player_index;
				swap_player_left_game_time = test_player->left_game_time;
				match_assert(THIS_FILE, 1248, swap_player_left_game_time>=0);
			}
		}

		match_assert(THIS_FILE, 1255, *swap_player_index!=NONE);
	}
}

void c_simulation_watcher::describe_status(char *buffer, long buffer_length) const
{
	if (m_world != NULL)
	{
		real load_progress;

		if (m_world->is_local())
		{
			csstrnzcpy(buffer, "Local connection", buffer_length);
		}
		else if (main_blocking_load_in_progress(&load_progress))
		{
			csnzprintf(buffer, buffer_length, "Loading map... %3.0f%%", load_progress * 100.0f);
		}
		else if (network_life_cycle_game_is_in_progress())
		{
			if (m_session != NULL)
			{
				if (m_session->established())
				{
					char host_name[256];
					long host_observer_channel_index;
					long local_peer_index;
					long host_peer_index;
					long world_state = m_world->get_state();
					s_network_session_membership const *membership = m_session->get_session_membership(&local_peer_index, &host_peer_index);
					match_assert(THIS_FILE, 1294, membership);
					match_assert(THIS_FILE, 1295, host_peer_index>=0 && host_peer_index<membership->peer_count);

					wchar_string_to_ascii_string(membership->peers[host_peer_index].properties.peer_name, host_name, NUMBEROF(host_name));
					host_observer_channel_index = m_session->get_peer_observer_channel(host_peer_index);

					if (m_world->is_authority())
					{
						switch (world_state)
						{
						case _simulation_world_state_joining:
						{
							long join_time_elapsed;
							long join_time_to_abort;
							long join_attempt_count;
							long join_attempt_maximum;
							long join_client_establishing_count;
							long join_client_waiting_count;
							long join_client_joining_count;
							long join_client_complete_count;
							long join_client_total_count;
							long join_time_to_failure;

							m_world->get_join_status(&join_time_elapsed, &join_time_to_abort, &join_attempt_count, &join_attempt_maximum, &join_client_establishing_count, &join_client_waiting_count, &join_client_joining_count, &join_client_complete_count, &join_client_total_count, &join_time_to_failure);
							csnzprintf(buffer, buffer_length, "Waiting for clients to join...|n(est/wait/join/comp/total %d/%d/%d/%d/%d, give-up %4.1fsec)", join_client_establishing_count, join_client_waiting_count, join_client_joining_count, join_client_complete_count, join_client_total_count, ((real)join_time_to_abort) / 1000.0f);
							break;
						}
						case _simulation_world_state_active:
							csstrnzcpy(buffer, "Active gameworld authority", buffer_length);
							break;
						case _simulation_world_state_handoff:
							csnzprintf(buffer, buffer_length, "Handing off authority to new host '%s'", host_name);
							break;
						case _simulation_world_state_leaving:
							csstrnzcpy(buffer, "Gameworld authority leaving", buffer_length);
							break;
						default:
							csnzprintf(buffer, buffer_length, "Gameworld authority: state %s", c_simulation_world::get_state_string(world_state));
							break;
						}
					}
					else
					{
						switch (m_world->get_state())
						{
						case _simulation_world_state_dead:
							csstrnzcpy(buffer, "Gameworld client connection is dead", buffer_length);
							break;
						case _simulation_world_state_disconnected:
						{
							char observer_status[256];
							char session_status[1024];
							long disconnected_msec;
							long timeout_msec;
							char const *channel_name;
							char const *state_string;
							char const *brief_state_string;
							real target_packet_rate;
							long target_bandwidth_bps;
							long target_packet_window_bytes;
							real packets_received_per_second;
							real incoming_bandwidth_bps;
							real packets_transmitted_per_second;
							real outgoing_bandwidth_bps;
							long outgoing_window_size_packets;
							long outgoing_window_size_bytes;
							long packet_window_size;
							real packet_window_aperture_seconds;
							real packet_window_loss_percentage;
							real packet_window_latency_average_msec;
							real packet_window_warning_fraction;
							char const *expansion_state_string;
							long known_good_rtt_msec;
							long known_good_rtt_blocking_events;
							long current_rtt_msec;
							long current_transmission_bps;
							long current_throughput_bps;
							bool throttled;
							long throttle_restore_bps;
							long throttle_restore_window_size;
							real throttle_restore_packet_rate;
							long throttle_cookie_count;
							bool growing;
							bool growth_baseline_valid;
							long growth_baseline_bps;
							long growth_baseline_window_size;
							real growth_baseline_packet_rate;
							long growth_baseline_rtt;
							long growth_baseline_throughput_bps;

							if (host_observer_channel_index != NONE && m_observer->get_observer_status(
								host_observer_channel_index,
								&channel_name,
								&state_string,
								&brief_state_string,
								&target_packet_rate,
								&target_bandwidth_bps,
								&target_packet_window_bytes,
								&packets_received_per_second,
								&incoming_bandwidth_bps,
								&packets_transmitted_per_second,
								&outgoing_bandwidth_bps,
								&outgoing_window_size_packets,
								&outgoing_window_size_bytes,
								&packet_window_size,
								&packet_window_aperture_seconds,
								&packet_window_loss_percentage,
								&packet_window_latency_average_msec,
								&packet_window_warning_fraction,
								&expansion_state_string,
								&known_good_rtt_msec,
								&known_good_rtt_blocking_events,
								&current_rtt_msec,
								&current_transmission_bps,
								&current_throughput_bps,
								&throttled,
								&throttle_restore_bps,
								&throttle_restore_window_size,
								&throttle_restore_packet_rate,
								&throttle_cookie_count,
								&growing,
								&growth_baseline_valid,
								&growth_baseline_bps,
								&growth_baseline_window_size,
								&growth_baseline_packet_rate,
								&growth_baseline_rtt,
								&growth_baseline_throughput_bps))
							{
								csnzprintf(observer_status, NUMBEROF(observer_status), "%s: %s", channel_name, state_string);
							}
							else
							{
								csstrnzcpy(observer_status, "unavailable", NUMBEROF(observer_status));
							}

							m_world->get_disconnected_status(&disconnected_msec, &timeout_msec);
							m_session->describe_status(session_status, NUMBEROF(session_status));
							csnzprintf(buffer, buffer_length, "Gameworld client connecting to '%s'...|n(channel %s, fail in %4.1fsec)|n%s", host_name, observer_status, ((real)timeout_msec) / 1000.0f, session_status);
							break;
						}
						case _simulation_world_state_joining:
						{
							long join_time_elapsed;
							long join_attempt_count;
							long join_time_to_abort;
							long join_attempt_maximum;
							long join_client_establishing_count;
							long join_client_waiting_count;
							long join_client_joining_count;
							long join_client_complete_count;
							long join_client_total_count;
							long join_time_to_failure;

							m_world->get_join_status(&join_time_elapsed, &join_time_to_abort, &join_attempt_count, &join_attempt_maximum, &join_client_establishing_count, &join_client_waiting_count, &join_client_joining_count, &join_client_complete_count, &join_client_total_count, &join_time_to_failure);
							csnzprintf(buffer, buffer_length, "Gameworld client joining '%s'...|n(attempt %d of %d, abort %4.1fsec, fail %4.1fsec)", host_name, join_attempt_count, join_attempt_maximum, ((real)join_time_to_abort) / 1000.0f, ((real)join_time_to_failure) / 1000.0f);
							break;
						}
						case _simulation_world_state_active:
							csstrnzcpy(buffer, "Active gameworld client", buffer_length);
							break;
						case _simulation_world_state_leaving:
							csstrnzcpy(buffer, "Gameworld client leaving", buffer_length);
							break;
						default:
							csnzprintf(buffer, buffer_length, "Gameworld client: state %s", c_simulation_world::get_state_string(world_state));
							break;
						}
					}
				}
				else
				{
					m_session->describe_status(buffer, buffer_length);
				}
			}
			else
			{
				csstrnzcpy(buffer, "No network session exists", buffer_length);
			}
		}
		else
		{
			csstrnzcpy(buffer, "Life-cycle not In-Game", buffer_length);
		}
	}
	else
	{
		csstrnzcpy(buffer, "No gameworld exists", buffer_length);
	}
}

e_simulation_status c_simulation_watcher::describe_status_simple() const
{
	e_simulation_status status = _simulation_state_unknown;

	if (m_world != NULL)
	{
		if (m_world->is_local())
		{
			status = _simulation_state_local_connection;
		}
		else if (main_blocking_load_in_progress(NULL))
		{
			status = _simulation_state_loading_map;
		}
		else if (network_life_cycle_game_is_in_progress())
		{
			if (m_world->is_authority())
			{
				switch (m_world->get_state())
				{
				case _simulation_world_state_joining:
					status = _simulation_state_host_waiting_for_peers;
					break;
				case _simulation_world_state_active:
					status = _simulation_state_running;
					break;
				case _simulation_world_state_handoff:
					status = _simulation_state_host_handoff;
					break;
				case _simulation_world_state_leaving:
					status = _simulation_state_host_leaving;
					break;
				}
			}
			else
			{
				switch (m_world->get_state())
				{
				case _simulation_world_state_joining:
					status = _simulation_state_peer_simulation_joining;
					break;
				case _simulation_world_state_active:
					status = _simulation_state_running;
					break;
				case _simulation_world_state_leaving:
					status = _simulation_state_peer_leaving;
					break;
				}
			}

			if (status == _simulation_state_unknown && m_session != NULL)
			{
				switch (m_session->current_local_state())
				{
				case _network_session_state_peer_joining:
					status = _simulation_state_peer_session_joining;
					break;
				case _network_session_state_peer_join_abort:
					status = _simulation_state_peer_join_abort;
					break;
				case _network_session_state_peer_established:
					status = _simulation_state_peer_connecting;
					break;
				case _network_session_state_peer_leaving:
					status = _simulation_state_peer_leaving;
					break;
				case _network_session_state_host_established:
					status = _simulation_state_host_waiting_for_peers;
					break;
				case _network_session_state_host_disband:
					status = _simulation_state_host_leaving;
					break;
				case _network_session_state_host_handoff:
					status = _simulation_state_host_handoff;
					break;
				case _network_session_state_host_reestablish:
					status = _simulation_state_host_reestablish;
					break;
				case _network_session_state_election:
					status = _simulation_state_peer_electing_new_host;
					break;
				}
			}
		}
	}

	return status;
}

bool c_simulation_watcher::update_machines(s_transport_secure_address const *session_host_address, long session_local_update_number, long session_update_number, long session_peer_index, long session_peer_count, s_network_session_peer const *session_peers)
{
	bool success = true;
	bool updated = false;

#ifdef OPENH2_NATIVE
	/* port: verify both machine sets before moving the world or removing any views. */
	bool same_membership = m_machine_last_local_membership_update_number == session_local_update_number;
	if (!m_world || !session_host_address || session_local_update_number == NONE ||
		!simulation_peer_machines_valid(session_peer_count, session_peers, same_membership ? m_machine_identifiers : NULL) ||
		session_peer_index < 0 || session_peer_index >= session_peer_count ||
		m_local_machine_index < 0 || m_local_machine_index >= k_maximum_machines ||
		m_world->get_machine_index() != m_local_machine_index ||
		!TEST_BIT(m_machine_valid_mask, m_local_machine_index))
		return false;

	s_machine_identifier local_identifier;
	m_world->get_machine_identifier(&local_identifier);
	if (csmemcmp(&local_identifier, &m_machine_identifiers[m_local_machine_index], sizeof(local_identifier)) != 0)
		return false;

	if (same_membership)
	{
		if (m_machine_last_membership_update_number != session_update_number ||
			m_machine_valid_mask != MASK(session_peer_count) || m_local_machine_index != session_peer_index)
			return false;
	}
	else
	{
		s_transport_unique_identifier identifier;
		transport_secure_address_extract_identifier(&session_peers[session_peer_index].secure_address, &identifier);
		if (csmemcmp(&identifier, &local_identifier, sizeof(identifier)) != 0)
			return false;
	}

	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	m_world->iterator_begin(&iterator, ULONG_MAX);
	while (m_world->iterator_next(&iterator, &view))
	{
		long index = view->get_machine_index();
		if (index < 0 || index >= k_maximum_machines || index == m_local_machine_index || !TEST_BIT(m_machine_valid_mask, index))
			return false;

		s_machine_identifier identifier;
		view->get_machine_identifier(&identifier);
		if (csmemcmp(&identifier, &m_machine_identifiers[index], sizeof(identifier)) != 0)
			return false;
	}
#endif
	match_assert(THIS_FILE, 1636, session_host_address);
	match_assert(THIS_FILE, 1637, session_local_update_number!=NONE);

#ifdef DEBUG
	if (m_machine_last_local_membership_update_number != NONE && m_machine_last_local_membership_update_number == session_local_update_number)
	{
		s_machine_identifier peer_identifiers[k_network_maximum_machines_per_session];
		long peer_index;

		match_assert(THIS_FILE, 1651, m_machine_last_membership_update_number==session_update_number);

		csmemset(peer_identifiers, 0, sizeof(peer_identifiers));
		for (peer_index = 0; peer_index < session_peer_count; peer_index++)
		{
			match_assert(THIS_FILE, 1625, sizeof(s_transport_unique_identifier)==sizeof(s_machine_identifier));
			transport_secure_address_extract_identifier(&session_peers[peer_index].secure_address, (s_transport_unique_identifier *)&peer_identifiers[peer_index]);
		}

		match_assert(THIS_FILE, 1661, MASK(session_peer_count)==(long)m_machine_valid_mask);
		match_assert(THIS_FILE, 1662, session_peer_index==m_local_machine_index);
		match_assert(THIS_FILE, 1663, memcmp(peer_identifiers, m_machine_identifiers, sizeof(peer_identifiers))==0);
	}
#endif

	if (m_machine_last_local_membership_update_number != session_local_update_number)
	{
		s_machine_identifier previous_machine_identifiers[k_maximum_machines];
		unsigned long previous_machine_valid_mask = m_machine_valid_mask;
		csmemcpy(previous_machine_identifiers, m_machine_identifiers, sizeof(previous_machine_identifiers));

		unsigned long machine_valid_mask = MASK(session_peer_count);
		s_machine_identifier machine_identifiers[k_maximum_machines];
		csmemset(machine_identifiers, 0, sizeof(machine_identifiers));
		for (long peer_index = 0; peer_index < session_peer_count; peer_index++)
		{
			match_assert(THIS_FILE, 1658, sizeof(s_transport_unique_identifier)==sizeof(s_machine_identifier));
			transport_secure_address_extract_identifier(&session_peers[peer_index].secure_address, (s_transport_unique_identifier *)&machine_identifiers[peer_index]);
		}

		if (success)
		{
			long matching_machine_index = NONE;

			match_assert(THIS_FILE, 1700, m_world!=NULL);

			long current_machine_index = m_world->get_machine_index();
			s_machine_identifier world_machine_identifier;
			m_world->get_machine_identifier(&world_machine_identifier);

			match_assert(THIS_FILE, 1705, current_machine_index>=0 && current_machine_index<k_maximum_machines);
			match_assert(THIS_FILE, 1706, TEST_BIT(previous_machine_valid_mask, current_machine_index));
			match_assert(THIS_FILE, 1707, memcmp(&previous_machine_identifiers[current_machine_index], &world_machine_identifier, sizeof(world_machine_identifier))==0);

			for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
			{
				if (TEST_BIT(machine_valid_mask, test_machine_index) && csmemcmp(&machine_identifiers[test_machine_index], &world_machine_identifier, sizeof(world_machine_identifier)) == 0)
				{
					matching_machine_index = test_machine_index;
					break;
				}
			}

			if (matching_machine_index == NONE)
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:watcher:update-machines: local world machine has been removed from session"));
				success = false;
			}
			else if (matching_machine_index != current_machine_index)
			{
				NETWORK_EVENT(_network_event_level_verbose, ("simulation:watcher:update-machines: local machine index #%d -> #%d", current_machine_index, matching_machine_index));
				m_world->set_machine_index(matching_machine_index);
			}
		}

		if (success)
		{
			s_simulation_world_view_iterator iterator;
			c_simulation_view *view;

			m_world->iterator_begin(&iterator, ULONG_MAX);
			while (m_world->iterator_next(&iterator, &view))
			{
				long matching_machine_index = NONE;

				match_assert(THIS_FILE, 1751, view!=NULL);

				s_machine_identifier view_machine_identifier;
				view->get_machine_identifier(&view_machine_identifier);
				long current_machine_index = view->get_machine_index();

				match_assert(THIS_FILE, 1756, current_machine_index>=0 && current_machine_index<k_maximum_machines);
				match_assert(THIS_FILE, 1757, TEST_BIT(previous_machine_valid_mask, current_machine_index));
				match_assert(THIS_FILE, 1758, memcmp(&previous_machine_identifiers[current_machine_index], &view_machine_identifier, sizeof(view_machine_identifier))==0);

				for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
				{
					if (TEST_BIT(machine_valid_mask, test_machine_index) && csmemcmp(&machine_identifiers[test_machine_index], &view_machine_identifier, sizeof(view_machine_identifier)) == 0)
					{
						matching_machine_index = test_machine_index;
						break;
					}
				}

				if (matching_machine_index == NONE)
				{
					NETWORK_EVENT(_network_event_level_verbose, ("simulation:watcher:update-machines: remote view (type %d) machine removed #%d, deleting view", view->view_type(), current_machine_index));
					simulation_remove_view_from_world(view);
				}
				else if (matching_machine_index != current_machine_index)
				{
					NETWORK_EVENT(_network_event_level_verbose, ("simulation:watcher:update-machines: remote view (type %d) machine update #%d -> #%d", view->view_type(), current_machine_index, matching_machine_index));
					view->set_machine_index(matching_machine_index);
				}
			}
		}

		if (success && m_world->is_authority())
		{
			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				if (m_world->player_is_active(player_index))
				{
					long player_machine_index = NONE;
					s_machine_identifier player_machine_identifier;

					m_world->get_player_machine(player_index, &player_machine_identifier);
					for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
					{
						if (TEST_BIT(machine_valid_mask, test_machine_index) && csmemcmp(&machine_identifiers[test_machine_index], &player_machine_identifier, sizeof(player_machine_identifier)) == 0)
						{
							player_machine_index = test_machine_index;
							break;
						}
					}

					NETWORK_EVENT(_network_event_level_verbose, ("simulation:watcher:update-machines: authority active player #%d machine index #%d", player_index, player_machine_index));

					if (player_machine_index == NONE)
					{
						NETWORK_EVENT(_network_event_level_message, ("simulation:watcher:update-machines: authority active player #%d machine removed, marking for deletion", player_index));
						m_world->mark_player_pending_deletion(player_index);
					}
				}
			}
		}

		if (success)
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:watcher: update_machines (local membership #%d -> #%d (peers %d), machines/local 0x%04X/%d -> 0x%04X/%d)", m_machine_last_local_membership_update_number, session_local_update_number, session_peer_count, m_machine_valid_mask, m_local_machine_index, machine_valid_mask, m_world->get_machine_index()));

			m_machine_last_local_membership_update_number = session_local_update_number;
			m_machine_last_membership_update_number = session_update_number;
			m_machine_valid_mask = machine_valid_mask;
			m_local_machine_index = m_world->get_machine_index();
			csmemcpy(m_machine_identifiers, machine_identifiers, sizeof(m_machine_identifiers));
			m_machine_update_pending = true;
			m_changes_pending_acknowledgement = true;
		}

		updated = true;
	}

#ifdef DEBUG
	if (success)
	{
		s_simulation_world_view_iterator iterator;
		c_simulation_view *view;
		long world_machine_index = m_world->get_machine_index();
		s_machine_identifier world_machine_identifier;
		m_world->get_machine_identifier(&world_machine_identifier);

		match_assert(THIS_FILE, 1883, world_machine_index>=0 && world_machine_index<k_network_maximum_machines_per_session);
		match_assert(THIS_FILE, 1884, TEST_BIT(m_machine_valid_mask, world_machine_index));
		match_assert(THIS_FILE, 1885, world_machine_index==m_local_machine_index);
		match_assert(THIS_FILE, 1886, memcmp(&m_machine_identifiers[world_machine_index], &world_machine_identifier, sizeof(world_machine_identifier))==0);

		m_world->iterator_begin(&iterator, ULONG_MAX);
		while (m_world->iterator_next(&iterator, &view))
		{
			match_assert(THIS_FILE, 1895, view!=NULL);

			long view_machine_index = view->get_machine_index();
			s_machine_identifier view_machine_identifier;
			view->get_machine_identifier(&view_machine_identifier);

			match_assert(THIS_FILE, 1900, view_machine_index>=0 && view_machine_index<k_network_maximum_machines_per_session);
			match_assert(THIS_FILE, 1901, TEST_BIT(m_machine_valid_mask, view_machine_index));
			match_assert(THIS_FILE, 1902, memcmp(&m_machine_identifiers[view_machine_index], &view_machine_identifier, sizeof(view_machine_identifier))==0);
			match_assert(THIS_FILE, 1905, view_machine_index!=world_machine_index);
			match_assert(THIS_FILE, 1906, memcmp(&world_machine_identifier, &view_machine_identifier, sizeof(view_machine_identifier))!=0);
		}

		for (long test_peer_index = 0; test_peer_index < session_peer_count; test_peer_index++)
		{
			s_machine_identifier peer_identifier;

			match_assert(THIS_FILE, 1887, sizeof(s_transport_unique_identifier)==sizeof(s_machine_identifier));
			transport_secure_address_extract_identifier(&session_peers[test_peer_index].secure_address, (s_transport_unique_identifier *)&peer_identifier);
			match_assert(THIS_FILE, 1920, TEST_BIT(m_machine_valid_mask, test_peer_index));
			match_assert(THIS_FILE, 1921, memcmp(&m_machine_identifiers[test_peer_index], &peer_identifier, sizeof(peer_identifier))==0);
		}
	}
#endif

	return success;
}

void c_simulation_watcher::apply_machines_to_players()
{
	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		s_player_collection_player const *player = &m_player_collection.players[player_index];
		if (TEST_BIT(m_player_collection.player_valid_mask, player_index) && !player->left_game)
		{
			bool machine_exists = false;
#ifdef DEBUG
			long player_machine_index = NONE;

			for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
			{
				if (TEST_BIT(m_player_collection_machine_valid_mask, test_machine_index) && csmemcmp(&m_player_collection_machine_identifiers[test_machine_index], &player->machine_identifier, sizeof(s_machine_identifier)) == 0)
				{
					player_machine_index = test_machine_index;
					break;
				}
			}
			match_assert(THIS_FILE, 1963, player_machine_index!=NONE);
#endif

			for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
			{
				if (TEST_BIT(m_machine_valid_mask, test_machine_index) && csmemcmp(&m_machine_identifiers[test_machine_index], &player->machine_identifier, sizeof(s_machine_identifier)) == 0)
				{
					machine_exists = true;
					break;
				}
			}

			if (machine_exists)
			{
				// the player's machine is still in the session
			}
			else
			{
				simulation_player_update player_update;
				simulation_player_update_generate_left_game(&player_update, &m_player_collection, player_index, &player->identifier);
				handle_player_leave_game(player_index);
			}
		}
	}

	m_player_collection_machine_valid_mask = m_machine_valid_mask;
	csmemcpy(m_player_collection_machine_identifiers, m_machine_identifiers, sizeof(m_player_collection_machine_identifiers));
	simulation_player_collection_verify(&m_player_collection);
	m_player_last_local_membership_update_number = NONE;
}

bool c_simulation_watcher::desire_channel_heartbeat(long observer_channel_index) const
{
	return true;
}

bool c_simulation_watcher::channel_is_load_bearing(long observer_channel_index) const
{
	return true;
}

bool c_simulation_watcher::attempt_channel_reconnection(long observer_channel_index, bool preexisting_connection) const
{
	return false;
}

void c_simulation_watcher::notify_channel_connection(long observer_channel_index, unsigned long connection_identifier, bool connected)
{
#ifdef DEBUG
	if (m_world != NULL && !connected)
	{
		c_simulation_view *view = m_world->get_view_by_observer(observer_channel_index);
		if (view != NULL)
		{
			match_assert(THIS_FILE, 2065, view->get_observer_channel()==observer_channel_index);
			match_assert(THIS_FILE, 2066, view->get_connection_identifier()!=connection_identifier);
		}
	}
#endif
}

void c_simulation_watcher::notify_channel_died(long observer_channel_index)
{
#ifdef DEBUG
	if (m_world != NULL)
	{
		c_simulation_view *view = m_world->get_view_by_observer(observer_channel_index);
		match_assert(THIS_FILE, 2089, view==NULL);
	}
#endif
}

long c_simulation_watcher::get_peer_index(long observer_channel_index)
{
	return NONE;
}

bool c_simulation_watcher::maintain_simulation_authority(c_network_session *session, long local_peer_index, long peer_count, s_network_session_peer const *peers)
{
	s_simulation_world_view_iterator iterator;
	c_simulation_view *view;
	bool success = true;
	unsigned long existing_view_mask;

	match_assert(THIS_FILE, 2114, session);
	match_assert(THIS_FILE, 2115, session->established());
	match_assert(THIS_FILE, 2116, session->is_host());
	match_assert(THIS_FILE, 2117, peer_count>0);
	match_assert(THIS_FILE, 2118, peers);

	match_assert(THIS_FILE, 2120, m_world!=NULL);
	match_assert(THIS_FILE, 2121, m_world->get_machine_index()==local_peer_index);

	match_assert(THIS_FILE, 2123, m_session);
	match_assert(THIS_FILE, 2124, m_session->established());

	existing_view_mask = 0;
	m_world->iterator_begin(&iterator, ULONG_MAX);
	while (m_world->iterator_next(&iterator, &view))
	{
		long death_reason;
#ifdef DEBUG
		long view_machine_index = view->get_machine_index();
		s_machine_identifier view_machine_identifier;

		view->get_machine_identifier(&view_machine_identifier);

		match_assert(THIS_FILE, 2142, view_machine_index>=0 && view_machine_index<peer_count);
		match_assert(THIS_FILE, 2143, view_machine_index!=m_local_machine_index);

		match_assert(THIS_FILE, 2145, TEST_BIT(m_machine_valid_mask, view_machine_index));
		match_assert(THIS_FILE, 2146, memcmp(&m_machine_identifiers[view_machine_index], &view_machine_identifier, sizeof(view_machine_identifier))==0);
#endif

		if (view->is_dead(&death_reason))
		{
			NETWORK_EVENT(_network_event_level_message, ("simulation:watcher:update-machines: machine #%d view %s has died (%s)", view->get_machine_index(), view->get_view_description(), c_simulation_view::get_death_reason_string(death_reason)));
			simulation_remove_view_from_world(view);
		}
		else
		{
			SET_BIT(existing_view_mask, view->get_machine_index(), true);
		}
	}

	if (m_world->get_state() != _simulation_world_state_dead)
	{
		s_network_session_membership const *membership = m_session->get_session_membership(&local_peer_index, NULL);
		long peer_index;

		match_assert(THIS_FILE, 2171, membership);

		for (peer_index = 0; peer_index < membership->peer_count; peer_index++)
		{
			if (peer_index != local_peer_index)
			{
#ifdef DEBUG
				s_machine_identifier peer_identifier;

				match_assert(THIS_FILE, 2152, sizeof(s_transport_unique_identifier)==sizeof(s_machine_identifier));
				transport_secure_address_extract_identifier(&membership->peers[peer_index].secure_address, (s_transport_unique_identifier *)&peer_identifier);

				match_assert(THIS_FILE, 2184, TEST_BIT(m_machine_valid_mask, peer_index));
				match_assert(THIS_FILE, 2185, memcmp(&peer_identifier, &m_machine_identifiers[peer_index], sizeof(peer_identifier))==0);
#endif

				if (!TEST_BIT(existing_view_mask, peer_index))
				{
					long observer_channel_index = m_session->get_peer_observer_channel(peer_index);
					setup_view(peer_index, &membership->peers[peer_index], observer_channel_index);
				}

				{
					long observer_channel_index = m_session->get_peer_observer_channel(peer_index);
					c_simulation_view *view = m_world->get_view_by_observer(observer_channel_index);
					if (view != NULL)
					{
						char view_namebuffer[16];
						wchar_string_to_ascii_string(membership->peers[peer_index].properties.peer_name, view_namebuffer, NUMBEROF(view_namebuffer));
						view->set_machine_name(view_namebuffer);
					}
				}
			}
		}
	}
	else
	{
		success = false;
	}

	return success;
}

bool c_simulation_watcher::maintain_simulation_client(long)
{
	bool success = true;

	match_assert(THIS_FILE, 2231, m_session);
	match_assert(THIS_FILE, 2232, m_session->established());

	{
		c_simulation_view *view = m_world->get_authority_view();
		if (view != NULL)
		{
			long death_reason;
			if (view->is_dead(&death_reason))
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:watcher: maintain-client: view of remote authority has died (%s)", c_simulation_view::get_death_reason_string(death_reason)));
				m_world->disconnect();
				view = NULL;
			}
			else
			{
				view->get_machine_index();
			}
		}
		else
		{
			m_world->disconnect();
		}
	}

	if (m_world->get_state() != _simulation_world_state_dead)
	{
		if (m_world->get_authority_view() == NULL)
		{
			long local_peer_index;
			long host_peer_index;
			s_network_session_membership const *membership = m_session->get_session_membership(&local_peer_index, &host_peer_index);

			match_assert(THIS_FILE, 2291, host_peer_index>=0 && host_peer_index<membership->peer_count);
			match_assert(THIS_FILE, 2292, host_peer_index!=local_peer_index);

			long observer_channel_index = m_session->get_peer_observer_channel(host_peer_index);
			setup_view(host_peer_index, &membership->peers[host_peer_index], observer_channel_index);
		}
	}
	else
	{
		success = false;
	}

	return success;
}

bool c_simulation_watcher::setup_view(long machine_index, s_network_session_peer const *session_peer, long observer_channel_index)
{
	bool success = false;

	match_assert(THIS_FILE, 2316, machine_index>=0 && machine_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 2317, session_peer);
	match_assert(THIS_FILE, 2318, m_world!=NULL);

	if (m_world->is_authority())
	{
		match_assert(THIS_FILE, 2323, m_world->get_client_view_by_machine_index(machine_index)==NULL);
	}
	else
	{
		match_assert(THIS_FILE, 2327, m_world->get_authority_view()==NULL);
	}

	if (m_world->attached_to_map())
	{
		if (observer_channel_index != NONE && m_session->observing_channel(observer_channel_index) && m_observer->observer_channel_connected(m_session->observer_owner(), observer_channel_index))
		{
			long network_channel_index = m_observer->observer_channel_get_network_channel(m_session->observer_owner(), observer_channel_index);
			c_network_channel *channel = network_channel_get(network_channel_index);
			if (channel->connected())
			{
				long view_type;
				c_simulation_view *view;

				switch (m_world->get_world_type())
				{
				case _simulation_world_type_synchronous_authority:
					view_type = _simulation_view_type_synchronous_to_remote_client;
					break;
				case _simulation_world_type_distributed_authority:
					view_type = _simulation_view_type_distributed_to_remote_client;
					break;
				case _simulation_world_type_synchronous_client:
					view_type = _simulation_view_type_synchronous_to_remote_authority;
					break;
				case _simulation_world_type_distributed_client:
					view_type = _simulation_view_type_distributed_to_remote_authority;
					break;
				default:
					match_unreachable(THIS_FILE, 2369);
					break;
				}

				{
					char const *view_name = NULL;
					char view_namebuffer[16];
					s_machine_identifier peer_identifier;

					wchar_string_to_ascii_string(session_peer->properties.peer_name, view_namebuffer, NUMBEROF(view_namebuffer));
					view_name = view_namebuffer;

					match_assert(THIS_FILE, 2342, sizeof(s_transport_unique_identifier)==sizeof(s_machine_identifier));
					transport_secure_address_extract_identifier(&session_peer->secure_address, (s_transport_unique_identifier *)&peer_identifier);
					simulation_add_view_to_world(view_type, &peer_identifier, machine_index, view_name);

					if (m_world->is_authority())
					{
						view = m_world->get_client_view_by_machine_identifier(&peer_identifier);
					}
					else
					{
						view = m_world->get_authority_view();
					}
				}

				if (view != NULL)
				{
					match_assert(THIS_FILE, 2360, view!=NULL);
					view->attach_observer_channel(m_observer, observer_channel_index, &session_peer->secure_address);
					success = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:watcher:setup: could not create view for machine #%d", machine_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, ("simulation:watcher:setup: unable to get connected channel to client machine [#%d] observer [#%d]", machine_index, observer_channel_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_verbose, ("simulation:watcher:setup: unable to get connected observer to client machine #%d observer #%d", machine_index, observer_channel_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_verbose, ("simulation:watcher:setup: world is not attached unable to get connected observer to client machine #%d observer #%d", machine_index, observer_channel_index));
	}

	return success;
}
