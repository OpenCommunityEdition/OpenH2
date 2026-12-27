#include "mcc/vista.h"

/*
NETWORK_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/delivery/network_link.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "../messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/network_configuration.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport_address.h"

/* ---------- constants */

enum
{
	k_network_channel_filler_size_maximum_bytes = 1536,
	k_network_channel_filler_size_bits = 14,
	k_network_message_space_maximum_size_bytes = 0x4000,
};

/* iterator_next numbers the base clients from 0 and the simulation clients from 0 with this bit set */
enum
{
	_client_designator_simulation_client_bit = 31,
};

/* ---------- macros */

#undef memset
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\delivery\\network_channel.cpp"

/* ---------- public code */

bool c_network_channel::valid_channel_flags(
	unsigned long flags)
{
	bool valid = VALID_BITS(flags, k_network_channel_flags_count);

	valid = valid && (!TEST_BIT(flags, _network_channel_transmit_only_bit) || !TEST_BIT(flags, _network_channel_receive_only_bit));
	valid = valid && (!TEST_BIT(flags, _network_channel_loopback_server_bit) || !TEST_BIT(flags, _network_channel_loopback_client_bit));

	if (TEST_BIT(flags, _network_channel_voice_only_bit))
	{
		valid = valid && !TEST_BIT(flags, _network_channel_delivery_notification_bit);
	}

	if (!TEST_BIT(flags, _network_channel_delivery_notification_bit))
	{
		valid = valid && !TEST_BIT(flags, _network_channel_reliable_messages_bit);
		valid = valid && !TEST_BIT(flags, _network_channel_simulation_bit);
	}

	if (!TEST_BIT(flags, _network_channel_reliable_messages_bit))
	{
		valid = valid && !TEST_BIT(flags, _network_channel_simulation_bit);
	}

	return valid;
}

bool c_network_channel::allocate(
	long channel_index,
	unsigned long flags,
	char const *remote_address_string,
	c_network_link *link,
	c_network_message_gateway *gateway,
	c_network_message_handler *message_handler,
	s_channel_configuration const *configuration)
{
	bool success = true;

	match_assert(THIS_FILE, 88, valid_channel_flags(flags));
	match_assert(THIS_FILE, 89, link);
	match_assert(THIS_FILE, 90, gateway);
	match_assert(THIS_FILE, 91, message_handler);
	match_assert(THIS_FILE, 92, configuration);
	match_assert(THIS_FILE, 93, m_channel_state==_network_channel_state_none);
	match_assert(THIS_FILE, 96, !TEST_BIT(flags, _network_channel_loopback_server_bit));
	match_assert(THIS_FILE, 97, !TEST_BIT(flags, _network_channel_loopback_client_bit));

	m_channel_state = _network_channel_state_empty;
	m_channel_closure_reason = _network_channel_reason_none;
	memset(&m_channel_closure_address, 0, sizeof(m_channel_closure_address));
	m_channel_index = channel_index;
	m_channel_flags = flags;
	m_channel_identifier = NONE;
	m_remote_channel_identifier = NONE;
	m_link = link;
	m_gateway = gateway;
	m_message_handler = message_handler;
	m_configuration = configuration;

	match_assert(THIS_FILE, 112, network_channel_get(m_channel_index)==this);

	m_client_count = 0;
	memset(m_clients, 0, sizeof(m_clients));
	m_simulation_interface = NULL;
	m_observer_interface = NULL;

	csstrnzcpy(m_channel_name, remote_address_string == NULL ? "unknown" : remote_address_string, sizeof(m_channel_name));

	if (success && TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		m_connection_index = network_connection_new(get_name());
		if (m_connection_index != NONE)
		{
			unsigned long client_flags =
				FLAG(_network_channel_client_base_client_bit) |
				FLAG(_network_channel_client_can_lose_connection_bit) |
				FLAG(_network_channel_client_data_may_be_delayed_safely_bit);
			register_base_client(client_flags, network_connection_get(m_connection_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:channel: [%s] failed to allocate components, out of connections", get_name()));
			success = false;
		}
	}

	if (success && TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit))
	{
		m_message_queue_index = network_message_queue_new(get_name());
		if (m_message_queue_index != NONE)
		{
			unsigned long client_flags =
				FLAG(_network_channel_client_base_client_bit) |
				FLAG(_network_channel_client_wants_retired_events_bit) |
				FLAG(_network_channel_client_can_lose_connection_bit);
			register_base_client(client_flags, network_message_queue_get(m_message_queue_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:channel: [%s] failed to allocate components, out of message queues", get_name()));
			success = false;
		}
	}

	if (success && TEST_BIT(m_channel_flags, _network_channel_simulation_bit))
	{
		unsigned long client_flags = FLAG(_network_channel_client_base_client_bit);
		register_base_client(client_flags, &m_simulation_gatekeeper);
	}

	if (!success)
	{
		deallocate();
	}

	return success;
}

void c_network_channel::open(
	transport_address const *remote_address,
	s_transport_secure_identifier const *session_id,
	bool initiate_connection)
{
	match_assert(THIS_FILE, 192, remote_address && transport_address_valid(remote_address));
	match_assert(THIS_FILE, 193, allocated());
	match_assert(THIS_FILE, 194, closed());
	match_assert(THIS_FILE, 195, m_simulation_interface==NULL);

	m_remote_address = *remote_address;
	m_session_id = *session_id;
	m_channel_state = _network_channel_state_connecting;
	m_send_connect_packets = initiate_connection;

	if (transport_address_is_loopback(remote_address))
	{
		match_assert(THIS_FILE, 205, TEST_BIT(m_channel_flags, _network_channel_loopback_server_bit) || TEST_BIT(m_channel_flags, _network_channel_loopback_client_bit));
	}
	else
	{
		SET_BIT(m_channel_flags, _network_channel_loopback_server_bit, false);
		SET_BIT(m_channel_flags, _network_channel_loopback_client_bit, false);
	}

	m_channel_identifier = m_link->generate_channel_identifier();
	m_remote_channel_identifier = NONE;

	if (m_link->add_channel(m_channel_index, m_channel_identifier, &m_remote_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:channel: '%s' opening connection (local %d, %s) to '%s'",
			get_name(),
			m_channel_identifier,
			m_send_connect_packets ? "active" : "passive",
			transport_address_get_string(remote_address)));

		if (m_send_connect_packets)
		{
			m_first_connect_packet_timestamp = network_time_get();
			m_next_connect_packet_timestamp = network_time_get();
			m_sent_connect_packet_count = 0;
			check_to_send_connect_packet();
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

		m_opened_timestamp = network_time_get();

		m_packets_sent.initialize(m_configuration->packet_statistics_interval);
		m_packets_sent_sequenced.initialize(m_configuration->packet_statistics_interval);
		m_packets_sent_delivered.initialize(m_configuration->packet_statistics_interval);
		m_packets_sent_lost.initialize(m_configuration->packet_statistics_interval);
		m_packets_sent_voice.initialize(m_configuration->packet_statistics_interval);
		m_packets_received.initialize(m_configuration->packet_statistics_interval);
		m_packets_received_sequenced.initialize(m_configuration->packet_statistics_interval);
	}
	else
	{
		close(_network_channel_reason_link_refused_listening);
	}
}

void c_network_channel::open_loopback(
	bool client)
{
	match_assert(THIS_FILE, 281, allocated());
	match_assert(THIS_FILE, 282, closed());

	if (client)
	{
		SET_BIT(m_channel_flags, _network_channel_loopback_server_bit, false);
		SET_BIT(m_channel_flags, _network_channel_loopback_client_bit, true);

		transport_address loopback_address;
		transport_get_loopback_address(&loopback_address, k_network_port_loopback_server);
		open(&loopback_address, &m_session_id, false);
	}
	else
	{
		SET_BIT(m_channel_flags, _network_channel_loopback_server_bit, true);
		SET_BIT(m_channel_flags, _network_channel_loopback_client_bit, false);

		transport_address loopback_address;
		transport_get_loopback_address(&loopback_address, k_network_port_loopback_client);
		open(&loopback_address, &m_session_id, false);
	}
}

void c_network_channel::establish(
	unsigned long remote_channel_identifier)
{
	bool first_establishment = false;

	match_assert(THIS_FILE, 326, allocated());
	match_assert(THIS_FILE, 327, !closed());

	if (m_channel_state == _network_channel_state_connecting)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:channel:establish: local channel %d (%s) received initial establishment from '%s'/%d",
			m_channel_identifier,
			get_state_string(m_channel_state),
			transport_address_get_string(&m_remote_address),
			m_remote_channel_identifier));

		m_channel_state = _network_channel_state_established;
		m_established_timestamp = network_time_get();
		first_establishment = true;

		match_assert(THIS_FILE, 340, m_remote_channel_identifier==NONE);
		m_remote_channel_identifier = remote_channel_identifier;

		reset_activity_times();

		if (TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit))
		{
		}
		else
		{
			m_channel_state = _network_channel_state_connected;
		}
	}
	else
	{
		match_assert(THIS_FILE, 362, m_channel_state==_network_channel_state_established || m_channel_state==_network_channel_state_connected);
		match_assert(THIS_FILE, 363, m_remote_channel_identifier==remote_channel_identifier);

		NETWORK_EVENT(_network_event_level_message, (
			"networking:channel:establish: local channel %d (%s) received repeat establishment from '%s'/%d",
			m_channel_identifier,
			get_state_string(m_channel_state),
			transport_address_get_string(&m_remote_address),
			m_remote_channel_identifier));
	}

	send_connection_established(first_establishment);
}

void c_network_channel::idle()
{
	match_assert(THIS_FILE, 378, allocated());

	if (m_channel_state == _network_channel_state_connecting && m_send_connect_packets)
	{
		check_to_send_connect_packet();
	}

	if (m_channel_state == _network_channel_state_established)
	{
		check_establishment_timeout();
	}

	if (established())
	{
		s_client_iterator iterator;
		iterator_begin(&iterator, FLAG(_network_channel_client_can_lose_connection_bit));
		while (iterator_next(&iterator))
		{
			long closure_reason = _network_channel_reason_none;
			if (iterator.client->connection_lost(&closure_reason))
			{
				close(closure_reason);
				break;
			}
		}
	}

	if (established())
	{
		bool clients_have_reliable_data;
		bool clients_have_immediate_data;
		bool clients_have_delay_safe_data;
		clients_have_immediate_data = false;
		clients_have_delay_safe_data = false;
		clients_have_reliable_data = false;

		bool force_fill_packet;
		unsigned long required_client_flags;
		if (m_simulation_interface != NULL && m_simulation_interface->data_expected())
		{
			required_client_flags = 0;
		}
		else
		{
			required_client_flags = FLAG(_network_channel_client_base_client_bit);
		}

		s_client_iterator iterator;
		iterator_begin(&iterator, required_client_flags);
		while (iterator_next(&iterator))
		{
			bool client_requires_acknowledgement = false;
			if (iterator.client->has_data_to_transmit(&client_requires_acknowledgement))
			{
				if (TEST_BIT(iterator.client_flags, _network_channel_client_data_may_be_delayed_safely_bit))
				{
					clients_have_delay_safe_data = true;
				}
				else
				{
					clients_have_immediate_data = true;
				}

				if (client_requires_acknowledgement)
				{
					clients_have_reliable_data = true;
				}
			}
		}

		if (!TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit) && clients_have_reliable_data)
		{
			NETWORK_EVENT(_network_event_level_critical, ("networking:channel: '%s' clients wish to send data requiring acknowledgement but channel does not allow acknowledgement of data", get_name()));
			clients_have_reliable_data = false;
		}

		bool sequenced_packet;
		bool should_send_packet;
		long game_data_size;
		long voice_data_size;
		byte voice_data[k_network_link_maximum_voice_data_size];

		if (m_observer_interface != NULL)
		{
			should_send_packet = m_observer_interface->channel_should_send_packet(
				m_channel_index,
				clients_have_immediate_data,
				clients_have_delay_safe_data,
				clients_have_reliable_data,
				&sequenced_packet,
				&force_fill_packet,
				&game_data_size,
				&voice_data_size,
				sizeof(voice_data),
				voice_data);
		}
		else
		{
			should_send_packet = clients_have_immediate_data || clients_have_delay_safe_data;
			sequenced_packet = clients_have_reliable_data;
			force_fill_packet = false;
			game_data_size = k_network_link_maximum_game_data_size;
			voice_data_size = 0;
		}

		if (should_send_packet)
		{
			long sent_bytes_on_wire;
			long sent_game_data_bytes;
			long sent_voice_data_bytes;
			byte encrypted_packet_buffer[k_network_link_maximum_game_data_size];
			byte cleartext_packet_buffer[k_network_link_maximum_cleartext_game_data_size];
			c_bitstream encrypted_packet(encrypted_packet_buffer, sizeof(encrypted_packet_buffer));
			c_bitstream cleartext_packet(cleartext_packet_buffer, sizeof(cleartext_packet_buffer));

			match_assert(THIS_FILE, 503, game_data_size>0 && game_data_size<=k_network_link_maximum_game_data_size);
			match_assert(THIS_FILE, 504, voice_data_size>=0 && voice_data_size<=k_network_link_maximum_voice_data_size);

			encrypted_packet.set_data(encrypted_packet_buffer, game_data_size);
			cleartext_packet.set_data(cleartext_packet_buffer, game_data_size);
			send_packet(
				&encrypted_packet,
				&cleartext_packet,
				sequenced_packet,
				force_fill_packet,
				voice_data_size,
				voice_data_size > 0 ? voice_data : NULL,
				&sent_bytes_on_wire,
				&sent_game_data_bytes,
				&sent_voice_data_bytes);

			update_activity(_network_channel_activity_send);
			if (sequenced_packet)
			{
				update_activity(_network_channel_activity_send_sequenced);
			}
			if (voice_data_size > 0)
			{
				update_activity(_network_channel_activity_send_voice);
			}

			if (sent_bytes_on_wire > 0)
			{
				m_packets_sent.add_event(sent_bytes_on_wire);
				if (sequenced_packet)
				{
					m_packets_sent_sequenced.add_event(sent_game_data_bytes);
				}
				if (voice_data_size > 0)
				{
					m_packets_sent_voice.add_event(sent_voice_data_bytes);
				}
			}
		}
	}

	if (established())
	{
		update_packet_delivery();
	}
}

void c_network_channel::close(
	long closure_reason)
{
	match_assert(THIS_FILE, 553, closure_reason>_network_channel_reason_none && closure_reason<k_network_channel_reason_count);
	match_assert(THIS_FILE, 554, allocated());
	match_assert(THIS_FILE, 555, !closed());

	NETWORK_EVENT(_network_event_level_message, (
		"networking:channel: '%s' closing for reason %d/%s (local %d) to '%s'/%d: time %.3fs totals: tx[seq] %I64d/%I64db[%I64d/%I64db] rx[seq] %I64d/%I64db[%I64d/%I64db] del/lost %I64d/%I64db vox %I64d/%I64db recent[%.0fs] rtt %d tx[seq] %.1f/%.1fkb[%.1f/%.1fkb] rx[seq] %.1f/%.1fkb[%.1f/%.1fkb])",
		get_name(),
		closure_reason,
		get_closure_reason_string(closure_reason),
		m_channel_identifier,
		transport_address_get_string(&m_remote_address),
		m_remote_channel_identifier,
		(real)network_time_since(m_opened_timestamp) / 1000.0f,
		m_packets_sent.total_events(),
		m_packets_sent.total_values(),
		m_packets_sent_sequenced.total_events(),
		m_packets_sent_sequenced.total_values(),
		m_packets_received.total_events(),
		m_packets_received.total_values(),
		m_packets_received_sequenced.total_events(),
		m_packets_received_sequenced.total_values(),
		m_packets_sent_delivered.total_events(),
		m_packets_sent_lost.total_events(),
		m_packets_sent_voice.total_events(),
		m_packets_sent_voice.total_values(),
		(real)m_configuration->packet_statistics_interval / 1000.0f,
		get_connection_latency_average(),
		m_packets_sent.average_events_per_second(),
		(m_packets_sent.average_values_per_second() * 8.0f) / 1024.0f,
		m_packets_sent_sequenced.average_events_per_second(),
		(m_packets_sent_sequenced.average_values_per_second() * 8.0f) / 1024.0f,
		m_packets_received.average_events_per_second(),
		(m_packets_received.average_values_per_second() * 8.0f) / 1024.0f,
		m_packets_received_sequenced.average_events_per_second(),
		(m_packets_received_sequenced.average_values_per_second() * 8.0f) / 1024.0f));

	if (m_observer_interface != NULL)
	{
		m_observer_interface->output_channel_state(m_channel_index);
	}

	if (TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit))
	{
		c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
		if (message_queue->has_outgoing_messages())
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:channel: '%s' closing with outgoing messages, summary follows", get_name()));

			message_queue->generate_outgoing_message_summary();
		}
	}

	if (connected())
	{
		switch (closure_reason)
		{
		case _network_channel_reason_connect_reinitiated:
			break;
		default:
			{
				s_network_message_connect_closed message;
				message.channel_identifier = get_identifier();
				message.remote_channel_identifier = get_remote_identifier();
				message.closure_reason = (e_network_channel_closure_reason)closure_reason;

				m_gateway->send_message_directed(&m_remote_address, _network_message_connect_closed, sizeof(message), &message);
			}
			break;
		}
	}

	if (m_simulation_interface != NULL)
	{
		m_simulation_interface->notify_closed();
	}
	match_assert(THIS_FILE, 630, m_simulation_interface==NULL);

	m_link->remove_channel(m_channel_index);

	m_channel_state = _network_channel_state_closed;
	m_channel_closure_reason = closure_reason;
	m_channel_closure_address = m_remote_address;
	m_channel_identifier = NONE;
	m_remote_channel_identifier = NONE;
}

void c_network_channel::deallocate()
{
	if (!closed())
	{
		close(_network_channel_reason_channel_deleted);
	}

	match_assert(THIS_FILE, 653, m_simulation_interface==NULL);
	m_observer_interface = NULL;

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

void c_network_channel::attach_simulation(
	c_network_channel_simulation_interface *simulation_interface)
{
	match_assert(THIS_FILE, 679, simulation_interface);
	match_assert(THIS_FILE, 680, m_simulation_interface==NULL);
	match_assert(THIS_FILE, 681, !closed());
	m_simulation_interface = simulation_interface;
}

void c_network_channel::detach_simulation(
	c_network_channel_simulation_interface *simulation_interface)
{
	match_assert(THIS_FILE, 692, simulation_interface);
	match_assert(THIS_FILE, 693, m_simulation_interface==simulation_interface);
	match_assert(THIS_FILE, 694, !closed());
	m_simulation_interface = NULL;
}

void c_network_channel::attach_observer(
	c_network_channel_observer_interface *observer)
{
	match_assert(THIS_FILE, 705, observer);
	match_assert(THIS_FILE, 706, m_observer_interface==NULL);
	m_observer_interface = observer;
}

void c_network_channel::detach_observer(
	c_network_channel_observer_interface *observer)
{
	match_assert(THIS_FILE, 717, observer);
	match_assert(THIS_FILE, 718, m_observer_interface==observer);

	NETWORK_EVENT(_network_event_level_warning, ("networking:channel: '%s' being orphaned by observer", get_name()));

	m_observer_interface = NULL;
}

bool c_network_channel::receive_packet(
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion,
	long packet_size_on_wire,
	bool consistency_check_only)
{
	long read_result = _network_read_result_ok;
	c_network_channel_client const *problem_client = NULL;
	long packet_sequence_number = NONE;
	bool packet_received = false;
	unsigned long required_client_flags;

	match_assert(THIS_FILE, 741, encrypted_packet_portion);

	if (!consistency_check_only)
	{
		encrypted_packet_portion->begin_reading();
		if (cleartext_packet_portion != NULL)
		{
			cleartext_packet_portion->begin_reading();
		}
	}

	if (m_simulation_interface != NULL && m_simulation_interface->data_expected())
	{
		required_client_flags = 0;
		m_simulation_gatekeeper.set_read_simulation_data_expected(true);
	}
	else
	{
		required_client_flags = FLAG(_network_channel_client_base_client_bit);
		m_simulation_gatekeeper.set_read_simulation_data_expected(false);
	}

	encrypted_packet_portion->push_structure("channel", NONE, 0);

	{
		s_client_iterator iterator;
		iterator_begin(&iterator, required_client_flags);
		while (iterator_next(&iterator))
		{
			read_result = iterator.client->read_from_packet(&packet_sequence_number, encrypted_packet_portion, cleartext_packet_portion);
			if (read_result != _network_read_result_ok)
			{
				problem_client = iterator.client;
				break;
			}
		}
	}

	if (read_result == _network_read_result_ok)
	{
		bool filler_exists = encrypted_packet_portion->read_bool("filler-exists");
		if (filler_exists)
		{
			long filler_size_bits = (long)encrypted_packet_portion->read_integer("filler-size-bits", k_network_channel_filler_size_bits);
			if (filler_size_bits > 0 && filler_size_bits <= k_network_channel_filler_size_maximum_bytes * CHAR_BITS)
			{
				byte filler[k_network_channel_filler_size_maximum_bytes];
				encrypted_packet_portion->read_raw_data("filler", filler, filler_size_bits);
				if (!encrypted_packet_portion->error_occurred())
				{
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("networking:channel: '%s' error reading trailing filler (%d bits)", get_name(), filler_size_bits));
					read_result = _network_read_result_corrupt;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("networking:channel: '%s' filler size %d out of range (0, %d]", get_name(), filler_size_bits, k_network_channel_filler_size_maximum_bytes * CHAR_BITS));
				read_result = _network_read_result_corrupt;
			}
		}
	}

	if (read_result == _network_read_result_ok)
	{
		encrypted_packet_portion->pop_structure("channel", NONE);
	}

	if (encrypted_packet_portion->error_occurred() || (cleartext_packet_portion != NULL && cleartext_packet_portion->error_occurred()))
	{
		read_result = _network_read_result_corrupt;
	}

	switch (read_result)
	{
	case _network_read_result_corrupt:
		if (consistency_check_only)
		{
			NETWORK_EVENT(_network_event_level_critical, (
				"networking:channel: '%s' %s consistency-check failed to decode an outgoing packet!",
				get_name(),
				problem_client != NULL ? problem_client->get_client_name() : "bitstream"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:channel: '%s' %s failed to parse an incoming channel packet",
				get_name(),
				problem_client != NULL ? problem_client->get_client_name() : "bitstream"));
		}
		break;

	case _network_read_result_discard:
		match_assert(THIS_FILE, 850, problem_client!=NULL);
		if (consistency_check_only)
		{
			NETWORK_EVENT(_network_event_level_critical, (
				"networking:channel: '%s' %s consistency-check told us to discard an outgoing packet!",
				get_name(),
				problem_client->get_client_name()));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:channel: '%s' %s discarding an incoming channel packet",
				get_name(),
				problem_client->get_client_name()));
		}
		break;

	case _network_read_result_premature_stop:
		if (consistency_check_only)
		{
			NETWORK_EVENT(_network_event_level_critical, (
				"networking:channel:receive_packet: '%s' consistency check prematurely aborted checking a packet!",
				get_name()));
		}
		if (problem_client == &m_simulation_gatekeeper)
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:channel: '%s' gatekeeper (%s) prematurely stopped reading an incoming channel packet",
				get_name(),
				m_simulation_interface == NULL
					? "non-sim"
					: (m_simulation_interface->data_expected()
						? "sim-data"
						: (m_simulation_interface->established() ? "sim-nodata-est" : "sim-nodata-unest"))));
		}
		else
		{
			match_assert(THIS_FILE, 883, problem_client!=NULL);
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:channel: '%s' %s prematurely stopped reading an incoming channel packet",
				get_name(),
				problem_client->get_client_name()));
		}
		encrypted_packet_portion->discard_remaining_data();
		if (cleartext_packet_portion != NULL)
		{
			cleartext_packet_portion->discard_remaining_data();
		}

	case _network_read_result_ok:
		encrypted_packet_portion->finish_reading();
		if (cleartext_packet_portion != NULL)
		{
			cleartext_packet_portion->finish_reading();
		}
		packet_received = true;

		if (!consistency_check_only)
		{
			update_activity(_network_channel_activity_receive);
			update_packet_delivery();

			if (TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
			{
				c_network_connection *connection = network_connection_get(m_connection_index);
				connection->notify_packet_received(packet_sequence_number);
			}

			if (TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit))
			{
				c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
				long message_type;
				long message_size;
				byte message_storage[k_network_message_maximum_size];
				while (message_queue->retrieve_message(&message_type, &message_size, sizeof(message_storage), message_storage))
				{
					m_message_handler->handle_channel_message(m_channel_index, message_type, message_size, message_storage);
				}
			}
		}
		break;

	default:
		match_unreachable(THIS_FILE, 939);
		break;
	}

	if (!consistency_check_only)
	{
		m_packets_received.add_event(packet_size_on_wire);
		if (packet_sequence_number != NONE)
		{
			long encrypted_size_bytes = 0;
			long cleartext_size_bytes = 0;
			encrypted_packet_portion->get_data(&encrypted_size_bytes);
			if (cleartext_packet_portion != NULL)
			{
				cleartext_packet_portion->get_data(&cleartext_size_bytes);
			}
			m_packets_received_sequenced.add_event(encrypted_size_bytes + cleartext_size_bytes);
		}
	}

	if (m_observer_interface != NULL && !consistency_check_only)
	{
		m_observer_interface->notify_channel_packet_received(m_channel_index, packet_size_on_wire);
	}

	return packet_received;
}

void c_network_channel::send_packet(
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion,
	bool sequenced_packet,
	bool force_fill_packet,
	long voice_data_size,
	void *voice_data,
	long *out_bytes_on_wire,
	long *out_bytes_game_data,
	long *out_bytes_voice_data)
{
	long packet_sequence_number = NONE;
	bool send_packet = true;
	bool clients_desired_more_data = false;
	long bytes_transmitted_on_wire = 0;
	long bytes_transmitted_game = 0;
	long bytes_transmitted_voice = 0;
	long bits_utilised_game = 0;

	match_assert(THIS_FILE, 991, encrypted_packet_portion);
	match_assert(THIS_FILE, 992, cleartext_packet_portion);
	match_assert(THIS_FILE, 993, !sequenced_packet || TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit));

	if (sequenced_packet)
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		packet_sequence_number = connection->generate_sequence_number(network_time_get());
		send_packet = packet_sequence_number != NONE;
	}

	if (send_packet)
	{
		long space_required_bits_total = 0;

		encrypted_packet_portion->begin_writing(8, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		encrypted_packet_portion->push_structure("channel", NONE, 0);
		cleartext_packet_portion->begin_writing(8, 0, false);
		match_assert(THIS_FILE, 1016, cleartext_packet_portion->get_space_used_in_bits()==0);

		long total_bits_available = encrypted_packet_portion->get_space_left_in_bits();

		unsigned long required_client_flags;
		if (m_simulation_interface != NULL && m_simulation_interface->data_expected())
		{
			required_client_flags = 0;
			m_simulation_gatekeeper.set_write_simulation_data_available(true);
		}
		else
		{
			required_client_flags = FLAG(_network_channel_client_base_client_bit);
			m_simulation_gatekeeper.set_write_simulation_data_available(false);
		}

		s_client_iterator iterator;
		iterator_begin(&iterator, required_client_flags);

		long space_required_bits_per_client[k_network_channel_maximum_clients];
		memset(space_required_bits_per_client, 0, sizeof(space_required_bits_per_client));

		while (iterator_next(&iterator))
		{
			long client_bits = iterator.client->space_required_bits(total_bits_available, total_bits_available - space_required_bits_total);

			match_assert(THIS_FILE, 1043, iterator.client_index>=0 && iterator.client_index<k_network_channel_maximum_clients);
			match_assert(THIS_FILE, 1044, space_required_bits_per_client[iterator.client_index]==0);

			space_required_bits_per_client[iterator.client_index] = client_bits;
			space_required_bits_total += client_bits;
		}

		space_required_bits_total++;
		if (space_required_bits_total > total_bits_available)
		{
			/* the name of the channel is missing */
			NETWORK_EVENT(_network_event_level_error, (
				"networking:channel: [%s] send_packet: packet is too small [%d bits] to contain minimum client size [%d bits]!",
				total_bits_available,
				space_required_bits_total));
			send_packet = false;
		}

		if (send_packet)
		{
			iterator_begin(&iterator, required_client_flags);
			while (iterator_next(&iterator))
			{
				long initial_space_remaining = encrypted_packet_portion->get_space_left_in_bits();
				match_assert(THIS_FILE, 1073, iterator.client_index>=0 && iterator.client_index<k_network_channel_maximum_clients);

				long client_reserved_bits = space_required_bits_per_client[iterator.client_index];
				match_assert(THIS_FILE, 1077, initial_space_remaining >= client_reserved_bits);

				space_required_bits_total -= client_reserved_bits;
				match_assert(THIS_FILE, 1081, space_required_bits_total>=0);

				if (iterator.client->write_to_packet(
					packet_sequence_number,
					encrypted_packet_portion,
					cleartext_packet_portion,
					client_reserved_bits,
					space_required_bits_total))
				{
					clients_desired_more_data = true;
				}

				if (encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits() < space_required_bits_total)
				{
					unsigned long bits_written = initial_space_remaining - (encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits());
					NETWORK_EVENT(_network_event_level_critical, (
						"networking:channel:send_packet: client '%s' overflowed by writing %d bits (min-request %d, left %d < %d)",
						iterator.client->get_client_name(),
						bits_written,
						client_reserved_bits,
						encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits(),
						space_required_bits_total));
					send_packet = false;
					break;
				}
			}
		}

		if (send_packet)
		{
			bits_utilised_game = encrypted_packet_portion->get_space_used_in_bits() + cleartext_packet_portion->get_space_used_in_bits();

			match_assert(THIS_FILE, 1115, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits()>=1);

			long filler_size_bits;
			if (force_fill_packet && encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits() > 1 + k_network_channel_filler_size_bits)
			{
				filler_size_bits = encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits() - (1 + k_network_channel_filler_size_bits);
				long filler_size_bytes = (filler_size_bits + CHAR_BITS - 1) / CHAR_BITS;

				match_assert(THIS_FILE, 1125, filler_size_bits>0);
				match_assert(THIS_FILE, 1126, filler_size_bytes>0 && filler_size_bytes<=k_network_channel_filler_size_maximum_bytes);

				encrypted_packet_portion->write_bool("filler-exists", true);
				encrypted_packet_portion->write_integer("filler-size-bits", (unsigned long)filler_size_bits, k_network_channel_filler_size_bits);

				byte filler[k_network_channel_filler_size_maximum_bytes];
				memset(filler, 0, filler_size_bytes);
				encrypted_packet_portion->write_raw_data("filler", filler, filler_size_bits);

				match_assert(THIS_FILE, 1134, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits()==0);
			}
			else
			{
				encrypted_packet_portion->write_bool("filler-exists", false);
			}

			match_assert(THIS_FILE, 1141, !encrypted_packet_portion->overflowed());
		}
	}

	if (send_packet)
	{
		encrypted_packet_portion->pop_structure("channel", NONE);
		encrypted_packet_portion->finish_writing(NULL);
		cleartext_packet_portion->finish_writing(NULL);

		if (encrypted_packet_portion->begin_consistency_check() && cleartext_packet_portion->begin_consistency_check())
		{
			receive_packet(encrypted_packet_portion, cleartext_packet_portion, 0, true);
		}

		m_link->send_channel(encrypted_packet_portion, cleartext_packet_portion, voice_data_size, (byte const *)voice_data, m_channel_index, &bytes_transmitted_on_wire);

		if (bytes_transmitted_on_wire > 0)
		{
			long encrypted_size_bytes = 0;
			long cleartext_size_bytes = 0;
			encrypted_packet_portion->get_data(&encrypted_size_bytes);
			cleartext_packet_portion->get_data(&cleartext_size_bytes);
			bytes_transmitted_game = encrypted_size_bytes + cleartext_size_bytes;
			bytes_transmitted_voice = voice_data_size;
		}

		if ((network_globals.print_packets) && (g_network_status_filter_name[0] == '\0' || csstristr(get_name(), g_network_status_filter_name) != NULL))
		{
			encrypted_packet_portion->dump_structure();
			cleartext_packet_portion->dump_structure();
		}

		if (packet_sequence_number != NONE)
		{
			c_network_connection *connection = network_connection_get(m_connection_index);
			connection->notify_packet_sent(packet_sequence_number, bytes_transmitted_on_wire);
		}

		if (m_observer_interface != NULL)
		{
			m_observer_interface->notify_channel_packet_sent(m_channel_index, bytes_transmitted_on_wire, clients_desired_more_data);
		}
	}

	if (out_bytes_on_wire != NULL)
	{
		*out_bytes_on_wire = bytes_transmitted_on_wire;
	}
	if (out_bytes_game_data != NULL)
	{
		*out_bytes_game_data = bytes_transmitted_game;
	}
	if (out_bytes_voice_data != NULL)
	{
		*out_bytes_voice_data = bytes_transmitted_voice;
	}
}

void c_network_channel::generate_outgoing_message_summary()
{
	match_assert(THIS_FILE, 1208, has_reliable_messaging());

	c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
	message_queue->generate_outgoing_message_summary();
}

void c_network_channel::send_message(
	long message_type,
	long message_size,
	void const *message_payload)
{
	match_assert(THIS_FILE, 1226, has_reliable_messaging());

	c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
	message_queue->send_message(message_type, message_size, message_payload);
}

void c_network_channel::notify_destination_unreachable()
{
	if (!closed())
	{
		NETWORK_EVENT(_network_event_level_status, ("networking:channel: '%s' destination unreachable", get_name()));

		close(_network_channel_reason_destination_unreachable);
	}
}

void c_network_channel::reset_activity_times()
{
	for (long activity_type = 0; activity_type < k_network_channel_activity_count; activity_type++)
	{
		update_activity(activity_type);
	}
}

void c_network_channel::update_activity(
	long activity_type)
{
	match_assert(THIS_FILE, 1268, activity_type>=0 && activity_type<k_network_channel_activity_count);

	m_activity_timers[activity_type].timestamp = network_time_get();
	m_activity_timers[activity_type].absolute_timestamp = network_absolute_time_get();
}

unsigned long c_network_channel::last_activity_time(
	long activity_type,
	__int64 *absolute_timestamp) const
{
	unsigned long timestamp = 0;
	__int64 last_absolute_timestamp = 0;

	match_assert(THIS_FILE, 1283, activity_type>=0 && activity_type<k_network_channel_activity_count);

	if (!closed())
	{
		timestamp = m_activity_timers[activity_type].timestamp;
		last_absolute_timestamp = m_activity_timers[activity_type].absolute_timestamp;
	}

	if (absolute_timestamp != NULL)
	{
		*absolute_timestamp = last_absolute_timestamp;
	}

	return timestamp;
}

void c_network_channel::get_channel_stats(
	long *packets_sent,
	long *packets_received) const
{
	match_assert(THIS_FILE, 1299, packets_sent);
	match_assert(THIS_FILE, 1300, packets_received);

	*packets_sent = 0;
	*packets_received = 0;

	if (!closed())
	{
		*packets_sent = (long)m_packets_sent.total_events();
		*packets_received = (long)m_packets_received.total_events();
	}
}

void c_network_channel::update_packet_delivery()
{
	match_assert(THIS_FILE, 1322, !closed());

	if (TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		connection->update_packet_events();

		long packet_event;
		long sequence_number;
		long packet_size_bytes;
		long round_trip_msec;
		while ((packet_event = connection->get_packet_event(&sequence_number, &packet_size_bytes, &round_trip_msec)) != _network_packet_event_none)
		{
			match_assert(THIS_FILE, 1338, sequence_number!=NONE);
			match_assert(THIS_FILE, 1339, round_trip_msec>=0);

			if (packet_event == _network_packet_event_acknowledged || packet_event == _network_packet_event_retired_acknowledged)
			{
				update_activity(_network_channel_activity_receive_acknowledgement);

				if (m_channel_state == _network_channel_state_established)
				{
					complete_establishment();
				}

				if (m_observer_interface != NULL)
				{
					m_observer_interface->notify_channel_packet_acknowledged(m_channel_index, packet_size_bytes, round_trip_msec);
				}
			}

			if (packet_event == _network_packet_event_acknowledged)
			{
				s_client_iterator iterator;
				iterator_begin(&iterator, FLAG(_network_channel_client_wants_acknowledgement_events_bit));
				while (iterator_next(&iterator))
				{
					iterator.client->notify_packet_acknowledged(sequence_number);
				}
			}

			if (packet_event == _network_packet_event_retired_acknowledged || packet_event == _network_packet_event_retired || packet_event == _network_packet_event_lost)
			{
				bool delivered = packet_event != _network_packet_event_lost;

				s_client_iterator iterator;
				iterator_begin(&iterator, FLAG(_network_channel_client_wants_retired_events_bit));
				while (iterator_next(&iterator))
				{
					iterator.client->notify_packet_retired(sequence_number, delivered);
				}

				if (m_observer_interface != NULL)
				{
					bool latency_warning = false;
					if (!delivered)
					{
						latency_warning = true;
					}
					else if (round_trip_msec >= connection->get_latency_warning_threshold())
					{
						latency_warning = true;
					}

					m_observer_interface->notify_channel_packet_delivered(m_channel_index, delivered, latency_warning);
				}

				if (delivered)
				{
					m_packets_sent_delivered.add_event(1);
				}
				else
				{
					m_packets_sent_lost.add_event(1);
				}
			}
		}
	}
}

long c_network_channel::get_connection_latency_average() const
{
	long latency_average = 0;
	if (connected() && TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		latency_average = connection->get_latency_average();
	}
	return latency_average;
}

long c_network_channel::get_connection_latency_deviation() const
{
	long latency_deviation = 0;
	if (connected() && TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		latency_deviation = connection->get_latency_deviation();
	}
	return latency_deviation;
}

long c_network_channel::get_connection_window_size_bytes() const
{
	long window_size_bytes = 0;
	if (connected() && TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		window_size_bytes = connection->get_window_size_bytes();
	}
	return window_size_bytes;
}

long c_network_channel::get_connection_window_size_packets() const
{
	long window_size_packets = 0;
	if (connected() && TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		window_size_packets = connection->get_window_size_packets();
	}
	return window_size_packets;
}

long c_network_channel::get_connection_safe_sequence_range() const
{
	long safe_sequence_range = 0;
	if (connected() && TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		safe_sequence_range = connection->get_safe_sequence_range();
	}
	return safe_sequence_range;
}

long c_network_channel::get_connection_safe_sequence_range_remaining() const
{
	long safe_sequence_range_remaining = 0;
	if (connected() && TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		safe_sequence_range_remaining = connection->get_safe_sequence_range_remaining();
	}
	return safe_sequence_range_remaining;
}

long c_network_channel::get_message_space_available() const
{
	long space_available = 0;
	if (connected() && TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit))
	{
		c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
		space_available = message_queue->get_space_available();
	}
	return space_available;
}

long c_network_channel::get_message_space_maximum_size_bytes() const
{
	return k_network_message_space_maximum_size_bytes;
}

char const *c_network_channel::get_state_string(
	long state)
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
	case _network_channel_state_established:
		state_string = "established";
		break;
	case _network_channel_state_connected:
		state_string = "connected";
		break;
	}
	return state_string;
}

char const *c_network_channel::get_closure_reason_string(
	long closure_reason)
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
	case _network_channel_reason_connect_reinitiated:
		reason_string = "connect-reinitiate";
		break;
	case _network_channel_reason_establish_timeout:
		reason_string = "establish-timeout";
		break;
	case _network_channel_reason_address_change:
		reason_string = "address-change";
		break;
	case _network_channel_reason_destination_unreachable:
		reason_string = "destination-unreachable";
		break;
	case _network_channel_reason_remote_closure:
		reason_string = "remote-closure";
		break;
	case _network_channel_reason_connection_overflowed:
		reason_string = "connection-overflow";
		break;
	case _network_channel_reason_message_queue_overflowed:
		reason_string = "message-overflow";
		break;
	case _network_channel_reason_observer_security_lost:
		reason_string = "security-lost";
		break;
	case _network_channel_reason_observer_owners_released:
		reason_string = "observer-released";
		break;
	case _network_channel_reason_observer_fatal_refusal:
		reason_string = "observer-refused";
		break;
	case _network_channel_reason_observer_timeout:
		reason_string = "observer-timeout";
		break;
	case _network_channel_reason_observer_reset:
		reason_string = "observer-reset";
		break;
	}
	return reason_string;
}

char const *c_network_channel::get_name() const
{
	return m_channel_name;
}

void c_network_channel::set_remote_host_name(
	char const *remote_host_name)
{
	match_assert(THIS_FILE, 1679, remote_host_name);

	if (strcmp_debug(remote_host_name, m_channel_name) != 0)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:channel: '%s' renamed to '%s'", get_name(), remote_host_name));

		csstrnzcpy(m_channel_name, remote_host_name, sizeof(m_channel_name));
	}
}

void c_network_channel::check_to_send_connect_packet()
{
	match_assert(THIS_FILE, 1697, m_channel_state==_network_channel_state_connecting && m_send_connect_packets);

	if (network_time_since(m_first_connect_packet_timestamp) >= m_configuration->connect_request_timeout_msec)
	{
		close(_network_channel_reason_connect_request_timeout);
	}
	/* an original bug: m_sent_connect_packet_count is never counted up, so only the timeout ends the requests */
	else if (network_time_since(m_next_connect_packet_timestamp) >= 0 && m_sent_connect_packet_count < m_configuration->connect_request_count)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("networking:channel: '%s' sending connect request", get_name()));

		s_network_message_connect_request message;
		message.session_id = m_session_id;
		message.requested_channel_flags = m_channel_flags;
		message.channel_identifier = m_channel_identifier;

		m_gateway->send_message_directed(&m_remote_address, _network_message_connect_request, sizeof(message), &message);

		m_next_connect_packet_timestamp = network_time_get() + m_configuration->connect_request_interval_msec;
	}
}

void c_network_channel::send_connection_established(
	bool first_establishment)
{
	match_assert(THIS_FILE, 1730, m_channel_state==_network_channel_state_established || m_channel_state==_network_channel_state_connected);

	s_network_message_connect_establish message;
	message.channel_identifier = m_channel_identifier;
	message.remote_channel_identifier = m_remote_channel_identifier;

	if (TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit))
	{
		if (first_establishment)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:channel:establish: local channel %d (%s) sending reliable establishment to '%s'/%d",
				m_channel_identifier,
				get_state_string(m_channel_state),
				transport_address_get_string(&m_remote_address),
				m_remote_channel_identifier));

			send_message(_network_message_connect_establish, sizeof(message), &message);
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:channel:establish: local channel %d (%s) sending unreliable establishment to '%s'/%d",
			m_channel_identifier,
			get_state_string(m_channel_state),
			transport_address_get_string(&m_remote_address),
			m_remote_channel_identifier));

		m_gateway->send_message_directed(&m_remote_address, _network_message_connect_establish, sizeof(message), &message);
	}
}

void c_network_channel::check_establishment_timeout()
{
	long establishment_time = network_time_since(m_established_timestamp);

	match_assert(THIS_FILE, 1770, m_channel_state==_network_channel_state_established);

	if (establishment_time > m_configuration->establish_timeout_msec)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:channel:establish: local channel %d (%s) establishment timeout %d>%dms for '%s'/%d",
			m_channel_identifier,
			get_state_string(m_channel_state),
			establishment_time,
			m_configuration->establish_timeout_msec,
			transport_address_get_string(&m_remote_address),
			m_remote_channel_identifier));

		close(_network_channel_reason_establish_timeout);
	}
}

void c_network_channel::complete_establishment()
{
	match_assert(THIS_FILE, 1788, m_channel_state==_network_channel_state_established);

	NETWORK_EVENT(_network_event_level_message, (
		"networking:channel:establish: local channel %d (%s) establishment complete after %dms for '%s'/%d",
		m_channel_identifier,
		get_state_string(m_channel_state),
		network_time_since(m_established_timestamp),
		transport_address_get_string(&m_remote_address),
		m_remote_channel_identifier));

	m_channel_state = _network_channel_state_connected;
}

void c_network_channel::register_base_client(
	unsigned long flags,
	c_network_channel_client *client)
{
	match_assert(THIS_FILE, 1804, allocated());
	match_assert(THIS_FILE, 1805, m_client_count<k_network_channel_maximum_base_clients);
	match_assert(THIS_FILE, 1806, m_simulation_interface==NULL);

	s_network_channel_client_info *client_info = &m_clients[m_client_count];
	client_info->flags = flags;
	client_info->client = client;

	match_assert(THIS_FILE, 1814, VALID_BITS(client_info->flags, k_network_channel_client_flags_count));
	match_assert(THIS_FILE, 1815, TEST_BIT(client_info->flags, _network_channel_client_base_client_bit));
	match_assert(THIS_FILE, 1816, !TEST_BIT(client_info->flags, _network_channel_client_simulation_client_bit));

	m_client_count++;
}

void c_network_channel::iterator_begin(
	s_client_iterator *iterator,
	unsigned long client_flags) const
{
	match_assert(THIS_FILE, 1829, iterator);

	iterator->required_client_flags = client_flags;
	iterator->client_designator = NONE;
	iterator->client_index = NONE;
	iterator->client_flags = 0;
	iterator->client = NULL;
}

bool c_network_channel::iterator_next(
	s_client_iterator *iterator) const
{
	s_network_channel_client_info const *current_client = NULL;
	long client_designator = iterator->client_designator;
	long client_index = iterator->client_index;

	match_assert(THIS_FILE, 1865, iterator);

	while (true)
	{
		current_client = NULL;
		bool advanced = false;

		if (client_designator == NONE)
		{
			client_designator = 0;
			client_index = 0;
			advanced = true;
		}

		if (current_client == NULL && !TEST_BIT(client_designator, _client_designator_simulation_client_bit))
		{
			long base_client_index = client_designator & ~FLAG(_client_designator_simulation_client_bit);
			if (!advanced)
			{
				base_client_index++;
				advanced = true;
				client_designator = base_client_index & ~FLAG(_client_designator_simulation_client_bit);
				client_index = base_client_index;
			}

			if (base_client_index >= 0 && base_client_index < m_client_count)
			{
				current_client = &m_clients[base_client_index];
			}
			else
			{
				client_designator = FLAG(_client_designator_simulation_client_bit);
				client_index = m_client_count;
				advanced = true;
			}
		}

		if (current_client == NULL && TEST_BIT(client_designator, _client_designator_simulation_client_bit))
		{
			s_network_channel_client_info const *simulation_clients = NULL;
			long simulation_client_count = 0;
			long simulation_client_index = client_designator & ~FLAG(_client_designator_simulation_client_bit);

			if (!advanced)
			{
				simulation_client_index++;
				advanced = true;
				client_designator = (simulation_client_index & ~FLAG(_client_designator_simulation_client_bit)) | FLAG(_client_designator_simulation_client_bit);
				client_index = simulation_client_index + m_client_count;
			}

			if (m_simulation_interface != NULL)
			{
				simulation_client_count = m_simulation_interface->get_clients(&simulation_clients);
			}

			if (simulation_client_index >= 0 && simulation_client_index < simulation_client_count)
			{
				current_client = &simulation_clients[simulation_client_index];
			}
			else
			{
				client_designator = NONE;
				client_index = NONE;
				advanced = true;
			}
		}

		match_assert(THIS_FILE, 1932, advanced);
		match_assert(THIS_FILE, 1933, current_client!=NULL || (client_designator==NONE && client_index==NONE));

		if (client_designator == NONE)
		{
			match_assert(THIS_FILE, 1938, client_index==NONE);
			match_assert(THIS_FILE, 1939, current_client==NULL);
			break;
		}

		match_assert(THIS_FILE, 1945, current_client!=NULL);
		match_assert(THIS_FILE, 1946, client_index>=0 && client_index<k_network_channel_maximum_clients);

		if ((current_client->flags & iterator->required_client_flags) == iterator->required_client_flags)
		{
			break;
		}
	}

	iterator->client_designator = client_designator;
	iterator->client_index = client_index;

	if (iterator->client_designator == NONE)
	{
		iterator->client = NULL;
		iterator->client_flags = 0;
	}
	else
	{
		match_assert(THIS_FILE, 1970, current_client!=NULL);
		match_assert(THIS_FILE, 1971, current_client->client!=NULL);
		match_assert(THIS_FILE, 1972, (current_client->flags&iterator->required_client_flags)==iterator->required_client_flags);

		iterator->client = current_client->client;
		iterator->client_flags = current_client->flags;
	}

	return iterator->client_designator != NONE;
}

void c_network_channel_simulation_interface::initialize(
	bool simulation_is_authority,
	void *simulation_context,
	void (*closure_callback)(void *),
	long client_count,
	unsigned long const *client_flags,
	c_network_channel_client **clients)
{
	match_assert(THIS_FILE, 1992, !m_initialized);
	m_initialized = true;
	m_simulation_is_authority = simulation_is_authority;

	match_assert(THIS_FILE, 1996, simulation_context);
	match_assert(THIS_FILE, 1997, closure_callback);
	m_simulation_context = simulation_context;
	m_simulation_closure_callback = closure_callback;

	match_assert(THIS_FILE, 2001, client_count>=0 && client_count<=k_network_channel_maximum_simulation_clients);
	m_simulation_client_count = client_count;

	if (m_simulation_client_count > 0)
	{
		match_assert(THIS_FILE, 2007, client_flags);
		match_assert(THIS_FILE, 2008, clients);

		for (long client_index = 0; client_index < client_count; client_index++)
		{
			s_network_channel_client_info *client_info = &m_simulation_clients[client_index];
			client_info->flags = client_flags[client_index];
			client_info->client = clients[client_index];

			match_assert(THIS_FILE, 2018, VALID_BITS(client_info->flags, k_network_channel_client_flags_count));
			match_assert(THIS_FILE, 2019, !TEST_BIT(client_info->flags, _network_channel_client_base_client_bit));
			match_assert(THIS_FILE, 2020, TEST_BIT(client_info->flags, _network_channel_client_simulation_client_bit));
			match_assert(THIS_FILE, 2021, client_info->client!=NULL);
		}
	}

	m_established = false;
}

void c_network_channel_simulation_interface::dispose()
{
	match_assert(THIS_FILE, 2034, m_initialized);
	m_initialized = false;
}

void c_network_channel_simulation_interface::set_established(
	bool established)
{
	match_assert(THIS_FILE, 2044, m_initialized);
	m_established = established;
}

bool c_network_channel_simulation_interface::established() const
{
	match_assert(THIS_FILE, 2054, m_initialized);
	return m_established;
}

bool c_network_channel_simulation_interface::data_expected() const
{
	match_assert(THIS_FILE, 2064, m_initialized);
	return m_established;
}

bool c_network_channel_simulation_interface::is_authority() const
{
	match_assert(THIS_FILE, 2073, m_initialized);
	return m_simulation_is_authority;
}

void c_network_channel_simulation_interface::notify_closed() const
{
	match_assert(THIS_FILE, 2082, m_initialized);
	match_assert(THIS_FILE, 2083, m_simulation_context!=NULL);
	match_assert(THIS_FILE, 2084, m_simulation_closure_callback!=NULL);
	m_simulation_closure_callback(m_simulation_context);
}

long c_network_channel_simulation_interface::get_clients(
	s_network_channel_client_info const **clients)
{
	match_assert(THIS_FILE, 2095, m_initialized);
	match_assert(THIS_FILE, 2096, clients);
	*clients = m_simulation_clients;
	return m_simulation_client_count;
}

char const *c_network_channel_simulation_gatekeeper::get_client_name() const
{
	char const *name = NULL;
	name = "simulation-gatekeeper";
	return name;
}

bool c_network_channel_simulation_gatekeeper::connection_lost(
	long *channel_closure_reason) const
{
	return false;
}

bool c_network_channel_simulation_gatekeeper::has_data_to_transmit(
	bool *data_requires_acknowledgement) const
{
	return false;
}

long c_network_channel_simulation_gatekeeper::space_required_bits(
	long packet_size_bits,
	long packet_remaining_bits)
{
	return 1;
}

bool c_network_channel_simulation_gatekeeper::write_to_packet(
	long packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion,
	long reserved_space_bits,
	long must_leave_space_bits)
{
	match_assert(THIS_FILE, 2150, reserved_space_bits>=1);
	match_assert(THIS_FILE, 2151, encrypted_packet_portion);
	match_assert(THIS_FILE, 2152, encrypted_packet_portion->get_space_left_in_bits()>=1);

	encrypted_packet_portion->write_bool("simulation-data", m_write_simulation_data_available);

	match_assert(THIS_FILE, 2156, !encrypted_packet_portion->overflowed());

	return false;
}

long c_network_channel_simulation_gatekeeper::read_from_packet(
	long *packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion)
{
	long read_result = _network_read_result_ok;

	match_assert(THIS_FILE, 2172, encrypted_packet_portion);

	bool simulation_data_exists = encrypted_packet_portion->read_bool("simulation-data");
	if (simulation_data_exists != m_read_simulation_data_expected)
	{
		NETWORK_EVENT(_network_event_level_verbose, (
			"networking:channel: gatekeeper prematurely stopped reading (%s)",
			simulation_data_exists ? "can't handle simulation data" : "no simulation data exists"));
		read_result = _network_read_result_premature_stop;
	}

	return read_result;
}

void c_network_channel_simulation_gatekeeper::notify_packet_acknowledged(
	long outgoing_packet_sequence_number)
{
	match_unreachable(THIS_FILE, 2193);
}

void c_network_channel_simulation_gatekeeper::notify_packet_retired(
	long outgoing_packet_sequence_number,
	bool delivered)
{
	match_unreachable(THIS_FILE, 2201);
}
