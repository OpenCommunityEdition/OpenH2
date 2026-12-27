#ifndef __REPLICATION_EVENT_H__
#define __REPLICATION_EVENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_memory.h"

/* ---------- constants */

#define REPLICATION_EVENT_H "e:\\h2v\\main\\source\\networking\\replication\\replication_event.h"

enum
{
	k_replication_event_maximum_type_count = 32,
	k_event_entity_reference_count = 2
};

enum e_replication_event_state
{
	_replication_event_state_initializing = 0,
	_replication_event_state_ready,
	k_replication_event_state_count
};

/* ---------- types */

class c_replication_outgoing_event
{
	friend class c_replication_event_manager;
	friend class c_replication_event_manager_view;

public:
	static void *operator new(unsigned int size)
	{
		return network_heap_allocate_block(REPLICATION_EVENT_H, 47, _network_memory_block_replication_event_header, size);
	}

	static void operator delete(void *where)
	{
		network_heap_free_block(REPLICATION_EVENT_H, 48, _network_memory_block_replication_event_header, where);
	}

	c_replication_outgoing_event()
	{
		m_state = _replication_event_state_initializing;
		m_type = NONE;
		m_cancel_timer_milliseconds = NONE;
		for (long reference = 0; reference < k_event_entity_reference_count; reference++)
		{
			m_entity_references[reference] = NONE;
		}
		m_payload_data = NULL;
		m_payload_data_size = 0;
		m_outgoing_mask = 0;
		m_pending_acknowledgement_mask = 0;
	}

	~c_replication_outgoing_event()
	{
		match_assert(REPLICATION_EVENT_H, 134, m_outgoing_mask==0);
		match_assert(REPLICATION_EVENT_H, 135, m_pending_acknowledgement_mask==0);
		if (m_payload_data != NULL)
		{
			network_heap_free_block(REPLICATION_EVENT_H, 139, _network_memory_block_replication_event_payload, m_payload_data);
		}
	}

	long get_type() const
	{
		return m_type;
	}

	void set_type(long type)
	{
		match_assert(REPLICATION_EVENT_H, 152, type>=0 && type<k_replication_event_maximum_type_count);
		m_type = type;
	}

	void set_entity_reference(long reference_index, long entity_index)
	{
		match_assert(REPLICATION_EVENT_H, 158, reference_index>=0 && reference_index<k_event_entity_reference_count);
		m_entity_references[reference_index] = entity_index;
	}

	long get_entity_reference(long reference_index) const
	{
		match_assert(REPLICATION_EVENT_H, 164, reference_index>=0 && reference_index<k_event_entity_reference_count);
		return m_entity_references[reference_index];
	}

	bool set_payload(byte *payload, long payload_size)
	{
		byte *data = (byte *)network_heap_allocate_block(REPLICATION_EVENT_H, 170, _network_memory_block_replication_event_payload, payload_size);
		bool success = false;
		if (data != NULL)
		{
			m_payload_data_size = payload_size;
			m_payload_data = data;
			csmemcpy(m_payload_data, payload, payload_size);
			success = true;
		}
		return success;
	}

	byte const *get_payload_data() const
	{
		return m_payload_data;
	}

	long get_payload_size() const
	{
		return m_payload_data_size;
	}

	void set_cancel_timer(long milliseconds)
	{
		match_assert(REPLICATION_EVENT_H, 202, milliseconds==NONE||milliseconds>0);
		m_cancel_timer_milliseconds = milliseconds;
	}

	void timeout()
	{
		m_cancel_timer_milliseconds = 0;
	}

#ifdef DEBUG
	void validate() const;
#else
	void validate() const {}
#endif

private:
	e_replication_event_state m_state;
	long m_type;
	unsigned long m_timestamp;
	long m_cancel_timer_milliseconds;
	long m_entity_references[k_event_entity_reference_count];
	byte *m_payload_data;
	long m_payload_data_size;
	unsigned long m_outgoing_mask;
	unsigned long m_pending_acknowledgement_mask;
	c_replication_outgoing_event *m_next;

	unsigned long get_outgoing_mask() const
	{
		return m_outgoing_mask;
	}

	void set_outgoing_bit(long view_index)
	{
		SET_FLAG(m_outgoing_mask, view_index, true);
	}

	void clear_outgoing_bit(long view_index)
	{
		SET_FLAG(m_outgoing_mask, view_index, false);
	}

	bool get_outgoing_bit(long view_index) const
	{
		return TEST_BIT(m_outgoing_mask, view_index);
	}

	void set_pending_acknowledgement_bit(long view_index)
	{
		SET_FLAG(m_pending_acknowledgement_mask, view_index, true);
	}

	void clear_pending_acknowledgement_bit(long view_index)
	{
		SET_FLAG(m_pending_acknowledgement_mask, view_index, false);
	}

	bool get_pending_acknowledgement_bit(long view_index) const
	{
		return TEST_BIT(m_pending_acknowledgement_mask, view_index);
	}

	bool awaiting_acknowledgement() const
	{
		return m_pending_acknowledgement_mask != 0;
	}

	void make_ready();
};

#endif // __REPLICATION_EVENT_H__
