/*
NETWORK_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/delivery/network_link.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_messages.h"
#include "networking/network_constants.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/transport/transport_address.h"

/* ---------- constants */

enum
{
	k_network_channel_default_packet_size = 56,
	k_network_channel_default_packet_interval_msec = 100,
	k_network_channel_maximum_delay_msec = 1000,
	k_network_channel_message_storage_size = 2048
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\networking\\delivery\\network_channel.cpp"

/* ---------- public code */

bool c_network_channel::valid_channel_flags(unsigned long flags)
{
	bool valid = VALID_FLAGS(flags, k_network_channel_flags_count);

	valid = valid && (!TEST_FLAG(flags, _network_channel_transmit_only_bit) || !TEST_FLAG(flags, _network_channel_receive_only_bit));
	valid = valid && (!TEST_FLAG(flags, _network_channel_loopback_server_bit) || !TEST_FLAG(flags, _network_channel_loopback_client_bit));

	if (TEST_FLAG(flags, _network_channel_voice_only_bit))
	{
		valid = valid && !TEST_FLAG(flags, _network_channel_delivery_notification_bit);
	}

	if (!TEST_FLAG(flags, _network_channel_delivery_notification_bit))
	{
		valid = valid && !TEST_FLAG(flags, _network_channel_reliable_messages_bit);
	}

	if (TEST_FLAG(flags, _network_channel_simulation_bit))
	{
		valid = valid && TEST_FLAG(flags, _network_channel_reliable_messages_bit);
	}

	return valid;
}

bool c_network_channel::allocate(long channel_index, unsigned long flags, char const *remote_address_string, c_network_link *link, c_network_message_gateway *gateway, c_network_message_handler *message_handler)
{
	char const *name = NULL;
	bool success = true;

	match_assert(THIS_FILE, 67, valid_channel_flags(flags));
	match_assert(THIS_FILE, 68, link);
	match_assert(THIS_FILE, 69, gateway);
	match_assert(THIS_FILE, 70, message_handler);
	match_assert(THIS_FILE, 71, m_channel_state==_network_channel_state_none);
	match_assert(THIS_FILE, 74, !TEST_FLAG(flags, _network_channel_loopback_server_bit));
	match_assert(THIS_FILE, 75, !TEST_FLAG(flags, _network_channel_loopback_client_bit));

	m_channel_state = _network_channel_state_empty;
	m_channel_closure_reason = _network_channel_reason_none;
	m_channel_index = channel_index;
	m_channel_flags = flags;
	m_link = link;
	m_gateway = gateway;
	m_message_handler = message_handler;

	match_assert(THIS_FILE, 86, network_channel_get(m_channel_index)==this);

	m_client_count = 0;
	csmemset(m_clients, 0, sizeof(m_clients));

	csstrnzcpy(m_channel_name, remote_address_string == NULL ? "unknown" : remote_address_string, sizeof(m_channel_name));
	name = m_channel_name;

	if (success && TEST_FLAG(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		m_connection_index = network_connection_new(name);
		if (m_connection_index != NONE)
		{
			unsigned long client_flags =
				FLAG(_network_channel_client_can_lose_connection_bit) |
				FLAG(_network_channel_client_data_may_be_delayed_safely_bit);
			register_client(client_flags, network_connection_get(m_connection_index));
		}
		else
		{
			error(_error_silent, "### NET channel '%s' couldn't allocate connection", remote_address_string);
			success = false;
		}
	}

	if (success && TEST_FLAG(m_channel_flags, _network_channel_reliable_messages_bit))
	{
		m_message_queue_index = network_message_queue_new(name);
		if (m_message_queue_index != NONE)
		{
			unsigned long client_flags =
				FLAG(_network_channel_client_wants_retired_events_bit) |
				FLAG(_network_channel_client_can_lose_connection_bit);
			register_client(client_flags, network_message_queue_get(m_message_queue_index));
		}
		else
		{
			error(_error_silent, "### NET channel '%s' couldn't allocate message queue", remote_address_string);
			success = false;
		}
	}

	if (!success)
	{
		deallocate();
	}

	return success;
}

void c_network_channel::open(transport_address const *remote_address, bool send_connect_packets)
{
	match_assert(THIS_FILE, 145, remote_address && transport_address_valid(remote_address));
	match_assert(THIS_FILE, 146, allocated());
	match_assert(THIS_FILE, 147, closed());

	m_remote_address = *remote_address;
	m_channel_state = _network_channel_state_connecting;
	m_send_connect_packets = send_connect_packets;

	if (transport_address_is_loopback(remote_address))
	{
		match_assert(THIS_FILE, 156, TEST_FLAG(m_channel_flags, _network_channel_loopback_server_bit) || TEST_FLAG(m_channel_flags, _network_channel_loopback_client_bit));
	}
	else
	{
		SET_FLAG(m_channel_flags, _network_channel_loopback_server_bit, false);
		SET_FLAG(m_channel_flags, _network_channel_loopback_client_bit, false);
	}

	if (m_link->add_channel(m_channel_index, &m_remote_address))
	{
		if (m_send_connect_packets)
		{
			check_to_send_connect_packet(true);
		}

		reset_activity_times();

		if (m_connection_index != NONE)
		{
			c_network_connection *connection = network_connection_get(m_connection_index);
			connection->reset();
		}

		if (m_message_queue_index != NONE)
		{
			c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
			message_queue->reset();
		}
	}
	else
	{
		close(_network_channel_reason_link_refused_listening);
	}
}

void c_network_channel::open_loopback(bool client)
{
	match_assert(THIS_FILE, 208, allocated());
	match_assert(THIS_FILE, 209, closed());

	if (client)
	{
		SET_FLAG(m_channel_flags, _network_channel_loopback_server_bit, false);
		SET_FLAG(m_channel_flags, _network_channel_loopback_client_bit, true);

		transport_address loopback_address;
		transport_get_loopback_address(&loopback_address, k_network_port_loopback_server);
		open(&loopback_address, false);
		establish(false);
	}
	else
	{
		SET_FLAG(m_channel_flags, _network_channel_loopback_server_bit, true);
		SET_FLAG(m_channel_flags, _network_channel_loopback_client_bit, false);

		transport_address loopback_address;
		transport_get_loopback_address(&loopback_address, k_network_port_loopback_client);
		open(&loopback_address, false);
		establish(false);
	}
}

void c_network_channel::establish(bool send_established_message)
{
	match_assert(THIS_FILE, 253, allocated());

	if (!closed())
	{
		bool first_establishment = false;

		if (m_channel_state == _network_channel_state_connecting)
		{
			m_channel_state = _network_channel_state_connected;
			first_establishment = true;
			reset_activity_times();
		}

		if (send_established_message)
		{
			send_connection_established(first_establishment);
		}
	}
}

void c_network_channel::idle()
{
	match_assert(THIS_FILE, 282, allocated());

	if (m_channel_state == _network_channel_state_connecting && m_send_connect_packets)
	{
		check_to_send_connect_packet(false);
	}

	if (connected())
	{
		s_channel_client_info const *client = NULL;
		while (iterate_clients(&client, FLAG(_network_channel_client_can_lose_connection_bit)))
		{
			long closure_reason = _network_channel_reason_none;
			if (client->client->connection_lost(&closure_reason))
			{
				close(closure_reason);
				break;
			}
		}
	}

	if (connected())
	{
		bool clients_have_data = false;
		bool clients_have_delay_safe_data = false;
		bool should_send_packet;
		long packet_size;

		{
			s_channel_client_info const *client = NULL;
			while (iterate_clients(&client, 0))
			{
				if (client->client->has_data_to_transmit())
				{
					if (TEST_FLAG(client->flags, _network_channel_client_data_may_be_delayed_safely_bit))
					{
						clients_have_delay_safe_data = true;
					}
					else
					{
						clients_have_data = true;
					}
				}
			}
		}

		if (TEST_FLAG(m_channel_flags, _network_channel_simulation_bit))
		{
			should_send_packet = clients_have_data || (clients_have_delay_safe_data && network_time_since(m_last_send_timestamp) >= k_network_channel_maximum_delay_msec);
			packet_size = k_network_link_maximum_game_data_size;
		}
		else
		{
			should_send_packet = network_time_since(m_last_send_timestamp) >= k_network_channel_default_packet_interval_msec;
			packet_size = k_network_channel_default_packet_size;
		}

		if (should_send_packet)
		{
			byte packet_buffer[k_network_link_maximum_game_data_size];
			c_bitstream packet(packet_buffer, sizeof(packet_buffer));

			match_assert(THIS_FILE, 358, packet_size>0 && packet_size<=k_network_link_maximum_game_data_size);

			packet.set_data(packet_buffer, packet_size);
			send_packet(&packet);
			m_last_send_timestamp = network_time_get();
		}
	}
}

void c_network_channel::close(long closure_reason)
{
	match_assert(THIS_FILE, 374, closure_reason>_network_channel_reason_none && closure_reason<k_network_channel_reason_count);
	match_assert(THIS_FILE, 375, allocated());
	match_assert(THIS_FILE, 376, !closed());

	error(_error_silent, "### NET channel '%s' closing (reason #%d: %s)", get_name(), closure_reason, get_closure_reason_string(closure_reason));

	m_link->remove_channel(m_channel_index);

	m_channel_state = _network_channel_state_closed;
	m_channel_closure_reason = closure_reason;
}

void c_network_channel::deallocate()
{
	if (!closed())
	{
		close(_network_channel_reason_channel_deleted);
	}

	if (m_message_queue_index != NONE)
	{
		network_message_queue_delete(m_message_queue_index);
		m_message_queue_index = NONE;
	}

	if (m_connection_index != NONE)
	{
		network_connection_delete(m_connection_index);
		m_connection_index = NONE;
	}

	m_channel_state = _network_channel_state_none;
}

bool c_network_channel::receive_packet(c_bitstream *packet, bool consistency_check_only)
{
	long read_result = _network_read_result_ok;
	long packet_sequence_number = NONE;
	bool packet_received = false;

	match_assert(THIS_FILE, 425, packet);

	if (!consistency_check_only)
	{
		packet->begin_reading();
	}

	packet->read_identifier("channel");

	{
		s_channel_client_info const *client = NULL;
		while (iterate_clients(&client, 0))
		{
			read_result = client->client->read_from_packet(&packet_sequence_number, packet);
			if (read_result != _network_read_result_ok)
			{
				break;
			}
		}
	}

	if (packet->error_occurred())
	{
		read_result = _network_read_result_corrupt;
	}

	switch (read_result)
	{
	case _network_read_result_corrupt:
		error(_error_silent, "### NET an incoming channel packet failed to parse!");
		break;

	case _network_read_result_discard:
		break;

	case _network_read_result_ok:
		packet->finish_reading();
		packet_received = true;

		if (!consistency_check_only)
		{
			m_last_receive_timestamp = network_time_get();

			if (TEST_FLAG(m_channel_flags, _network_channel_delivery_notification_bit))
			{
				c_network_connection *connection = network_connection_get(m_connection_index);
				connection->update_packet_events();

				long packet_event;
				long sequence_number;
				while ((packet_event = connection->get_packet_event(&sequence_number)) != _network_packet_event_none)
				{
					if (packet_event == _network_packet_event_acknowledged || packet_event == _network_packet_event_delivered)
					{
						m_last_acknowledgement_timestamp = network_time_get();
					}

					if (packet_event == _network_packet_event_acknowledged)
					{
						s_channel_client_info const *client = NULL;
						while (iterate_clients(&client, FLAG(_network_channel_client_wants_acknowledgement_events_bit)))
						{
							client->client->notify_packet_acknowledged(sequence_number);
						}
					}

					if (packet_event == _network_packet_event_delivered || packet_event == _network_packet_event_lost)
					{
						bool delivered = packet_event == _network_packet_event_delivered;

						s_channel_client_info const *client = NULL;
						while (iterate_clients(&client, FLAG(_network_channel_client_wants_retired_events_bit)))
						{
							client->client->notify_packet_retired(sequence_number, delivered);
						}
					}
				}
			}

			if (TEST_FLAG(m_channel_flags, _network_channel_delivery_notification_bit))
			{
				c_network_connection *connection = network_connection_get(m_connection_index);
				connection->notify_packet_received(packet_sequence_number);
			}

			if (TEST_FLAG(m_channel_flags, _network_channel_reliable_messages_bit))
			{
				c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
				long message_type;
				long message_size;
				byte message_storage[k_network_channel_message_storage_size];
				while (message_queue->retrieve_message(&message_type, &message_size, sizeof(message_storage), message_storage))
				{
					m_message_handler->handle_channel_message(m_channel_index, message_type, message_size, message_storage);
				}
			}
		}
		break;

	default:
		match_unreachable(THIS_FILE, 548);
		break;
	}

	return packet_received;
}

void c_network_channel::send_packet(c_bitstream *packet)
{
	long packet_sequence_number = NONE;
	bool send_packet = true;

	match_assert(THIS_FILE, 560, packet);

	if (TEST_FLAG(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		packet_sequence_number = connection->generate_sequence_number(network_time_get());
		send_packet = packet_sequence_number != NONE;
	}

	if (send_packet)
	{
		long space_required_bits_total = 0;
		long space_required_bits_per_client[k_network_channel_maximum_clients];

		packet->begin_writing(8, network_globals.bitstream_debug_mode);
		packet->write_identifier("channel");

		long total_bits_available = packet->get_space_left_in_bits();

		match_assert(THIS_FILE, 586, m_client_count<=k_network_channel_maximum_clients);

		for (long client_index = 0; client_index < m_client_count; client_index++)
		{
			long client_bits = m_clients[client_index].client->space_required_bits(total_bits_available, total_bits_available - space_required_bits_total);
			space_required_bits_per_client[client_index] = client_bits;
			space_required_bits_total += client_bits;
		}

		if (space_required_bits_total > total_bits_available)
		{
			error(_error_silent, "### NET channel::send_packet: packet is too small (%d bits) to contain minimum client size (%d bits)!", total_bits_available, space_required_bits_total);
			send_packet = false;
		}

		if (send_packet)
		{
			s_channel_client_info const *client = NULL;
			while (iterate_clients(&client, 0))
			{
				long initial_space_remaining = packet->get_space_left_in_bits();
				long client_reserved_bits;

				{
					long client_index = client - m_clients;
					match_assert(THIS_FILE, 617, client_index>=0 && client_index<m_client_count);
					client_reserved_bits = space_required_bits_per_client[client_index];
				}

				match_assert(THIS_FILE, 621, initial_space_remaining >= client_reserved_bits);

				space_required_bits_total -= client_reserved_bits;
				match_assert(THIS_FILE, 626, space_required_bits_total>=0);

				client->client->write_to_packet(packet_sequence_number, packet, client_reserved_bits, space_required_bits_total);

				if (packet->get_space_left_in_bits() < space_required_bits_total)
				{
					long bits_written = initial_space_remaining - packet->get_space_left_in_bits();
					error(_error_silent, "### NET channel::send_packet: client '%s' overflowed by writing %d bits (min-request %d, left %d < %d)",
						client->client->get_client_name(),
						bits_written,
						client_reserved_bits,
						packet->get_space_left_in_bits(),
						space_required_bits_total);
					send_packet = false;
					break;
				}
			}
		}
	}

	if (send_packet)
	{
		packet->finish_writing(NULL);

		if (packet->begin_consistency_check())
		{
			receive_packet(packet, true);
		}

		m_link->send_channel(packet, 0, NULL, m_channel_index);
	}
}

void c_network_channel::send_message(long message_type, long message_size, void const *message_payload)
{
	match_assert(THIS_FILE, 672, has_reliable_messaging());

	c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
	message_queue->send_message(message_type, message_size, message_payload);
}

void c_network_channel::reset_activity_times()
{
	m_last_send_timestamp = network_time_get();
	m_last_receive_timestamp = network_time_get();
	m_last_acknowledgement_timestamp = network_time_get();
}

unsigned long c_network_channel::last_receive_activity()
{
	unsigned long timestamp = 0;

	if (connected())
	{
		timestamp = m_last_receive_timestamp;
	}

	return timestamp;
}

unsigned long c_network_channel::last_acknowledgement_activity()
{
	unsigned long timestamp = 0;

	if (connected())
	{
		timestamp = m_last_acknowledgement_timestamp;
	}

	return timestamp;
}

char const *c_network_channel::get_state_string(long state)
{
	char const *state_string = "<unknown>";
	switch (state)
	{
	case _network_channel_state_none:
		state_string = "none";
		break;
	case _network_channel_state_empty:
		state_string = "empty";
		break;
	case _network_channel_state_closed:
		state_string = "closed";
		break;
	case _network_channel_state_connecting:
		state_string = "connecting";
		break;
	case _network_channel_state_connected:
		state_string = "connected";
		break;
	}
	return state_string;
}

char const *c_network_channel::get_closure_reason_string(long closure_reason)
{
	char const *reason_string = "<unknown>";
	switch (closure_reason)
	{
	case _network_channel_reason_none:
		reason_string = "no-reason-given";
		break;
	case _network_channel_reason_link_destroyed:
		reason_string = "link-destroyed";
		break;
	case _network_channel_reason_link_refused_listening:
		reason_string = "link-refused-listen";
		break;
	case _network_channel_reason_channel_deleted:
		reason_string = "channel-deleted";
		break;
	case _network_channel_reason_connect_request_timeout:
		reason_string = "connect-timeout";
		break;
	case _network_channel_reason_connect_refuse:
		reason_string = "connect-refused";
		break;
	case _network_channel_reason_connection_overflowed:
		reason_string = "connection-overflow";
		break;
	case _network_channel_reason_message_queue_overflowed:
		reason_string = "message-overflow";
		break;
	case _network_channel_reason_session_ended:
		reason_string = "session-ended";
		break;
	case _network_channel_reason_session_timeout:
		reason_string = "session-timeout";
		break;
	}
	return reason_string;
}

char const *c_network_channel::get_name() const
{
	return m_channel_name;
}

void c_network_channel::check_to_send_connect_packet(bool first_connect_packet)
{
	match_assert(THIS_FILE, 820, m_channel_state==_network_channel_state_connecting && m_send_connect_packets);

	if (first_connect_packet)
	{
		m_first_connect_packet_timestamp = network_time_get();
	}

	if (network_time_since(m_first_connect_packet_timestamp) >= k_network_channel_connect_request_timeout_msec)
	{
		close(_network_channel_reason_connect_request_timeout);
	}
	else if (first_connect_packet || network_time_since(m_next_connect_packet_timestamp) >= 0)
	{
		error(_error_silent, "### NET channel '%s' sending connect request", get_name());

		s_network_message_connect_request message;
		message.requested_channel_flags = m_channel_flags;

		m_gateway->send_message_directed(&m_remote_address, _network_message_connect_request, sizeof(message), &message);

		m_next_connect_packet_timestamp = network_time_get() + k_network_channel_connect_request_interval_msec;
	}
}

void c_network_channel::send_connection_established(bool first_establishment)
{
	match_assert(THIS_FILE, 857, m_channel_state==_network_channel_state_connected);

	s_network_message_connect_establish message;
	message.unused = 0;

	if (TEST_FLAG(m_channel_flags, _network_channel_reliable_messages_bit))
	{
		if (first_establishment)
		{
			send_message(_network_message_connect_establish, sizeof(message), &message);
		}
	}
	else
	{
		m_gateway->send_message_directed(&m_remote_address, _network_message_connect_establish, sizeof(message), &message);
	}
}

void c_network_channel::register_client(unsigned long flags, c_network_channel_client *client)
{
	match_assert(THIS_FILE, 891, allocated());
	match_assert(THIS_FILE, 892, m_client_count<k_network_channel_maximum_clients);

	s_channel_client_info *client_info = &m_clients[m_client_count];
	m_client_count += 1;
	client_info->flags = flags;
	client_info->client = client;
}

bool c_network_channel::iterate_clients(s_channel_client_info const **client, unsigned long client_flags) const
{
	s_channel_client_info const *next_client = NULL;
	long previous_client_index = NONE;

	match_assert(THIS_FILE, 912, client);

	if (*client != NULL)
	{
		previous_client_index = *client - m_clients;
		match_assert(THIS_FILE, 917, previous_client_index>=0 && previous_client_index<m_client_count);
	}

	for (long client_index = previous_client_index + 1; client_index < m_client_count; client_index++)
	{
		s_channel_client_info const *current_client = &m_clients[client_index];
		if ((current_client->flags & client_flags) == client_flags)
		{
			next_client = current_client;
			break;
		}
	}

	*client = next_client;
	return next_client != NULL;
}
