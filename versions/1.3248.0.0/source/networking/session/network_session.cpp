#include "mcc/vista.h"

/*
NETWORK_SESSION.CPP
*/

/* ---------- headers */

#include <math.h>
#include <new>

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/system_headers.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "game/game_options.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "main/main.h"
#include "main/map_manager.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_session_protocol.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_helpers.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/session/network_session_parameters_ui.h"
#include "networking/session/network_text_chat_manager.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "tag_files/tag_files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\session\\network_session.cpp"

/* ---------- macros */

#define INVALID_BITS(flags, count) (!VALID_BITS(flags, count))

/* ---------- types */

class c_network_election_decision_manipulator : public s_network_election_decision
{
public:
	static c_network_election_decision_manipulator *create(s_network_election_decision *decision);
	static c_network_election_decision_manipulator const *create(s_network_election_decision const *decision);
	bool is_agreeing_peer(s_transport_secure_address const *secure_address) const;
	bool is_connected_peer(s_transport_secure_address const *secure_address) const;
	long find_peer(s_transport_secure_address const *secure_address) const;
	long find_or_add_peer(s_transport_secure_address const *secure_address);
	long add_peer(s_transport_secure_address const *secure_address);
	long add_connected_peer(s_transport_secure_address const *secure_address);
	long add_agreeing_peer(s_transport_secure_address const *secure_address);
	void remove_connected_peer(s_transport_secure_address const *secure_address);
	void remove_agreeing_peer(s_transport_secure_address const *secure_address);
	long get_connected_peer_count() const;
	long get_agreeing_peer_count() const;

private:
	static void *operator new(size_t size, s_network_election_decision *decision);
};

/* ---------- prototypes */

/* xlive.dll, imported by ordinal */
extern "C" unsigned long __stdcall XUserGetXUID(unsigned long user_index, unsigned __int64 *xuid);
extern "C" unsigned long __stdcall XUserMuteListQuery(unsigned long user_index, unsigned __int64 xuid, int *muted);

/* ---------- globals */

static char const *k_network_session_type_strings[k_network_session_type_count] =
{
	"none",
	"squad",
};

static char const *k_network_session_state_strings[k_network_session_state_count] =
{
	"none",
	"peer-joining",
	"peer-join-abort",
	"peer-established",
	"peer-leaving",
	"host-established",
	"host-disband",
	"host-handoff",
	"host-reestablish",
	"election",
	"dead",
};

static char const *k_network_session_class_strings[k_network_session_class_count] =
{
	"offline",
	"system-link",
	"xbox-live",
};

static char const *k_network_session_mode_strings[k_network_session_mode_count] =
{
	"none",
	"idle",
	"setup",
	"ready",
	"in-game",
	"between-game",
	"post-game",
	"migration-start",
	"migration-joining",
	"migration-waiting",
	"migration-disbanding",
};

static char const *k_network_session_death_reason_strings[k_network_session_death_reason_count] =
{
	"none",
	"booted",
};

static char const *k_network_session_status_strings[k_network_session_type_count] =
{
	"network_id0",
	"network_id1",
};

/* ---------- code */

void c_network_session::destroy_session()
{
	if (m_session_manager != NULL)
	{
		m_session_manager->deregister_session(this);
	}

	if (m_local_state != NONE)
	{
		disconnect();
		match_assert(THIS_FILE, 232, m_local_state==_network_session_state_none);
	}

	m_local_state = NONE;
	m_session_class = NONE;
	m_session_type = _network_session_type_none;
	m_message_gateway = NULL;
	m_observer = NULL;
	m_text_chat_manager = NULL;
}

/* the couch stays with its host while that machine has a player who may play with others, and goes to the first such machine otherwise */
void c_network_session::update_virtual_couch_host()
{
	match_assert(THIS_FILE, 752, established() && is_host());
	match_assert(THIS_FILE, 753, m_session_membership.virtual_couch_host_peer_index>=0 && m_session_membership.virtual_couch_host_peer_index<m_session_membership.peer_count);

	s_network_session_peer *host_peer = get_peer(m_session_membership.virtual_couch_host_peer_index);
	s_network_session_player *host_player = host_peer->player_count > 0 ? get_player(host_peer->user_player_indices[0]) : NULL;

	if (host_player == NULL || !TEST_BIT(host_player->player_flags, _network_session_player_multiplayer_allowed_bit))
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_network_session_peer *peer = get_peer(peer_index);
			s_network_session_player *player = peer->player_count > 0 ? get_player(peer->user_player_indices[0]) : NULL;

			if (player != NULL && TEST_BIT(player->player_flags, _network_session_player_multiplayer_allowed_bit))
			{
				m_session_membership.virtual_couch_host_peer_index = peer_index;
				m_session_membership.update_number++;
				m_local_session_membership_update_number++;
				break;
			}
		}
	}
}

bool c_network_session::session_mode_transition_pending(
	long *new_mode,
	dword *timestamp) const
{
	bool result = false;

	match_assert(THIS_FILE, 860, established() && is_host());
	verify_local_state();

	if (m_local_pending_mode_transition)
	{
		if (new_mode != NULL)
		{
			*new_mode = m_local_pending_mode_transition_mode;
		}
		if (timestamp != NULL)
		{
			*timestamp = m_local_pending_mode_transition_timestamp;
		}
		result = true;
	}

	return result;
}

void c_network_session::session_mode_transition_handle_removed_peers()
{
	if (established() && is_host() && m_local_pending_mode_transition)
	{
		bool still_pending = false;
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->mode_transition_pending)
			{
				still_pending = true;
				break;
			}
		}

		if (!still_pending)
		{
			session_mode_transition_complete();
		}

		verify_local_state();
	}
}

void c_network_session::session_mode_transition_complete()
{
	match_assert(THIS_FILE, 957, established() && is_host());

	if (m_local_pending_mode_transition)
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *test_local_peer = get_local_peer(peer_index);
			match_assert(THIS_FILE, 970, !test_local_peer->mode_transition_pending);
		}

		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:mode: [%s] mode transition complete to [#%d](%d)",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_parameters.session_mode_sequence_number,
			m_session_parameters.session_mode));

		m_local_pending_mode_transition = false;
	}
}

bool c_network_session::handle_mode_acknowledge(
	long channel_index,
	s_network_message_mode_acknowledge const *message)
{
	long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
	long peer_index = get_peer_from_observer_channel(observer_channel_index);
	bool result = false;

	match_assert(THIS_FILE, 993, message);
	match_assert(THIS_FILE, 994, established() && is_host());

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		if (m_local_pending_mode_transition)
		{
			if (message->session_mode_sequence_number == m_session_parameters.session_mode_sequence_number &&
				message->session_mode == m_session_parameters.session_mode)
			{
				s_local_session_peer *local_peer = get_local_peer(peer_index);
				match_assert(THIS_FILE, 1007, local_peer->is_remote_peer);

				if (local_peer->mode_transition_pending)
				{
					long other_peer_index;
					bool other_peers_pending = false;

					NETWORK_EVENT(_network_event_level_message, (
						"networking:session:mode: [%s] received mode-acknowledge from peer [%s] for current mode transition [#%d](%d)",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						m_session_parameters.session_mode_sequence_number,
						m_session_parameters.session_mode));

					local_peer->mode_transition_pending = false;
					result = true;

					for (other_peer_index = 0; other_peer_index < m_session_membership.peer_count; other_peer_index++)
					{
						s_local_session_peer *other_local_peer = get_local_peer(other_peer_index);
						if (other_local_peer->is_remote_peer && other_local_peer->mode_transition_pending)
						{
							match_assert(THIS_FILE, 1029, other_peer_index!=peer_index);
							match_assert(THIS_FILE, 1030, other_peer_index!=m_local_peer_index);
							other_peers_pending = true;
							break;
						}
					}

					if (!other_peers_pending)
					{
						session_mode_transition_complete();
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"networking:session:mode: [%s] duplicate mode-acknowledge received from peer [%s] for current mode transition [#%d](%d)",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						m_session_parameters.session_mode_sequence_number,
						m_session_parameters.session_mode));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:session:mode: [%s] mismatched mode-acknowledge received peer [%s] mode [#%d](%d) != current transition to [#%d](%d)",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index),
					message->session_mode_sequence_number,
					message->session_mode,
					m_session_parameters.session_mode_sequence_number,
					m_session_parameters.session_mode));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:session:mode: [%s] mode-acknowledge received from peer [%s] mode [#%d](%d), but current mode [#%d](%d) is not transitioning",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index),
				message->session_mode_sequence_number,
				message->session_mode,
				m_session_parameters.session_mode_sequence_number,
				m_session_parameters.session_mode));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:mode: [%s] mode-acknowledge received from invalid peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));
	}

	return result;
}

void c_network_session::leave_session(bool disconnect_immediately)
{
	if (!disconnected() && !leaving_session() && !m_session_membership_invalid)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:leave:  [%s] leaving session type=%s",
			transport_secure_identifier_to_string(&m_session_id),
			get_type_string(m_session_type)));

		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:handoff: [%s] leaving session %s (state %s)",
				transport_secure_identifier_to_string(&m_session_id),
				disconnect_immediately ? "immediately" : "gracefully",
				get_state_string()));
		}

		switch (m_local_state)
		{
		case _network_session_state_peer_established:
			change_local_state_peer_leaving();
			break;
		case _network_session_state_peer_joining:
			change_local_state_peer_join_abort();
			break;
		case _network_session_state_host_established:
		case _network_session_state_host_handoff:
			if (disconnect_immediately || is_dedicated())
			{
				change_local_state_host_disband();
			}
			else if (m_local_state == _network_session_state_host_handoff)
			{
				match_assert(THIS_FILE, 1112, !m_local_state_data.host_handoff.host_leaving);
				m_local_state_data.host_handoff.host_leaving = true;
			}
			else
			{
				change_local_state_host_handoff(true, NONE, false);
			}
			break;
		case _network_session_state_host_reestablish:
			match_assert(THIS_FILE, 1127, !m_local_state_data.host_reestablish.reestablish_host_leaving);
			m_local_state_data.host_reestablish.reestablish_host_leaving = true;
			break;
		case _network_session_state_election:
			match_assert(THIS_FILE, 1132, !is_dedicated());
			if (disconnect_immediately)
			{
				s_network_message_election_refuse message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				message.refuse_reason = _network_election_refuse_reason_give_up;
				send_message_to_all_peers(_session_message_fastest, _network_message_election_refuse, sizeof(message), &message);
			}
			else
			{
				disconnect();
			}
			break;
		case _network_session_state_dead:
			if (disconnect_immediately)
			{
				/* disconnect called us */
			}
			else
			{
				disconnect();
			}
			break;
		default:
			match_unreachable(THIS_FILE, 1169);
			break;
		}
	}
}

void c_network_session::disconnect()
{
	if (!disconnected())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:handoff: [%s] disconnecting %s session (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_type_string(m_session_type),
			get_state_string()));

		leave_session(true);

		if (m_request_handler != NULL)
		{
			m_request_handler->disconnect_notification();
		}

		for (long peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
		{
			if (m_local_peer_state[peer_index].peer_valid)
			{
				disconnect_local_peer(peer_index);
			}
		}

		m_local_peer_index = NONE;
		reset_connection_state();
		time_release();
		m_local_pending_mode_transition = false;
		session_key_discard();
		csmemset(&m_session_id, 0, sizeof(m_session_id));
		m_session_host_peer_index = NONE;
		m_session_membership_invalid = false;
		csmemset(&m_session_membership, 0, sizeof(m_session_membership));
		m_session_membership.update_number = NONE;
		csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
		m_session_parameters.update_number = NONE;
		csmemset(&m_virtual_couch, 0, sizeof(m_virtual_couch));
		m_virtual_couch.update_number = NONE;
		csmemset(&m_vote_state, 0, sizeof(m_vote_state));
		m_vote_state.update_number = NONE;
		csmemset(m_player_reservations, 0, sizeof(m_player_reservations));
		m_local_state = _network_session_state_none;
	}

	match_assert(THIS_FILE, 1241, disconnected());
}

s_transport_secure_identifier const *c_network_session::get_session_id() const
{
	s_transport_secure_identifier const *session_id = NULL;

	if (!disconnected() && m_secure_key_active)
	{
		session_id = &m_session_id;
	}

	return session_id;
}

bool c_network_session::get_secure_key(
	s_transport_secure_identifier *session_id,
	s_transport_secure_key *session_key,
	long *key_slot,
	long *key_platform) const
{
	bool key_active = false;

	if (!disconnected() && m_secure_key_active)
	{
		if (session_id != NULL)
		{
			*session_id = m_session_id;
		}
		if (session_key != NULL)
		{
			*session_key = m_session_key;
		}
		if (key_slot != NULL)
		{
			*key_slot = m_managed_session_index;
		}
		if (key_platform != NULL)
		{
			*key_platform = m_secure_key_platform;
		}
		key_active = true;
	}

	return key_active;
}

s_network_session_membership const *c_network_session::get_session_membership(
	long *local_peer_index,
	long *host_peer_index) const
{
	match_assert(THIS_FILE, 1289, established());
	match_assert(THIS_FILE, 1290, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 1291, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 1292, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);

	if (local_peer_index != NULL)
	{
		*local_peer_index = m_local_peer_index;
	}
	if (host_peer_index != NULL)
	{
		*host_peer_index = m_session_host_peer_index;
	}

	return &m_session_membership;
}

s_network_session_membership const *c_network_session::get_session_membership_unsafe(
	long *local_peer_index,
	long *host_peer_index) const
{
	s_network_session_membership const *result = NULL;
	long local_index = NONE;
	long host_index = NONE;

	if (!disconnected() && m_session_membership.update_number != NONE)
	{
		match_assert(THIS_FILE, 1324, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 1325, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);

		local_index = m_local_peer_index;
		host_index = m_session_host_peer_index;
		result = &m_session_membership;
	}

	if (local_peer_index != NULL)
	{
		*local_peer_index = local_index;
	}
	if (host_peer_index != NULL)
	{
		*host_peer_index = host_index;
	}

	return result;
}

long c_network_session::get_session_membership_update_number() const
{
	match_assert(THIS_FILE, 1342, established());
	match_assert(THIS_FILE, 1343, m_session_membership.update_number!=NONE);

	return m_session_membership.update_number;
}

bool c_network_session::address_is_remote_peer(
	transport_address const *incoming_address) const
{
	bool is_remote_peer = false;
	long peer_index = get_peer_from_incoming_address(incoming_address);

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		is_remote_peer = true;
	}

	return is_remote_peer;
}

long c_network_session::get_peer_observer_channel(
	long peer_index) const
{
	long observer_channel_index = NONE;

	match_assert(THIS_FILE, 1379, established());

	if (peer_index >= 0 && peer_index < m_session_membership.peer_count)
	{
		s_local_session_peer const *local_peer_state = get_local_peer(peer_index);
		match_assert(THIS_FILE, 1385, local_peer_state->peer_valid);
		if (local_peer_state->is_remote_peer)
		{
			observer_channel_index = local_peer_state->observer_channel_index;
		}
	}

	return observer_channel_index;
}

bool c_network_session::observing_channel(long observer_channel_index) const
{
	long peer_index = get_peer_from_observer_channel(observer_channel_index);
	return peer_index != NONE;
}

bool c_network_session::observer_owns_channel(long channel_index) const
{
	long result = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
	return result != NONE;
}

bool c_network_session::host_assume_leadership()
{
	bool success = false;

	if (established())
	{
		if (is_host())
		{
			if (m_session_membership.leader_peer_index != m_local_peer_index)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"networking:session:membership: [%s] assuming leadership ([#%d] -> [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					m_session_membership.leader_peer_index,
					m_local_peer_index));

				match_assert(THIS_FILE, 1836, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
				m_session_membership.leader_peer_index = m_local_peer_index;
				m_session_membership.update_number++;
				m_local_session_membership_update_number++;
			}
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session: membership: [%s] failed assuming leadership, not host of session",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session: membership: [%s] failed assuming leadership, session not established",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return success;
}

bool c_network_session::membership_is_locked() const
{
	bool locked = false;

	match_assert(THIS_FILE, 1919, is_host());

	locked = (
		m_local_state == _network_session_state_host_handoff ||
		m_local_state == _network_session_state_host_disband ||
		m_local_state == _network_session_state_host_reestablish);

	match_assert(THIS_FILE, 1928, established() || locked);

	return locked;
}

__declspec(noinline) bool c_network_session::session_is_full(long joining_peer_count, long joining_player_count) const
{
	bool session_full = false;

	if (established())
	{
		match_assert(THIS_FILE, 1943, m_session_membership.update_number!=NONE);
		match_assert(THIS_FILE, 1944, m_session_parameters.maximum_peer_count>0 && m_session_parameters.maximum_peer_count<=k_network_maximum_machines_per_session);
		match_assert(THIS_FILE, 1945, m_session_parameters.maximum_player_count>0 && m_session_parameters.maximum_player_count<=k_network_maximum_players_per_session);

		session_full = session_full || (m_session_membership.peer_count + joining_peer_count > m_session_parameters.maximum_peer_count);
		session_full = session_full || (m_session_membership.player_count + joining_player_count > m_session_parameters.maximum_player_count);
	}

	return session_full;
}

__declspec(noinline) bool c_network_session::player_space_is_available(
	long player_count,
	bool create_player_reservations,
	s_player_identifier const *player_ids) const
{
	long reserved_for_these_players = 0;

	match_assert(THIS_FILE, 1961, player_ids!=NULL);

	if (!create_player_reservations)
	{
		for (long player_index = 0; player_index < player_count; player_index++)
		{
			if (find_reservation(&player_ids[player_index], NULL))
			{
				reserved_for_these_players++;
			}
		}
	}

	return player_count <= get_player_space_available() + reserved_for_these_players;
}

e_network_game_start_mode c_network_session::get_start_mode() const
{
	e_network_game_start_mode start_mode = _network_game_start_mode_none;

	if (established())
	{
		start_mode = m_session_parameters.start_mode;
	}

	return start_mode;
}

bool c_network_session::get_end_game() const
{
	bool end_game = false;

	if (established())
	{
		end_game = m_session_parameters.end_game;
	}

	return end_game;
}

bool c_network_session::get_round_id(
	s_online_arbitration_round_id *round_id) const
{
	bool result = false;

	match_assert(THIS_FILE, 2094, 0 && "code removal in progress");

	return result;
}

bool c_network_session::get_custom_map_id(
	s_map_id const **out_map_id) const
{
	bool result = false;

	match_assert(THIS_FILE, 2124, out_map_id!=NULL);

	if (established())
	{
		*out_map_id = &m_session_parameters.game.next_game[0].custom_map_id;
		result = true;
	}

	return result;
}

unsigned __int64 c_network_session::get_game_instance() const
{
	unsigned __int64 game_instance = 0xFFFFFFFFFFFFFFFFULL;

	if (established())
	{
		game_instance = m_session_parameters.game.game_instance;
	}

	return game_instance;
}

dword c_network_session::get_random_seed() const
{
	dword random_seed = 0xFFFFFFFF;

	if (established())
	{
		random_seed = m_session_parameters.game.random_seed;
	}

	return random_seed;
}

long c_network_session::get_simulation_protocol() const
{
	long simulation_protocol = NONE;

	if (established())
	{
		simulation_protocol = m_session_parameters.game.simulation_protocol;
	}

	return simulation_protocol;
}

s_game_variant const *c_network_session::get_game_variant() const
{
	return established() ? &m_session_parameters.game.next_game[0].variant : NULL;
}

s_network_ui_state const *c_network_session::get_ui_state() const
{
	s_network_ui_state const *ui_state = NULL;

	if (established())
	{
		ui_state = &m_session_parameters.ui_state;
	}

	return ui_state;
}

bool c_network_session::countdown_timer_is_locked() const
{
	bool countdown_locked = false;

	if (established() && m_session_parameters.countdown_timer_active)
	{
		countdown_locked = m_session_parameters.countdown_timer_locked;
	}

	return countdown_locked;
}

e_network_game_countdown_delayed_reason c_network_session::get_countdown_delayed_reason() const
{
	e_network_game_countdown_delayed_reason delayed_reason = _network_game_countdown_delayed_reason_none;

	if (established() && m_session_parameters.countdown_timer_active)
	{
		delayed_reason = m_session_parameters.countdown_delayed_reason;
	}

	return delayed_reason;
}

e_language c_network_session::get_language() const
{
	e_language language = get_current_language();

	if (established())
	{
		language = m_session_parameters.language;
	}

	return language;
}

long c_network_session::get_privacy_mode() const
{
	long privacy_mode = _network_game_privacy_open;

	if (established())
	{
		privacy_mode = m_session_parameters.privacy_mode;
	}

	return privacy_mode;
}

long c_network_session::get_maximum_peer_count() const
{
	long maximum_peer_count = k_network_maximum_machines_per_session;

	if (established())
	{
		maximum_peer_count = m_session_parameters.maximum_peer_count;
	}

	return maximum_peer_count;
}

long c_network_session::get_maximum_player_count() const
{
	long maximum_player_count = k_network_maximum_players_per_session;

	if (established())
	{
		maximum_player_count = m_session_parameters.maximum_player_count;
	}

	return maximum_player_count;
}

s_transport_secure_identifier const *c_network_session::get_gateway_session() const
{
	s_transport_secure_identifier const *gateway_session_id = NULL;

	if (established() && m_session_parameters.gateway_session_exists)
	{
		gateway_session_id = &m_session_parameters.gateway_session_id;
	}

	return gateway_session_id;
}

bool c_network_session::host_parameters_stop_countdown_timer()
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host stopping coutdown timer",
			transport_secure_identifier_to_string(&m_session_id)));

		apply_countdown_timer(m_session_membership.leader_peer_index, false, 0, false, _network_game_countdown_delayed_reason_none, NULL);
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] round id change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::get_xsession_info(s_xsession_info const **xsession_info) const
{
	match_assert(THIS_FILE, 3586, xsession_info!=NULL);

	bool result = false;
	if (established())
	{
		*xsession_info = m_virtual_couch.exists ? &m_virtual_couch.xsession_info : NULL;
		result = true;
	}

	return result;
}

bool c_network_session::get_xuids(
	long *xuid_count,
	unsigned __int64 const **xuids) const
{
	match_assert(THIS_FILE, 3601, xuid_count!=NULL);
	match_assert(THIS_FILE, 3602, xuids!=NULL);

	bool result = false;
	if (established())
	{
		if (m_virtual_couch.exists)
		{
			*xuid_count = m_virtual_couch.xuid_count;
			*xuids = m_virtual_couch.xuids;
		}
		else
		{
			*xuid_count = 0;
			*xuids = NULL;
		}
		result = true;
	}

	return result;
}

s_network_session_vote_state const *c_network_session::get_vote_state() const
{
	return &m_vote_state;
}

bool c_network_session::host_parameters_set_round_id(s_online_arbitration_round_id const *round_id)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying round id change",
			transport_secure_identifier_to_string(&m_session_id)));

		match_assert(THIS_FILE, 3700, 0 && "code removal in progress");
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] round id change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_maximum_player_count(long maximum_player_count)
{
	bool result = false;

	match_assert(THIS_FILE, 3768, maximum_player_count>=0&&maximum_player_count<=k_network_maximum_players_per_session);

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying maximum player count change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.maximum_player_count = maximum_player_count;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] maximum-player count change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_maximum_peer_count(long maximum_peer_count)
{
	bool result = false;

	match_assert(THIS_FILE, 3797, maximum_peer_count>=0&&maximum_peer_count<=k_network_maximum_machines_per_session);

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying maximum peer count change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.maximum_peer_count = maximum_peer_count;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] maximum-peer count change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_game_instance(unsigned __int64 game_instance)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying game instance change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.game.game_instance = game_instance;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] game instance change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_clear_end_game()
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host clearing the end game flag",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.end_game = false;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] clearing of end game flag denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_random_seed(dword random_seed)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying random seed change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.game.random_seed = random_seed;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] random seed change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::join_allowed_by_privacy() const
{
	bool allowed_by_privacy = false;

	match_assert(THIS_FILE, 4129, established() && is_host());

	switch (m_session_parameters.privacy_mode)
	{
	case _network_game_privacy_open:
	case _network_game_privacy_gold_only:
	case _network_game_privacy_invitation_only:
		allowed_by_privacy = true;
		break;
	case _network_game_privacy_closed:
		allowed_by_privacy = false;
		break;
	default:
		match_unreachable(THIS_FILE, 4160);
		break;
	}

	return allowed_by_privacy;
}

bool c_network_session::join_abort(
	transport_address const *incoming_address,
	s_transport_secure_nonce const *join_nonce)
{
	bool handled = false;

	match_assert(THIS_FILE, 4403, incoming_address);
	match_assert(THIS_FILE, 4404, established());
	match_assert(THIS_FILE, 4405, is_host());

	long peer_index = get_peer_from_incoming_address(incoming_address);
	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] join-abort received from peer [%s] already in our session",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		handled = handle_leave_internal(peer_index);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] join-abort received from [%s] that is not a peer in our session",
			transport_secure_identifier_to_string(&m_session_id),
			transport_address_get_string(incoming_address)));

		handled = true;
	}

	return handled;
}

bool c_network_session::waiting_for_host_connection(
	transport_address const *incoming_address) const
{
	bool waiting_for_connection = false;

	if (current_local_state() == _network_session_state_peer_joining)
	{
		match_assert(THIS_FILE, 4437, transport_address_valid(&m_local_state_data.peer_joining.join_usable_address));
		waiting_for_connection = transport_address_equivalent(incoming_address, &m_local_state_data.peer_joining.join_usable_address, false);
	}

	return waiting_for_connection;
}

__declspec(noinline) void c_network_session::host_connection_refused(transport_address const *incoming_address)
{
	if (waiting_for_host_connection(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:join: [%s] host connection refused, aborting join",
			transport_secure_identifier_to_string(&m_session_id)));

		match_assert(THIS_FILE, 4454, current_local_state()==_network_session_state_peer_joining);
		disconnect();
	}
}

bool c_network_session::waiting_for_initial_update() const
{
	return m_session_membership.update_number == NONE || m_session_parameters.update_number == NONE;
}

bool c_network_session::join_abort_in_progress(
	transport_address const *incoming_address) const
{
	bool join_abort = false;

	if (current_local_state() == _network_session_state_peer_join_abort)
	{
		match_assert(THIS_FILE, 4477, transport_address_valid(&m_local_state_data.peer_join_abort.join_usable_address));
		join_abort = transport_address_equivalent(incoming_address, &m_local_state_data.peer_join_abort.join_usable_address, false);
	}

	return join_abort;
}

void c_network_session::join_abort_successful(transport_address const *incoming_address)
{
	if (current_local_state() == _network_session_state_peer_join_abort)
	{
		match_assert(THIS_FILE, 4490, transport_address_valid(&m_local_state_data.peer_join_abort.join_usable_address));

		if (transport_address_equivalent(incoming_address, &m_local_state_data.peer_join_abort.join_usable_address, false))
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:join: [%s] join-abort-refusal received, join is now aborted",
				transport_secure_identifier_to_string(&m_session_id)));

			disconnect();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:session:join: [%s] join-abort-refusal received from an incorrect source (%s)",
				transport_secure_identifier_to_string(&m_session_id),
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:join: [%s] join-abort-refusal received but not trying to abort a join",
			transport_secure_identifier_to_string(&m_session_id)));
	}
}

bool c_network_session::handle_leave_internal(long peer_index)
{
	bool left_successfully = false;

	match_assert(THIS_FILE, 4225, is_host());
	match_assert(THIS_FILE, 4559, established());
	match_assert(THIS_FILE, 4561, peer_index!=NONE);
	match_assert(THIS_FILE, 4562, peer_index!=m_local_peer_index);

	if (!membership_is_locked())
	{
		s_transport_secure_nonce party_nonce = m_session_membership.peers[peer_index].party_nonce;

		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:membership: %s leave-request accepted for peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		s_local_session_peer *local_peer = get_local_peer(peer_index);
		match_assert(THIS_FILE, 4575, local_peer->is_remote_peer);

		s_network_message_leave_acknowledge message;
		csmemset(&message, 0, sizeof(message));
		message.session_id = m_session_id;
		m_observer->observer_channel_send_message(
			observer_owner(),
			local_peer->observer_channel_index,
			true,
			_network_message_leave_acknowledge,
			sizeof(message),
			&message);

		session_membership_remove_peer_internal(peer_index);

		if (m_request_handler != NULL)
		{
			m_request_handler->peer_leave_notification(&party_nonce);
		}

		left_successfully = true;
	}
	else
	{
		if (m_local_state == _network_session_state_host_handoff)
		{
			handoff_remove_peer_from_consideration(peer_index);
		}
		else if (m_local_state == _network_session_state_host_reestablish)
		{
			reestablish_remove_peer_from_reestablishment(peer_index);
		}

		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] leave-request from peer [%s] denied, session membership is locked (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index),
			get_state_string()));
	}

	return left_successfully;
}

void c_network_session::handle_leave_acknowledgement(transport_address const *incoming_address)
{
	if (current_local_state() == _network_session_state_peer_leaving)
	{
		long peer_index = get_peer_from_incoming_address(incoming_address);
		if (peer_index == m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:membership: [%s] leave-acknowledgement received, leave is now complete",
				transport_secure_identifier_to_string(&m_session_id)));

			disconnect();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:session:membership: [%s] leave-acknowledgement received from invalid source '%s' (peer [%s] != host [%s])",
				transport_secure_identifier_to_string(&m_session_id),
				transport_address_get_string(incoming_address),
				get_peer_description(peer_index),
				get_peer_description(m_session_host_peer_index)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] leave-acknowledgement received but not trying to leave (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}
}

bool c_network_session::handle_countdown_timer(
	long channel_index,
	s_network_message_countdown_timer const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"networking:session:parameters: [%s] countdown-timer handled from peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			apply_countdown_timer(
				peer_index,
				message->countdown_running,
				message->countdown_timer,
				false,
				message->delayed_reason,
				message->delayed_reason == _network_game_countdown_delayed_reason_player ? &message->responsible_identifier : NULL);
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:parameters: [%s] countdown-timer request received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] countdown-timer request received but not host, can't set countdown timer (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::apply_countdown_timer(
	long peer_index,
	bool countdown_running,
	long countdown_timer,
	bool countdown_locked,
	e_network_game_countdown_delayed_reason delayed_reason,
	s_player_identifier const *responsible_player)
{
	bool delay_active = false;
	bool changed = false;

	match_assert(THIS_FILE, 6358, established() && is_host());
	match_assert(THIS_FILE, 6359, countdown_timer>=0);

	if (peer_index != m_session_membership.leader_peer_index)
	{
		countdown_locked = false;
		if (m_session_parameters.countdown_timer_locked && delayed_reason != _network_game_countdown_delayed_reason_none)
		{
			countdown_running = false;
		}
		else
		{
			countdown_running = m_session_parameters.countdown_timer_active;
		}
	}

	if (m_session_parameters.countdown_delayed_reason != _network_game_countdown_delayed_reason_none &&
		m_session_parameters.countdown_delayed_timer > countdown_timer)
	{
		m_session_parameters.countdown_delayed_reason = _network_game_countdown_delayed_reason_none;
		m_session_parameters.countdown_delayed_timer = NONE;
		csmemset(&m_session_parameters.countdown_delayed_culprit, 0, sizeof(m_session_parameters.countdown_delayed_culprit));

		NETWORK_EVENT(_network_event_level_status, ("networking:session:timer: clearing delay reason"));

		m_session_parameters.update_number++;
		changed = true;
	}

	if (delayed_reason != _network_game_countdown_delayed_reason_none &&
		countdown_running &&
		m_session_parameters.countdown_timer_active)
	{
		delay_active = true;
	}

	if (m_session_parameters.countdown_timer_active != countdown_running ||
		m_session_parameters.countdown_timer_msec != countdown_timer ||
		m_session_parameters.countdown_delayed_reason != delayed_reason ||
		m_session_parameters.countdown_timer_locked != countdown_locked)
	{
		m_session_parameters.countdown_timer_active = countdown_running;
		m_session_parameters.countdown_timer_msec = countdown_timer;
		m_session_parameters.countdown_timer_locked = (is_host() && is_dedicated()) ? true : countdown_locked;

		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:timer: countdown timer set (running=%d, timer=%d)",
			countdown_running,
			countdown_timer));

		if (delay_active)
		{
			m_session_parameters.countdown_delayed_reason = delayed_reason;
			m_session_parameters.countdown_delayed_timer = countdown_timer;

			NETWORK_EVENT(_network_event_level_status, (
				"networking:session:timer: countdown timer delay set (reason=%d, delayed timer=%d)",
				delayed_reason,
				countdown_timer));

			if (delayed_reason == _network_game_countdown_delayed_reason_player)
			{
				match_assert(THIS_FILE, 6431, responsible_player);
				m_session_parameters.countdown_delayed_culprit = *responsible_player;
			}
			else
			{
				csmemset(&m_session_parameters.countdown_delayed_culprit, 0, sizeof(m_session_parameters.countdown_delayed_culprit));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, ("networking:session:timer: countdown timer delay cleared"));

			m_session_parameters.countdown_delayed_reason = _network_game_countdown_delayed_reason_none;
			m_session_parameters.countdown_delayed_timer = NONE;
			csmemset(&m_session_parameters.countdown_delayed_culprit, 0, sizeof(m_session_parameters.countdown_delayed_culprit));
		}

		m_session_parameters.update_number++;
		changed = true;
	}

	return changed;
}

bool c_network_session::handle_session_disband(
	transport_address const *incoming_address,
	s_network_message_session_disband const *message)
{
	bool handled_message = false;

	if (host_exists_at_incoming_address(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:protocol: [%s] session-disband received from host",
			transport_secure_identifier_to_string(&m_session_id)));

		if (waiting_for_host_connection(incoming_address))
		{
			host_connection_refused(incoming_address);
		}
		else
		{
			handle_disconnection();
		}
		handled_message = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:protocol: [%s] session-disband received from a source '%s' other than the host",
			transport_secure_identifier_to_string(&m_session_id),
			transport_address_get_string(incoming_address)));
	}

	return handled_message;
}

bool c_network_session::handle_peer_handoff(
	long channel_index,
	s_network_message_peer_handoff const *message)
{
	bool handled_message = false;

	if (m_local_state == _network_session_state_host_handoff && m_local_state_data.host_handoff.handoff_initiated)
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index && peer_index != m_session_host_peer_index)
		{
			if (message->new_host_peer_index >= 0 &&
				message->new_host_peer_index < m_session_membership.peer_count &&
				message->new_host_peer_index == m_local_state_data.host_handoff.handoff_peer_index)
			{
				if (transport_secure_address_compare(
						&message->new_host_address,
						&m_session_membership.peers[message->new_host_peer_index].secure_address))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:session:protocol: [%s] peer-handoff peer [%s] reply received",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index)));

					SET_BIT(m_local_state_data.host_handoff.handoff_initiate_acknowledged_peer_mask, peer_index, true);
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"networking:session:protocol: [%s] peer-handoff peer [%s] reply-peer [%s] address mismatch",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						get_peer_description(message->new_host_peer_index)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:session:protocol: [%s] peer-handoff peer [%s] invalid reply-peer [#%d] (range [0,%d-1] expected [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index),
					message->new_host_peer_index,
					m_session_membership.peer_count,
					m_local_state_data.host_handoff.handoff_peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:protocol: [%s] peer-handoff invalid peer [#%d] (range [0,%d-1] us [%s] host [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.peer_count,
				get_peer_description(m_local_peer_index),
				m_session_host_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:protocol: [%s] peer-handoff received but not in host-handoff state (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_host_transition(
	s_network_message_host_transition const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 6818, established() && !is_host());

	if (m_session_host_transition_peer_index == m_local_peer_index)
	{
		match_assert(THIS_FILE, 6824, m_session_membership.update_number!=NONE);

		NETWORK_EVENT(_network_event_level_message, ("lifecycle: HOST-TRANSITION %s", get_type_string(m_session_type)));

		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:protocol: [%s] host-transition accepted to local peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(m_local_peer_index)));
		}

		change_local_state_host_reestablish(m_session_parameters.session_mode == _network_session_mode_in_game);
		handled_message = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:protocol: [%s] unauthorized host-transition received (current transition peer [%s]!=[%s])",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(m_session_host_transition_peer_index),
			get_peer_description(m_local_peer_index)));
	}

	return handled_message;
}

bool c_network_session::handle_host_decline(
	long channel_index,
	s_network_message_host_decline const *message)
{
	long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
	long peer_index = get_peer_from_observer_channel(observer_channel_index);
	bool handled_message = false;

	if (established() && !is_host())
	{
		if (peer_index == m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:protocol: [%s] received host-decline (state %s) from our host [%s], we are disconnected",
				transport_secure_identifier_to_string(&m_session_id),
				get_state_string(),
				get_peer_description(peer_index)));

			handle_disconnection();
			handled_message = true;
		}
	}
	else if (peer_joining())
	{
		if (peer_index == m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:protocol: [%s] received host-decline (state %s) from host [%s] while joining, aborting join",
				transport_secure_identifier_to_string(&m_session_id),
				get_state_string(),
				get_peer_description(peer_index)));

			leave_session(false);
			handled_message = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:protocol: [%s] not established as peer (%s), ignoring host-decline received from peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string(),
			get_peer_description(peer_index)));
		handled_message = true;
	}

	if (!handled_message)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:protocol: [%s] ignoring host-decline received from non-authoritative peer [%s] (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index),
			get_state_string()));
		handled_message = true;
	}

	return handled_message;
}

bool c_network_session::handle_peer_reestablish(
	long channel_index,
	s_network_message_peer_reestablish const *message)
{
	bool handled_message = false;

	if (m_local_state == _network_session_state_host_reestablish)
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);

		if (peer_index != NONE && peer_index != m_local_peer_index && peer_index != m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:protocol: [%s] peer-reestablish received from peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			SET_BIT(m_local_state_data.host_reestablish.reestablish_acknowledged_peer_mask, peer_index, true);
			m_local_peer_state[peer_index].peer_needs_reestablishment = false;
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:protocol: [%s] peer-reestablish received from invalid peer [#%d] (range [0,%d-1] us [#%d] host [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.peer_count,
				m_local_peer_index,
				m_session_host_peer_index));
		}
	}
	else if (is_host())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:protocol: [%s] peer-reestablish received but not in host-reestablish state (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:protocol: [%s] peer-reestablish received but we are not host (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_delegate_leadership(
	long channel_index,
	s_network_message_delegate_leadership const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		long desired_leader_peer_index = get_peer_from_secure_address(&message->desired_leader_address);
		if (peer_index == m_session_membership.leader_peer_index && peer_index != m_local_peer_index)
		{
			if (desired_leader_peer_index != NONE)
			{
				if (m_session_membership.leader_peer_index != desired_leader_peer_index)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:session:membership: [%s] delegate-leadership accepted from peer [#%d] -> peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						desired_leader_peer_index));

					match_assert(THIS_FILE, 7728, desired_leader_peer_index>=0 && desired_leader_peer_index<m_session_membership.peer_count);
					m_session_membership.leader_peer_index = desired_leader_peer_index;
					m_session_membership.update_number++;
					m_local_session_membership_update_number++;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:session:membership: [%s] delegate-leadership discarded as irrelevant from peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index));
				}
				handled_message = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:session:membership: [%s] delegate-leadership received specifying invalid peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					desired_leader_peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:membership: [%s] delegate-leadership received from invalid peer [#%d] (leader [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.leader_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:membership: [%s] delegate-leadership received but not host, can't update properties (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_player_refuse(
	long channel_index,
	s_network_message_player_refuse const *message)
{
	bool handled_message = false;

	if (established() && channel_is_authoritative(channel_index))
	{
		if (message->user_index >= 0 && message->user_index < k_number_of_users)
		{
			match_assert(THIS_FILE, 7902, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
			if (m_session_membership.peers[m_local_peer_index].user_player_indices[message->user_index] == NONE)
			{
				m_local_user_player_add[message->user_index].player_add_refused = true;
				m_local_user_player_add[message->user_index].player_identifier = message->player_identifier;

				NETWORK_EVENT(_network_event_level_warning, (
					"networking:session:membership: [%s] player-refuse received from host (local user [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:session:membership: [%s] player-refuse received from host for user [#%d] already associated with player [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index,
					m_session_membership.peers[m_local_peer_index].user_player_indices[message->user_index]));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:membership: [%s] player-refuse received for invalid user index [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				message->user_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] player-refuse received over incoming channel but not authoritative",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::handle_player_remove(
	long channel_index,
	s_network_message_player_remove const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			if (message->user_index >= 0 && message->user_index < k_number_of_users)
			{
				long player_index = m_session_membership.peers[peer_index].user_player_indices[message->user_index];
				if (player_index != NONE)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:session:membership: [%s] player-remove accepted for peer/user/player [#%d]/[#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index,
						player_index));

					session_membership_remove_player_authoritative(player_index);
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"networking:session:membership: [%s] player-remove received but no player associated with peer/user [#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:session:membership: [%s] player-remove received for invalid user_index [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:membership: [%s] player-remove received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] player-remove received but not host, can't remove players",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::desire_channel_heartbeat(long observer_index) const
{
	bool desire_heartbeat = false;

	if (established())
	{
		long peer_index = get_peer_from_observer_channel(observer_index);
		if (peer_index == m_session_host_peer_index)
		{
			desire_heartbeat = true;
		}
		else if (m_local_peer_index == m_session_host_peer_index && peer_index != NONE)
		{
			desire_heartbeat = true;
		}
	}

	return desire_heartbeat;
}

bool c_network_session::attempt_channel_connection(long observer_index) const
{
	bool attempt_connection = false;
	if (is_host())
	{
		attempt_connection = true;
	}
	else
	{
		long peer_index = get_peer_from_observer_channel(observer_index);
		if (peer_index != NONE && peer_index == m_session_host_peer_index)
		{
			attempt_connection = true;
		}
	}
	return attempt_connection;
}

bool c_network_session::attempt_channel_reconnection(long observer_index, bool ever_connected) const
{
	long peer_index = get_peer_from_observer_channel(observer_index);
	bool attempt_reconnection = false;

	if (peer_index != NONE)
	{
		s_network_session_peer const *peer = NULL;
		if (established())
		{
			peer = get_peer(peer_index);
		}

		if (is_host() && !ever_connected && (peer == NULL || peer->player_count == 0))
		{
			attempt_reconnection = false;
		}
		else if (leaving_session() && !is_host())
		{
			attempt_reconnection = false;
		}
		else
		{
			attempt_reconnection = true;
		}
	}

	return attempt_reconnection;
}

long c_network_session::find_channel(long channel_index)
{
	return m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
}

bool c_network_session::channel_is_authoritative(long channel_index)
{
	bool channel_authoritative = false;

	if ((established() || peer_joining()) && !is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index == m_session_host_peer_index)
		{
			channel_authoritative = true;
		}
	}

	return channel_authoritative;
}

char const *c_network_session::get_type_string(long session_type)
{
	char const *type_string = "<unknown>";

	if (session_type >= 0 && session_type < k_network_session_type_count)
	{
		type_string = k_network_session_type_strings[session_type];
	}

	return type_string;
}

char const *c_network_session::get_state_string() const
{
	long current_state = current_local_state();
	match_assert(THIS_FILE, 8348, current_state>=0 && current_state<k_network_session_state_count);
	return k_network_session_state_strings[current_state];
}

char const *c_network_session::get_death_reason_string() const
{
	e_network_session_death_reason death_reason = this->death_reason();
	match_assert(THIS_FILE, 8366, death_reason>=0&&death_reason<k_network_session_death_reason_count);
	return k_network_session_death_reason_strings[death_reason];
}

char const *c_network_session::get_peer_description(long peer_index) const
{
	long const k_peer_description_count = 2;
	static char descriptions[k_peer_description_count][35];
	static long description_index = 0;

	char *peer_description = descriptions[description_index];
	description_index = (description_index + 1) % k_peer_description_count;

	if (established() &&
		peer_index >= 0 &&
		peer_index < m_session_membership.peer_count &&
		m_session_membership.peers[peer_index].properties.peer_name[0] != 0)
	{
		csnzprintf(
			peer_description,
			sizeof(descriptions[0]),
			"#%02d:%S:%s",
			peer_index,
			m_session_membership.peers[peer_index].properties.peer_name,
			transport_secure_address_get_mac_string(&m_session_membership.peers[peer_index].secure_address));
	}
	else
	{
		csnzprintf(peer_description, sizeof(descriptions[0]), "#%02d", peer_index);
	}

	return peer_description;
}

bool c_network_session::player_is_muted(long input_player_index) const
{
	bool result = false;
	int muted = 0;

	match_assert(THIS_FILE, 8567, !disconnected());
	long player_index = (long const volatile &)input_player_index;
	match_assert(THIS_FILE, 8568, player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 8569, TEST_BIT(m_session_membership.player_valid_flags, player_index));

	if (input_player_index != NONE && is_live_session())
	{
		unsigned __int64 xuid;
		memcpy_s(&xuid, sizeof(xuid), &m_session_membership.players[player_index].player_identifier, sizeof(m_session_membership.players[player_index].player_identifier));

		unsigned long error = XUserMuteListQuery(0, xuid, &muted);
		if (error == 0)
		{
			if (muted)
			{
				result = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:session::player_is_muted: failed to get mute info from Panorama (error code = %xh)", error));
			result = true;
		}
	}

	return result;
}

s_network_session_peer const *c_network_session::get_peer(long peer_index) const
{
	match_assert(THIS_FILE, 8639, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8640, peer_index>=0 && peer_index<m_session_membership.peer_count);
	return &m_session_membership.peers[peer_index];
}

s_network_session_peer *c_network_session::get_peer(long peer_index)
{
	match_assert(THIS_FILE, 8649, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8650, peer_index>=0 && peer_index<m_session_membership.peer_count);
	return &m_session_membership.peers[peer_index];
}

c_network_session::s_local_session_peer const *c_network_session::get_local_peer(long peer_index) const
{
	s_local_session_peer const *local_peer = &m_local_peer_state[peer_index];
	match_assert(THIS_FILE, 8678, peer_index>=0 && peer_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 8679, local_peer->peer_valid);
	return local_peer;
}

c_network_session::s_local_session_peer *c_network_session::get_local_peer(long peer_index)
{
	s_local_session_peer *local_peer = &m_local_peer_state[peer_index];
	match_assert(THIS_FILE, 8690, peer_index>=0 && peer_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 8691, local_peer->peer_valid);
	return local_peer;
}

long c_network_session::get_peer_from_observer_channel(long observer_channel_index) const
{
	long result = NONE;

	if (observer_channel_index != NONE)
	{
		for (long peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
		{
			if (m_local_peer_state[peer_index].peer_valid &&
				m_local_peer_state[peer_index].observer_channel_index == observer_channel_index)
			{
				result = peer_index;
				break;
			}
		}
	}

	return result;
}

long c_network_session::get_peer_from_incoming_address(transport_address const *incoming_address) const
{
	long result = NONE;

	match_assert(THIS_FILE, 8727, incoming_address);

	if (!disconnected() && m_secure_key_active)
	{
		s_transport_secure_address secure_address;
		if (transport_secure_address_retrieve(incoming_address, m_secure_key_platform, NULL, NULL, NULL, &secure_address))
		{
			result = get_peer_from_secure_address(&secure_address);
		}
	}

	return result;
}

long c_network_session::get_peer_from_unique_identifier(
	s_transport_unique_identifier const *unique_identifier) const
{
	long result = NONE;

	match_assert(THIS_FILE, 8758, unique_identifier);

	if (!disconnected() && m_session_membership.update_number != NONE)
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_transport_unique_identifier peer_identifier;
			transport_secure_address_extract_identifier(&m_session_membership.peers[peer_index].secure_address, &peer_identifier);
			if (csmemcmp(&peer_identifier, unique_identifier, sizeof(peer_identifier)) == 0)
			{
				result = peer_index;
				break;
			}
		}
	}

	return result;
}

long c_network_session::get_peer_from_secure_address(
	s_transport_secure_address const *secure_address) const
{
	long result = NONE;

	match_assert(THIS_FILE, 8790, secure_address);

	if (!disconnected() && m_session_membership.update_number != NONE)
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			if (transport_secure_address_compare(secure_address, &m_session_membership.peers[peer_index].secure_address))
			{
				result = peer_index;
				break;
			}
		}
	}

	return result;
}

__declspec(noinline) bool c_network_session::host_exists_at_incoming_address(
	transport_address const *incoming_address) const
{
	bool result = false;

	match_assert(THIS_FILE, 8820, incoming_address);

	if (waiting_for_host_connection(incoming_address))
	{
		result = true;
	}
	else if (established() || peer_joining())
	{
		long peer_index = get_peer_from_incoming_address(incoming_address);
		if (peer_index != NONE && peer_index != m_local_peer_index && peer_index == m_session_host_peer_index)
		{
			result = true;
		}
	}

	return result;
}

s_network_session_player const *c_network_session::get_player(long player_index) const
{
	match_assert(THIS_FILE, 8847, !disconnected());
	match_assert(THIS_FILE, 8848, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8849, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 8850, TEST_BIT(m_session_membership.player_valid_flags, player_index));
	return &m_session_membership.players[player_index];
}

s_network_session_player *c_network_session::get_player(long player_index)
{
	match_assert(THIS_FILE, 8859, !disconnected());
	match_assert(THIS_FILE, 8860, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8861, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 8862, TEST_BIT(m_session_membership.player_valid_flags, player_index));
	return &m_session_membership.players[player_index];
}

bool c_network_session::peer_is_member(s_transport_secure_address const *secure_address) const
{
	return get_peer_from_secure_address(secure_address) != NONE;
}

bool c_network_session::player_is_member(s_player_identifier const *player_identifier) const
{
	return get_player_from_identifier(player_identifier) != NONE;
}

long c_network_session::get_local_peer_index() const
{
	return m_local_peer_index;
}

long c_network_session::get_peer_index_of_player(long player_index) const
{
	long peer_index = NONE;

	if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
	{
		peer_index = get_player(player_index)->peer_index;
	}

	return peer_index;
}

/* NONE when several players share the machine */
long c_network_session::get_only_player_of_peer(long peer_index) const
{
	long player_index = NONE;
	s_network_session_peer const *peer = get_peer(peer_index);

	match_assert(THIS_FILE, 8907, peer);

	if (peer->player_count == 1)
	{
		player_index = peer->user_player_indices[0];
	}

	return player_index;
}

/* the team with the fewest players when two or more teams have some, otherwise the first empty one */
long c_network_session::get_smallest_team(word available_team_mask) const
{
	long result = 0;
	byte team_player_counts[k_multiplayer_team_count] = { 0 };
	short used_team_count = 0;
	short smallest_team_index = NONE;
	byte smallest_team_player_count = 0;

	for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
	{
		if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
		{
			short player_team_index = m_session_membership.players[player_index].current_player_data.team_index;
			if (player_team_index != NONE && TEST_BIT(available_team_mask, player_team_index))
			{
				team_player_counts[player_team_index]++;
			}
		}
	}

	for (short team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		if (team_player_counts[team_index] > 0)
		{
			used_team_count++;
			if (smallest_team_index == NONE || team_player_counts[team_index] < smallest_team_player_count)
			{
				smallest_team_index = team_index;
				smallest_team_player_count = team_player_counts[team_index];
			}
		}
	}

	if (used_team_count > 1)
	{
		match_assert(THIS_FILE, 8961, smallest_team_index!=NONE);
		result = smallest_team_index;
	}
	else
	{
		for (short team_index = 0; team_index < k_multiplayer_team_count; team_index++)
		{
			if (team_player_counts[team_index] == 0 && TEST_BIT(available_team_mask, team_index))
			{
				result = team_index;
				break;
			}
		}
	}

	return result;
}

bool c_network_session::all_players_are_present(c_network_session const *other_session)
{
	bool all_are_present = false;

	if (established() && other_session->established())
	{
		long local_peer_index;
		s_network_session_membership const *other_membership = other_session->get_session_membership(&local_peer_index, NULL);

		all_are_present = true;
		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(other_membership->player_valid_flags, player_index))
			{
				if (!player_is_member(&other_membership->players[player_index].player_identifier))
				{
					all_are_present = false;
					break;
				}
			}
		}
	}

	return all_are_present;
}

long c_network_session::get_player_from_identifier(
	s_player_identifier const *player_identifier) const
{
	long result = NONE;

	match_assert(THIS_FILE, 9017, player_identifier);

	if (!disconnected() && m_session_membership.update_number != NONE)
	{
		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(m_session_membership.player_valid_flags, player_index) &&
				csmemcmp(player_identifier, &m_session_membership.players[player_index].player_identifier, sizeof(*player_identifier)) == 0)
			{
				result = player_index;
				break;
			}
		}
	}

	return result;
}

void c_network_session::disconnect_local_peer(long peer_index)
{
	s_local_session_peer *local_peer = get_local_peer(peer_index);

	bool mode_transition_complete = false;
	if (established() && is_host() && local_peer->is_remote_peer && local_peer->mode_transition_pending)
	{
		long other_peer_index;
		bool other_peer_pending = false;

		match_assert(THIS_FILE, 9092, m_local_pending_mode_transition);

		for (other_peer_index = 0; other_peer_index < k_network_maximum_machines_per_session; other_peer_index++)
		{
			s_local_session_peer const *other_peer = &m_local_peer_state[other_peer_index];
			if (other_peer_index != peer_index && other_peer->peer_valid &&
				other_peer->is_remote_peer && other_peer->mode_transition_pending)
			{
				other_peer_pending = true;
				break;
			}
		}

		if (!other_peer_pending)
		{
			mode_transition_complete = true;
		}
	}

	if (local_peer->observer_channel_index != NONE)
	{
		m_observer->observer_channel_release(observer_owner(), local_peer->observer_channel_index);
		local_peer->observer_channel_index = NONE;
	}

	csmemset(local_peer, 0, sizeof(*local_peer));
	local_peer->observer_channel_index = NONE;
}

bool c_network_session::session_key_create(long secure_key_platform, long session_class)
{
	s_transport_secure_identifier secure_identifier;
	s_transport_secure_key secure_key;
	bool use_live = (session_class == _network_session_class_xbox_live);
	bool success = false;

	session_key_discard();

	if (transport_secure_key_create(m_managed_session_index, secure_key_platform, use_live))
	{
		if (transport_secure_key_get(m_managed_session_index, &secure_identifier, &secure_key))
		{
			session_key_store(secure_key_platform, &secure_identifier, &secure_key);
			success = true;
		}
	}

	return success;
}

bool c_network_session::session_key_register(
	long secure_key_platform,
	long session_class,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key)
{
	bool use_live = network_session_class_is_online(session_class);
	bool success = false;

	session_key_discard();

	if (transport_secure_key_register(m_managed_session_index, secure_key_platform, use_live, false, false, session_id, session_key))
	{
		session_key_store(secure_key_platform, session_id, session_key);
		success = true;
	}

	return success;
}

void c_network_session::session_key_store(
	long secure_key_platform,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key)
{
	match_assert(THIS_FILE, 9185, !m_secure_key_active);

	m_secure_key_active = true;
	m_session_id = *session_id;
	m_session_key = *session_key;
	m_secure_key_platform = secure_key_platform;

	m_observer->set_owner_secure_key(
		observer_owner(),
		m_managed_session_index,
		m_secure_key_platform,
		&m_session_id,
		&m_session_key);
	transport_qos_listener_initiate(&m_session_id);

	match_assert(THIS_FILE, 8736, m_session_type>=0 && m_session_type<k_network_session_type_count);
	main_status(
		k_network_session_status_strings[m_session_type],
		"%02X %02X %02X %02X %02X %02X %02X %02X",
		m_session_id.data[0],
		m_session_id.data[1],
		m_session_id.data[2],
		m_session_id.data[3],
		m_session_id.data[4],
		m_session_id.data[5],
		m_session_id.data[6],
		m_session_id.data[7]);
}

void c_network_session::session_key_discard()
{
	if (m_secure_key_active)
	{
		match_assert(THIS_FILE, 8754, m_session_type>=0 && m_session_type<k_network_session_type_count);
		main_status(k_network_session_status_strings[m_session_type], NULL);

		transport_qos_listener_terminate(&m_session_id);
		transport_secure_key_discard(m_managed_session_index);
		m_observer->set_owner_secure_key(observer_owner(), NONE, NONE, NULL, NULL);

		csmemset(&m_session_id, 0, sizeof(m_session_id));
		csmemset(&m_session_key, 0, sizeof(m_session_key));
		m_secure_key_platform = NONE;
		m_secure_key_active = false;
	}
}

void c_network_session::session_membership_remove_peer_internal(long peer_index)
{
	long peers_to_move = m_session_membership.peer_count - 1 - peer_index;

	{
		char name[256];
		wchar_string_to_ascii_string(m_session_membership.peers[peer_index].properties.peer_name, name, sizeof(name));
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:membership: [%s] removing peer [#%d] name [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			peer_index,
			name));
	}

	match_assert(THIS_FILE, 9371, m_session_membership.peer_count>1);
	match_assert(THIS_FILE, 9372, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 9373, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 9374, peer_index!=m_session_host_peer_index);
	match_assert(THIS_FILE, 8894, !established() || !is_host() || !membership_is_locked());

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		long player_index = m_session_membership.peers[peer_index].user_player_indices[user_index];
		if (player_index != NONE)
		{
			session_membership_remove_player_authoritative(player_index);
			match_assert(THIS_FILE, 9388, !TEST_BIT(m_session_membership.player_valid_flags, player_index));
		}
	}
	match_assert(THIS_FILE, 9393, m_session_membership.peers[peer_index].player_count==0);

	for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
	{
		if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
		{
			s_network_session_player *player = &m_session_membership.players[player_index];
			match_assert(THIS_FILE, 9406, player->peer_index>=0 && player->peer_index<m_session_membership.peer_count);
			match_assert(THIS_FILE, 9407, player->peer_index!=peer_index);
			if (player->peer_index > peer_index)
			{
				player->peer_index--;
			}
		}
	}

	if (m_session_membership.leader_peer_index == peer_index)
	{
		m_session_membership.leader_peer_index = 0;
	}

	if (m_session_membership.virtual_couch_host_peer_index == peer_index)
	{
		m_session_membership.virtual_couch_host_peer_index = m_session_host_peer_index;
		m_virtual_couch.exists = false;
		csmemset(&m_virtual_couch.xsession_info, 0, sizeof(m_virtual_couch.xsession_info));
		m_virtual_couch.xuid_count = 0;
		csmemset(m_virtual_couch.xuids, 0, sizeof(m_virtual_couch.xuids));
		m_virtual_couch.update_number++;
	}

	disconnect_local_peer(peer_index);

	if (peers_to_move > 0)
	{
		memmove_guarded(
			&m_session_membership.peers[peer_index],
			&m_session_membership.peers[peer_index + 1],
			peers_to_move * sizeof(s_network_session_peer),
			m_session_membership.peers,
			sizeof(m_session_membership.peers));
		memmove_guarded(
			&m_local_peer_state[peer_index],
			&m_local_peer_state[peer_index + 1],
			peers_to_move * sizeof(s_local_session_peer),
			m_local_peer_state,
			sizeof(m_local_peer_state));

		if (m_session_host_peer_index > peer_index)
		{
			m_session_host_peer_index--;
		}
		if (m_local_peer_index > peer_index)
		{
			m_local_peer_index--;
		}
		if (m_session_membership.leader_peer_index > peer_index)
		{
			m_session_membership.leader_peer_index--;
		}
		if (m_session_membership.virtual_couch_host_peer_index > peer_index)
		{
			m_session_membership.virtual_couch_host_peer_index--;
		}
	}

	csmemset(&m_session_membership.peers[m_session_membership.peer_count - 1], 0, sizeof(s_network_session_peer));
	csmemset(&m_local_peer_state[m_session_membership.peer_count - 1], 0, sizeof(s_local_session_peer));

	m_session_membership.peer_count--;
	m_session_membership.update_number++;
	m_local_session_membership_update_number++;
	session_mode_transition_handle_removed_peers();
	verify_membership();
	verify_local_state();
}

void c_network_session::session_membership_add_player_authoritative(
	long player_index,
	long peer_index,
	long user_index,
	s_player_identifier const *player_identifier,
	word player_flags)
{
	match_assert(THIS_FILE, 9593, established() && is_host());
	session_membership_add_player_internal(player_index, peer_index, user_index, player_identifier, player_flags);
	m_session_membership.update_number++;
	m_local_session_membership_update_number++;
}

void c_network_session::session_membership_add_player_internal(
	long player_index,
	long peer_index,
	long user_index,
	s_player_identifier const *player_identifier,
	word player_flags)
{
	match_assert(THIS_FILE, 9615, established() || peer_joining());
	match_assert(THIS_FILE, 9616, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 9617, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 9618, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 9619, player_identifier);
	match_assert(THIS_FILE, 9622, !TEST_BIT(m_session_membership.player_valid_flags, player_index));
	match_assert(THIS_FILE, 9623, get_player_from_identifier(player_identifier)==NONE);

	s_network_session_player *player = &m_session_membership.players[player_index];
	player->player_identifier = *player_identifier;
	player->peer_index = peer_index;
	player->peer_user_index = user_index;
	player->player_flags = player_flags;
	player->controller_index = k_no_controller;
	csmemset(&player->desired_player_data, 0, sizeof(player->desired_player_data));
	csmemset(&player->current_player_data, 0, sizeof(player->current_player_data));

	m_session_membership.peers[peer_index].user_player_indices[user_index] = player_index;
	m_session_membership.peers[peer_index].player_count++;

	match_assert(THIS_FILE, 9646, m_session_membership.peers[peer_index].player_count<=k_number_of_users);

	SET_BIT(m_session_membership.player_valid_flags, player_index, true);
	m_session_membership.player_count++;

	if (is_host())
	{
		s_network_session_player_reservation *player_reservation = NULL;
		bool reservation_found = find_reservation(&player->player_identifier, &player_reservation);
		if (reservation_found)
		{
			match_assert(THIS_FILE, 9660, player_reservation!=NULL);
			match_assert(THIS_FILE, 9661, !player_reservation->reservation_filled);
			player_reservation->reservation_filled = true;
		}
	}
}

void c_network_session::session_membership_remove_player_authoritative(long player_index)
{
	match_assert(THIS_FILE, 9673, established() && is_host());
	session_membership_remove_player_internal(player_index);
	m_session_membership.update_number++;
	m_local_session_membership_update_number++;
}

void c_network_session::session_membership_remove_player_internal(long player_index)
{
	s_network_session_player *player = get_player(player_index);

	match_assert(THIS_FILE, 9691, established() || peer_joining());

	if (is_host())
	{
		s_network_session_player_reservation *player_reservation = NULL;
		bool reservation_found = find_reservation(&player->player_identifier, &player_reservation);
		if (reservation_found)
		{
			match_assert(THIS_FILE, 9701, player_reservation!=NULL);
			match_assert(THIS_FILE, 9702, player_reservation->reservation_filled);
			player_reservation->reservation_filled = false;
		}
	}

	match_assert(THIS_FILE, 9708, player->peer_index>=0 && player->peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 9709, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
	match_assert(THIS_FILE, 9710, m_session_membership.peers[player->peer_index].user_player_indices[player->peer_user_index]==player_index);
	match_assert(THIS_FILE, 9711, m_session_membership.peers[player->peer_index].player_count>0);

	m_session_membership.peers[player->peer_index].user_player_indices[player->peer_user_index] = NONE;
	m_session_membership.peers[player->peer_index].player_count--;

	match_assert(THIS_FILE, 9716, m_session_membership.player_count>0);

	SET_BIT(m_session_membership.player_valid_flags, player_index, false);
	m_session_membership.player_count--;
}

/* The members of s_game_variant from game_engine_flags up to game_engine_variant: they are copied as one block, so they are a structure of their own in the original. */
struct s_game_variant_settings
{
	byte data[offsetof(s_game_variant, game_engine_variant) - offsetof(s_game_variant, game_engine_flags)];
};

/* the original copies the parts of a variant one by one here, and the flags twice */

#ifdef DEBUG
void c_network_session::verify_membership() const
{
	if ((established() || peer_joining()) && m_session_membership.update_number != NONE)
	{
		long peer_index;
		long player_index;
		long player_count = 0;

		match_assert(THIS_FILE, 10521, m_session_membership.update_number>=0);
		match_assert(THIS_FILE, 10522, m_session_membership.peer_count>0 && m_session_membership.peer_count<=k_network_maximum_machines_per_session);
		match_assert(THIS_FILE, 10523, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 10524, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 10525, m_session_membership.leader_peer_index>=0 && m_session_membership.leader_peer_index<m_session_membership.peer_count);

		for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_network_session_peer const *peer = get_peer(peer_index);
			long peer_player_count = 0;
			long user_index;

			{
				s_transport_unique_identifier test_unique_identifier;
				transport_secure_address_extract_identifier(&peer->secure_address, &test_unique_identifier);
				match_assert(THIS_FILE, 10540, get_peer_from_unique_identifier(&test_unique_identifier)==peer_index);
			}

			match_assert(THIS_FILE, 10545, peer->player_count>=0 && peer->player_count<=k_number_of_users);

			for (user_index = 0; user_index < k_number_of_users; user_index++)
			{
				if (peer->user_player_indices[user_index] != NONE)
				{
					s_network_session_player const *player = get_player(peer->user_player_indices[user_index]);
					match_assert(THIS_FILE, 10552, player->peer_index==peer_index);
					match_assert(THIS_FILE, 10553, player->peer_user_index==user_index);
					peer_player_count++;
				}
			}
			match_assert(THIS_FILE, 10558, peer_player_count==peer->player_count);
		}

		for (player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
			{
				s_network_session_player const *player = get_player(player_index);
				match_assert(THIS_FILE, 10568, get_player_from_identifier(&player->player_identifier)==player_index);
				s_network_session_peer const *peer = get_peer(player->peer_index);
				match_assert(THIS_FILE, 10574, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
				match_assert(THIS_FILE, 10575, peer->user_player_indices[player->peer_user_index]==player_index);
				match_assert(THIS_FILE, 10576, peer->player_count>0);
				if (player->controller_index != k_no_controller)
				{
					match_assert(THIS_FILE, 10582, player->controller_index>=0 && player->controller_index<k_number_of_controllers);
				}
				player_count++;
			}
		}
		match_assert(THIS_FILE, 10589, player_count==m_session_membership.player_count);
	}
}

#endif

#ifdef DEBUG
void c_network_session::verify_local_state() const
{
	if (established() || peer_joining())
	{
		long observer_channel_index = NONE;
		dword peer_tracked_by_observer_flags = 0;

		while ((observer_channel_index = m_observer->observer_channel_iterate(observer_owner(), observer_channel_index)) != NONE)
		{
			bool found = false;
			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				match_assert(THIS_FILE, 10612, m_local_peer_state[peer_index].peer_valid);
				if (m_local_peer_state[peer_index].observer_channel_index == observer_channel_index)
				{
					match_assert(THIS_FILE, 10615, !found);
					match_assert(THIS_FILE, 10616, !TEST_BIT(peer_tracked_by_observer_flags, peer_index));
					SET_BIT(peer_tracked_by_observer_flags, peer_index, true);
					found = true;
				}
			}
			match_assert(THIS_FILE, 10623, found);
		}

		{
			long peer_index;
			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				match_assert(THIS_FILE, 10633, m_local_peer_state[peer_index].peer_valid);
				if (m_local_peer_state[peer_index].is_remote_peer)
				{
					match_assert(THIS_FILE, 10636, m_local_peer_state[peer_index].observer_channel_index!=NONE);
					match_assert(THIS_FILE, 10637, TEST_BIT(peer_tracked_by_observer_flags, peer_index));
				}
			}
			for (peer_index = m_session_membership.peer_count; peer_index < k_network_maximum_machines_per_session; peer_index++)
			{
				match_assert(THIS_FILE, 10643, !m_local_peer_state[peer_index].peer_valid);
			}
		}

		{
			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				s_local_session_peer const *local_peer = get_local_peer(peer_index);
				if (local_peer->is_remote_peer)
				{
					if (m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index))
					{
						match_assert(THIS_FILE, 10662, local_peer->membership_update_number==NONE || local_peer->membership_update_number<=m_session_transmitted_membership.update_number);
						match_assert(THIS_FILE, 10665, local_peer->parameters_update_number==NONE || local_peer->parameters_update_number<=m_session_transmitted_parameters.update_number);
						match_assert(THIS_FILE, 10668, local_peer->virtual_couch_update_number==NONE || local_peer->virtual_couch_update_number<=m_transmitted_virtual_couch.update_number);
						match_assert(THIS_FILE, 10671, local_peer->vote_state_update_number==NONE || local_peer->vote_state_update_number<=m_transmitted_vote_state.update_number);
					}
					else
					{
						match_assert(THIS_FILE, 10675, local_peer->membership_update_number==NONE);
						match_assert(THIS_FILE, 10676, local_peer->parameters_update_number==NONE);
						match_assert(THIS_FILE, 10677, local_peer->virtual_couch_update_number==NONE);
						match_assert(THIS_FILE, 10678, local_peer->vote_state_update_number==NONE);
					}
				}
			}
		}

		{
			bool peer_transition_pending = false;
			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				s_local_session_peer const *local_peer = get_local_peer(peer_index);
				if (local_peer->is_remote_peer && local_peer->mode_transition_pending)
				{
					peer_transition_pending = true;
				}
			}

			match_assert(THIS_FILE, 10702, m_local_pending_mode_transition==peer_transition_pending);
		}
	}
}
#endif

void c_network_session::reset_local_host_state(bool clear_parameters)
{
	csmemset(&m_session_transmitted_membership, 0, sizeof(m_session_transmitted_membership));
	m_session_transmitted_membership.update_number = NONE;
	csmemset(&m_session_transmitted_parameters, 0, sizeof(m_session_transmitted_parameters));
	m_session_transmitted_parameters.update_number = NONE;
	csmemset(m_player_reservations, 0, sizeof(m_player_reservations));
	m_local_pending_mode_transition = false;
	m_session_host_transition_peer_index = NONE;

	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		m_local_peer_state[peer_index].mode_transition_pending = false;
		m_local_peer_state[peer_index].membership_update_number = NONE;
		m_local_peer_state[peer_index].parameters_update_number = NONE;
		m_local_peer_state[peer_index].virtual_couch_update_number = NONE;
		m_local_peer_state[peer_index].vote_state_update_number = NONE;
		m_local_peer_state[peer_index].peer_needs_reestablishment = false;
	}

	if (clear_parameters)
	{
		if (is_dedicated())
		{
			m_session_parameters.maximum_peer_count = k_network_maximum_machines_per_session;
		}
		else
		{
			m_session_parameters.maximum_peer_count = k_network_maximum_players_per_session;
		}
		m_session_parameters.maximum_player_count = k_network_maximum_players_per_session;

		if (network_globals.maximum_peer_count != 0)
		{
			m_session_parameters.maximum_peer_count = PIN(network_globals.maximum_peer_count, 1, k_network_maximum_machines_per_session);
		}

		if (network_globals.maximum_player_count != 0)
		{
			m_session_parameters.maximum_player_count = PIN(network_globals.maximum_player_count, 1, k_network_maximum_players_per_session);
		}

		m_session_parameters.update_number++;
	}
}

#pragma push_macro("memcpy")
#undef memcpy
#pragma push_macro("memset")
#undef memset
void c_network_session::change_local_state_internal(
	long new_state,
	long state_data_size,
	void const *state_data)
{
	match_assert(THIS_FILE, 10816, new_state>=0 && new_state<k_network_session_state_count);
	match_assert(THIS_FILE, 10817, state_data_size<=sizeof(m_local_state_data));

	memset(&m_local_state_data, 0, sizeof(m_local_state_data));
	if (state_data != NULL)
	{
		memcpy(&m_local_state_data, state_data, state_data_size);
	}
	m_local_state = new_state;
}
#pragma pop_macro("memset")
#pragma pop_macro("memcpy")

void c_network_session::change_local_state_peer_join_abort()
{
	match_assert(THIS_FILE, 10889, m_local_state==_network_session_state_peer_joining);

	s_local_state_data_peer_join_abort state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.join_remote_address = m_local_state_data.peer_joining.join_remote_address;
	state_data.join_usable_address = m_local_state_data.peer_joining.join_usable_address;
	state_data.joining_local_address = m_local_state_data.peer_joining.join_request.joining_machine_address;
	state_data.join_nonce = m_local_state_data.peer_joining.join_request.join_nonce;
	state_data.join_initiated_timestamp = m_local_state_data.peer_joining.join_initiated_timestamp;
	state_data.join_abort_initiated_timestamp = network_time_get();

	reset_connection_state();
	csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
	m_session_parameters.update_number = NONE;
	csmemset(&m_session_membership, 0, sizeof(m_session_membership));
	m_session_membership.update_number = NONE;
	m_session_host_peer_index = NONE;

	for (long peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
	{
		if (m_local_peer_state[peer_index].peer_valid)
		{
			disconnect_local_peer(peer_index);
		}
	}

	m_local_peer_index = NONE;

	change_local_state_internal(_network_session_state_peer_join_abort, sizeof(state_data), &state_data);
	check_to_send_peer_join_abort();
}

void c_network_session::change_local_state_host_established()
{
	if (!is_host())
	{
		bool mode_transition_pending = false;

		match_assert(THIS_FILE, 10991, !waiting_for_initial_update());

		reset_local_host_state(true);
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			m_local_peer_state[peer_index].mode_transition_pending = m_local_peer_state[peer_index].is_remote_peer;
			if (m_local_peer_state[peer_index].mode_transition_pending)
			{
				mode_transition_pending = true;
			}
		}

		if (mode_transition_pending)
		{
			m_local_pending_mode_transition = true;
			m_local_pending_mode_transition_mode = m_session_parameters.session_mode;
			m_local_pending_mode_transition_timestamp = network_time_get();
		}

		m_session_host_peer_index = m_local_peer_index;
	}

	change_local_state_internal(_network_session_state_host_established, 0, NULL);
}

void c_network_session::change_local_state_peer_leaving()
{
	s_local_state_data_peer_leaving state_data;

	csmemset(&state_data, 0, sizeof(state_data));
	state_data.leave_initiated_timestamp = network_time_get();
	state_data.last_leave_attempt_timestamp = NONE;
	change_local_state_internal(_network_session_state_peer_leaving, sizeof(state_data), &state_data);
	check_to_send_peer_leave_request();
}

void c_network_session::change_local_state_host_disband()
{
	match_assert(THIS_FILE, 11026, is_host() && established());

	s_network_message_session_disband message;
	csmemset(&message, 0, sizeof(message));
	message.session_id = m_session_id;
	send_message_to_all_peers(_session_message_fastest, _network_message_session_disband, sizeof(message), &message);
	change_local_state_internal(_network_session_state_host_disband, 0, NULL);
}

void c_network_session::change_local_state_host_handoff(
	bool host_leaving,
	long new_host_peer_index,
	bool require_random_peer)
{
	match_assert(THIS_FILE, 11053, is_host() && established());

	if (m_session_membership.peer_count > 1)
	{
		s_local_state_data_host_handoff state_data;
		csmemset(&state_data, 0, sizeof(state_data));
		state_data.host_leaving = host_leaving;
		state_data.handoff_peer_index = NONE;
		state_data.handoff_selection_timestamp = network_time_get();
		state_data.handoff_random = require_random_peer;

		if (new_host_peer_index == NONE)
		{
			state_data.handoff_eligable_peer_mask = MASK(m_session_membership.peer_count);
			SET_BIT(state_data.handoff_eligable_peer_mask, m_local_peer_index, false);
		}
		else
		{
			match_assert(THIS_FILE, 11081, new_host_peer_index>=0 && new_host_peer_index<m_session_membership.peer_count);
			match_assert(THIS_FILE, 11082, new_host_peer_index!=m_local_peer_index);
			state_data.handoff_eligable_peer_mask = FLAG(new_host_peer_index);
		}

		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:protocol: [%s] host-handoff (%s/%d/%s) started, eligible peers 0x%04X",
			transport_secure_identifier_to_string(&m_session_id),
			host_leaving ? "leaving" : "remain",
			new_host_peer_index,
			require_random_peer ? "random" : "sequential",
			state_data.handoff_eligable_peer_mask));

		change_local_state_internal(_network_session_state_host_handoff, sizeof(state_data), &state_data);
	}
	else if (host_leaving)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:protocol: [%s] host-handoff (leaving), nobody else in session, leaving immediately",
			transport_secure_identifier_to_string(&m_session_id)));

		leave_session(true);
	}
}

void c_network_session::change_local_state_host_reestablish(bool handoff_upon_establishment)
{
	match_assert(THIS_FILE, 11116, !is_dedicated());

	if (m_session_membership.peer_count > 1)
	{
		bool becoming_host = !is_host();
		long original_host_peer_index = m_session_host_peer_index;

		match_assert(THIS_FILE, 11124, original_host_peer_index>=0&&original_host_peer_index<m_session_membership.peer_count);

		if (becoming_host)
		{
			match_assert(THIS_FILE, 11130, !waiting_for_initial_update());
			reset_local_host_state(true);
			m_session_host_peer_index = m_local_peer_index;
		}

		s_local_state_data_host_reestablish state_data;
		csmemset(&state_data, 0, sizeof(state_data));
		state_data.reestablish_host_leaving = false;
		state_data.reestablish_timestamp = network_time_get();
		state_data.reestablish_sent_peer_mask = FLAG(m_local_peer_index);
		state_data.reestablish_acknowledged_peer_mask = FLAG(m_local_peer_index);
		state_data.reestablish_handoff_upon_establishment = handoff_upon_establishment;
		state_data.resestablish_original_host_peer_index = original_host_peer_index;

		change_local_state_internal(_network_session_state_host_reestablish, sizeof(state_data), &state_data);

		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->is_remote_peer &&
				m_observer->observer_channel_dead(observer_owner(), local_peer->observer_channel_index))
			{
				m_observer->observer_channel_initiate_connection(observer_owner(), local_peer->observer_channel_index);
			}
		}

		check_to_send_host_reestablish();
	}
	else
	{
		change_local_state_host_established();
	}
}

void c_network_session::change_local_state_election()
{
	match_assert(THIS_FILE, 11217, established() && !is_host() && !leaving_session());
	match_assert(THIS_FILE, 11218, m_session_membership.update_number!=NONE && m_session_membership.peer_count>1);
	match_assert(THIS_FILE, 11220, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 11221, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 11222, m_local_peer_index!=m_session_host_peer_index);

	s_local_state_data_election state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.initiate_timestamp = network_time_get();
	state_data.current_decision_peer_index = election_generate_initial_decision(&state_data.current_decision);
	state_data.last_election_change_timestamp = network_time_get();
	state_data.participating_peer_mask = FLAG(m_local_peer_index);
	state_data.refusing_peer_mask = FLAG(m_session_host_peer_index);

	reset_connection_state();
	change_local_state_internal(_network_session_state_election, sizeof(state_data), &state_data);
}

e_network_session_death_reason c_network_session::death_reason() const
{
	e_network_session_death_reason result = _network_session_death_reason_none;

	if (m_local_state == _network_session_state_dead)
	{
		result = m_local_state_data.dead.death_reason;
	}

	return result;
}

void c_network_session::idle_peer_established()
{
	match_assert(THIS_FILE, 11250, m_local_state==_network_session_state_peer_established);
}

void c_network_session::idle_host_disband()
{
	match_assert(THIS_FILE, 11396, m_local_state==_network_session_state_host_disband);
	disconnect();
}

void c_network_session::handoff_remove_peer_from_consideration(long peer_index)
{
	s_local_state_data_host_handoff *state_data = &m_local_state_data.host_handoff;

	match_assert(THIS_FILE, 11431, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 11432, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 11434, m_local_state==_network_session_state_host_handoff);

	NETWORK_EVENT(_network_event_level_message, (
		"networking:session:handoff: [%s] removing peer [%s] from consideration",
		transport_secure_identifier_to_string(&m_session_id),
		get_peer_description(peer_index)));

	SET_BIT(state_data->handoff_eligable_peer_mask, peer_index, false);

	if (state_data->handoff_peer_index == peer_index)
	{
		match_assert(THIS_FILE, 11446, state_data->handoff_initiated);
		state_data->handoff_transition_sent = false;
		state_data->handoff_initiated = false;
		state_data->handoff_peer_index = NONE;
		state_data->handoff_selection_timestamp = network_time_get();
	}
}

void c_network_session::reestablish_remove_peer_from_reestablishment(long peer_index)
{
	s_local_state_data_host_reestablish *state_data = &m_local_state_data.host_reestablish;

	match_assert(THIS_FILE, 11894, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 11895, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 11897, m_local_state==_network_session_state_host_reestablish);

	if (!TEST_BIT(state_data->reestablish_leaving_peer_mask, peer_index))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:reestablish: [%s] removing peer [%s] from reestablish set",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		SET_BIT(state_data->reestablish_leaving_peer_mask, peer_index, true);
	}
}

void c_network_session::idle_observer_state()
{
	if (!disconnected())
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->is_remote_peer)
			{
				match_assert(THIS_FILE, 12208, local_peer->observer_channel_index!=NONE);

				bool attempt_connection;
				if (is_host())
				{
					attempt_connection = true;
				}
				else if (leaving_session())
				{
					attempt_connection = false;
				}
				else if (m_session_membership.update_number == NONE)
				{
					attempt_connection = false;
				}
				else if (!established() && !peer_joining())
				{
					attempt_connection = true;
				}
				else
				{
					s_network_session_peer const *peer = &m_session_membership.peers[peer_index];
					attempt_connection = peer->peer_in_session;
				}

				if (attempt_connection && !m_observer->observer_channel_dead(observer_owner(), local_peer->observer_channel_index))
				{
					m_observer->observer_channel_initiate_connection(observer_owner(), local_peer->observer_channel_index);
				}
			}
		}
	}
}

void c_network_session::check_to_send_peer_join_abort()
{
	match_assert(THIS_FILE, 12295, m_local_state==_network_session_state_peer_join_abort);

	if (network_time_since(m_local_state_data.peer_join_abort.last_join_abort_timestamp) > g_network_configuration.session.join_abort_interval_msec)
	{
		match_assert(THIS_FILE, 12301, transport_address_valid(&m_local_state_data.peer_join_abort.join_usable_address));

		s_network_message_join_abort message;
		csmemset(&message, 0, sizeof(message));
		message.session_id = m_session_id;
		message.join_nonce = m_local_state_data.peer_join_abort.join_nonce;
		m_message_gateway->send_message_directed(
			&m_local_state_data.peer_join_abort.join_usable_address,
			_network_message_join_abort,
			sizeof(message),
			&message);
		m_local_state_data.peer_join_abort.last_join_abort_timestamp = network_time_get();

		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:join: [%s] sent join abort",
			transport_secure_identifier_to_string(&m_session_id)));
	}
}

void c_network_session::check_to_send_peer_leave_request()
{
	match_assert(THIS_FILE, 12323, m_local_state==_network_session_state_peer_leaving);

	if (m_local_state_data.peer_leaving.last_leave_attempt_timestamp == NONE ||
		network_time_since(m_local_state_data.peer_leaving.last_leave_attempt_timestamp) > g_network_configuration.session.leave_request_interval_msec)
	{
		s_network_message_leave_session message;
		csmemset(&message, 0, sizeof(message));
		message.session_id = m_session_id;
		send_message_to_peer(_session_message_fastest, m_session_host_peer_index, _network_message_leave_session, sizeof(message), &message);

		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:leave: [%s] sent leave request",
			transport_secure_identifier_to_string(&m_session_id)));

		m_local_state_data.peer_leaving.last_leave_attempt_timestamp = network_time_get();
	}
}

void c_network_session::check_to_send_host_reestablish()
{
	s_local_state_data_host_reestablish *state_data = &m_local_state_data.host_reestablish;
	bool ok_to_send_to_original_host = false;
	long peer_index;

	match_assert(THIS_FILE, 12353, m_local_state==_network_session_state_host_reestablish);
	match_assert(THIS_FILE, 12355, state_data->resestablish_original_host_peer_index>=0&&state_data->resestablish_original_host_peer_index<m_session_membership.peer_count);

	if ((state_data->reestablish_acknowledged_peer_mask | state_data->reestablish_leaving_peer_mask | FLAG(state_data->resestablish_original_host_peer_index)) == MASK(m_session_membership.peer_count) ||
		network_time_since(state_data->reestablish_timestamp) >= g_network_configuration.session.host_reestablish_timeout_msec)
	{
		ok_to_send_to_original_host = true;
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		if ((peer_index != state_data->resestablish_original_host_peer_index || ok_to_send_to_original_host) &&
			!TEST_BIT(state_data->reestablish_sent_peer_mask, peer_index))
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->is_remote_peer &&
				m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:session:mode: [%s] sending host-reestablish to [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));

				s_network_message_host_reestablish message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				send_message_to_peer(_session_message_reliable, peer_index, _network_message_host_reestablish, sizeof(message), &message);
				SET_BIT(state_data->reestablish_sent_peer_mask, peer_index, true);
			}
		}
	}
}

void c_network_session::handle_disconnection()
{
	NETWORK_EVENT(_network_event_level_message, ("lifecycle: HOST-DISCONNECTED %s", get_type_string(m_session_type)));

	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:protocol: [%s] disconnected from session host",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	if (leaving_session())
	{
		disconnect();
	}
	else if (is_dedicated())
	{
		disconnect();
	}
	else if (established() && !is_host() && m_session_membership.update_number != NONE && m_session_membership.peer_count > 1)
	{
		s_local_session_peer *local_host_peer = get_local_peer(m_session_host_peer_index);
		match_assert(THIS_FILE, 12969, local_host_peer->is_remote_peer);
		match_assert(THIS_FILE, 12970, m_session_host_peer_index!=m_local_peer_index);

		m_observer->observer_channel_reset(observer_owner(), local_host_peer->observer_channel_index);

		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:election: [%s] initiating host election (membership [#%d] peer [%s] of %d)",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_membership.update_number,
			get_peer_description(m_local_peer_index),
			m_session_membership.peer_count));

		change_local_state_election();
	}
	else
	{
		disconnect();
	}
}

#pragma push_macro("memset")
#undef memset
long c_network_session::election_generate_initial_decision(
	s_network_election_decision *decision) const
{
	match_assert(THIS_FILE, 13014, decision);
	match_assert(THIS_FILE, 13016, m_session_membership.update_number!=NONE && m_session_membership.peer_count>1);
	match_assert(THIS_FILE, 13017, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 13018, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 13019, m_local_peer_index!=m_session_host_peer_index);

	memset(decision, 0, sizeof(*decision));
	decision->previous_host_address = m_session_membership.peers[m_session_host_peer_index].secure_address;
	decision->host_address = m_session_membership.peers[m_local_peer_index].secure_address;
	decision->host_update_number = m_session_membership.update_number;
	decision->host_peer = m_local_peer_index;
	decision->host_upstream_bandwidth = m_session_membership.peers[m_local_peer_index].properties.estimated_upstream_bandwidth_bps;
	transport_secure_address_extract_identifier(&m_session_membership.peers[m_local_peer_index].secure_address, &decision->peer_identifiers[0]);
	decision->peer_count = 1;
	decision->connected_peer_mask = 1;
	decision->agreeing_peer_mask = 1;

	return m_local_peer_index;
}
#pragma pop_macro("memset")

void c_network_session::reset_connection_state()
{
	m_local_connection_identifier++;
	csmemset(m_local_user_player_add, 0, sizeof(m_local_user_player_add));
	m_local_last_time_synchronize_success_timestamp = NONE;
	m_local_last_time_synchronize_sent_timestamp = NONE;
}

void c_network_session::send_message_to_peer(
	long transmission_type,
	long peer_index,
	long message_type,
	long message_size,
	void const *message_data) const
{
	s_local_session_peer const *local_peer = get_local_peer(peer_index);

	if (local_peer->is_remote_peer)
	{
		match_assert(THIS_FILE, 13142, local_peer->observer_channel_index!=NONE);

		if (transmission_type == _session_message_reliable || (transmission_type == _session_message_fastest && m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index)))
		{
			m_observer->observer_channel_send_message(
				observer_owner(),
				local_peer->observer_channel_index,
				false,
				message_type,
				message_size,
				message_data);
		}

		if (transmission_type == _session_message_out_of_band || transmission_type == _session_message_fastest)
		{
			m_observer->observer_channel_send_message(
				observer_owner(),
				local_peer->observer_channel_index,
				true,
				message_type,
				message_size,
				message_data);
		}
	}
}

void c_network_session::send_message_to_all_peers(
	long transmission_type,
	long message_type,
	long message_size,
	void const *message_data) const
{
	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		send_message_to_peer(transmission_type, peer_index, message_type, message_size, message_data);
	}
}

void c_network_session::send_text_chat_message(
	s_network_message_text_chat const *message,
	long peer_index) const
{
	if (peer_index != get_local_peer_index())
	{
		send_message_to_peer(_session_message_reliable, peer_index, _network_message_text_chat, sizeof(*message), message);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:session:text chat: tried to send message to self!"));
	}
}

bool c_network_session::encode_text_chat(
	s_network_text_chat_message const *message,
	s_network_message_text_chat *encoded_message) const
{
	match_assert(THIS_FILE, 13326, message);
	match_assert(THIS_FILE, 13327, encoded_message);

	encoded_message->header.session_id = m_session_id;
	encoded_message->header.routed_players = 0;
	encoded_message->payload.metadata = message->metadata;

	if (message->source == k_text_chat_source_dedicated_server)
	{
		match_assert(THIS_FILE, 13341, is_dedicated() && is_host());
		encoded_message->payload.source_is_server = true;
	}
	else
	{
		encoded_message->payload.source_player = get_player(message->source)->player_identifier;
	}

	encoded_message->payload.destination_player_count = 0;
	if (message->metadata != _text_chat_metadata_broadcast && message->metadata != _text_chat_metadata_vote_proposal)
	{
		for (dword player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(message->destinations, player_index))
			{
				encoded_message->payload.destination_players[encoded_message->payload.destination_player_count] = get_player(player_index)->player_identifier;
				encoded_message->payload.destination_player_count++;
			}
		}
	}

	csmemcpy(encoded_message->payload.text, message->text, sizeof(message->text));

	return message->metadata == _text_chat_metadata_broadcast ||
		message->metadata == _text_chat_metadata_vote_proposal ||
		encoded_message->payload.destination_player_count > 0;
}

void c_network_session::send_text_chat_to_peer(
	long peer_index,
	s_network_text_chat_message const *message,
	bool allow_muted,
	bool direct)
{
	long destination_peer_index = peer_index;
	long player_index = get_only_player_of_peer(peer_index);
	s_network_message_text_chat encoded_message = { 0 };

	if (!encode_text_chat(message, &encoded_message))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:session:text chat: failed to encode outgoing message"));
	}
	else if (!allow_muted && player_index != NONE && player_is_muted(player_index))
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:session:text chat: dropped outgoing message to muted player"));
	}
	else
	{
		if (!direct && peer_index != m_session_host_peer_index)
		{
			s_network_session_peer const *local_peer = ((c_network_session const *)this)->get_peer(m_local_peer_index);
			if (!TEST_BIT(local_peer->properties.connectivity.connectivity_mask, peer_index))
			{
				match_assert(THIS_FILE, 13484, player_index!=NONE);

				/* the host passes the message on */
				s_network_session_player const *player = ((c_network_session const *)this)->get_player(player_index);
				if (encoded_message.payload.destination_player_count == 0)
				{
					match_assert(THIS_FILE, 13492, encoded_message.payload.metadata==_text_chat_metadata_broadcast);
					encoded_message.payload.destination_players[0] = player->player_identifier;
					SET_BIT(encoded_message.header.routed_players, 0, true);
					encoded_message.payload.destination_player_count = 1;
				}
				else
				{
					for (dword destination_index = 0; destination_index < encoded_message.payload.destination_player_count; destination_index++)
					{
						if (csmemcmp(&player->player_identifier, &encoded_message.payload.destination_players[destination_index], sizeof(player->player_identifier)) == 0)
						{
							SET_BIT(encoded_message.header.routed_players, destination_index, true);
						}
					}
				}

				destination_peer_index = m_session_host_peer_index;
			}
		}

		send_text_chat_message(&encoded_message, destination_peer_index);
	}
}

void c_network_session::send_text_chat_to_server(
	s_network_text_chat_message *message)
{
	message->destinations = 0;
	send_text_chat_to_peer(m_session_host_peer_index, message, true, true);
}

s_ballot_match_names const *c_network_session::get_pending_custom_match() const
{
	return m_text_chat_manager != NULL ? m_text_chat_manager->get_pending_custom_match() : NULL;
}

bool c_network_session::get_passed_ballot(
	e_ballot_type *ballot_type,
	long *boot_player_index,
	s_ballot_custom_match const **custom_match) const
{
	return m_text_chat_manager != NULL ? m_text_chat_manager->get_passed_ballot(ballot_type, boot_player_index, custom_match) : false;
}

bool c_network_session::send_text_chat(
	s_network_text_chat_message *message) const
{
	match_assert(THIS_FILE, 13578, (message->source >= k_text_chat_source_dedicated_server) && (message->source < k_network_maximum_players_per_session));
	match_assert(THIS_FILE, 13580, (message->destinations >= 0) && (message->destinations <= ((1 << (k_network_maximum_players_per_session + 1)) - 1)));

	return m_text_chat_manager->put_text_chat_in_outbox(message);
}

long c_network_session::get_player_space_available() const
{
	long space_in_use = get_player_space_reserved() + m_session_membership.player_count;
	long space_available = 0;

	if (space_in_use > m_session_parameters.maximum_player_count)
	{
		match_assert(THIS_FILE, 13636, is_dedicated());
	}
	else
	{
		space_available = m_session_parameters.maximum_player_count - space_in_use;
	}

	match_assert(THIS_FILE, 13643, is_host());
	match_assert(THIS_FILE, 13644, space_available>=0);
	match_assert(THIS_FILE, 13645, is_dedicated() || m_session_membership.player_count <= m_session_parameters.maximum_player_count);
	match_assert(THIS_FILE, 13646, m_session_parameters.maximum_player_count <= k_network_maximum_players_per_session);

	return space_available;
}

s_network_session_player_reservation const *c_network_session::iterate_player_reservations(
	s_network_session_player_reservation const *previous_reservation) const
{
	s_network_session_player_reservation const *reservation = m_player_reservations;
	s_network_session_player_reservation const *reservation_end = reservation + NUMBEROF(m_player_reservations);

	if (previous_reservation != NULL)
	{
		reservation = previous_reservation + 1;
	}

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid)
		{
			break;
		}
		reservation++;
	}

	if (reservation == reservation_end)
	{
		reservation = NULL;
	}

	return reservation;
}

__declspec(noinline) long c_network_session::get_player_space_reserved() const
{
	s_network_session_player_reservation const *reservation = m_player_reservations;
	s_network_session_player_reservation const *reservation_end = reservation + NUMBEROF(m_player_reservations);
	long space_reserved = 0;

	match_assert(THIS_FILE, 13685, is_host());

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid && !reservation->reservation_filled)
		{
			space_reserved++;
		}

		reservation++;
	}

	match_assert(THIS_FILE, 13699, space_reserved <= k_network_maximum_players_per_session);

	return space_reserved;
}

bool c_network_session::find_reservation(
	s_player_identifier const *player_id,
	s_network_session_player_reservation const **out_reservation) const
{
	s_network_session_player_reservation const *reservation = m_player_reservations;
	s_network_session_player_reservation const *reservation_end = reservation + NUMBEROF(m_player_reservations);
	bool found_reservation = false;

	match_assert(THIS_FILE, 13184, is_host());
	match_assert(THIS_FILE, 13773, player_id);

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid &&
			csmemcmp(player_id, &reservation->player_identifier, sizeof(*player_id)) == 0)
		{
			found_reservation = true;
			break;
		}

		reservation++;
	}

	if (found_reservation && out_reservation != NULL)
	{
		*out_reservation = reservation;
	}

	return found_reservation;
}

bool c_network_session::find_reservation(
	s_player_identifier const *player_id,
	s_network_session_player_reservation **out_reservation)
{
	return ((c_network_session const *)this)->find_reservation(
		player_id,
		(s_network_session_player_reservation const **)out_reservation);
}

void c_network_session::time_release()
{
	m_time_exists = false;
}

dword c_network_session::time_get() const
{
	match_assert(THIS_FILE, 13878, m_time_exists);
	return network_time_get_exact() + m_time_offset;
}

void c_network_session::register_request_handler(
	c_network_session_request_handler *request_handler)
{
	match_assert(THIS_FILE, 13884, m_request_handler==NULL);
	m_request_handler = request_handler;
}

void c_network_session::deregister_request_handler(
	c_network_session_request_handler *request_handler)
{
	match_assert(THIS_FILE, 13890, request_handler==m_request_handler);
	m_request_handler = NULL;
}

long c_network_session::can_accept_join_request(
	s_network_session_join_request const *join_request) const
{
	long refuse_reason = _network_join_refuse_reason_none;

	if (!is_host())
	{
		refuse_reason = _network_join_refuse_reason_session_not_joinable;
	}
	if (refuse_reason == _network_join_refuse_reason_none && !join_allowed_by_privacy())
	{
		refuse_reason = _network_join_refuse_reason_session_privacy;
	}
	if (refuse_reason == _network_join_refuse_reason_none && membership_is_locked())
	{
		refuse_reason = _network_join_refuse_reason_session_not_joinable;
	}
	if (refuse_reason == _network_join_refuse_reason_none && !peer_is_member(&join_request->joining_machine_address))
	{
		if (session_is_full(1, join_request->joining_player_count) ||
			!player_space_is_available(join_request->joining_player_count, join_request->create_player_reservations, join_request->joining_player_ids))
		{
			refuse_reason = _network_join_refuse_reason_session_full;
		}
	}

	return refuse_reason;
}

void c_network_session::idle()
{
	if (!disconnected() && !dead())
	{
		verify_membership();
		verify_local_state();
		match_assert(THIS_FILE, 633, m_time_exists);

		switch (m_local_state)
		{
		case _network_session_state_peer_established:
			idle_peer_established();
			break;
		case _network_session_state_peer_joining:
			idle_peer_joining();
			break;
		case _network_session_state_peer_join_abort:
			idle_peer_join_abort();
			break;
		case _network_session_state_peer_leaving:
			idle_peer_leaving();
			break;
		case _network_session_state_host_established:
			break;
		case _network_session_state_host_disband:
			idle_host_disband();
			break;
		case _network_session_state_host_handoff:
			idle_host_handoff();
			break;
		case _network_session_state_host_reestablish:
			idle_host_reestablish();
			break;
		case _network_session_state_election:
			idle_election();
			break;
		default:
			break;
		}

		if (is_host())
		{
			update_reservations();
			if (membership_is_locked())
			{
				/* the dead peers have to wait until the membership is unlocked */
			}
			else
			{
				for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
				{
					s_local_session_peer *local_peer = get_local_peer(peer_index);
					if (local_peer->is_remote_peer && m_observer->observer_channel_dead(observer_owner(), local_peer->observer_channel_index))
					{
						NETWORK_EVENT(_network_event_level_message, (
							"networking:session:protocol: [%s] peer [%s]/%s channel died, disbanding",
							transport_secure_identifier_to_string(&m_session_id),
							get_peer_description(peer_index),
							m_observer->get_name(local_peer->observer_channel_index)));

						session_membership_disband_peer(peer_index);
					}
				}

				update_virtual_couch_host();
			}
		}
		else if (established())
		{
			s_local_session_peer *local_host_peer = get_local_peer(m_session_host_peer_index);
			match_assert(THIS_FILE, 710, local_host_peer->is_remote_peer);
			match_assert(THIS_FILE, 711, m_session_host_peer_index!=m_local_peer_index);

			if (m_observer->observer_channel_dead(observer_owner(), local_host_peer->observer_channel_index))
			{
				handle_disconnection();
			}

			if (established())
			{
				check_to_send_time_synchronization();
			}
		}

		idle_observer_state();

		if (is_host())
		{
			check_to_send_membership_update();
			check_to_send_parameters_update();
			check_to_send_virtual_couch_update();
			check_to_send_vote_state_update();
		}

		verify_membership();
		verify_local_state();
	}
}

void c_network_session::session_mode_transition(long session_mode)
{
	match_assert(THIS_FILE, 799, established() && is_host());
	match_assert(THIS_FILE, 800, session_mode>_network_session_mode_none && session_mode<k_network_session_mode_count);

	if (m_session_parameters.session_mode != session_mode)
	{
		long peer_index;
		bool has_remote_peers = false;

		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:mode: [%s] initiating mode transition [#%d](%d) -> [#%d](%d)",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_parameters.session_mode_sequence_number,
			m_session_parameters.session_mode,
			m_session_parameters.session_mode_sequence_number + 1,
			session_mode));

		for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->is_remote_peer)
			{
				local_peer->mode_transition_pending = true;
				has_remote_peers = true;
			}
			else
			{
				match_assert(THIS_FILE, 824, !local_peer->mode_transition_pending);
			}
		}

		match_assert(THIS_FILE, 827, has_remote_peers == (m_session_membership.peer_count>1));

		m_local_pending_mode_transition = true;
		m_local_pending_mode_transition_mode = m_session_parameters.session_mode;
		m_local_pending_mode_transition_timestamp = network_time_get();

		m_session_parameters.session_mode = session_mode;
		m_session_parameters.session_mode_sequence_number++;
		m_session_parameters.session_mode_timestamp = network_time_get();
		m_session_parameters.update_number++;

		if (!has_remote_peers)
		{
			session_mode_transition_complete();
		}
	}
}

long c_network_session::get_next_games(
	s_network_game_description const **next_games) const
{
	*next_games = m_session_parameters.game.next_game;

	return m_session_parameters.game.next_game_count;
}

char const *c_network_session::get_mode_string() const
{
	long current_mode = session_mode();
	match_assert(THIS_FILE, 8357, current_mode>=0 && current_mode<k_network_session_mode_count);
	return k_network_session_mode_strings[current_mode];
}

void c_network_session::idle_peer_join_abort()
{
	match_assert(THIS_FILE, 11348, m_local_state==_network_session_state_peer_join_abort);

	long wait_msec = network_time_since(m_local_state_data.peer_join_abort.join_abort_initiated_timestamp);
	if (wait_msec > g_network_configuration.session.join_abort_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:join: [%s] peer join-abort timed out (%d > %d msec), disconnecting",
			transport_secure_identifier_to_string(&m_session_id),
			wait_msec,
			g_network_configuration.session.join_abort_timeout_msec));

		disconnect();
	}
	else
	{
		check_to_send_peer_join_abort();
	}
}

void c_network_session::idle_peer_leaving()
{
	match_assert(THIS_FILE, 11373, m_local_state==_network_session_state_peer_leaving);

	long wait_msec = network_time_since(m_local_state_data.peer_leaving.leave_initiated_timestamp);
	if (wait_msec > g_network_configuration.session.leave_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:handoff: [%s] peer-leave timed out (%d > %d msec), disconnecting",
			transport_secure_identifier_to_string(&m_session_id),
			wait_msec,
			g_network_configuration.session.leave_timeout_msec));

		disconnect();
	}
	else
	{
		check_to_send_peer_leave_request();
	}
}

#undef memcpy

bool c_network_session::host_parameters_set_persistent_players(game_player_options const *players)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying persistent players change",
			transport_secure_identifier_to_string(&m_session_id)));

		if (players != NULL)
		{
			size_t index = 0;
			do
			{
				memcpy(m_session_parameters.game.persistent_players[index], players[index].campaign_players, sizeof(players[index].campaign_players));
			}
			while (++index < k_network_maximum_players_per_session);

			m_session_parameters.update_number++;
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] saved players change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

long c_network_session::get_voice_repeater_peer_index() const
{
	long voice_repeater_peer_index = NONE;

	if (established())
	{
		voice_repeater_peer_index = m_session_parameters.voice_repeater_peer_index;
	}

	return voice_repeater_peer_index;
}

bool c_network_session::get_initial_participants(
	game_machine_options const **out_machines,
	game_player_options const **out_players) const
{
	game_machine_options const *machines = NULL;
	game_player_options const *players = NULL;
	bool result = false;

	if (established() && m_session_parameters.game.initial_participants_exist)
	{
		machines = &m_session_parameters.game.initial_machines;
		players = m_session_parameters.game.initial_players;
		result = true;
	}

	match_assert(THIS_FILE, 2286, out_machines);
	match_assert(THIS_FILE, 2287, out_players);

	*out_machines = machines;
	*out_players = players;

	return result;
}

short c_network_session::get_campaign_difficulty() const
{
	short campaign_difficulty = NONE;

	if (established())
	{
		campaign_difficulty = m_session_parameters.game.campaign_difficulty;
	}

	return campaign_difficulty;
}

bool c_network_session::get_remote_session_join_data(
	s_network_session_remote_session_join_data *remote_join_data)
{
	bool result = false;

	if (established() && m_session_parameters.remote_session_join_data_exists)
	{
		*remote_join_data = m_session_parameters.remote_session_join_data;
		result = true;
	}

	return result;
}

bool c_network_session::host_parameters_set_voice_repeater_index(long voice_repeater_peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 4077, IN_RANGE(voice_repeater_peer_index, 0, k_network_maximum_players_per_session-1) || (voice_repeater_peer_index == NONE));

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying voice repeater change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.voice_repeater_peer_index = voice_repeater_peer_index;
		m_session_parameters.update_number++;
	}

	return result;
}

bool c_network_session::host_parameters_set_text_chat_repeater_index(long text_chat_repeater_peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 4102, IN_RANGE(text_chat_repeater_peer_index, 0, k_network_maximum_players_per_session-1) || (text_chat_repeater_peer_index == NONE));

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying text chat repeater change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.text_chat_repeater_peer_index = text_chat_repeater_peer_index;
		m_session_parameters.update_number++;
	}

	return result;
}

bool c_network_session::handle_election_refuse(
	transport_address const *incoming_address,
	s_network_message_election_refuse const *message)
{
	bool handled_message = false;

	if (m_local_state == _network_session_state_election)
	{
		match_assert(THIS_FILE, 7595, !is_dedicated());

		long peer_index = get_peer_from_incoming_address(incoming_address);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			match_assert(THIS_FILE, 7603, peer_index>=0 && peer_index<m_session_membership.peer_count);

			if (TEST_BIT(m_local_state_data.election.participating_peer_mask, peer_index))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:session:election: [%s] election-refuse (%s) removing election participation of peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					network_message_election_refuse_get_reason_string(message->refuse_reason),
					peer_index));
				SET_BIT(m_local_state_data.election.participating_peer_mask, peer_index, false);
			}

			if (!TEST_BIT(m_local_state_data.election.refusing_peer_mask, peer_index))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:session:election: [%s] election-refuse (%s) adding election refusal of peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					network_message_election_refuse_get_reason_string(message->refuse_reason),
					peer_index));
				SET_BIT(m_local_state_data.election.refusing_peer_mask, peer_index, true);
			}

			if (election_update_decision_agreement(
				&m_local_state_data.election.current_decision,
				&m_session_membership.peers[peer_index].secure_address,
				false))
			{
				m_local_state_data.election.last_election_change_timestamp = network_time_get();
				NETWORK_EVENT(_network_event_level_message, (
					"networking:session:election: [%s] election-refuse removing agreement from peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}

			handled_message = true;
		}
	}

	return handled_message;
}

bool c_network_election_decision_manipulator::is_agreeing_peer(
	s_transport_secure_address const *secure_address) const
{
	bool peer_is_agreeing = false;
	long peer_index = find_peer(secure_address);

	if (peer_index != NONE)
	{
		peer_is_agreeing = TEST_BIT(agreeing_peer_mask, peer_index);
	}

	return peer_is_agreeing;
}

bool c_network_election_decision_manipulator::is_connected_peer(
	s_transport_secure_address const *secure_address) const
{
	bool connected = false;
	long peer_index = find_peer(secure_address);

	if (peer_index != NONE)
	{
		connected = TEST_BIT(connected_peer_mask, peer_index);
	}

	return connected;
}

long c_network_election_decision_manipulator::add_connected_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_or_add_peer(secure_address);

	if (peer_index != NONE)
	{
		SET_BIT(connected_peer_mask, peer_index, true);
	}

	return peer_index;
}

long c_network_election_decision_manipulator::add_agreeing_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_or_add_peer(secure_address);

	if (peer_index != NONE)
	{
		SET_BIT(agreeing_peer_mask, peer_index, true);
	}

	return peer_index;
}

bool c_network_session::get_game_map(wchar_t const **scenario_path) const
{
	bool result = false;
	match_assert(THIS_FILE, 2256, scenario_path);
	if (m_session_parameters.game.scenario_path[0] != L'\0')
	{
		*scenario_path = m_session_parameters.game.scenario_path;
		result = true;
	}
	return result;
}

bool c_network_session::get_map(s_halo_guid *mcc_campaign_id, s_halo_guid *mcc_map_id, wchar_t const **scenario_path) const
{
	bool result = false;

	match_assert(THIS_FILE, 2163, mcc_map_id);
	match_assert(THIS_FILE, 2164, scenario_path);

	if (established() &&
		m_session_parameters.game.next_game[0].mcc_map_id.is_valid() &&
		m_session_parameters.game.scenario_path[0] != L'\0')
	{
		*mcc_campaign_id = m_session_parameters.mcc_campaign_id;
		*mcc_map_id = m_session_parameters.game.next_game[0].mcc_map_id;
		*scenario_path = m_session_parameters.game.scenario_path;
		result = true;
	}

	return result;
}

e_campaign_id campaign_id_from_guid(s_halo_guid const &campaign);
long legacy_map_id_from_guid(s_halo_guid const &map);

bool c_network_session::get_map(e_campaign_id *campaign_id, e_map_id *map_id, wchar_t const **scenario_path) const
{
	bool result = false;

	match_assert(THIS_FILE, 2140, map_id);
	match_assert(THIS_FILE, 2141, scenario_path);

	if (established() && m_session_parameters.game.next_game[0].mcc_map_id.is_valid() &&
		m_session_parameters.game.next_game[0].mcc_map_id.data3 == 0x8888 && !m_session_parameters.game.next_game[0].mcc_map_id.tail() &&
		m_session_parameters.game.scenario_path[0] != L'\0')
	{
		*campaign_id = campaign_id_from_guid(m_session_parameters.mcc_campaign_id);
		*map_id = (e_map_id)legacy_map_id_from_guid(m_session_parameters.game.next_game[0].mcc_map_id);
		*scenario_path = m_session_parameters.game.scenario_path;
		result = true;
	}

	return result;
}

bool c_network_session::map_is_custom() const
{
	bool result = false;

	if (established() &&
		(m_session_parameters.game.next_game[0].mcc_map_id.IsNull() ||
		m_session_parameters.game.scenario_path[0] == L'\0') &&
		m_session_parameters.game.next_game[0].custom_map_id.map_name[0] != L'\0')
	{
		result = true;
	}

	return result;
}

bool c_network_session::get_map_file_path(
	wchar_t *map_file_path,
	long maximum_length) const
{
	bool result = false;

	if (map_is_custom())
	{
		s_map_id const *map_id;
		if (get_custom_map_id(&map_id))
		{
			map_descriptor *map_details;
			if (g_map_manager.get_map_details(map_id, &map_details))
			{
				if (wcsncpy_s(map_file_path, maximum_length, map_details->file_path, _TRUNCATE) == 0)
				{
					result = true;
				}
			}
		}
	}
	else
	{
		wchar_t const *scenario_path;
		s_halo_guid campaign_id;
		s_halo_guid map_id;
		if (get_map(&campaign_id, &map_id, &scenario_path))
		{
			wchar_t const *map_name = tag_name_strip_path(scenario_path);
			result = wcscpy_s(map_file_path, maximum_length, L"maps\\") == 0 && wcscat_s(map_file_path, maximum_length, map_name) == 0;
			if (result)
			{
				wchar_t *extension = wcsrchr(map_file_path, L'.');
				wchar_t *pathsep = wcsrchr(map_file_path, L'\\');
				match_assert(THIS_FILE, 14059, pathsep);
				if (extension != NULL && pathsep < extension)
				{
					*extension = L'\0';
				}

				result = wcscat_s(map_file_path, maximum_length, L".map") == 0;
			}
		}
	}

	return result;
}

long c_network_session::find_peer_by_machine_identifier(s_machine_identifier const *machine_identifier) const
{
	return get_peer_from_unique_identifier((s_transport_unique_identifier const *)machine_identifier);
}

long c_network_session::get_local_session_membership_update_number() const
{
	return m_local_session_membership_update_number;
}

wchar_t const *c_network_session::get_session_name() const
{
	return m_session_name;
}

#pragma push_macro("memcmp")
#undef memcmp
bool c_network_session::handle_peer_properties(
	long channel_index,
	s_network_message_peer_properties const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			s_network_session_peer *peer = &m_session_membership.peers[peer_index];
			bool membership_changed = false;
			if (!peer->peer_in_session)
			{
				peer->peer_in_session = true;
				membership_changed = true;
			}
			if (memcmp(&peer->properties, &message->properties, sizeof(message->properties)) != 0)
			{
				peer->properties = message->properties;
				membership_changed = true;
			}

			if (membership_changed)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"networking:session:membership: [%s] peer-properties accepted for peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));

				m_session_membership.update_number++;
				m_local_session_membership_update_number++;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:session:membership: [%s] peer-properties discarded as irrelevant (from peer [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:membership: [%s] peer-properties received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] peer-properties received but not host, can't update properties (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}
#pragma pop_macro("memcmp")

#pragma push_macro("memset")
#undef memset
bool c_network_session::leader_request_parameters_set_next_games(
	char const *scenario_path,
	s_network_game_description const *next_game,
	long next_game_count)
{
	bool result = false;

	match_assert(THIS_FILE, 2842, next_game!=NULL);
	match_assert(THIS_FILE, 2843, next_game_count>0);
	match_assert(THIS_FILE, 2844, next_game_count<=_countof(m_session_parameters.game.next_game));

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"networking:session:parameters: [%s] local host applying next games change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.game.campaign_id = _campaign_id_none;
			if (!MultiByteToWideChar(CP_UTF8, 0, scenario_path, -1, m_session_parameters.game.scenario_path, NUMBEROF(m_session_parameters.game.scenario_path)))
			{
				match_assert(THIS_FILE, 2858, false);
			}

			memset(m_session_parameters.game.next_game, 0, sizeof(m_session_parameters.game.next_game));
			long game_count = MIN(_countof(m_session_parameters.game.next_game), next_game_count);
			for (long game_index = 0; game_index < game_count; game_index++)
			{
				m_session_parameters.game.next_game[game_index] = next_game[game_index];
			}
			m_session_parameters.game.next_game_count = static_cast<char>(game_count);
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			match_assert(THIS_FILE, 2875, false);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] next games change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}
#pragma pop_macro("memset")

#pragma push_macro("memset")
#undef memset
bool c_network_session::couch_host_request_set_xuids(
	long xuid_count,
	unsigned __int64 const *xuids)
{
	bool result = false;

	if (established())
	{
		if (is_virtual_couch_host())
		{
			if (m_virtual_couch.exists)
			{
				/* an original bug: every number passes this check */
				if (xuid_count >= 0 || xuid_count <= NUMBEROF(m_virtual_couch.xuids))
				{
					if (is_host())
					{
						NETWORK_EVENT(_network_event_level_status, (
							"networking:session:virtual-couch: [%s] local host applying virtual couch xuids",
							transport_secure_identifier_to_string(&m_session_id)));

						m_virtual_couch.xuid_count = xuid_count;
						memset(m_virtual_couch.xuids, 0, sizeof(m_virtual_couch.xuids));
						for (long xuid_index = 0; xuid_index < xuid_count; xuid_index++)
						{
							m_virtual_couch.xuids[xuid_index] = xuids[xuid_index];
						}
						m_virtual_couch.update_number++;
						result = true;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_status, (
							"networking:session:virtual-couch: [%s] sending virtual-couch-request to change xuids",
							transport_secure_identifier_to_string(&m_session_id)));

						s_network_message_virtual_couch_request request;
						memset(&request, 0, sizeof(request));
						request.session_id = m_session_id;
						request.exists = true;
						request.xuids_valid = true;
						request.xuid_count = static_cast<short>(xuid_count);
						for (long xuid_index = 0; xuid_index < request.xuid_count; xuid_index++)
						{
							request.xuids[xuid_index] = xuids[xuid_index];
						}
						send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_virtual_couch_request, sizeof(request), &request);
						result = true;
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"networking:session:virtual-couch: [%s] virtual couch set xuids denied (invalid xuid count)",
						transport_secure_identifier_to_string(&m_session_id)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:session:virtual-couch: [%s] virtual couch set xuids denied (there is no couch)",
					transport_secure_identifier_to_string(&m_session_id)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:virtual-couch: [%s] virtual couch set xuids denied (not couch host)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:virtual-couch: [%s] virtual couch set xuids denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}
#pragma pop_macro("memset")

bool c_network_session::host_delegate_host(long peer_index, bool require_random_peer)
{
	bool success = false;

	match_assert(THIS_FILE, 1864, !is_dedicated());

	if (host_established())
	{
		match_assert(THIS_FILE, 1868, is_host());
		change_local_state_host_handoff(false, peer_index, require_random_peer);
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session: membership: [%s] failed delegating host, session not host-established",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return success;
}

#pragma push_macro("memcmp")
#undef memcmp
#pragma push_macro("memset")
#undef memset
void c_network_session::build_virtual_couch_update(
	s_network_session_virtual_couch const *virtual_couch,
	s_network_session_virtual_couch const *baseline_virtual_couch,
	s_network_message_virtual_couch_update *message) const
{
	match_assert(THIS_FILE, 10394, virtual_couch);
	match_assert(THIS_FILE, 10395, message);

	memset(message, 0, sizeof(*message));
	message->session_id = m_session_id;
	message->update_number = virtual_couch->update_number;
	message->incremental_update_number = baseline_virtual_couch == NULL ? NONE : baseline_virtual_couch->update_number;

	match_assert(THIS_FILE, 10401, message->incremental_update_number==NONE || message->incremental_update_number<message->update_number);

	message->exists = virtual_couch->exists;
	if (message->exists)
	{
		if (!baseline_virtual_couch ||
			memcmp(&virtual_couch->xsession_info, &baseline_virtual_couch->xsession_info, sizeof(virtual_couch->xsession_info)) != 0)
		{
			message->session_info_updated = true;
			message->xsession_info = virtual_couch->xsession_info;
		}

		match_vassert(THIS_FILE, 10417, virtual_couch->xuid_count<=NUMBEROF(message->xuids), "array overflow");

		if (!baseline_virtual_couch ||
			virtual_couch->xuid_count != baseline_virtual_couch->xuid_count ||
			memcmp(virtual_couch->xuids, baseline_virtual_couch->xuids, virtual_couch->xuid_count * sizeof(virtual_couch->xuids[0])) != 0)
		{
			message->xuids_updated = true;
			message->xuid_count = static_cast<short>(virtual_couch->xuid_count);
			for (long xuid_index = 0; xuid_index < virtual_couch->xuid_count; xuid_index++)
			{
				message->xuids[xuid_index] = virtual_couch->xuids[xuid_index];
			}
		}
	}
}
#pragma pop_macro("memset")
#pragma pop_macro("memcmp")

bool c_network_session::force_disconnect_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = get_peer_from_secure_address(secure_address);
	bool peer_left = false;

	match_assert(THIS_FILE, 4522, is_host());

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		if (!membership_is_locked())
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:membership: [%s] force_disconnect_peer: disconnecting peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			session_membership_disband_peer(peer_index);
			peer_left = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:session:membership: [%s] force_disconnect_peer: session membership is locked (state %s), ignoring disconnect of peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_state_string(),
				get_peer_description(peer_index)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:membership: [%s] force_disconnect_peer: peer [%s] is invalid (does not exist, or local peer)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));
	}

	return peer_left;
}

bool c_network_session::handle_leave_request(transport_address const *incoming_address)
{
	long peer_index = get_peer_from_incoming_address(incoming_address);
	bool left_successfully = false;

	match_assert(THIS_FILE, 4623, is_host());

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:membership: [%s] leave-request received from peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		left_successfully = handle_leave_internal(peer_index);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] leave-request received from an incorrect peer [%s] (invalid or local)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));
	}

	return left_successfully;
}

void c_network_session::remove_player_reservation(
	s_player_identifier const *player_id)
{
	s_network_session_player_reservation *reservation = NULL;

	match_assert(THIS_FILE, 13838, is_host());
	match_assert(THIS_FILE, 13839, player_id);

	bool reservation_found = find_reservation(player_id, &reservation);
	match_assert(THIS_FILE, 13842, reservation_found);

	if (reservation_found)
	{
		match_assert(THIS_FILE, 13846, reservation!=NULL);
		match_assert(THIS_FILE, 13847, reservation->reservation_valid);

		reservation->reservation_valid = false;

		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:reservations: [%s] player reservation removed for player %s",
			transport_secure_identifier_to_string(&m_session_id),
			player_identifier_get_string(&reservation->player_identifier)));
	}
}
