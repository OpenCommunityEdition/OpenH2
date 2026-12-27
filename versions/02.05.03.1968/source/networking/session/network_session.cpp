/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_messages.h"
#include "networking/network_constants.h"
#include "networking/network_time.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_security.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\session\\network_session.cpp"

enum
{
	k_peer_join_timeout_msec = 5000,
	k_peer_join_request_interval_msec = 1000,
	k_peer_leave_timeout_msec = 2000
};

/* ---------- globals */

static char const *k_network_session_type_names[k_network_session_type_count] =
{
	"squad",
	"game"
};

static char const *k_network_session_state_names[k_network_session_state_count] =
{
	"none",
	"peer-joining",
	"peer-join-abort",
	"peer-established",
	"peer-leaving",
	"host-established",
	"host-disband",
	"host-handoff-remain",
	"host-handoff-leave",
	"host-reestablish",
	"election",
	"election-failed"
};

/* ---------- public code */

bool c_network_session::initialize_session(long session_type, c_network_message_gateway *message_gateway, c_network_message_handler *message_handler, c_network_observer *observer)
{
	bool success = true;

	match_assert(THIS_FILE, 69, m_session_type==NONE);
	match_assert(THIS_FILE, 70, m_local_state==NONE);

	match_assert(THIS_FILE, 73, session_type>=0 && session_type<k_network_session_type_count);
	m_session_type = session_type;

	match_assert(THIS_FILE, 77, message_gateway);
	match_assert(THIS_FILE, 78, message_handler);
	match_assert(THIS_FILE, 79, observer);
	m_message_gateway = message_gateway;
	m_observer = observer;
	message_handler->register_session(session_type, this);
	observer->register_session(session_type, this);

	m_session_class = NONE;
	m_session_mode = NONE;
	m_session_host_peer_index = NONE;
	csmemset(&m_session_membership, 0, sizeof(m_session_membership));
	m_local_state = _network_session_state_none;
	m_local_peer_index = NONE;

	return success;
}

void c_network_session::destroy_session()
{
	if (m_local_state != NONE)
	{
		disconnect();
		match_assert(THIS_FILE, 108, m_local_state==_network_session_state_none);
	}

	m_local_state = NONE;
	m_session_class = NONE;
	m_session_type = NONE;
	m_message_gateway = NULL;
	m_observer = NULL;
}

bool c_network_session::create_session(long session_class, long secure_key_slot, long secure_key_platform)
{
	bool success = false;
	s_transport_secure_address local_address;

	match_assert(THIS_FILE, 131, disconnected());
	match_assert(THIS_FILE, 132, session_class>=0 && session_class<k_network_session_class_count);

	if (session_class == _network_session_class_offline)
	{
		csmemset(&local_address, 0, sizeof(local_address));
		success = true;
	}
	else if (session_key_create(secure_key_slot, secure_key_platform) && transport_secure_address_get(&local_address, NULL))
	{
		success = true;
	}
	else
	{
		error(_error_silent, "### NET c_network_session::create_session: unable to create session key");
	}

	if (success)
	{
		m_session_class = session_class;
		m_session_mode = 0;
		csmemset(&m_session_membership, 0, sizeof(m_session_membership));
		m_session_host_peer_index = 0;
		m_local_peer_index = 0;
		session_membership_add_peer(0, &local_address, false, NULL, NONE);
		change_local_state_host_established();
	}

	return success;
}

bool c_network_session::join_remote_session(long session_class, long secure_key_slot, long secure_key_platform, s_transport_secure_identifier const *session_id, s_transport_secure_key const *key, s_transport_secure_address const *remote_address)
{
	bool success = false;
	s_transport_secure_address local_address;
	transport_address remote_usable_address;

	match_assert(THIS_FILE, 188, disconnected());
	match_assert(THIS_FILE, 189, session_class>=0 && session_class<k_network_session_class_count);
	match_assert(THIS_FILE, 190, session_class!=_network_session_class_offline);
	match_assert(THIS_FILE, 191, session_id);
	match_assert(THIS_FILE, 192, key);
	match_assert(THIS_FILE, 193, remote_address);

	if (session_key_register(secure_key_slot, secure_key_platform, session_id, key) && transport_secure_address_get(&local_address, NULL))
	{
		if (transport_secure_address_decode(secure_key_slot, secure_key_platform, remote_address, k_network_port_out_of_band, &remote_usable_address))
		{
			success = true;
		}
		else
		{
			error(_error_silent, "### NET c_network_session::join_remote_session: unable to decode remote session's secure address");
		}
	}
	else
	{
		error(_error_silent, "### NET c_network_session::join_remote_session: unable to register session key");
	}

	if (success)
	{
		m_session_class = session_class;
		m_session_mode = NONE;
		csmemset(&m_session_membership, 0, sizeof(m_session_membership));
		m_session_membership.update_number = NONE;
		m_session_host_peer_index = NONE;
		csmemset(m_local_peers, 0, sizeof(m_local_peers));
		m_local_peer_index = NONE;
		change_local_state_peer_joining(&local_address, remote_address, &remote_usable_address);
	}

	return success;
}

void c_network_session::idle()
{
	if (!disconnected())
	{
		switch (m_local_state)
		{
		case _network_session_state_peer_joining:
			idle_peer_joining();
			break;
		case _network_session_state_peer_leaving:
			idle_peer_leaving();
			break;
		}

		if (is_host())
		{
			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				s_local_session_peer *local_peer = get_local_peer(peer_index);

				if (local_peer->is_remote_peer && local_peer->transmitted_update_number != m_session_membership.update_number)
				{
					bool complete_update = local_peer->transmitted_update_number == NONE;

					send_session_update(peer_index, complete_update);
					local_peer->transmitted_update_number = m_session_membership.update_number;
				}
			}

			m_session_membership.updated_peer_mask = 0;
			m_session_membership.updated_player_mask = 0;
		}
	}
}

void c_network_session::leave_session(bool disconnect_immediately)
{
	if (!disconnected() && !leaving_session())
	{
		switch (m_local_state)
		{
		case _network_session_state_peer_established:
			change_local_state_peer_leaving();
			break;

		case _network_session_state_peer_joining:
		case _network_session_state_host_established:
		case _network_session_state_host_handoff_remain:
		case _network_session_state_host_reestablish:
		case _network_session_state_election:
		case _network_session_state_election_failed:
			if (disconnect_immediately)
			{
				// disconnect() is the caller
			}
			else
			{
				disconnect();
			}
			break;

		default:
			match_unreachable(THIS_FILE, 321);
			break;
		}
	}
}

void c_network_session::disconnect()
{
	if (!disconnected())
	{
		leave_session(true);

		for (long peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
		{
			if (m_local_peers[peer_index].peer_valid)
			{
				disconnect_local_peer(peer_index);
			}
		}

		m_local_peer_index = NONE;
		csmemset(&m_session_id, 0, sizeof(m_session_id));
		m_session_mode = NONE;
		m_session_host_peer_index = NONE;
		csmemset(&m_session_membership, 0, sizeof(m_session_membership));
		session_key_discard();
		m_local_state = _network_session_state_none;
	}

	match_assert(THIS_FILE, 367, disconnected());
}

void c_network_session::get_secure_key(s_transport_secure_identifier *session_id, s_transport_secure_key *session_key) const
{
	match_assert(THIS_FILE, 378, !disconnected());
	match_assert(THIS_FILE, 379, m_secure_key_active);

	if (session_id != NULL)
	{
		*session_id = m_session_id;
	}
	if (session_key != NULL)
	{
		*session_key = m_session_key;
	}
}

void c_network_session::get_local_users(long *user_player_indices) const
{
	match_assert(THIS_FILE, 391, !disconnected());
	match_assert(THIS_FILE, 392, user_player_indices);
	match_assert(THIS_FILE, 394, m_local_peer_index>=0 && m_local_peer_index<m_session_membership.peer_count);

	csmemcpy(user_player_indices, m_session_membership.peers[m_local_peer_index].user_player_indices, sizeof(m_session_membership.peers[m_local_peer_index].user_player_indices));
}

bool c_network_session::request_player_add(long user_index, s_player_configuration const *player_configuration)
{
	return false;
}

bool c_network_session::request_player_update(long user_index, s_player_configuration const *player_configuration)
{
	return false;
}

bool c_network_session::request_player_remove(long user_index)
{
	return false;
}

bool c_network_session::join_slots_available(long joining_machine_count, long joining_user_count) const
{
	bool available = true;

	match_assert(THIS_FILE, 437, established() && is_host());

	available = available && m_session_membership.peer_count + joining_machine_count <= k_network_maximum_machines_per_session;
	available = available && m_session_membership.player_count + joining_user_count <= k_network_maximum_players_per_session;

	return available;
}

bool c_network_session::join_accept(long joining_machine_count, long joining_user_count, s_transport_secure_nonce const *join_nonce, char const *joining_machine_user_counts, s_transport_secure_address const *joining_machine_addresses, long *refuse_reason)
{
	long existing_machine_count = 0;
	long new_machine_count = 0;
	bool success = true;
	transport_address joining_usable_addresses[k_network_maximum_machines_per_session];
	long joining_observer_indices[k_network_maximum_machines_per_session];
	long joining_machine_index;

	match_assert(THIS_FILE, 461, joining_machine_count>0 && joining_machine_count<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 462, joining_user_count>=0 && joining_user_count<=k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 463, join_nonce);
	match_assert(THIS_FILE, 464, joining_machine_user_counts);
	match_assert(THIS_FILE, 465, joining_machine_addresses);
	match_assert(THIS_FILE, 466, refuse_reason);

	match_assert(THIS_FILE, 469, join_slots_available(joining_machine_count, joining_user_count));

	csmemset(joining_usable_addresses, 0, sizeof(joining_usable_addresses));
	csmemset(joining_observer_indices, NONE, sizeof(joining_observer_indices));

	for (joining_machine_index = 0; joining_machine_index < joining_machine_count; joining_machine_index++)
	{
		if (transport_secure_address_decode(m_secure_key_slot, m_secure_key_platform, &joining_machine_addresses[joining_machine_index], k_network_port_channel, &joining_usable_addresses[joining_machine_index]))
		{
			long existing_peer_index = NONE;

			for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
			{
				if (csmemcmp(&joining_machine_addresses[joining_machine_index], &m_session_membership.peers[peer_index].secure_address, sizeof(s_transport_secure_address)) == 0)
				{
					existing_peer_index = peer_index;
					break;
				}
			}

			if (existing_peer_index == NONE)
			{
				joining_observer_indices[joining_machine_index] = m_observer->request_channel(m_session_type, &joining_usable_addresses[joining_machine_index]);
				if (joining_observer_indices[joining_machine_index] == NONE)
				{
					error(_error_silent, "### NET c_network_session::join_accept: unable to create observer for machine");
					success = false;
					*refuse_reason = _network_join_refuse_reason_too_many_observers;
				}
				else
				{
					new_machine_count++;
				}
			}
			else
			{
				existing_machine_count++;
			}
		}
		else
		{
			error(_error_silent, "### NET c_network_session::join_accept: unable to decode joining machine's secure address");
			success = false;
			*refuse_reason = _network_join_refuse_reason_address_decode_failed;
		}

		if (!success)
		{
			break;
		}
	}

	if (existing_machine_count > 0 && new_machine_count > 0)
	{
		error(_error_silent, "### NET c_network_session::join_accept: cannot accept %d existing / %d new machines into session", existing_machine_count, new_machine_count);
		success = false;
		*refuse_reason = _network_join_refuse_reason_already_present;
	}

	if (success)
	{
		if (new_machine_count > 0)
		{
			long i;

			match_assert(THIS_FILE, 551, new_machine_count==joining_machine_count);
			match_assert(THIS_FILE, 552, m_session_membership.peer_count+joining_machine_count<=k_network_maximum_machines_per_session);

			for (i = 0; i < joining_machine_count; i++)
			{
				s_network_message_peer_add message;

				csmemset(&message, 0, sizeof(message));
				message.session_type = (word)session_type();
				message.peer_index = (short)(m_session_membership.peer_count + i);
				message.peer_address = joining_machine_addresses[i];
				send_message_to_all_peers(_network_message_peer_add, sizeof(message), &message);
			}

			for (i = 0; i < joining_machine_count; i++)
			{
				session_membership_add_peer(m_session_membership.peer_count, &joining_machine_addresses[i], true, &joining_usable_addresses[i], joining_observer_indices[i]);
				m_observer->initiate_connection(m_session_type, joining_observer_indices[i]);
			}

			m_session_membership.update_number++;
			error(_error_silent, "### NET '%s' session accepted %d/%d new machines/users", get_type_string(m_session_type), joining_machine_count, joining_user_count);
		}
		else
		{
			error(_error_silent, "### NET '%s' session ignoring duplicate join of %d/%d machines/users", get_type_string(m_session_type), joining_machine_count, joining_user_count);
		}
	}
	else
	{
		for (joining_machine_index = 0; joining_machine_index < joining_machine_count; joining_machine_index++)
		{
			if (joining_observer_indices[joining_machine_index] != NONE)
			{
				m_observer->release_channel(m_session_type, joining_observer_indices[joining_machine_index]);
				joining_observer_indices[joining_machine_index] = NONE;
			}
		}
	}

	return success;
}

bool c_network_session::waiting_for_host_connection(transport_address const *incoming_address) const
{
	bool waiting_for_connection = false;

	if (current_local_state() == _network_session_state_peer_joining)
	{
		match_assert(THIS_FILE, 620, transport_address_valid(&m_local_state_data.peer_joining.join_usable_address));
		waiting_for_connection = transport_address_equivalent(incoming_address, &m_local_state_data.peer_joining.join_usable_address, false);
	}

	return waiting_for_connection;
}

bool c_network_session::host_connection_accept(transport_address const *incoming_address, long channel_index)
{
	bool success = false;

	if (waiting_for_host_connection(incoming_address))
	{
		long observer_index;

		match_assert(THIS_FILE, 639, current_local_state()==_network_session_state_peer_joining);

		observer_index = m_observer->register_channel(m_session_type, incoming_address, channel_index);
		if (observer_index != NONE)
		{
			s_local_state_data_peer_joining *peer_joining = &m_local_state_data.peer_joining;

			m_session_mode = 0;
			csmemset(&m_session_membership, 0, sizeof(m_session_membership));
			csmemset(m_local_peers, 0, sizeof(m_local_peers));
			session_membership_add_peer(0, &peer_joining->join_address, true, &peer_joining->join_usable_address, observer_index);
			session_membership_add_peer(1, &peer_joining->joining_local_address, false, NULL, NONE);
			m_session_membership.update_number = NONE;
			m_session_host_peer_index = 0;
			m_local_peer_index = 1;
			change_local_state_peer_established();
			success = true;
		}
	}

	return success;
}

void c_network_session::host_connection_refused(transport_address const *incoming_address)
{
	if (waiting_for_host_connection(incoming_address))
	{
		match_assert(THIS_FILE, 679, current_local_state()==_network_session_state_peer_joining);
		disconnect();
	}
}

bool c_network_session::handle_leave_request(long observer_index)
{
	bool left_successfully = false;

	if (is_host())
	{
		long peer_index = get_peer_from_channel(observer_index);

		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			s_network_session_peer *peer = get_peer(peer_index);
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			s_transport_secure_address peer_address = peer->secure_address;
			transport_address leaving_usable_address = local_peer->usable_address;

			session_membership_remove_peer(peer_index);

			{
				s_network_message_leave_acknowledge message;

				csmemset(&message, 0, sizeof(message));
				message.session_type = (word)session_type();
				m_message_gateway->send_message_directed(&leaving_usable_address, _network_message_leave_acknowledge, sizeof(message), &message);
			}
			{
				s_network_message_peer_remove peer_remove_message;

				csmemset(&peer_remove_message, 0, sizeof(peer_remove_message));
				peer_remove_message.session_type = (word)session_type();
				peer_remove_message.peer_index = (short)peer_index;
				peer_remove_message.peer_address = peer_address;
				send_message_to_all_peers(_network_message_peer_remove, sizeof(peer_remove_message), &peer_remove_message);
			}

			left_successfully = true;
		}
	}

	return left_successfully;
}

void c_network_session::handle_leave_acknowledgement(transport_address const *incoming_address)
{
	if (current_local_state() == _network_session_state_peer_leaving)
	{
		s_local_session_peer *local_host_peer = get_local_peer(m_session_host_peer_index);

		if (transport_address_equivalent(&local_host_peer->usable_address, incoming_address, false))
		{
			disconnect();
		}
		else
		{
			error(_error_silent, "### NET c_network_session::handle_leave_acknowledgement: received leave acknowledgement from an incorrect source");
		}
	}
	else
	{
		error(_error_silent, "### NET c_network_session::handle_leave_acknowledgement: received leave acknowledgement but not trying to leave");
	}
}

bool c_network_session::handle_peer_add(s_network_message_peer_add const *message)
{
	bool success = false;

	match_assert(THIS_FILE, 775, established() && !is_host());
	match_assert(THIS_FILE, 776, message);
	match_assert(THIS_FILE, 777, message->session_type==session_type());

	if (message->peer_index == m_session_membership.peer_count && m_session_membership.peer_count < k_network_maximum_machines_per_session)
	{
		transport_address usable_address;

		if (transport_secure_address_decode(m_secure_key_slot, m_secure_key_platform, &message->peer_address, k_network_port_channel, &usable_address))
		{
			long observer_index = m_observer->request_channel(m_session_type, &usable_address);

			if (observer_index != NONE)
			{
				session_membership_add_peer(message->peer_index, &message->peer_address, true, &usable_address, observer_index);
				success = true;
			}
			else
			{
				error(_error_silent, "### NET handle_peer_add: couldn't allocate observer for new peer!");
			}
		}
		else
		{
			error(_error_silent, "### NET handle_peer_add: couldn't decode peer address!");
		}
	}
	else
	{
		error(_error_silent, "### NET handle_peer_add: peer %d is not at end of session (%d)", message->peer_index, m_session_membership.peer_count);
	}

	return success;
}

bool c_network_session::handle_peer_remove(s_network_message_peer_remove const *message)
{
	bool success = false;

	match_assert(THIS_FILE, 819, established() && !is_host());
	match_assert(THIS_FILE, 820, message);
	match_assert(THIS_FILE, 821, message->session_type==session_type());

	if (message->peer_index >= 0 && message->peer_index < m_session_membership.peer_count)
	{
		s_network_session_peer *peer = get_peer(message->peer_index);

		if (csmemcmp(&peer->secure_address, &message->peer_address, sizeof(peer->secure_address)) == 0)
		{
			if (message->peer_index == m_session_host_peer_index)
			{
				error(_error_silent, "### NET handle_peer_remove: tried to remove the host (peer %d)", message->peer_index);
			}
			else if (message->peer_index == m_local_peer_index)
			{
				error(_error_silent, "### NET handle_peer_remove: tried to remove us! (peer %d)", message->peer_index);
			}
			else
			{
				session_membership_remove_peer(message->peer_index);
				success = true;
			}
		}
		else
		{
			error(_error_silent, "### NET handle_peer_remove: peer %d address does not match supplied address", message->peer_index);
		}
	}
	else
	{
		error(_error_silent, "### NET handle_peer_remove: peer %d is not valid in [0, %d)", message->peer_index, m_session_membership.peer_count);
	}

	return success;
}

bool c_network_session::handle_session_update(s_network_message_session_update const *message)
{
	match_assert(THIS_FILE, 865, established() && !is_host());

	return false;
}

bool c_network_session::attempt_channel_reconnection(long observer_index, bool ever_connected)
{
	long peer_index = get_peer_from_channel(observer_index);
	bool attempt_reconnection = false;

	if (peer_index != NONE)
	{
		s_network_session_peer *peer = get_peer(peer_index);

		if (is_host() && !ever_connected && peer->player_count == 0)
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

void c_network_session::notify_channel_disconnection(long observer_index)
{
	long peer_index = get_peer_from_channel(observer_index);
}

void c_network_session::notify_channel_died(long observer_index)
{
	long peer_index = get_peer_from_channel(observer_index);
}

long c_network_session::find_channel(long channel_index)
{
	return m_observer->find_channel(m_session_type, channel_index);
}

bool c_network_session::channel_is_authoritative(long channel_index)
{
	bool channel_authoritative = false;

	if (established() && !is_host())
	{
		long observer_index = m_observer->find_channel(m_session_type, channel_index);
		long peer_index = get_peer_from_channel(observer_index);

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
		type_string = k_network_session_type_names[session_type];
	}

	return type_string;
}

char const *c_network_session::get_state_string()
{
	long current_state = current_local_state();

	match_assert(THIS_FILE, 977, current_state>=0 && current_state<k_network_session_state_count);

	return k_network_session_state_names[current_state];
}

char const *c_network_session::get_mode_string()
{
	return "not-implemented";
}

/* ---------- private code */

s_network_session_peer *c_network_session::get_peer(long peer_index)
{
	match_assert(THIS_FILE, 996, m_session_mode!=NONE);
	match_assert(THIS_FILE, 997, peer_index>=0 && peer_index<m_session_membership.peer_count);

	return &m_session_membership.peers[peer_index];
}

c_network_session::s_local_session_peer *c_network_session::get_local_peer(long peer_index)
{
	s_local_session_peer *local_peer = &m_local_peers[peer_index];

	match_assert(THIS_FILE, 1008, peer_index>=0 && peer_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 1009, local_peer->peer_valid);

	return local_peer;
}

long c_network_session::get_peer_from_channel(long observer_index)
{
	long result = NONE;

	for (long peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
	{
		if (m_local_peers[peer_index].peer_valid && m_local_peers[peer_index].observer_index == observer_index)
		{
			result = peer_index;
			break;
		}
	}

	return result;
}

void c_network_session::disconnect_local_peer(long peer_index)
{
	s_local_session_peer *local_peer = get_local_peer(peer_index);

	if (local_peer->observer_index != NONE)
	{
		m_observer->release_channel(m_session_type, local_peer->observer_index);
		local_peer->observer_index = NONE;
	}
	csmemset(local_peer, 0, sizeof(*local_peer));
}

bool c_network_session::session_key_create(long secure_key_slot, long secure_key_platform)
{
	bool success = false;
	s_transport_secure_identifier secure_identifier;
	s_transport_secure_key secure_key;

	session_key_discard();
	match_assert(THIS_FILE, 1066, !m_secure_key_active);

	if (transport_secure_key_create(secure_key_slot, secure_key_platform) && transport_secure_key_get(secure_key_slot, &secure_identifier, &secure_key))
	{
		m_secure_key_active = true;
		m_session_id = secure_identifier;
		m_session_key = secure_key;
		m_secure_key_slot = secure_key_slot;
		m_secure_key_platform = secure_key_platform;
		success = true;
	}

	return success;
}

bool c_network_session::session_key_register(long secure_key_slot, long secure_key_platform, s_transport_secure_identifier const *session_id, s_transport_secure_key const *session_key)
{
	bool success = false;

	session_key_discard();
	match_assert(THIS_FILE, 1096, !m_secure_key_active);

	if (transport_secure_key_register(secure_key_slot, secure_key_platform, false, session_id, session_key))
	{
		m_secure_key_active = true;
		m_session_id = *session_id;
		m_session_key = *session_key;
		m_secure_key_slot = secure_key_slot;
		m_secure_key_platform = secure_key_platform;
		success = true;
	}

	return success;
}

void c_network_session::session_key_discard()
{
	if (m_secure_key_active)
	{
		transport_secure_key_discard(m_secure_key_slot);
		csmemset(&m_session_id, 0, sizeof(m_session_id));
		csmemset(&m_session_key, 0, sizeof(m_session_key));
		m_secure_key_slot = NONE;
		m_secure_key_platform = NONE;
		m_secure_key_active = false;
	}
}

void c_network_session::session_membership_add_peer(long peer_index, s_transport_secure_address const *secure_address, bool remote_peer, transport_address const *usable_address, long observer_index)
{
	s_network_session_peer *peer = &m_session_membership.peers[peer_index];
	s_local_session_peer *local_peer = &m_local_peers[peer_index];

	match_assert(THIS_FILE, 1144, peer_index==m_session_membership.peer_count);
	match_assert(THIS_FILE, 1145, m_session_membership.peer_count<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 1146, secure_address);
	if (remote_peer)
	{
		match_assert(THIS_FILE, 1149, transport_address_valid(usable_address));
		match_assert(THIS_FILE, 1150, observer_index!=NONE);
	}
	else
	{
		match_assert(THIS_FILE, 1154, usable_address==NULL);
		match_assert(THIS_FILE, 1155, observer_index==NONE);
	}

	m_session_membership.peer_count++;
	csmemset(peer, 0, sizeof(*peer));
	ustrnzcpy(peer->peer_name, L"", k_network_session_peer_name_length);
	csmemset(peer->user_player_indices, NONE, sizeof(peer->user_player_indices));
	peer->secure_address = *secure_address;

	match_assert(THIS_FILE, 1167, !local_peer->peer_valid);
	csmemset(local_peer, 0, sizeof(*local_peer));
	local_peer->peer_valid = true;
	local_peer->is_remote_peer = remote_peer;
	local_peer->observer_index = observer_index;
	if (remote_peer)
	{
		local_peer->usable_address = *usable_address;
	}
	local_peer->transmitted_update_number = NONE;

	if (is_host())
	{
		SET_FLAG(m_session_membership.updated_peer_mask, peer_index, true);
	}
}

void c_network_session::session_membership_remove_peer(long peer_index)
{
	long peers_to_move = m_session_membership.peer_count - 1 - peer_index;

	match_assert(THIS_FILE, 1191, peer_index>=0 && peer_index<m_session_membership.peer_count);
	match_assert(THIS_FILE, 1192, peer_index!=m_local_peer_index);
	match_assert(THIS_FILE, 1193, peer_index!=m_session_host_peer_index);

	disconnect_local_peer(peer_index);

	for (long player_index = 0; player_index < m_session_membership.player_count; player_index++)
	{
		// the players of the peer stay
	}

	if (peers_to_move > 0)
	{
		/* an original bug: this is the number of peers, not of bytes */
		csmemmove(&m_session_membership.peers[peer_index], &m_session_membership.peers[peer_index + 1], peers_to_move);
		csmemmove(&m_local_peers[peer_index], &m_local_peers[peer_index + 1], peers_to_move);

		if (m_session_host_peer_index >= peer_index)
		{
			m_session_host_peer_index--;
		}
		if (m_local_peer_index >= peer_index)
		{
			m_local_peer_index--;
		}

		if (is_host())
		{
			for (long i = peer_index; i < m_session_membership.peer_count - 1; i++)
			{
				bool updated = TEST_FLAG(m_session_membership.updated_peer_mask, i + 1);
				SET_FLAG(m_session_membership.updated_peer_mask, i, updated);
			}
		}
	}

	SET_FLAG(m_session_membership.updated_peer_mask, m_session_membership.peer_count - 1, false);
	csmemset(&m_session_membership.peers[m_session_membership.peer_count - 1], 0, sizeof(m_session_membership.peers[0]));
	csmemset(&m_local_peers[m_session_membership.peer_count - 1], 0, sizeof(m_local_peers[0]));
	m_session_membership.peer_count--;
}

void c_network_session::send_session_update(long peer_index, bool complete_update)
{
	s_local_session_peer *local_peer = get_local_peer(peer_index);
	s_network_message_session_update message;

	match_assert(THIS_FILE, 1254, local_peer->is_remote_peer);
	match_assert(THIS_FILE, 1255, local_peer->observer_index!=NONE);

	csmemset(&message, 0, sizeof(message));
	message.complete_update = complete_update;
	message.update_number = m_session_membership.update_number;
	send_message_to_peer(peer_index, _network_message_session_update, sizeof(message), &message);
}

void c_network_session::change_local_state_internal(long new_state, long state_data_size, void const *state_data)
{
	match_assert(THIS_FILE, 1302, new_state>=0 && new_state<k_network_session_state_count);
	match_assert(THIS_FILE, 1303, state_data_size<=sizeof(m_local_state_data));

	csmemset(&m_local_state_data, 0, sizeof(m_local_state_data));
	if (state_data != NULL)
	{
		csmemcpy(&m_local_state_data, state_data, state_data_size);
	}
	m_local_state = new_state;
}

void c_network_session::change_local_state_peer_joining(s_transport_secure_address const *local_address, s_transport_secure_address const *join_address, transport_address const *join_usable_address)
{
	s_local_state_data_peer_joining state_data;

	match_assert(THIS_FILE, 1328, local_address);
	match_assert(THIS_FILE, 1329, join_address);
	match_assert(THIS_FILE, 1330, join_usable_address);

	csmemset(&state_data, 0, sizeof(state_data));
	state_data.join_address = *join_address;
	state_data.join_usable_address = *join_usable_address;
	state_data.joining_local_address = *local_address;
	state_data.join_initiated_timestamp = network_time_get();
	transport_secure_nonce_generate(&state_data.join_nonce);

	change_local_state_internal(_network_session_state_peer_joining, sizeof(state_data), &state_data);
	check_to_send_peer_join_request();
}

void c_network_session::change_local_state_peer_established()
{
	change_local_state_internal(_network_session_state_peer_established, 0, NULL);
}

void c_network_session::change_local_state_peer_leaving()
{
	s_local_state_data_peer_leaving state_data;
	s_network_message_leave_session message;

	csmemset(&state_data, 0, sizeof(state_data));
	state_data.leave_initiated_timestamp = network_time_get();
	change_local_state_internal(_network_session_state_peer_leaving, sizeof(state_data), &state_data);

	csmemset(&message, 0, sizeof(message));
	message.session_type = (word)session_type();
	send_message_to_peer(m_session_host_peer_index, _network_message_leave_session, sizeof(message), &message);
}

void c_network_session::change_local_state_host_established()
{
	change_local_state_internal(_network_session_state_host_established, 0, NULL);
}

void c_network_session::idle_peer_joining()
{
	match_assert(THIS_FILE, 1399, m_local_state==_network_session_state_peer_joining);

	if (network_time_since(m_local_state_data.peer_joining.join_initiated_timestamp) > k_peer_join_timeout_msec)
	{
		leave_session(false);
	}
	else
	{
		check_to_send_peer_join_request();
	}
}

void c_network_session::idle_peer_leaving()
{
	match_assert(THIS_FILE, 1419, m_local_state==_network_session_state_peer_leaving);

	if (network_time_since(m_local_state_data.peer_leaving.leave_initiated_timestamp) > k_peer_leave_timeout_msec)
	{
		disconnect();
	}
}

void c_network_session::check_to_send_peer_join_request()
{
	match_assert(THIS_FILE, 1434, m_local_state==_network_session_state_peer_joining);

	if (network_time_since(m_local_state_data.peer_joining.last_join_attempt_timestamp) > k_peer_join_request_interval_msec)
	{
		s_network_message_join_request message;

		csmemset(&message, 0, sizeof(message));
		message.session_id = m_session_id;
		message.join_nonce = m_local_state_data.peer_joining.join_nonce;
		message.joining_machine_count = 1;
		message.joining_user_count = 0;
		message.machine_addresses[0] = m_local_state_data.peer_joining.joining_local_address;
		m_message_gateway->send_message_directed(&m_local_state_data.peer_joining.join_usable_address, _network_message_join_request, sizeof(message), &message);
		m_local_state_data.peer_joining.last_join_attempt_timestamp = network_time_get();
		error(_error_silent, "### NET sent join request!");
	}
}

void c_network_session::send_message_to_peer(long peer_index, long message_type, long message_size, void const *message_data)
{
	s_local_session_peer *local_peer = get_local_peer(peer_index);

	if (local_peer->is_remote_peer)
	{
		match_assert(THIS_FILE, 1470, local_peer->observer_index!=NONE);
		m_observer->send_message(session_type(), local_peer->observer_index, message_type, message_size, message_data);
	}
}

void c_network_session::send_message_to_all_peers(long message_type, long message_size, void const *message_data)
{
	for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
	{
		send_message_to_peer(peer_index, message_type, message_size, message_data);
	}
}
