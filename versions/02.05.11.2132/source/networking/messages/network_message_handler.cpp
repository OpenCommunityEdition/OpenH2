/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "networking/bungiexnet/message_header.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_broadcast_search.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_connect.h"
#include "networking/messages/network_messages_session.h"
#include "networking/network_client_manager.h"
#include "networking/network_client_message_handler.h"
#include "networking/network_game_globals.h"
#include "networking/network_globals.h"
#include "networking/network_server_manager.h"
#include "networking/network_server_message_handler.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_security.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\messages\\network_message_handler.cpp"

enum
{
	k_legacy_message_buffer_size = 1027
};

enum e_legacy_message_destination
{
	_legacy_message_destination_none = 0,
	_legacy_message_destination_server_datagram,
	_legacy_message_destination_server_client,
	_legacy_message_destination_client_datagram,
	_legacy_message_destination_client,
	k_legacy_message_destination_count
};

/* ---------- public code */

bool c_network_message_handler::initialize_handler(c_network_link *link, c_network_message_type_collection const *message_types, c_network_message_gateway *message_gateway)
{
	match_assert(THIS_FILE, 52, !m_initialized);
	match_assert(THIS_FILE, 53, link);
	match_assert(THIS_FILE, 54, message_types);
	match_assert(THIS_FILE, 55, message_gateway);

	m_link = link;
	m_message_types = message_types;
	m_message_gateway = message_gateway;
	m_message_gateway->attach_handler(this);
	csmemset(m_sessions, 0, sizeof(m_sessions));
	m_initialized = true;

	return m_initialized;
}

void c_network_message_handler::register_session(long session_type, c_network_session *session)
{
	match_assert(THIS_FILE, 77, m_initialized);
	match_assert(THIS_FILE, 78, session);
	match_assert(THIS_FILE, 79, session_type>=0 && session_type<k_network_session_type_count);
	match_assert(THIS_FILE, 82, m_sessions[session_type]==NULL);

	m_sessions[session_type] = session;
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
		csmemset(m_sessions, 0, sizeof(m_sessions));
		m_message_types = NULL;
		m_link = NULL;
		m_initialized = false;
	}
}

void c_network_message_handler::handle_out_of_band_message(transport_address const *incoming_address, long message_type, long message_storage_size, void const *message_storage)
{
	match_assert(THIS_FILE, 119, m_initialized);

	switch (message_type)
	{
	case _network_message_ping:
		match_assert(THIS_FILE, 126, message_storage_size==sizeof(s_network_message_ping));
		handle_ping(incoming_address, (s_network_message_ping const *)message_storage);
		break;
	case _network_message_pong:
		match_assert(THIS_FILE, 131, message_storage_size==sizeof(s_network_message_pong));
		handle_pong(incoming_address, (s_network_message_pong const *)message_storage);
		break;
	case _network_message_broadcast_search:
		match_assert(THIS_FILE, 136, message_storage_size==sizeof(s_network_message_broadcast_search));
		handle_broadcast_search(incoming_address, (s_network_message_broadcast_search const *)message_storage);
		break;
	case _network_message_broadcast_reply:
		match_assert(THIS_FILE, 141, message_storage_size==sizeof(s_network_message_broadcast_reply));
		handle_broadcast_reply(incoming_address, (s_network_message_broadcast_reply const *)message_storage);
		break;
	case _network_message_connect_request:
		match_assert(THIS_FILE, 146, message_storage_size==sizeof(s_network_message_connect_request));
		handle_connect_request(incoming_address, (s_network_message_connect_request const *)message_storage);
		break;
	case _network_message_connect_refuse:
	{
		long channel_index = m_link->get_associated_channel(_network_packet_mode_channel, incoming_address);
		if (channel_index != NONE)
		{
			match_assert(THIS_FILE, 156, message_storage_size==sizeof(s_network_message_connect_refuse));
			handle_connect_refuse(channel_index, (s_network_message_connect_refuse const *)message_storage);
		}
		break;
	}
	case _network_message_connect_establish:
	{
		long channel_index = m_link->get_associated_channel(_network_packet_mode_channel, incoming_address);
		if (channel_index != NONE)
		{
			match_assert(THIS_FILE, 168, message_storage_size==sizeof(s_network_message_connect_establish));
			handle_connect_establish(channel_index, (s_network_message_connect_establish const *)message_storage);
		}
		break;
	}
	case _network_message_join_request:
		match_assert(THIS_FILE, 175, message_storage_size==sizeof(s_network_message_join_request));
		handle_join_request(incoming_address, (s_network_message_join_request const *)message_storage);
		break;
	case _network_message_join_refuse:
		match_assert(THIS_FILE, 180, message_storage_size==sizeof(s_network_message_join_refuse));
		handle_join_refuse(incoming_address, (s_network_message_join_refuse const *)message_storage);
		break;
	case _network_message_leave_acknowledge:
		match_assert(THIS_FILE, 185, message_storage_size==sizeof(s_network_message_leave_acknowledge));
		handle_leave_acknowledge(incoming_address, (s_network_message_leave_acknowledge const *)message_storage);
		break;
	case _network_message_raw_data:
		handle_raw_data(NONE, incoming_address, message_storage_size, (s_network_message_raw_data const *)message_storage);
		break;
	default:
		if (network_globals.enable_traffic_warnings)
		{
			error(_error_silent, "### NET '%s' message (type %d) received out-of-band and discarded", m_message_types->get_message_type_name(message_type), message_type);
		}
		break;
	}
}

void c_network_message_handler::handle_channel_message(long channel_index, long message_type, long message_storage_size, void const *message_storage)
{
	match_assert(THIS_FILE, 214, m_initialized);

	switch (message_type)
	{
	case _network_message_connect_establish:
		match_assert(THIS_FILE, 221, message_storage_size==sizeof(s_network_message_connect_establish));
		handle_connect_establish(channel_index, (s_network_message_connect_establish const *)message_storage);
		break;
	case _network_message_leave_session:
		match_assert(THIS_FILE, 226, message_storage_size==sizeof(s_network_message_leave_session));
		handle_leave_session(channel_index, (s_network_message_leave_session const *)message_storage);
		break;
	case _network_message_peer_add:
		match_assert(THIS_FILE, 231, message_storage_size==sizeof(s_network_message_peer_add));
		handle_peer_add(channel_index, (s_network_message_peer_add const *)message_storage);
		break;
	case _network_message_peer_remove:
		match_assert(THIS_FILE, 236, message_storage_size==sizeof(s_network_message_peer_remove));
		handle_peer_remove(channel_index, (s_network_message_peer_remove const *)message_storage);
		break;
	case _network_message_session_update:
		match_assert(THIS_FILE, 241, message_storage_size==sizeof(s_network_message_session_update));
		handle_session_update(channel_index, (s_network_message_session_update const *)message_storage);
		break;
	case _network_message_test:
		match_assert(THIS_FILE, 246, message_storage_size==sizeof(s_network_message_test));
		handle_test(channel_index, (s_network_message_test const *)message_storage);
		break;
	case _network_message_raw_data:
	{
		c_network_channel *channel = network_channel_get(channel_index);
		transport_address remote_address;

		if (channel->get_remote_address(&remote_address))
		{
			handle_raw_data(channel_index, &remote_address, message_storage_size, (s_network_message_raw_data const *)message_storage);
		}
		else
		{
			if (network_globals.enable_traffic_warnings)
			{
				error(_error_silent, "### NET discarding legacy message over channel '%s' (channel not open)", channel->get_name());
			}
		}
		break;
	}
	default:
		if (network_globals.enable_traffic_warnings)
		{
			error(_error_silent, "### NET '%s' message (type %d) received over channel '%s' and discarded", m_message_types->get_message_type_name(message_type), message_type, network_channel_get(channel_index)->get_name());
		}
		break;
	}
}

/* ---------- private code */

void c_network_message_handler::handle_ping(transport_address const *incoming_address, s_network_message_ping const *message)
{
	if (false)
	{
		char stringbuf[256];
		error(_error_silent, "### NET ping #%d received from '%s'", message->unique_identifier, transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), false, false));
	}

	s_network_message_pong reply;
	reply.unique_identifier = message->unique_identifier;
	reply.origin_timestamp = message->origin_timestamp;
	reply.qos_response = _network_qos_response_accept;
	m_message_gateway->send_message_directed(incoming_address, _network_message_pong, sizeof(reply), &reply);
}

void c_network_message_handler::handle_pong(transport_address const *incoming_address, s_network_message_pong const *message)
{
	long latency_msec = network_time_since(message->origin_timestamp);
	char stringbuf[256];

	error(_error_silent, "### NET ping #%d %dms returned from '%s'", message->unique_identifier, latency_msec, transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), false, false));
	network_test_handle_ping_reply(incoming_address);
}

void c_network_message_handler::handle_broadcast_search(transport_address const *incoming_address, s_network_message_broadcast_search const *message)
{
	if (false)
	{
		char stringbuf[256];
		error(_error_silent, "### NET received broadcast search from '%s'", transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), false, false));
	}

	if (message->protocol_version == k_network_protocol_version)
	{
		c_network_session *session = NULL;
		s_transport_secure_nonce local_search_nonce;
		s_transport_secure_address local_address;
		bool ignore_message = false;

		if (!ignore_message && network_broadcast_search_active(&local_search_nonce))
		{
			ignore_message = transport_secure_nonce_compare(&message->search_nonce, &local_search_nonce);
		}

		if (!ignore_message && !network_life_cycle_hosting_system_link_session(&session))
		{
			ignore_message = true;
		}

		if (!ignore_message && !transport_secure_address_get(&local_address, NULL))
		{
			error(_error_silent, "### NET unable to reply to broadcast search, cannot get a secure local address to return");
			ignore_message = true;
		}

		if (!ignore_message)
		{
			s_network_message_broadcast_reply reply;

			csmemset(&reply, 0, sizeof(reply));
			reply.protocol_version = k_network_protocol_version;
			reply.platform = k_transport_local_platform;
			reply.search_nonce = message->search_nonce;
			reply.session_type = (word)session->session_type();
			session->get_secure_key(&reply.session_id, &reply.session_key);
			reply.host_address = local_address;
			network_get_machine_name(reply.session_name, k_network_session_peer_name_length);
			reply.machine_count = 1;
			reply.player_count = 1;
			reply.maximum_player_count = 16;
			reply.score_to_win = 10;
			m_message_gateway->send_message_broadcast(_network_message_broadcast_reply, sizeof(reply), &reply);
		}
	}
	else
	{
		error(_error_silent, "### NET received broadcast search message with incorrect protocol version (%d!=%d)", message->protocol_version, k_network_protocol_version);
	}
}

void c_network_message_handler::handle_broadcast_reply(transport_address const *incoming_address, s_network_message_broadcast_reply const *message)
{
	if (false)
	{
		char stringbuf[256];
		char namebuf[256];
		error(_error_silent, "### NET received broadcast reply from '%s' (%s)",
			transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), false, false),
			wide_to_ascii(message->session_name, namebuf, sizeof(namebuf)));
	}

	if (message->protocol_version == k_network_protocol_version)
	{
		s_transport_secure_nonce search_nonce;

		if (network_broadcast_search_active(&search_nonce) &&
			transport_secure_nonce_compare(&message->search_nonce, &search_nonce))
		{
			network_broadcast_search_handle_reply(incoming_address, message);
		}
	}
}

void c_network_message_handler::handle_join_request(transport_address const *incoming_address, s_network_message_join_request const *message)
{
	if (false)
	{
		char stringbuf[256];
		error(_error_silent, "### NET received join request from '%s'", transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), false, false));
	}

	if (message->protocol_version == k_network_protocol_version)
	{
		c_network_session *session = get_session(message->session_type);
		long refuse_reason = _network_join_refuse_reason_none;
		bool request_accepted = false;

		if (session != NULL && session->established() && session->is_host())
		{
			s_transport_secure_identifier session_id;

			session->get_secure_key(&session_id, NULL);
			if (csmemcmp(&session_id, &message->session_id, sizeof(session_id)) == 0)
			{
				if (session->join_slots_available(message->joining_machine_count, message->joining_user_count))
				{
					if (session->join_accept(
						message->joining_machine_count,
						message->joining_user_count,
						&message->join_nonce,
						message->machine_user_counts,
						message->machine_addresses,
						&refuse_reason))
					{
						request_accepted = true;
					}
					else
					{
						match_assert(THIS_FILE, 474, refuse_reason!=_network_join_refuse_reason_none);
					}
				}
				else
				{
					refuse_reason = _network_join_refuse_reason_session_full;
				}
			}
			else
			{
				refuse_reason = _network_join_refuse_reason_session_not_found;
			}
		}
		else
		{
			refuse_reason = _network_join_refuse_reason_session_not_found;
		}

		if (!request_accepted)
		{
			s_network_message_join_refuse refuse_message;

			match_assert(THIS_FILE, 500, refuse_reason!=_network_join_refuse_reason_none);
			error(_error_silent, "### NET sending join refusal (%s) to '%s'", network_message_join_refuse_get_reason_string(refuse_reason), transport_address_get_string(incoming_address));

			csmemset(&refuse_message, 0, sizeof(refuse_message));
			refuse_message.session_type = message->session_type;
			refuse_message.refuse_reason = (e_network_join_refuse_reason)refuse_reason;
			m_message_gateway->send_message_directed(incoming_address, _network_message_join_refuse, sizeof(refuse_message), &refuse_message);
		}
	}
}

void c_network_message_handler::handle_join_refuse(transport_address const *incoming_address, s_network_message_join_refuse const *message)
{
	c_network_session *session = get_session(message->session_type);

	if (true)
	{
		char stringbuf[256];
		error(_error_silent, "### NET received join refusal from '%s'", transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), false, false));
	}

	if (session != NULL && session->waiting_for_host_connection(incoming_address))
	{
		session->host_connection_refused(incoming_address);
	}
	else
	{
		error(_error_silent, "### NET ignoring join refusal (%s) from '%s'", c_network_session::get_type_string(message->session_type), transport_address_get_string(incoming_address));
	}
}

void c_network_message_handler::handle_leave_session(long channel_index, s_network_message_leave_session const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = get_session(message->session_type);

	if (true)
	{
		error(_error_silent, "### NET received session leave from '%s'", incoming_channel->get_name());
	}

	if (session != NULL && session->is_host())
	{
		long peer_index = session->find_channel(channel_index);

		if (peer_index != NONE)
		{
			if (session->handle_leave_request(peer_index))
			{
				error(_error_silent, "### NET session handled leave-session request (%s) from '%s'", c_network_session::get_type_string(message->session_type), incoming_channel->get_name());
			}
			else
			{
				error(_error_silent, "### NET session failed to handle leave-session request (%s) from '%s'", c_network_session::get_type_string(message->session_type), incoming_channel->get_name());
			}
		}
		else
		{
			error(_error_silent, "### NET channel '%s' ignoring leave-session (session not tracking this channel)", incoming_channel->get_name());
		}
	}
	else
	{
		error(_error_silent, "### NET channel '%s' ignoring leave-session (not hosting)", incoming_channel->get_name());
	}
}

void c_network_message_handler::handle_leave_acknowledge(transport_address const *incoming_address, s_network_message_leave_acknowledge const *message)
{
	c_network_session *session = get_session(message->session_type);

	if (true)
	{
		char stringbuf[256];
		error(_error_silent, "### NET received leave acknowledgement from '%s'", transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), false, false));
	}

	if (session != NULL && session->leaving_session())
	{
		session->handle_leave_acknowledgement(incoming_address);
	}
	else
	{
		error(_error_silent, "### NET ignoring leave-session acknowledement (%s) from '%s' as we are not leaving (state=%s)",
			c_network_session::get_type_string(message->session_type),
			transport_address_get_string(incoming_address),
			session == NULL ? "no-session" : session->get_state_string());
	}
}

void c_network_message_handler::handle_peer_add(long channel_index, s_network_message_peer_add const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = get_session(message->session_type);

	if (true)
	{
		/* an original bug: the index of the peer is not passed */
		error(_error_silent, "### NET received peer add (%s peer %d) from '%s'", c_network_session::get_type_string(message->session_type), incoming_channel->get_name());
	}

	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_peer_add(message))
		{
			error(_error_silent, "### NET session handled peer-add (%s peer %d)", c_network_session::get_type_string(message->session_type), message->peer_index);
		}
		else
		{
			error(_error_silent, "### NET session failed to handle peer-add (%s peer %d) from '%s'", c_network_session::get_type_string(message->session_type), message->peer_index, incoming_channel->get_name());
		}
	}
	else
	{
		error(_error_silent, "### NET channel '%s' ignoring peer-add (channel is not authoritative)", incoming_channel->get_name());
	}
}

void c_network_message_handler::handle_peer_remove(long channel_index, s_network_message_peer_remove const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = get_session(message->session_type);

	if (true)
	{
		/* an original bug: the index of the peer is not passed */
		error(_error_silent, "### NET received peer remove (%s peer %d) from '%s'", c_network_session::get_type_string(message->session_type), incoming_channel->get_name());
	}

	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_peer_remove(message))
		{
			error(_error_silent, "### NET session handled peer-remove (%s peer %d)", c_network_session::get_type_string(message->session_type), message->peer_index);
		}
		else
		{
			error(_error_silent, "### NET session failed to handle peer-remove (%s peer %d) from '%s'", c_network_session::get_type_string(message->session_type), message->peer_index, incoming_channel->get_name());
		}
	}
	else
	{
		error(_error_silent, "### NET channel '%s' ignoring peer-remove (channel is not authoritative)", incoming_channel->get_name());
	}
}

void c_network_message_handler::handle_session_update(long channel_index, s_network_message_session_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = get_session(message->session_type);

	if (true)
	{
		error(_error_silent, "### NET received session update (%s update %d) from '%s'", c_network_session::get_type_string(message->session_type), message->update_number, incoming_channel->get_name());
	}

	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_session_update(message))
		{
			error(_error_silent, "### NET session handled session-update (%s update %d)", c_network_session::get_type_string(message->session_type), message->update_number);
		}
		else
		{
			error(_error_silent, "### NET session failed to handle session-update (%s update %d) from '%s'", c_network_session::get_type_string(message->session_type), message->update_number, incoming_channel->get_name());
		}
	}
	else
	{
		error(_error_silent, "### NET channel '%s' ignoring session-update (channel is not authoritative)", incoming_channel->get_name());
	}
}

void c_network_message_handler::handle_connect_request(transport_address const *incoming_address, s_network_message_connect_request const *message)
{
	network_game_server *server;
	long refuse_reason;
	long channel_index = NONE;
	bool create_channel;

	server = global_network_game_server_get();
	refuse_reason = _network_connect_refuse_reason_none;

	{
		char stringbuf[256];
		error(_error_silent, "### NET received connect request from '%s'", transport_address_to_string(incoming_address, stringbuf, sizeof(stringbuf), false, false));
	}

	if (g_network_test_channel_ignore)
	{
		return;
	}

	if (transport_address_is_loopback(incoming_address) ||
		TEST_FLAG(message->requested_channel_flags, _network_channel_loopback_client_bit) ||
		TEST_FLAG(message->requested_channel_flags, _network_channel_loopback_server_bit))
	{
		refuse_reason = _network_connect_refuse_reason_invalid_channel_flags;
		create_channel = false;
	}
	else
	{
		channel_index = m_link->get_associated_channel(_network_packet_mode_channel, incoming_address);
		create_channel = channel_index == NONE;
	}

	if (create_channel)
	{
		unsigned long channel_flags = 0;

		SET_FLAG(channel_flags, _network_channel_transmit_only_bit, TEST_FLAG(message->requested_channel_flags, _network_channel_receive_only_bit));
		SET_FLAG(channel_flags, _network_channel_receive_only_bit, TEST_FLAG(message->requested_channel_flags, _network_channel_transmit_only_bit));
		SET_FLAG(channel_flags, _network_channel_voice_only_bit, TEST_FLAG(message->requested_channel_flags, _network_channel_voice_only_bit));
		SET_FLAG(channel_flags, _network_channel_delivery_notification_bit, TEST_FLAG(message->requested_channel_flags, _network_channel_delivery_notification_bit));
		SET_FLAG(channel_flags, _network_channel_reliable_messages_bit, TEST_FLAG(message->requested_channel_flags, _network_channel_reliable_messages_bit));
		SET_FLAG(channel_flags, _network_channel_simulation_bit, TEST_FLAG(message->requested_channel_flags, _network_channel_simulation_bit));

		if (!c_network_channel::valid_channel_flags(channel_flags))
		{
			refuse_reason = _network_connect_refuse_reason_invalid_channel_flags;
		}
		else
		{
			char const *channel_name = NULL;
			bool connection_accepted = false;
			c_network_session *session = NULL;
			char channel_name_storage[256];

			csstrnzcpy(channel_name_storage, "", sizeof(channel_name_storage));
			channel_name = channel_name_storage;

			if (server != NULL)
			{
				if (network_game_server_desire_new_client(server, incoming_address))
				{
					connection_accepted = true;
					csnzprintf(channel_name_storage, sizeof(channel_name_storage), "cli-%s", transport_address_get_string(incoming_address));
				}
				else
				{
					refuse_reason = _network_connect_refuse_reason_not_in_session;
				}
			}
			else
			{
				for (long session_index = 0; session_index < k_network_session_type_count; session_index++)
				{
					c_network_session *test_session = m_sessions[session_index];

					if (test_session != NULL &&
						TEST_FLAG(channel_flags, _network_channel_delivery_notification_bit) &&
						TEST_FLAG(channel_flags, _network_channel_reliable_messages_bit) &&
						test_session->waiting_for_host_connection(incoming_address))
					{
						session = test_session;
						connection_accepted = true;
						break;
					}
				}

				if (session == NULL)
				{
					refuse_reason = _network_connect_refuse_reason_not_in_session;
				}
			}

			if (g_network_test_channel_accept)
			{
				connection_accepted = true;
				refuse_reason = _network_connect_refuse_reason_none;
				csnzprintf(channel_name_storage, sizeof(channel_name_storage), "%s-%s",
					TEST_FLAG(channel_flags, _network_channel_voice_only_bit) ? "voice" : "chan",
					transport_address_get_string(incoming_address));
			}

			if (connection_accepted)
			{
				channel_index = network_channel_new(channel_name, channel_flags);
				if (channel_index == NONE)
				{
					refuse_reason = _network_connect_refuse_reason_too_many_channels;
				}
				else
				{
					c_network_channel *channel = network_channel_get(channel_index);
					bool channel_accepted = false;

					channel->open(incoming_address, false);

					if (server != NULL)
					{
						channel_accepted = network_game_server_add_new_client(server, incoming_address, NULL, channel_index);
					}
					else if (session != NULL)
					{
						channel_accepted = session->host_connection_accept(incoming_address, channel_index);
					}

					if (!channel_accepted)
					{
						error(_error_silent, "### NET handle_connect_request: unable to accept incoming channel!");
						refuse_reason = _network_connect_refuse_reason_not_in_session;
						network_channel_delete(channel_index);
						channel_index = NONE;
					}
				}
			}
			else
			{
				match_assert(THIS_FILE, 889, refuse_reason!=_network_connect_refuse_reason_none);
			}
		}
	}

	if (channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(channel_index);
		channel->establish(true);
	}
	else
	{
		if (server != NULL)
		{
			byte rejection_message[1024];
			long rejection_message_size;

			if (network_game_server_build_rejection_message(sizeof(rejection_message), &rejection_message_size, rejection_message))
			{
				network_game_server_send_message_unreliable(server, incoming_address, (unsigned short *)rejection_message);
			}
		}

		s_network_message_connect_refuse refuse_message;

		match_assert(THIS_FILE, 920, refuse_reason!=_network_connect_refuse_reason_none);
		error(_error_silent, "### NET sending connection refusal (%s) to '%s'", network_message_connect_refuse_get_reason_string(refuse_reason), transport_address_get_string(incoming_address));

		refuse_message.connect_refuse_reason = (e_network_connect_refuse_reason)refuse_reason;
		m_message_gateway->send_message_directed(incoming_address, _network_message_connect_refuse, sizeof(refuse_message), &refuse_message);
	}
}

void c_network_message_handler::handle_connect_refuse(long channel_index, s_network_message_connect_refuse const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);

	if (!incoming_channel->closed() && !incoming_channel->connected())
	{
		error(_error_silent, "### NET channel '%s' connection refused (%s)", incoming_channel->get_name(), network_message_connect_refuse_get_reason_string(message->connect_refuse_reason));
		incoming_channel->close(_network_channel_reason_connect_refuse);
	}
	else
	{
		error(_error_silent, "### NET channel '%s' ignoring connect refusal (%s)", incoming_channel->get_name(), incoming_channel->closed() ? "already closed" : "currently connected");
	}
}

void c_network_message_handler::handle_connect_establish(long channel_index, s_network_message_connect_establish const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);

	if (!incoming_channel->closed() && !incoming_channel->connected())
	{
		error(_error_silent, "### NET channel '%s' connection established", incoming_channel->get_name());
		incoming_channel->establish(false);
	}
	else
	{
		error(_error_silent, "### NET channel '%s' ignoring connect establish (%s)", incoming_channel->get_name(), incoming_channel->closed() ? "currently closed" : "already established");
	}
}

void c_network_message_handler::handle_test(long channel_index, s_network_message_test const *message)
{
	network_test_messages_handle_message(channel_index, message->in_sequence, message->identifier);
}

void c_network_message_handler::handle_raw_data(long channel_index, transport_address const *incoming_address, long message_storage_size, s_network_message_raw_data const *message)
{
	c_network_channel *channel = channel_index == NONE ? NULL : network_channel_get(channel_index);
	bool discard_message = false;

	if (channel != NULL && !channel->connected())
	{
		discard_message = true;
	}

	if (!discard_message)
	{
		network_game_server *server = global_network_game_server_get();
		network_game_client *client = global_network_game_client_get();
		network_client_machine *client_machine = NULL;
		long legacy_destination = _legacy_message_destination_none;

		if (server != NULL)
		{
			if (channel_index == NONE)
			{
				legacy_destination = _legacy_message_destination_server_datagram;
			}
			else if (!channel->is_loopback_client())
			{
				client_machine = network_game_server_get_client_machine_at_connection(server, NULL, channel_index);
				if (client_machine != NULL)
				{
					legacy_destination = _legacy_message_destination_server_client;
				}
			}
		}

		if (client != NULL && legacy_destination == _legacy_message_destination_none)
		{
			if (channel_index == NONE)
			{
				legacy_destination = _legacy_message_destination_client_datagram;
			}
			else if (!channel->is_loopback_server())
			{
				transport_address server_address;

				network_game_client_get_remote_server_address(client, &server_address);
				if (transport_address_equivalent(incoming_address, &server_address, true))
				{
					legacy_destination = _legacy_message_destination_client;
				}
			}
		}

		if (legacy_destination != _legacy_message_destination_none)
		{
			byte message_buffer[k_legacy_message_buffer_size];
			unsigned short *raw_message = unpack_network_game_message_from_raw_message(message, message_buffer, sizeof(message_buffer));

			if (raw_message != NULL)
			{
				bool handled;
				long message_size = GET_MESSAGE_SIZE(*raw_message);

				switch (legacy_destination)
				{
				case _legacy_message_destination_server_datagram:
					handled = network_game_server_handle_datagram(server, raw_message, (short)message_size, incoming_address);
					break;
				case _legacy_message_destination_server_client:
					handled = network_game_server_handle_client_message(server, client_machine, raw_message, (short)message_size);
					break;
				case _legacy_message_destination_client_datagram:
				case _legacy_message_destination_client:
					handled = network_game_client_handle_message(client, raw_message, (short)message_size, incoming_address);
					break;
				default:
					match_unreachable(THIS_FILE, 1080);
					break;
				}

				if (!handled)
				{
					error(_error_silent, "### NET legacy destination %d failed to handle out-of-band message (type %d size %d decoded %d), aborting game",
						legacy_destination,
						message->header.raw_message_type,
						message->header.raw_message_size,
						message_size);
					network_game_abort_with_error();
				}
			}
			else
			{
				error(_error_silent, "### NET discarded a malformed legacy message intended for legacy destination %d", legacy_destination);
			}
		}
	}
	else
	{
		if (network_globals.enable_traffic_warnings)
		{
			error(_error_silent, "### NET discarded a legacy message on '%s' (channel not connected)", channel->get_name());
		}
	}
}

c_network_session *c_network_message_handler::get_session(long session_type)
{
	c_network_session *session = NULL;

	if (session_type >= 0 && session_type < k_network_session_type_count)
	{
		session = m_sessions[session_type];
	}

	return session;
}
