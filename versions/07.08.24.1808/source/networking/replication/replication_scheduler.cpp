/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_link.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/replication/replication_scheduler.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "..\\networking\\replication\\replication_scheduler.cpp"

/* ---------- prototypes */

static int __cdecl compare_replication_requests(void const *a, void const *b);

/* ---------- code */

void c_replication_scheduler::initialize(long view_index, char const *view_description)
{
	match_assert(THIS_FILE, 32, !m_initialized);

	m_view_index = view_index;
	m_total_terminator_bits = 0;
	for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
	{
		m_clients[client_index] = NULL;
		m_client_terminator_bits[client_index] = 0;
	}
	m_telemetry_provider = NULL;
	m_initialized = true;
	m_view_description[0] = '\0';
	if (view_description != NULL)
	{
		csstrnzcpy(m_view_description, view_description, sizeof(m_view_description));
	}
}

void c_replication_scheduler::destroy()
{
	match_assert(THIS_FILE, 59, m_initialized);
	m_initialized = false;
}

bool c_replication_scheduler::has_data_to_transmit(bool *data_requires_acknowledgement) const
{
	bool data_to_transmit = false;

	match_assert(THIS_FILE, 72, m_initialized);

	for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
	{
		c_replication_scheduler_client *client = m_clients[client_index];
		if (client != NULL && client->has_data_to_transmit())
		{
			data_to_transmit = true;
			*data_requires_acknowledgement = true;
		}
	}

	return data_to_transmit;
}

void c_replication_scheduler::register_client(long client_index, c_replication_scheduler_client *client)
{
	match_assert(THIS_FILE, 96, m_initialized);
	match_assert(THIS_FILE, 97, m_clients[client_index]== NULL);

	m_clients[client_index] = client;
	m_client_terminator_bits[client_index] = client->terminator_required_bits();
	m_total_terminator_bits += m_client_terminator_bits[client_index];
	client->m_client_index = client_index;
}

void c_replication_scheduler::deregister_client(long client_index)
{
	match_assert(THIS_FILE, 110, m_initialized);
	match_assert(THIS_FILE, 111, m_clients[client_index]!= NULL);

	m_total_terminator_bits -= m_client_terminator_bits[client_index];
	m_clients[client_index] = NULL;
}

void c_replication_scheduler::register_telemetry_provider(c_replication_telemetry_provider *telemetry_provider)
{
	match_assert(THIS_FILE, 121, m_initialized);
	match_assert(THIS_FILE, 122, m_telemetry_provider==NULL);

	m_telemetry_provider = telemetry_provider;
}

void c_replication_scheduler::deregister_telemetry_provider()
{
	match_assert(THIS_FILE, 129, m_initialized);
	match_assert(THIS_FILE, 130, m_telemetry_provider!=NULL);

	m_telemetry_provider = NULL;
}

long c_replication_scheduler::space_required_bits(long packet_size_bits, long packet_remaining_bits)
{
	match_assert(THIS_FILE, 140, m_initialized);

	return m_total_terminator_bits;
}

bool c_replication_scheduler::write_to_packet(
	long packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion,
	long reserved_space_bits,
	long must_leave_space_bits)
{
	long number_of_requests = 0;
	void const *telemetry_data = NULL;
	bool desired_more_data = false;
	s_replication_outgoing_request requests[k_replication_scheduler_maximum_outgoing_requests];

	match_assert(THIS_FILE, 174, m_initialized);
	match_assert(THIS_FILE, 175, encrypted_packet_portion);
	match_assert(THIS_FILE, 176, cleartext_packet_portion);
	match_assert(THIS_FILE, 177, m_telemetry_provider!=NULL);

	telemetry_data = m_telemetry_provider->get_telemetry_for_for_view();

	for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
	{
		c_replication_scheduler_client *client = m_clients[client_index];
		if (client != NULL && client->has_data_to_transmit())
		{
			number_of_requests += client->build_outgoing_requests(
				telemetry_data,
				NUMBEROF(requests) - number_of_requests,
				&requests[number_of_requests]);
		}
	}

	qsort(requests, number_of_requests, sizeof(requests[0]), compare_replication_requests);
	number_of_requests = MIN(number_of_requests, k_replication_scheduler_maximum_incoming_requests);

	{
		long usable_remaining_bits = encrypted_packet_portion->get_space_left_in_bits() - must_leave_space_bits - cleartext_packet_portion->get_space_used_in_bits();
		c_bitstream client_packets[k_replication_scheduler_client_count];
		byte packet_buffer[k_replication_scheduler_client_count * k_network_link_maximum_game_data_size];

		match_assert(THIS_FILE, 210, usable_remaining_bits >= reserved_space_bits);
		match_assert(THIS_FILE, 211, reserved_space_bits>=m_total_terminator_bits);
		usable_remaining_bits -= m_total_terminator_bits;

		for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
		{
			c_bitstream *client_packet = &client_packets[client_index];
			long offset = client_index * k_network_link_maximum_game_data_size;
			byte *buffer = &packet_buffer[offset];

			match_assert(THIS_FILE, 223, (offset+k_network_link_maximum_game_data_size)<=sizeof(packet_buffer));
			client_packet->set_data(buffer, k_network_link_maximum_game_data_size);
			client_packet->begin_writing(
				1,
				network_globals.bitstream_debug_mode,
				network_globals.enable_bitstream_structure_capture);
		}

		if (packet_sequence_number != NONE)
		{
			bool print_requests = false;
			if (network_globals.print_replication_requests &&
				(!g_network_status_filter_name[0] || csstristr(m_view_description, g_network_status_filter_name)))
			{
				print_requests = true;
			}
			if (print_requests)
			{
				error(_error_category_networking, _error_delayed, "========== REPLICATION REQUESTS ==========");
			}

			for (long request_index = 0; request_index < number_of_requests; request_index++)
			{
				long client_index = requests[request_index].client_index;
				char client_request_description[1024];

				if (print_requests)
				{
					m_clients[client_index]->write_request_description_to_string(
						&requests[request_index],
						telemetry_data,
						NUMBEROF(client_request_description),
						client_request_description);
				}

				if (requests[request_index].minimum_bits_required <= usable_remaining_bits)
				{
					c_replication_scheduler_client *client = m_clients[client_index];
					c_bitstream *client_packet = &client_packets[client_index];
					if (client != NULL)
					{
						long bits_used = client_packet->get_space_used_in_bits();
						long local_must_leave_space_bits = client_packet->get_space_left_in_bits() - usable_remaining_bits;

						match_assert(THIS_FILE, 272, local_must_leave_space_bits >= 0);

						client->write_to_packet(
							requests[request_index].request_identifier,
							requests[request_index].request_type,
							telemetry_data,
							packet_sequence_number,
							client_packet,
							local_must_leave_space_bits);

						bits_used = client_packet->get_space_used_in_bits() - bits_used;
						match_assert(THIS_FILE, 277, bits_used <= usable_remaining_bits);
						usable_remaining_bits -= bits_used;

						if (print_requests)
						{
							if (bits_used == 0)
							{
								error(
									_error_category_networking,
									_error_delayed,
									"[%6.4f]:available=%d:required=%d:FAILED:%s",
									requests[request_index].priority,
									usable_remaining_bits + bits_used,
									requests[request_index].minimum_bits_required,
									client_request_description);
							}
							else
							{
								error(
									_error_category_networking,
									_error_delayed,
									"[%6.4f]:available=%d:required=%d:sent=%d:%s",
									requests[request_index].priority,
									usable_remaining_bits + bits_used,
									requests[request_index].minimum_bits_required,
									bits_used,
									client_request_description);
							}
						}

						if (usable_remaining_bits <= 0)
						{
							break;
						}
					}
				}
				else
				{
					desired_more_data = true;
					if (print_requests)
					{
						error(
							_error_category_networking,
							_error_delayed,
							"[%6.4f]:available=%d:required=%d:SKIPPED:%s",
							requests[request_index].priority,
							usable_remaining_bits,
							requests[request_index].minimum_bits_required,
							client_request_description);
					}
				}
			}
		}

		match_assert(THIS_FILE, 329, usable_remaining_bits >= 0);

		for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
		{
			c_replication_scheduler_client *client = m_clients[client_index];
			c_bitstream *client_packet = &client_packets[client_index];
			if (client != NULL)
			{
				long bits_used = client_packet->get_space_used_in_bits();

				client->write_terminator_to_packet(packet_sequence_number, client_packet);

				bits_used = client_packet->get_space_used_in_bits() - bits_used;
				match_assert(THIS_FILE, 343, bits_used <= m_client_terminator_bits[client_index]);
			}
		}

		encrypted_packet_portion->push_structure("replication-scheduler", NONE, 0);

		for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
		{
			c_replication_scheduler_client *client = m_clients[client_index];
			c_bitstream *client_packet = &client_packets[client_index];
			if (client != NULL)
			{
				encrypted_packet_portion->push_structure("client-payload", NONE, 0);

				match_assert(THIS_FILE, 358, client_packet->get_space_used_in_bits() > 0);

				client_packet->finish_writing(NULL);
				encrypted_packet_portion->append(client_packet);

				encrypted_packet_portion->pop_structure("client-payload", NONE);
			}
		}

		encrypted_packet_portion->pop_structure("replication-scheduler", NONE);

		match_assert(THIS_FILE, 368, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits() >= must_leave_space_bits);
	}

	return desired_more_data;
}

static int __cdecl compare_replication_requests(void const *a, void const *b)
{
	s_replication_outgoing_request const *request1 = static_cast<s_replication_outgoing_request const *>(a);
	s_replication_outgoing_request const *request2 = static_cast<s_replication_outgoing_request const *>(b);
	real difference = request2->priority - request1->priority;
	int result;

	if (difference > 0.0f)
	{
		result = 1;
	}
	else if (difference < 0.0f)
	{
		result = -1;
	}
	else
	{
		result = 0;
	}

	return result;
}

long c_replication_scheduler::read_from_packet(long *packet_sequence_number, c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion)
{
	long number_of_requests = 0;
	long client_first_request[k_replication_scheduler_client_count + 1];
	s_replication_incoming_request requests[k_replication_scheduler_maximum_incoming_requests];
	long read_result = _network_read_result_ok;

	match_assert(THIS_FILE, 385, m_initialized);

	encrypted_packet_portion->push_structure("replication-scheduler", NONE, 0);

	for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
	{
		c_replication_scheduler_client *client = m_clients[client_index];
		client_first_request[client_index] = number_of_requests;
		if (client != NULL && read_result == _network_read_result_ok)
		{
			long client_number_of_requests = 0;

			encrypted_packet_portion->push_structure("client-payload", NONE, 0);
			read_result = client->read_from_packet(
				*packet_sequence_number,
				encrypted_packet_portion,
				NUMBEROF(requests) - number_of_requests,
				&requests[number_of_requests],
				&client_number_of_requests);
			if (read_result == _network_read_result_ok)
			{
				encrypted_packet_portion->pop_structure("client-payload", NONE);
			}
			number_of_requests += client_number_of_requests;
			match_assert(THIS_FILE, 406, number_of_requests<=NUMBEROF(requests));
		}
	}
	client_first_request[k_replication_scheduler_client_count] = number_of_requests;

	if (read_result == _network_read_result_ok)
	{
		encrypted_packet_portion->pop_structure("replication-scheduler", NONE);

		if (!encrypted_packet_portion->read_only_for_consistency())
		{
			for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
			{
				c_replication_scheduler_client *client = m_clients[client_index];
				long request_index = client_first_request[client_index];
				long sentinel_request_index = client_first_request[client_index + 1];

				while (request_index < sentinel_request_index)
				{
					match_assert(THIS_FILE, 426, client!=NULL);
					client->process_incoming_request(&requests[request_index]);
					request_index++;
				}
			}
		}
	}

	for (long request_index = 0; request_index < number_of_requests; request_index++)
	{
		s_replication_incoming_request *request = &requests[request_index];
		for (long block_index = 0; block_index < request->block_count; block_index++)
		{
			if (request->blocks[block_index].block_data != NULL)
			{
				network_heap_free_block(
					THIS_FILE,
					445,
					request->blocks[block_index].block_type,
					request->blocks[block_index].block_data);
				request->blocks[block_index].block_data = NULL;
			}
		}
	}

	return read_result;
}

void c_replication_scheduler::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
	match_assert(THIS_FILE, 458, m_initialized);

	for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
	{
		c_replication_scheduler_client *client = m_clients[client_index];
		if (client != NULL)
		{
			client->notify_packet_acknowledged(outgoing_packet_sequence_number);
		}
	}
}

void c_replication_scheduler::notify_packet_retired(long outgoing_packet_sequence_number, bool delivered)
{
	match_assert(THIS_FILE, 478, m_initialized);

	for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
	{
		c_replication_scheduler_client *client = m_clients[client_index];
		if (client != NULL)
		{
			client->notify_packet_retired(outgoing_packet_sequence_number, delivered);
		}
	}
}
