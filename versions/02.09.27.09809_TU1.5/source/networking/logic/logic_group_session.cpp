/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/multiplayer_game_hopper.h"
#include "networking/logic/logic_group_session.h"
#include "networking/logic/logic_matchmaking_composition.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_network_maximum_pending_join_requests = 30
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\networking\\logic\\logic_group_session.cpp"

/* ---------- types */

struct c_group_session_request_handler::s_join_request_list_node
{
	s_join_request_list_node *next;
	transport_address address;
	s_network_session_join_request join_request;
	long suitability;
};

/* ---------- public code */

void c_group_session_request_handler::initialize(
	c_network_session *session)
{
	match_assert(THIS_FILE, 30, session!=NULL);

	m_session = session;
	m_pending_join_request_list = NULL;
	m_pending_join_request_count = 0;
	m_join_request_mode = _join_request_mode_accept_existing;
	m_session->register_request_handler(this);
}

void c_group_session_request_handler::dispose()
{
	match_assert(THIS_FILE, 43, m_session!=NULL);

	acknowledge_all_pending_join_requests(_network_join_refuse_reason_session_not_joinable);
	match_assert(THIS_FILE, 46, get_join_request_count()==0);

	m_session->deregister_request_handler(this);
	m_session = NULL;
}

char const *c_group_session_request_handler::get_join_request_mode_string(
	e_join_request_mode join_request_mode)
{
	char const *mode_strings[k_join_request_mode_count] =
	{
		"enqueue",
		"accept-existing",
		"accept-best",
	};

	match_assert(THIS_FILE, 62, join_request_mode>=0&&join_request_mode<k_join_request_mode_count);

	return mode_strings[join_request_mode];
}

void c_group_session_request_handler::set_join_request_mode(
	e_join_request_mode join_request_mode)
{
	match_assert(THIS_FILE, 70, join_request_mode>=0&&join_request_mode<k_join_request_mode_count);

	if (join_request_mode != m_join_request_mode)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking: join request mode %s->%s",
			get_join_request_mode_string(m_join_request_mode),
			get_join_request_mode_string(join_request_mode)));

		m_join_request_mode = join_request_mode;
	}
}

c_group_session_request_handler::e_join_request_mode c_group_session_request_handler::get_join_request_mode() const
{
	return m_join_request_mode;
}

void c_group_session_request_handler::eject_party(
	s_transport_secure_nonce const *party_nonce)
{
	long local_peer_index;
	s_network_session_membership const *session_membership = m_session->get_session_membership(&local_peer_index, NULL);
	s_transport_secure_address eject_peers[k_network_maximum_machines_per_session];
	long peer_count = 0;

	for (long peer_index = 0; peer_index < session_membership->peer_count; peer_index++)
	{
		s_network_session_peer const *peer = &session_membership->peers[peer_index];
		if (peer_index != local_peer_index &&
			csmemcmp(&peer->party_nonce, party_nonce, sizeof(*party_nonce)) == 0)
		{
			csmemcpy(&eject_peers[peer_count], &peer->secure_address, sizeof(eject_peers[peer_count]));
			peer_count++;
		}
	}

	if (peer_count > 0)
	{
		NETWORK_EVENT(_network_event_level_message, ("logic:matchmaking: reservation expired, ejecting %d peers", peer_count));

		for (long eject_index = 0; eject_index < peer_count; eject_index++)
		{
			bool peer_disconnected = m_session->force_disconnect_peer(&eject_peers[eject_index]);
			match_assert(THIS_FILE, 118, peer_disconnected);
		}
	}

	m_session->remove_player_reservations(party_nonce);

	{
		c_network_matchmaking_composition const *current_composition = m_session->get_matchmaking_composition();
		if (current_composition != NULL)
		{
			c_network_matchmaking_composition new_matchmaking_composition = *current_composition;
			if (new_matchmaking_composition.remove_squad(party_nonce))
			{
				m_session->host_parameters_set_matchmaking_composition(&new_matchmaking_composition);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: unexpectedly failed to remove squad from matchmaking composition when ejecting squad"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:matchmaking: unexpectedly failed to remove squad from matchmaking composition when ejecting squad, matchmaking composition is NULL"));
		}
	}
}

void c_group_session_request_handler::update()
{
	c_network_matchmaking_composition const *matchmaking_composition = m_session->get_matchmaking_composition();

	if (m_session->is_host() &&
		!m_session->leaving_session() &&
		!m_session->membership_is_locked() &&
		matchmaking_composition != NULL)
	{
		s_join_request_list_node *node = m_pending_join_request_list;
		while (node != NULL)
		{
			s_join_request_list_node *next_node = node->next;
			if (!node->join_request.create_player_reservations)
			{
				long refuse_reason = _network_join_refuse_reason_none;
				if (node->join_request.joining_player_count > 0)
				{
					for (long player_index = 0; player_index < node->join_request.joining_player_count; player_index++)
					{
						if (matchmaking_composition->find_player(&node->join_request.joining_player_ids[player_index]) == NONE)
						{
							refuse_reason = _network_join_refuse_reason_no_reservation;
							NETWORK_EVENT(_network_event_level_message, (
								"logic:matchmaking: request from [%s] squad [%s] to join but player %s not found in matchmaking composition, denying request",
								transport_address_get_string(&node->address),
								transport_secure_nonce_get_string(&node->join_request.party_nonce),
								player_identifier_get_string(&node->join_request.joining_player_ids[player_index])));
							break;
						}
					}
				}
				else
				{
					refuse_reason = _network_join_refuse_reason_player_count_zero;
					NETWORK_EVENT(_network_event_level_message, (
						"logic:matchmaking: request from [%s] squad [%s] to join with joining player count of zero, denying request",
						transport_address_get_string(&node->address),
						transport_secure_nonce_get_string(&node->join_request.party_nonce)));
				}

				if (refuse_reason == _network_join_refuse_reason_none)
				{
					refuse_reason = m_session->can_accept_join_request(&node->join_request);
				}

				if (refuse_reason == _network_join_refuse_reason_none)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"logic:matchmaking: accepting join request from [%s] squad [%s], all players found in matchmaking composition",
						transport_address_get_string(&node->address),
						transport_secure_nonce_get_string(&node->join_request.party_nonce)));
				}

				m_session->acknowledge_join_request(&node->address, &node->join_request, refuse_reason);
				remove_join_request(node);
			}
			node = next_node;
		}

		if (m_join_request_mode == _join_request_mode_accept_existing)
		{
			acknowledge_all_pending_join_requests(_network_join_refuse_reason_session_not_joinable);
			match_assert(THIS_FILE, 226, get_join_request_count()==0);
		}

		if (m_join_request_mode == _join_request_mode_accept_best)
		{
			c_network_matchmaking_composition matchmaking_composition_copy = *matchmaking_composition;
			long local_peer_index;
			s_network_session_membership const *session_membership = m_session->get_session_membership(&local_peer_index, NULL);

			for (long squad_index = 0; squad_index < matchmaking_composition_copy.m_squad_count; squad_index++)
			{
				if (csmemcmp(
						&session_membership->peers[local_peer_index].party_nonce,
						&matchmaking_composition_copy.m_squad_nonces[squad_index],
						sizeof(matchmaking_composition_copy.m_squad_nonces[squad_index])) != 0 &&
					network_time_since(matchmaking_composition_copy.m_squad_timestamps[squad_index]) >= g_network_configuration.logic.group_session.reservation_timeout_msec)
				{
					for (long player_index = 0; player_index < matchmaking_composition_copy.m_player_count; player_index++)
					{
						if (matchmaking_composition_copy.m_player_squad_indices[player_index] == squad_index &&
							!m_session->player_is_member(&matchmaking_composition_copy.m_player_identifiers[player_index]))
						{
							eject_party(&matchmaking_composition_copy.m_squad_nonces[squad_index]);
							break;
						}
					}
				}
			}
		}

		if (m_join_request_mode == _join_request_mode_accept_best)
		{
			e_network_game_hopper hopper = m_session->get_hopper();
			c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);
			match_assert(THIS_FILE, 264, hopper_configuration!=NULL);

			while (get_join_request_count() > 0 && m_session->get_player_space_available() > 0)
			{
				s_join_request_list_node *node = m_pending_join_request_list;
				s_join_request_list_node *best_join_node = NULL;
				matchmaking_composition = m_session->get_matchmaking_composition();
				s_network_squad_composition squad_composition;
				bool squad_composition_valid = matchmaking_calculate_group_session_squad_composition(m_session, &squad_composition);

				while (node != NULL)
				{
					s_join_request_list_node *next_node = node->next;
					long refuse_reason = _network_join_refuse_reason_none;

					if (refuse_reason == _network_join_refuse_reason_none && !squad_composition_valid)
					{
						NETWORK_EVENT(_network_event_level_error, (
							"logic:matchmaking: denying request from [%s] squad [%s], squad composition is invalid!",
							transport_address_get_string(&node->address),
							transport_secure_nonce_get_string(&node->join_request.party_nonce)));
						refuse_reason = _network_join_refuse_reason_session_not_joinable;
					}

					if (refuse_reason == _network_join_refuse_reason_none && matchmaking_composition == NULL)
					{
						NETWORK_EVENT(_network_event_level_error, (
							"logic:matchmaking: denying request from [%s] squad [%s], matchmaking composition is NULL!",
							transport_address_get_string(&node->address),
							transport_secure_nonce_get_string(&node->join_request.party_nonce)));
						refuse_reason = _network_join_refuse_reason_session_not_joinable;
					}

					if (refuse_reason == _network_join_refuse_reason_none &&
						node->join_request.payload.payload_type != _network_session_type_group)
					{
						static c_network_event event;
						if (event.query(_network_event_level_error))
						{
							event.generate(
								"logic:matchmaking: received join request from [%s] squad [%s] with wrong payload type=%d",
								transport_address_get_string(&node->address),
								transport_secure_nonce_get_string(&node->join_request.party_nonce),
								&node->join_request.payload); /* an original bug: this prints the address of the payload, not its type */
						}
						refuse_reason = _network_join_refuse_reason_wrong_payload_type;
					}

					if (refuse_reason == _network_join_refuse_reason_none &&
						node->join_request.joining_player_count > hopper_configuration->get_maximum_squad_size())
					{
						NETWORK_EVENT(_network_event_level_error, (
							"logic:matchmaking: denying request from [%s] squad [%s], joining user count [%d] > maximum squad size [%d]",
							transport_address_get_string(&node->address),
							transport_secure_nonce_get_string(&node->join_request.party_nonce),
							node->join_request.joining_player_count,
							hopper_configuration->get_maximum_squad_size()));
						refuse_reason = _network_join_refuse_reason_session_not_joinable;
					}

					match_assert(THIS_FILE, 331, node->join_request.joining_player_count>0);

					if (refuse_reason == _network_join_refuse_reason_none &&
						((1 << (node->join_request.joining_player_count - 1)) & squad_composition.squad_can_join_mask) == 0)
					{
						NETWORK_EVENT(_network_event_level_message, (
							"logic:matchmaking: denying request from [%s] squad [%s], can't join squad of size=%d (can join mask=%08x)",
							transport_address_get_string(&node->address),
							transport_secure_nonce_get_string(&node->join_request.party_nonce),
							node->join_request.joining_player_count,
							squad_composition.squad_can_join_mask));
						refuse_reason = _network_join_refuse_reason_session_full;
					}

					if (refuse_reason == _network_join_refuse_reason_none && hopper_configuration->is_ranked())
					{
						long maximum_player_skill_level = MAX(
							squad_composition.maximum_player_skill_level,
							node->join_request.payload.group_payload.maximum_skill_level);
						long minimum_player_skill_level = MIN(
							squad_composition.minimum_player_skill_level,
							node->join_request.payload.group_payload.minimum_skill_level);

						match_assert(THIS_FILE, 353, node->join_request.payload.group_payload.maximum_skill_level>=node->join_request.payload.group_payload.minimum_skill_level);
						match_assert(THIS_FILE, 355, squad_composition.maximum_player_skill_level>=squad_composition.minimum_player_skill_level);
						match_assert(THIS_FILE, 356, maximum_player_skill_level>=minimum_player_skill_level);
					}

					if (refuse_reason == _network_join_refuse_reason_none && hopper_configuration->is_clan_based())
					{
						if (!clan_identifier_is_valid(&node->join_request.payload.group_payload.clan_identifier))
						{
							refuse_reason = _network_join_refuse_reason_clan_invalid;
						}
						else if (matchmaking_composition->find_clan(&node->join_request.payload.group_payload.clan_identifier) != NONE)
						{
							refuse_reason = _network_join_refuse_reason_clan_already_present;
						}
					}

					if (refuse_reason == _network_join_refuse_reason_none)
					{
						refuse_reason = m_session->can_accept_join_request(&node->join_request);
					}

					if (refuse_reason != _network_join_refuse_reason_none)
					{
						m_session->acknowledge_join_request(&node->address, &node->join_request, refuse_reason);
						remove_join_request(node);
					}
					else
					{
						node->suitability = 0;

						long wait_time = node->join_request.payload.group_payload.search_time;
						long wait_bonus = wait_time * g_network_configuration.logic.group_session.wait_time_suitability_scale;
						wait_bonus = PIN(wait_bonus, 0, g_network_configuration.logic.group_session.wait_time_suitability_maximum);
						node->suitability += wait_bonus;

						if (((1 << (node->join_request.joining_player_count - 1)) & squad_composition.squad_needed_mask) != 0)
						{
							node->suitability += g_network_configuration.logic.group_session.preferred_squad_size_suitability_bonus;
						}

						node->suitability -= abs(node->join_request.payload.group_payload.average_skill_level - squad_composition.average_player_skill_level) * g_network_configuration.logic.group_session.skill_difference_suitability_penalty;
					}

					node = next_node;
				}

				node = m_pending_join_request_list;
				while (node != NULL)
				{
					if (best_join_node == NULL || node->suitability > best_join_node->suitability)
					{
						best_join_node = node;
					}
					node = node->next;
				}

				if (best_join_node != NULL)
				{
					c_network_matchmaking_composition new_matchmaking_composition = *matchmaking_composition;
					if (new_matchmaking_composition.add_squad(
							&best_join_node->join_request.party_nonce,
							&best_join_node->join_request.payload.group_payload.clan_identifier,
							best_join_node->join_request.joining_player_count,
							best_join_node->join_request.joining_player_ids,
							best_join_node->join_request.joining_player_skill_levels,
							best_join_node->join_request.joining_player_experiences))
					{
						m_session->host_parameters_set_matchmaking_composition(&new_matchmaking_composition);

						NETWORK_EVENT(_network_event_level_message, (
							"logic:matchmaking: adding join request from [%s] squad [%s] to our matchmaking composition, best request with suitability=%d",
							transport_address_get_string(&best_join_node->address),
							transport_secure_nonce_get_string(&best_join_node->join_request.party_nonce),
							best_join_node->suitability));

						m_session->acknowledge_join_request(&best_join_node->address, &best_join_node->join_request, _network_join_refuse_reason_none);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, (
							"logic:matchmaking: denying request from [%s] squad [%s], failed to add squad to composition",
							transport_address_get_string(&best_join_node->address),
							transport_secure_nonce_get_string(&best_join_node->join_request.party_nonce)));

						m_session->acknowledge_join_request(&best_join_node->address, &best_join_node->join_request, _network_join_refuse_reason_session_not_joinable);
					}

					remove_join_request(best_join_node);
				}
				else
				{
					break;
				}
			}
		}
	}
	else
	{
		acknowledge_all_pending_join_requests(_network_join_refuse_reason_session_not_joinable);
	}
}

bool c_group_session_request_handler::can_add_player(
	s_player_identifier const *player_identifier) const
{
	bool can_add = false;

	match_assert(THIS_FILE, 497, m_session!=NULL);

	c_network_matchmaking_composition const *composition = m_session->get_matchmaking_composition();
	if (composition != NULL)
	{
		can_add = composition->find_player(player_identifier) != NONE;
	}

	return can_add;
}

void c_group_session_request_handler::handle_join_request(
	transport_address const *address,
	s_network_session_join_request const *join_request)
{
	match_assert(THIS_FILE, 516, m_session!=NULL);
	match_assert(THIS_FILE, 517, m_session->can_accept_join_request(join_request)==_network_join_refuse_reason_none);

	bool reject_request;
	c_network_matchmaking_composition const *matchmaking_composition = m_session->get_matchmaking_composition();
	if (matchmaking_composition != NULL)
	{
		if (validate_join_request(join_request))
		{
			if (!is_duplicate_join_request(join_request))
			{
				bool squad_already_in_composition = matchmaking_composition->find_squad(&join_request->party_nonce) != NONE;
				if (!join_request->create_player_reservations || !squad_already_in_composition)
				{
					bool players_already_in_composition = matchmaking_composition->find_players(
						join_request->joining_player_count,
						join_request->joining_player_ids);
					if (!join_request->create_player_reservations || !players_already_in_composition)
					{
						if (add_join_request(address, join_request))
						{
							NETWORK_EVENT(_network_event_level_verbose, (
								"logic:matchmaking: added join request from [%s] for squad [%s]",
								transport_address_get_string(address),
								transport_secure_nonce_get_string(&join_request->party_nonce)));
							reject_request = false;
						}
						else
						{
							reject_request = true;
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, (
							"logic:matchmaking: received join request from [%s] for squad [%s] with one or more players already in matchmaking composition",
							transport_address_get_string(address),
							transport_secure_nonce_get_string(&join_request->party_nonce)));
						reject_request = true;
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"logic:matchmaking: received join request from [%s] for squad [%s] which is already in matchmaking composition",
						transport_address_get_string(address),
						transport_secure_nonce_get_string(&join_request->party_nonce)));
					reject_request = false;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"logic:matchmaking: received duplicate join request from [%s] squad [%s]",
					transport_address_get_string(address),
					transport_secure_nonce_get_string(&join_request->party_nonce)));
				reject_request = false;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"logic:matchmaking: received invalid join request from [%s] squad [%s]",
				transport_address_get_string(address),
				transport_secure_nonce_get_string(&join_request->party_nonce)));
			reject_request = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"logic:matchmaking: can not handle join from [%s] squad [%s], matchmaking composition is NULL",
			transport_address_get_string(address),
			transport_secure_nonce_get_string(&join_request->party_nonce)));
		reject_request = true;
	}

	if (reject_request)
	{
		m_session->acknowledge_join_request(address, join_request, _network_join_refuse_reason_session_not_joinable);
	}
}

void c_group_session_request_handler::disconnect_notification()
{
	acknowledge_all_pending_join_requests(_network_join_refuse_reason_session_not_joinable);
}

void c_group_session_request_handler::peer_leave_notification(
	s_transport_secure_nonce const *party_nonce)
{
	match_assert(THIS_FILE, 621, m_session!=NULL);
	match_assert(THIS_FILE, 622, m_session->is_host());
	match_assert(THIS_FILE, 623, !m_session->membership_is_locked());

	if (!m_session->leaving_session() &&
		m_join_request_mode == _join_request_mode_accept_best &&
		m_session->session_mode() == _network_session_mode_idle)
	{
		long local_peer_index;
		s_network_session_membership const *session_membership = m_session->get_session_membership(&local_peer_index, NULL);

		if (csmemcmp(&session_membership->peers[local_peer_index].party_nonce, party_nonce, sizeof(*party_nonce)) != 0)
		{
			eject_party(party_nonce);
		}
	}
}

void c_group_session_request_handler::acknowledge_all_pending_join_requests(
	long default_refuse_reason)
{
	s_join_request_list_node *node = m_pending_join_request_list;

	match_assert(THIS_FILE, 647, m_session!=NULL);

	while (node != NULL)
	{
		s_join_request_list_node *next_node = node->next;
		long refuse_reason = default_refuse_reason;

		if (refuse_reason == _network_join_refuse_reason_none)
		{
			refuse_reason = m_session->can_accept_join_request(&node->join_request);
		}

		NETWORK_EVENT(_network_event_level_message, (
			/* an original bug: the address and the nonce are the wrong way round */
			"logic:matchmaking: %s join request from [%s] squad [%s]",
			refuse_reason == _network_join_refuse_reason_none ? "accepting" : "denying",
			transport_secure_nonce_get_string(&node->join_request.party_nonce),
			transport_address_get_string(&node->address)));

		m_session->acknowledge_join_request(&node->address, &node->join_request, refuse_reason);
		remove_join_request(node);
		node = next_node;
	}
}

bool c_group_session_request_handler::validate_join_request(
	s_network_session_join_request const *join_request)
{
	bool valid = true;
	e_network_game_hopper hopper = m_session->get_hopper();
	c_hopper_configuration const *hopper_configuration = multiplayer_game_hoppers_get_hopper_configuration(hopper);

	if (hopper_configuration == NULL)
	{
		NETWORK_EVENT(_network_event_level_error, (
			"logic:matchmaking: can not validate join request, unable to get hopper configuration for hopper [%d]",
			hopper));
		valid = false;
	}

	if (valid && join_request->payload.group_payload.minimum_skill_level > join_request->payload.group_payload.maximum_skill_level)
	{
		NETWORK_EVENT(_network_event_level_error, (
			"logic:matchmaking: invalid join request min skill level [%d] > max skill level [%d]",
			join_request->payload.group_payload.minimum_skill_level,
			join_request->payload.group_payload.maximum_skill_level));
		valid = false;
	}

	return valid;
}

bool c_group_session_request_handler::add_join_request(
	transport_address const *address,
	s_network_session_join_request const *join_request)
{
	bool added = false;

	if (m_pending_join_request_count < k_network_maximum_pending_join_requests)
	{
		s_join_request_list_node *node = static_cast<s_join_request_list_node *>(
			network_heap_allocate_block(
				THIS_FILE,
				718,
				_network_memory_block_join_request,
				sizeof(*node)));
		if (node != NULL)
		{
			match_assert(THIS_FILE, 722, m_pending_join_request_count==get_join_request_count());

			node->join_request = *join_request;
			node->address = *address;
			node->next = m_pending_join_request_list;
			m_pending_join_request_list = node;
			m_pending_join_request_count++;
			added = true;

			match_assert(THIS_FILE, 731, m_pending_join_request_count==get_join_request_count());

			NETWORK_EVENT(_network_event_level_message, (
				"logic:matchmaking: added join request from '%s', player count=%d, secure address=%s",
				transport_address_get_string(address),
				join_request->joining_player_count,
				transport_secure_address_get_string(&join_request->joining_machine_address)));
		}
		else
		{
			char heap_description[1024];
			NETWORK_EVENT(_network_event_level_error, (
				"logic:matchmaking: unable to add join request from [%s], unable to allocate memory our of network heap [%s]",
				transport_address_get_string(address),
				network_heap_describe(heap_description, sizeof(heap_description))));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"logic:matchmaking: unable to add join request from '%s', maximum pending join requests reached",
			transport_address_get_string(address)));
	}

	return added;
}

void c_group_session_request_handler::remove_join_request(
	s_join_request_list_node const *node)
{
	s_join_request_list_node **next = &m_pending_join_request_list;

	match_assert(THIS_FILE, 766, m_pending_join_request_count==get_join_request_count());

	while (*next != NULL && *next != node)
	{
		next = &(*next)->next;
	}

	match_assert(THIS_FILE, 773, *next!=NULL);

	if (*next == node)
	{
		*next = (*next)->next;
		network_heap_free_block(
			THIS_FILE,
			778,
			_network_memory_block_join_request,
			const_cast<s_join_request_list_node *>(node));
		m_pending_join_request_count--;
	}

	match_assert(THIS_FILE, 782, m_pending_join_request_count==get_join_request_count());
}

bool c_group_session_request_handler::is_duplicate_join_request(
	s_network_session_join_request const *join_request)
{
	s_join_request_list_node *node = m_pending_join_request_list;
	bool duplicate = false;

	while (node != NULL && !duplicate)
	{
		if (csmemcmp(&node->join_request.joining_machine_address, &join_request->joining_machine_address, sizeof(join_request->joining_machine_address)) == 0)
		{
			duplicate = true;
		}
		node = node->next;
	}

	return duplicate;
}

long c_group_session_request_handler::get_join_request_count() const
{
#ifdef DEBUG
	s_join_request_list_node *node = m_pending_join_request_list;
	long count = 0;

	while (node != NULL)
	{
		count++;
		node = node->next;
	}

	match_assert(THIS_FILE, 817, count==m_pending_join_request_count);
#endif

	return m_pending_join_request_count;
}
