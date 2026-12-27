#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_scheduler.cpp"

/* ---------- prototypes */

int __cdecl compare_replication_requests(void const *a, void const *b);

/* ---------- code */

void c_replication_scheduler::initialize(long view_index, char const *view_description)
{
	match_assert(THIS_FILE, 34, !m_initialized);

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
	match_assert(THIS_FILE, 61, m_initialized);
	m_initialized = false;
}

bool c_replication_scheduler::has_data_to_transmit(bool *data_requires_acknowledgement) const
{
	bool data_to_transmit = false;

	match_assert(THIS_FILE, 74, m_initialized);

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
	match_assert(THIS_FILE, 98, m_initialized);
	match_assert(THIS_FILE, 99, m_clients[client_index]== NULL);

	m_clients[client_index] = client;
	m_client_terminator_bits[client_index] = client->terminator_required_bits();
	m_total_terminator_bits += m_client_terminator_bits[client_index];
	client->m_client_index = client_index;
}

void c_replication_scheduler::deregister_client(long client_index)
{
	match_assert(THIS_FILE, 112, m_initialized);
	match_assert(THIS_FILE, 113, m_clients[client_index]!= NULL);

	m_total_terminator_bits -= m_client_terminator_bits[client_index];
	m_clients[client_index] = NULL;
}

void c_replication_scheduler::register_telemetry_provider(c_replication_telemetry_provider *telemetry_provider)
{
	match_assert(THIS_FILE, 123, m_initialized);
	match_assert(THIS_FILE, 124, m_telemetry_provider==NULL);

	m_telemetry_provider = telemetry_provider;
}

void c_replication_scheduler::deregister_telemetry_provider()
{
	match_assert(THIS_FILE, 131, m_initialized);
	match_assert(THIS_FILE, 132, m_telemetry_provider!=NULL);

	m_telemetry_provider = NULL;
}

long c_replication_scheduler::space_required_bits(long packet_size_bits, long packet_remaining_bits)
{
	match_assert(THIS_FILE, 142, m_initialized);

	return m_total_terminator_bits;
}

int __cdecl compare_replication_requests(void const *a, void const *b)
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

void c_replication_scheduler::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
	match_assert(THIS_FILE, 486, m_initialized);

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
	match_assert(THIS_FILE, 506, m_initialized);

	for (long client_index = 0; client_index < k_replication_scheduler_client_count; client_index++)
	{
		c_replication_scheduler_client *client = m_clients[client_index];
		if (client != NULL)
		{
			client->notify_packet_retired(outgoing_packet_sequence_number, delivered);
		}
	}
}
