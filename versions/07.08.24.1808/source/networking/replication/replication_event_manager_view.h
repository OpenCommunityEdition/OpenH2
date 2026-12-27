#ifndef __REPLICATION_EVENT_MANAGER_VIEW_H__
#define __REPLICATION_EVENT_MANAGER_VIEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_memory.h"
#include "networking/replication/replication_scheduler.h"

/* ---------- constants */

#define REPLICATION_EVENT_MANAGER_VIEW_H "e:\\h2v\\main\\source\\networking\\replication\\replication_event_manager_view.h"

/* ---------- forward declarations */

class c_replication_event_manager;
class c_replication_outgoing_event;

/* ---------- types */

struct s_replication_event_manager_view_statistics
{
	long events_sent;
	long events_pending;
	long events_in_transit;
};

class c_replication_event_manager_view :
	public c_replication_scheduler_client
{
public:
	c_replication_event_manager_view()
	{
		m_initialized = false;
	}

	~c_replication_event_manager_view()
	{
	}

	void initialize(long view_index, c_replication_event_manager *event_manager);
	void reset();
	void destroy();
	void send_event(c_replication_outgoing_event *event);
#ifdef DEBUG
	void validate() const;
#else
	void validate() const {}
#endif

	bool has_fatal_error() const
	{
		return m_fatal_error;
	}

	void get_statistics(s_replication_event_manager_view_statistics *statistics)
	{
		*statistics = m_statistics;
	}

	class c_event_record
	{
	public:
		c_replication_outgoing_event *m_event;
		c_event_record *m_next;

		static void *operator new(unsigned int size)
		{
			return network_heap_allocate_block(REPLICATION_EVENT_MANAGER_VIEW_H, 62, _network_memory_block_replication_event_record, size);
		}

		static void operator delete(void *where)
		{
			network_heap_free_block(REPLICATION_EVENT_MANAGER_VIEW_H, 63, _network_memory_block_replication_event_record, where);
		}

		c_event_record()
		{
			m_event = NULL;
			m_next = NULL;
		}

		~c_event_record()
		{
		}

		void validate() const
		{
			network_heap_verify_block(REPLICATION_EVENT_MANAGER_VIEW_H, 132, _network_memory_block_replication_event_record, this);
		}
	};

	class c_packet_record
	{
	public:
		long m_packet_sequence_number;
		c_event_record *m_event_list;
		c_packet_record *m_next;

		static void *operator new(unsigned int size)
		{
			return network_heap_allocate_block(REPLICATION_EVENT_MANAGER_VIEW_H, 79, _network_memory_block_replication_event_packet, size);
		}

		static void operator delete(void *where)
		{
			network_heap_free_block(REPLICATION_EVENT_MANAGER_VIEW_H, 80, _network_memory_block_replication_event_packet, where);
		}

		c_packet_record()
		{
			m_packet_sequence_number = NONE;
			m_event_list = NULL;
			m_next = NULL;
		}

		~c_packet_record()
		{
		}

		void validate() const
		{
			network_heap_verify_block(REPLICATION_EVENT_MANAGER_VIEW_H, 140, _network_memory_block_replication_event_packet, this);
			match_assert(REPLICATION_EVENT_MANAGER_VIEW_H, 141, m_packet_sequence_number!=NONE);
			c_event_record *event_record = m_event_list;
			while (event_record != NULL)
			{
				event_record->validate();
				event_record = event_record->m_next;
			}
		}
	};

private:
	bool m_initialized;
	bool m_fatal_error;
	long m_view_index;
	c_packet_record *m_packet_list;
	long m_packet_list_length;
	c_replication_event_manager *m_event_manager;
	s_replication_event_manager_view_statistics m_statistics;

	virtual bool has_data_to_transmit();
	virtual long build_outgoing_requests(void const *telemetry_data, long maximum_number_of_requests, s_replication_outgoing_request *requests);
	virtual void write_request_description_to_string(s_replication_outgoing_request const *request, void const *telemetry_data, long buffer_length, char *buffer);
	virtual long terminator_required_bits() const;
	virtual void write_to_packet(long request_identifier, long request_type, void const *telemetry_data, long packet_sequence_number, c_bitstream *packet, long must_leave_space_bits);
	virtual void write_terminator_to_packet(long packet_sequence_number, c_bitstream *packet);
	virtual long read_from_packet(long packet_sequence_number, c_bitstream *packet, long maximum_number_of_requests, s_replication_incoming_request *requests, long *out_number_of_requests);
	virtual void process_incoming_request(s_replication_incoming_request *request);
	virtual void notify_packet_acknowledged(long outgoing_packet_sequence_number);
	virtual void notify_packet_retired(long outgoing_packet_sequence_number, bool delivered);
	void mark_packet_delivered(long outgoing_packet_sequence_number, bool delivered);
};

#endif // __REPLICATION_EVENT_MANAGER_VIEW_H__
