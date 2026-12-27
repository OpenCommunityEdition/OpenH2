#ifndef __REPLICATION_ENTITY_MANAGER_VIEW_H__
#define __REPLICATION_ENTITY_MANAGER_VIEW_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_memory.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_scheduler.h"

/* ---------- constants */

#define REPLICATION_ENTITY_MANAGER_VIEW_H "e:\\h2v\\main\\source\\networking\\replication\\replication_entity_manager_view.h"

enum e_replication_entity_status_type
{
	_replication_entity_status_type_unknown = 0,
	_replication_entity_status_type_creation,
	_replication_entity_status_type_deletion
};

enum e_replication_entity_view_state
{
	_replication_entity_view_state_none = 0,
	_replication_entity_view_state_ready,
	_replication_entity_view_state_replicating,
	_replication_entity_view_state_active,
	_replication_entity_view_state_deleting,
	k_replication_entity_view_state_count
};

enum e_replication_entity_view_data_entity_flags
{
	_replication_entity_view_data_entity_creation_sent_flag = 0,
	k_replication_entity_view_data_entity_flags_count
};

/* ---------- forward declarations */

class c_replication_entity_manager;

/* ---------- types */

struct s_replication_entity_view_data
{
	long entity_index;
	unsigned long update_mask;
	short state;
	short next_active_entity_absolute_index;
	unsigned long update_timestamp;
	short flags;
};

class c_replication_entity_status_record
{
public:
	long m_entity_index;
	e_replication_entity_status_type m_type;
	c_replication_entity_status_record *m_packet_next;

	static void *operator new(unsigned int size)
	{
		return network_heap_allocate_block(REPLICATION_ENTITY_MANAGER_VIEW_H, 80, _network_memory_block_replication_entity_status, size);
	}

	static void operator delete(void *where)
	{
		network_heap_free_block(REPLICATION_ENTITY_MANAGER_VIEW_H, 81, _network_memory_block_replication_entity_status, where);
	}

	c_replication_entity_status_record()
	{
		m_type = _replication_entity_status_type_unknown;
		m_packet_next = NULL;
	}

	~c_replication_entity_status_record()
	{
	}

	void validate() const
	{
		network_heap_verify_block(REPLICATION_ENTITY_MANAGER_VIEW_H, 86, _network_memory_block_replication_entity_status, this);
		match_assert(REPLICATION_ENTITY_MANAGER_VIEW_H, 87, m_type!=_replication_entity_status_type_unknown);
	}
};

class c_replication_entity_update_record
{
public:
	long m_entity_index;
	unsigned long m_update_mask;
	c_replication_entity_update_record *m_entity_next;
	c_replication_entity_update_record *m_packet_next;

	static void *operator new(unsigned int size)
	{
		return network_heap_allocate_block(REPLICATION_ENTITY_MANAGER_VIEW_H, 112, _network_memory_block_replication_entity_update, size);
	}

	static void operator delete(void *where)
	{
		network_heap_free_block(REPLICATION_ENTITY_MANAGER_VIEW_H, 113, _network_memory_block_replication_entity_update, where);
	}

	c_replication_entity_update_record()
	{
		m_entity_next = NULL;
		m_packet_next = NULL;
	}

	~c_replication_entity_update_record()
	{
	}
};

class c_replication_entity_packet_record
{
public:
	long m_packet_sequence_number;
	c_replication_entity_status_record *m_status_list;
	c_replication_entity_update_record *m_update_list;
	c_replication_entity_packet_record *m_packet_next;

	static void *operator new(unsigned int size)
	{
		return network_heap_allocate_block(REPLICATION_ENTITY_MANAGER_VIEW_H, 172, _network_memory_block_replication_entity_packet, size);
	}

	static void operator delete(void *where)
	{
		network_heap_free_block(REPLICATION_ENTITY_MANAGER_VIEW_H, 173, _network_memory_block_replication_entity_packet, where);
	}

	c_replication_entity_packet_record()
	{
		m_packet_sequence_number = NONE;
		m_status_list = NULL;
		m_update_list = NULL;
		m_packet_next = NULL;
	}

	~c_replication_entity_packet_record()
	{
	}

	void validate() const
	{
		network_heap_verify_block(REPLICATION_ENTITY_MANAGER_VIEW_H, 153, _network_memory_block_replication_entity_packet, this);
		match_assert(REPLICATION_ENTITY_MANAGER_VIEW_H, 154, m_packet_sequence_number!=NONE);

		c_replication_entity_status_record *status_record = m_status_list;
		while (status_record != NULL)
		{
			status_record->validate();
			status_record = status_record->m_packet_next;
		}

		/* an original bug: the loop tests and validates status_record, so the update records are never looked at */
		c_replication_entity_update_record *update_record = m_update_list;
		while (status_record != NULL)
		{
			status_record->validate();
			update_record = update_record->m_packet_next;
		}
	}
};

struct s_replication_entity_manager_view_statistics
{
	long creations_sent;
	long creations_pending;
	long updates_sent;
	long updates_pending;
	long deletions_sent;
	long deletions_pending;
};

class c_replication_entity_manager_view :
	public c_replication_scheduler_client
{
public:
	c_replication_entity_manager_view()
	{
		m_initialized = false;
	}

	~c_replication_entity_manager_view()
	{
	}

	void initialize(long view_index, c_replication_entity_manager *entity_manager);
	void reset();
	void destroy();
	void set_entity_dirty(long entity_index, unsigned long update_mask);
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
	long pending_creations_iterate(long entity_index) const;
#ifdef DEBUG
	void validate() const;
#else
	void validate() const {}
#endif
	void create_entity(long entity_index);
	void mark_entity_for_deletion(long entity_index);
	bool entity_is_active(long entity_index) const;
	bool entity_is_marked_for_deletion(long entity_index) const;
	void start_replication();
	void stop_replication();

	bool has_fatal_error() const
	{
		return m_fatal_error;
	}

	bool is_replicating() const
	{
		return m_replicating;
	}

	void get_statistics(s_replication_entity_manager_view_statistics *statistics)
	{
		*statistics = m_statistics;
	}

private:
	bool m_initialized;
	bool m_replicating;
	bool m_fatal_error;
	long m_view_index;
	unsigned long m_view_mask;
	c_replication_entity_manager *m_entity_manager;
	c_replication_entity_packet_record *m_packet_list;
	c_replication_entity_packet_record *m_outgoing_packet;
	long m_current_absolute_index_position;
	s_replication_entity_view_data m_entity_data[k_replication_entity_table_length];
	long m_first_active_entity_absolute_index;
	s_replication_entity_manager_view_statistics m_statistics;

	bool write_creation_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	bool write_deletion_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	bool write_bulk_creation_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	bool write_bulk_deletion_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	bool write_update_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	void record_entity_creation(long entity_index);
	void record_entity_deletion(long entity_index);
	void record_entity_update(long entity_index, unsigned long update_mask_written);
	bool handle_incoming_creation(long entity_index, long entity_type, s_replication_allocation_block const *block);
	s_replication_entity_view_data *get_entity(long entity_index);
	void set_state(long entity_index, long state);
};

#endif // __REPLICATION_ENTITY_MANAGER_VIEW_H__
