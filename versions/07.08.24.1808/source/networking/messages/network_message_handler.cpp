/* ---------- headers */

#include "cseries/cseries.h"
#include "game/player_control.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_broadcast_search.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_connect.h"
#include "networking/messages/network_messages_session_protocol.h"
#include "networking/messages/network_messages_simulation_synchronous.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_security.h"
#include "simulation/simulation.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\messages\\network_message_handler.cpp"

/* ---------- public code */

bool c_network_message_handler::initialize_handler(
	c_network_link *link,
	c_network_message_type_collection const *message_types,
	c_network_message_gateway *message_gateway)
{
	match_assert(THIS_FILE, 49, !m_initialized);
	match_assert(THIS_FILE, 50, link);
	match_assert(THIS_FILE, 51, message_types);
	match_assert(THIS_FILE, 52, message_gateway);

	m_link = link;
	m_message_types = message_types;
	m_message_gateway = message_gateway;
	m_message_gateway->attach_handler(this);
	m_observer = NULL;
	m_session_manager = NULL;
	m_initialized = true;

	return m_initialized;
}

void c_network_message_handler::register_session_manager(
	c_network_session_manager *session_manager)
{
	match_assert(THIS_FILE, 76, m_initialized);
	match_assert(THIS_FILE, 78, session_manager);
	match_assert(THIS_FILE, 79, m_session_manager==NULL);

	m_session_manager = session_manager;
}

void c_network_message_handler::register_observer(
	c_network_observer *observer)
{
	match_assert(THIS_FILE, 89, m_initialized);
	match_assert(THIS_FILE, 90, observer);
	match_assert(THIS_FILE, 93, m_observer==NULL);

	m_observer = observer;
}

void c_network_message_handler::destroy_handler()
{
	if (m_initialized)
	{
		if (m_message_gateway != NULL)
		{
			m_message_gateway->attach_handler(NULL);
			m_message_gateway = NULL;
		}
		m_session_manager = NULL;
		m_message_types = NULL;
		m_link = NULL;
		m_initialized = false;
	}
}

void c_network_message_handler::handle_out_of_band_message(
	transport_address const *incoming_address,
	long message_type,
	long message_storage_size,
	void const *message_storage)
{
	match_assert(THIS_FILE, 129, m_initialized);

	NETWORK_EVENT(_network_event_level_verbose, (
		"messages:handler: %d/%s received out-of-band from '%s'",
		message_type,
		m_message_types->get_message_type_name(message_type),
		transport_address_get_string(incoming_address)));

	switch (message_type)
	{
	case _network_message_ping:
		match_assert(THIS_FILE, 144, message_storage_size==sizeof(s_network_message_ping));
		handle_ping(incoming_address, (s_network_message_ping const *)message_storage);
		break;
	case _network_message_pong:
		match_assert(THIS_FILE, 145, message_storage_size==sizeof(s_network_message_pong));
		handle_pong(incoming_address, (s_network_message_pong const *)message_storage);
		break;
	case _network_message_broadcast_search:
		match_assert(THIS_FILE, 146, message_storage_size==sizeof(s_network_message_broadcast_search));
		handle_broadcast_search(incoming_address, (s_network_message_broadcast_search const *)message_storage);
		break;
	case _network_message_broadcast_reply:
		match_assert(THIS_FILE, 147, message_storage_size==sizeof(s_network_message_broadcast_reply));
		handle_broadcast_reply(incoming_address, (s_network_message_broadcast_reply const *)message_storage);
		break;
	case _network_message_connect_request:
		match_assert(THIS_FILE, 148, message_storage_size==sizeof(s_network_message_connect_request));
		handle_connect_request(incoming_address, (s_network_message_connect_request const *)message_storage);
		break;
	case _network_message_join_request:
		match_assert(THIS_FILE, 149, message_storage_size==sizeof(s_network_message_join_request));
		handle_join_request(incoming_address, (s_network_message_join_request const *)message_storage);
		break;
	case _network_message_join_abort:
		match_assert(THIS_FILE, 150, message_storage_size==sizeof(s_network_message_join_abort));
		handle_join_abort(incoming_address, (s_network_message_join_abort const *)message_storage);
		break;
	case _network_message_join_refuse:
		match_assert(THIS_FILE, 151, message_storage_size==sizeof(s_network_message_join_refuse));
		handle_join_refuse(incoming_address, (s_network_message_join_refuse const *)message_storage);
		break;
	case _network_message_leave_acknowledge:
		match_assert(THIS_FILE, 152, message_storage_size==sizeof(s_network_message_leave_acknowledge));
		handle_leave_acknowledge(incoming_address, (s_network_message_leave_acknowledge const *)message_storage);
		break;
	case _network_message_session_disband:
		match_assert(THIS_FILE, 153, message_storage_size==sizeof(s_network_message_session_disband));
		handle_session_disband(incoming_address, (s_network_message_session_disband const *)message_storage);
		break;
	case _network_message_session_boot:
		match_assert(THIS_FILE, 154, message_storage_size==sizeof(s_network_message_session_boot));
		handle_session_boot(incoming_address, (s_network_message_session_boot const *)message_storage);
		break;
	case _network_message_election:
		match_assert(THIS_FILE, 155, message_storage_size==sizeof(s_network_message_election));
		handle_election(incoming_address, (s_network_message_election const *)message_storage);
		break;
	case _network_message_election_refuse:
		match_assert(THIS_FILE, 156, message_storage_size==sizeof(s_network_message_election_refuse));
		handle_election_refuse(incoming_address, (s_network_message_election_refuse const *)message_storage);
		break;
	case _network_message_time_synchronize:
		match_assert(THIS_FILE, 157, message_storage_size==sizeof(s_network_message_time_synchronize));
		handle_time_synchronize(incoming_address, (s_network_message_time_synchronize const *)message_storage);
		break;
	case _network_message_host_reestablish:
		match_assert(THIS_FILE, 158, message_storage_size==sizeof(s_network_message_host_reestablish));
		handle_host_reestablish(incoming_address, (s_network_message_host_reestablish const *)message_storage);
		break;
	case _network_message_leave_session:
		match_assert(THIS_FILE, 159, message_storage_size==sizeof(s_network_message_leave_session));
		handle_leave_session(incoming_address, (s_network_message_leave_session const *)message_storage);
		break;
	case _network_message_connect_refuse:
	{
		long channel_index = m_link->get_associated_channel(_network_packet_mode_channel, incoming_address);
		if (channel_index != NONE)
		{
			match_assert(THIS_FILE, 170, message_storage_size==sizeof(s_network_message_connect_refuse));
			handle_connect_refuse(channel_index, (s_network_message_connect_refuse const *)message_storage);
		}
		break;
	}
	case _network_message_connect_establish:
	{
		long channel_index = m_link->get_associated_channel(_network_packet_mode_channel, incoming_address);
		if (channel_index != NONE)
		{
			match_assert(THIS_FILE, 182, message_storage_size==sizeof(s_network_message_connect_establish));
			handle_connect_establish(channel_index, (s_network_message_connect_establish const *)message_storage);
		}
		break;
	}
	case _network_message_connect_closed:
	{
		long channel_index = m_link->get_associated_channel(_network_packet_mode_channel, incoming_address);
		if (channel_index != NONE)
		{
			match_assert(THIS_FILE, 194, message_storage_size==sizeof(s_network_message_connect_closed));
			handle_connect_closed(channel_index, (s_network_message_connect_closed const *)message_storage);
		}
		break;
	}
	default:
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:handler: %d/%s from '%s' cannot be handled out-of-band, discarding",
			message_type,
			m_message_types->get_message_type_name(message_type),
			transport_address_get_string(incoming_address)));
		break;
	}
	}
}

void c_network_message_handler::handle_channel_message(
	long channel_index,
	long message_type,
	long message_storage_size,
	void const *message_storage)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);

	match_assert(THIS_FILE, 219, m_initialized);

	switch (message_type)
	{
	case _network_message_leave_session:
	{
		transport_address remote_address;
		if (incoming_channel->connected() && incoming_channel->get_remote_address(&remote_address))
		{
			handle_leave_session(&remote_address, (s_network_message_leave_session const *)message_storage);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:handler: %d/%s received over CLOSED channel '%s'",
				_network_message_leave_session,
				m_message_types->get_message_type_name(_network_message_leave_session),
				incoming_channel->get_name()));
		}
		break;
	}
	case _network_message_session_disband:
	{
		transport_address remote_address;
		if (incoming_channel->connected() && incoming_channel->get_remote_address(&remote_address))
		{
			handle_session_disband(&remote_address, (s_network_message_session_disband const *)message_storage);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:handler: %d/%s received over CLOSED channel '%s'",
				_network_message_session_disband,
				m_message_types->get_message_type_name(_network_message_session_disband),
				incoming_channel->get_name()));
		}
		break;
	}
	case _network_message_session_boot:
	{
		transport_address remote_address;
		if (incoming_channel->connected() && incoming_channel->get_remote_address(&remote_address))
		{
			handle_session_boot(&remote_address, (s_network_message_session_boot const *)message_storage);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:handler: %d/%s received over CLOSED channel '%s'",
				_network_message_session_boot,
				m_message_types->get_message_type_name(_network_message_session_boot),
				incoming_channel->get_name()));
		}
		break;
	}
	case _network_message_host_handoff:
		match_assert(THIS_FILE, 255, message_storage_size==sizeof(s_network_message_host_handoff));
		if (incoming_channel->connected())
		{
			handle_host_handoff(channel_index, (s_network_message_host_handoff const *)message_storage);
		}
		break;
	case _network_message_peer_handoff:
		match_assert(THIS_FILE, 256, message_storage_size==sizeof(s_network_message_peer_handoff));
		if (incoming_channel->connected())
		{
			handle_peer_handoff(channel_index, (s_network_message_peer_handoff const *)message_storage);
		}
		break;
	case _network_message_host_transition:
		match_assert(THIS_FILE, 257, message_storage_size==sizeof(s_network_message_host_transition));
		if (incoming_channel->connected())
		{
			handle_host_transition(channel_index, (s_network_message_host_transition const *)message_storage);
		}
		break;
	case _network_message_host_reestablish:
	{
		transport_address remote_address;
		if (incoming_channel->connected() && incoming_channel->get_remote_address(&remote_address))
		{
			handle_host_reestablish(&remote_address, (s_network_message_host_reestablish const *)message_storage);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:handler: %d/%s received over CLOSED channel '%s'",
				_network_message_host_reestablish,
				m_message_types->get_message_type_name(_network_message_host_reestablish),
				incoming_channel->get_name()));
		}
		break;
	}
	case _network_message_host_decline:
		match_assert(THIS_FILE, 259, message_storage_size==sizeof(s_network_message_host_decline));
		if (incoming_channel->connected())
		{
			handle_host_decline(channel_index, (s_network_message_host_decline const *)message_storage);
		}
		break;
	case _network_message_peer_reestablish:
		match_assert(THIS_FILE, 260, message_storage_size==sizeof(s_network_message_peer_reestablish));
		if (incoming_channel->connected())
		{
			handle_peer_reestablish(channel_index, (s_network_message_peer_reestablish const *)message_storage);
		}
		break;
	case _network_message_peer_establish:
		match_assert(THIS_FILE, 261, message_storage_size==sizeof(s_network_message_peer_establish));
		if (incoming_channel->connected())
		{
			handle_peer_establish(channel_index, (s_network_message_peer_establish const *)message_storage);
		}
		break;
	case _network_message_election:
	{
		transport_address remote_address;
		if (incoming_channel->connected() && incoming_channel->get_remote_address(&remote_address))
		{
			handle_election(&remote_address, (s_network_message_election const *)message_storage);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:handler: %d/%s received over CLOSED channel '%s'",
				_network_message_election,
				m_message_types->get_message_type_name(_network_message_election),
				incoming_channel->get_name()));
		}
		break;
	}
	case _network_message_election_refuse:
	{
		transport_address remote_address;
		if (incoming_channel->connected() && incoming_channel->get_remote_address(&remote_address))
		{
			handle_election_refuse(&remote_address, (s_network_message_election_refuse const *)message_storage);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:handler: %d/%s received over CLOSED channel '%s'",
				_network_message_election_refuse,
				m_message_types->get_message_type_name(_network_message_election_refuse),
				incoming_channel->get_name()));
		}
		break;
	}
	case _network_message_membership_update:
		match_assert(THIS_FILE, 264, message_storage_size==sizeof(s_network_message_membership_update));
		if (incoming_channel->connected())
		{
			handle_membership_update(channel_index, (s_network_message_membership_update const *)message_storage);
		}
		break;
	case _network_message_virtual_couch_update:
		match_assert(THIS_FILE, 265, message_storage_size==sizeof(s_network_message_virtual_couch_update));
		if (incoming_channel->connected())
		{
			handle_virtual_couch_update(channel_index, (s_network_message_virtual_couch_update const *)message_storage);
		}
		break;
	case _network_message_virtual_couch_request:
		match_assert(THIS_FILE, 266, message_storage_size==sizeof(s_network_message_virtual_couch_request));
		if (incoming_channel->connected())
		{
			handle_virtual_couch_request(channel_index, (s_network_message_virtual_couch_request const *)message_storage);
		}
		break;
	case _network_message_vote_update:
		match_assert(THIS_FILE, 267, message_storage_size==sizeof(s_network_message_vote_update));
		if (incoming_channel->connected())
		{
			handle_vote_update(channel_index, (s_network_message_vote_update const *)message_storage);
		}
		break;
	case _network_message_peer_properties:
		match_assert(THIS_FILE, 268, message_storage_size==sizeof(s_network_message_peer_properties));
		if (incoming_channel->connected())
		{
			handle_peer_properties(channel_index, (s_network_message_peer_properties const *)message_storage);
		}
		break;
	case _network_message_delegate_leadership:
		match_assert(THIS_FILE, 269, message_storage_size==sizeof(s_network_message_delegate_leadership));
		if (incoming_channel->connected())
		{
			handle_delegate_leadership(channel_index, (s_network_message_delegate_leadership const *)message_storage);
		}
		break;
	case _network_message_boot_machine:
		match_assert(THIS_FILE, 270, message_storage_size==sizeof(s_network_message_boot_machine));
		if (incoming_channel->connected())
		{
			handle_boot_machine(channel_index, (s_network_message_boot_machine const *)message_storage);
		}
		break;
	case _network_message_player_add:
		match_assert(THIS_FILE, 271, message_storage_size==sizeof(s_network_message_player_add));
		if (incoming_channel->connected())
		{
			handle_player_add(channel_index, (s_network_message_player_add const *)message_storage);
		}
		break;
	case _network_message_player_refuse:
		match_assert(THIS_FILE, 272, message_storage_size==sizeof(s_network_message_player_refuse));
		if (incoming_channel->connected())
		{
			handle_player_refuse(channel_index, (s_network_message_player_refuse const *)message_storage);
		}
		break;
	case _network_message_player_remove:
		match_assert(THIS_FILE, 273, message_storage_size==sizeof(s_network_message_player_remove));
		if (incoming_channel->connected())
		{
			handle_player_remove(channel_index, (s_network_message_player_remove const *)message_storage);
		}
		break;
	case _network_message_player_properties:
		match_assert(THIS_FILE, 274, message_storage_size==sizeof(s_network_message_player_properties));
		if (incoming_channel->connected())
		{
			handle_player_properties(channel_index, (s_network_message_player_properties const *)message_storage);
		}
		break;
	case _network_message_parameters_update:
		match_assert(THIS_FILE, 275, message_storage_size==sizeof(s_network_message_parameters_update));
		if (incoming_channel->connected())
		{
			handle_parameters_update(channel_index, (s_network_message_parameters_update const *)message_storage);
		}
		break;
	case _network_message_parameters_request:
		match_assert(THIS_FILE, 276, message_storage_size==sizeof(s_network_message_parameters_request));
		if (incoming_channel->connected())
		{
			handle_parameters_request(channel_index, (s_network_message_parameters_request const *)message_storage);
		}
		break;
	case _network_message_countdown_timer:
		match_assert(THIS_FILE, 277, message_storage_size==sizeof(s_network_message_countdown_timer));
		if (incoming_channel->connected())
		{
			handle_countdown_timer(channel_index, (s_network_message_countdown_timer const *)message_storage);
		}
		break;
	case _network_message_mode_acknowledge:
		match_assert(THIS_FILE, 278, message_storage_size==sizeof(s_network_message_mode_acknowledge));
		if (incoming_channel->connected())
		{
			handle_mode_acknowledge(channel_index, (s_network_message_mode_acknowledge const *)message_storage);
		}
		break;
	case _network_message_view_establishment:
		match_assert(THIS_FILE, 279, message_storage_size==sizeof(s_network_message_view_establishment));
		if (incoming_channel->connected())
		{
			handle_view_establishment(channel_index, (s_network_message_view_establishment const *)message_storage);
		}
		break;
	case _network_message_player_acknowledge:
		match_assert(THIS_FILE, 280, message_storage_size==sizeof(s_network_message_player_acknowledge));
		if (incoming_channel->connected())
		{
			handle_player_acknowledge(channel_index, (s_network_message_player_acknowledge const *)message_storage);
		}
		break;
	case _network_message_synchronous_update:
		match_assert(THIS_FILE, 281, message_storage_size==sizeof(s_network_message_synchronous_update));
		if (incoming_channel->connected())
		{
			handle_synchronous_update(channel_index, (s_network_message_synchronous_update const *)message_storage);
		}
		break;
	case _network_message_synchronous_actions:
		match_assert(THIS_FILE, 282, message_storage_size==sizeof(s_network_message_synchronous_actions));
		if (incoming_channel->connected())
		{
			handle_synchronous_actions(channel_index, (s_network_message_synchronous_actions const *)message_storage);
		}
		break;
	case _network_message_synchronous_join:
		match_assert(THIS_FILE, 283, message_storage_size==sizeof(s_network_message_synchronous_join));
		if (incoming_channel->connected())
		{
			handle_synchronous_join(channel_index, (s_network_message_synchronous_join const *)message_storage);
		}
		break;
	case _network_message_distributed_game_results:
		match_assert(THIS_FILE, 284, message_storage_size==sizeof(s_network_message_distributed_game_results));
		if (incoming_channel->connected())
		{
			handle_distributed_game_results(channel_index, (s_network_message_distributed_game_results const *)message_storage);
		}
		break;
	case _network_message_text_chat:
		match_assert(THIS_FILE, 285, message_storage_size==sizeof(s_network_message_text_chat));
		if (incoming_channel->connected())
		{
			handle_text_chat(channel_index, (s_network_message_text_chat const *)message_storage);
		}
		break;
	case _network_message_test:
		match_assert(THIS_FILE, 286, message_storage_size==sizeof(s_network_message_test));
		if (incoming_channel->connected())
		{
			handle_test(channel_index, (s_network_message_test const *)message_storage);
		}
		break;
	case _network_message_connect_establish:
		match_assert(THIS_FILE, 293, message_storage_size==sizeof(s_network_message_connect_establish));
		handle_connect_establish(channel_index, (s_network_message_connect_establish const *)message_storage);
		break;
	case _network_message_synchronous_gamestate:
		match_assert(THIS_FILE, 299, message_storage_size>=sizeof(s_network_message_synchronous_gamestate));
		if (incoming_channel->connected())
		{
			handle_synchronous_gamestate(
				channel_index,
				(s_network_message_synchronous_gamestate const *)message_storage,
				message_storage_size - sizeof(s_network_message_synchronous_gamestate),
				offset_pointer(message_storage, sizeof(s_network_message_synchronous_gamestate)));
		}
		break;
	default:
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:handler: type %d/%s not allowed over channel '%s', discarding",
			message_type,
			m_message_types->get_message_type_name(message_type),
			network_channel_get(channel_index)->get_name()));
		break;
	}
	}
}

void c_network_message_handler::handle_ping(
	transport_address const *incoming_address,
	s_network_message_ping const *message)
{
	NETWORK_EVENT(_network_event_level_message, (
		"test:ping: ping #%d received from '%s' at local %dms",
		message->unique_identifier,
		transport_address_get_string(incoming_address),
		network_time_get_exact()));

	s_network_message_pong reply;
	reply.unique_identifier = message->unique_identifier;
	reply.origin_timestamp = message->origin_timestamp;
	reply.qos_response = _network_qos_response_accept;
	m_message_gateway->send_message_directed(
		incoming_address,
		_network_message_pong,
		sizeof(s_network_message_pong),
		&reply);
}

void c_network_message_handler::handle_pong(
	transport_address const *incoming_address,
	s_network_message_pong const *message)
{
	NETWORK_EVENT(_network_event_level_message, (
		"test:ping: ping #%d returned from '%s' at local %dms (latency %dms)",
		message->unique_identifier,
		transport_address_get_string(incoming_address),
		network_time_get_exact(),
		network_time_since(message->origin_timestamp)));
}

void c_network_message_handler::handle_broadcast_search(
	transport_address const *incoming_address,
	s_network_message_broadcast_search const *message)
{
	if (message->protocol_version == k_network_protocol_version)
	{
		c_network_session *session = NULL;
		s_network_squad_status_data status_data;
		s_transport_secure_nonce local_search_nonce;
		s_transport_secure_address local_address;
		bool ignore_message = false;

		if (!ignore_message && network_broadcast_search_active(&local_search_nonce))
		{
			ignore_message = transport_secure_nonce_compare(&message->search_nonce, &local_search_nonce);
		}
		if (!ignore_message && !network_life_cycle_in_system_link_advertisable_session(&session))
		{
			ignore_message = true;
		}
		if (!ignore_message && !network_squad_session_build_status(&status_data))
		{
			NETWORK_EVENT(_network_event_level_warning, ("messages:broadcast-search: unable to reply, cannot build local game status"));
			ignore_message = true;
		}
		if (!ignore_message && !transport_secure_address_get(&local_address, NULL))
		{
			NETWORK_EVENT(_network_event_level_warning, ("messages:broadcast-search: unable to reply, cannot get a secure local address to return"));
			ignore_message = true;
		}
		if (!ignore_message)
		{
			s_network_message_broadcast_reply reply;
			csmemset(&reply, 0, sizeof(s_network_message_broadcast_reply));
			reply.protocol_version = k_network_protocol_version;
			reply.search_nonce = message->search_nonce;
			reply.status_data = status_data;
			m_message_gateway->send_message_broadcast(
				_network_message_broadcast_reply,
				sizeof(s_network_message_broadcast_reply),
				&reply);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"messages:broadcast-search: received message with incorrect protocol version [%d!=%d]",
			message->protocol_version,
			k_network_protocol_version));
	}
}

void c_network_message_handler::handle_broadcast_reply(
	transport_address const *incoming_address,
	s_network_message_broadcast_reply const *message)
{
	if (message->protocol_version == k_network_protocol_version)
	{
		s_transport_secure_nonce search_nonce;
		if (network_broadcast_search_active(&search_nonce) &&
			transport_secure_nonce_compare(&message->search_nonce, &search_nonce) &&
			network_executable_type_is_compatible(message->status_data.executable_type))
		{
			network_broadcast_search_handle_reply(incoming_address, message);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"messages:broadcast-reply: received message with incorrect protocol version [%d!=%d]",
			message->protocol_version,
			k_network_protocol_version));
	}
}

void c_network_message_handler::handle_join_request(
	transport_address const *incoming_address,
	s_network_message_join_request const *message)
{
	if (message->protocol_version == k_network_protocol_version)
	{
		c_network_session *session = m_session_manager->get_session(&message->session_id);
		if (session != NULL && session->is_host())
		{
			c_network_session *squad_session = NULL;
			if (network_life_cycle_in_squad_session(&squad_session) && squad_session == session)
			{
				if (!session->handle_join_request(incoming_address, message))
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"messages:join-request: can't handle join-request for '%s' from '%s'",
						transport_secure_identifier_get_string(&message->session_id),
						transport_address_get_string(incoming_address)));

					NETWORK_EVENT(_network_event_level_error, ("messages:join-request: failed to handle incomming join request"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("messages:join-request: received join request for non-squad session"));
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"messages:join-request: received message with incorrect protocol version [%d!=%d]",
			message->protocol_version,
			k_network_protocol_version));
	}
}

void c_network_message_handler::handle_join_abort(
	transport_address const *incoming_address,
	s_network_message_join_abort const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->established() && session->is_host())
	{
		long refuse_reason;
		if (session->join_abort(incoming_address, &message->join_nonce))
		{
			refuse_reason = _network_join_refuse_reason_abort_successful;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:join-abort: ignoring unknown abort from '%s'",
				transport_address_get_string(incoming_address)));
			refuse_reason = _network_join_refuse_reason_abort_ignored;
		}

		NETWORK_EVENT(_network_event_level_message, (
			"messages:join-abort: received abort, sending join-refusal (%s) to '%s'",
			network_message_join_refuse_get_reason_string(refuse_reason),
			transport_address_get_string(incoming_address)));

		s_network_message_join_refuse refuse_message;
		csmemset(&refuse_message, 0, sizeof(s_network_message_join_refuse));
		refuse_message.session_id = message->session_id;
		refuse_message.join_refuse_reason = refuse_reason;
		m_message_gateway->send_message_directed(
			incoming_address,
			_network_message_join_refuse,
			sizeof(s_network_message_join_refuse),
			&refuse_message);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:join-abort: no session, ignoring join abort from '%s'",
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_join_refuse(
	transport_address const *incoming_address,
	s_network_message_join_refuse const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->waiting_for_host_connection(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"messages:join-refuse: host-connection received join refusal (%s) type %d/%s from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			message->join_refuse_reason,
			network_message_join_refuse_get_reason_string(message->join_refuse_reason),
			transport_address_get_string(incoming_address)));
		session->host_connection_refused(incoming_address);
	}
	else if (session != NULL && session->join_abort_in_progress(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"messages:join-refuse: join-abort received join refusal (%s) type %d/%s from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			message->join_refuse_reason,
			network_message_join_refuse_get_reason_string(message->join_refuse_reason),
			transport_address_get_string(incoming_address)));
		session->join_abort_successful(incoming_address);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:join-refuse: can't handle join refusal (%s) type %d/%s from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			message->join_refuse_reason,
			network_message_join_refuse_get_reason_string(message->join_refuse_reason),
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_leave_session(
	transport_address const *incoming_address,
	s_network_message_leave_session const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->is_host())
		{
			if (session->handle_leave_request(incoming_address))
			{
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"messages:leave-session: can't handle leave-session request (%s) from '%s'",
					transport_secure_identifier_get_string(&message->session_id),
					transport_address_get_string(incoming_address)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:leave-session: ignoring leave-session from '%s' (not hosting)",
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:leave-session: ignoring leave-session from '%s' (session not found)",
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_leave_acknowledge(
	transport_address const *incoming_address,
	s_network_message_leave_acknowledge const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->leaving_session())
	{
		session->handle_leave_acknowledgement(incoming_address);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:leave-acknowledge: ignoring leave-session acknowledement (%s) from '%s' as we are not leaving (state=%s)",
			transport_secure_identifier_get_string(&message->session_id),
			transport_address_get_string(incoming_address),
			session == NULL ? "no-session" : session->get_state_string()));
	}
}

void c_network_message_handler::handle_session_disband(
	transport_address const *incoming_address,
	s_network_message_session_disband const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_session_disband(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:session-disband: session (%s) failed to handle session-disband from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:session-disband: ignoring message from '%s' (no %s session)",
			transport_address_get_string(incoming_address),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_session_boot(
	transport_address const *incoming_address,
	s_network_message_session_boot const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_session_boot(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:session-boot: session (%s) failed to handle session-boot from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:session-boot: ignoring session-boot from '%s' (no %s session)",
			transport_address_get_string(incoming_address),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_host_handoff(
	long channel_index,
	s_network_message_host_handoff const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_host_handoff(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:host-handoff: session failed to handle host-handoff (%s to #%d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->new_host_peer_index,
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:host-handoff: channel '%s' ignoring host-handoff (%s to #%d) (channel is not authoritative)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id),
			message->new_host_peer_index));
	}
}

void c_network_message_handler::handle_peer_handoff(
	long channel_index,
	s_network_message_peer_handoff const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->established() && session->is_host())
	{
		if (session->handle_peer_handoff(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:peer-handoff: session failed to handle peer-handoff (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:peer-handoff: channel '%s' ignoring peer-handoff (%s) (we are not the host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_host_transition(
	long channel_index,
	s_network_message_host_transition const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_host_transition(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:host-transition: session failed to handle host-transition (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:host-transition: channel '%s' ignoring host-transition (%s) (channel is not authoritative)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_host_reestablish(
	transport_address const *incoming_address,
	s_network_message_host_reestablish const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_host_reestablish(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:host-reestablish: session failed to handle host-reestablish from '%s'",
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:host-reestablish: ignoring host-reestablish from '%s' (can not find session)",
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_host_decline(
	long channel_index,
	s_network_message_host_decline const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_host_decline(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:host-decline: session failed to handle host-decline (%s)",
				transport_secure_identifier_get_string(&message->session_id)));
		}
	}
	else
	{
		c_network_channel *incoming_channel = network_channel_get(channel_index);
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:host-decline: channel '%s' ignoring host-decline (%s) (can not find session)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_peer_reestablish(
	long channel_index,
	s_network_message_peer_reestablish const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_peer_reestablish(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:peer-reestablish: session failed to handle peer-reestablish (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:peer-reestablish: channel '%s' ignoring peer-reestablish (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_peer_establish(
	long channel_index,
	s_network_message_peer_establish const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	c_network_channel *incoming_channel;
	bool handled_message = false;
	if (session != NULL)
	{
		handled_message = session->handle_peer_establish(channel_index, message);
	}
	if (!handled_message)
	{
		incoming_channel = network_channel_get(channel_index);
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:peer-establish: channel '%s' failed to handle peer-establish (%s)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));

		s_network_message_host_decline reply_message;
		csmemset(&reply_message, 0, sizeof(s_network_message_host_decline));
		reply_message.session_id = message->session_id;
		incoming_channel->send_message(
			_network_message_host_decline,
			sizeof(s_network_message_host_decline),
			&reply_message);
	}
}

void c_network_message_handler::handle_election(
	transport_address const *incoming_address,
	s_network_message_election const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	bool handled_message = false;
	long refuse_reason = _network_election_refuse_reason_none;
	bool alternate_host_valid = false;
	s_transport_secure_address alternate_host_address;

	if (session != NULL)
	{
		if (session->handle_election(incoming_address, message, &refuse_reason, &alternate_host_valid, &alternate_host_address))
		{
			match_assert(THIS_FILE, 907, refuse_reason==_network_election_refuse_reason_none);
			handled_message = true;
		}
		else
		{
			match_assert(THIS_FILE, 914, refuse_reason!=_network_election_refuse_reason_none);
		}
	}
	else
	{
		refuse_reason = _network_election_refuse_reason_no_session;
	}

	if (!handled_message)
	{
		match_assert(THIS_FILE, 927, refuse_reason!=_network_election_refuse_reason_none);

		NETWORK_EVENT(_network_event_level_message, (
			"messages:election: refusing host election from '%s' (%s) [%s host in reply]",
			transport_address_get_string(incoming_address),
			network_message_election_refuse_get_reason_string(refuse_reason),
			alternate_host_valid ? "sending alternate" : "not sending"));

		s_network_message_election_refuse refuse_message;
		csmemset(&refuse_message, 0, sizeof(s_network_message_election_refuse));
		refuse_message.session_id = message->session_id;
		refuse_message.refuse_reason = (e_network_election_refuse_reason)refuse_reason;
		refuse_message.alternate_host_valid = alternate_host_valid;
		if (alternate_host_valid)
		{
			refuse_message.alternate_host_address = alternate_host_address;
		}
		m_message_gateway->send_message_directed(
			incoming_address,
			_network_message_election_refuse,
			sizeof(s_network_message_election_refuse),
			&refuse_message);
	}
}

void c_network_message_handler::handle_election_refuse(
	transport_address const *incoming_address,
	s_network_message_election_refuse const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_election_refuse(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:election-refuse: failed to handle host election-refuse (%s %s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				network_message_election_refuse_get_reason_string(message->refuse_reason),
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:election-refuse: session doesn't exist to handle host election-refuse (%s %s) from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			network_message_election_refuse_get_reason_string(message->refuse_reason),
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_time_synchronize(
	transport_address const *incoming_address,
	s_network_message_time_synchronize const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_time_synchronize(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:time-synchronize: session failed to handle time-synchronize (%s %d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->synchronization_stage,
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:time-synchronize: session doesn't exist to handle time-synchronize (%s %d) from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			message->synchronization_stage,
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_membership_update(
	long channel_index,
	s_network_message_membership_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_membership_update(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:membership-update: failed to handle authoritative membership-update (%s update %d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->update_number,
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:membership-update: channel '%s' ignoring membership-update (channel is not authoritative)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_virtual_couch_update(
	long channel_index,
	s_network_message_virtual_couch_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_virtual_couch_update(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:virtual-couch-update: failed to handle authoritative virtual-couch-update (%s update %d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->update_number,
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:virtual-couch-update: channel '%s' ignoring virtual-couch-update (channel is not authoritative)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_virtual_couch_request(
	long channel_index,
	s_network_message_virtual_couch_request const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_virtual_couch_request(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:virtual-couch-request: failed to handle virtual-couch-request (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:virtual-couch-request: channel '%s' ignoring virtual-couch-request (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_vote_update(
	long channel_index,
	s_network_message_vote_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_vote_update(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:vote-update: session failed to handle vote-update (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:vote-update: channel '%s' ignoring vote-update (%s) (channel not authoritative)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_peer_properties(
	long channel_index,
	s_network_message_peer_properties const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_peer_properties(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:peer-properties: session failed to handle peer-properties (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:peer-properties: channel '%s' ignoring peer-properties (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_delegate_leadership(
	long channel_index,
	s_network_message_delegate_leadership const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_delegate_leadership(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:delegate-leadership: session failed to handle delegate-leadership (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:delegate-leadership: channel '%s' ignoring delegate-leadership (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_boot_machine(
	long channel_index,
	s_network_message_boot_machine const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_boot_machine(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:boot-machine: session failed to handle boot-machine (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:boot-machine: channel '%s' ignoring boot-machine (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_player_add(
	long channel_index,
	s_network_message_player_add const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_player_add(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:player-add: session failed to handle player-add (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:player-add: channel '%s' ignoring player-add (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_player_refuse(
	long channel_index,
	s_network_message_player_refuse const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_player_refuse(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:player-refuse: session failed to handle player-refuse (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:player-refuse: channel '%s' ignoring player-refuse (%s) (channel not authoritative)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_player_remove(
	long channel_index,
	s_network_message_player_remove const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_player_remove(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:player-remove: session failed to handle player-remove (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:player-remove: channel '%s' ignoring player-remove (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_player_properties(
	long channel_index,
	s_network_message_player_properties const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_player_properties(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:player-properties: session failed to handle player-properties (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:player-properties: channel '%s' ignoring player-properties (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_parameters_update(
	long channel_index,
	s_network_message_parameters_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_parameters_update(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:parameters-update: session failed to handle authoritative parameters-update (%s update %d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->update_number,
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:parameters-update: channel '%s' ignoring parameters-update (channel is not authoritative)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_parameters_request(
	long channel_index,
	s_network_message_parameters_request const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_parameters_request(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:parameters-request: session failed to handle parameters-request (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:parameters-request: channel '%s' ignoring parameters-request (we are not the host)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_countdown_timer(
	long channel_index,
	s_network_message_countdown_timer const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_countdown_timer(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:countdown-timer: session failed to handle countdown-timer request (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:countdown-timer: channel '%s' ignoring countdown-timer request (we are not the host)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_mode_acknowledge(
	long channel_index,
	s_network_message_mode_acknowledge const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->established() && session->is_host())
	{
		if (session->handle_mode_acknowledge(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:mode-acknowledge: session failed to handle mode-acknowledge (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:mode-acknowledge: channel '%s' ignoring mode-acknowledge (%s) (we are not the host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_view_establishment(
	long channel_index,
	s_network_message_view_establishment const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_simulation_view *view = simulation_get_remote_view_by_channel(channel_index);
	if (view != NULL)
	{
		if (view->handle_remote_establishment(message->establishment_mode, message->establishment_identifier))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:view-establishment: simulation view failed to handle view-establishment (%d/%d) over channel '%s'",
				message->establishment_mode,
				message->establishment_identifier,
				incoming_channel->get_name()));
		}
	}
	else if (message->establishment_identifier != NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:view-establishment: discarding ESTABLISHED view-establishment (%d/%d) over channel '%s' with no simulation view",
			message->establishment_mode,
			message->establishment_identifier,
			incoming_channel->get_name()));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"messages:view-establishment: discarding non-established view-establishment (%d/%d) over channel '%s' with no simulation view",
			message->establishment_mode,
			message->establishment_identifier,
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_player_acknowledge(
	long channel_index,
	s_network_message_player_acknowledge const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_simulation_view *view = simulation_get_remote_view_by_channel(channel_index);
	if (view != NULL && view->is_client_view())
	{
		if (view->handle_player_acknowledge(message->player_valid_mask, message->player_in_game_mask, message->player_identifiers))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:player-acknowledge: failed to handle (players 0x%04X 0x%04X) over channel '%s'",
				message->player_valid_mask,
				message->player_in_game_mask,
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:player-acknowledge: received (players 0x%04X 0x%04X) over channel '%s' with no simulation client view",
			message->player_valid_mask,
			message->player_in_game_mask,
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_synchronous_update(
	long channel_index,
	s_network_message_synchronous_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_simulation_view *view = simulation_get_remote_view_by_channel(channel_index);
	if (view != NULL)
	{
		if (view->view_type() == _simulation_view_type_synchronous_to_remote_authority)
		{
			if (view->handle_synchronous_update(&message->update))
			{
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"messages:synchronous-update: failed to handle #%d over channel '%s' with view mode %d/%d",
					message->update.update_number,
					incoming_channel->get_name(),
					view->get_view_establishment_mode(),
					view->get_view_establishment_identifier()));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:synchronous-update: view not authority for #%d over channel '%s' with view of type #%d",
				message->update.update_number,
				incoming_channel->get_name(),
				view->view_type()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"messages:synchronous-update: no simulation view for #%d over channel '%s'",
			message->update.update_number,
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_synchronous_actions(
	long channel_index,
	s_network_message_synchronous_actions const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_simulation_view *view = simulation_get_remote_view_by_channel(channel_index);
	if (view != NULL)
	{
		if (view->view_type() == _simulation_view_type_synchronous_to_remote_client)
		{
			if (view->handle_synchronous_actions(
				message->action_number,
				message->current_update_number,
				message->out_of_sync,
				message->valid_user_mask,
				message->user_actions))
			{
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"messages:synchronous-actions: failed to handle #%d over channel '%s' with view mode %d/%d",
					message->action_number,
					incoming_channel->get_name(),
					view->get_view_establishment_mode(),
					view->get_view_establishment_identifier()));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:synchronous-actions: view not a client for #%d over channel '%s' with view of type #%d",
				message->action_number,
				incoming_channel->get_name(),
				view->view_type()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"messages:synchronous-actions: no view for #%d over channel '%s'",
			message->action_number,
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_synchronous_join(
	long channel_index,
	s_network_message_synchronous_join const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_simulation_view *view = simulation_get_remote_view_by_channel(channel_index);
	if (view != NULL)
	{
		if (view->view_type() == _simulation_view_type_synchronous_to_remote_authority)
		{
			if (view->handle_synchronous_join(message->next_update_number))
			{
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"messages:synchronous-join: failed to handle (time #%d) over channel '%s' with view mode %d/%d",
					message->next_update_number,
					incoming_channel->get_name(),
					view->get_view_establishment_mode(),
					view->get_view_establishment_identifier()));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:synchronous-join: view not a client for #%d over channel '%s' (view type #%d)",
				message->next_update_number,
				incoming_channel->get_name(),
				view->view_type()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:synchronous-join: no simulation view for #%d over channel '%s'",
			message->next_update_number,
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_synchronous_gamestate(
	long channel_index,
	s_network_message_synchronous_gamestate const *message,
	long gamestate_chunk_size,
	void const *gamestate_chunk_data)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_simulation_view *view = simulation_get_remote_view_by_channel(channel_index);
	if (gamestate_chunk_size == message->gamestate_size)
	{
		if (view != NULL)
		{
			if (view->view_type() == _simulation_view_type_synchronous_to_remote_authority)
			{
				if (view->handle_synchronous_gamestate(message->gamestate_offset, message->gamestate_size, gamestate_chunk_data))
				{
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"messages:synchronous-gamestate: failed to handle (%d@%d) over channel '%s' with view mode %d/%d",
						message->gamestate_size,
						message->gamestate_offset,
						incoming_channel->get_name(),
						view->get_view_establishment_mode(),
						view->get_view_establishment_identifier()));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"messages:synchronous-gamestate: view not a client over channel '%s' with view of type #%d",
					incoming_channel->get_name(),
					view->view_type()));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:synchronous-gamestate: no simulation view on channel '%s'",
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:synchronous-gamestate: had corrupt sizes #%d!=#%d over channel '%s'",
			gamestate_chunk_size,
			message->gamestate_size,
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_distributed_game_results(
	long channel_index,
	s_network_message_distributed_game_results const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_simulation_view *view = simulation_get_remote_view_by_channel(channel_index);
	if (view != NULL && view->view_type() == _simulation_view_type_distributed_to_remote_authority)
	{
		if (view->handle_distributed_game_results(message->establishment_identifier, message->update_number, &message->incremental_update))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"messages:game-results-update: failed to handle game results update over channel '%s'",
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"messages:game-results-update: received game-results-update over channel '%s' when not viewing remote authority",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_connect_request(
	transport_address const *incoming_address,
	s_network_message_connect_request const *message)
{
	m_observer->handle_connect_request(incoming_address, message);
}

void c_network_message_handler::handle_connect_refuse(
	long channel_index,
	s_network_message_connect_refuse const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	if (!incoming_channel->closed() && !incoming_channel->connected())
	{
		if (incoming_channel->get_identifier() == message->remote_channel_identifier)
		{
			switch (message->connect_refuse_reason)
			{
			case _network_connect_refuse_reason_none:
			case _network_connect_refuse_reason_invalid_channel_flags:
			case _network_connect_refuse_reason_old_identifier:
			case _network_connect_refuse_reason_too_many_channels:
			case _network_connect_refuse_reason_session_failed_to_add:
			{
				NETWORK_EVENT(_network_event_level_message, (
					"channel:connect: '%s' connection refusal was fatal (%s)",
					incoming_channel->get_name(),
					network_message_connect_refuse_get_reason_string(message->connect_refuse_reason)));
				incoming_channel->close(_network_channel_reason_connect_refuse);
				break;
			}
			case _network_connect_refuse_reason_unknown_stranger:
			case _network_connect_refuse_reason_security_failed:
			case _network_connect_refuse_reason_invalid_topology:
			{
				NETWORK_EVENT(_network_event_level_message, (
					"channel:connect: '%s' connection temporarily refused (%s)",
					incoming_channel->get_name(),
					network_message_connect_refuse_get_reason_string(message->connect_refuse_reason)));
				break;
			}
			default:
				match_unreachable(THIS_FILE, 1801);
				break;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"channel:connect: '%s' ignoring connect refusal (refused identifier %d != identifier %d)",
				incoming_channel->get_name(),
				message->remote_channel_identifier,
				incoming_channel->get_identifier()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"channel:connect: '%s' ignoring connect refusal (%s)",
			incoming_channel->get_name(),
			incoming_channel->closed() ? "already closed" : "currently connected"));
	}
}

void c_network_message_handler::handle_connect_establish(
	long channel_index,
	s_network_message_connect_establish const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	if (!incoming_channel->closed())
	{
		if (incoming_channel->get_identifier() == message->remote_channel_identifier)
		{
			if (incoming_channel->established() && incoming_channel->get_remote_identifier() != message->channel_identifier)
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"channel:connect: received establishment from '%s'/%d but we are already established to %d",
					incoming_channel->get_name(),
					message->channel_identifier,
					incoming_channel->get_remote_identifier()));
				transport_address remote_address;
				incoming_channel->get_remote_address(&remote_address);
				incoming_channel->close(_network_channel_reason_connect_reinitiated);
				incoming_channel->open(&remote_address, false);
			}
			NETWORK_EVENT(_network_event_level_message, (
				"channel:connect: received establishment from '%s'/%d for local %d",
				incoming_channel->get_name(),
				message->channel_identifier,
				incoming_channel->get_identifier()));
			incoming_channel->establish(message->channel_identifier);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"channel:connect: ignoring connect establish from '%s'/%d (establishment identifier %d != local identifier %d)",
				incoming_channel->get_name(),
				message->channel_identifier,
				message->remote_channel_identifier,
				incoming_channel->get_identifier()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"channel:connect: ignoring connect establish from '%s'/%d (currently closed)",
			incoming_channel->get_name(),
			message->channel_identifier));
	}
}

void c_network_message_handler::handle_connect_closed(
	long channel_index,
	s_network_message_connect_closed const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	if (!incoming_channel->closed())
	{
		if (incoming_channel->get_identifier() == message->remote_channel_identifier)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"channel:connect: '%s' remotely closed (reason #%d: '%s')",
				incoming_channel->get_name(),
				message->closure_reason,
				c_network_channel::get_closure_reason_string(message->closure_reason)));
			incoming_channel->close(_network_channel_reason_remote_closure);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"channel:connect: '%s' ignoring remote closure (closed identifier %d != identifier %d)",
				incoming_channel->get_name(),
				message->remote_channel_identifier,
				incoming_channel->get_identifier()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"channel:connect: '%s' ignoring remote closure (already closed)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_text_chat(
	long channel_index,
	s_network_message_text_chat const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->header.session_id);
	if (session != NULL)
	{
		session->handle_text_chat(message);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("messages:text chat: received text chat message for invalid session"));
	}
}

void c_network_message_handler::handle_test(
	long channel_index,
	s_network_message_test const *message)
{
	network_test_messages_handle_message(channel_index, message->in_sequence, message->identifier);
}
