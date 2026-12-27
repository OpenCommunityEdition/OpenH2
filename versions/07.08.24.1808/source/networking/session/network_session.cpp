/*
NETWORK_SESSION.CPP
*/

/* ---------- headers */

#include <math.h>
#include <new>

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <time.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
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

#define THIS_FILE "..\\networking\\session\\network_session.cpp"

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

static bool compare_peers_as_hosts(long peer_index_a, long peer_index_b, long peer_count, s_network_session_peer const *peers);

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

inline c_network_election_decision_manipulator *c_network_election_decision_manipulator::create(
	s_network_election_decision *decision)
{
	return new(decision) c_network_election_decision_manipulator;
}

inline void *c_network_election_decision_manipulator::operator new(
	size_t s,
	s_network_election_decision *decision)
{
	match_assert("e:\\h2v\\main\\source\\networking\\session\\network_session.h", 476, sizeof(c_network_election_decision_manipulator)==s);
	return decision;
}

inline c_network_election_decision_manipulator const *c_network_election_decision_manipulator::create(
	s_network_election_decision const *decision)
{
	return new((s_network_election_decision *)decision) c_network_election_decision_manipulator;
}

/* ---------- code */

bool c_network_session::initialize_session(
	long session_index,
	e_network_session_type session_type,
	long managed_session_index,
	c_network_message_gateway *message_gateway,
	c_network_observer *observer,
	c_network_session_manager *session_manager,
	c_network_text_chat_manager *text_chat_manager)
{
	bool success = true;

	match_assert(THIS_FILE, 128, m_session_type==_network_session_type_none);
	match_assert(THIS_FILE, 129, m_local_state==NONE);
	match_assert(THIS_FILE, 132, session_type>=0 && session_type<k_network_session_type_count);

	m_session_type = session_type;
	m_session_index = session_index;
	m_managed_session_index = managed_session_index;

	match_assert(THIS_FILE, 140, message_gateway);
	match_assert(THIS_FILE, 141, session_manager);
	match_assert(THIS_FILE, 142, observer);
	match_assert(THIS_FILE, 143, text_chat_manager);

	m_message_gateway = message_gateway;
	m_observer = observer;
	m_session_manager = session_manager;

	m_session_manager->register_session(this);
	m_text_chat_manager = text_chat_manager;
	observer->register_owner(this->observer_owner(), this);

	m_session_class = NONE;
	m_session_host_peer_index = NONE;
	m_session_membership_invalid = false;

	csmemset(&m_session_membership, 0, sizeof(m_session_membership));
	csmemset(&m_session_transmitted_membership, 0, sizeof(m_session_transmitted_membership));
	m_session_membership.update_number = NONE;
	m_session_transmitted_membership.update_number = NONE;

	csmemset(&m_virtual_couch, 0, sizeof(m_virtual_couch));
	csmemset(&m_transmitted_virtual_couch, 0, sizeof(m_transmitted_virtual_couch));
	m_virtual_couch.update_number = NONE;
	m_transmitted_virtual_couch.update_number = NONE;

	csmemset(&m_vote_state, 0, sizeof(m_vote_state));
	csmemset(&m_transmitted_vote_state, 0, sizeof(m_transmitted_vote_state));
	m_vote_state.update_number = NONE;
	m_transmitted_vote_state.update_number = NONE;

	csmemset(m_session_description, 0, sizeof(m_session_description));

	csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
	csmemset(&m_session_transmitted_parameters, 0, sizeof(m_session_transmitted_parameters));
	m_session_parameters.update_number = NONE;
	m_session_transmitted_parameters.update_number = NONE;

	m_local_state = _network_session_state_none;
	m_local_peer_index = NONE;
	m_local_session_membership_update_number = 0;
	m_local_virtual_couch_update_number = 0;
	m_local_vote_state_update_number = 0;
	csmemset(m_local_peer_state, 0, sizeof(m_local_peer_state));
	csmemset(m_local_user_player_add, 0, sizeof(m_local_user_player_add));
	m_local_connection_identifier = 0;
	m_local_last_time_synchronize_success_timestamp = NONE;
	m_local_last_time_synchronize_sent_timestamp = NONE;
	csmemset(m_player_reservations, 0, sizeof(m_player_reservations));
	m_request_handler = NULL;
	csmemset(m_session_name, 0, sizeof(m_session_name));
	m_time_exists = false;

	return success;
}

void c_network_session::destroy_session()
{
	if (m_session_manager != NULL)
	{
		m_session_manager->deregister_session(this);
	}

	if (m_local_state != NONE)
	{
		disconnect();
		match_assert(THIS_FILE, 221, m_local_state==_network_session_state_none);
	}

	m_local_state = NONE;
	m_session_class = NONE;
	m_session_type = _network_session_type_none;
	m_message_gateway = NULL;
	m_observer = NULL;
	m_text_chat_manager = NULL;
}

bool c_network_session::create_session(
	long session_class,
	bool server_hosted,
	long secure_key_platform,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key,
	wchar_t const *session_name,
	long player_count,
	s_player_identifier const *player_ids,
	long const *player_skill_levels,
	s_transport_secure_nonce const *party_nonce,
	long player_reservation_timeout_msec)
{
	bool succeeded = true;
	s_transport_secure_address local_address;

	match_assert(THIS_FILE, 255, disconnected());
	match_assert(THIS_FILE, 256, session_class>=0 && session_class<k_network_session_class_count);
	match_assert(THIS_FILE, 257, player_count>=0);
	match_assert(THIS_FILE, 258, player_count==0||(player_ids!=NULL&&player_skill_levels!=NULL));

	NETWORK_EVENT(_network_event_level_message, (
		"session:create: attempting to create session class=%s type=%s",
		get_class_string(session_class),
		get_type_string(m_session_type)));

	if (session_name != NULL)
	{
		wcsncpy_s(m_session_name, session_name, _TRUNCATE);
	}
	else
	{
		csmemset(m_session_name, 0, sizeof(m_session_name));
	}

	if (succeeded)
	{
		if (session_class == _network_session_class_offline)
		{
			csmemset(&local_address, 0, sizeof(local_address));
		}
		else if (transport_secure_address_get(&local_address, NULL))
		{
			bool has_provided_key = (session_id != NULL && session_key != NULL);
			if (has_provided_key)
			{
				if (!session_key_register(secure_key_platform, session_class, session_id, session_key))
				{
					NETWORK_EVENT(_network_event_level_error, ("session:create: unable to register provided session key"));
					succeeded = false;
				}
			}
			else if (!session_key_create(secure_key_platform, session_class))
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:create: unable to create %s session key",
					get_type_string(m_session_type)));
				succeeded = false;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("session:create: unable to get a local secure address, networking unavailable"));
			succeeded = false;
		}
	}

	if (succeeded)
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:create: new session created id=%s, type=%s",
			transport_secure_identifier_to_string(&m_session_id),
			get_type_string(m_session_type)));
		NETWORK_EVENT(_network_event_level_message, (
			"session:create: new session XNKID=%s",
			transport_secure_identifier_to_string(&m_session_id)));
		NETWORK_EVENT(_network_event_level_message, (
			"session:create: new session XNKEY=%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
			m_session_key.data[0], m_session_key.data[1], m_session_key.data[2], m_session_key.data[3],
			m_session_key.data[4], m_session_key.data[5], m_session_key.data[6], m_session_key.data[7],
			m_session_key.data[8], m_session_key.data[9], m_session_key.data[10], m_session_key.data[11],
			m_session_key.data[12], m_session_key.data[13], m_session_key.data[14], m_session_key.data[15]));
		static char address_string[128];
		NETWORK_EVENT(_network_event_level_message, (
			"session:create: new session XNADDR=%s",
			transport_secure_address_to_string(&local_address, address_string, sizeof(address_string), true, true)));

		m_session_class = session_class;
		csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
		m_session_parameters.session_mode = _network_session_mode_idle;
		m_session_parameters.session_mode_sequence_number = 0;
		m_session_parameters.session_mode_timestamp = network_time_get();
		m_session_parameters.server_hosted = server_hosted;
		m_session_parameters.update_number = 0;
		m_session_parameters.language = get_current_language();
		m_session_parameters.privacy_mode = _network_game_privacy_open;
		m_session_parameters.maximum_peer_count = server_hosted ? k_network_maximum_machines_per_session : k_network_maximum_players_per_session;
		m_session_parameters.maximum_player_count = k_network_maximum_players_per_session;
		m_session_parameters.start_mode = _network_game_start_mode_none;
		m_session_parameters.game.campaign_id = _campaign_id_none;
		m_session_parameters.game.next_game_count = 1;
		m_session_parameters.game.next_game[0].map_id = _map_id_none;
		csmemset(&m_session_parameters.game.next_game[0].custom_map_id, 0, sizeof(m_session_parameters.game.next_game[0].custom_map_id));
		transport_secure_random(sizeof(m_session_parameters.game.game_instance), (byte *)&m_session_parameters.game.game_instance);
		m_session_parameters.game.random_seed = 0xDEADBEEF;
		m_session_parameters.game.simulation_protocol = _network_game_simulation_protocol_synchronous;
		m_session_parameters.game.campaign_difficulty = NONE;
		m_session_parameters.countdown_timer_active = false;
		m_session_parameters.countdown_timer_msec = 0;
		m_session_parameters.countdown_timer_locked = is_host() && is_dedicated();
		m_session_parameters.countdown_delayed_reason = _network_game_countdown_delayed_reason_none;
		m_session_parameters.countdown_delayed_timer = NONE;
		m_session_parameters.voice_repeater_peer_index = NONE;
		m_session_parameters.text_chat_repeater_peer_index = NONE;

		csmemset(&m_session_membership, 0, sizeof(m_session_membership));
		m_session_membership_invalid = false;
		if (server_hosted)
		{
			XUserGetXUID(0, &m_session_membership.server_xuid);
		}
		m_session_host_peer_index = 0;
		m_local_peer_index = 0;
		session_membership_add_peer(m_session_membership.peer_count, &local_address, false, NONE, party_nonce);
		m_session_membership.leader_peer_index = 0;
		m_session_membership.virtual_couch_host_peer_index = 0;
		m_session_membership.update_number = 0;
		m_local_session_membership_update_number++;
		verify_membership();
		verify_local_state();

		csmemset(&m_session_transmitted_membership, 0, sizeof(m_session_transmitted_membership));
		m_session_transmitted_membership.update_number = NONE;
		csmemset(&m_session_transmitted_parameters, 0, sizeof(m_session_transmitted_parameters));
		m_session_transmitted_parameters.update_number = NONE;

		m_virtual_couch.update_number = 0;
		csmemset(&m_transmitted_virtual_couch, 0, sizeof(m_transmitted_virtual_couch));
		m_transmitted_virtual_couch.update_number = NONE;
		m_local_virtual_couch_update_number = 0;

		m_vote_state.update_number = 0;
		csmemset(&m_transmitted_vote_state, 0, sizeof(m_transmitted_vote_state));
		m_transmitted_vote_state.update_number = NONE;
		m_local_vote_state_update_number = 0;

		time_set(-(long)network_time_get());
		m_creation_time = system_seconds();
		change_local_state_host_established();

		if (player_reservation_timeout_msec == k_network_session_player_reservation_timeout_never || player_reservation_timeout_msec > 0)
		{
			add_player_reservations(player_count, player_reservation_timeout_msec, player_ids, player_skill_levels, party_nonce);
		}
	}

	return succeeded;
}

bool c_network_session::join_remote_session(
	long session_class,
	long secure_key_platform,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *key,
	s_transport_secure_address const *remote_secure_address,
	long joining_player_count,
	s_player_identifier const *joining_player_ids,
	wchar_t const *const *joining_player_names,
	long const *joining_player_skill_levels,
	long const *joining_player_experiences,
	bool create_player_reservations,
	long player_reservation_timeout_msec,
	s_transport_secure_nonce const *party_nonce)
{
	long observer_channel_index = NONE;
	bool success = false;
	s_transport_secure_address local_address;
	transport_address remote_usable_address;

	match_assert(THIS_FILE, 445, disconnected());
	match_assert(THIS_FILE, 446, session_class>=0 && session_class<k_network_session_class_count);
	match_assert(THIS_FILE, 447, session_class!=_network_session_class_offline);
	match_assert(THIS_FILE, 448, session_id);
	match_assert(THIS_FILE, 449, key);
	match_assert(THIS_FILE, 450, remote_secure_address);
	match_assert(THIS_FILE, 451, joining_player_count>0);
	match_assert(THIS_FILE, 452, joining_player_ids!=NULL);
	match_assert(THIS_FILE, 453, party_nonce!=NULL);

	{
		s_transport_unique_identifier remote_host_identifier;

		transport_secure_address_extract_identifier(remote_secure_address, &remote_host_identifier);

		NETWORK_EVENT(_network_event_level_message, (
			"session:join: [%s] attempting to join remote session class=%s, type=%s",
			transport_secure_identifier_to_string(&m_session_id),
			get_class_string(session_class),
			get_type_string(m_session_type)));
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: remote join to id %s",
				transport_secure_identifier_to_string(session_id)));
		}
		NETWORK_EVENT(_network_event_level_message, (
			"session:join: remote join to key %02X %02X %02X %02X %02X %02X %02X %02X, %02X %02X %02X %02X %02X %02X %02X %02X",
			key->data[0], key->data[1], key->data[2], key->data[3], key->data[4], key->data[5], key->data[6], key->data[7],
			key->data[8], key->data[9], key->data[10], key->data[11], key->data[12], key->data[13], key->data[14], key->data[15]));
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: remote join to host-address %02X %02X %02X %02X %02X %02X",
				remote_host_identifier.data[0], remote_host_identifier.data[1], remote_host_identifier.data[2],
				remote_host_identifier.data[3], remote_host_identifier.data[4], remote_host_identifier.data[5]));
		}
	}

	c_network_session *existing_session = m_session_manager->get_session(session_id);
	if (existing_session != NULL)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:join: initiating join must kill existing %s session (state %s) with this id [%s]",
			get_type_string(existing_session->session_type()),
			existing_session->get_state_string(),
			transport_secure_identifier_to_string(session_id)));
		existing_session->disconnect();
	}

	if (transport_secure_address_get(&local_address, NULL))
	{
		if (session_key_register(secure_key_platform, session_class, session_id, key))
		{
			if (transport_secure_address_decode(m_managed_session_index, secure_key_platform, remote_secure_address, k_network_port_out_of_band, &remote_usable_address))
			{
				if (!transport_address_is_loopback(&remote_usable_address))
				{
					success = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:join: [%s] attempting to join self (using loopback address)",
						transport_secure_identifier_to_string(&m_session_id)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:join: [%s] unable to decode remote session's secure address (slot %d platform %d)",
					transport_secure_identifier_to_string(&m_session_id),
					m_managed_session_index,
					secure_key_platform));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:join: [%s] unable to register session key",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:join: [%s] unable to get a local secure address, networking unavailable",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	if (success)
	{
		observer_channel_index = m_observer->observer_channel_request(observer_owner(), remote_secure_address);
		if (observer_channel_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: [%s] uable to obtain observer channel",
				transport_secure_identifier_to_string(&m_session_id)));
			success = false;
		}
	}

	if (success)
	{
		match_assert(THIS_FILE, 482, observer_channel_index!=NONE);

		NETWORK_EVENT(_network_event_level_message, (
			"session:join: [%s] initiated join to remote %s session at '%s'",
			transport_secure_identifier_to_string(&m_session_id),
			get_type_string(m_session_type),
			transport_address_get_string(&remote_usable_address)));

		m_session_class = session_class;
		csmemset(&m_session_parameters, 0, sizeof(m_session_parameters));
		m_session_parameters.update_number = NONE;
		m_session_membership_invalid = false;
		csmemset(&m_session_membership, 0, sizeof(m_session_membership));
		m_session_membership.update_number = NONE;
		m_session_host_peer_index = NONE;
		csmemset(&m_virtual_couch, 0, sizeof(m_virtual_couch));
		m_virtual_couch.update_number = NONE;
		csmemset(&m_vote_state, 0, sizeof(m_vote_state));
		m_vote_state.update_number = NONE;
		csmemset(m_local_peer_state, 0, sizeof(m_local_peer_state));
		m_local_peer_index = NONE;
		time_set(-(long)network_time_get());

		s_network_session_join_request join_request;
		csmemset(&join_request, 0, sizeof(join_request));
		join_request.joining_player_count = joining_player_count;
		csmemcpy(join_request.joining_player_ids, joining_player_ids, joining_player_count * sizeof(s_player_identifier));
		for (long player_index = 0; player_index < join_request.joining_player_count; player_index++)
		{
			wcsncpy_s(join_request.joining_player_names[player_index], joining_player_names[player_index], _TRUNCATE);
		}
		csmemcpy(join_request.joining_player_skill_levels, joining_player_skill_levels, joining_player_count * sizeof(long));
		csmemcpy(join_request.joining_player_experiences, joining_player_experiences, joining_player_count * sizeof(long));
		join_request.create_player_reservations = create_player_reservations;
		if (create_player_reservations)
		{
			join_request.player_reservation_timeout_msec = player_reservation_timeout_msec;
		}
		join_request.party_nonce = *party_nonce;
		join_request.joining_machine_address = local_address;

		change_local_state_peer_joining(observer_channel_index, remote_secure_address, &remote_usable_address, &join_request);
	}

	if (!success)
	{
		session_key_discard();
		if (observer_channel_index != NONE)
		{
			m_observer->observer_channel_release(observer_owner(), observer_channel_index);
			observer_channel_index = NONE;
		}
	}

	return success;
}

void c_network_session::idle()
{
	if (!disconnected() && !dead())
	{
		verify_membership();
		verify_local_state();
		match_assert(THIS_FILE, 626, m_time_exists);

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
							"session:protocol: [%s] peer [%s]/%s channel died, disbanding",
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
			match_assert(THIS_FILE, 703, local_host_peer->is_remote_peer);
			match_assert(THIS_FILE, 704, m_session_host_peer_index!=m_local_peer_index);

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

/* the couch stays with its host while that machine has a player who may play with others, and goes to the first such machine otherwise */
void c_network_session::update_virtual_couch_host()
{
	match_assert(THIS_FILE, 745, established() && is_host());
	match_assert(THIS_FILE, 746, m_session_membership.virtual_couch_host_peer_index>=0 && m_session_membership.virtual_couch_host_peer_index<m_session_membership.peer_count);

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

void c_network_session::session_mode_transition(long session_mode)
{
	match_assert(THIS_FILE, 792, established() && is_host());
	match_assert(THIS_FILE, 793, session_mode>_network_session_mode_none && session_mode<k_network_session_mode_count);

	if (m_session_parameters.session_mode != session_mode)
	{
		long peer_index;
		bool has_remote_peers = false;

		NETWORK_EVENT(_network_event_level_message, (
			"session:mode: [%s] initiating mode transition [#%d](%d) -> [#%d](%d)",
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
				match_assert(THIS_FILE, 817, !local_peer->mode_transition_pending);
			}
		}

		match_assert(THIS_FILE, 820, has_remote_peers == (m_session_membership.peer_count>1));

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

bool c_network_session::session_mode_transition_pending(
	long *new_mode,
	dword *timestamp) const
{
	bool result = false;

	match_assert(THIS_FILE, 853, established() && is_host());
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
	match_assert(THIS_FILE, 950, established() && is_host());

	if (m_local_pending_mode_transition)
	{
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *test_local_peer = get_local_peer(peer_index);
			match_assert(THIS_FILE, 963, !test_local_peer->mode_transition_pending);
		}

		NETWORK_EVENT(_network_event_level_message, (
			"session:mode: [%s] mode transition complete to [#%d](%d)",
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

	match_assert(THIS_FILE, 986, message);
	match_assert(THIS_FILE, 987, established() && is_host());

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		if (m_local_pending_mode_transition)
		{
			if (message->session_mode_sequence_number == m_session_parameters.session_mode_sequence_number &&
				message->session_mode == m_session_parameters.session_mode)
			{
				s_local_session_peer *local_peer = get_local_peer(peer_index);
				match_assert(THIS_FILE, 1000, local_peer->is_remote_peer);

				if (local_peer->mode_transition_pending)
				{
					long other_peer_index;
					bool other_peers_pending = false;

					NETWORK_EVENT(_network_event_level_message, (
						"session:mode: [%s] received mode-acknowledge from peer [%s] for current mode transition [#%d](%d)",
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
							match_assert(THIS_FILE, 1022, other_peer_index!=peer_index);
							match_assert(THIS_FILE, 1023, other_peer_index!=m_local_peer_index);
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
						"session:mode: [%s] duplicate mode-acknowledge received from peer [%s] for current mode transition [#%d](%d)",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						m_session_parameters.session_mode_sequence_number,
						m_session_parameters.session_mode));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:mode: [%s] mismatched mode-acknowledge received peer [%s] mode [#%d](%d) != current transition to [#%d](%d)",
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
				"session:mode: [%s] mode-acknowledge received from peer [%s] mode [#%d](%d), but current mode [#%d](%d) is not transitioning",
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
			"session:mode: [%s] mode-acknowledge received from invalid peer [%s]",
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
			"session:leave:  [%s] leaving session type=%s",
			transport_secure_identifier_to_string(&m_session_id),
			get_type_string(m_session_type)));

		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:handoff: [%s] leaving session %s (state %s)",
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
				match_assert(THIS_FILE, 1105, !m_local_state_data.host_handoff.host_leaving);
				m_local_state_data.host_handoff.host_leaving = true;
			}
			else
			{
				change_local_state_host_handoff(true, NONE, false);
			}
			break;
		case _network_session_state_host_reestablish:
			match_assert(THIS_FILE, 1118, !m_local_state_data.host_reestablish.reestablish_host_leaving);
			m_local_state_data.host_reestablish.reestablish_host_leaving = true;
			break;
		case _network_session_state_election:
			match_assert(THIS_FILE, 1123, !is_dedicated());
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
			match_unreachable(THIS_FILE, 1160);
			break;
		}
	}
}

void c_network_session::disconnect()
{
	if (!disconnected())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: [%s] disconnecting %s session (state %s)",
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

	match_assert(THIS_FILE, 1232, disconnected());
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
	match_assert(THIS_FILE, 1280, established());
	match_assert(THIS_FILE, 1281, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 1282, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 1283, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);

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
		match_assert(THIS_FILE, 1305, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 1306, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);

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
	match_assert(THIS_FILE, 1323, established());
	match_assert(THIS_FILE, 1324, m_session_membership.update_number!=NONE);

	return m_session_membership.update_number;
}

long c_network_session::get_local_session_membership_update_number() const
{
	return m_local_session_membership_update_number;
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

	match_assert(THIS_FILE, 1360, established());

	if (peer_index >= 0 && peer_index < m_session_membership.peer_count)
	{
		s_local_session_peer const *local_peer_state = get_local_peer(peer_index);
		match_assert(THIS_FILE, 1366, local_peer_state->peer_valid);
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

bool c_network_session::peer_request_properties_update(
	s_network_session_peer_properties const *peer_properties)
{
	bool success = false;

	match_assert(THIS_FILE, 1402, peer_properties->peer_map_status>=0 && peer_properties->peer_map_status<k_network_session_map_status_count);

	if (established())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:membership: [%s] applying peer-properties locally",
				transport_secure_identifier_to_string(&m_session_id)));

			match_assert(THIS_FILE, 1412, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
			m_session_membership.peers[m_local_peer_index].peer_in_session = true;
			m_session_membership.peers[m_local_peer_index].properties = *peer_properties;
			m_session_membership.update_number++;
			m_local_session_membership_update_number++;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:membership: [%s] sending peer-properties request",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_peer_properties message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.properties = *peer_properties;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_peer_properties, sizeof(message), &message);
		}
		success = true;
	}

	return success;
}

bool c_network_session::peer_request_player_add(
	long user_index,
	s_player_identifier const *player_identifier,
	e_controller_index controller_index,
	s_player_configuration const *desired_player_data,
	dword player_voice_settings,
	dword player_text_chat,
	bool multiplayer_allowed)
{
	bool result = false;

	match_assert(THIS_FILE, 1456, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 1457, player_identifier);
	match_assert(THIS_FILE, 1458, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 1459, desired_player_data);

	dword player_flags = multiplayer_allowed ? FLAG(_network_session_player_multiplayer_allowed_bit) : 0;

	if (established())
	{
		if (is_host())
		{
			long player_index = find_or_add_player(m_local_peer_index, user_index, player_identifier, player_flags);
			if (player_index != NONE)
			{
				s_network_session_player *player = get_player(player_index);
				player->controller_index = controller_index;
				SET_BIT(player->player_flags, _network_session_player_multiplayer_allowed_bit, multiplayer_allowed);
				csmemcpy(&player->desired_player_data, desired_player_data, sizeof(player->desired_player_data));
				player->player_voice_settings = player_voice_settings;
				player->player_text_chat = player_text_chat;
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] local host added user [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] local host unable to add user [#%d] to session",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:membership: [%s] sending player-add request for user [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				user_index));

			s_network_message_player_add message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.user_index = user_index;
			csmemcpy(&message.player_identifier, player_identifier, sizeof(message.player_identifier));
			message.player_flags = player_flags;
			message.controller_index = controller_index;
			csmemcpy(&message.player_data, desired_player_data, sizeof(message.player_data));
			message.player_voice_settings = player_voice_settings;
			message.player_text_chat = player_text_chat;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_player_add, sizeof(message), &message);
			result = true;
		}
	}

	return result;
}

bool c_network_session::peer_request_player_add_status(
	long user_index,
	s_player_identifier const *player_identifier)
{
	bool result = true;

	match_assert(THIS_FILE, 1525, user_index>=0 && user_index<k_number_of_users);

	if (m_local_user_player_add[user_index].player_add_refused &&
		csmemcmp(player_identifier, &m_local_user_player_add[user_index].player_identifier, sizeof(*player_identifier)) == 0)
	{
		result = false;
	}

	return result;
}

bool c_network_session::peer_request_player_desired_properties_update(
	long user_index,
	e_controller_index controller_index,
	s_player_configuration const *desired_player_data,
	dword player_voice_settings,
	dword player_text_chat)
{
	bool success = false;

	match_assert(THIS_FILE, 1548, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 1549, controller_index>=0 && controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 1550, desired_player_data);

	if (established())
	{
		if (is_host())
		{
			match_assert(THIS_FILE, 1558, m_local_peer_index>=0 && m_local_peer_index<k_network_maximum_machines_per_session);
			long player_index = m_session_membership.peers[m_local_peer_index].user_player_indices[user_index];
			if (player_index != NONE)
			{
				s_network_session_player *player = get_player(player_index);
				NETWORK_EVENT(_network_event_level_status, (
					"session:membership: [%s] local host applying player-properties for user [#%d] player [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					user_index,
					player_index));

				match_assert(THIS_FILE, 1569, player->peer_index==m_local_peer_index);
				match_assert(THIS_FILE, 1570, player->peer_user_index==user_index);
				player->controller_index = controller_index;
				csmemcpy(&player->desired_player_data, desired_player_data, sizeof(player->desired_player_data));
				player->player_voice_settings = player_voice_settings;
				player->player_text_chat = player_text_chat;
				m_session_membership.update_number++;
				m_local_session_membership_update_number++;
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] local host requested player-properties user [#%d] does not exist",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:membership: [%s] sending player-properties request for user [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				user_index));

			s_network_message_player_properties message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.user_index = user_index;
			message.controller_index = controller_index;
			message.player_voice_settings = player_voice_settings;
			message.player_text_chat = player_text_chat;
			csmemcpy(&message.player_data, desired_player_data, sizeof(message.player_data));
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_player_properties, sizeof(message), &message);
			success = true;
		}
	}

	return success;
}

bool c_network_session::peer_request_player_remove(long user_index)
{
	bool success = false;

	match_assert(THIS_FILE, 1623, user_index>=0 && user_index<k_number_of_users);

	if (established())
	{
		if (is_host())
		{
			match_assert(THIS_FILE, 1631, m_local_peer_index>=0 && m_local_peer_index<k_network_maximum_machines_per_session);
			long player_index = m_session_membership.peers[m_local_peer_index].user_player_indices[user_index];
			if (player_index != NONE)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] local host applying player-remove to user [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));

				session_membership_remove_player_authoritative(player_index);
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] local host requested player-remove user [#%d] does not exist",
					transport_secure_identifier_to_string(&m_session_id),
					user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:membership: [%s] sending player-remove request for user [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				user_index));

			s_network_message_player_remove message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.user_index = user_index;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_player_remove, sizeof(message), &message);
			success = true;
		}
	}

	return success;
}

bool c_network_session::leader_request_delegate_leadership(
	s_transport_secure_address const *leader_address)
{
	bool success = false;

	match_assert(THIS_FILE, 1675, leader_address);

	if (established() && is_leader())
	{
		long new_leader_peer_index = get_peer_from_secure_address(leader_address);
		if (new_leader_peer_index != NONE && new_leader_peer_index != m_session_membership.leader_peer_index)
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:membership: [%s] applying leadership locally ([#%d] -> [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					m_session_membership.leader_peer_index,
					new_leader_peer_index));

				match_assert(THIS_FILE, 1691, new_leader_peer_index>=0 && new_leader_peer_index<m_session_membership.peer_count);
				m_session_membership.leader_peer_index = new_leader_peer_index;
				m_session_membership.update_number++;
				m_local_session_membership_update_number++;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:membership: [%s] sending leadership request ([#%d] -> [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					m_session_membership.leader_peer_index,
					new_leader_peer_index));

				s_network_message_delegate_leadership message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				message.desired_leader_address = *leader_address;
				send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_delegate_leadership, sizeof(message), &message);
			}
			success = true;
		}
	}

	return success;
}

bool c_network_session::leader_request_boot_machine(
	s_transport_secure_address const *boot_peer_address)
{
	bool success = false;

	match_assert(THIS_FILE, 1728, boot_peer_address);

	if (established() && is_leader())
	{
		long boot_peer_index = get_peer_from_secure_address(boot_peer_address);
		if (boot_peer_index != NONE && boot_peer_index != m_local_peer_index)
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] leader request booting machine [#%d] locally",
					transport_secure_identifier_to_string(&m_session_id),
					boot_peer_index));

				session_membership_boot_peer(boot_peer_index, true);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] leader sending boot-machine [#%d] request",
					transport_secure_identifier_to_string(&m_session_id),
					boot_peer_index));

				s_network_message_boot_machine message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				message.boot_peer_address = *boot_peer_address;
				send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_boot_machine, sizeof(message), &message);
			}
			success = true;
		}
	}

	return success;
}

bool c_network_session::host_boot_machine(long peer_index, bool notify_peer)
{
	bool success = false;

	if (is_host())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:membership: [%s] booting machine [#%d] locally",
			transport_secure_identifier_to_string(&m_session_id),
			peer_index));

		if (m_local_peer_index == peer_index)
		{
			change_local_state_dead(_network_session_death_reason_booted);
		}
		else
		{
			session_membership_boot_peer(peer_index, notify_peer);
		}
		success = true;
	}

	return success;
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
					"session:membership: [%s] assuming leadership ([#%d] -> [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					m_session_membership.leader_peer_index,
					m_local_peer_index));

				match_assert(THIS_FILE, 1812, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
				m_session_membership.leader_peer_index = m_local_peer_index;
				m_session_membership.update_number++;
				m_local_session_membership_update_number++;
			}
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session: membership: [%s] failed assuming leadership, not host of session",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session: membership: [%s] failed assuming leadership, session not established",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return success;
}

bool c_network_session::host_delegate_host(long peer_index, bool require_random_peer)
{
	bool success = false;

	match_assert(THIS_FILE, 1844, !is_dedicated());

	if (host_established())
	{
		match_assert(THIS_FILE, 1848, is_host());
		change_local_state_host_handoff(false, peer_index, require_random_peer);
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session: membership: [%s] failed delegating host, session not host-established",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return success;
}

bool c_network_session::host_set_player_current_properties(
	long player_index,
	s_player_configuration const *current_player_data)
{
	bool success = false;

	match_assert(THIS_FILE, 1868, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 1869, current_player_data);

	if (established() && is_host() && !membership_is_locked())
	{
		s_network_session_player *player = get_player(player_index);
		NETWORK_EVENT(_network_event_level_status, (
			"session:membership: [%s] local host updating current player properties for player [#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			player_index));

		csmemcpy(&player->current_player_data, current_player_data, sizeof(player->current_player_data));
		m_session_membership.update_number++;
		m_local_session_membership_update_number++;
		success = true;
	}

	return success;
}

bool c_network_session::membership_is_locked() const
{
	bool locked = false;

	match_assert(THIS_FILE, 1899, is_host());

	locked = (
		m_local_state == _network_session_state_host_handoff ||
		m_local_state == _network_session_state_host_disband ||
		m_local_state == _network_session_state_host_reestablish);

	match_assert(THIS_FILE, 1908, established() || locked);

	return locked;
}

bool c_network_session::session_is_full(long joining_peer_count, long joining_player_count) const
{
	bool session_full = false;

	if (established())
	{
		match_assert(THIS_FILE, 1923, m_session_membership.update_number!=NONE);
		match_assert(THIS_FILE, 1924, m_session_parameters.maximum_peer_count>0 && m_session_parameters.maximum_peer_count<=k_network_maximum_machines_per_session);
		match_assert(THIS_FILE, 1925, m_session_parameters.maximum_player_count>0 && m_session_parameters.maximum_player_count<=k_network_maximum_players_per_session);

		session_full = session_full || (m_session_membership.peer_count + joining_peer_count > m_session_parameters.maximum_peer_count);
		session_full = session_full || (m_session_membership.player_count + joining_player_count > m_session_parameters.maximum_player_count);
	}

	return session_full;
}

bool c_network_session::player_space_is_available(
	long player_count,
	bool create_player_reservations,
	s_player_identifier const *player_ids) const
{
	long reserved_for_these_players = 0;

	match_assert(THIS_FILE, 1941, player_ids!=NULL);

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

long c_network_session::get_session_parameters_update_number() const
{
	return m_session_parameters.update_number;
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

long c_network_session::get_voice_repeater_peer_index() const
{
	long voice_repeater_peer_index = NONE;

	if (established())
	{
		voice_repeater_peer_index = m_session_parameters.voice_repeater_peer_index;
	}

	return voice_repeater_peer_index;
}

void c_network_session::get_session_description(
	wchar_t *out_description,
	unsigned long character_count) const
{
	match_assert(THIS_FILE, 2009, out_description!=NULL);
	match_assert(THIS_FILE, 2010, character_count>=NUMBEROF(m_session_description));

	csstrnzcpy(out_description, character_count, m_session_description, NUMBEROF(m_session_description));
}

void c_network_session::set_session_description(
	wchar_t const *description,
	unsigned long character_count)
{
	match_assert(THIS_FILE, 2019, description!=NULL);
	match_assert(THIS_FILE, 2020, is_dedicated());

	csstrnzcpy(m_session_description, NUMBEROF(m_session_description), description, character_count);
}

bool c_network_session::get_round_id(
	s_online_arbitration_round_id *round_id) const
{
	bool result = false;

	match_assert(THIS_FILE, 2031, 0 && "code removal in progress");

	return result;
}

bool c_network_session::map_is_custom() const
{
	bool result = false;

	if (established() &&
		(m_session_parameters.game.next_game[0].map_id == _map_id_none ||
		m_session_parameters.game.scenario_path[0] == L'\0'))
	{
		result = true;
	}

	return result;
}

bool c_network_session::get_custom_map_id(
	s_map_id const **out_map_id) const
{
	bool result = false;

	match_assert(THIS_FILE, 2060, out_map_id!=NULL);

	if (established())
	{
		*out_map_id = &m_session_parameters.game.next_game[0].custom_map_id;
		result = true;
	}

	return result;
}

bool c_network_session::get_map(
	e_campaign_id *campaign_id,
	e_map_id *map_id,
	wchar_t const **scenario_path) const
{
	bool result = false;

	match_assert(THIS_FILE, 2075, map_id);
	match_assert(THIS_FILE, 2076, scenario_path);

	if (established() &&
		m_session_parameters.game.next_game[0].map_id != _map_id_none &&
		m_session_parameters.game.scenario_path[0] != L'\0')
	{
		*campaign_id = m_session_parameters.game.campaign_id;
		*map_id = m_session_parameters.game.next_game[0].map_id;
		*scenario_path = m_session_parameters.game.scenario_path;
		result = true;
	}

	return result;
}

long c_network_session::get_next_games(
	s_network_game_description const **next_games) const
{
	*next_games = m_session_parameters.game.next_game;

	return m_session_parameters.game.next_game_count;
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

	match_assert(THIS_FILE, 2172, out_machines);
	match_assert(THIS_FILE, 2173, out_players);

	*out_machines = machines;
	*out_players = players;

	return result;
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

short c_network_session::get_campaign_difficulty() const
{
	short campaign_difficulty = NONE;

	if (established())
	{
		campaign_difficulty = m_session_parameters.game.campaign_difficulty;
	}

	return campaign_difficulty;
}

long c_network_session::get_countdown_timer() const
{
	long countdown_timer = NONE;

	if (established() && m_session_parameters.countdown_timer_active)
	{
		countdown_timer = m_session_parameters.countdown_timer_msec;
	}

	return countdown_timer;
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

s_player_identifier const *c_network_session::get_countdown_delayed_culprit() const
{
	s_player_identifier const *delayed_culprit = NULL;

	if (established() && m_session_parameters.countdown_timer_active)
	{
		if (m_session_parameters.countdown_delayed_reason == _network_game_countdown_delayed_reason_player)
		{
			delayed_culprit = &m_session_parameters.countdown_delayed_culprit;
		}
		else
		{
			match_assert(THIS_FILE, 2275, memcmp(&m_session_parameters.countdown_delayed_culprit, g_zero_buffer, sizeof(m_session_parameters.countdown_delayed_culprit))==0);
		}
	}

	return delayed_culprit;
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

bool c_network_session::leader_request_mode_transition(long session_mode)
{
	bool result = false;

	match_assert(THIS_FILE, 2378, session_mode>_network_session_mode_none && session_mode<k_network_session_mode_count);

	if (established())
	{
		if (is_leader())
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:parameters: [%s] local host applying mode transition",
					transport_secure_identifier_to_string(&m_session_id)));

				session_mode_transition(session_mode);
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:parameters: [%s] sending parameters-request to transition modes",
					transport_secure_identifier_to_string(&m_session_id)));

				s_network_message_parameters_request request;
				csmemset(&request, 0, sizeof(request));
				request.session_id = m_session_id;
				request.session_mode_valid = true;
				request.session_mode = session_mode;
				send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
				result = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:mode: [%s] mode transition request denied (not leader)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:mode: [%s] mode transition request denied (session not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_start_mode(e_network_game_start_mode start_mode)
{
	bool result = false;

	match_assert(THIS_FILE, 2433, start_mode>=0&&start_mode<k_network_game_start_mode_count);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying start mode change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.start_mode = start_mode;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change map",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.start_mode_valid = true;
			request.start_mode = start_mode;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] start mode change request denied (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			established() ? "not leader" : "not established"));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_end_game()
{
	bool result = false;

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying end game flag set",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.end_game = true;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to end game",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.end_game_valid = true;
			request.end_game = true;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] end game request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_custom_map(s_map_id const *map_id)
{
	bool result = false;

	match_assert(THIS_FILE, 2534, map_id!=NULL);
	match_assert(THIS_FILE, 2535, map_id->map_name[0]!=L'\0');

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying map change to map: %S",
				transport_secure_identifier_to_string(&m_session_id),
				map_id->map_name));

			m_session_parameters.game.campaign_id = _campaign_id_none;
			m_session_parameters.game.next_game[0].map_id = _map_id_none;
			csmemset(m_session_parameters.game.scenario_path, 0, sizeof(m_session_parameters.game.scenario_path));
			m_session_parameters.game.next_game[0].custom_map_id = *map_id;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change map",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.map_valid = true;
			request.campaign_id = _campaign_id_none;
			request.map_count = 1;
			request.map_ids[0] = _map_id_none;
			csmemcpy(&request.secure_map_ids[0], map_id, sizeof(request.secure_map_ids[0]));
			wcscpy_s(request.scenario_path, L"");
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] map change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_map(
	e_campaign_id campaign_id,
	e_map_id map_id,
	wchar_t const *scenario_path)
{
	bool result = false;

	match_assert(THIS_FILE, 2596, scenario_path!=NULL);
	match_assert(THIS_FILE, 2597, scenario_path[0]!=L'\0');
	match_assert(THIS_FILE, 2598, map_id!=_map_id_none);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying map change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.game.campaign_id = campaign_id;
			m_session_parameters.game.next_game[0].map_id = map_id;
			csstrnzcpy(m_session_parameters.game.scenario_path, scenario_path, NUMBEROF(m_session_parameters.game.scenario_path));
			csmemset(&m_session_parameters.game.next_game[0].custom_map_id, 0, sizeof(m_session_parameters.game.next_game[0].custom_map_id));
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change map",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.map_valid = true;
			request.campaign_id = campaign_id;
			request.map_count = 1;
			request.map_ids[0] = map_id;
			csstrnzcpy(request.scenario_path, scenario_path, NUMBEROF(request.scenario_path));
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] map change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_next_games(
	char const *scenario_path,
	s_network_game_description const *next_game,
	long next_game_count)
{
	bool result = false;

	match_assert(THIS_FILE, 2657, next_game!=NULL);
	match_assert(THIS_FILE, 2658, next_game_count>0);
	match_assert(THIS_FILE, 2659, next_game_count<=_countof(m_session_parameters.game.next_game));

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying next games change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.game.campaign_id = _campaign_id_none;
			if (!MultiByteToWideChar(CP_UTF8, 0, scenario_path, -1, m_session_parameters.game.scenario_path, NUMBEROF(m_session_parameters.game.scenario_path)))
			{
				match_assert(THIS_FILE, 2673, false);
			}

			csmemset(m_session_parameters.game.next_game, 0, sizeof(m_session_parameters.game.next_game));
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
			match_assert(THIS_FILE, 2690, false);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] next games change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_simulation_protocol(long simulation_protocol)
{
	bool result = false;

	match_assert(THIS_FILE, 2710, simulation_protocol>=0 && simulation_protocol<k_network_game_simulation_protocol_count);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying simulation protocol change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.game.simulation_protocol = simulation_protocol;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change simulation protocol",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.simulation_protocol_valid = true;
			request.simulation_protocol = simulation_protocol;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] simulation procotol change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_variant(s_game_variant const *game_variant)
{
	bool result = false;

	s_game_variant variant;
	if (game_variant != NULL && game_variant->game_engine_index != _game_engine_type_none)
	{
		match_assert(THIS_FILE, 2763, game_engine_variant_is_valid(game_variant));
		variant = *game_variant;
	}
	else
	{
		csmemset(&variant, 0, sizeof(variant));
	}

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying variant change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.game.next_game[0].variant = variant;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change variant",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.variant_valid = true;
			request.variant_count = 1;
			request.variants[0] = variant;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] variant change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_ui_state(s_network_ui_state const *ui_state)
{
	bool result = false;

	match_assert(THIS_FILE, 2820, ui_state!=NULL);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying ui state change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.ui_state = *ui_state;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change playlist name",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.ui_state_valid = true;
			request.ui_state = *ui_state;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] variant change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_campaign_difficulty(short campaign_difficulty)
{
	bool result = false;

	match_assert(THIS_FILE, 2870, campaign_difficulty==NONE || (campaign_difficulty>=0 && campaign_difficulty<k_campaign_difficulty_levels_count));

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying campaign difficulty change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.game.campaign_difficulty = campaign_difficulty;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending parameters-request to change campaign difficulty",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.campaign_difficulty_valid = true;
			request.campaign_difficulty = campaign_difficulty;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] campaign difficulty change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_language(e_language language)
{
	bool result = false;

	match_assert(THIS_FILE, 2920, language>=0 && language<k_language_count);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying language change [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_language_display_name(language)));

			m_session_parameters.language = language;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] parameters-request to change language [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_language_display_name(language)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.language_valid = true;
			request.language = language;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] language change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_privacy_mode(long privacy_mode)
{
	bool result = false;

	match_assert(THIS_FILE, 2973, privacy_mode>=0 && privacy_mode<k_network_game_privacy_count);

	if (established() && is_leader())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying privacy mode change",
				transport_secure_identifier_to_string(&m_session_id)));

			m_session_parameters.privacy_mode = privacy_mode;
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] parameters-request to change privacy mode",
				transport_secure_identifier_to_string(&m_session_id)));

			s_network_message_parameters_request request;
			csmemset(&request, 0, sizeof(request));
			request.session_id = m_session_id;
			request.privacy_mode_valid = true;
			request.privacy_mode = privacy_mode;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] privacy mode change request denied (not leader)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_stop_countdown_timer()
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host stopping coutdown timer",
			transport_secure_identifier_to_string(&m_session_id)));

		apply_countdown_timer(m_session_membership.leader_peer_index, false, 0, false, _network_game_countdown_delayed_reason_none, NULL);
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] round id change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_countdown_timer(
	bool countdown_running,
	long countdown_timer,
	bool countdown_locked,
	e_network_game_countdown_delayed_reason delayed_reason,
	s_player_identifier const *responsible_player)
{
	bool result = false;

	match_assert(THIS_FILE, 3050, countdown_timer>=0);

	if (established())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying countdown timer request (running=%d, timer=%d, delay=%d)",
				transport_secure_identifier_to_string(&m_session_id),
				countdown_running,
				countdown_timer,
				delayed_reason));

			apply_countdown_timer(m_local_peer_index, countdown_running, countdown_timer, countdown_locked, delayed_reason, responsible_player);
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] sending countdown-timer request (running=%d, timer=%d, delay=%d)",
				transport_secure_identifier_to_string(&m_session_id),
				countdown_running,
				countdown_timer,
				delayed_reason));

			s_network_message_countdown_timer message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.countdown_running = countdown_running;
			message.countdown_timer = countdown_timer;
			message.delayed_reason = delayed_reason;
			if (delayed_reason == _network_game_countdown_delayed_reason_player)
			{
				match_assert(THIS_FILE, 3080, responsible_player!=NULL);
				match_assert(THIS_FILE, 3081, memcmp(responsible_player, g_zero_buffer, sizeof(*responsible_player))!=0);
				message.responsible_identifier = *responsible_player;
			}
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_countdown_timer, sizeof(message), &message);
			result = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] countdown timer change request denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::leader_request_parameters_set_remote_join_data(
	s_network_session_remote_session_join_data const *remote_join_data)
{
	bool result = false;

	if (established())
	{
		if (remote_join_data == NULL || remote_session_join_data_valid(remote_join_data))
		{
			if (is_leader())
			{
				if (is_host())
				{
					NETWORK_EVENT(_network_event_level_status, (
						"session:parameters: [%s] local host applying remote join data change",
						transport_secure_identifier_to_string(&m_session_id)));

					if (remote_join_data == NULL)
					{
						m_session_parameters.remote_session_join_data_exists = false;
						csmemset(&m_session_parameters.remote_session_join_data, 0, sizeof(m_session_parameters.remote_session_join_data));
					}
					else
					{
						m_session_parameters.remote_session_join_data_exists = true;
						m_session_parameters.remote_session_join_data = *remote_join_data;
					}
					m_session_parameters.update_number++;
					result = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_status, (
						"session:parameters: [%s] sending parameters-request to change remote join data",
						transport_secure_identifier_to_string(&m_session_id)));

					s_network_message_parameters_request request;
					csmemset(&request, 0, sizeof(request));
					request.session_id = m_session_id;
					request.remote_join_data_valid = true;
					if (remote_join_data != NULL)
					{
						request.remote_join_data_exists = true;
						request.remote_join_data = *remote_join_data;
					}
					send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_parameters_request, sizeof(request), &request);
					result = true;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:parameters: [%s] remote join data change denied (not leader)",
					transport_secure_identifier_to_string(&m_session_id)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] remote join data change denied (invalid join session [%s])",
				transport_secure_identifier_to_string(&m_session_id),
				transport_secure_identifier_to_string(&remote_join_data->session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] remote join data change denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::couch_host_request_set_xsession_info(s_xsession_info const *xsession_info)
{
	bool result = false;

	if (established())
	{
		if (is_virtual_couch_host())
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:virtual-couch: [%s] local host applying virtual couch xsession info change",
					transport_secure_identifier_to_string(&m_session_id)));

				if (xsession_info == NULL)
				{
					m_virtual_couch.exists = false;
					csmemset(&m_virtual_couch.xsession_info, 0, sizeof(m_virtual_couch.xsession_info));
				}
				else
				{
					m_virtual_couch.exists = true;
					m_virtual_couch.xsession_info = *xsession_info;
				}
				m_virtual_couch.xuid_count = 0;
				csmemset(m_virtual_couch.xuids, 0, sizeof(m_virtual_couch.xuids));
				m_virtual_couch.update_number++;
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:virtual-couch: [%s] sending virtual-couch-request to change xsession info",
					transport_secure_identifier_to_string(&m_session_id)));

				s_network_message_virtual_couch_request request;
				csmemset(&request, 0, sizeof(request));
				request.session_id = m_session_id;
				if (xsession_info == NULL)
				{
					request.exists = false;
				}
				else
				{
					request.exists = true;
					request.session_info_valid = true;
					request.xsession_info = *xsession_info;
					request.xuids_valid = true;
				}
				send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_virtual_couch_request, sizeof(request), &request);
				result = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:virtual-couch: [%s] virtual couch set xsession info denied (not couch host)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:virtual-couch: [%s] virtual couch set xsession info denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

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
							"session:virtual-couch: [%s] local host applying virtual couch xuids",
							transport_secure_identifier_to_string(&m_session_id)));

						m_virtual_couch.xuid_count = xuid_count;
						csmemset(m_virtual_couch.xuids, 0, sizeof(m_virtual_couch.xuids));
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
							"session:virtual-couch: [%s] sending virtual-couch-request to change xuids",
							transport_secure_identifier_to_string(&m_session_id)));

						s_network_message_virtual_couch_request request;
						csmemset(&request, 0, sizeof(request));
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
						"session:virtual-couch: [%s] virtual couch set xuids denied (invalid xuid count)",
						transport_secure_identifier_to_string(&m_session_id)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:virtual-couch: [%s] virtual couch set xuids denied (there is no couch)",
					transport_secure_identifier_to_string(&m_session_id)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:virtual-couch: [%s] virtual couch set xuids denied (not couch host)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:virtual-couch: [%s] virtual couch set xuids denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::get_xsession_info(s_xsession_info const **xsession_info) const
{
	match_assert(THIS_FILE, 3337, xsession_info!=NULL);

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
	match_assert(THIS_FILE, 3352, xuid_count!=NULL);
	match_assert(THIS_FILE, 3353, xuids!=NULL);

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

bool c_network_session::host_set_vote_state(s_network_session_vote_state const *vote_state)
{
	bool result = false;

	if (established())
	{
		if (is_host())
		{
			if (is_dedicated())
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:vote-state: [%s] setting vote state",
					transport_secure_identifier_to_string(&m_session_id)));

				long update_number = m_vote_state.update_number + 1;
				m_vote_state = *vote_state;
				m_vote_state.update_number = update_number;
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:vote-state: [%s] set vote state denied (not dedicated server)",
					transport_secure_identifier_to_string(&m_session_id)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:vote-state: [%s] set vote state denied (not host)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:vote-state: [%s] set vote state denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_round_id(s_online_arbitration_round_id const *round_id)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying round id change",
			transport_secure_identifier_to_string(&m_session_id)));

		match_assert(THIS_FILE, 3451, 0 && "code removal in progress");
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] round id change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_remote_join_data(
	s_network_session_remote_session_join_data const *remote_join_data)
{
	bool result = false;

	if (established() && is_host())
	{
		if (remote_join_data == NULL || remote_session_join_data_valid(remote_join_data))
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying remote join data change",
				transport_secure_identifier_to_string(&m_session_id)));

			if (remote_join_data == NULL)
			{
				m_session_parameters.remote_session_join_data_exists = false;
				csmemset(&m_session_parameters.remote_session_join_data, 0, sizeof(m_session_parameters.remote_session_join_data));
			}
			else
			{
				m_session_parameters.remote_session_join_data_exists = true;
				m_session_parameters.remote_session_join_data = *remote_join_data;
			}
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] remote join data change denied (invalid join session [%s])",
				transport_secure_identifier_to_string(&m_session_id),
				transport_secure_identifier_to_string(&remote_join_data->session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] remote join data change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_maximum_player_count(long maximum_player_count)
{
	bool result = false;

	match_assert(THIS_FILE, 3519, maximum_player_count>=0&&maximum_player_count<=k_network_maximum_players_per_session);

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying maximum player count change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.maximum_player_count = maximum_player_count;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] maximum-player count change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_maximum_peer_count(long maximum_peer_count)
{
	bool result = false;

	match_assert(THIS_FILE, 3548, maximum_peer_count>=0&&maximum_peer_count<=k_network_maximum_machines_per_session);

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying maximum peer count change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.maximum_peer_count = maximum_peer_count;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] maximum-peer count change denied (not host)",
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
			"session:parameters: [%s] local host applying game instance change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.game.game_instance = game_instance;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] game instance change request denied (not host)",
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
			"session:parameters: [%s] local host clearing the end game flag",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.end_game = false;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] clearing of end game flag denied (not host)",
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
			"session:parameters: [%s] local host applying random seed change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.game.random_seed = random_seed;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] random seed change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_initial_participants(
	game_machine_options const *machines,
	game_player_options const *players)
{
	bool result = false;

	match_assert(THIS_FILE, 3660, (machines==NULL) == (players==NULL));

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying initial participants change",
			transport_secure_identifier_to_string(&m_session_id)));

		if (machines != NULL)
		{
			m_session_parameters.game.initial_participants_exist = true;
			csmemcpy(&m_session_parameters.game.initial_machines, machines, sizeof(m_session_parameters.game.initial_machines));
			csmemcpy(m_session_parameters.game.initial_players, players, sizeof(m_session_parameters.game.initial_players));
		}
		else
		{
			m_session_parameters.game.initial_participants_exist = false;
			csmemset(&m_session_parameters.game.initial_machines, 0, sizeof(m_session_parameters.game.initial_machines));
			csmemset(m_session_parameters.game.initial_players, 0, sizeof(m_session_parameters.game.initial_players));
		}
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] initial participants change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_gateway_session(
	s_transport_secure_identifier const *gateway_session_id)
{
	bool result = false;

	if (established())
	{
		if (is_host())
		{
			NETWORK_EVENT(_network_event_level_status, (
				"session:parameters: [%s] local host applying gateway session change",
				transport_secure_identifier_to_string(&m_session_id)));

			if (gateway_session_id == NULL)
			{
				m_session_parameters.gateway_session_exists = false;
			}
			else
			{
				m_session_parameters.gateway_session_exists = true;
				csmemcpy(&m_session_parameters.gateway_session_id, gateway_session_id, sizeof(m_session_parameters.gateway_session_id));
			}
			m_session_parameters.update_number++;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] gateway session change request denied (not the host)",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] gateway session change request denied (not established)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_voice_repeater_index(long voice_repeater_peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 3744, IN_RANGE(voice_repeater_peer_index, 0, k_network_maximum_players_per_session-1) || (voice_repeater_peer_index == NONE));

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying voice repeater change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.voice_repeater_peer_index = voice_repeater_peer_index;
		m_session_parameters.update_number++;
	}

	return result;
}

bool c_network_session::host_parameters_set_text_chat_repeater_index(long text_chat_repeater_peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 3769, IN_RANGE(text_chat_repeater_peer_index, 0, k_network_maximum_players_per_session-1) || (text_chat_repeater_peer_index == NONE));

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] local host applying text chat repeater change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.text_chat_repeater_peer_index = text_chat_repeater_peer_index;
		m_session_parameters.update_number++;
	}

	return result;
}

bool c_network_session::join_allowed_by_privacy() const
{
	bool allowed_by_privacy = false;

	match_assert(THIS_FILE, 3796, established() && is_host());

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
		match_unreachable(THIS_FILE, 3827);
		break;
	}

	return allowed_by_privacy;
}

bool c_network_session::remote_session_join_data_valid(
	s_network_session_remote_session_join_data const *remote_join_data) const
{
	bool result = true;

	if (!disconnected() && remote_join_data != NULL)
	{
		if (csmemcmp(&remote_join_data->session_id, &m_session_id, sizeof(m_session_id)) == 0)
		{
			result = false;
		}
	}

	return result;
}

bool c_network_session::join_accept(
	s_transport_secure_nonce const *join_nonce,
	s_transport_secure_address const *joining_machine_address,
	long joining_player_count,
	s_player_identifier const *joining_player_ids,
	long const *joining_player_skill_levels,
	bool create_player_reservations,
	long player_reservation_timeout_msec,
	s_transport_secure_nonce const *party_nonce,
	long *refuse_reason)
{
	long ignore_join_request = false;
	long existing_machine_peer_index = NONE;
	bool existing_machine_new_secure_address = false;
	bool success = true;

	match_assert(THIS_FILE, 3852, joining_player_count>=0 && joining_player_count<=k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 3853, join_nonce);
	match_assert(THIS_FILE, 3854, joining_machine_address);
	match_assert(THIS_FILE, 3855, refuse_reason);
	match_assert(THIS_FILE, 3858, established() && is_host());
	match_assert(THIS_FILE, 3859, !membership_is_locked());
	match_assert(THIS_FILE, 3862, join_allowed_by_privacy());
	match_assert(THIS_FILE, 3863, peer_is_member(joining_machine_address)||(!session_is_full(1, joining_player_count) && player_space_is_available(joining_player_count, create_player_reservations, joining_player_ids)));
	match_assert(THIS_FILE, 3864, joining_player_ids!=NULL);

	long joining_observer_channel_index = NONE;
	{
		s_transport_unique_identifier machine_unique_identifier;
		transport_secure_address_extract_identifier(joining_machine_address, &machine_unique_identifier);
		existing_machine_peer_index = get_peer_from_unique_identifier(&machine_unique_identifier);
	}

	if (existing_machine_peer_index == NONE)
	{
		joining_observer_channel_index = m_observer->observer_channel_request(observer_owner(), joining_machine_address);
		if (joining_observer_channel_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:join: [%s] host failed to create observer for new machine at [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				transport_secure_address_get_string(joining_machine_address)));
			success = false;
			*refuse_reason = _network_join_refuse_reason_too_many_observers;
		}
	}
	else
	{
		s_local_session_peer *local_peer = get_local_peer(existing_machine_peer_index);
		if (!local_peer->is_remote_peer)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:join: [%s] machine tried to join with host's local secure address",
				transport_secure_identifier_to_string(&m_session_id)));
			success = false;
			*refuse_reason = _network_join_refuse_reason_address_invalid;
		}
		else if (transport_secure_address_compare(&m_session_membership.peers[existing_machine_peer_index].secure_address, joining_machine_address))
		{
			long elapsed = network_time_since(local_peer->last_message_timestamp);
			if (!m_session_membership.peers[existing_machine_peer_index].peer_in_session && elapsed < g_network_configuration.session.host_rejoin_accept_timeout_msec)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:join: [%s] session join for existing peer [%s] ignoring duplicate request [%dmsec<%dmsec]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(existing_machine_peer_index),
					elapsed,
					g_network_configuration.session.host_rejoin_accept_timeout_msec));
				ignore_join_request = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:join: [%s] session join for existing peer [%s] evicting %s peer [%dmsec<%dmsec]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(existing_machine_peer_index),
					m_session_membership.peers[existing_machine_peer_index].peer_in_session ? "in-session" : "not-in-session",
					elapsed,
					g_network_configuration.session.host_rejoin_accept_timeout_msec));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: [%s] session join address [%s] != existing peer [%s] secure address [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				transport_secure_address_get_string(joining_machine_address),
				get_peer_description(existing_machine_peer_index),
				transport_secure_address_get_string(&m_session_membership.peers[existing_machine_peer_index].secure_address)));
			existing_machine_new_secure_address = true;
		}
	}

	if (success)
	{
		if (ignore_join_request)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:join: [%s] '%s' session ignoring duplicate join of %d users from [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_type_string(m_session_type),
				joining_player_count,
				transport_secure_address_get_string(joining_machine_address)));
		}
		else
		{
			if (existing_machine_peer_index != NONE)
			{
				s_local_session_peer *local_peer = get_local_peer(existing_machine_peer_index);
				match_assert(THIS_FILE, 3967, local_peer->is_remote_peer);
				match_assert(THIS_FILE, 3968, local_peer->observer_channel_index!=NONE);
				long existing_observer_channel_index = local_peer->observer_channel_index;
				match_assert(THIS_FILE, 3970, existing_observer_channel_index!=NONE);

				NETWORK_EVENT(_network_event_level_message, (
					"session:join: [%s] '%s' session evicting existing peer [%s] for new join at [%s] (%s secure address)",
					transport_secure_identifier_to_string(&m_session_id),
					get_type_string(m_session_type),
					get_peer_description(existing_machine_peer_index),
					transport_secure_address_get_string(joining_machine_address),
					existing_machine_new_secure_address ? "new" : "old"));

				session_membership_remove_peer_internal(existing_machine_peer_index);
				joining_observer_channel_index = m_observer->observer_channel_request(observer_owner(), joining_machine_address);
				match_assert(THIS_FILE, 3987, existing_machine_new_secure_address || joining_observer_channel_index==existing_observer_channel_index);

				if (joining_observer_channel_index == NONE)
				{
					match_assert(THIS_FILE, 3991, existing_machine_new_secure_address);
					NETWORK_EVENT(_network_event_level_message, (
						"session:join: [%s] failed to get observer channel when joining an existing machine at new secure address, failing join",
						transport_secure_identifier_to_string(&m_session_id)));
					success = false;
					*refuse_reason = _network_join_refuse_reason_too_many_observers;
				}
				else
				{
					m_observer->observer_channel_reset(observer_owner(), joining_observer_channel_index);
				}
			}

			if (success)
			{
				match_assert(THIS_FILE, 4007, m_session_membership.peer_count<k_network_maximum_machines_per_session);
				match_assert(THIS_FILE, 4008, m_session_membership.peer_count<m_session_parameters.maximum_peer_count);

				if (create_player_reservations)
				{
					for (long player_index = 0; player_index < joining_player_count; player_index++)
					{
						s_network_session_player_reservation *existing_reservation;
						if (find_reservation(&joining_player_ids[player_index], &existing_reservation))
						{
							NETWORK_EVENT(_network_event_level_message, (
								"session:join: [%s] found pre-existing player reservation for player %s, removing old reservation",
								transport_secure_identifier_to_string(&m_session_id),
								player_identifier_get_string(&existing_reservation->player_identifier)));
							remove_player_reservation(&joining_player_ids[player_index]);
						}
						add_player_reservation(
							player_reservation_timeout_msec,
							&joining_player_ids[player_index],
							joining_player_skill_levels[player_index],
							party_nonce);
					}
				}

				session_membership_add_peer(
					m_session_membership.peer_count,
					joining_machine_address,
					true,
					joining_observer_channel_index,
					party_nonce);
				m_observer->observer_channel_initiate_connection(observer_owner(), joining_observer_channel_index);
				verify_membership();
				verify_local_state();
				m_session_membership.update_number++;
				m_local_session_membership_update_number++;

				NETWORK_EVENT(_network_event_level_message, (
					"session:join: [%s] '%s' session accepted a new machine with %d users",
					transport_secure_identifier_to_string(&m_session_id),
					get_type_string(m_session_type),
					joining_player_count));
			}
		}
	}

	return success;
}

bool c_network_session::join_abort(
	transport_address const *incoming_address,
	s_transport_secure_nonce const *join_nonce)
{
	bool handled = false;

	match_assert(THIS_FILE, 4070, incoming_address);
	match_assert(THIS_FILE, 4071, established());
	match_assert(THIS_FILE, 4072, is_host());

	long peer_index = get_peer_from_incoming_address(incoming_address);
	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] join-abort received from peer [%s] already in our session",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		handled = handle_leave_internal(peer_index);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] join-abort received from [%s] that is not a peer in our session",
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
		match_assert(THIS_FILE, 4104, transport_address_valid(&m_local_state_data.peer_joining.join_usable_address));
		waiting_for_connection = transport_address_equivalent(incoming_address, &m_local_state_data.peer_joining.join_usable_address, false);
	}

	return waiting_for_connection;
}

void c_network_session::host_connection_refused(transport_address const *incoming_address)
{
	if (waiting_for_host_connection(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:join: [%s] host connection refused, aborting join",
			transport_secure_identifier_to_string(&m_session_id)));

		match_assert(THIS_FILE, 4121, current_local_state()==_network_session_state_peer_joining);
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
		match_assert(THIS_FILE, 4144, transport_address_valid(&m_local_state_data.peer_join_abort.join_usable_address));
		join_abort = transport_address_equivalent(incoming_address, &m_local_state_data.peer_join_abort.join_usable_address, false);
	}

	return join_abort;
}

void c_network_session::join_abort_successful(transport_address const *incoming_address)
{
	if (current_local_state() == _network_session_state_peer_join_abort)
	{
		match_assert(THIS_FILE, 4157, transport_address_valid(&m_local_state_data.peer_join_abort.join_usable_address));

		if (transport_address_equivalent(incoming_address, &m_local_state_data.peer_join_abort.join_usable_address, false))
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:join: [%s] join-abort-refusal received, join is now aborted",
				transport_secure_identifier_to_string(&m_session_id)));

			disconnect();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:join: [%s] join-abort-refusal received from an incorrect source (%s)",
				transport_secure_identifier_to_string(&m_session_id),
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:join: [%s] join-abort-refusal received but not trying to abort a join",
			transport_secure_identifier_to_string(&m_session_id)));
	}
}

bool c_network_session::force_disconnect_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = get_peer_from_secure_address(secure_address);
	bool peer_left = false;

	match_assert(THIS_FILE, 4189, is_host());

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		if (!membership_is_locked())
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:membership: [%s] force_disconnect_peer: disconnecting peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			session_membership_disband_peer(peer_index);
			peer_left = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:membership: [%s] force_disconnect_peer: session membership is locked (state %s), ignoring disconnect of peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_state_string(),
				get_peer_description(peer_index)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] force_disconnect_peer: peer [%s] is invalid (does not exist, or local peer)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));
	}

	return peer_left;
}

bool c_network_session::handle_leave_internal(long peer_index)
{
	bool left_successfully = false;

	match_assert(THIS_FILE, 4225, is_host());
	match_assert(THIS_FILE, 4226, established());
	match_assert(THIS_FILE, 4228, peer_index!=NONE);
	match_assert(THIS_FILE, 4229, peer_index!=m_local_peer_index);

	if (!membership_is_locked())
	{
		s_transport_secure_nonce party_nonce = m_session_membership.peers[peer_index].party_nonce;

		NETWORK_EVENT(_network_event_level_message, (
			"session:membership: %s leave-request accepted for peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		s_local_session_peer *local_peer = get_local_peer(peer_index);
		match_assert(THIS_FILE, 4242, local_peer->is_remote_peer);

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
			"session:membership: [%s] leave-request from peer [%s] denied, session membership is locked (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index),
			get_state_string()));
	}

	return left_successfully;
}

bool c_network_session::handle_leave_request(transport_address const *incoming_address)
{
	long peer_index = get_peer_from_incoming_address(incoming_address);
	bool left_successfully = false;

	match_assert(THIS_FILE, 4290, is_host());

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:membership: [%s] leave-request received from peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		left_successfully = handle_leave_internal(peer_index);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] leave-request received from an incorrect peer [%s] (invalid or local)",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));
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
				"session:membership: [%s] leave-acknowledgement received, leave is now complete",
				transport_secure_identifier_to_string(&m_session_id)));

			disconnect();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:membership: [%s] leave-acknowledgement received from invalid source '%s' (peer [%s] != host [%s])",
				transport_secure_identifier_to_string(&m_session_id),
				transport_address_get_string(incoming_address),
				get_peer_description(peer_index),
				get_peer_description(m_session_host_peer_index)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] leave-acknowledgement received but not trying to leave (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}
}

void c_network_session::apply_peer_properties_update(
	s_network_session_peer_properties *properties,
	s_network_message_membership_update_peer_properties const *update_data) const
{
	match_assert(THIS_FILE, 4348, properties);
	match_assert(THIS_FILE, 4349, update_data);

	if (update_data->peer_name_updated)
	{
		ustrnzcpy(properties->peer_name, update_data->peer_name, NUMBEROF(properties->peer_name));
		ustrnzcpy(properties->peer_session_name, update_data->peer_session_name, NUMBEROF(properties->peer_session_name));
	}

	if (update_data->peer_map_updated)
	{
		properties->peer_map_status = update_data->peer_map_status;
		properties->peer_map_progress_percentage = update_data->peer_map_progress_percentage;
	}

	if (update_data->peer_connection_updated)
	{
		properties->estimated_downstream_bandwidth_bps = update_data->estimated_downstream_bandwidth_bps;
		properties->estimated_upstream_bandwidth_bps = update_data->estimated_upstream_bandwidth_bps;
		properties->nat_type = update_data->nat_type;
		csmemcpy(&properties->connectivity, &update_data->connectivity, sizeof(properties->connectivity));
	}
}

bool c_network_session::handle_membership_update(s_network_message_membership_update const *message)
{
	bool critical_failure = false;
	bool success = false;
	s_network_session_membership previous_membership;
	s_local_session_peer old_local_peers[k_network_maximum_machines_per_session];

	match_assert(THIS_FILE, 4384, (established() || peer_joining()) && !is_host());
	match_assert(THIS_FILE, 4385, !m_session_membership_invalid);

	if (message->incremental_update_number == NONE ||
		message->incremental_update_number == m_session_membership.update_number)
	{
		previous_membership = m_session_membership;
		csmemcpy(&previous_membership, &m_session_membership, sizeof(previous_membership));
		csmemcpy(old_local_peers, m_local_peer_state, sizeof(old_local_peers));
		m_session_membership.update_number = message->update_number;
		m_local_session_membership_update_number++;
		success = true;
		critical_failure = true;

		match_assert(THIS_FILE, 4411, message->incremental_update_number==NONE || message->incremental_update_number==previous_membership.update_number);

		long peer_update_index;
		dword added_peer_flags = 0;
		dword move_target_peer_flags = 0;
		dword move_source_peer_flags = 0;
		dword removed_peer_flags = 0;
		dword unchanged_peer_flags = 0;
		long old_to_new_peer_indices[k_network_maximum_machines_per_session];
		csmemset(old_to_new_peer_indices, NONE, sizeof(old_to_new_peer_indices));

		if (message->incremental_update_number != NONE)
		{
			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				old_to_new_peer_indices[peer_index] = peer_index;
			}
		}

		match_assert(THIS_FILE, 4443, message->peer_update_count>=0 && message->peer_update_count<2*k_network_maximum_machines_per_session);

		for (peer_update_index = 0; success && peer_update_index < message->peer_update_count; peer_update_index++)
		{
			bool valid = false;
			s_network_message_membership_update_peer const *update_data = &message->peer_updates[peer_update_index];

			if (update_data->old_peer_index == NONE)
			{
				if (update_data->new_peer_index >= 0 &&
					update_data->new_peer_index < k_network_maximum_machines_per_session &&
					update_data->peer_properties_updated)
				{
					valid = true;
				}
			}
			else if (update_data->new_peer_index == NONE)
			{
				if (message->incremental_update_number != NONE &&
					update_data->old_peer_index >= 0 &&
					update_data->old_peer_index < previous_membership.peer_count &&
					!update_data->peer_properties_updated)
				{
					s_network_session_peer const *previous_peer = &previous_membership.peers[update_data->old_peer_index];
					if (transport_secure_address_compare(&previous_peer->secure_address, &update_data->peer_address) &&
						old_to_new_peer_indices[update_data->old_peer_index] == update_data->old_peer_index)
					{
						old_to_new_peer_indices[update_data->old_peer_index] = NONE;
						valid = true;
					}
				}
			}
			else if (message->incremental_update_number != NONE &&
				update_data->old_peer_index >= 0 &&
				update_data->old_peer_index < previous_membership.peer_count &&
				update_data->new_peer_index >= 0 &&
				update_data->new_peer_index < k_network_maximum_machines_per_session)
			{
				s_network_session_peer const *previous_peer = &previous_membership.peers[update_data->old_peer_index];
				if (transport_secure_address_compare(&previous_peer->secure_address, &update_data->peer_address) &&
					old_to_new_peer_indices[update_data->old_peer_index] == update_data->old_peer_index)
				{
					old_to_new_peer_indices[update_data->old_peer_index] = update_data->new_peer_index;
					valid = true;
				}
			}

			if (!valid)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] membership-update index [#%d] (old/new peer [#%d]/[#%d]) is invalid",
					transport_secure_identifier_to_string(&m_session_id),
					peer_update_index,
					update_data->old_peer_index,
					update_data->new_peer_index));
				success = false;
				break;
			}
		}

		if (success)
		{
			if (message->incremental_update_number != NONE)
			{
				unchanged_peer_flags = (dword)MASK(previous_membership.peer_count);
			}

			match_assert(THIS_FILE, 4520, message->peer_update_count>=0 && message->peer_update_count<2*k_network_maximum_machines_per_session);

			for (peer_update_index = 0; success && peer_update_index < message->peer_update_count; peer_update_index++)
			{
				s_network_message_membership_update_peer const *update_data = &message->peer_updates[peer_update_index];
				bool valid = false;

				if (update_data->old_peer_index == NONE)
				{
					if (update_data->new_peer_index >= 0 &&
						update_data->new_peer_index < k_network_maximum_machines_per_session &&
						update_data->peer_properties_updated)
					{
						s_network_session_peer *peer = &m_session_membership.peers[update_data->new_peer_index];
						bool peer_collision = false;
						if (message->incremental_update_number != NONE)
						{
							for (long test_peer_index = 0; test_peer_index < previous_membership.peer_count; test_peer_index++)
							{
								if (old_to_new_peer_indices[test_peer_index] == update_data->new_peer_index)
								{
									peer_collision = true;
								}
							}
						}
						if (!peer_collision)
						{
							csmemset(peer, 0, sizeof(*peer));
							peer->peer_in_session = update_data->peer_in_session;
							peer->secure_address = update_data->peer_address;
							csmemset(peer->user_player_indices, NONE, sizeof(peer->user_player_indices));
							apply_peer_properties_update(&peer->properties, &update_data->properties_update);
							SET_BIT(added_peer_flags, update_data->new_peer_index, true);
							valid = true;
						}
					}
				}
				else if (update_data->new_peer_index == NONE)
				{
					if (message->incremental_update_number != NONE &&
						update_data->old_peer_index >= 0 &&
						update_data->old_peer_index < previous_membership.peer_count &&
						!update_data->peer_properties_updated)
					{
						s_network_session_peer const *previous_peer = &previous_membership.peers[update_data->old_peer_index];
						if (transport_secure_address_compare(&previous_peer->secure_address, &update_data->peer_address))
						{
							match_assert(THIS_FILE, 4577, old_to_new_peer_indices[update_data->old_peer_index]==NONE);
							SET_BIT(removed_peer_flags, update_data->old_peer_index, true);
							SET_BIT(unchanged_peer_flags, update_data->old_peer_index, false);
							valid = true;
						}
					}
				}
				else if (message->incremental_update_number != NONE &&
					update_data->old_peer_index >= 0 &&
					update_data->old_peer_index < previous_membership.peer_count &&
					update_data->new_peer_index >= 0 &&
					update_data->new_peer_index < k_network_maximum_machines_per_session)
				{
					s_network_session_peer const *previous_peer = &previous_membership.peers[update_data->old_peer_index];
					if (transport_secure_address_compare(&previous_peer->secure_address, &update_data->peer_address))
					{
						s_network_session_peer *new_peer = &m_session_membership.peers[update_data->new_peer_index];

						if (update_data->old_peer_index != update_data->new_peer_index)
						{
							*new_peer = *previous_peer;
						}

						if (update_data->peer_properties_updated)
						{
							new_peer->peer_in_session = update_data->peer_in_session;
							apply_peer_properties_update(&new_peer->properties, &update_data->properties_update);
						}

						if (update_data->old_peer_index != update_data->new_peer_index)
						{
							match_assert(THIS_FILE, 4614, old_to_new_peer_indices[update_data->old_peer_index]==update_data->new_peer_index);
							old_to_new_peer_indices[update_data->old_peer_index] = update_data->new_peer_index;
							SET_BIT(move_target_peer_flags, update_data->new_peer_index, true);
							SET_BIT(move_source_peer_flags, update_data->old_peer_index, true);
							SET_BIT(unchanged_peer_flags, update_data->old_peer_index, false);
						}

						valid = update_data->peer_properties_updated || (update_data->old_peer_index != update_data->new_peer_index);
					}
				}

				if (!valid)
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:membership: [%s] membership-update index [#%d] (peer [#%d]/[#%d] %s) is invalid",
						transport_secure_identifier_to_string(&m_session_id),
						peer_update_index,
						update_data->old_peer_index,
						update_data->new_peer_index,
						update_data->peer_properties_updated ? "with-properties" : "no-properties"));
					success = false;
					break;
				}
			}
		}

		if (success)
		{
			if (message->incremental_update_number == NONE)
			{
				if (added_peer_flags == (dword)MASK(message->peer_update_count))
				{
					match_assert(THIS_FILE, 4653, removed_peer_flags==0);
					match_assert(THIS_FILE, 4654, move_source_peer_flags==0);
					match_assert(THIS_FILE, 4655, move_target_peer_flags==0);
					match_assert(THIS_FILE, 4656, unchanged_peer_flags==0);

					m_session_membership.peer_count = message->peer_update_count;

					for (long peer_index = 0; peer_index < previous_membership.peer_count; peer_index++)
					{
						match_assert(THIS_FILE, 4663, old_to_new_peer_indices[peer_index]==NONE);

						for (long test_peer_index = 0; test_peer_index < m_session_membership.peer_count; test_peer_index++)
						{
							if (transport_secure_address_compare(
									&previous_membership.peers[peer_index].secure_address,
									&m_session_membership.peers[test_peer_index].secure_address))
							{
								match_vassert(THIS_FILE, 4674, old_to_new_peer_indices[peer_index]==NONE, "c_network_session::handle_membership_update: duplicate peer addresses!");
								old_to_new_peer_indices[peer_index] = test_peer_index;
							}
						}

						if (old_to_new_peer_indices[peer_index] == NONE)
						{
							SET_BIT(removed_peer_flags, peer_index, true);
						}
						else if (old_to_new_peer_indices[peer_index] == peer_index)
						{
							SET_BIT(added_peer_flags, peer_index, false);
							SET_BIT(unchanged_peer_flags, peer_index, true);
						}
						else
						{
							match_assert(THIS_FILE, 4696, old_to_new_peer_indices[peer_index]>=0 && old_to_new_peer_indices[peer_index]<m_session_membership.peer_count);
							match_assert(THIS_FILE, 4697, TEST_BIT(added_peer_flags, old_to_new_peer_indices[peer_index]));
							match_assert(THIS_FILE, 4698, !TEST_BIT(unchanged_peer_flags, old_to_new_peer_indices[peer_index]));
							SET_BIT(move_source_peer_flags, peer_index, true);
							SET_BIT(move_target_peer_flags, old_to_new_peer_indices[peer_index], true);
							SET_BIT(added_peer_flags, old_to_new_peer_indices[peer_index], false);
						}
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:membership: [%s] membership-update post-update peers not all added (peer added mask [0x%08x], expected [0x%08x])",
						transport_secure_identifier_to_string(&m_session_id),
						added_peer_flags,
						(dword)MASK(message->peer_update_count)));
					success = false;
				}
			}
			else
			{
				long peer_index;
				dword peer_valid_mask = added_peer_flags | move_target_peer_flags | unchanged_peer_flags;
				long first_invalid_peer_index = NONE;

				for (peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
				{
					if (TEST_BIT(peer_valid_mask, peer_index))
					{
						if (first_invalid_peer_index != NONE)
						{
							NETWORK_EVENT(_network_event_level_error, (
								"session:membership: [%s] membership-update post-incremental-update non-contiguous results (peer valid mask [0x%08x], invalid at [#%d] and [#%d])",
								transport_secure_identifier_to_string(&m_session_id),
								peer_valid_mask,
								first_invalid_peer_index,
								peer_index));
							success = false;
							break;
						}
					}
					else if (first_invalid_peer_index == NONE)
					{
						first_invalid_peer_index = peer_index;
					}
				}

				m_session_membership.peer_count = (first_invalid_peer_index == NONE) ? k_network_maximum_machines_per_session : first_invalid_peer_index;
			}
		}

		long new_to_old_peer_indices[k_network_maximum_machines_per_session];

		if (success)
		{
			long peer_index;
			csmemset(new_to_old_peer_indices, NONE, sizeof(new_to_old_peer_indices));

			match_assert(THIS_FILE, 4758, (unchanged_peer_flags|removed_peer_flags|move_source_peer_flags)==(dword)MASK(previous_membership.peer_count));
			match_assert(THIS_FILE, 4761, (unchanged_peer_flags&removed_peer_flags)==0);
			match_assert(THIS_FILE, 4762, (unchanged_peer_flags&move_source_peer_flags)==0);
			match_assert(THIS_FILE, 4763, (removed_peer_flags&move_source_peer_flags)==0);

			for (peer_index = 0; peer_index < previous_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(removed_peer_flags, peer_index))
				{
					match_assert(THIS_FILE, 4770, old_to_new_peer_indices[peer_index]==NONE);
				}
				else
				{
					match_assert(THIS_FILE, 4774, old_to_new_peer_indices[peer_index]>=0 && old_to_new_peer_indices[peer_index]<m_session_membership.peer_count);
					match_assert(THIS_FILE, 4775, !TEST_BIT(added_peer_flags, old_to_new_peer_indices[peer_index]));
					match_assert(THIS_FILE, 4776, new_to_old_peer_indices[old_to_new_peer_indices[peer_index]]==NONE);
					new_to_old_peer_indices[old_to_new_peer_indices[peer_index]] = peer_index;
				}
			}

			match_assert(THIS_FILE, 4782, (unchanged_peer_flags|added_peer_flags|move_target_peer_flags)==(dword)MASK(m_session_membership.peer_count));
			match_assert(THIS_FILE, 4785, (unchanged_peer_flags&added_peer_flags)==0);
			match_assert(THIS_FILE, 4786, (unchanged_peer_flags&move_target_peer_flags)==0);
			match_assert(THIS_FILE, 4787, (added_peer_flags&move_target_peer_flags)==0);

			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(added_peer_flags, peer_index))
				{
					match_assert(THIS_FILE, 4794, new_to_old_peer_indices[peer_index]==NONE);
				}
				else if (TEST_BIT(move_target_peer_flags, peer_index))
				{
					match_assert(THIS_FILE, 4798, new_to_old_peer_indices[peer_index]>=0 && new_to_old_peer_indices[peer_index]<previous_membership.peer_count);
					match_assert(THIS_FILE, 4799, !TEST_BIT(removed_peer_flags, new_to_old_peer_indices[peer_index]));
					match_assert(THIS_FILE, 4800, old_to_new_peer_indices[new_to_old_peer_indices[peer_index]]==peer_index);
				}
			}
		}

		if (success)
		{
			long peer_index;
			for (peer_index = 0; peer_index < previous_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(removed_peer_flags, peer_index))
				{
					disconnect_local_peer(peer_index);
				}
			}

			csmemset(m_local_peer_state, 0, sizeof(m_local_peer_state));

			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (new_to_old_peer_indices[peer_index] != NONE)
				{
					match_assert(THIS_FILE, 4830, new_to_old_peer_indices[peer_index]>=0 && new_to_old_peer_indices[peer_index]<previous_membership.peer_count);
					csmemcpy(
						&m_local_peer_state[peer_index],
						&old_local_peers[new_to_old_peer_indices[peer_index]],
						sizeof(m_local_peer_state[peer_index]));
				}
				else
				{
					match_assert(THIS_FILE, 4839, TEST_BIT(added_peer_flags, peer_index));
					csmemset(&m_local_peer_state[peer_index], 0, sizeof(m_local_peer_state[peer_index]));
					long observer_channel_index = m_observer->observer_channel_request(
						observer_owner(),
						&m_session_membership.peers[peer_index].secure_address);
					if (observer_channel_index != NONE)
					{
						create_local_peer(peer_index, true, observer_channel_index);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, (
							"session:membership: [%s] membership-update can't create observer for new peer [#%d] [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							peer_index,
							transport_secure_address_get_string(&m_session_membership.peers[peer_index].secure_address)));
						success = false;
					}
				}
			}
		}

		if (success)
		{
			match_assert(THIS_FILE, 4867, m_session_host_peer_index>=0 && m_session_host_peer_index<previous_membership.peer_count);
			if (old_to_new_peer_indices[m_session_host_peer_index] == NONE)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] membership-update incorrectly deleted host peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					m_session_host_peer_index));
				success = false;
			}
			else
			{
				m_session_host_peer_index = old_to_new_peer_indices[m_session_host_peer_index];
				match_assert(THIS_FILE, 4877, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
			}

			match_assert(THIS_FILE, 4881, m_local_peer_index>=0 && m_local_peer_index<previous_membership.peer_count);
			if (old_to_new_peer_indices[m_local_peer_index] == NONE)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] membership-update incorrectly deleted local peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					m_local_peer_index));
				success = false;
			}
			else
			{
				m_local_peer_index = old_to_new_peer_indices[m_local_peer_index];
				match_assert(THIS_FILE, 4891, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
			}

			if (message->incremental_update_number == NONE)
			{
				/* a complete update has all players */
			}
			else
			{
				for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
				{
					if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
					{
						s_network_session_player *player = &m_session_membership.players[player_index];
						match_assert(THIS_FILE, 4911, player->peer_index>=0 && player->peer_index<previous_membership.peer_count);
						match_assert(THIS_FILE, 4912, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
						match_assert(THIS_FILE, 4913, previous_membership.peers[player->peer_index].user_player_indices[player->peer_user_index]==player_index);

						if (old_to_new_peer_indices[player->peer_index] == NONE)
						{
							match_assert(THIS_FILE, 4918, m_session_membership.player_count>0);
							SET_BIT(m_session_membership.player_valid_flags, player_index, false);
							m_session_membership.player_count--;
						}
						else
						{
							player->peer_index = old_to_new_peer_indices[player->peer_index];
							match_assert(THIS_FILE, 4927, player->peer_index>=0 && player->peer_index<m_session_membership.peer_count);
							match_assert(THIS_FILE, 4928, m_session_membership.peers[player->peer_index].user_player_indices[player->peer_user_index]==player_index);
						}
					}
				}
			}
		}

		if (success && message->incremental_update_number == NONE)
		{
			if (message->server_xuid_valid)
			{
				m_session_membership.server_xuid = message->server_xuid;
			}
			else
			{
				csmemset(&m_session_membership.server_xuid, 0, sizeof(m_session_membership.server_xuid));
			}
		}

		if (success)
		{
			if (message->incremental_update_number == NONE && !message->leader_updated)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] membership-update was a full update but didn't specify leader",
					transport_secure_identifier_to_string(&m_session_id)));
				success = false;
			}
			else if (message->leader_updated)
			{
				if (message->leader_peer_index >= 0 && message->leader_peer_index < m_session_membership.peer_count)
				{
					m_session_membership.leader_peer_index = message->leader_peer_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:membership: [%s] membership-update specified leader peer [#%d] outside range [0,%d-1]",
						transport_secure_identifier_to_string(&m_session_id),
						message->leader_peer_index,
						m_session_membership.peer_count));
					success = false;
				}
			}
		}

		if (success)
		{
			if (message->incremental_update_number == NONE && !message->virtual_couch_host_updated)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] membership-update was a full update but didn't specify virtual couch host",
					transport_secure_identifier_to_string(&m_session_id)));
				success = false;
			}
			else if (message->virtual_couch_host_updated)
			{
				if (message->virtual_couch_host_peer_index >= 0 && message->virtual_couch_host_peer_index < m_session_membership.peer_count)
				{
					m_session_membership.virtual_couch_host_peer_index = message->virtual_couch_host_peer_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:membership: [%s] membership-update specified virtual couch host peer [#%d] outside range [0,%d-1]",
						transport_secure_identifier_to_string(&m_session_id),
						message->virtual_couch_host_peer_index,
						m_session_membership.peer_count));
					success = false;
				}
			}
		}

		if (success)
		{
			long player_update_index;
			if (message->incremental_update_number == NONE)
			{
				m_session_membership.player_count = 0;
				m_session_membership.player_valid_flags = 0;
				for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
				{
					s_network_session_peer *peer = &m_session_membership.peers[peer_index];
					csmemset(peer->user_player_indices, NONE, sizeof(peer->user_player_indices));
					peer->player_count = 0;
				}
			}

			match_assert(THIS_FILE, 5030, message->player_update_count>=0 && message->player_update_count<2*k_network_maximum_players_per_session);

			for (player_update_index = 0; success && player_update_index < message->player_update_count; player_update_index++)
			{
				s_network_message_membership_update_player const *update_data = &message->player_updates[player_update_index];
				if (update_data->player_index >= 0 && update_data->player_index < k_network_maximum_players_per_session)
				{
					switch (update_data->player_update_type)
					{
					case _network_player_update_type_clear:
						if (TEST_BIT(m_session_membership.player_valid_flags, update_data->player_index))
						{
							session_membership_remove_player_internal(update_data->player_index);
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, (
								"session:membership: [%s] membership-update player update [#%d] tried to remove unused player [#%d]",
								transport_secure_identifier_to_string(&m_session_id),
								player_update_index,
								update_data->player_index));
							success = false;
						}
						break;

					case _network_player_update_type_set:
						if (!TEST_BIT(m_session_membership.player_valid_flags, update_data->player_index))
						{
							if (update_data->peer_index >= 0 &&
								update_data->peer_index < m_session_membership.peer_count &&
								update_data->peer_user_index >= 0 &&
								update_data->peer_user_index < k_number_of_users)
							{
								if (m_session_membership.peers[update_data->peer_index].user_player_indices[update_data->peer_user_index] == NONE)
								{
									long existing_player_index = get_player_from_identifier(&update_data->player_identifier);
									if (existing_player_index == NONE)
									{
										session_membership_add_player_internal(
											update_data->player_index,
											update_data->peer_index,
											update_data->peer_user_index,
											&update_data->player_identifier,
											update_data->player_flags);
									}
									else
									{
										s_network_session_player *existing_player = get_player(existing_player_index);
										NETWORK_EVENT(_network_event_level_error, (
											"session:membership: [%s] membership-update player update [#%d] new player [#%d] peer/user [#%d]/[#%d] identifier collision with player [#%d] peer/user [#%d]/[#%d]",
											transport_secure_identifier_to_string(&m_session_id),
											player_update_index,
											update_data->player_index,
											update_data->peer_index,
											update_data->peer_user_index,
											existing_player_index,
											existing_player->peer_index,
											existing_player->peer_user_index));
										success = false;
									}
								}
								else
								{
									NETWORK_EVENT(_network_event_level_error, (
										"session:membership: [%s] membership-update player-update [#%d] tried to add new player [#%d] at peer/user [#%d]/[#%d] on top of player [#%d]",
										transport_secure_identifier_to_string(&m_session_id),
										player_update_index,
										update_data->player_index,
										update_data->peer_index,
										update_data->peer_user_index,
										m_session_membership.peers[update_data->peer_index].user_player_indices[update_data->peer_user_index]));
									success = false;
								}
							}
							else
							{
								NETWORK_EVENT(_network_event_level_error, (
									"session:membership: [%s] membership-update player-update [#%d] adding player at invalid peer/user [#%d]/[#%d] (peer count %d)",
									transport_secure_identifier_to_string(&m_session_id),
									player_update_index,
									update_data->player_index,
									update_data->peer_index,
									update_data->peer_user_index,
									m_session_membership.peer_count));
								success = false;
							}
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, (
								"session:membership: [%s] membership-update player-update [#%d] tried to overwrite in-use player [#%d]",
								transport_secure_identifier_to_string(&m_session_id),
								player_update_index,
								update_data->player_index));
							success = false;
						}
						if (success)
						{
							/* go on with the properties */
						}
						else
						{
							break;
						}

					case _network_player_update_type_update:
						if (TEST_BIT(m_session_membership.player_valid_flags, update_data->player_index))
						{
							s_network_session_player *player = get_player(update_data->player_index);
							player->controller_index = update_data->controller_index;
							csmemcpy(&player->desired_player_data, &update_data->desired_player_data, sizeof(player->desired_player_data));
							csmemcpy(&player->current_player_data, &update_data->current_player_data, sizeof(player->current_player_data));
							player->player_voice_settings = update_data->player_voice_settings;
							player->player_text_chat = update_data->player_text_chat;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, (
								"session:membership: [%s] membership-update player-update [#%d] tried to update unused player [#%d]",
								transport_secure_identifier_to_string(&m_session_id),
								player_update_index,
								update_data->player_index));
							success = false;
						}
						break;

					default:
						NETWORK_EVENT(_network_event_level_error, (
							"session:membership: [%s] membership-update player-update [#%d] player [#%d] invalid update-type [#%d]",
							transport_secure_identifier_to_string(&m_session_id),
							player_update_index,
							update_data->player_index,
							update_data->player_update_type));
						success = false;
						break;
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:membership: [%s] membership-update player-update [#%d] invalid player index [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						player_update_index,
						update_data->player_index));
					success = false;
				}
			}
		}

		if (!success)
		{
			NETWORK_EVENT(_network_event_level_critical, (
				"session:membership: [%s] membership-update failed to process incoming update, dumping membership",
				transport_secure_identifier_to_string(&m_session_id)));
			m_session_membership_invalid = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] incremental membership-update received not based on our current membership",
			transport_secure_identifier_to_string(&m_session_id),
			message->incremental_update_number,
			m_session_membership.update_number));
		success = false;
	}

	if (success)
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:membership: [%s] membership-update applied %s [#%d]/[#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			message->incremental_update_number == NONE ? "complete" : "incremental",
			message->update_number,
			message->incremental_update_number));
		verify_membership();
		verify_local_state();
		membership_updated();
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] membership-update current [#%d] failed to handle incoming %s update [#%d]/[#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_membership.update_number,
			message->incremental_update_number == NONE ? "complete" : "incremental",
			message->update_number,
			message->incremental_update_number));

		if (!critical_failure)
		{
			handle_disconnection();
		}
		else
		{
			disconnect();
		}
	}

	match_assert(THIS_FILE, 5213, !m_session_membership_invalid);
	return success;
}

bool c_network_session::handle_virtual_couch_update(s_network_message_virtual_couch_update const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 5224, (established() || peer_joining()) && !is_host());

	if (message->incremental_update_number == NONE ||
		message->incremental_update_number == m_virtual_couch.update_number)
	{
		s_network_session_virtual_couch previous_couch = m_virtual_couch;

		m_virtual_couch.update_number = message->update_number;
		m_local_virtual_couch_update_number++;

		if (m_virtual_couch.exists && !message->exists)
		{
			match_assert(THIS_FILE, 5242, !message->session_info_updated);
			match_assert(THIS_FILE, 5243, !message->xuids_updated);

			csmemset(&m_virtual_couch.xsession_info, 0, sizeof(m_virtual_couch.xsession_info));
			m_virtual_couch.xuid_count = 0;
			csmemset(m_virtual_couch.xuids, 0, sizeof(m_virtual_couch.xuids));
			m_virtual_couch.exists = false;
		}
		else
		{
			m_virtual_couch.exists = message->exists;

			if (message->session_info_updated)
			{
				m_virtual_couch.xsession_info = message->xsession_info;
			}

			if (message->xuids_updated)
			{
				m_virtual_couch.xuid_count = message->xuid_count;
				csmemset(m_virtual_couch.xuids, 0, sizeof(m_virtual_couch.xuids));
				for (long xuid_index = 0; xuid_index < m_virtual_couch.xuid_count; xuid_index++)
				{
					m_virtual_couch.xuids[xuid_index] = message->xuids[xuid_index];
				}
			}
		}

		match_assert(THIS_FILE, 5271, message->incremental_update_number==NONE || message->incremental_update_number==previous_couch.update_number);
		handled_message = true;
	}

	return handled_message;
}

bool c_network_session::handle_virtual_couch_request(
	long channel_index,
	s_network_message_virtual_couch_request const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);

		if (peer_index == m_session_membership.virtual_couch_host_peer_index)
		{
			match_assert(THIS_FILE, 5291, message->exists||(!message->session_info_valid && !message->xuids_valid));

			/* an original bug: every number passes this check */
			if (message->xuids_valid && !(message->xuid_count >= 0 || message->xuid_count <= NUMBEROF(message->xuids)))
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:virtual-couch: [%s] virtual-couch-request contains invalid xuid count (%d)",
					transport_secure_identifier_to_string(&m_session_id),
					message->xuid_count));
			}
			else if (!m_virtual_couch.exists && message->exists && !message->session_info_valid)
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:virtual-couch: [%s] discarding virtual-couch-request, missing critical session info",
					transport_secure_identifier_to_string(&m_session_id)));
			}
			else
			{
				handled_message = true;
				bool changed = false;

				if (m_virtual_couch.exists != message->exists)
				{
					changed = true;
					m_virtual_couch.exists = message->exists;
					if (!m_virtual_couch.exists)
					{
						csmemset(&m_virtual_couch.xsession_info, 0, sizeof(m_virtual_couch.xsession_info));
						m_virtual_couch.xuid_count = 0;
						csmemset(m_virtual_couch.xuids, 0, sizeof(m_virtual_couch.xuids));
					}
				}

				if (m_virtual_couch.exists)
				{
					if (message->session_info_valid &&
						csmemcmp(&m_virtual_couch.xsession_info, &message->xsession_info, sizeof(m_virtual_couch.xsession_info)) != 0)
					{
						changed = true;
						m_virtual_couch.xsession_info = message->xsession_info;
					}

					if (message->xuids_valid &&
						(message->xuid_count != m_virtual_couch.xuid_count ||
						csmemcmp(message->xuids, m_virtual_couch.xuids, message->xuid_count * sizeof(message->xuids[0])) != 0))
					{
						changed = true;
						m_virtual_couch.xuid_count = message->xuid_count;
						csmemset(m_virtual_couch.xuids, 0, sizeof(m_virtual_couch.xuids));
						for (long xuid_index = 0; xuid_index < message->xuid_count; xuid_index++)
						{
							m_virtual_couch.xuids[xuid_index] = message->xuids[xuid_index];
						}
					}
				}

				if (changed)
				{
					m_virtual_couch.update_number++;
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:virtual-couch: [%s] ignoring virtual-couch-request that wasn't from the couch host",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:virtual-couch: [%s] can't handle virtual-couch-request (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::handle_vote_update(s_network_message_vote_update const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 5371, (established() || peer_joining()) && !is_host());

	if (message->incremental_update_number == NONE ||
		message->incremental_update_number == m_vote_state.update_number)
	{
		s_network_session_vote_state previous_vote_state = m_vote_state;

		m_vote_state.update_number = message->update_number;
		m_local_vote_state_update_number++;

		if (message->ballot_type_valid)
		{
			m_vote_state.ballot_type = message->ballot_type;
			csmemset(m_vote_state.ballot_data, 0, sizeof(m_vote_state.ballot_data));
			csmemset(&m_vote_state.sponsor_identifier, 0, sizeof(m_vote_state.sponsor_identifier));
			m_vote_state.decision = 0;
			m_vote_state.votes_for = 0;
			m_vote_state.votes_against = 0;
			m_vote_state.votes_pending = 0;
			m_vote_state.time_remaining = 0;
		}

		match_assert(THIS_FILE, 5398, !message->kicked_player_valid || !message->match_valid);

		if (message->kicked_player_valid)
		{
			match_assert(THIS_FILE, 5401, m_vote_state.ballot_type==_ballot_type_boot_player);
			m_vote_state.kicked_player_identifier = message->kicked_player_identifier;
		}
		else if (message->match_valid)
		{
			match_assert(THIS_FILE, 5406, m_vote_state.ballot_type==_ballot_type_custom_match);
			wcsncpy_s(m_vote_state.match_variant, NUMBEROF(m_vote_state.match_variant), message->match_variant, _TRUNCATE);
			wcsncpy_s(m_vote_state.match_map, NUMBEROF(m_vote_state.match_map), message->match_map, _TRUNCATE);
		}

		if (message->decision_valid)
		{
			m_vote_state.decision = message->decision;
		}

		if (message->sponsor_valid)
		{
			m_vote_state.sponsor_identifier = message->sponsor_identifier;
		}

		if (message->vote_totals_valid)
		{
			m_vote_state.votes_for = message->votes_for;
			m_vote_state.votes_against = message->votes_against;
			m_vote_state.votes_pending = message->votes_pending;
		}

		if (message->time_remaining_valid)
		{
			m_vote_state.time_remaining = message->time_remaining;
		}

		match_assert(THIS_FILE, 5434, message->incremental_update_number==NONE || message->incremental_update_number==previous_vote_state.update_number);
		handled_message = true;
	}

	return handled_message;
}

bool c_network_session::preflight_parameters_update(
	s_network_message_parameters_update const *message,
	s_network_session_parameters *session_parameters) const
{
	bool result = false;
	*session_parameters = m_session_parameters;

	if (message->incremental_update_number == NONE ||
		message->incremental_update_number == m_session_parameters.update_number)
	{
		s_network_session_parameters previous_parameters = m_session_parameters;
		result = true;
		session_parameters->update_number = message->update_number;

		match_assert(THIS_FILE, 5463, message->incremental_update_number==NONE || message->incremental_update_number==previous_parameters.update_number);
		match_assert(THIS_FILE, 5466, !session_parameters->server_hosted || message->server_hosted);

		session_parameters->server_hosted = message->server_hosted;

		if (message->session_mode_valid)
		{
			session_parameters->session_mode = message->session_mode;
			session_parameters->session_mode_sequence_number = message->session_mode_sequence_number;
			session_parameters->session_mode_timestamp = network_time_get();
		}

		if (message->language_valid)
		{
			session_parameters->language = message->language;
		}

		if (message->privacy_mode_valid)
		{
			session_parameters->privacy_mode = message->privacy_mode;
		}

		if (message->maximum_counts_valid)
		{
			session_parameters->maximum_peer_count = message->maximum_peer_count;
			session_parameters->maximum_player_count = message->maximum_player_count;
		}

		if (message->gateway_session_valid)
		{
			session_parameters->gateway_session_exists = message->gateway_session_exists;
			if (message->gateway_session_exists)
			{
				session_parameters->gateway_session_id = message->gateway_session_id;
			}
		}

		if (message->start_mode_valid)
		{
			session_parameters->start_mode = message->start_mode;
		}

		if (message->end_game_valid)
		{
			session_parameters->end_game = message->end_game;
		}

		if (message->map_valid)
		{
			session_parameters->game.campaign_id = message->campaign_id;
			csstrnzcpy(session_parameters->game.scenario_path, message->scenario_path, NUMBEROF(message->scenario_path));
			session_parameters->game.next_game_count = message->map_count;
			for (long map_index = 0; map_index < message->map_count; map_index++)
			{
				session_parameters->game.next_game[map_index].map_id = message->map_ids[map_index];
				csmemcpy(&session_parameters->game.next_game[map_index].custom_map_id, &message->secure_map_ids[map_index], sizeof(session_parameters->game.next_game[map_index].custom_map_id));
			}
		}

		if (message->game_instance_valid)
		{
			session_parameters->game.game_instance = message->game_instance;
		}

		if (message->random_seed_valid)
		{
			session_parameters->game.random_seed = message->random_seed;
		}

		if (message->simulation_protocol_valid)
		{
			session_parameters->game.simulation_protocol = message->simulation_protocol;
		}

		if (message->variant_valid)
		{
			for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
			{
				session_parameters->game.next_game[variant_index].variant = message->variants[variant_index];
			}
		}

		if (message->initial_participants_valid)
		{
			session_parameters->game.initial_participants_exist = message->initial_participants_exist;
			csmemcpy(&session_parameters->game.initial_machines, &message->initial_machines, sizeof(session_parameters->game.initial_machines));
			csmemcpy(session_parameters->game.initial_players, message->initial_players, sizeof(session_parameters->game.initial_players));
		}

		if (message->ui_state_valid)
		{
			session_parameters->ui_state = message->ui_state;
		}

		if (message->campaign_difficulty_valid)
		{
			session_parameters->game.campaign_difficulty = message->campaign_difficulty;
		}

		if (message->countdown_valid)
		{
			session_parameters->countdown_timer_active = message->countdown_running;
			session_parameters->countdown_timer_msec = message->countdown_timer;
			session_parameters->countdown_delayed_reason = message->countdown_delayed_reason;

			if (session_parameters->countdown_delayed_reason == _network_game_countdown_delayed_reason_player)
			{
				session_parameters->countdown_delayed_timer = message->countdown_delayed_timer;
				session_parameters->countdown_delayed_culprit = message->countdown_delayed_culprit;
			}
			else
			{
				if (session_parameters->countdown_delayed_reason == _network_game_countdown_delayed_reason_precache)
				{
					session_parameters->countdown_delayed_timer = message->countdown_delayed_timer;
				}
				else
				{
					session_parameters->countdown_delayed_timer = NONE;
				}
				csmemset(&session_parameters->countdown_delayed_culprit, 0, sizeof(session_parameters->countdown_delayed_culprit));
			}
		}

		if (message->remote_join_data_valid)
		{
			if (!message->remote_join_data_exists)
			{
				session_parameters->remote_session_join_data_exists = false;
				csmemset(&session_parameters->remote_session_join_data, 0, sizeof(session_parameters->remote_session_join_data));
			}
			else if (remote_session_join_data_valid(&message->remote_join_data))
			{
				session_parameters->remote_session_join_data_exists = true;
				session_parameters->remote_session_join_data = message->remote_join_data;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:parameters: [%s] parameters-update remote join data failed (invalid join session [%s])",
					transport_secure_identifier_to_string(&m_session_id),
					transport_secure_identifier_to_string(&message->remote_join_data.session_id)));
				result = false;
			}
		}

		if (message->voice_repeater_peer_index_valid)
		{
			session_parameters->voice_repeater_peer_index = message->voice_repeater_peer_index;
		}

		if (message->text_chat_repeater_peer_index_valid)
		{
			session_parameters->text_chat_repeater_peer_index = message->text_chat_repeater_peer_index;
		}
	}

	return result;
}

bool c_network_session::handle_parameters_update(s_network_message_parameters_update const *message)
{
	bool handled_message = false;
	s_network_session_parameters new_parameters;

	match_assert(THIS_FILE, 5649, (established() || peer_joining()) && !is_host());

	bool initial_update = (m_session_parameters.update_number == NONE);
	handled_message = preflight_parameters_update(message, &new_parameters);

	if (handled_message)
	{
		m_session_parameters = new_parameters;

		NETWORK_EVENT(_network_event_level_status, (
			"session:parameters: [%s] parameters-update handled %s [#%d]/[#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			message->incremental_update_number == NONE ? "complete" : "incremental",
			message->update_number,
			message->incremental_update_number));

		if (initial_update)
		{
			char leader_name[0x100];
			csstrnzcpy(leader_name, "<unknown>", sizeof(leader_name));
			if (m_session_membership.update_number != NONE)
			{
				match_assert(THIS_FILE, 5675, m_session_membership.leader_peer_index>=0 && m_session_membership.leader_peer_index<m_session_membership.peer_count);
				wchar_string_to_ascii_string(
					m_session_membership.peers[m_session_membership.leader_peer_index].properties.peer_session_name,
					leader_name,
					sizeof(leader_name));
			}

			NETWORK_EVENT(_network_event_level_message, (
				"lifecycle: [%s] %s %s \"%s\" peer/player %d/%d mode %s",
				transport_secure_identifier_to_string(&m_session_id),
				m_session_parameters.session_mode == _network_session_mode_in_game ? "JOIN-IN-PROGRESS" : "JOIN-LOBBY",
				get_type_string(m_session_type),
				leader_name,
				m_session_membership.peer_count,
				m_session_membership.player_count,
				get_mode_string()));
		}

		if (message->session_mode_valid && message->session_mode_request_acknowledgement)
		{
			s_network_message_mode_acknowledge acknowledge;
			csmemset(&acknowledge, 0, sizeof(acknowledge));
			acknowledge.session_id = m_session_id;
			acknowledge.session_mode = m_session_parameters.session_mode;
			acknowledge.session_mode_sequence_number = m_session_parameters.session_mode_sequence_number;
			send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_mode_acknowledge, sizeof(acknowledge), &acknowledge);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] parameters-update current [#%d] couldn't process %s update [#%d]/[#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			m_session_parameters.update_number,
			message->incremental_update_number == NONE ? "complete" : "incremental",
			message->update_number,
			message->incremental_update_number));
		handle_disconnection();
	}

	return handled_message;
}

bool c_network_session::handle_parameters_request(
	long channel_index,
	s_network_message_parameters_request const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);

		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			bool changed = false;
			handled_message = true;

			if (peer_index == m_session_membership.leader_peer_index)
			{
				if (message->session_mode_valid && m_session_parameters.session_mode != message->session_mode)
				{
					session_mode_transition(message->session_mode);
				}

				/* original bug: tests the language, not whether it is valid. A request for the first language does nothing. */
				if (message->language && (m_session_parameters.language != message->language))
				{
					m_session_parameters.language = message->language;
					changed = true;
				}

				if (message->privacy_mode_valid && m_session_parameters.privacy_mode != message->privacy_mode)
				{
					m_session_parameters.privacy_mode = message->privacy_mode;
					changed = true;
				}

				if (message->start_mode_valid && m_session_parameters.start_mode != message->start_mode)
				{
					m_session_parameters.start_mode = message->start_mode;
					changed = true;
				}

				if (message->end_game_valid && m_session_parameters.end_game != message->end_game)
				{
					m_session_parameters.end_game = message->end_game;
					changed = true;
				}

				if (message->map_valid)
				{
					if (m_session_parameters.game.campaign_id != message->campaign_id ||
						wcsncmp(m_session_parameters.game.scenario_path, message->scenario_path, NUMBEROF(message->scenario_path)) != 0)
					{
						m_session_parameters.game.campaign_id = message->campaign_id;
						csstrnzcpy(m_session_parameters.game.scenario_path, message->scenario_path, NUMBEROF(message->scenario_path));
						changed = true;
					}

					for (long map_index = 0; map_index < message->map_count; map_index++)
					{
						if (map_index >= m_session_parameters.game.next_game_count ||
							m_session_parameters.game.next_game[map_index].map_id != message->map_ids[map_index] ||
							csmemcmp(&m_session_parameters.game.next_game[map_index].custom_map_id, &message->secure_map_ids[map_index], sizeof(m_session_parameters.game.next_game[map_index].custom_map_id)) != 0)
						{
							m_session_parameters.game.next_game[map_index].map_id = message->map_ids[map_index];
							m_session_parameters.game.next_game[map_index].custom_map_id = message->secure_map_ids[map_index];
							changed = true;
						}
					}

					if (m_session_parameters.game.next_game_count != message->map_count)
					{
						m_session_parameters.game.next_game_count = message->map_count;
						changed = true;
					}
				}

				if (message->simulation_protocol_valid && m_session_parameters.game.simulation_protocol != message->simulation_protocol)
				{
					m_session_parameters.game.simulation_protocol = message->simulation_protocol;
					changed = true;
				}

				if (message->variant_valid)
				{
					for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
					{
						if (variant_index >= m_session_parameters.game.next_game_count ||
							csmemcmp(&m_session_parameters.game.next_game[variant_index].variant, &message->variants[variant_index], sizeof(m_session_parameters.game.next_game[variant_index].variant)) != 0)
						{
							m_session_parameters.game.next_game[variant_index].variant = message->variants[variant_index];
							changed = true;
						}
					}
				}

				if (message->ui_state_valid &&
					csmemcmp(&m_session_parameters.ui_state, &message->ui_state, sizeof(m_session_parameters.ui_state)) != 0)
				{
					m_session_parameters.ui_state = message->ui_state;
					changed = true;
				}

				if (message->campaign_difficulty_valid && m_session_parameters.game.campaign_difficulty != message->campaign_difficulty)
				{
					m_session_parameters.game.campaign_difficulty = message->campaign_difficulty;
					changed = true;
				}

				if (message->remote_join_data_valid &&
					(message->remote_join_data_exists != m_session_parameters.remote_session_join_data_exists ||
					csmemcmp(&m_session_parameters.remote_session_join_data, &message->remote_join_data, sizeof(m_session_parameters.remote_session_join_data)) != 0))
				{
					if (!message->remote_join_data_exists)
					{
						m_session_parameters.remote_session_join_data_exists = false;
						csmemset(&m_session_parameters.remote_session_join_data, 0, sizeof(m_session_parameters.remote_session_join_data));
						changed = true;
					}
					else if (remote_session_join_data_valid(&message->remote_join_data))
					{
						m_session_parameters.remote_session_join_data_exists = true;
						csmemcpy(&m_session_parameters.remote_session_join_data, &message->remote_join_data, sizeof(m_session_parameters.remote_session_join_data));
						changed = true;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, (
							"session:parameters: [%s] parameters-request remote join data change denied (invalid join session [%s])",
							transport_secure_identifier_to_string(&m_session_id),
							transport_secure_identifier_to_string(&message->session_id)));
						handled_message = false;
					}
				}
			}

			if (changed)
			{
				m_session_parameters.update_number++;
			}

			if (handled_message)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:parameters: [%s] parameters-request handled from peer [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:parameters: [%s] parameters-request failed to handle from peer [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:parameters: [%s] parameters-request received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] parameters-request received but not host, can't process request (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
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
				"session:parameters: [%s] countdown-timer handled from peer [%s]",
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
				"session:parameters: [%s] countdown-timer request received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:parameters: [%s] countdown-timer request received but not host, can't set countdown timer (state %s)",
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

	match_assert(THIS_FILE, 5967, established() && is_host());
	match_assert(THIS_FILE, 5968, countdown_timer>=0);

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

		NETWORK_EVENT(_network_event_level_status, ("session:timer: clearing delay reason"));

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
			"session:timer: countdown timer set (running=%d, timer=%d)",
			countdown_running,
			countdown_timer));

		if (delay_active)
		{
			m_session_parameters.countdown_delayed_reason = delayed_reason;
			m_session_parameters.countdown_delayed_timer = countdown_timer;

			NETWORK_EVENT(_network_event_level_status, (
				"session:timer: countdown timer delay set (reason=%d, delayed timer=%d)",
				delayed_reason,
				countdown_timer));

			if (delayed_reason == _network_game_countdown_delayed_reason_player)
			{
				match_assert(THIS_FILE, 6040, responsible_player);
				m_session_parameters.countdown_delayed_culprit = *responsible_player;
			}
			else
			{
				csmemset(&m_session_parameters.countdown_delayed_culprit, 0, sizeof(m_session_parameters.countdown_delayed_culprit));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, ("session:timer: countdown timer delay cleared"));

			m_session_parameters.countdown_delayed_reason = _network_game_countdown_delayed_reason_none;
			m_session_parameters.countdown_delayed_timer = NONE;
			csmemset(&m_session_parameters.countdown_delayed_culprit, 0, sizeof(m_session_parameters.countdown_delayed_culprit));
		}

		m_session_parameters.update_number++;
		changed = true;
	}

	return changed;
}

bool c_network_session::handle_time_synchronize(
	transport_address const *incoming_address,
	s_network_message_time_synchronize const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 6072, message);

	if (established() || peer_joining())
	{
		if (is_host())
		{
			long peer_index = get_peer_from_incoming_address(incoming_address);
			if (peer_index != NONE && peer_index != m_local_peer_index)
			{
				if (message->synchronization_stage == _network_time_synchronize_stage_initiate)
				{
					if (!leaving_session())
					{
						s_network_message_time_synchronize reply_message;
						csmemcpy(&reply_message, message, sizeof(reply_message));
						reply_message.synchronization_stage = _network_time_synchronize_stage_reply;
						m_message_gateway->send_message_directed(incoming_address, _network_message_time_synchronize, sizeof(reply_message), &reply_message);

						NETWORK_EVENT(_network_event_level_verbose, (
							"session:time: [%s] replying to time request from peer [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							get_peer_description(peer_index)));

						handled_message = true;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_verbose, (
							"session:time: [%s] ignoring time request from peer [%s] (currently leaving session)",
							transport_secure_identifier_to_string(&m_session_id),
							get_peer_description(peer_index)));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:time: [%s] time authority received synchronization stage %d (expected 0)",
						transport_secure_identifier_to_string(&m_session_id),
						message->synchronization_stage));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:time: [%s] time authority received synchronization from invalid peer index [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}
		}
		else if (host_exists_at_incoming_address(incoming_address))
		{
			if (message->synchronization_stage == _network_time_synchronize_stage_reply)
			{
				long time_deltas[2];
				time_deltas[0] = network_time_difference_msec(message->client_timestamps[0], message->authority_timestamps[0]);
				time_deltas[1] = network_time_difference_msec(message->client_timestamps[1], message->authority_timestamps[1]);
				long time_offset = (time_deltas[0] + time_deltas[1]) / 2;
				long epsilon_msec = abs(time_deltas[0] - time_offset);

				NETWORK_EVENT(_network_event_level_verbose, (
					"session:time: [%s] synchronized offset %dmsec (epsilon %dmsec)",
					transport_secure_identifier_to_string(&m_session_id),
					time_offset,
					epsilon_msec));

				time_set(time_offset);
				m_local_last_time_synchronize_success_timestamp = network_time_get();
				handled_message = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:time: [%s] time client received synchronization stage %d (expected 1)",
					transport_secure_identifier_to_string(&m_session_id),
					message->synchronization_stage));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:time: [%s] client received from someone other than authority",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:time: [%s] not established, can't synchronize time",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::handle_session_disband(
	transport_address const *incoming_address,
	s_network_message_session_disband const *message)
{
	bool handled_message = false;

	if (host_exists_at_incoming_address(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] session-disband received from host",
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
			"session:protocol: [%s] session-disband received from a source '%s' other than the host",
			transport_secure_identifier_to_string(&m_session_id),
			transport_address_get_string(incoming_address)));
	}

	return handled_message;
}

bool c_network_session::handle_session_boot(
	transport_address const *incoming_address,
	s_network_message_session_boot const *message)
{
	bool handled_message = false;

	if (m_local_state_data.dead.death_reason == _network_session_death_reason_booted)
	{
		handled_message = true;
	}
	else if (host_exists_at_incoming_address(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: %s session-boot received from host",
			transport_secure_identifier_to_string(&m_session_id)));

		if (waiting_for_host_connection(incoming_address))
		{
			host_connection_refused(incoming_address);
		}
		else
		{
			change_local_state_dead(_network_session_death_reason_booted);
		}
		handled_message = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:protocol: [%s] session-boot received from a source other than the host (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			transport_address_get_string(incoming_address)));
	}

	return handled_message;
}

bool c_network_session::handle_host_handoff(
	s_network_message_host_handoff const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 6268, (established() || peer_joining()) && !is_host());

	if (established())
	{
		if (message->new_host_peer_index >= 0 && message->new_host_peer_index < m_session_membership.peer_count)
		{
			if (transport_secure_address_compare(
					&message->new_host_address,
					&m_session_membership.peers[message->new_host_peer_index].secure_address))
			{
				if (message->new_host_peer_index != m_session_host_peer_index)
				{
					bool accept_request = true;
					if (message->new_host_peer_index == m_local_peer_index && leaving_session())
					{
						NETWORK_EVENT(_network_event_level_message, (
							"session:protocol: [%s] host-handoff received while we are trying to leave, not accepting handoff",
							transport_secure_identifier_to_string(&m_session_id)));
						accept_request = false;
					}
					if (accept_request)
					{
						NETWORK_EVENT(_network_event_level_message, (
							"session:protocol: [%s] host-handoff received to new-host peer [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							get_peer_description(message->new_host_peer_index)));

						m_session_host_transition_peer_index = message->new_host_peer_index;

						s_network_message_peer_handoff reply_message;
						csmemset(&reply_message, 0, sizeof(reply_message));
						reply_message.session_id = m_session_id;
						reply_message.new_host_peer_index = message->new_host_peer_index;
						csmemcpy(&reply_message.new_host_address, &message->new_host_address, sizeof(reply_message.new_host_address));
						send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_peer_handoff, sizeof(reply_message), &reply_message);
					}
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:protocol: [%s] host-handoff ignoring new-host peer [%s] same as current host",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(message->new_host_peer_index)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:protocol: [%s] host-handoff new-host peer [%s] address mismatch",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(message->new_host_peer_index)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:protocol: [%s] host-handoff new-host peer [#%d] outside range [0,%d-1]",
				transport_secure_identifier_to_string(&m_session_id),
				message->new_host_peer_index,
				m_session_membership.peer_count));
		}
	}
	else
	{
		match_assert(THIS_FILE, 6340, peer_joining());
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] host-handoff received when peer-joining, not accepting handoff and aborting join",
			transport_secure_identifier_to_string(&m_session_id),
			get_mode_string()));
		leave_session(false);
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
						"session:protocol: [%s] peer-handoff peer [%s] reply received",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index)));

					SET_BIT(m_local_state_data.host_handoff.handoff_initiate_acknowledged_peer_mask, peer_index, true);
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"session:protocol: [%s] peer-handoff peer [%s] reply-peer [%s] address mismatch",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						get_peer_description(message->new_host_peer_index)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:protocol: [%s] peer-handoff peer [%s] invalid reply-peer [#%d] (range [0,%d-1] expected [#%d])",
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
				"session:protocol: [%s] peer-handoff invalid peer [#%d] (range [0,%d-1] us [%s] host [#%d])",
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
			"session:protocol: [%s] peer-handoff received but not in host-handoff state (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_host_transition(
	s_network_message_host_transition const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 6423, established() && !is_host());

	if (m_session_host_transition_peer_index == m_local_peer_index)
	{
		match_assert(THIS_FILE, 6429, m_session_membership.update_number!=NONE);

		NETWORK_EVENT(_network_event_level_message, ("lifecycle: HOST-TRANSITION %s", get_type_string(m_session_type)));

		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:protocol: [%s] host-transition accepted to local peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(m_local_peer_index)));
		}

		change_local_state_host_reestablish(m_session_parameters.session_mode == _network_session_mode_in_game);
		handled_message = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] unauthorized host-transition received (current transition peer [%s]!=[%s])",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(m_session_host_transition_peer_index),
			get_peer_description(m_local_peer_index)));
	}

	return handled_message;
}

bool c_network_session::handle_host_reestablish(
	transport_address const *incoming_address,
	s_network_message_host_reestablish const *message)
{
	long peer_index = get_peer_from_incoming_address(incoming_address);
	bool handled_message = false;
	bool was_host = false;
	bool desire_leave_session = false;

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		bool accept_host = false;

		if (m_local_state == _network_session_state_election)
		{
			match_assert(THIS_FILE, 6474, !is_dedicated());

			if (peer_index == m_local_state_data.election.current_decision_peer_index)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:protocol: [%s] host-reestablish accepted from elected host [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
				accept_host = true;
			}
			else
			{
				c_network_election_decision_manipulator *manipulator = c_network_election_decision_manipulator::create(&m_local_state_data.election.current_decision);
				NETWORK_EVENT(_network_event_level_message, (
					"session:protocol: [%s] host-reestablish accepted, terminating our election process (peer [%s], agreeing %d), accepting alternate reestablishment of [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(m_local_state_data.election.current_decision_peer_index),
					manipulator->get_agreeing_peer_count(),
					get_peer_description(peer_index)));
				accept_host = true;
			}
		}
		else if (established())
		{
			if (peer_index == m_session_host_peer_index)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:protocol: [%s] host-reestablish received from current host [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));
			}
			else if (is_dedicated())
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:protocol: [%s] host-reestablish discarded by dedicated server session, peer [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));
			}
			else if (peer_index == m_session_host_transition_peer_index)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:protocol: [%s] host-reestablish accepted from transition host [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index)));
				accept_host = true;
			}
			else if (!is_host())
			{
				s_local_session_peer *host_local_peer = get_local_peer(m_session_host_peer_index);
				if (!m_observer->observer_channel_currently_alive(observer_owner(), host_local_peer->observer_channel_index))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:protocol: [%s] host-reestablish accepted from new host [%s] as host [%s] is not alive",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						get_peer_description(m_session_host_peer_index)));
					accept_host = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:protocol: [%s] host-reestablish discarded from peer [%s], current host [%s] is connected and alive",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						get_peer_description(m_session_host_peer_index)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:protocol: [%s] host-reestablish discarded, local host not expecting it (peer [%s]!=transition [%s])",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index),
					get_peer_description(m_session_host_transition_peer_index)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:protocol: [%s] host-reestablish discarded, not established (%s)",
				transport_secure_identifier_to_string(&m_session_id),
				get_state_string()));
		}

		if (accept_host)
		{
			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_message, (
					"lifecycle: [%s] HOST-RELINQUISH %s",
					transport_secure_identifier_to_string(&m_session_id),
					get_type_string(m_session_type)));

				s_network_message_host_decline decline_message;
				csmemset(&decline_message, 0, sizeof(decline_message));
				decline_message.session_id = m_session_id;
				decline_message.session_exists = true;
				decline_message.peer_exists = true;
				decline_message.host_exists = true;
				decline_message.host_secure_address = m_session_membership.peers[peer_index].secure_address;
				send_message_to_all_peers(_session_message_reliable, _network_message_host_decline, sizeof(decline_message), &decline_message);
				was_host = true;

				if (m_local_state == _network_session_state_host_handoff && m_local_state_data.host_handoff.host_leaving)
				{
					desire_leave_session = true;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"lifecycle: [%s] HOST-REESTABLISH %s",
					transport_secure_identifier_to_string(&m_session_id),
					get_type_string(m_session_type)));
			}

			m_session_host_peer_index = peer_index;
			m_session_host_transition_peer_index = NONE;
			if (was_host)
			{
				reset_local_host_state(false);
			}
			if (m_local_state != _network_session_state_peer_leaving)
			{
				change_local_state_peer_established();
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] host-reestablish received from channel not in our session",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	if (host_exists_at_incoming_address(incoming_address))
	{
		match_assert(THIS_FILE, 6623, (established() || peer_joining()) && !is_host());

		s_network_message_peer_reestablish reply_message;
		csmemset(&reply_message, 0, sizeof(reply_message));
		reply_message.session_id = m_session_id;
		send_message_to_peer(_session_message_reliable, m_session_host_peer_index, _network_message_peer_reestablish, sizeof(reply_message), &reply_message);

		if (desire_leave_session)
		{
			leave_session(false);
		}
		handled_message = true;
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
				"session:protocol: [%s] received host-decline (state %s) from our host [%s], we are disconnected",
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
				"session:protocol: [%s] received host-decline (state %s) from host [%s] while joining, aborting join",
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
			"session:protocol: [%s] not established as peer (%s), ignoring host-decline received from peer [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string(),
			get_peer_description(peer_index)));
		handled_message = true;
	}

	if (!handled_message)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] ignoring host-decline received from non-authoritative peer [%s] (state %s)",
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
				"session:protocol: [%s] peer-reestablish received from peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			SET_BIT(m_local_state_data.host_reestablish.reestablish_acknowledged_peer_mask, peer_index, true);
			m_local_peer_state[peer_index].peer_needs_reestablishment = false;
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:protocol: [%s] peer-reestablish received from invalid peer [#%d] (range [0,%d-1] us [#%d] host [#%d])",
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
			"session:protocol: [%s] peer-reestablish received but not in host-reestablish state (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] peer-reestablish received but we are not host (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_peer_establish(
	long channel_index,
	s_network_message_peer_establish const *message)
{
	bool handled_message = false;

	match_assert(THIS_FILE, 6744, message);
	match_assert(THIS_FILE, 6745, !disconnected());
	match_assert(THIS_FILE, 6746, memcmp(message, &m_session_id, sizeof(m_session_id))==0);

	long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
	long peer_index = get_peer_from_observer_channel(observer_channel_index);

	if (is_host())
	{
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			match_assert(THIS_FILE, 6759, peer_index!=m_session_host_peer_index);
			NETWORK_EVENT(_network_event_level_message, (
				"session:protocol: [%s] peer-establish received from peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));
			m_local_peer_state[peer_index].peer_needs_reestablishment = false;
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:protocol: [%s] peer-establish received as host from invalid peer [#%d] (range [0,%d-1] us [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.peer_count,
				m_local_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:protocol: [%s] peer-establish received but not host (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	if (!handled_message && !is_host())
	{
		s_network_message_host_decline decline_message;
		csmemset(&decline_message, 0, sizeof(decline_message));
		decline_message.session_id = m_session_id;
		decline_message.session_exists = true;
		decline_message.peer_exists = peer_index != NONE;
		if (established())
		{
			match_assert(THIS_FILE, 6791, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
			match_assert(THIS_FILE, 6792, m_session_host_peer_index!=m_local_peer_index);
			decline_message.host_exists = true;
			decline_message.host_secure_address = m_session_membership.peers[m_session_host_peer_index].secure_address;
		}
		m_observer->observer_channel_send_message(
			observer_owner(),
			observer_channel_index,
			false,
			_network_message_host_decline,
			sizeof(decline_message),
			&decline_message);
		handled_message = true;
	}

	return handled_message;
}

bool c_network_session::handle_election(
	transport_address const *incoming_address,
	s_network_message_election const *message,
	long *refuse_reason,
	bool *alternate_host_valid,
	s_transport_secure_address *alternate_host_address)
{
	long incoming_peer_index = get_peer_from_incoming_address(incoming_address);
	bool handled_message = false;
	bool desire_election = false;
	bool ignore_message = false;
	bool send_host_reestablish = false;

	match_assert(THIS_FILE, 6818, incoming_address);
	match_assert(THIS_FILE, 6819, message);
	match_assert(THIS_FILE, 6820, refuse_reason);
	match_assert(THIS_FILE, 6821, alternate_host_valid);
	match_assert(THIS_FILE, 6822, alternate_host_address);
	match_assert(THIS_FILE, 6824, *refuse_reason==_network_election_refuse_reason_none);

	if (disconnected() || dead())
	{
		*refuse_reason = _network_election_refuse_reason_no_session;
	}
	else if (m_local_state == _network_session_state_election)
	{
		match_assert(THIS_FILE, 6834, !is_dedicated());
		desire_election = true;
	}
	else if (!established())
	{
		*refuse_reason = _network_election_refuse_reason_not_established;
	}
	else if (leaving_session() && !is_host())
	{
		*refuse_reason = _network_election_refuse_reason_leaving;
	}
	else if (m_local_state == _network_session_state_host_reestablish)
	{
		ignore_message = true;
		if (incoming_peer_index != NONE)
		{
			send_host_reestablish = true;
		}
	}
	else if (is_dedicated())
	{
		ignore_message = true;
	}
	else
	{
		s_network_session_peer *host_peer = get_peer(m_session_host_peer_index);
		s_local_session_peer *host_local_peer = get_local_peer(m_session_host_peer_index);
		bool replacing_current_host = transport_secure_address_compare(&host_peer->secure_address, &message->decision.previous_host_address);

		if (is_host())
		{
			if (incoming_peer_index != NONE)
			{
				ignore_message = true;
				send_host_reestablish = true;
			}
			else
			{
				*refuse_reason = _network_election_refuse_reason_local_host;
				*alternate_host_valid = true;
				*alternate_host_address = host_peer->secure_address;
			}
		}
		else if (m_observer->observer_channel_currently_alive(observer_owner(), host_local_peer->observer_channel_index))
		{
			if (replacing_current_host)
			{
				*refuse_reason = _network_election_refuse_reason_still_connected;
				*alternate_host_valid = true;
				*alternate_host_address = host_peer->secure_address;
			}
			else
			{
				*refuse_reason = _network_election_refuse_reason_alternate_host;
				*alternate_host_valid = true;
				*alternate_host_address = host_peer->secure_address;
			}
		}
		else if (m_session_membership.update_number == NONE)
		{
			*refuse_reason = _network_election_refuse_reason_waiting_for_update;
		}
		else if (!m_observer->observer_channel_connected(observer_owner(), host_local_peer->observer_channel_index))
		{
			desire_election = true;
		}
		else if (replacing_current_host)
		{
			desire_election = true;
		}
		else
		{
			ignore_message = true;
		}
	}

	match_assert(THIS_FILE, 6936, desire_election || ignore_message || *refuse_reason!=_network_election_refuse_reason_none);

	if (desire_election && m_local_state != _network_session_state_election)
	{
		match_assert(THIS_FILE, 6940, !is_dedicated());
		change_local_state_election();
	}

	if (desire_election)
	{
		s_local_state_data_election *state_data = &m_local_state_data.election;
		match_assert(THIS_FILE, 6949, !is_dedicated());
		match_assert(THIS_FILE, 6953, m_local_state==_network_session_state_election);

		if (incoming_peer_index != NONE && incoming_peer_index != m_local_peer_index)
		{
			s_network_session_peer const *incoming_peer_data = &m_session_membership.peers[incoming_peer_index];
			s_network_session_peer const *local_peer = &m_session_membership.peers[m_local_peer_index];
			c_network_election_decision_manipulator *incoming_manipulator = NULL;
			c_network_election_decision_manipulator *our_manipulator = NULL;
			bool adopt_decision = false;
			bool same_as_current_decision = false;
			bool corrupt = false;

			s_network_election_decision proposed_decision;
			csmemcpy(&proposed_decision, &message->decision, sizeof(proposed_decision));
			election_update_decision_connectivity(&proposed_decision, &local_peer->secure_address, &incoming_peer_data->secure_address);
			election_update_decision_connectivity(&state_data->current_decision, &local_peer->secure_address, &incoming_peer_data->secure_address);
			incoming_manipulator = c_network_election_decision_manipulator::create(&proposed_decision);
			our_manipulator = c_network_election_decision_manipulator::create(&state_data->current_decision);

			long incoming_decision_host_peer_index = get_peer_from_secure_address(&proposed_decision.host_address);

			if (proposed_decision.host_update_number > state_data->current_decision.host_update_number)
			{
				if (incoming_decision_host_peer_index != NONE)
				{
					adopt_decision = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:election: [%s] election message from peer [#%d] specifies host not found in our peer list",
						transport_secure_identifier_to_string(&m_session_id),
						incoming_peer_index));
				}
			}
			else if (proposed_decision.host_update_number == state_data->current_decision.host_update_number)
			{
				if (incoming_decision_host_peer_index != NONE &&
					incoming_decision_host_peer_index == proposed_decision.host_peer)
				{
					if (incoming_decision_host_peer_index == state_data->current_decision.host_peer)
					{
						same_as_current_decision = true;
					}
					else if (incoming_manipulator->get_connected_peer_count() > our_manipulator->get_connected_peer_count())
					{
						adopt_decision = true;
					}
					else if (incoming_manipulator->get_connected_peer_count() == our_manipulator->get_connected_peer_count())
					{
						if (proposed_decision.host_upstream_bandwidth > state_data->current_decision.host_upstream_bandwidth)
						{
							adopt_decision = true;
						}
						else if (proposed_decision.host_upstream_bandwidth == state_data->current_decision.host_upstream_bandwidth &&
							proposed_decision.host_peer < state_data->current_decision.host_peer)
						{
							adopt_decision = true;
						}
					}
				}
				else
				{
					if (incoming_decision_host_peer_index == NONE)
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"session:election: [%s] message appears corrupt, unable to find incoming descision host peer index from host secure addres (%s)",
							transport_secure_identifier_to_string(&m_session_id),
							transport_secure_address_get_string(&proposed_decision.host_address)));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, (
							"session:election: [%s] message appears corrupt, decision host peer indices basd on same session membership differ (%d!=%d)",
							transport_secure_identifier_to_string(&m_session_id),
							incoming_decision_host_peer_index,
							proposed_decision.host_peer));
					}
					corrupt = true;
				}
			}

			if (corrupt)
			{
				SET_BIT(state_data->participating_peer_mask, incoming_peer_index, false);
				SET_BIT(state_data->refusing_peer_mask, incoming_peer_index, true);
				NETWORK_EVENT(_network_event_level_warning, (
					"session:election: [%s] failed to handle corrupt election message from peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					incoming_peer_index));
				*refuse_reason = _network_election_refuse_reason_decision_corrupt;
			}
			else
			{
				SET_BIT(state_data->participating_peer_mask, incoming_peer_index, true);
				SET_BIT(state_data->refusing_peer_mask, incoming_peer_index, false);
				state_data->peer_decision_receive_timestamps[incoming_peer_index] = network_time_get();

				if (same_as_current_decision)
				{
					if (election_update_decision_agreement(&state_data->current_decision, &incoming_peer_data->secure_address, true))
					{
						c_network_election_decision_manipulator *decision_manipulator = c_network_election_decision_manipulator::create(&state_data->current_decision);
						state_data->last_election_change_timestamp = network_time_get();
						NETWORK_EVENT(_network_event_level_message, (
							"session:election: [%s] received new agreement from peer [#%d] to elect peer [#%d] (now %d of %d agree)",
							transport_secure_identifier_to_string(&m_session_id),
							incoming_peer_index,
							state_data->current_decision_peer_index,
							decision_manipulator->get_agreeing_peer_count(),
							m_session_membership.peer_count));
					}
				}
				else if (adopt_decision)
				{
					match_assert(THIS_FILE, 7092, incoming_decision_host_peer_index>=0 && incoming_decision_host_peer_index<m_session_membership.peer_count);
					state_data->current_decision = proposed_decision;
					state_data->current_decision_peer_index = incoming_decision_host_peer_index;
					state_data->last_election_change_timestamp = network_time_get();
					election_update_decision_agreement(&state_data->current_decision, &local_peer->secure_address, true);
					NETWORK_EVENT(_network_event_level_message, (
						"session:election: [%s] adopting decision from peer [#%d] to elect peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						incoming_peer_index,
						incoming_decision_host_peer_index));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_status, (
						"session:election: [%s] not adopting decision from peer [#%d] to elect peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						incoming_peer_index,
						incoming_decision_host_peer_index));
				}

				handled_message = true;
			}

			if (!same_as_current_decision && !adopt_decision &&
				election_update_decision_agreement(&state_data->current_decision, &incoming_peer_data->secure_address, false))
			{
				state_data->last_election_change_timestamp = network_time_get();
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s] election message removing agreement from peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					incoming_peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:election: [%s] unknown peer, refusing election",
				transport_secure_identifier_to_string(&m_session_id)));
			*refuse_reason = _network_election_refuse_reason_unknown_stranger;
		}
	}

	if (send_host_reestablish)
	{
		match_assert(THIS_FILE, 7139, incoming_peer_index!=NONE);

		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] host (%s) responding with host-reestablish to peer [#%d]",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string(),
			incoming_peer_index));

		s_network_message_host_reestablish reestablish_message;
		csmemset(&reestablish_message, 0, sizeof(reestablish_message));
		reestablish_message.session_id = m_session_id;
		send_message_to_peer(_session_message_fastest, incoming_peer_index, _network_message_host_reestablish, sizeof(reestablish_message), &reestablish_message);

		m_local_peer_state[incoming_peer_index].membership_update_number = NONE;
		m_local_peer_state[incoming_peer_index].parameters_update_number = NONE;
		m_local_peer_state[incoming_peer_index].virtual_couch_update_number = NONE;
		m_local_peer_state[incoming_peer_index].vote_state_update_number = NONE;
		m_local_peer_state[incoming_peer_index].peer_needs_reestablishment = true;

		if (m_local_state == _network_session_state_host_handoff)
		{
			handoff_remove_peer_from_consideration(incoming_peer_index);
		}
	}
	else
	{
		match_assert(THIS_FILE, 7169, !is_host()||(incoming_peer_index==NONE));
	}

	if (handled_message)
	{
		/* nothing left to do */
	}
	else if (ignore_message)
	{
		NETWORK_EVENT(_network_event_level_status, (
			"session:election: [%s] silently ignoring election message",
			transport_secure_identifier_to_string(&m_session_id)));
		handled_message = true;
	}
	else
	{
		match_assert(THIS_FILE, 7186, *refuse_reason!=_network_election_refuse_reason_none);
		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] refusing election message (state '%s' refuse-reason '%s')",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string(),
			network_message_election_refuse_get_reason_string(*refuse_reason)));
	}

	return handled_message;
}

bool c_network_session::handle_election_refuse(
	transport_address const *incoming_address,
	s_network_message_election_refuse const *message)
{
	bool handled_message = false;

	if (m_local_state == _network_session_state_election)
	{
		match_assert(THIS_FILE, 7204, !is_dedicated());

		long peer_index = get_peer_from_incoming_address(incoming_address);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			match_assert(THIS_FILE, 7212, peer_index>=0 && peer_index<m_session_membership.peer_count);

			if (TEST_BIT(m_local_state_data.election.participating_peer_mask, peer_index))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s] election-refuse (%s) removing election participation of peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					network_message_election_refuse_get_reason_string(message->refuse_reason),
					peer_index));
				SET_BIT(m_local_state_data.election.participating_peer_mask, peer_index, false);
			}

			if (!TEST_BIT(m_local_state_data.election.refusing_peer_mask, peer_index))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s] election-refuse (%s) adding election refusal of peer [#%d]",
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
					"session:election: [%s] election-refuse removing agreement from peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}

			handled_message = true;
		}
	}

	return handled_message;
}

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
			if (csmemcmp(&peer->properties, &message->properties, sizeof(message->properties)) != 0)
			{
				peer->properties = message->properties;
				membership_changed = true;
			}

			if (membership_changed)
			{
				NETWORK_EVENT(_network_event_level_status, (
					"session:membership: [%s] peer-properties accepted for peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));

				m_session_membership.update_number++;
				m_local_session_membership_update_number++;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] peer-properties discarded as irrelevant (from peer [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] peer-properties received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] peer-properties received but not host, can't update properties (state %s)",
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
						"session:membership: [%s] delegate-leadership accepted from peer [#%d] -> peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						desired_leader_peer_index));

					match_assert(THIS_FILE, 7337, desired_leader_peer_index>=0 && desired_leader_peer_index<m_session_membership.peer_count);
					m_session_membership.leader_peer_index = desired_leader_peer_index;
					m_session_membership.update_number++;
					m_local_session_membership_update_number++;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:membership: [%s] delegate-leadership discarded as irrelevant from peer [#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index));
				}
				handled_message = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] delegate-leadership received specifying invalid peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					desired_leader_peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] delegate-leadership received from invalid peer [#%d] (leader [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.leader_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] delegate-leadership received but not host, can't update properties (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_boot_machine(
	long channel_index,
	s_network_message_boot_machine const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		long desired_boot_peer_index = get_peer_from_secure_address(&message->boot_peer_address);
		if (peer_index == m_session_membership.leader_peer_index && peer_index != m_local_peer_index)
		{
			if (desired_boot_peer_index != NONE && desired_boot_peer_index != peer_index)
			{
				if (desired_boot_peer_index == m_local_peer_index)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:membership: [%s] boot-machine request received booting host peer [#%d] (from [#%d])",
						transport_secure_identifier_to_string(&m_session_id),
						desired_boot_peer_index,
						peer_index));

					change_local_state_dead(_network_session_death_reason_booted);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:membership: [%s] boot-machine request received booting non-host peer [#%d] (from [#%d])",
						transport_secure_identifier_to_string(&m_session_id),
						desired_boot_peer_index,
						peer_index));

					session_membership_boot_peer(desired_boot_peer_index, true);
				}
				handled_message = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] boot-machine request received specifying invalid peer [#%d] (from [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					desired_boot_peer_index,
					peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] boot-machine request received from invalid peer [#%d] (leader [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.leader_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"session:membership: [%s] boot-machine request received but not host, can't update properties (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_player_add(
	long channel_index,
	s_network_message_player_add const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			long player_index = find_or_add_player(peer_index, message->user_index, &message->player_identifier, message->player_flags);
			if (player_index != NONE)
			{
				s_network_session_player *player = get_player(player_index);
				NETWORK_EVENT(_network_event_level_message, (
					"session:membership: [%s] player-add accepted for peer/user/player [#%d]/[#%d]/[#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index,
					message->user_index,
					player_index));

				player->controller_index = message->controller_index;
				csmemcpy(&player->desired_player_data, &message->player_data, sizeof(player->desired_player_data));
				player->player_voice_settings = message->player_voice_settings;
				player->player_text_chat = message->player_text_chat;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] player-add couldn't add player for peer/user [#%d]/[#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index,
					message->user_index));

				s_network_message_player_refuse refuse_message;
				csmemset(&refuse_message, 0, sizeof(refuse_message));
				refuse_message.session_id = m_session_id;
				refuse_message.user_index = message->user_index;
				refuse_message.player_identifier = message->player_identifier;
				send_message_to_peer(_session_message_reliable, peer_index, _network_message_player_refuse, sizeof(refuse_message), &refuse_message);
			}
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] player-add received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] player-add received but host, can't add players",
			transport_secure_identifier_to_string(&m_session_id)));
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
			match_assert(THIS_FILE, 7511, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
			if (m_session_membership.peers[m_local_peer_index].user_player_indices[message->user_index] == NONE)
			{
				m_local_user_player_add[message->user_index].player_add_refused = true;
				m_local_user_player_add[message->user_index].player_identifier = message->player_identifier;

				NETWORK_EVENT(_network_event_level_warning, (
					"session:membership: [%s] player-refuse received from host (local user [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:membership: [%s] player-refuse received from host for user [#%d] already associated with player [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index,
					m_session_membership.peers[m_local_peer_index].user_player_indices[message->user_index]));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] player-refuse received for invalid user index [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				message->user_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] player-refuse received over incoming channel but not authoritative",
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
						"session:membership: [%s] player-remove accepted for peer/user/player [#%d]/[#%d]/[#%d]",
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
						"session:membership: [%s] player-remove received but no player associated with peer/user [#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] player-remove received for invalid user_index [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] player-remove received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] player-remove received but not host, can't remove players",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::handle_player_properties(
	long channel_index,
	s_network_message_player_properties const *message)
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
					s_network_session_player *player = get_player(player_index);
					bool updated = false;
					if (player->controller_index != message->controller_index)
					{
						player->controller_index = message->controller_index;
						updated = true;
					}
					if (csmemcmp(&player->desired_player_data, &message->player_data, sizeof(message->player_data)) != 0)
					{
						csmemcpy(&player->desired_player_data, &message->player_data, sizeof(message->player_data));
						updated = true;
					}
					if (player->player_voice_settings != message->player_voice_settings)
					{
						player->player_voice_settings = message->player_voice_settings;
						updated = true;
					}
					if (player->player_text_chat != message->player_text_chat)
					{
						player->player_text_chat = message->player_text_chat;
						updated = true;
					}
					if (updated)
					{
						m_session_membership.update_number++;
						m_local_session_membership_update_number++;
					}
					NETWORK_EVENT(_network_event_level_status, (
						"session:membership: [%s] player-properties accepted for peer/user/player [#%d]/[#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index,
						player_index));
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:membership: [%s] player-properties received but no player associated with peer/user [#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"session:membership: [%s] player-properties received for invalid user_index [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] player-properties received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:membership: [%s] player-properties received but not host, can't update players",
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

bool c_network_session::channel_is_load_bearing(long observer_index) const
{
	return desire_channel_heartbeat(observer_index);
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

void c_network_session::notify_channel_connection(long observer_index, unsigned long connection_identifier, bool connected)
{
	long peer_index = get_peer_from_observer_channel(observer_index);
	if (peer_index != NONE)
	{
		match_assert(THIS_FILE, 7773, peer_index>=0 && peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 7774, peer_index!=m_local_peer_index);

		if (connected)
		{
			if (m_session_membership.peers[peer_index].properties.peer_name[0] != 0)
			{
				char name[0x100];
				wchar_string_to_ascii_string(m_session_membership.peers[peer_index].properties.peer_name, name, sizeof(name));
				m_observer->observer_channel_set_remote_host_name(observer_owner(), observer_index, name);
			}

			if (established() && peer_index == m_session_host_peer_index)
			{
				s_network_message_peer_establish message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				send_message_to_peer(_session_message_reliable, peer_index, _network_message_peer_establish, sizeof(message), &message);
			}
		}
		else
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			match_assert(THIS_FILE, 7815, local_peer->peer_valid && local_peer->is_remote_peer);

			if (is_host())
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:channel: [%s] channel disconnected to non-host peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));

				local_peer->membership_update_number = NONE;
				local_peer->parameters_update_number = NONE;
				local_peer->virtual_couch_update_number = NONE;
				local_peer->vote_state_update_number = NONE;
				local_peer->peer_needs_reestablishment = true;
			}
			else if (peer_index == m_session_host_peer_index)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:channel: [%s] channel disconnected to host peer [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));

				reset_connection_state();
			}

			switch (m_local_state)
			{
			case _network_session_state_host_reestablish:
				SET_BIT(m_local_state_data.host_reestablish.reestablish_sent_peer_mask, peer_index, false);
				SET_BIT(m_local_state_data.host_reestablish.reestablish_acknowledged_peer_mask, peer_index, false);
				break;
			}
		}
	}
}

void c_network_session::notify_channel_died(long observer_index)
{
}

long c_network_session::get_peer_index(long observer_index)
{
	return get_peer_from_observer_channel(observer_index);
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

char const *c_network_session::get_class_string(long session_class)
{
	char const *class_string = "<unknown>";

	if (session_class >= 0 && session_class < k_network_session_class_count)
	{
		class_string = k_network_session_class_strings[session_class];
	}

	return class_string;
}

char const *c_network_session::get_state_string() const
{
	long current_state = current_local_state();
	match_assert(THIS_FILE, 7933, current_state>=0 && current_state<k_network_session_state_count);
	return k_network_session_state_strings[current_state];
}

char const *c_network_session::get_mode_string() const
{
	long current_mode = session_mode();
	match_assert(THIS_FILE, 7942, current_mode>=0 && current_mode<k_network_session_mode_count);
	return k_network_session_mode_strings[current_mode];
}

char const *c_network_session::get_death_reason_string() const
{
	e_network_session_death_reason death_reason = this->death_reason();
	match_assert(THIS_FILE, 7951, death_reason>=0&&death_reason<k_network_session_death_reason_count);
	return k_network_session_death_reason_strings[death_reason];
}

void c_network_session::describe_status(char *buffer, long buffer_length) const
{
	switch (current_local_state())
	{
	case _network_session_state_none:
		csstrnzcpy(buffer, "Network session disconnected", buffer_length);
		break;

	case _network_session_state_peer_joining:
		if (m_local_state_data.peer_joining.join_secure_connection_timestamp == 0)
		{
			long remaining_timeout = g_network_configuration.session.join_secure_connection_timeout_msec - network_time_since(m_local_state_data.peer_joining.join_initiated_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Joining session, waiting for secure connection...|n(attempt %d, abort in %3.1fsec)",
				m_local_state_data.peer_joining.join_attempt_count,
				remaining_timeout / 1000.0f);
		}
		else
		{
			long remaining_timeout = g_network_configuration.session.join_initial_update_timeout_msec - network_time_since(m_local_state_data.peer_joining.join_secure_connection_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Joining session, waiting for initial updates...|n(attempt %d, abort in %3.1fsec)",
				m_local_state_data.peer_joining.join_attempt_count,
				remaining_timeout / 1000.0f);
		}
		break;

	case _network_session_state_peer_join_abort:
		{
			long remaining_timeout = g_network_configuration.session.join_abort_timeout_msec - network_time_since(m_local_state_data.peer_join_abort.join_abort_initiated_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Aborting session join...|n(timeout %3.1fsec)",
				remaining_timeout / 1000.0f);
		}
		break;

	case _network_session_state_peer_leaving:
		{
			long remaining_timeout = g_network_configuration.session.leave_timeout_msec - network_time_since(m_local_state_data.peer_leaving.leave_initiated_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Leaving session...|n(timeout %3.1fsec)",
				remaining_timeout / 1000.0f);
		}
		break;

	case _network_session_state_host_handoff:
		if (m_local_state_data.host_handoff.handoff_transition_sent)
		{
			long remaining_timeout = g_network_configuration.session.host_handoff_selection_timeout_msec - network_time_since(m_local_state_data.host_handoff.handoff_transition_timestamp);
			csnzprintf(
				buffer,
				buffer_length,
				"Session host-handoff waiting for new host...|n(timeout %3.1fsec)",
				remaining_timeout / 1000.0f);
		}
		else if (m_local_state_data.host_handoff.handoff_initiated)
		{
			long remaining_timeout = g_network_configuration.session.host_handoff_initiate_timeout_msec - network_time_since(m_local_state_data.host_handoff.handoff_initiated_timestamp);
			long reply_peer_count = 0;
			long peer_index;
			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(m_local_state_data.host_handoff.handoff_initiate_acknowledged_peer_mask, peer_index))
				{
					reply_peer_count++;
				}
			}
			csnzprintf(
				buffer,
				buffer_length,
				"Session host-handoff waiting for peers...|n(reply %d of %d, timeout %3.1fsec)",
				reply_peer_count,
				m_session_membership.peer_count,
				remaining_timeout / 1000.0f);
		}
		else
		{
			csstrnzcpy(buffer, "Session host-handoff pending", buffer_length);
		}
		break;

	case _network_session_state_host_reestablish:
		{
			long remaining_timeout = g_network_configuration.session.host_transition_timeout_msec - network_time_since(m_local_state_data.host_reestablish.reestablish_timestamp);
			long sent_peer_count = 0;
			long acknowledged_peer_count = 0;
			long peer_index;
			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(m_local_state_data.host_reestablish.reestablish_sent_peer_mask, peer_index))
				{
					sent_peer_count++;
				}
				if (TEST_BIT(m_local_state_data.host_reestablish.reestablish_acknowledged_peer_mask, peer_index))
				{
					acknowledged_peer_count++;
				}
			}
			csnzprintf(
				buffer,
				buffer_length,
				"Session host-restablish waiting for peers...|n(sent %d, acked %d of %d, timeout %3.1fsec)",
				sent_peer_count,
				acknowledged_peer_count,
				m_session_membership.peer_count,
				remaining_timeout / 1000.0f);
		}
		break;

	case _network_session_state_election:
		{
			match_assert(THIS_FILE, 8087, !is_dedicated());

			long remaining_timeout = g_network_configuration.session.election_peer_timeout_msec - network_time_since(m_local_state_data.election.initiate_timestamp);
			long peer_participation_count = 0;
			long election_refusal_count = 0;
			char peer_name[0x100];
			s_network_session_peer const *selected_host_peer;

			if (m_local_state_data.election.current_decision_peer_index != NONE)
			{
				selected_host_peer = get_peer(m_local_state_data.election.current_decision_peer_index);
				wchar_string_to_ascii_string(selected_host_peer->properties.peer_name, peer_name, sizeof(peer_name));
			}
			else
			{
				csstrnzcpy(peer_name, "<none>", sizeof(peer_name));
			}

			long peer_index;
			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(m_local_state_data.election.participating_peer_mask, peer_index))
				{
					peer_participation_count++;
				}
				if (TEST_BIT(m_local_state_data.election.refusing_peer_mask, peer_index))
				{
					election_refusal_count++;
				}
			}

			c_network_election_decision_manipulator const *decision_manipulator = c_network_election_decision_manipulator::create(&m_local_state_data.election.current_decision);
			csnzprintf(
				buffer,
				buffer_length,
				"Session electing new host...|n('%s' agree/conn %d/%d, elect/refuse %d/%d of %d, timeout %4.1fsec)",
				peer_name,
				decision_manipulator->get_agreeing_peer_count(),
				decision_manipulator->get_connected_peer_count(),
				peer_participation_count,
				election_refusal_count,
				m_session_membership.peer_count,
				remaining_timeout / 1000.0f);
		}
		break;

	default:
		csnzprintf(
			buffer,
			buffer_length,
			"Network session %s: %s",
			established() ? "established" : "not established",
			get_state_string());
		break;
	}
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

	match_assert(THIS_FILE, 8149, !disconnected());
	long player_index = (long const volatile &)input_player_index;
	match_assert(THIS_FILE, 8150, player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 8151, TEST_BIT(m_session_membership.player_valid_flags, player_index));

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
			NETWORK_EVENT(_network_event_level_error, ("session::player_is_muted: failed to get mute info from Panorama (error code = %xh)", error));
			result = true;
		}
	}

	return result;
}

s_network_session_peer const *c_network_session::get_peer(long peer_index) const
{
	match_assert(THIS_FILE, 8191, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8192, peer_index>=0 && peer_index<m_session_membership.peer_count);
	return &m_session_membership.peers[peer_index];
}

s_network_session_peer *c_network_session::get_peer(long peer_index)
{
	match_assert(THIS_FILE, 8201, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8202, peer_index>=0 && peer_index<m_session_membership.peer_count);
	return &m_session_membership.peers[peer_index];
}

c_network_session::s_local_session_peer const *c_network_session::get_local_peer(long peer_index) const
{
	s_local_session_peer const *local_peer = &m_local_peer_state[peer_index];
	match_assert(THIS_FILE, 8213, peer_index>=0 && peer_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 8214, local_peer->peer_valid);
	return local_peer;
}

c_network_session::s_local_session_peer *c_network_session::get_local_peer(long peer_index)
{
	s_local_session_peer *local_peer = &m_local_peer_state[peer_index];
	match_assert(THIS_FILE, 8225, peer_index>=0 && peer_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 8226, local_peer->peer_valid);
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

	match_assert(THIS_FILE, 8262, incoming_address);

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

	match_assert(THIS_FILE, 8293, unique_identifier);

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

	match_assert(THIS_FILE, 8325, secure_address);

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

bool c_network_session::host_exists_at_incoming_address(
	transport_address const *incoming_address) const
{
	bool result = false;

	match_assert(THIS_FILE, 8355, incoming_address);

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
	match_assert(THIS_FILE, 8382, !disconnected());
	match_assert(THIS_FILE, 8383, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8384, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 8385, TEST_BIT(m_session_membership.player_valid_flags, player_index));
	return &m_session_membership.players[player_index];
}

s_network_session_player *c_network_session::get_player(long player_index)
{
	match_assert(THIS_FILE, 8394, !disconnected());
	match_assert(THIS_FILE, 8395, m_session_membership.update_number!=NONE);
	match_assert(THIS_FILE, 8396, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 8397, TEST_BIT(m_session_membership.player_valid_flags, player_index));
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

long c_network_session::find_peer_by_machine_identifier(s_machine_identifier const *machine_identifier) const
{
	return get_peer_from_unique_identifier((s_transport_unique_identifier const *)machine_identifier);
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

	match_assert(THIS_FILE, 8442, peer);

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
		match_assert(THIS_FILE, 8496, smallest_team_index!=NONE);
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

	match_assert(THIS_FILE, 8552, player_identifier);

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

void c_network_session::create_local_peer(
	long peer_index,
	bool remote_peer,
	long observer_channel_index)
{
	s_local_session_peer *local_peer = &m_local_peer_state[peer_index];

	match_assert(THIS_FILE, 8583, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 8584, remote_peer==(observer_channel_index!=NONE));
	match_assert(THIS_FILE, 8586, !local_peer->peer_valid);

	csmemset(local_peer, 0, sizeof(*local_peer));
	local_peer->peer_valid = true;
	local_peer->is_remote_peer = remote_peer;
	local_peer->observer_channel_index = observer_channel_index;
	local_peer->membership_update_number = NONE;
	local_peer->parameters_update_number = NONE;
	local_peer->virtual_couch_update_number = NONE;
	local_peer->vote_state_update_number = NONE;
	local_peer->peer_needs_reestablishment = false;

	if (remote_peer && m_local_pending_mode_transition)
	{
		local_peer->mode_transition_pending = true;
	}

	local_peer->last_message_timestamp = network_time_get();
}

void c_network_session::disconnect_local_peer(long peer_index)
{
	s_local_session_peer *local_peer = get_local_peer(peer_index);

	bool mode_transition_complete = false;
	if (established() && is_host() && local_peer->is_remote_peer && local_peer->mode_transition_pending)
	{
		long other_peer_index;
		bool other_peer_pending = false;

		match_assert(THIS_FILE, 8627, m_local_pending_mode_transition);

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
	match_assert(THIS_FILE, 8720, !m_secure_key_active);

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

void c_network_session::session_membership_add_peer(
	long peer_index,
	s_transport_secure_address const *secure_address,
	bool remote_peer,
	long observer_channel_index,
	s_transport_secure_nonce const *party_nonce)
{
	s_network_session_peer *peer = &m_session_membership.peers[peer_index];

	match_assert(THIS_FILE, 8788, peer_index==m_session_membership.peer_count);
	match_assert(THIS_FILE, 8789, m_session_membership.peer_count<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 8790, secure_address);
	match_assert(THIS_FILE, 8791, !established() || !is_host() || !membership_is_locked());

	m_session_membership.peer_count++;
	csmemset(peer, 0, sizeof(*peer));
	ustrnzcpy(peer->properties.peer_name, L"", NUMBEROF(peer->properties.peer_name));
	ustrnzcpy(peer->properties.peer_session_name, L"", NUMBEROF(peer->properties.peer_session_name));
	peer->properties.peer_map_status = _network_session_map_status_none;
	peer->properties.peer_map_progress_percentage = 0;
	csmemset(peer->user_player_indices, NONE, sizeof(peer->user_player_indices));
	peer->properties.estimated_downstream_bandwidth_bps = 0;
	peer->properties.estimated_upstream_bandwidth_bps = 0;
	peer->properties.nat_type = _online_nat_type_none;
	peer->secure_address = *secure_address;
	if (party_nonce != NULL)
	{
		peer->party_nonce = *party_nonce;
	}
	create_local_peer(peer_index, remote_peer, observer_channel_index);
}

void c_network_session::session_membership_boot_peer(long peer_index, bool notify_peer)
{
	match_assert(THIS_FILE, 8820, established() && is_host());

	if (!membership_is_locked())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] booting peer [#%d] (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			peer_index,
			notify_peer ? "NOTIFY" : "SILENT"));

		if (notify_peer)
		{
			s_network_message_session_boot message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			send_message_to_peer(_session_message_fastest, peer_index, _network_message_session_boot, sizeof(message), &message);
		}
		session_membership_remove_peer_internal(peer_index);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] unable to boot peer [#%d] membership is locked",
			transport_secure_identifier_to_string(&m_session_id),
			peer_index));
	}
}

void c_network_session::session_membership_disband_peer(long peer_index)
{
	match_assert(THIS_FILE, 8855, established() && is_host());
	match_assert(THIS_FILE, 8856, m_local_peer_index!=peer_index);

	NETWORK_EVENT(_network_event_level_message, (
		"session:protocol: [%s] disbanding peer [%s]",
		transport_secure_identifier_to_string(&m_session_id),
		get_peer_description(peer_index)));

	s_network_message_session_disband message;
	csmemset(&message, 0, sizeof(message));
	message.session_id = m_session_id;
	send_message_to_peer(_session_message_fastest, peer_index, _network_message_session_disband, sizeof(message), &message);
	session_membership_remove_peer_internal(peer_index);
}

void c_network_session::session_membership_remove_peer_internal(long peer_index)
{
	long peers_to_move = m_session_membership.peer_count - 1 - peer_index;

	{
		char name[256];
		wchar_string_to_ascii_string(m_session_membership.peers[peer_index].properties.peer_name, name, sizeof(name));
		NETWORK_EVENT(_network_event_level_message, (
			"session:membership: [%s] removing peer [#%d] name [%s]",
			transport_secure_identifier_to_string(&m_session_id),
			peer_index,
			name));
	}

	match_assert(THIS_FILE, 8890, m_session_membership.peer_count>1);
	match_assert(THIS_FILE, 8891, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 8892, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 8893, peer_index!=m_session_host_peer_index);
	match_assert(THIS_FILE, 8894, !established() || !is_host() || !membership_is_locked());

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		long player_index = m_session_membership.peers[peer_index].user_player_indices[user_index];
		if (player_index != NONE)
		{
			session_membership_remove_player_authoritative(player_index);
			match_assert(THIS_FILE, 8907, !TEST_BIT(m_session_membership.player_valid_flags, player_index));
		}
	}
	match_assert(THIS_FILE, 8912, m_session_membership.peers[peer_index].player_count==0);

	for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
	{
		if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
		{
			s_network_session_player *player = &m_session_membership.players[player_index];
			match_assert(THIS_FILE, 8925, player->peer_index>=0 && player->peer_index<m_session_membership.peer_count);
			match_assert(THIS_FILE, 8926, player->peer_index!=peer_index);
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

long c_network_session::find_or_add_player(
	long peer_index,
	long user_index,
	s_player_identifier const *player_identifier,
	word player_flags)
{
	long player_index = NONE;

	match_assert(THIS_FILE, 9005, established() && is_host());
	match_assert(THIS_FILE, 9006, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 9007, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 9008, player_identifier);

	player_index = m_session_membership.peers[peer_index].user_player_indices[user_index];
	if (player_index != NONE)
	{
		s_network_session_player *player = get_player(player_index);
		if (csmemcmp(&player->player_identifier, player_identifier, sizeof(*player_identifier)) != 0)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:membership: [%s] find_or_add_player: peer [#%d] user [#%d] already has player [#%d] with different identifier, removing",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				user_index,
				player_index));
			session_membership_remove_player_authoritative(player_index);
			player_index = NONE;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:membership: [%s] find_or_add_player: peer [#%d] user [#%d] already has correct player [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				user_index,
				player_index));
		}
	}

	if (player_index == NONE)
	{
		long duplicate_player_index = get_player_from_identifier(player_identifier);
		if (duplicate_player_index == NONE)
		{
			bool can_add_player = m_request_handler == NULL ? true : m_request_handler->can_add_player(player_identifier);
			if (can_add_player)
			{
				s_network_session_player_reservation *reservation = NULL;
				bool reservation_found = false;
				reservation_found = find_reservation(player_identifier, &reservation);
				if (reservation_found || get_player_space_available() > 0)
				{
					match_assert(THIS_FILE, 9054, is_dedicated() || m_session_membership.player_count<m_session_parameters.maximum_player_count);
					long test_player_index;
					for (test_player_index = 0; test_player_index < k_network_maximum_players_per_session; test_player_index++)
					{
						if (!TEST_BIT(m_session_membership.player_valid_flags, test_player_index))
						{
							player_index = test_player_index;
							break;
						}
					}
					match_assert(THIS_FILE, 9066, test_player_index<k_network_maximum_players_per_session);
					match_assert(THIS_FILE, 9069, player_index!=NONE);
					session_membership_add_player_authoritative(player_index, peer_index, user_index, player_identifier, player_flags);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"session:membership: [%s] find_or_add_player: session is full (%d players, %d reservations, %d max)",
						transport_secure_identifier_to_string(&m_session_id),
						m_session_membership.player_count,
						get_player_space_reserved(),
						m_session_parameters.maximum_player_count));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:membership: [%s] find_or_add_player: request handler denied player add [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					player_identifier_get_string(player_identifier)));
			}
		}
		else
		{
			s_network_session_player *duplicate_player = get_player(duplicate_player_index);
			match_assert(THIS_FILE, 9095, duplicate_player_index>=0 && duplicate_player_index<k_network_maximum_players_per_session);
			NETWORK_EVENT(_network_event_level_error, (
				"session:membership: [%s] find_or_add_player: peer [#%d] user [#%d] identifier collision with player [#%d] (peer [#%d] user [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				user_index,
				duplicate_player_index,
				duplicate_player->peer_index,
				duplicate_player->peer_user_index));
		}
	}

	return player_index;
}

void c_network_session::session_membership_add_player_authoritative(
	long player_index,
	long peer_index,
	long user_index,
	s_player_identifier const *player_identifier,
	word player_flags)
{
	match_assert(THIS_FILE, 9112, established() && is_host());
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
	match_assert(THIS_FILE, 9134, established() || peer_joining());
	match_assert(THIS_FILE, 9135, player_index>=0 && player_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 9136, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 9137, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 9138, player_identifier);
	match_assert(THIS_FILE, 9141, !TEST_BIT(m_session_membership.player_valid_flags, player_index));
	match_assert(THIS_FILE, 9142, get_player_from_identifier(player_identifier)==NONE);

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

	match_assert(THIS_FILE, 9162, m_session_membership.peers[peer_index].player_count<=k_number_of_users);

	SET_BIT(m_session_membership.player_valid_flags, player_index, true);
	m_session_membership.player_count++;

	if (is_host())
	{
		s_network_session_player_reservation *player_reservation = NULL;
		bool reservation_found = find_reservation(&player->player_identifier, &player_reservation);
		if (reservation_found)
		{
			match_assert(THIS_FILE, 9176, player_reservation!=NULL);
			match_assert(THIS_FILE, 9177, !player_reservation->reservation_filled);
			player_reservation->reservation_filled = true;
		}
	}
}

void c_network_session::session_membership_remove_player_authoritative(long player_index)
{
	match_assert(THIS_FILE, 9189, established() && is_host());
	session_membership_remove_player_internal(player_index);
	m_session_membership.update_number++;
	m_local_session_membership_update_number++;
}

void c_network_session::session_membership_remove_player_internal(long player_index)
{
	s_network_session_player *player = get_player(player_index);

	match_assert(THIS_FILE, 9207, established() || peer_joining());

	if (is_host())
	{
		s_network_session_player_reservation *player_reservation = NULL;
		bool reservation_found = find_reservation(&player->player_identifier, &player_reservation);
		if (reservation_found)
		{
			match_assert(THIS_FILE, 9217, player_reservation!=NULL);
			match_assert(THIS_FILE, 9218, player_reservation->reservation_filled);
			player_reservation->reservation_filled = false;
		}
	}

	match_assert(THIS_FILE, 9224, player->peer_index>=0 && player->peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 9225, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
	match_assert(THIS_FILE, 9226, m_session_membership.peers[player->peer_index].user_player_indices[player->peer_user_index]==player_index);
	match_assert(THIS_FILE, 9227, m_session_membership.peers[player->peer_index].player_count>0);

	m_session_membership.peers[player->peer_index].user_player_indices[player->peer_user_index] = NONE;
	m_session_membership.peers[player->peer_index].player_count--;

	match_assert(THIS_FILE, 9232, m_session_membership.player_count>0);

	SET_BIT(m_session_membership.player_valid_flags, player_index, false);
	m_session_membership.player_count--;
}

void c_network_session::build_peer_properties_update(
	s_network_session_peer_properties const *properties,
	s_network_session_peer_properties const *previous_properties,
	s_network_message_membership_update_peer_properties *update_data) const
{
	match_assert(THIS_FILE, 9245, properties);
	match_assert(THIS_FILE, 9246, update_data);

	if (previous_properties == NULL ||
		ustrncmp(properties->peer_name, previous_properties->peer_name, NUMBEROF(properties->peer_name)) != 0 ||
		ustrncmp(properties->peer_session_name, previous_properties->peer_session_name, NUMBEROF(properties->peer_session_name)) != 0)
	{
		update_data->peer_name_updated = true;
		ustrnzcpy(update_data->peer_name, properties->peer_name, NUMBEROF(update_data->peer_name));
		ustrnzcpy(update_data->peer_session_name, properties->peer_session_name, NUMBEROF(update_data->peer_session_name));

		NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties names changed"));
	}

	if (previous_properties == NULL ||
		properties->peer_map_status != previous_properties->peer_map_status ||
		properties->peer_map_progress_percentage != previous_properties->peer_map_progress_percentage)
	{
		update_data->peer_map_updated = true;
		update_data->peer_map_status = properties->peer_map_status;
		update_data->peer_map_progress_percentage = properties->peer_map_progress_percentage;

		NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties map changed"));
	}

	if (previous_properties == NULL ||
		properties->estimated_downstream_bandwidth_bps != previous_properties->estimated_downstream_bandwidth_bps ||
		properties->estimated_upstream_bandwidth_bps != previous_properties->estimated_upstream_bandwidth_bps ||
		properties->nat_type != previous_properties->nat_type ||
		csmemcmp(&properties->connectivity, &previous_properties->connectivity, sizeof(properties->connectivity)) != 0)
	{
		update_data->peer_connection_updated = true;
		update_data->estimated_downstream_bandwidth_bps = properties->estimated_downstream_bandwidth_bps;
		update_data->estimated_upstream_bandwidth_bps = properties->estimated_upstream_bandwidth_bps;
		update_data->nat_type = properties->nat_type;
		csmemcpy(&update_data->connectivity, &properties->connectivity, sizeof(update_data->connectivity));

		NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties connectivity changed"));
	}
}

void c_network_session::build_membership_update(
	s_network_session_membership const *membership,
	s_network_session_membership const *baseline_membership,
	s_network_message_membership_update *message) const
{
	match_assert(THIS_FILE, 9303, membership);
	match_assert(THIS_FILE, 9304, message);
	match_assert(THIS_FILE, 9305, is_host());

	csmemset(message, 0, sizeof(*message));
	message->session_id = m_session_id;
	message->update_number = membership->update_number;
	message->incremental_update_number = baseline_membership == NULL ? NONE : baseline_membership->update_number;

	match_assert(THIS_FILE, 9311, message->incremental_update_number==NONE || message->incremental_update_number<message->update_number);

	message->server_xuid_valid = message->incremental_update_number == NONE && is_dedicated();
	if (message->server_xuid_valid)
	{
		message->server_xuid = membership->server_xuid;
	}

	long peer_index;
	long player_index;
	long old_to_new_peer_indices[k_network_maximum_machines_per_session];
	long new_to_old_peer_indices[k_network_maximum_machines_per_session];
	csmemset(old_to_new_peer_indices, NONE, sizeof(old_to_new_peer_indices));
	csmemset(new_to_old_peer_indices, NONE, sizeof(new_to_old_peer_indices));

	match_assert(THIS_FILE, 9323, membership->peer_count>=0 && membership->peer_count<=k_network_maximum_machines_per_session);
	if (baseline_membership != NULL)
	{
		match_assert(THIS_FILE, 9327, baseline_membership->peer_count>=0 && baseline_membership->peer_count<=k_network_maximum_machines_per_session);

		for (peer_index = 0; peer_index < baseline_membership->peer_count; peer_index++)
		{
			bool found = false;
			for (long test_peer_index = 0; test_peer_index < membership->peer_count; test_peer_index++)
			{
				if (transport_secure_address_compare(
						&baseline_membership->peers[peer_index].secure_address,
						&membership->peers[test_peer_index].secure_address))
				{
					match_vassert(THIS_FILE, 9340, !found, "c_network_session::build_membership_update: duplicate peer addresses!");
					match_assert(THIS_FILE, 9341, old_to_new_peer_indices[peer_index]==NONE);
					match_assert(THIS_FILE, 9342, new_to_old_peer_indices[test_peer_index]==NONE);
					old_to_new_peer_indices[peer_index] = test_peer_index;
					new_to_old_peer_indices[test_peer_index] = peer_index;
					found = true;
				}
			}
		}
	}

	if (baseline_membership != NULL)
	{
		for (peer_index = 0; peer_index < baseline_membership->peer_count; peer_index++)
		{
			if (old_to_new_peer_indices[peer_index] == NONE)
			{
				s_network_message_membership_update_peer *update_data = &message->peer_updates[message->peer_update_count++];
				s_network_session_peer const *baseline_peer = &baseline_membership->peers[peer_index];
				NETWORK_EVENT(_network_event_level_status, ("session:membership:update: removing peer [#%d]", peer_index));
				match_assert(THIS_FILE, 9364, message->peer_update_count<=NUMBEROF(message->peer_updates));
				update_data->old_peer_index = (short)peer_index;
				update_data->new_peer_index = NONE;
				update_data->peer_address = baseline_peer->secure_address;
				update_data->peer_properties_updated = false;
			}
		}
	}

	for (peer_index = 0; peer_index < membership->peer_count; peer_index++)
	{
		if (new_to_old_peer_indices[peer_index] == NONE)
		{
			s_network_message_membership_update_peer *update_data = &message->peer_updates[message->peer_update_count++];
			s_network_session_peer const *peer = &membership->peers[peer_index];
			NETWORK_EVENT(_network_event_level_status, ("session:membership:update: adding peer [#%d]", peer_index));
			match_assert(THIS_FILE, 9386, message->peer_update_count<=NUMBEROF(message->peer_updates));
			update_data->old_peer_index = NONE;
			update_data->new_peer_index = (short)peer_index;
			update_data->peer_address = peer->secure_address;
			update_data->peer_properties_updated = true;
			update_data->peer_in_session = peer->peer_in_session;
			build_peer_properties_update(&peer->properties, NULL, &update_data->properties_update);
		}
		else
		{
			s_network_session_peer const *peer = &membership->peers[peer_index];
			bool peer_properties_changed = false;

			match_assert(THIS_FILE, 9404, baseline_membership!=NULL);
			match_assert(THIS_FILE, 9405, new_to_old_peer_indices[peer_index]>=0 && new_to_old_peer_indices[peer_index]<baseline_membership->peer_count);

			s_network_session_peer const *baseline_peer = &baseline_membership->peers[new_to_old_peer_indices[peer_index]];
			match_assert(THIS_FILE, 9407, transport_secure_address_compare(&peer->secure_address, &baseline_peer->secure_address));

			if (peer->peer_in_session != baseline_peer->peer_in_session ||
				csmemcmp(&peer->properties, &baseline_peer->properties, sizeof(peer->properties)) != 0)
			{
				peer_properties_changed = true;
				NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: peer properties changed for peer [#%d]", peer_index));
			}

			if (peer_properties_changed || peer_index != new_to_old_peer_indices[peer_index])
			{
				s_network_message_membership_update_peer *update_data = &message->peer_updates[message->peer_update_count++];
				if (!peer_properties_changed)
				{
					NETWORK_EVENT(_network_event_level_status, (
						"session:membership:update: peer properties index changed for peer [#%d]->[#%d]",
						new_to_old_peer_indices[peer_index],
						peer_index));
				}
				match_assert(THIS_FILE, 9429, message->peer_update_count<=NUMBEROF(message->peer_updates));
				update_data->old_peer_index = (short)new_to_old_peer_indices[peer_index];
				update_data->new_peer_index = (short)peer_index;
				update_data->peer_address = peer->secure_address;

				if (peer_properties_changed)
				{
					update_data->peer_properties_updated = true;
					update_data->peer_in_session = peer->peer_in_session;
					build_peer_properties_update(&peer->properties, &baseline_peer->properties, &update_data->properties_update);
				}
			}
		}
	}

	dword preserved_player_mask = 0;

	if (baseline_membership != NULL)
	{
		for (player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(baseline_membership->player_valid_flags, player_index))
			{
				s_network_session_player const *player = &membership->players[player_index];
				s_network_session_player const *baseline_player = &baseline_membership->players[player_index];
				bool preserved = false;

				if (TEST_BIT(membership->player_valid_flags, player_index) &&
					csmemcmp(&player->player_identifier, &baseline_player->player_identifier, sizeof(player->player_identifier)) == 0)
				{
					match_assert(THIS_FILE, 9466, baseline_player->peer_index>=0 && baseline_player->peer_index<baseline_membership->peer_count);
					if (old_to_new_peer_indices[baseline_player->peer_index] != NONE &&
						player->peer_index == old_to_new_peer_indices[baseline_player->peer_index] &&
						player->peer_user_index == baseline_player->peer_user_index)
					{
						preserved = true;
					}
				}

				if (preserved)
				{
					SET_BIT(preserved_player_mask, player_index, true);
				}
				else if (old_to_new_peer_indices[baseline_player->peer_index] == NONE)
				{
					/* the players of a removed peer are removed with it */
				}
				else
				{
					s_network_message_membership_update_player *update_data = &message->player_updates[message->player_update_count++];
					NETWORK_EVENT(_network_event_level_status, ("session:membership:update: player removed [#%d]", player_index));
					match_assert(THIS_FILE, 9492, message->player_update_count<=NUMBEROF(message->player_updates));
					update_data->player_index = (short)player_index;
					update_data->player_update_type = _network_player_update_type_clear;
				}
			}
		}
	}

	for (player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
	{
		if (TEST_BIT(membership->player_valid_flags, player_index))
		{
			s_network_session_player const *player = &membership->players[player_index];
			s_network_session_player const *baseline_player = NULL;
			if (TEST_BIT(preserved_player_mask, player_index))
			{
				baseline_player = &baseline_membership->players[player_index];
			}

			if (baseline_player != NULL &&
				player->controller_index == baseline_player->controller_index &&
				csmemcmp(&player->desired_player_data, &baseline_player->desired_player_data, sizeof(player->desired_player_data)) == 0 &&
				csmemcmp(&player->current_player_data, &baseline_player->current_player_data, sizeof(player->current_player_data)) == 0 &&
				player->player_voice_settings == baseline_player->player_voice_settings &&
				player->player_text_chat == baseline_player->player_text_chat)
			{
				/* the player did not change */
			}
			else
			{
				s_network_message_membership_update_player *update_data = &message->player_updates[message->player_update_count++];
				match_assert(THIS_FILE, 9530, message->player_update_count<=NUMBEROF(message->player_updates));
				update_data->player_index = (short)player_index;

				if (baseline_player == NULL)
				{
					update_data->player_update_type = _network_player_update_type_set;
					update_data->player_identifier = player->player_identifier;
					update_data->peer_index = (short)player->peer_index;
					update_data->peer_user_index = (short)player->peer_user_index;
					update_data->player_flags = player->player_flags;
					NETWORK_EVENT(_network_event_level_status, ("session:membership:update: adding player [#%d]", player_index));
				}
				else
				{
					update_data->player_update_type = _network_player_update_type_update;
					NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: updating player [#%d]", player_index));
					if (player->controller_index != baseline_player->controller_index)
					{
						NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: updating player  [#%d] controller index", player_index));
					}
					if (csmemcmp(&player->desired_player_data, &baseline_player->desired_player_data, sizeof(player->desired_player_data)) != 0)
					{
						NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: updating player [#%d] desired player data", player_index));
					}
					if (csmemcmp(&player->current_player_data, &baseline_player->current_player_data, sizeof(player->current_player_data)) != 0)
					{
						NETWORK_EVENT(_network_event_level_verbose, ("session:membership:update: updating player [#%d] current player data", player_index));
					}
				}

				if (player->controller_index == k_no_controller)
				{
					update_data->player_properties_updated = false;
				}
				else
				{
					update_data->player_properties_updated = true;
					update_data->controller_index = player->controller_index;
					update_data->desired_player_data = player->desired_player_data;
					update_data->current_player_data = player->current_player_data;
					update_data->player_voice_settings = player->player_voice_settings;
					update_data->player_text_chat = player->player_text_chat;
				}
			}
		}
	}

	if (baseline_membership != NULL && membership->leader_peer_index == baseline_membership->leader_peer_index)
	{
		/* the leader did not change */
	}
	else
	{
		message->leader_updated = true;
		message->leader_peer_index = membership->leader_peer_index;
	}

	if (baseline_membership != NULL && membership->virtual_couch_host_peer_index == baseline_membership->virtual_couch_host_peer_index)
	{
		/* the host of the virtual couch did not change */
	}
	else
	{
		message->virtual_couch_host_updated = true;
		message->virtual_couch_host_peer_index = membership->virtual_couch_host_peer_index;
	}
}

/* The members of s_game_variant from game_engine_flags up to game_engine_variant: they are copied as one block, so they are a structure of their own in the original. */
struct s_game_variant_settings
{
	byte data[offsetof(s_game_variant, game_engine_variant) - offsetof(s_game_variant, game_engine_flags)];
};

/* the original copies the parts of a variant one by one here, and the flags twice */
static void game_variant_copy(
	s_game_variant *destination,
	s_game_variant const *source)
{
	destination->flags = source->flags;
	destination->unused2 = source->unused2;
	destination->description_index = source->description_index;
	csstrnzcpy(destination->name, source->name, NUMBEROF(destination->name));
	destination->flags = source->flags;
	destination->game_engine_index = source->game_engine_index;
	*reinterpret_cast<s_game_variant_settings *>(&destination->game_engine_flags) = *reinterpret_cast<s_game_variant_settings const *>(&source->game_engine_flags);
	destination->game_engine_variant = source->game_engine_variant;
}

static bool game_maps_equal(
	s_network_game_description const *games,
	s_network_game_description const *baseline_games,
	long game_count)
{
	for (long game_index = 0; game_index < game_count; game_index++)
	{
		if (games[game_index].map_id != baseline_games[game_index].map_id ||
			csmemcmp(&games[game_index].custom_map_id, &baseline_games[game_index].custom_map_id, sizeof(games[game_index].custom_map_id)) != 0)
		{
			return false;
		}
	}

	return true;
}

static bool game_variants_equal(
	s_network_game_description const *games,
	s_network_game_description const *baseline_games,
	long game_count)
{
	for (long game_index = 0; game_index < game_count; game_index++)
	{
		if (csmemcmp(&games[game_index].variant, &baseline_games[game_index].variant, sizeof(games[game_index].variant)) != 0)
		{
			return false;
		}
	}

	return true;
}

void c_network_session::build_parameters_update(
	s_network_session_parameters const *parameters,
	s_network_session_parameters const *baseline_parameters,
	s_network_message_parameters_update *message) const
{
	match_assert(THIS_FILE, 9650, parameters);
	match_assert(THIS_FILE, 9651, message);

	csmemset(message, 0, sizeof(*message));
	message->session_id = m_session_id;
	message->update_number = parameters->update_number;
	message->incremental_update_number = baseline_parameters == NULL ? NONE : baseline_parameters->update_number;

	match_assert(THIS_FILE, 9657, message->incremental_update_number==NONE || message->incremental_update_number<message->update_number);

	message->server_hosted = is_dedicated();

	if (!baseline_parameters ||
		parameters->session_mode_sequence_number != baseline_parameters->session_mode_sequence_number ||
		parameters->session_mode != baseline_parameters->session_mode)
	{
		message->session_mode_valid = true;
		message->session_mode = parameters->session_mode;
		message->session_mode_sequence_number = parameters->session_mode_sequence_number;
		message->session_mode_request_acknowledgement = m_local_pending_mode_transition;
	}

	if (!baseline_parameters || parameters->language != baseline_parameters->language)
	{
		message->language_valid = true;
		message->language = parameters->language;
	}

	if (!baseline_parameters || parameters->privacy_mode != baseline_parameters->privacy_mode)
	{
		message->privacy_mode_valid = true;
		message->privacy_mode = parameters->privacy_mode;
	}

	if (!baseline_parameters ||
		parameters->maximum_peer_count != baseline_parameters->maximum_peer_count ||
		parameters->maximum_player_count != baseline_parameters->maximum_player_count)
	{
		message->maximum_counts_valid = true;
		message->maximum_peer_count = parameters->maximum_peer_count;
		message->maximum_player_count = parameters->maximum_player_count;
	}

	if (!baseline_parameters ||
		parameters->gateway_session_exists != baseline_parameters->gateway_session_exists ||
		csmemcmp(&parameters->gateway_session_id, &baseline_parameters->gateway_session_id, sizeof(parameters->gateway_session_id)) != 0)
	{
		message->gateway_session_valid = true;
		message->gateway_session_exists = parameters->gateway_session_exists;
		if (message->gateway_session_exists)
		{
			message->gateway_session_id = parameters->gateway_session_id;
		}
	}

	if (!baseline_parameters || parameters->start_mode != baseline_parameters->start_mode)
	{
		message->start_mode_valid = true;
		message->start_mode = parameters->start_mode;
	}

	if (!baseline_parameters || parameters->end_game != baseline_parameters->end_game)
	{
		message->end_game_valid = true;
		message->end_game = parameters->end_game;
	}

	if (!baseline_parameters ||
		parameters->game.campaign_id != baseline_parameters->game.campaign_id ||
		wcsncmp(parameters->game.scenario_path, baseline_parameters->game.scenario_path, NUMBEROF(message->scenario_path)) != 0 ||
		parameters->game.next_game_count != baseline_parameters->game.next_game_count ||
		!game_maps_equal(parameters->game.next_game, baseline_parameters->game.next_game, parameters->game.next_game_count))
	{
		message->map_valid = true;
		message->campaign_id = parameters->game.campaign_id;
		csstrnzcpy(message->scenario_path, parameters->game.scenario_path, NUMBEROF(message->scenario_path));
		message->map_count = parameters->game.next_game_count;
		for (long map_index = 0; map_index < message->map_count; map_index++)
		{
			message->map_ids[map_index] = parameters->game.next_game[map_index].map_id;
			message->secure_map_ids[map_index] = parameters->game.next_game[map_index].custom_map_id;
		}
	}

	if (!baseline_parameters ||
		parameters->game.game_instance != baseline_parameters->game.game_instance)
	{
		message->game_instance_valid = true;
		message->game_instance = parameters->game.game_instance;
	}

	if (!baseline_parameters || parameters->game.random_seed != baseline_parameters->game.random_seed)
	{
		message->random_seed_valid = true;
		message->random_seed = parameters->game.random_seed;
	}

	if (!baseline_parameters || parameters->game.simulation_protocol != baseline_parameters->game.simulation_protocol)
	{
		message->simulation_protocol_valid = true;
		message->simulation_protocol = parameters->game.simulation_protocol;
	}

	if (!baseline_parameters ||
		parameters->game.next_game_count != baseline_parameters->game.next_game_count ||
		!game_variants_equal(parameters->game.next_game, baseline_parameters->game.next_game, parameters->game.next_game_count))
	{
		message->variant_valid = true;
		message->variant_count = parameters->game.next_game_count;
		for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
		{
			game_variant_copy(&message->variants[variant_index], &parameters->game.next_game[variant_index].variant);
		}
	}

	if (!baseline_parameters ||
		parameters->game.initial_participants_exist != baseline_parameters->game.initial_participants_exist ||
		csmemcmp(&parameters->game.initial_machines, &baseline_parameters->game.initial_machines, sizeof(parameters->game.initial_machines)) != 0 ||
		csmemcmp(parameters->game.initial_players, baseline_parameters->game.initial_players, sizeof(parameters->game.initial_players)) != 0)
	{
		message->initial_participants_valid = true;
		message->initial_participants_exist = parameters->game.initial_participants_exist;
		csmemcpy(&message->initial_machines, &parameters->game.initial_machines, sizeof(message->initial_machines));
		csmemcpy(message->initial_players, parameters->game.initial_players, sizeof(message->initial_players));
	}

	if (!baseline_parameters || csmemcmp(&parameters->ui_state, &baseline_parameters->ui_state, sizeof(parameters->ui_state)) != 0)
	{
		message->ui_state_valid = true;
		message->ui_state = parameters->ui_state;
	}

	if (!baseline_parameters || parameters->game.campaign_difficulty != baseline_parameters->game.campaign_difficulty)
	{
		message->campaign_difficulty_valid = true;
		message->campaign_difficulty = parameters->game.campaign_difficulty;
	}

	if (!baseline_parameters ||
		parameters->countdown_timer_active != baseline_parameters->countdown_timer_active ||
		parameters->countdown_timer_msec != baseline_parameters->countdown_timer_msec ||
		parameters->countdown_delayed_reason != baseline_parameters->countdown_delayed_reason ||
		parameters->countdown_delayed_timer != baseline_parameters->countdown_delayed_timer ||
		csmemcmp(&parameters->countdown_delayed_culprit, &baseline_parameters->countdown_delayed_culprit, sizeof(parameters->countdown_delayed_culprit)) != 0)
	{
		message->countdown_valid = true;
		message->countdown_running = parameters->countdown_timer_active;
		message->countdown_timer = parameters->countdown_timer_msec;
		message->countdown_delayed_reason = parameters->countdown_delayed_reason;
		message->countdown_delayed_timer = parameters->countdown_delayed_timer;
		message->countdown_delayed_culprit = parameters->countdown_delayed_culprit;
	}

	if (!baseline_parameters ||
		parameters->remote_session_join_data_exists != baseline_parameters->remote_session_join_data_exists ||
		csmemcmp(&parameters->remote_session_join_data, &baseline_parameters->remote_session_join_data, sizeof(parameters->remote_session_join_data)) != 0)
	{
		message->remote_join_data_valid = true;
		message->remote_join_data_exists = parameters->remote_session_join_data_exists;
		message->remote_join_data = parameters->remote_session_join_data;
	}

	if (!baseline_parameters || parameters->voice_repeater_peer_index != baseline_parameters->voice_repeater_peer_index)
	{
		message->voice_repeater_peer_index_valid = true;
		message->voice_repeater_peer_index = parameters->voice_repeater_peer_index;
	}

	if (!baseline_parameters || parameters->text_chat_repeater_peer_index != baseline_parameters->text_chat_repeater_peer_index)
	{
		message->text_chat_repeater_peer_index_valid = true;
		message->text_chat_repeater_peer_index = parameters->text_chat_repeater_peer_index;
	}
}

void c_network_session::build_virtual_couch_update(
	s_network_session_virtual_couch const *virtual_couch,
	s_network_session_virtual_couch const *baseline_virtual_couch,
	s_network_message_virtual_couch_update *message) const
{
	match_assert(THIS_FILE, 9867, virtual_couch);
	match_assert(THIS_FILE, 9868, message);

	csmemset(message, 0, sizeof(*message));
	message->session_id = m_session_id;
	message->update_number = virtual_couch->update_number;
	message->incremental_update_number = baseline_virtual_couch == NULL ? NONE : baseline_virtual_couch->update_number;

	match_assert(THIS_FILE, 9874, message->incremental_update_number==NONE || message->incremental_update_number<message->update_number);

	message->exists = virtual_couch->exists;
	if (message->exists)
	{
		if (!baseline_virtual_couch ||
			csmemcmp(&virtual_couch->xsession_info, &baseline_virtual_couch->xsession_info, sizeof(virtual_couch->xsession_info)) != 0)
		{
			message->session_info_updated = true;
			message->xsession_info = virtual_couch->xsession_info;
		}

		match_vassert(THIS_FILE, 9890, virtual_couch->xuid_count<=NUMBEROF(message->xuids), "array overflow");

		if (!baseline_virtual_couch ||
			virtual_couch->xuid_count != baseline_virtual_couch->xuid_count ||
			csmemcmp(virtual_couch->xuids, baseline_virtual_couch->xuids, virtual_couch->xuid_count * sizeof(virtual_couch->xuids[0])) != 0)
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

void c_network_session::build_vote_state_update(
	s_network_session_vote_state const *vote_state,
	s_network_session_vote_state const *baseline_vote_state,
	s_network_message_vote_update *message) const
{
	match_assert(THIS_FILE, 9910, vote_state);
	match_assert(THIS_FILE, 9911, message);

	csmemset(message, 0, sizeof(*message));
	message->session_id = m_session_id;
	message->update_number = vote_state->update_number;
	message->incremental_update_number = baseline_vote_state == NULL ? NONE : baseline_vote_state->update_number;

	match_assert(THIS_FILE, 9917, message->incremental_update_number==NONE || message->incremental_update_number<message->update_number);

	if (!baseline_vote_state || vote_state->ballot_type != baseline_vote_state->ballot_type)
	{
		message->ballot_type_valid = true;
		message->ballot_type = vote_state->ballot_type;
	}

	if (vote_state->ballot_type != _ballot_type_none)
	{
		if (vote_state->ballot_type == _ballot_type_boot_player)
		{
			if (!baseline_vote_state ||
				baseline_vote_state->ballot_type != vote_state->ballot_type ||
				csmemcmp(&vote_state->kicked_player_identifier, &baseline_vote_state->kicked_player_identifier, sizeof(vote_state->kicked_player_identifier)) != 0)
			{
				message->kicked_player_valid = true;
				message->kicked_player_identifier = vote_state->kicked_player_identifier;
			}
		}
		else if (vote_state->ballot_type == _ballot_type_custom_match)
		{
			if (!baseline_vote_state ||
				baseline_vote_state->ballot_type != vote_state->ballot_type ||
				_wcsicmp(vote_state->match_variant, baseline_vote_state->match_variant) != 0 ||
				_wcsicmp(vote_state->match_map, baseline_vote_state->match_map) != 0)
			{
				message->match_valid = true;
				wcsncpy_s(message->match_variant, NUMBEROF(message->match_variant), vote_state->match_variant, _TRUNCATE);
				wcsncpy_s(message->match_map, NUMBEROF(message->match_map), vote_state->match_map, _TRUNCATE);
			}
		}

		if (!baseline_vote_state || vote_state->decision != baseline_vote_state->decision)
		{
			message->decision_valid = true;
			message->decision = vote_state->decision;
		}

		if (!baseline_vote_state ||
			csmemcmp(&vote_state->sponsor_identifier, &baseline_vote_state->sponsor_identifier, sizeof(vote_state->sponsor_identifier)) != 0)
		{
			message->sponsor_valid = true;
			message->sponsor_identifier = vote_state->sponsor_identifier;
		}

		if (!baseline_vote_state ||
			vote_state->votes_for != baseline_vote_state->votes_for ||
			vote_state->votes_against != baseline_vote_state->votes_against ||
			vote_state->votes_pending != baseline_vote_state->votes_pending)
		{
			message->vote_totals_valid = true;
			message->votes_for = vote_state->votes_for;
			message->votes_against = vote_state->votes_against;
			message->votes_pending = vote_state->votes_pending;
		}

		if (!baseline_vote_state || vote_state->time_remaining != baseline_vote_state->time_remaining)
		{
			message->time_remaining_valid = true;
			message->time_remaining = vote_state->time_remaining;
		}
	}
}

#ifdef DEBUG
void c_network_session::verify_membership() const
{
	if ((established() || peer_joining()) && m_session_membership.update_number != NONE)
	{
		long peer_index;
		long player_index;
		long player_count = 0;

		match_assert(THIS_FILE, 9994, m_session_membership.update_number>=0);
		match_assert(THIS_FILE, 9995, m_session_membership.peer_count>0 && m_session_membership.peer_count<=k_network_maximum_machines_per_session);
		match_assert(THIS_FILE, 9996, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 9997, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 9998, m_session_membership.leader_peer_index>=0 && m_session_membership.leader_peer_index<m_session_membership.peer_count);

		for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_network_session_peer const *peer = get_peer(peer_index);
			long peer_player_count = 0;
			long user_index;

			{
				s_transport_unique_identifier test_unique_identifier;
				transport_secure_address_extract_identifier(&peer->secure_address, &test_unique_identifier);
				match_assert(THIS_FILE, 10013, get_peer_from_unique_identifier(&test_unique_identifier)==peer_index);
			}

			match_assert(THIS_FILE, 10018, peer->player_count>=0 && peer->player_count<=k_number_of_users);

			for (user_index = 0; user_index < k_number_of_users; user_index++)
			{
				if (peer->user_player_indices[user_index] != NONE)
				{
					s_network_session_player const *player = get_player(peer->user_player_indices[user_index]);
					match_assert(THIS_FILE, 10025, player->peer_index==peer_index);
					match_assert(THIS_FILE, 10026, player->peer_user_index==user_index);
					peer_player_count++;
				}
			}
			match_assert(THIS_FILE, 10031, peer_player_count==peer->player_count);
		}

		for (player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
			{
				s_network_session_player const *player = get_player(player_index);
				match_assert(THIS_FILE, 10041, get_player_from_identifier(&player->player_identifier)==player_index);
				s_network_session_peer const *peer = get_peer(player->peer_index);
				match_assert(THIS_FILE, 10047, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
				match_assert(THIS_FILE, 10048, peer->user_player_indices[player->peer_user_index]==player_index);
				match_assert(THIS_FILE, 10049, peer->player_count>0);
				if (player->controller_index != k_no_controller)
				{
					match_assert(THIS_FILE, 10055, player->controller_index>=0 && player->controller_index<k_number_of_controllers);
				}
				player_count++;
			}
		}
		match_assert(THIS_FILE, 10062, player_count==m_session_membership.player_count);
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
				match_assert(THIS_FILE, 10085, m_local_peer_state[peer_index].peer_valid);
				if (m_local_peer_state[peer_index].observer_channel_index == observer_channel_index)
				{
					match_assert(THIS_FILE, 10088, !found);
					match_assert(THIS_FILE, 10089, !TEST_BIT(peer_tracked_by_observer_flags, peer_index));
					SET_BIT(peer_tracked_by_observer_flags, peer_index, true);
					found = true;
				}
			}
			match_assert(THIS_FILE, 10096, found);
		}

		{
			long peer_index;
			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				match_assert(THIS_FILE, 10106, m_local_peer_state[peer_index].peer_valid);
				if (m_local_peer_state[peer_index].is_remote_peer)
				{
					match_assert(THIS_FILE, 10109, m_local_peer_state[peer_index].observer_channel_index!=NONE);
					match_assert(THIS_FILE, 10110, TEST_BIT(peer_tracked_by_observer_flags, peer_index));
				}
			}
			for (peer_index = m_session_membership.peer_count; peer_index < k_network_maximum_machines_per_session; peer_index++)
			{
				match_assert(THIS_FILE, 10116, !m_local_peer_state[peer_index].peer_valid);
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
						match_assert(THIS_FILE, 10135, local_peer->membership_update_number==NONE || local_peer->membership_update_number<=m_session_transmitted_membership.update_number);
						match_assert(THIS_FILE, 10138, local_peer->parameters_update_number==NONE || local_peer->parameters_update_number<=m_session_transmitted_parameters.update_number);
						match_assert(THIS_FILE, 10141, local_peer->virtual_couch_update_number==NONE || local_peer->virtual_couch_update_number<=m_transmitted_virtual_couch.update_number);
						match_assert(THIS_FILE, 10144, local_peer->vote_state_update_number==NONE || local_peer->vote_state_update_number<=m_transmitted_vote_state.update_number);
					}
					else
					{
						match_assert(THIS_FILE, 10148, local_peer->membership_update_number==NONE);
						match_assert(THIS_FILE, 10149, local_peer->parameters_update_number==NONE);
						match_assert(THIS_FILE, 10150, local_peer->virtual_couch_update_number==NONE);
						match_assert(THIS_FILE, 10151, local_peer->vote_state_update_number==NONE);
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

			match_assert(THIS_FILE, 10175, m_local_pending_mode_transition==peer_transition_pending);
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

void c_network_session::membership_updated() const
{
	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_network_session_peer const *peer = get_peer(peer_index);
		s_local_session_peer const *local_peer = get_local_peer(peer_index);
		if (peer->properties.peer_name[0] && local_peer->observer_channel_index != NONE)
		{
			char peer_name[256];
			wchar_string_to_ascii_string(peer->properties.peer_name, peer_name, sizeof(peer_name));
			m_observer->observer_channel_set_remote_host_name(observer_owner(), local_peer->observer_channel_index, peer_name);
		}
	}
}

void c_network_session::change_local_state_internal(
	long new_state,
	long state_data_size,
	void const *state_data)
{
	match_assert(THIS_FILE, 10285, new_state>=0 && new_state<k_network_session_state_count);
	match_assert(THIS_FILE, 10286, state_data_size<=sizeof(m_local_state_data));

	csmemset(&m_local_state_data, 0, sizeof(m_local_state_data));
	if (state_data != NULL)
	{
		csmemcpy(&m_local_state_data, state_data, state_data_size);
	}
	m_local_state = new_state;
}

void c_network_session::change_local_state_peer_joining(
	long observer_channel_index,
	s_transport_secure_address const *join_address,
	transport_address const *join_usable_address,
	s_network_session_join_request const *join_request)
{
	match_assert(THIS_FILE, 10311, join_request);
	match_assert(THIS_FILE, 10312, join_address);
	match_assert(THIS_FILE, 10313, join_usable_address);

	s_local_state_data_peer_joining state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.observer_channel_index = observer_channel_index;
	state_data.join_remote_address = *join_address;
	state_data.join_usable_address = *join_usable_address;
	state_data.join_initiated_timestamp = network_time_get();
	state_data.join_secure_connection_timestamp = 0;
	state_data.join_request = *join_request;
	transport_secure_nonce_generate(&state_data.join_request.join_nonce);

	reset_connection_state();
	m_session_host_peer_index = 0;
	session_membership_add_peer(0, join_address, true, observer_channel_index, NULL);
	session_membership_add_peer(1, &join_request->joining_machine_address, false, NONE, NULL);
	m_local_peer_index = 1;

	change_local_state_internal(_network_session_state_peer_joining, sizeof(state_data), &state_data);
	check_to_send_peer_join_request();
}

void c_network_session::change_local_state_peer_join_abort()
{
	match_assert(THIS_FILE, 10358, m_local_state==_network_session_state_peer_joining);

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

void c_network_session::change_local_state_peer_established()
{
	s_local_state_data_peer_established state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.established_timestamp = network_time_get();
	reset_connection_state();
	change_local_state_internal(_network_session_state_peer_established, sizeof(state_data), &state_data);
	check_to_send_time_synchronization();
}

void c_network_session::change_local_state_host_established()
{
	if (!is_host())
	{
		bool mode_transition_pending = false;

		match_assert(THIS_FILE, 10460, !waiting_for_initial_update());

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
	match_assert(THIS_FILE, 10495, is_host() && established());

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
	match_assert(THIS_FILE, 10520, is_host() && established());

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
			match_assert(THIS_FILE, 10540, new_host_peer_index>=0 && new_host_peer_index<m_session_membership.peer_count);
			match_assert(THIS_FILE, 10541, new_host_peer_index!=m_local_peer_index);
			state_data.handoff_eligable_peer_mask = FLAG(new_host_peer_index);
		}

		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] host-handoff (%s/%d/%s) started, eligible peers 0x%04X",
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
			"session:protocol: [%s] host-handoff (leaving), nobody else in session, leaving immediately",
			transport_secure_identifier_to_string(&m_session_id)));

		leave_session(true);
	}
}

void c_network_session::change_local_state_host_reestablish(bool handoff_upon_establishment)
{
	match_assert(THIS_FILE, 10569, !is_dedicated());

	if (m_session_membership.peer_count > 1)
	{
		bool becoming_host = !is_host();
		long original_host_peer_index = m_session_host_peer_index;

		match_assert(THIS_FILE, 10577, original_host_peer_index>=0&&original_host_peer_index<m_session_membership.peer_count);

		if (becoming_host)
		{
			match_assert(THIS_FILE, 10583, !waiting_for_initial_update());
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
	match_assert(THIS_FILE, 10672, established() && !is_host() && !leaving_session());
	match_assert(THIS_FILE, 10673, m_session_membership.update_number!=NONE && m_session_membership.peer_count>1);
	match_assert(THIS_FILE, 10675, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 10676, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 10677, m_local_peer_index!=m_session_host_peer_index);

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

void c_network_session::change_local_state_dead(
	e_network_session_death_reason death_reason)
{
	s_local_state_data_dead state_data;
	csmemset(&state_data, 0, sizeof(state_data));
	state_data.death_reason = death_reason;
	change_local_state_internal(_network_session_state_dead, sizeof(state_data), &state_data);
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
	match_assert(THIS_FILE, 10707, m_local_state==_network_session_state_peer_established);
}

void c_network_session::idle_peer_joining()
{
	bool initiate_leave = false;

	match_assert(THIS_FILE, 10721, m_local_state==_network_session_state_peer_joining);

	bool secure_connection_established = m_observer->observer_channel_secure_connection_established(observer_owner(), m_local_state_data.peer_joining.observer_channel_index);
	if (!secure_connection_established)
	{
		long elapsed = network_time_since(m_local_state_data.peer_joining.join_initiated_timestamp);
		if (elapsed > g_network_configuration.session.join_secure_connection_timeout_msec)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:join: [%s] peer join timed out waiting for secure connection to become established (%d > %d msec), aborting join",
				transport_secure_identifier_to_string(&m_session_id),
				elapsed,
				g_network_configuration.session.join_secure_connection_timeout_msec));
			initiate_leave = true;
		}
	}
	else
	{
		if (m_local_state_data.peer_joining.join_secure_connection_timestamp == 0)
		{
			m_local_state_data.peer_joining.join_secure_connection_timestamp = network_time_get();
		}

		if (m_session_membership.update_number != NONE && m_session_parameters.update_number != NONE)
		{
			long initial_update_time = network_time_since(m_local_state_data.peer_joining.join_secure_connection_timestamp);
			long secure_connection_time = network_time_since(m_local_state_data.peer_joining.join_initiated_timestamp) - initial_update_time;

			NETWORK_EVENT(_network_event_level_message, (
				"session:join: [%s] peer join successful, secure connection in %dmsec, initial updates in %dmsec",
				transport_secure_identifier_to_string(&m_session_id),
				secure_connection_time,
				initial_update_time));

			change_local_state_peer_established();

			s_network_message_peer_establish message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			send_message_to_peer(_session_message_reliable, m_session_membership.leader_peer_index, _network_message_peer_establish, sizeof(message), &message);
		}
		else
		{
			match_assert(THIS_FILE, 10773, m_local_state_data.peer_joining.join_secure_connection_timestamp!=0);
			long elapsed = network_time_since(m_local_state_data.peer_joining.join_secure_connection_timestamp);
			if (elapsed > g_network_configuration.session.join_initial_update_timeout_msec)
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:join: [%s] peer join timed out waiting for initial updates (%d > %d msec), aborting join",
					transport_secure_identifier_to_string(&m_session_id),
					elapsed,
					g_network_configuration.session.join_initial_update_timeout_msec));
				initiate_leave = true;
			}
		}
	}

	if (initiate_leave)
	{
		leave_session(false);
	}
	else if (m_local_state == _network_session_state_peer_joining)
	{
		check_to_send_peer_join_request();
	}
}

void c_network_session::idle_peer_join_abort()
{
	match_assert(THIS_FILE, 10805, m_local_state==_network_session_state_peer_join_abort);

	long wait_msec = network_time_since(m_local_state_data.peer_join_abort.join_abort_initiated_timestamp);
	if (wait_msec > g_network_configuration.session.join_abort_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:join: [%s] peer join-abort timed out (%d > %d msec), disconnecting",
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
	match_assert(THIS_FILE, 10830, m_local_state==_network_session_state_peer_leaving);

	long wait_msec = network_time_since(m_local_state_data.peer_leaving.leave_initiated_timestamp);
	if (wait_msec > g_network_configuration.session.leave_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"session:handoff: [%s] peer-leave timed out (%d > %d msec), disconnecting",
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

void c_network_session::idle_host_disband()
{
	match_assert(THIS_FILE, 10853, m_local_state==_network_session_state_host_disband);
	disconnect();
}

void c_network_session::handoff_remove_peer_from_consideration(long peer_index)
{
	s_local_state_data_host_handoff *state_data = &m_local_state_data.host_handoff;

	match_assert(THIS_FILE, 10866, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 10867, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 10869, m_local_state==_network_session_state_host_handoff);

	NETWORK_EVENT(_network_event_level_message, (
		"session:handoff: [%s] removing peer [%s] from consideration",
		transport_secure_identifier_to_string(&m_session_id),
		get_peer_description(peer_index)));

	SET_BIT(state_data->handoff_eligable_peer_mask, peer_index, false);

	if (state_data->handoff_peer_index == peer_index)
	{
		match_assert(THIS_FILE, 10881, state_data->handoff_initiated);
		state_data->handoff_transition_sent = false;
		state_data->handoff_initiated = false;
		state_data->handoff_peer_index = NONE;
		state_data->handoff_selection_timestamp = network_time_get();
	}
}

static bool compare_peers_as_hosts(long peer_index_a, long peer_index_b, long peer_count, s_network_session_peer const *peers)
{
	s_network_session_peer const *peer_a = &peers[peer_index_a];
	s_network_session_peer const *peer_b = &peers[peer_index_b];
	bool result = true;

	match_assert(THIS_FILE, 10905, peers);
	match_assert(THIS_FILE, 10906, peer_index_a>=0 && peer_index_a<peer_count);
	match_assert(THIS_FILE, 10907, peer_index_b>=0 && peer_index_b<peer_count);

	long a_connections = count_bits<dword>(peer_a->properties.connectivity.connectivity_mask);
	long b_connections = count_bits<dword>(peer_b->properties.connectivity.connectivity_mask);
	long a_local_player_count = peer_a->player_count;
	long b_local_player_count = peer_b->player_count;

	if (a_connections > b_connections)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [connect-%d/0x%04X] > peer #%d [connect-%d/0x%04X]",
			peer_index_a,
			a_connections,
			peer_a->properties.connectivity.connectivity_mask,
			peer_index_b,
			b_connections,
			peer_b->properties.connectivity.connectivity_mask));
		result = true;
	}
	else if (a_connections < b_connections)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [connect-%d/0x%04X] < peer #%d [connect-%d/0x%04X]",
			peer_index_a,
			a_connections,
			peer_a->properties.connectivity.connectivity_mask,
			peer_index_b,
			b_connections,
			peer_b->properties.connectivity.connectivity_mask));
		result = false;
	}
	else if (a_local_player_count < b_local_player_count)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [local player count %d] < peer #%d [local player count %d]",
			peer_index_a,
			a_local_player_count,
			peer_index_b,
			b_local_player_count));
		result = true;
	}
	else if (a_local_player_count > b_local_player_count)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [local player count %d] > peer #%d [local player count %d]",
			peer_index_a,
			a_local_player_count,
			peer_index_b,
			b_local_player_count));
		result = false;
	}
	else
	{
		real host_advantage = 0.0f;
		long latency_msec_a = peer_a->properties.connectivity.latency_estimate_msec;
		long latency_msec_b = peer_b->properties.connectivity.latency_estimate_msec;

		match_assert(THIS_FILE, 10954, peer_count>1 && peer_count<=k_network_maximum_machines_per_session);

		long peer_a_upstream_bandwidth_bps = MIN(peer_a->properties.estimated_upstream_bandwidth_bps, g_network_configuration.bandwidth.upstream_bandwidth_desired_bps[peer_count]);
		long peer_b_upstream_bandwidth_bps = MIN(peer_b->properties.estimated_upstream_bandwidth_bps, g_network_configuration.bandwidth.upstream_bandwidth_desired_bps[peer_count]);

		host_advantage += (real)(peer_a_upstream_bandwidth_bps - peer_b_upstream_bandwidth_bps) * g_network_configuration.bandwidth.handoff_bandwidth_weight;
		real weighted_latency_delta = (real)(latency_msec_b - latency_msec_a) * g_network_configuration.bandwidth.handoff_latency_weight;
		if (weighted_latency_delta > 0.0f)
		{
			host_advantage += pow(weighted_latency_delta, g_network_configuration.bandwidth.handoff_latency_exponent);
		}
		else
		{
			host_advantage -= pow(-weighted_latency_delta, g_network_configuration.bandwidth.handoff_latency_exponent);
		}

		NETWORK_EVENT(_network_event_level_message, (
			"session:handoff: compare peer #%d [%dms %.1fkb] %c peer #%d [%dms %.1fkb] (score %.2f)",
			peer_index_a,
			latency_msec_a,
			((real)peer_a_upstream_bandwidth_bps) / 1024.0f,
			(char)(host_advantage > 0.0f ? '>' : (host_advantage < 0.0f ? '<' : '=')),
			peer_index_b,
			latency_msec_b,
			((real)peer_b_upstream_bandwidth_bps) / 1024.0f,
			host_advantage));

		result = host_advantage > 0.3f;
	}

	return result;
}

void c_network_session::idle_host_handoff()
{
	bool abort_host_handoff = false;
	s_local_state_data_host_handoff *state_data = &m_local_state_data.host_handoff;

	match_assert(THIS_FILE, 10989, m_local_state==_network_session_state_host_handoff);
	match_assert(THIS_FILE, 10992, is_host() && established());
	match_assert(THIS_FILE, 10993, m_session_membership.peer_count>1);

	if (state_data->handoff_peer_index == NONE)
	{
		s_network_session_peer const *host_peer = &m_session_membership.peers[m_local_peer_index];
		if (state_data->handoff_eligable_peer_mask != 0)
		{
			dword currently_eligible_peer_mask = state_data->host_leaving ? 0 : FLAG(m_local_peer_index);
			long peer_index;

			for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (TEST_BIT(state_data->handoff_eligable_peer_mask, peer_index))
				{
					s_local_session_peer *local_peer = get_local_peer(peer_index);
					s_network_session_peer const *peer = &m_session_membership.peers[peer_index];
					if (local_peer->membership_update_number == m_session_membership.update_number &&
						local_peer->parameters_update_number == m_session_parameters.update_number &&
						local_peer->virtual_couch_update_number == m_virtual_couch.update_number &&
						local_peer->vote_state_update_number == m_vote_state.update_number)
					{
						if (state_data->host_leaving ||
							peer->properties.connectivity.connectivity_mask == MASK(m_session_membership.peer_count))
						{
							SET_BIT(currently_eligible_peer_mask, peer_index, true);
						}
					}
				}
			}

			/* wait for the others a while, as long as not everybody who may become the host is up to date */
			if ((state_data->handoff_eligable_peer_mask & ~currently_eligible_peer_mask) == 0 ||
				network_time_since(state_data->handoff_selection_timestamp) >= g_network_configuration.session.host_handoff_eligible_timeout_msec)
			{
				long best_peer_index;
				long best_peer_count = 0;
				dword best_peer_mask = 0;
				long best_peer_indices[k_network_maximum_machines_per_session];

				for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
				{
					if (TEST_BIT(currently_eligible_peer_mask, peer_index))
					{
						bool better_peer_exists = false;

						for (long other_peer_index = 0; other_peer_index < m_session_membership.peer_count; other_peer_index++)
						{
							if (TEST_BIT(currently_eligible_peer_mask, other_peer_index) &&
								other_peer_index != peer_index &&
								compare_peers_as_hosts(other_peer_index, peer_index, m_session_membership.peer_count, m_session_membership.peers))
							{
								better_peer_exists = true;
								break;
							}
						}

						if (!better_peer_exists)
						{
							match_assert(THIS_FILE, 11075, best_peer_count<=NUMBEROF(best_peer_indices));
							best_peer_indices[best_peer_count] = peer_index;
							best_peer_count++;
							SET_BIT(best_peer_mask, peer_index, true);
						}
					}
				}

				if (best_peer_count == 0)
				{
					match_assert(THIS_FILE, 11090, currently_eligible_peer_mask==0);
					best_peer_index = NONE;
				}
				else
				{
					if (state_data->handoff_random)
					{
						long random_index = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 11098, 0, static_cast<short>(best_peer_count));
						best_peer_index = best_peer_indices[random_index];
						NETWORK_EVENT(_network_event_level_message, (
							"session:handoff: [%s] host-handoff selected randomly [%d] among best [%d/0x%04X] candidates, chose peer [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							random_index,
							best_peer_count,
							best_peer_mask,
							get_peer_description(best_peer_index)));
					}
					else if (TEST_BIT(best_peer_mask, m_local_peer_index))
					{
						best_peer_index = m_local_peer_index;
						NETWORK_EVENT(_network_event_level_message, (
							"session:handoff: [%s] host-handoff selected ourselves among best [%d/0x%04X] candidates",
							transport_secure_identifier_to_string(&m_session_id),
							best_peer_count,
							best_peer_mask));
					}
					else
					{
						best_peer_index = best_peer_indices[0];
						NETWORK_EVENT(_network_event_level_message, (
							"session:handoff: [%s] host-handoff selected sequentially among best [%d/0x%04X] candidates, chose peer [%s]",
							transport_secure_identifier_to_string(&m_session_id),
							best_peer_count,
							best_peer_mask,
							get_peer_description(best_peer_index)));
					}

					match_assert(THIS_FILE, 11127, best_peer_index>=0 && best_peer_index<k_network_maximum_machines_per_session);
					match_assert(THIS_FILE, 11129, TEST_BIT(state_data->handoff_eligable_peer_mask, best_peer_index) || (best_peer_index==m_local_peer_index && !state_data->host_leaving));
				}

				if (best_peer_index == m_local_peer_index)
				{
					match_assert(THIS_FILE, 11134, !state_data->host_leaving);
					NETWORK_EVENT(_network_event_level_message, (
						"session:handoff: [%s] host-handoff (remain) aborting handoff, we were the best (host up %d down %d latency %d)",
						transport_secure_identifier_to_string(&m_session_id),
						host_peer->properties.estimated_upstream_bandwidth_bps,
						host_peer->properties.estimated_downstream_bandwidth_bps,
						host_peer->properties.connectivity.latency_estimate_msec));
					abort_host_handoff = true;
				}
				else if (best_peer_index != NONE)
				{
					s_network_session_peer const *best_peer = &m_session_membership.peers[best_peer_index];
					NETWORK_EVENT(_network_event_level_message, (
						"session:handoff: [%s] host-handoff (%s) attempting to delegate to peer [%s] (host up %d down %d latency %d)(peer up %d down %d latency %d)",
						transport_secure_identifier_to_string(&m_session_id),
						state_data->host_leaving ? "leaving" : "remain",
						get_peer_description(best_peer_index),
						host_peer->properties.estimated_upstream_bandwidth_bps,
						host_peer->properties.estimated_downstream_bandwidth_bps,
						host_peer->properties.connectivity.latency_estimate_msec,
						best_peer->properties.estimated_upstream_bandwidth_bps,
						best_peer->properties.estimated_downstream_bandwidth_bps,
						best_peer->properties.connectivity.latency_estimate_msec));
					SET_BIT(state_data->handoff_eligable_peer_mask, best_peer_index, false);
					state_data->handoff_peer_index = best_peer_index;
				}
			}
		}
		else
		{
			abort_host_handoff = true;
		}
	}

	if (state_data->handoff_peer_index != NONE)
	{
		match_assert(THIS_FILE, 11190, state_data->handoff_peer_index>=0 && state_data->handoff_peer_index<m_session_membership.peer_count);
		match_assert(THIS_FILE, 11191, state_data->handoff_peer_index!=m_local_peer_index);
		match_assert(THIS_FILE, 11192, state_data->handoff_peer_index!=m_session_host_peer_index);

		if (!state_data->handoff_initiated)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:protocol: [%s] host-handoff (%s) initiated to peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				state_data->host_leaving ? "leaving" : "remain",
				get_peer_description(state_data->handoff_peer_index)));

			s_network_message_host_handoff message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.new_host_peer_index = (short)state_data->handoff_peer_index;
			csmemcpy(&message.new_host_address, &m_session_membership.peers[state_data->handoff_peer_index].secure_address, sizeof(message.new_host_address));
			send_message_to_all_peers(_session_message_reliable, _network_message_host_handoff, sizeof(message), &message);
			state_data->handoff_initiated = true;
			state_data->handoff_initiated_timestamp = network_time_get();
			state_data->handoff_initiate_acknowledged_peer_mask = FLAG(m_local_peer_index);
		}

		if (state_data->handoff_initiated && !state_data->handoff_transition_sent)
		{
			long time_since_initiated = network_time_since(state_data->handoff_initiated_timestamp);
			bool send_transition = false;

			if (state_data->handoff_initiate_acknowledged_peer_mask == MASK(m_session_membership.peer_count))
			{
				NETWORK_EVENT(_network_event_level_message, (
					"session:handoff: [%s] host-handoff (%s) transition to peer [%s] after %dmsec, all peers have replied (%d/0x%04X)",
					transport_secure_identifier_to_string(&m_session_id),
					state_data->host_leaving ? "leaving" : "remain",
					get_peer_description(state_data->handoff_peer_index),
					time_since_initiated,
					m_session_membership.peer_count,
					state_data->handoff_initiate_acknowledged_peer_mask));
				send_transition = true;
			}
			else if (time_since_initiated >= g_network_configuration.session.host_handoff_initiate_timeout_msec)
			{
				if (TEST_BIT(state_data->handoff_initiate_acknowledged_peer_mask, state_data->handoff_peer_index))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:handoff: [%s] host-handoff (%s) transition to peer [%s] after %d>%dmsec, give up on replies (%d/0x%04X)",
						transport_secure_identifier_to_string(&m_session_id),
						state_data->host_leaving ? "leaving" : "remain",
						get_peer_description(state_data->handoff_peer_index),
						time_since_initiated,
						g_network_configuration.session.host_handoff_initiate_timeout_msec,
						m_session_membership.peer_count,
						state_data->handoff_initiate_acknowledged_peer_mask));
					send_transition = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:handoff: [%s] host-handoff (%s) transition to peer [%s] failed after %d>%dmsec, give up on replies (%d/0x%04X)",
						transport_secure_identifier_to_string(&m_session_id),
						state_data->host_leaving ? "leaving" : "remain",
						get_peer_description(state_data->handoff_peer_index),
						time_since_initiated,
						g_network_configuration.session.host_handoff_initiate_timeout_msec,
						m_session_membership.peer_count,
						state_data->handoff_initiate_acknowledged_peer_mask));
					handoff_remove_peer_from_consideration(state_data->handoff_peer_index);
				}
			}

			if (send_transition)
			{
				s_network_message_host_transition message;
				csmemset(&message, 0, sizeof(message));
				message.session_id = m_session_id;
				NETWORK_EVENT(_network_event_level_message, (
					"session:handoff: [%s] host-handoff (%s) sending host-transition to peer [%s]",
					transport_secure_identifier_to_string(&m_session_id),
					state_data->host_leaving ? "leaving" : "remain",
					get_peer_description(state_data->handoff_peer_index)));
				send_message_to_peer(_session_message_reliable, state_data->handoff_peer_index, _network_message_host_transition, sizeof(message), &message);
				state_data->handoff_transition_sent = true;
				state_data->handoff_transition_timestamp = network_time_get();
				m_session_host_transition_peer_index = state_data->handoff_peer_index;
			}
		}

		if (state_data->handoff_transition_sent &&
			network_time_since(state_data->handoff_transition_timestamp) >= g_network_configuration.session.host_handoff_selection_timeout_msec)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:handoff: [%s] host-handoff (%s) to peer [%s] failed after %d>%dmsec, giving up",
				transport_secure_identifier_to_string(&m_session_id),
				state_data->host_leaving ? "leaving" : "remain",
				get_peer_description(state_data->handoff_peer_index),
				network_time_since(state_data->handoff_transition_timestamp),
				g_network_configuration.session.host_handoff_selection_timeout_msec));
			handoff_remove_peer_from_consideration(state_data->handoff_peer_index);
		}
	}
	else if (network_time_since(state_data->handoff_selection_timestamp) >= g_network_configuration.session.host_handoff_selection_delay_msec)
	{
		abort_host_handoff = true;
	}

	if (abort_host_handoff)
	{
		bool host_leaving = state_data->host_leaving;
		change_local_state_host_established();
		if (host_leaving)
		{
			leave_session(true);
		}
	}
}

void c_network_session::reestablish_remove_peer_from_reestablishment(long peer_index)
{
	s_local_state_data_host_reestablish *state_data = &m_local_state_data.host_reestablish;

	match_assert(THIS_FILE, 11326, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 11327, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 11329, m_local_state==_network_session_state_host_reestablish);

	if (!TEST_BIT(state_data->reestablish_leaving_peer_mask, peer_index))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:reestablish: [%s] removing peer [%s] from reestablish set",
			transport_secure_identifier_to_string(&m_session_id),
			get_peer_description(peer_index)));

		SET_BIT(state_data->reestablish_leaving_peer_mask, peer_index, true);
	}
}

void c_network_session::idle_host_reestablish()
{
	s_local_state_data_host_reestablish *state_data = &m_local_state_data.host_reestablish;
	bool reestablishment_complete = false;

	match_assert(THIS_FILE, 11350, m_local_state==_network_session_state_host_reestablish);
	match_assert(THIS_FILE, 11353, is_host() && established());

	check_to_send_host_reestablish();

	if ((state_data->reestablish_acknowledged_peer_mask | state_data->reestablish_leaving_peer_mask) == MASK(m_session_membership.peer_count))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] host-reestablish complete after %dmsec, %d peers all replied (ack/leave 0x%04X/0x%04X)",
			transport_secure_identifier_to_string(&m_session_id),
			network_time_since(state_data->reestablish_timestamp),
			m_session_membership.peer_count,
			state_data->reestablish_acknowledged_peer_mask,
			state_data->reestablish_leaving_peer_mask));

		reestablishment_complete = true;
	}
	else if (network_time_since(state_data->reestablish_timestamp) >= g_network_configuration.session.host_transition_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] host-reestablish giving up (%d>%dmsec), had %d peers, reply ack/leave 0x%04X/0x%04X",
			transport_secure_identifier_to_string(&m_session_id),
			network_time_since(state_data->reestablish_timestamp),
			g_network_configuration.session.host_transition_timeout_msec,
			m_session_membership.peer_count,
			state_data->reestablish_acknowledged_peer_mask,
			state_data->reestablish_leaving_peer_mask));

		reestablishment_complete = true;
	}

	if (reestablishment_complete)
	{
		bool desire_leave_session = state_data->reestablish_host_leaving;
		bool desire_handoff = state_data->reestablish_handoff_upon_establishment;
		dword disband_peer_flags = (MASK(m_session_membership.peer_count) & ~state_data->reestablish_acknowledged_peer_mask) | state_data->reestablish_leaving_peer_mask;

		change_local_state_host_established();

		if (disband_peer_flags != 0)
		{
			for (long peer_index = m_session_membership.peer_count - 1; peer_index >= 0; peer_index--)
			{
				if (peer_index != m_local_peer_index && TEST_BIT(disband_peer_flags, peer_index))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"session:protocol: [%s] host-reestablish give-up disbanding peer [%s]",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index)));

					session_membership_disband_peer(peer_index);
				}
			}
		}

		check_to_send_membership_update();
		check_to_send_parameters_update();
		check_to_send_virtual_couch_update();
		check_to_send_vote_state_update();

		if (desire_leave_session)
		{
			leave_session(false);
		}
		else if (desire_handoff)
		{
			change_local_state_host_handoff(false, NONE, false);
		}
	}
}

void c_network_session::idle_election()
{
	s_local_state_data_election *state_data = &m_local_state_data.election;

	match_assert(THIS_FILE, 11442, !is_dedicated());
	match_assert(THIS_FILE, 11443, m_local_state==_network_session_state_election);
	match_assert(THIS_FILE, 11444, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);

	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		if (peer_index != m_local_peer_index)
		{
			if (TEST_BIT(state_data->participating_peer_mask, peer_index) &&
				network_time_since(state_data->peer_decision_receive_timestamps[peer_index]) >= g_network_configuration.session.election_peer_timeout_msec)
			{
				SET_BIT(state_data->participating_peer_mask, peer_index, false);
				SET_BIT(state_data->refusing_peer_mask, peer_index, true);
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s] electing peer [#%d] has gone quiet, discarding",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}

			if (!TEST_BIT(state_data->participating_peer_mask, peer_index) &&
				!TEST_BIT(state_data->refusing_peer_mask, peer_index) &&
				network_time_since(state_data->initiate_timestamp) >= g_network_configuration.session.election_peer_timeout_msec)
			{
				SET_BIT(state_data->refusing_peer_mask, peer_index, true);
				NETWORK_EVENT(_network_event_level_message, (
					"session:election: [%s]never heard from peer [#%d], discarding",
					transport_secure_identifier_to_string(&m_session_id),
					peer_index));
			}
		}
	}

	if (state_data->current_decision_peer_index == m_local_peer_index)
	{
		long peer_index;
		long refused_count = 0;
		long non_agreeing_count = 0;
		c_network_election_decision_manipulator *current_manipulator = c_network_election_decision_manipulator::create(&state_data->current_decision);

		for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			if (TEST_BIT(state_data->refusing_peer_mask, peer_index))
			{
				refused_count++;
			}
			else
			{
				bool agreeing = current_manipulator->is_agreeing_peer(&m_session_membership.peers[peer_index].secure_address);
				if (!agreeing)
				{
					non_agreeing_count++;
				}
			}
		}

		if (refused_count > 0 &&
			(network_time_since(state_data->initiate_timestamp) < g_network_configuration.session.election_peer_timeout_msec ||
				network_time_since(state_data->last_election_change_timestamp) < g_network_configuration.session.election_ignore_dissension_msec))
		{
			/* give the peers that refused some more time */
		}
		else if (non_agreeing_count == 0)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"session:election: [%s] becoming new host peer [#%d] (%d agreeing peers)",
				transport_secure_identifier_to_string(&m_session_id),
				m_local_peer_index,
				current_manipulator->get_agreeing_peer_count()));
			change_local_state_host_reestablish(true);
		}
	}
	else
	{
		match_assert(THIS_FILE, 11530, state_data->current_decision_peer_index>=0 && state_data->current_decision_peer_index<m_session_membership.peer_count);
		if (TEST_BIT(state_data->refusing_peer_mask, state_data->current_decision_peer_index))
		{
			state_data->current_decision_peer_index = election_generate_initial_decision(&state_data->current_decision);
			state_data->last_election_change_timestamp = network_time_get();
		}
	}

	if (m_local_state == _network_session_state_election)
	{
		bool send_update = false;
		if (state_data->last_election_message_timestamp == 0)
		{
			send_update = true;
		}
		if (!send_update &&
			network_time_since(state_data->last_election_message_timestamp) >= g_network_configuration.session.guaranteed_election_send_interval_msec)
		{
			send_update = true;
		}
		if (!send_update &&
			network_time_difference_msec(state_data->last_election_message_timestamp, state_data->last_election_change_timestamp) > 0)
		{
			long const minimum_send_interval_msec = 500;
			match_assert(THIS_FILE, 11573, state_data->last_election_message_timestamp!=0);
			if (network_time_since(state_data->last_election_message_timestamp) >= minimum_send_interval_msec)
			{
				send_update = true;
			}
		}

		if (send_update)
		{
			s_network_message_election message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.decision = state_data->current_decision;
			send_message_to_all_peers(_session_message_out_of_band, _network_message_election, sizeof(message), &message);
			state_data->last_election_message_timestamp = network_time_get();
		}

		if (network_time_since(state_data->initiate_timestamp) >= g_network_configuration.session.election_failsafe_timeout_msec)
		{
			NETWORK_EVENT(_network_event_level_error, (
				"session:election: [%s] host election hit failsafe timer, aborting",
				transport_secure_identifier_to_string(&m_session_id)));
			disconnect();
		}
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
				match_assert(THIS_FILE, 11622, local_peer->observer_channel_index!=NONE);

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

void c_network_session::check_to_send_peer_join_request()
{
	match_assert(THIS_FILE, 11677, m_local_state==_network_session_state_peer_joining);

	if (m_observer->observer_channel_secure_connection_established(observer_owner(), m_local_state_data.peer_joining.observer_channel_index))
	{
		if (network_time_since(m_local_state_data.peer_joining.last_join_attempt_timestamp) > g_network_configuration.session.join_request_interval_msec ||
			m_local_state_data.peer_joining.last_join_attempt_timestamp == 0)
		{
			s_network_message_join_request message;
			csmemset(&message, 0, sizeof(message));
			message.protocol_version = k_network_protocol_version;
			message.session_id = m_session_id;
			message.join_request = m_local_state_data.peer_joining.join_request;
			m_message_gateway->send_message_directed(
				&m_local_state_data.peer_joining.join_usable_address,
				_network_message_join_request,
				sizeof(message),
				&message);
			m_local_state_data.peer_joining.join_attempt_count++;
			m_local_state_data.peer_joining.last_join_attempt_timestamp = network_time_get();

			NETWORK_EVENT(_network_event_level_status, (
				"session:join: [%s] sent join request",
				transport_secure_identifier_to_string(&m_session_id)));
		}
	}
}

void c_network_session::check_to_send_peer_join_abort()
{
	match_assert(THIS_FILE, 11709, m_local_state==_network_session_state_peer_join_abort);

	if (network_time_since(m_local_state_data.peer_join_abort.last_join_abort_timestamp) > g_network_configuration.session.join_abort_interval_msec)
	{
		match_assert(THIS_FILE, 11715, transport_address_valid(&m_local_state_data.peer_join_abort.join_usable_address));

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
			"session:join: [%s] sent join abort",
			transport_secure_identifier_to_string(&m_session_id)));
	}
}

void c_network_session::check_to_send_peer_leave_request()
{
	match_assert(THIS_FILE, 11737, m_local_state==_network_session_state_peer_leaving);

	if (m_local_state_data.peer_leaving.last_leave_attempt_timestamp == NONE ||
		network_time_since(m_local_state_data.peer_leaving.last_leave_attempt_timestamp) > g_network_configuration.session.leave_request_interval_msec)
	{
		s_network_message_leave_session message;
		csmemset(&message, 0, sizeof(message));
		message.session_id = m_session_id;
		send_message_to_peer(_session_message_fastest, m_session_host_peer_index, _network_message_leave_session, sizeof(message), &message);

		NETWORK_EVENT(_network_event_level_status, (
			"session:leave: [%s] sent leave request",
			transport_secure_identifier_to_string(&m_session_id)));

		m_local_state_data.peer_leaving.last_leave_attempt_timestamp = network_time_get();
	}
}

void c_network_session::check_to_send_host_reestablish()
{
	s_local_state_data_host_reestablish *state_data = &m_local_state_data.host_reestablish;
	bool ok_to_send_to_original_host = false;
	long peer_index;

	match_assert(THIS_FILE, 11767, m_local_state==_network_session_state_host_reestablish);
	match_assert(THIS_FILE, 11769, state_data->resestablish_original_host_peer_index>=0&&state_data->resestablish_original_host_peer_index<m_session_membership.peer_count);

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
					"session:mode: [%s] sending host-reestablish to [%s]",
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

void c_network_session::check_to_send_membership_update()
{
	s_network_message_membership_update incremental_update_message;
	s_network_message_membership_update complete_update_message;
	dword incremental_update_flags = 0;
	dword complete_update_flags = 0;
	long peer_index;

	match_assert(THIS_FILE, 11821, established() && is_host());

	if (m_session_membership.update_number != m_session_transmitted_membership.update_number)
	{
		membership_updated();
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		bool send_update = true;
		send_update = send_update && local_peer->is_remote_peer;

		match_assert(THIS_FILE, 11843, !local_peer->peer_needs_reestablishment || (local_peer->membership_update_number==NONE&& local_peer->parameters_update_number==NONE&& local_peer->virtual_couch_update_number==NONE&& local_peer->vote_state_update_number==NONE));

		send_update = send_update && !local_peer->peer_needs_reestablishment;
		send_update = send_update && m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index);
		send_update = send_update && local_peer->membership_update_number != m_session_membership.update_number;

		if (send_update && m_observer->observer_channel_backlogged(observer_owner(), local_peer->observer_channel_index, _network_message_membership_update))
		{
			send_update = false;
			m_observer->observer_channel_set_waiting_on_backlog(observer_owner(), local_peer->observer_channel_index, _network_message_membership_update);
		}

		if (send_update && m_local_state == _network_session_state_host_reestablish)
		{
			send_update = false;
		}

		if (send_update)
		{
			if (local_peer->membership_update_number == NONE ||
				local_peer->membership_update_number != m_session_transmitted_membership.update_number)
			{
				SET_BIT(complete_update_flags, peer_index, true);
			}
			else
			{
				SET_BIT(incremental_update_flags, peer_index, true);
			}
		}
	}

	if (complete_update_flags != 0)
	{
		build_membership_update(&m_session_membership, NULL, &complete_update_message);
	}
	if (incremental_update_flags != 0)
	{
		build_membership_update(&m_session_membership, &m_session_transmitted_membership, &incremental_update_message);
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		s_network_message_membership_update *update_message = NULL;

		if (TEST_BIT(incremental_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 11898, local_peer->membership_update_number==m_session_transmitted_membership.update_number);
			update_message = &incremental_update_message;
			NETWORK_EVENT(_network_event_level_verbose, (
				"session:membership: [%s] sending incremental update [#%d]->[#%d] to peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				local_peer->membership_update_number,
				m_session_membership.update_number,
				peer_index));
		}
		else if (TEST_BIT(complete_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 11908, local_peer->membership_update_number==NONE || local_peer->membership_update_number!=m_session_transmitted_membership.update_number);
			update_message = &complete_update_message;
			NETWORK_EVENT(_network_event_level_verbose, (
				"session:membership: [%s] sending complete update #-1->[#%d] to peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				m_session_membership.update_number,
				peer_index));
		}

		if (update_message != NULL)
		{
			match_assert(THIS_FILE, 11917, local_peer->is_remote_peer);
			match_assert(THIS_FILE, 11918, local_peer->observer_channel_index!=NONE);
			match_assert(THIS_FILE, 11919, m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index));

			local_peer->membership_update_number = m_session_membership.update_number;
			send_message_to_peer(_session_message_reliable, peer_index, _network_message_membership_update, sizeof(*update_message), update_message);
		}
	}

	csmemcpy(&m_session_transmitted_membership, &m_session_membership, sizeof(m_session_transmitted_membership));
	verify_local_state();
}

void c_network_session::check_to_send_parameters_update()
{
	s_network_message_parameters_update incremental_update_message;
	s_network_message_parameters_update complete_update_message;
	dword incremental_update_flags = 0;
	dword complete_update_flags = 0;
	long peer_index;

	match_assert(THIS_FILE, 11949, established() && is_host());

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		bool send_update = true;
		send_update = send_update && local_peer->is_remote_peer;

		match_assert(THIS_FILE, 11965, !local_peer->peer_needs_reestablishment || (local_peer->membership_update_number==NONE&& local_peer->parameters_update_number==NONE&& local_peer->virtual_couch_update_number==NONE&& local_peer->vote_state_update_number==NONE));

		send_update = send_update && !local_peer->peer_needs_reestablishment;
		send_update = send_update && m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index);
		send_update = send_update && local_peer->parameters_update_number != m_session_parameters.update_number;

		if (send_update && m_observer->observer_channel_backlogged(observer_owner(), local_peer->observer_channel_index, _network_message_parameters_update))
		{
			send_update = false;
			m_observer->observer_channel_set_waiting_on_backlog(observer_owner(), local_peer->observer_channel_index, _network_message_parameters_update);
		}

		if (send_update && m_local_state == _network_session_state_host_reestablish)
		{
			send_update = false;
		}

		if (send_update)
		{
			if (local_peer->parameters_update_number == NONE ||
				local_peer->parameters_update_number != m_session_transmitted_parameters.update_number)
			{
				SET_BIT(complete_update_flags, peer_index, true);
			}
			else
			{
				SET_BIT(incremental_update_flags, peer_index, true);
			}
		}
	}

	if (complete_update_flags != 0)
	{
		build_parameters_update(&m_session_parameters, NULL, &complete_update_message);
	}
	if (incremental_update_flags != 0)
	{
		build_parameters_update(&m_session_parameters, &m_session_transmitted_parameters, &incremental_update_message);
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		s_network_message_parameters_update *update_message = NULL;

		if (TEST_BIT(incremental_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 12020, local_peer->parameters_update_number==m_session_transmitted_parameters.update_number);
			update_message = &incremental_update_message;
		}
		else if (TEST_BIT(complete_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 12026, local_peer->parameters_update_number==NONE || local_peer->parameters_update_number!=m_session_transmitted_parameters.update_number);
			update_message = &complete_update_message;
		}

		if (update_message != NULL)
		{
			match_assert(THIS_FILE, 12032, local_peer->is_remote_peer);
			match_assert(THIS_FILE, 12033, local_peer->observer_channel_index!=NONE);
			match_assert(THIS_FILE, 12034, m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index));

			local_peer->parameters_update_number = m_session_parameters.update_number;
			send_message_to_peer(_session_message_reliable, peer_index, _network_message_parameters_update, sizeof(*update_message), update_message);
		}
	}

	csmemcpy(&m_session_transmitted_parameters, &m_session_parameters, sizeof(m_session_transmitted_parameters));
	verify_local_state();
}

void c_network_session::check_to_send_virtual_couch_update()
{
	s_network_message_virtual_couch_update incremental_update_message;
	s_network_message_virtual_couch_update complete_update_message;
	dword incremental_update_flags = 0;
	dword complete_update_flags = 0;
	long peer_index;

	match_assert(THIS_FILE, 12064, established() && is_host());

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		bool send_update = true;
		send_update = send_update && local_peer->is_remote_peer;

		match_assert(THIS_FILE, 12080, !local_peer->peer_needs_reestablishment || (local_peer->membership_update_number==NONE&& local_peer->parameters_update_number==NONE&& local_peer->virtual_couch_update_number==NONE&& local_peer->vote_state_update_number==NONE));

		send_update = send_update && !local_peer->peer_needs_reestablishment;
		send_update = send_update && m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index);
		send_update = send_update && local_peer->virtual_couch_update_number != m_virtual_couch.update_number;

		if (send_update && m_observer->observer_channel_backlogged(observer_owner(), local_peer->observer_channel_index, _network_message_virtual_couch_update))
		{
			send_update = false;
			m_observer->observer_channel_set_waiting_on_backlog(observer_owner(), local_peer->observer_channel_index, _network_message_virtual_couch_update);
		}

		if (send_update && m_local_state == _network_session_state_host_reestablish)
		{
			send_update = false;
		}

		if (send_update)
		{
			if (local_peer->virtual_couch_update_number == NONE ||
				local_peer->virtual_couch_update_number != m_transmitted_virtual_couch.update_number)
			{
				SET_BIT(complete_update_flags, peer_index, true);
			}
			else
			{
				SET_BIT(incremental_update_flags, peer_index, true);
			}
		}
	}

	if (complete_update_flags != 0)
	{
		build_virtual_couch_update(&m_virtual_couch, NULL, &complete_update_message);
	}
	if (incremental_update_flags != 0)
	{
		build_virtual_couch_update(&m_virtual_couch, &m_transmitted_virtual_couch, &incremental_update_message);
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		s_network_message_virtual_couch_update *update_message = NULL;

		if (TEST_BIT(incremental_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 12135, local_peer->virtual_couch_update_number==m_transmitted_virtual_couch.update_number);
			update_message = &incremental_update_message;
			NETWORK_EVENT(_network_event_level_verbose, (
				"session:virtual_couch: [%s] sending incremental update [#%d]->[#%d] to peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				local_peer->virtual_couch_update_number,
				m_virtual_couch.update_number,
				peer_index));
		}
		else if (TEST_BIT(complete_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 12145, local_peer->virtual_couch_update_number==NONE || local_peer->virtual_couch_update_number!=m_transmitted_virtual_couch.update_number);
			update_message = &complete_update_message;
			NETWORK_EVENT(_network_event_level_verbose, (
				"session:virtual_couch: [%s] sending complete update #-1->[#%d] to peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				m_virtual_couch.update_number,
				peer_index));
		}

		if (update_message != NULL)
		{
			match_assert(THIS_FILE, 12154, local_peer->is_remote_peer);
			match_assert(THIS_FILE, 12155, local_peer->observer_channel_index!=NONE);
			match_assert(THIS_FILE, 12156, m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index));

			local_peer->virtual_couch_update_number = m_virtual_couch.update_number;
			send_message_to_peer(_session_message_reliable, peer_index, _network_message_virtual_couch_update, sizeof(*update_message), update_message);
		}
	}

	csmemcpy(&m_transmitted_virtual_couch, &m_virtual_couch, sizeof(m_transmitted_virtual_couch));
	verify_local_state();
}

void c_network_session::check_to_send_vote_state_update()
{
	s_network_message_vote_update incremental_update_message;
	s_network_message_vote_update complete_update_message;
	dword incremental_update_flags = 0;
	dword complete_update_flags = 0;
	long peer_index;

	match_assert(THIS_FILE, 12186, established() && is_host());

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		bool send_update = true;
		send_update = send_update && local_peer->is_remote_peer;

		match_assert(THIS_FILE, 12202, !local_peer->peer_needs_reestablishment || (local_peer->membership_update_number==NONE&& local_peer->parameters_update_number==NONE&& local_peer->virtual_couch_update_number==NONE&& local_peer->vote_state_update_number==NONE));

		send_update = send_update && !local_peer->peer_needs_reestablishment;
		send_update = send_update && m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index);
		send_update = send_update && local_peer->vote_state_update_number != m_vote_state.update_number;

		if (send_update && m_observer->observer_channel_backlogged(observer_owner(), local_peer->observer_channel_index, _network_message_vote_update))
		{
			send_update = false;
			m_observer->observer_channel_set_waiting_on_backlog(observer_owner(), local_peer->observer_channel_index, _network_message_vote_update);
		}

		if (send_update && m_local_state == _network_session_state_host_reestablish)
		{
			send_update = false;
		}

		if (send_update)
		{
			if (local_peer->vote_state_update_number == NONE ||
				local_peer->vote_state_update_number != m_transmitted_vote_state.update_number)
			{
				SET_BIT(complete_update_flags, peer_index, true);
			}
			else
			{
				SET_BIT(incremental_update_flags, peer_index, true);
			}
		}
	}

	if (complete_update_flags != 0)
	{
		build_vote_state_update(&m_vote_state, NULL, &complete_update_message);
	}
	if (incremental_update_flags != 0)
	{
		build_vote_state_update(&m_vote_state, &m_transmitted_vote_state, &incremental_update_message);
	}

	for (peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		s_local_session_peer *local_peer = get_local_peer(peer_index);
		s_network_message_vote_update *update_message = NULL;

		if (TEST_BIT(incremental_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 12257, local_peer->vote_state_update_number==m_transmitted_vote_state.update_number);
			update_message = &incremental_update_message;
			NETWORK_EVENT(_network_event_level_verbose, (
				"session:vote_state: [%s] sending incremental update [#%d]->[#%d] to peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				local_peer->vote_state_update_number,
				m_vote_state.update_number,
				peer_index));
		}
		else if (TEST_BIT(complete_update_flags, peer_index))
		{
			match_assert(THIS_FILE, 12267, local_peer->vote_state_update_number==NONE || local_peer->vote_state_update_number!=m_transmitted_vote_state.update_number);
			update_message = &complete_update_message;
			NETWORK_EVENT(_network_event_level_verbose, (
				"session:vote_state: [%s] sending complete update #-1->[#%d] to peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				m_vote_state.update_number,
				peer_index));
		}

		if (update_message != NULL)
		{
			match_assert(THIS_FILE, 12276, local_peer->is_remote_peer);
			match_assert(THIS_FILE, 12277, local_peer->observer_channel_index!=NONE);
			match_assert(THIS_FILE, 12278, m_observer->observer_channel_connected(observer_owner(), local_peer->observer_channel_index));

			local_peer->vote_state_update_number = m_vote_state.update_number;
			send_message_to_peer(_session_message_reliable, peer_index, _network_message_vote_update, sizeof(*update_message), update_message);
		}
	}

	csmemcpy(&m_transmitted_vote_state, &m_vote_state, sizeof(m_transmitted_vote_state));
	verify_local_state();
}

void c_network_session::check_to_send_time_synchronization()
{
	match_assert(THIS_FILE, 12304, established() && !is_host());

	s_local_session_peer *local_host_peer = get_local_peer(m_session_host_peer_index);
	match_assert(THIS_FILE, 12308, local_host_peer->is_remote_peer);

	if (m_observer->observer_channel_connected(observer_owner(), local_host_peer->observer_channel_index))
	{
		bool send_synchronization = true;
		if (leaving_session())
		{
			send_synchronization = false;
		}
		else if (m_local_last_time_synchronize_success_timestamp != NONE &&
			network_time_since(m_local_last_time_synchronize_success_timestamp) <= g_network_configuration.session.time_synchronization_interval_msec)
		{
			send_synchronization = false;
		}
		else if (m_local_last_time_synchronize_sent_timestamp != NONE &&
			network_time_since(m_local_last_time_synchronize_sent_timestamp) <= g_network_configuration.session.time_synchronization_retry_msec)
		{
			send_synchronization = false;
		}

		if (send_synchronization)
		{
			s_network_message_time_synchronize message;
			csmemset(&message, 0, sizeof(message));
			message.session_id = m_session_id;
			message.synchronization_stage = _network_time_synchronize_stage_initiate;
			csmemset(message.client_timestamps, NONE, sizeof(message.client_timestamps));
			csmemset(message.authority_timestamps, NONE, sizeof(message.authority_timestamps));
			m_observer->observer_channel_send_message(
				observer_owner(),
				local_host_peer->observer_channel_index,
				true,
				_network_message_time_synchronize,
				sizeof(message),
				&message);
			m_local_last_time_synchronize_sent_timestamp = network_time_get();
		}
	}
}

void c_network_session::handle_disconnection()
{
	NETWORK_EVENT(_network_event_level_message, ("lifecycle: HOST-DISCONNECTED %s", get_type_string(m_session_type)));

	{
		NETWORK_EVENT(_network_event_level_message, (
			"session:protocol: [%s] disconnected from session host",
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
		match_assert(THIS_FILE, 12382, local_host_peer->is_remote_peer);
		match_assert(THIS_FILE, 12383, m_session_host_peer_index!=m_local_peer_index);

		m_observer->observer_channel_reset(observer_owner(), local_host_peer->observer_channel_index);

		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] initiating host election (membership [#%d] peer [%s] of %d)",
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

long c_network_session::election_generate_initial_decision(
	s_network_election_decision *decision) const
{
	match_assert(THIS_FILE, 12427, decision);
	match_assert(THIS_FILE, 12429, m_session_membership.update_number!=NONE && m_session_membership.peer_count>1);
	match_assert(THIS_FILE, 12430, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 12431, m_session_host_peer_index>=0 && m_session_host_peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 12432, m_local_peer_index!=m_session_host_peer_index);

	csmemset(decision, 0, sizeof(*decision));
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

void c_network_session::reset_connection_state()
{
	m_local_connection_identifier++;
	csmemset(m_local_user_player_add, 0, sizeof(m_local_user_player_add));
	m_local_last_time_synchronize_success_timestamp = NONE;
	m_local_last_time_synchronize_sent_timestamp = NONE;
}

bool c_network_session::election_update_decision_connectivity(
	s_network_election_decision *decision,
	s_transport_secure_address const *peer1_address,
	s_transport_secure_address const *peer2_address) const
{
	s_transport_secure_address const *other_peer_address = NULL;
	bool decision_updated = false;

	match_assert(THIS_FILE, 12467, decision);
	match_assert(THIS_FILE, 12468, peer1_address);
	match_assert(THIS_FILE, 12469, peer2_address);

	if (transport_secure_address_compare(&decision->host_address, peer1_address))
	{
		other_peer_address = peer2_address;
	}
	else if (transport_secure_address_compare(&decision->host_address, peer2_address))
	{
		other_peer_address = peer1_address;
	}

	if (other_peer_address)
	{
		c_network_election_decision_manipulator *election_decision = c_network_election_decision_manipulator::create(decision);
		bool was_connected = election_decision->is_connected_peer(other_peer_address);
		if (!was_connected && election_decision->add_connected_peer(other_peer_address) != NONE)
		{
			decision_updated = true;
		}
	}

	return decision_updated;
}

bool c_network_session::election_update_decision_agreement(
	s_network_election_decision *decision,
	s_transport_secure_address const *peer_address,
	bool agreeing) const
{
	bool decision_updated = false;
	bool was_agreeing = false;

	match_assert(THIS_FILE, 12511, decision);
	match_assert(THIS_FILE, 12512, peer_address);

	c_network_election_decision_manipulator *election_decision = c_network_election_decision_manipulator::create(decision);
	was_agreeing = election_decision->is_agreeing_peer(peer_address);

	if (agreeing && !was_agreeing)
	{
		election_decision->add_agreeing_peer(peer_address);
		match_assert(THIS_FILE, 12521, election_decision->is_agreeing_peer(peer_address));
		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] update_decision_agreement: added agreement about peer [#%d] (count now %d of %d)",
			transport_secure_identifier_to_string(&m_session_id),
			decision->host_peer,
			election_decision->get_agreeing_peer_count(),
			m_session_membership.peer_count));
		decision_updated = true;
	}
	else if (!agreeing && was_agreeing)
	{
		election_decision->remove_agreeing_peer(peer_address);
		match_assert(THIS_FILE, 12532, !election_decision->is_agreeing_peer(peer_address));
		NETWORK_EVENT(_network_event_level_message, (
			"session:election: [%s] update_decision_agreement: removed agreement about peer [#%d] (count now %d of %d)",
			transport_secure_identifier_to_string(&m_session_id),
			decision->host_peer,
			election_decision->get_agreeing_peer_count(),
			m_session_membership.peer_count));
		decision_updated = true;
	}

	return decision_updated;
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
		match_assert(THIS_FILE, 12555, local_peer->observer_channel_index!=NONE);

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
		NETWORK_EVENT(_network_event_level_error, ("session:text chat: tried to send message to self!"));
	}
}

void c_network_session::handle_text_chat(
	s_network_message_text_chat const *message)
{
	match_assert(THIS_FILE, 12595, message);
	match_assert(THIS_FILE, 12596, memcmp(&message->header.session_id, &m_session_id, sizeof(m_session_id))==0);

	if (message->header.routed_players != 0)
	{
		if (is_host())
		{
			route_text_chat(message);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("session:text chat: asked to route a packet and we're not the host!"));
		}
	}
	else
	{
		bool handle_message = false;

		switch (message->payload.metadata)
		{
		case _text_chat_metadata_broadcast:
			handle_message = !is_dedicated() || !is_host();
			break;
		case _text_chat_metadata_none:
		case _text_chat_metadata_vote_proposal:
		case _text_chat_metadata_vote:
			handle_message = is_dedicated() && is_host();
			break;
		default:
			for (dword player_index = 0; player_index < message->payload.destination_player_count; player_index++)
			{
				long destination_player_index = get_player_from_identifier(&message->payload.destination_players[player_index]);
				if (destination_player_index != NONE)
				{
					long peer_index = NONE;
					if (TEST_BIT(m_session_membership.player_valid_flags, destination_player_index))
					{
						s_network_session_player const *player = ((c_network_session const *)this)->get_player(destination_player_index);
						peer_index = player->peer_index;
					}
					if (peer_index == m_local_peer_index)
					{
						handle_message = true;
						break;
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("session:text chat: received message for non-existent player"));
				}
			}
			break;
		}

		if (handle_message)
		{
			s_network_text_chat_message decoded_message = { 0 };

			if (m_text_chat_manager->enabled())
			{
				if (decode_text_chat(message, &decoded_message))
				{
					if (is_dedicated() && is_host())
					{
						if (!m_text_chat_manager->handle_incoming_server_message(&decoded_message))
						{
							NETWORK_EVENT(_network_event_level_error, ("session:text chat: text chat manager failed to handle decoded incoming server message"));
						}
					}
					else if (!m_text_chat_manager->handle_incoming_message(&decoded_message))
					{
						NETWORK_EVENT(_network_event_level_error, ("session:text chat: text chat manager failed to handle decoded incoming player message"));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("session:text chat: failed to decoded incoming message"));
				}
			}
		}
	}
}

void c_network_session::route_text_chat(
	s_network_message_text_chat const *message) const
{
	match_assert(THIS_FILE, 12692, message);
	match_assert(THIS_FILE, 12693, is_host());

	s_network_message_text_chat routed_message = { 0 };
	routed_message.header.session_id = m_session_id;
	routed_message.payload = message->payload;

	for (dword player_index = 0; player_index < message->payload.destination_player_count; player_index++)
	{
		if (TEST_BIT(message->header.routed_players, player_index))
		{
			long destination_player_index = get_player_from_identifier(&message->payload.destination_players[player_index]);
			if (destination_player_index != NONE)
			{
				long peer_index = NONE;
				if (TEST_BIT(m_session_membership.player_valid_flags, destination_player_index))
				{
					s_network_session_player const *player = get_player(destination_player_index);
					peer_index = player->peer_index;
				}
				if (peer_index != m_local_peer_index)
				{
					send_text_chat_message(&routed_message, peer_index);
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("session:text chat: tried to route message to non-existent player"));
			}
		}
	}
}

bool c_network_session::encode_text_chat(
	s_network_text_chat_message const *message,
	s_network_message_text_chat *encoded_message) const
{
	match_assert(THIS_FILE, 12739, message);
	match_assert(THIS_FILE, 12740, encoded_message);

	encoded_message->header.session_id = m_session_id;
	encoded_message->header.routed_players = 0;
	encoded_message->payload.metadata = message->metadata;

	if (message->source == k_text_chat_source_dedicated_server)
	{
		match_assert(THIS_FILE, 12754, is_dedicated() && is_host());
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

bool c_network_session::decode_text_chat(
	s_network_message_text_chat const *message,
	s_network_text_chat_message *decoded_message) const
{
	bool success = true;

	match_assert(THIS_FILE, 12794, message);
	match_assert(THIS_FILE, 12795, decoded_message);

	if (message->payload.destination_player_count > k_network_maximum_players_per_session)
	{
		return false;
	}

	decoded_message->session_id = m_session_id;
	decoded_message->metadata = message->payload.metadata;

	if (message->payload.source_is_server)
	{
		decoded_message->source = k_text_chat_source_dedicated_server;
	}
	else
	{
		decoded_message->source = get_player_from_identifier(&message->payload.source_player);
		if (decoded_message->source == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"session:text chat:decode: received message from invalid source: %s",
				player_identifier_get_string(&message->payload.source_player)));
			success = false;
		}
	}

	if (message->payload.metadata == _text_chat_metadata_broadcast)
	{
		decoded_message->destinations = (1 << k_network_maximum_players_per_session) - 1;
	}
	else if (message->payload.destination_player_count > 0)
	{
		for (dword player_index = 0; player_index < message->payload.destination_player_count; player_index++)
		{
			long destination_player_index = get_player_from_identifier(&message->payload.destination_players[player_index]);
			if (destination_player_index != NONE)
			{
				SET_BIT(decoded_message->destinations, destination_player_index, true);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"session:text chat:decode: invalid recipient: %s",
					player_identifier_get_string(&message->payload.destination_players[player_index])));
				success = false;
				break;
			}
		}
	}
	else
	{
		success = false;
	}

	csmemcpy(decoded_message->text, message->payload.text, sizeof(decoded_message->text));

	return success;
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
		NETWORK_EVENT(_network_event_level_error, ("session:text chat: failed to encode outgoing message"));
	}
	else if (!allow_muted && player_index != NONE && player_is_muted(player_index))
	{
		NETWORK_EVENT(_network_event_level_message, ("session:text chat: dropped outgoing message to muted player"));
	}
	else
	{
		if (!direct && peer_index != m_session_host_peer_index)
		{
			s_network_session_peer const *local_peer = ((c_network_session const *)this)->get_peer(m_local_peer_index);
			if (!TEST_BIT(local_peer->properties.connectivity.connectivity_mask, peer_index))
			{
				match_assert(THIS_FILE, 12897, player_index!=NONE);

				/* the host passes the message on */
				s_network_session_player const *player = ((c_network_session const *)this)->get_player(player_index);
				if (encoded_message.payload.destination_player_count == 0)
				{
					match_assert(THIS_FILE, 12905, encoded_message.payload.metadata==_text_chat_metadata_broadcast);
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

void c_network_session::provide_custom_match(s_ballot_custom_match const *custom_match)
{
	if (m_text_chat_manager != NULL)
	{
		m_text_chat_manager->provide_custom_match(custom_match);
	}
}

bool c_network_session::get_passed_ballot(
	e_ballot_type *ballot_type,
	long *boot_player_index,
	s_ballot_custom_match const **custom_match) const
{
	return m_text_chat_manager != NULL ? m_text_chat_manager->get_passed_ballot(ballot_type, boot_player_index, custom_match) : false;
}

void c_network_session::finish_passed_ballot()
{
	if (m_text_chat_manager != NULL)
	{
		m_text_chat_manager->finish_passed_ballot();
	}
}

wchar_t const *c_network_session::get_session_name() const
{
	return m_session_name;
}

bool c_network_session::send_text_chat(
	s_network_text_chat_message *message) const
{
	match_assert(THIS_FILE, 12991, (message->source >= k_text_chat_source_dedicated_server) && (message->source < k_network_maximum_players_per_session));
	match_assert(THIS_FILE, 12993, (message->destinations >= 0) && (message->destinations <= ((1 << (k_network_maximum_players_per_session + 1)) - 1)));

	return m_text_chat_manager->put_text_chat_in_outbox(message);
}

bool c_network_session::receive_text_chat(
	s_network_text_chat_message *message) const
{
	return m_text_chat_manager->get_text_chat_from_inbox(message);
}

void c_network_session::update_reservations()
{
	s_network_session_player_reservation *reservation = m_player_reservations;
	s_network_session_player_reservation *reservation_end = reservation + NUMBEROF(m_player_reservations);

	match_assert(THIS_FILE, 13017, is_host());

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid &&
			reservation->reservation_timeout_msec != k_network_session_player_reservation_timeout_never &&
			network_time_since(reservation->reservation_timestamp) > reservation->reservation_timeout_msec)
		{
			reservation->reservation_valid = false;

			NETWORK_EVENT(_network_event_level_status, (
				"session:reservations: [%s] player reservation removed for player %s due to timeout",
				transport_secure_identifier_to_string(&m_session_id),
				player_identifier_get_string(&reservation->player_identifier)));
		}

		reservation++;
	}
}

long c_network_session::get_player_space_available() const
{
	long space_in_use = get_player_space_reserved() + m_session_membership.player_count;
	long space_available = 0;

	if (space_in_use > m_session_parameters.maximum_player_count)
	{
		match_assert(THIS_FILE, 13048, is_dedicated());
	}
	else
	{
		space_available = m_session_parameters.maximum_player_count - space_in_use;
	}

	match_assert(THIS_FILE, 13055, is_host());
	match_assert(THIS_FILE, 13056, space_available>=0);
	match_assert(THIS_FILE, 13057, is_dedicated() || m_session_membership.player_count <= m_session_parameters.maximum_player_count);
	match_assert(THIS_FILE, 13058, m_session_parameters.maximum_player_count <= k_network_maximum_players_per_session);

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

long c_network_session::get_player_space_reserved() const
{
	s_network_session_player_reservation const *reservation = m_player_reservations;
	s_network_session_player_reservation const *reservation_end = reservation + NUMBEROF(m_player_reservations);
	long space_reserved = 0;

	match_assert(THIS_FILE, 13097, is_host());

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid && !reservation->reservation_filled)
		{
			space_reserved++;
		}

		reservation++;
	}

	match_assert(THIS_FILE, 13111, space_reserved <= k_network_maximum_players_per_session);

	return space_reserved;
}

bool c_network_session::add_player_reservations(
	long player_count,
	long reservation_timeout_msec,
	s_player_identifier const *player_ids,
	long const *player_skill_levels,
	s_transport_secure_nonce const *party_nonce)
{
	bool result = true;

	for (long player_index = 0; player_index < player_count && result; player_index++)
	{
		result = add_player_reservation(reservation_timeout_msec, &player_ids[player_index], player_skill_levels[player_index], party_nonce);
	}

	return result;
}

bool c_network_session::add_player_reservation(
	long reservation_timeout_msec,
	s_player_identifier const *player_id,
	long player_skill_level,
	s_transport_secure_nonce const *party_nonce)
{
	s_network_session_player_reservation *reservation = m_player_reservations;
	s_network_session_player_reservation *reservation_end = reservation + NUMBEROF(m_player_reservations);
	bool result = false;

	match_assert(THIS_FILE, 13142, player_id!=NULL);
	match_assert(THIS_FILE, 13143, party_nonce!=NULL);
	match_assert(THIS_FILE, 13145, reservation_timeout_msec==k_network_session_player_reservation_timeout_never|| reservation_timeout_msec>0);
	match_assert(THIS_FILE, 13147, is_host());
	match_assert(THIS_FILE, 13148, get_player_space_available()>0);

	while (reservation < reservation_end)
	{
		if (!reservation->reservation_valid)
		{
			csmemcpy(&reservation->player_identifier, player_id, sizeof(*player_id));
			reservation->reservation_timestamp = network_time_get();
			reservation->reservation_timeout_msec = reservation_timeout_msec;
			reservation->party_nonce = *party_nonce;
			reservation->player_skill_level = player_skill_level;
			reservation->reservation_valid = true;
			reservation->reservation_filled = player_is_member(&reservation->player_identifier);
			result = true;

			NETWORK_EVENT(_network_event_level_status, (
				"session:reservations: [%s] player reservation added for player %s",
				transport_secure_identifier_to_string(&m_session_id),
				player_identifier_get_string(&reservation->player_identifier)));

			break;
		}

		reservation++;
	}

	return result;
}

bool c_network_session::find_reservation(
	s_player_identifier const *player_id,
	s_network_session_player_reservation const **out_reservation) const
{
	s_network_session_player_reservation const *reservation = m_player_reservations;
	s_network_session_player_reservation const *reservation_end = reservation + NUMBEROF(m_player_reservations);
	bool found_reservation = false;

	match_assert(THIS_FILE, 13184, is_host());
	match_assert(THIS_FILE, 13185, player_id);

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

long c_network_session::remove_player_reservations(
	s_transport_secure_nonce const *party_nonce)
{
	s_network_session_player_reservation *reservation = m_player_reservations;
	s_network_session_player_reservation *reservation_end = reservation + NUMBEROF(m_player_reservations);
	long reservations_removed = 0;

	match_assert(THIS_FILE, 13221, is_host());
	match_assert(THIS_FILE, 13222, party_nonce);

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid &&
			csmemcmp(party_nonce, &reservation->party_nonce, sizeof(*party_nonce)) == 0)
		{
			reservation->reservation_valid = false;
			reservations_removed++;

			NETWORK_EVENT(_network_event_level_status, (
				"session:reservations: [%s] player reservation removed for player %s",
				transport_secure_identifier_to_string(&m_session_id),
				player_identifier_get_string(&reservation->player_identifier)));
		}

		reservation++;
	}

	return reservations_removed;
}

void c_network_session::remove_player_reservation(
	s_player_identifier const *player_id)
{
	s_network_session_player_reservation *reservation = NULL;

	match_assert(THIS_FILE, 13250, is_host());
	match_assert(THIS_FILE, 13251, player_id);

	bool reservation_found = find_reservation(player_id, &reservation);
	match_assert(THIS_FILE, 13254, reservation_found);

	if (reservation_found)
	{
		match_assert(THIS_FILE, 13258, reservation!=NULL);
		match_assert(THIS_FILE, 13259, reservation->reservation_valid);

		reservation->reservation_valid = false;

		NETWORK_EVENT(_network_event_level_status, (
			"session:reservations: [%s] player reservation removed for player %s",
			transport_secure_identifier_to_string(&m_session_id),
			player_identifier_get_string(&reservation->player_identifier)));
	}
}

void c_network_session::time_set(long time_offset)
{
	m_time_exists = true;
	m_time_offset = time_offset;
}

void c_network_session::time_release()
{
	m_time_exists = false;
}

dword c_network_session::time_get() const
{
	match_assert(THIS_FILE, 13290, m_time_exists);
	return network_time_get_exact() + m_time_offset;
}

void c_network_session::register_request_handler(
	c_network_session_request_handler *request_handler)
{
	match_assert(THIS_FILE, 13296, m_request_handler==NULL);
	m_request_handler = request_handler;
}

void c_network_session::deregister_request_handler(
	c_network_session_request_handler *request_handler)
{
	match_assert(THIS_FILE, 13302, request_handler==m_request_handler);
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

bool c_network_session::handle_join_request(
	transport_address const *incoming_address,
	s_network_message_join_request const *message)
{
	long refuse_reason = _network_join_refuse_reason_none;

	match_assert(THIS_FILE, 13352, is_host());

	s_network_session_join_request join_request;
	csmemset(&join_request, 0, sizeof(join_request));
	join_request = message->join_request;

	if (refuse_reason == _network_join_refuse_reason_none)
	{
		refuse_reason = can_accept_join_request(&join_request);
	}

	if (refuse_reason == _network_join_refuse_reason_none && m_request_handler != NULL)
	{
		m_request_handler->handle_join_request(incoming_address, &join_request);
	}
	else
	{
		acknowledge_join_request(incoming_address, &join_request, refuse_reason);
	}

	return true;
}

bool c_network_session::acknowledge_join_request(
	transport_address const *incoming_address,
	s_network_session_join_request const *join_request,
	long initial_refuse_reason)
{
	bool result = false;
	long refuse_reason = initial_refuse_reason;

	if (refuse_reason == _network_join_refuse_reason_none)
	{
		match_assert(THIS_FILE, 13388, is_host());
		match_assert(THIS_FILE, 13389, can_accept_join_request(join_request)==_network_join_refuse_reason_none);

		if (join_accept(
			&join_request->join_nonce,
			&join_request->joining_machine_address,
			join_request->joining_player_count,
			join_request->joining_player_ids,
			join_request->joining_player_skill_levels,
			join_request->create_player_reservations,
			join_request->player_reservation_timeout_msec,
			&join_request->party_nonce,
			&initial_refuse_reason))
		{
			result = true;
		}
		else
		{
			refuse_reason = initial_refuse_reason;
			match_assert(THIS_FILE, 13407, refuse_reason!=_network_join_refuse_reason_none);
		}
	}

	if (!result)
	{
		match_assert(THIS_FILE, 13416, refuse_reason!=_network_join_refuse_reason_none);

		NETWORK_EVENT(_network_event_level_message, (
			"messages:join-request: [%s] join failed, sending refusal (%s) to '%s'",
			transport_secure_identifier_to_string(&m_session_id),
			network_message_join_refuse_get_reason_string(refuse_reason),
			transport_secure_address_get_string(&join_request->joining_machine_address)));

		s_network_message_join_refuse refuse_message;
		csmemset(&refuse_message, 0, sizeof(refuse_message));
		refuse_message.session_id = m_session_id;
		refuse_message.join_refuse_reason = refuse_reason;
		m_message_gateway->send_message_directed(incoming_address, _network_message_join_refuse, sizeof(refuse_message), &refuse_message);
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
		e_campaign_id campaign_id;
		e_map_id map_id;
		if (get_map(&campaign_id, &map_id, &scenario_path))
		{
			wchar_t const *map_name = tag_name_strip_path(scenario_path);
			result = wcscpy_s(map_file_path, maximum_length, L"maps\\") == 0 && wcscat_s(map_file_path, maximum_length, map_name) == 0;
			if (result)
			{
				wchar_t *extension = wcsrchr(map_file_path, L'.');
				wchar_t *pathsep = wcsrchr(map_file_path, L'\\');
				match_assert(THIS_FILE, 13470, pathsep);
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

long c_network_election_decision_manipulator::find_peer(
	s_transport_secure_address const *secure_address) const
{
	long peer_index = NONE;
	s_transport_unique_identifier peer_identifier;

	transport_secure_address_extract_identifier(secure_address, &peer_identifier);

	for (long index = 0; index < peer_count; index++)
	{
		if (csmemcmp(&peer_identifier, &peer_identifiers[index], sizeof(peer_identifier)) == 0)
		{
			peer_index = index;
		}
	}

	return peer_index;
}

long c_network_election_decision_manipulator::find_or_add_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_peer(secure_address);

	if (peer_index == NONE)
	{
		peer_index = add_peer(secure_address);
	}

	return peer_index;
}

long c_network_election_decision_manipulator::add_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = NONE;

	match_assert(THIS_FILE, 13554, find_peer(secure_address)==NONE);

	if ((dword)peer_count < k_network_maximum_machines_per_session)
	{
		peer_index = peer_count++;
		transport_secure_address_extract_identifier(secure_address, &peer_identifiers[peer_index]);
	}

	return peer_index;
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

void c_network_election_decision_manipulator::remove_connected_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_peer(secure_address);

	match_assert(THIS_FILE, 13595, is_connected_peer(secure_address));

	if (peer_index != NONE)
	{
		SET_BIT(connected_peer_mask, peer_index, false);
	}
}

void c_network_election_decision_manipulator::remove_agreeing_peer(
	s_transport_secure_address const *secure_address)
{
	long peer_index = find_peer(secure_address);

	match_assert(THIS_FILE, 13607, is_agreeing_peer(secure_address));

	if (peer_index != NONE)
	{
		SET_BIT(agreeing_peer_mask, peer_index, false);
	}
}

long c_network_election_decision_manipulator::get_connected_peer_count() const
{
	match_assert(THIS_FILE, 13617, !INVALID_BITS(agreeing_peer_mask, peer_count));
	return count_bits(connected_peer_mask);
}

long c_network_election_decision_manipulator::get_agreeing_peer_count() const
{
	match_assert(THIS_FILE, 13623, !INVALID_BITS(agreeing_peer_mask, peer_count));
	return count_bits(agreeing_peer_mask);
}
