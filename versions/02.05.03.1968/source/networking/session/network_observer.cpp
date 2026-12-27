/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "networking/delivery/network_channel.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"

#include <ctype.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\session\\network_observer.cpp"

/* ---------- public code */

bool c_network_observer::initialize_observer(c_network_link *link)
{
	match_assert(THIS_FILE, 25, link);
	match_assert(THIS_FILE, 26, m_link==NULL);

	m_link = link;
	csmemset(m_sessions, 0, sizeof(m_sessions));

	for (long observer_index = 0; observer_index < k_maximum_observers; observer_index++)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		csmemset(observer, 0, sizeof(*observer));
		observer->channel_index = NONE;
	}

	return true;
}

void c_network_observer::destroy_observer()
{
	csmemset(m_channel_observers, 0, sizeof(m_channel_observers));
	csmemset(m_sessions, 0, sizeof(m_sessions));
	m_link = NULL;
}

void c_network_observer::register_session(long session_type, c_network_session *session)
{
	match_assert(THIS_FILE, 63, session);
	match_assert(THIS_FILE, 64, session_type>=0 && session_type<k_network_session_type_count);
	match_assert(THIS_FILE, 67, m_sessions[session_type]==NULL);

	m_sessions[session_type] = session;
}

long c_network_observer::request_channel(long owner_session_type, transport_address const *remote_address)
{
	match_assert(THIS_FILE, 78, owner_session_type>=0 && owner_session_type<k_network_session_type_count);
	match_assert(THIS_FILE, 79, transport_address_valid(remote_address));

	return find_observer(owner_session_type, remote_address, NONE);
}

long c_network_observer::register_channel(long owner_session_type, transport_address const *remote_address, long channel_index)
{
	long observer_index;

	match_assert(THIS_FILE, 92, owner_session_type>=0 && owner_session_type<k_network_session_type_count);
	match_assert(THIS_FILE, 93, transport_address_valid(remote_address));
	match_assert(THIS_FILE, 94, channel_index!=NONE);

	observer_index = find_observer(owner_session_type, remote_address, channel_index);
	if (observer_index != NONE)
	{
		s_channel_observer *observer = get_observer(owner_session_type, observer_index);
		c_network_channel *channel = network_channel_get(channel_index);

		if (channel->connected())
		{
			observer->state = _observer_state_connected;
		}
		else if (!channel->closed())
		{
			observer->state = _observer_state_connecting;
		}
		else
		{
			observer->state = _observer_state_idle;
		}
		observer->state_entry_timestamp = network_time_get();

		update_observer(observer_index);
	}

	return observer_index;
}

long c_network_observer::find_channel(long owner_session_type, long channel_index)
{
	long observer_index = NONE;

	match_assert(THIS_FILE, 136, owner_session_type>=0 && owner_session_type<k_network_session_type_count);
	match_assert(THIS_FILE, 137, channel_index!=NONE);

	for (long i = 0; i < k_maximum_observers; i++)
	{
		s_channel_observer *observer = &m_channel_observers[i];

		if (observer->state != _observer_state_none &&
			observer->channel_index == channel_index &&
			TEST_FLAG(observer->owner_session_flags, owner_session_type))
		{
			observer_index = i;
			break;
		}
	}

	return observer_index;
}

void c_network_observer::release_channel(long owner_session_type, long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 163, observer_index>=0 && observer_index<k_maximum_observers);
	match_assert(THIS_FILE, 164, owner_session_type>=0 && owner_session_type<k_network_session_type_count);
	match_assert(THIS_FILE, 167, TEST_FLAG(observer->owner_session_flags, owner_session_type));

	SET_FLAG(observer->owner_session_flags, owner_session_type, false);
	if (observer->owner_session_flags == 0)
	{
		if (observer->channel_index != NONE)
		{
			c_network_channel *channel = network_channel_get(observer->channel_index);

			if (!channel->closed())
			{
				channel->close(_network_channel_reason_session_ended);
			}
			network_channel_delete(observer->channel_index);
			observer->channel_index = NONE;
		}
		csmemset(&observer->remote_address, 0, sizeof(observer->remote_address));
	}
}

void c_network_observer::track_all_channels()
{
	for (long observer_index = 0; observer_index < k_maximum_observers; observer_index++)
	{
		if (m_channel_observers[observer_index].state != _observer_state_none)
		{
			update_observer(observer_index);
		}
	}
}

void c_network_observer::send_message(long owner_session_type, long observer_index, long message_type, long message_size, void const *message_payload)
{
	s_channel_observer *observer = get_observer(owner_session_type, observer_index);

	if (observer->channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->channel_index);

		if (!channel->closed())
		{
			channel->send_message(message_type, message_size, message_payload);
		}
		else
		{
			error(_error_silent, "### NET observer discarding message type %d over closed channel '%s'", message_type, channel->get_name());
		}
	}
}

void c_network_observer::initiate_connection(long owner_session_type, long observer_index)
{
	s_channel_observer *observer = get_observer(owner_session_type, observer_index);

	if (observer->state == _observer_state_idle)
	{
		observer->state = _observer_state_connect_ready;
		observer->state_entry_timestamp = network_time_get();
		update_observer(observer_index);
	}
}

/* ---------- private code */

long c_network_observer::find_observer(long owner_session_type, transport_address const *remote_address, long supplied_channel_index)
{
	long observer_index = NONE;
	c_network_session *owner_session;
	long search_index;

	match_assert(THIS_FILE, 270, owner_session_type>=0 && owner_session_type<k_network_session_type_count);
	owner_session = m_sessions[owner_session_type];
	match_assert(THIS_FILE, 272, owner_session);
	match_assert(THIS_FILE, 273, transport_address_valid(remote_address));

	for (search_index = 0; search_index < k_maximum_observers; search_index++)
	{
		s_channel_observer *observer = &m_channel_observers[search_index];

		if (observer->state != _observer_state_none &&
			transport_address_equivalent(remote_address, &observer->remote_address, false))
		{
			match_assert(THIS_FILE, 284, observer->owner_session_flags!=0);
			match_assert(THIS_FILE, 285, observer->channel_index!=NONE);

			if (supplied_channel_index != NONE)
			{
				match_assert(THIS_FILE, 290, supplied_channel_index==observer->channel_index);
			}

			match_assert(THIS_FILE, 294, !TEST_FLAG(observer->owner_session_flags, owner_session_type));
			SET_FLAG(observer->owner_session_flags, owner_session_type, true);
			observer_index = search_index;
			break;
		}
	}

	if (observer_index == NONE)
	{
		for (search_index = 0; search_index < k_maximum_observers; search_index++)
		{
			s_channel_observer *observer = &m_channel_observers[search_index];

			if (observer->owner_session_flags == 0)
			{
				if (supplied_channel_index == NONE)
				{
					unsigned long const channel_flags = FLAG(_network_channel_delivery_notification_bit) | FLAG(_network_channel_reliable_messages_bit);
					char const *channel_name = NULL;
					char const *session_type_string = c_network_session::get_type_string(owner_session->session_type());
					char channel_name_buffer[256];

					channel_name = csnzprintf(
						channel_name_buffer,
						sizeof(channel_name_buffer),
						"%c-%s",
						toupper(session_type_string[0]),
						transport_address_get_string(remote_address));

					match_assert(THIS_FILE, 327, observer->channel_index==NONE);
					observer->channel_index = network_channel_new(channel_name, channel_flags);
				}
				else
				{
					observer->channel_index = supplied_channel_index;
				}

				if (observer->channel_index != NONE)
				{
					observer->state = _observer_state_idle;
					observer->state_entry_timestamp = network_time_get();
					SET_FLAG(observer->owner_session_flags, owner_session_type, true);
					observer->remote_address = *remote_address;
					observer_index = search_index;
				}
				break;
			}
		}
	}

	return observer_index;
}

void c_network_observer::update_observer(long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	c_network_channel *channel = observer->channel_index == NONE ? NULL : network_channel_get(observer->channel_index);
	long previous_state = observer->state;

	switch (observer->state)
	{
	case _observer_state_idle:
	case _observer_state_connect_ready:
	case _observer_state_disconnected:
	case _observer_state_dead:
		break;

	case _observer_state_connecting:
	case _observer_state_reconnecting:
		if (channel == NULL || channel->connected())
		{
			observer->state = _observer_state_connected;
		}
		else if (channel->closed())
		{
			bool connection_refused = false;

			switch (channel->closure_reason())
			{
			case _network_channel_reason_link_destroyed:
			case _network_channel_reason_link_refused_listening:
			case _network_channel_reason_connect_refuse:
				connection_refused = true;
				break;
			}

			if (connection_refused)
			{
				observer->state = _observer_state_dead;
			}
			else if (observer->state == _observer_state_connecting)
			{
				observer->state = _observer_state_connect_ready;
			}
			else
			{
				observer->state = _observer_state_disconnected;
			}
		}
		break;

	case _observer_state_connected:
		if (channel != NULL && !channel->connected())
		{
			observer->state = _observer_state_disconnected;
		}
		break;

	default:
		match_unreachable(THIS_FILE, 425);
	}

	if (observer->state != previous_state)
	{
		observer->state_entry_timestamp = network_time_get();

		if (observer->state == _observer_state_disconnected || observer->state == _observer_state_connect_ready)
		{
			bool had_connected = previous_state == _observer_state_connected;
			bool attempt_reconnection = false;
			long session_type;

			for (session_type = 0; session_type < k_network_session_type_count; session_type++)
			{
				if (TEST_FLAG(observer->owner_session_flags, session_type))
				{
					c_network_session *session = m_sessions[session_type];
					match_assert(THIS_FILE, 450, session!=NULL);

					if (session->attempt_channel_reconnection(observer_index, had_connected))
					{
						attempt_reconnection = true;
					}
				}
			}

			if (!attempt_reconnection)
			{
				observer->state = _observer_state_dead;
			}
		}

		if (observer->state == _observer_state_dead)
		{
			for (long session_type = 0; session_type < k_network_session_type_count; session_type++)
			{
				if (TEST_FLAG(observer->owner_session_flags, session_type))
				{
					c_network_session *session = m_sessions[session_type];
					match_assert(THIS_FILE, 477, session!=NULL);

					session->notify_channel_died(observer_index);
				}
			}
		}
		else if (previous_state == _observer_state_connected)
		{
			for (long session_type = 0; session_type < k_network_session_type_count; session_type++)
			{
				if (TEST_FLAG(observer->owner_session_flags, session_type))
				{
					c_network_session *session = m_sessions[session_type];
					match_assert(THIS_FILE, 493, session!=NULL);

					session->notify_channel_disconnection(observer_index);
				}
			}
		}
	}

	switch (observer->state)
	{
	case _observer_state_connect_ready:
		if (channel != NULL)
		{
			channel->open(&observer->remote_address, true);
			observer->state = _observer_state_connecting;
			observer->state_entry_timestamp = network_time_get();
		}
		else
		{
			observer->state = _observer_state_connected;
			observer->state_entry_timestamp = network_time_get();
		}
		break;

	case _observer_state_disconnected:
		if (channel != NULL)
		{
			if (network_time_since(observer->state_entry_timestamp) > k_reconnection_interval_msec)
			{
				channel->open(&observer->remote_address, true);
				observer->state = _observer_state_reconnecting;
				observer->state_entry_timestamp = network_time_get();
			}
		}
		else
		{
			observer->state = _observer_state_connected;
		}
		break;
	}

	if (channel != NULL)
	{
		channel->connected();
	}
}
