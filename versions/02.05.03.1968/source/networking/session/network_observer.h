#ifndef __NETWORK_OBSERVER_H__
#define __NETWORK_OBSERVER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport.h"

/* ---------- constants */

enum e_observer_state
{
	_observer_state_none = 0,
	_observer_state_idle,
	_observer_state_connect_ready,
	_observer_state_connecting,
	_observer_state_connected,
	_observer_state_reconnecting,
	_observer_state_disconnected,
	_observer_state_dead,
	k_observer_state_count
};

/* ---------- forward declarations */

class c_network_link;

/* ---------- types */

/* A session does not own its channels: it asks the observer for one, which looks after it and tries to connect it again when it is lost. */
class c_network_observer
{
private:
	static long const k_maximum_observers = k_network_maximum_machines_per_session - 1;

	enum
	{
		k_reconnection_interval_msec = 1000
	};

	struct s_channel_observer
	{
		long state;
		unsigned long state_entry_timestamp;
		dword owner_session_flags;
		long channel_index;
		transport_address remote_address;
	};

public:
	c_network_observer()
	{
		m_link = NULL;
		csmemset(m_sessions, 0, sizeof(m_sessions));
	}

	~c_network_observer()
	{
	}

	bool initialize_observer(c_network_link *link);
	void destroy_observer();
	void register_session(long session_type, c_network_session *session);
	long request_channel(long owner_session_type, transport_address const *remote_address);
	long register_channel(long owner_session_type, transport_address const *remote_address, long channel_index);
	long find_channel(long owner_session_type, long channel_index);
	void release_channel(long owner_session_type, long observer_index);
	void track_all_channels();
	void send_message(long owner_session_type, long observer_index, long message_type, long message_size, void const *message_payload);
	void initiate_connection(long owner_session_type, long observer_index);

private:
	s_channel_observer *get_observer(long owner_session_type, long observer_index)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];

		match_assert("..\\..\\source\\networking\\session\\network_observer.h", 173, observer_index>=0 && observer_index<k_maximum_observers);
		match_assert("..\\..\\source\\networking\\session\\network_observer.h", 174, owner_session_type>=0 && owner_session_type<k_network_session_type_count);
		match_assert("..\\..\\source\\networking\\session\\network_observer.h", 177, observer->state>_observer_state_none && observer->state<k_observer_state_count);
		match_assert("..\\..\\source\\networking\\session\\network_observer.h", 178, TEST_FLAG(observer->owner_session_flags, owner_session_type));

		return observer;
	}

	long find_observer(long owner_session_type, transport_address const *remote_address, long supplied_channel_index);
	void update_observer(long observer_index);

	c_network_link *m_link;
	c_network_session *m_sessions[k_network_session_type_count];
	s_channel_observer m_channel_observers[k_maximum_observers];
};

#endif // __NETWORK_OBSERVER_H__
