#ifndef __REPLICATION_SCHEDULER_H__
#define __REPLICATION_SCHEDULER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_external.h"

/* ---------- constants */

enum
{
	_replication_scheduler_client_index_event_manager_view = 0,
	_replication_scheduler_client_index_entity_manager_view,
	_replication_scheduler_client_index_control_view,
	k_replication_scheduler_client_count
};

enum
{
	k_replication_scheduler_maximum_outgoing_requests = 2000,
	k_replication_scheduler_maximum_incoming_requests = 256,
	k_maximum_blocks_per_incoming_request = 8
};

/* ---------- forward declarations */

class c_bitstream;

/* ---------- types */

struct s_replication_outgoing_request
{
	long client_index;
	real priority;
	long minimum_bits_required;
	long request_type;
	long request_identifier;
};

struct s_replication_allocation_block
{
	short block_size;
	short block_type;
	void *block_data;
};

struct s_replication_incoming_request
{
	long request_type;
	long request_identifier;
	byte storage[52];
	long block_count;
	s_replication_allocation_block blocks[k_maximum_blocks_per_incoming_request];
};

class c_replication_telemetry_provider
{
public:
	virtual void const *get_telemetry_for_for_view() = 0;
	virtual void calculate_control_relevance(long control_index, void const *telemetry_data, real *relevance, long *transmission_period) = 0;
};

class c_replication_scheduler_client
{
public:
	virtual bool has_data_to_transmit() = 0;
	virtual long build_outgoing_requests(void const *telemetry_data, long maximum_number_of_requests, s_replication_outgoing_request *requests) = 0;
	virtual void write_request_description_to_string(s_replication_outgoing_request const *request, void const *telemetry_data, long buffer_length, char *buffer) = 0;
	virtual long terminator_required_bits() const = 0;
	virtual void write_to_packet(long request_identifier, long request_type, void const *telemetry_data, long packet_sequence_number, c_bitstream *packet, long must_leave_space_bits) = 0;
	virtual void write_terminator_to_packet(long packet_sequence_number, c_bitstream *packet) = 0;
	virtual long read_from_packet(long packet_sequence_number, c_bitstream *packet, long maximum_number_of_requests, s_replication_incoming_request *requests, long *out_number_of_requests) = 0;
	virtual void process_incoming_request(s_replication_incoming_request *request) = 0;
	virtual void notify_packet_acknowledged(long outgoing_packet_sequence_number) = 0;
	virtual void notify_packet_retired(long outgoing_packet_sequence_number, bool delivered) = 0;

	long m_client_index;
};

class c_replication_scheduler :
	public c_network_channel_client
{
public:
	c_replication_scheduler()
	{
		m_initialized = false;
	}

	~c_replication_scheduler()
	{
	}

	void initialize(long view_index, char const *view_description);
	void destroy();
	virtual char const *get_client_name() const
	{
		char const *client_name = NULL;
		client_name = "replication-scheduler";
		return client_name;
	}

	virtual bool connection_lost(long *channel_closure_reason) const
	{
		return false;
	}

	virtual bool has_data_to_transmit(bool *data_requires_acknowledgement) const;
	virtual long space_required_bits(long packet_size_bits, long packet_remaining_bits);
	virtual bool write_to_packet(long packet_sequence_number, c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion, long reserved_space_bits, long must_leave_space_bits);
	virtual long read_from_packet(long *packet_sequence_number, c_bitstream *encrypted_packet_portion, c_bitstream *cleartext_packet_portion);
	virtual void notify_packet_acknowledged(long outgoing_packet_sequence_number);
	virtual void notify_packet_retired(long outgoing_packet_sequence_number, bool delivered);
	void register_client(long client_index, c_replication_scheduler_client *client);
	void deregister_client(long client_index);
	void register_telemetry_provider(c_replication_telemetry_provider *telemetry_provider);
	void deregister_telemetry_provider();

private:
	bool m_initialized;
	long m_view_index;
	char m_view_description[32];
	c_replication_scheduler_client *m_clients[k_replication_scheduler_client_count];
	long m_client_terminator_bits[k_replication_scheduler_client_count];
	long m_total_terminator_bits;
	c_replication_telemetry_provider *m_telemetry_provider;
};

#endif // __REPLICATION_SCHEDULER_H__
