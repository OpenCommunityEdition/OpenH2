/*
NETWORK_TIME.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "main/main_time.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\networking\\network_time.cpp"

/* ---------- types */

struct s_network_time_globals
{
	bool time_locked;
	unsigned long time_locked_timestamp;
	c_network_session_manager *session_manager;
};

/* ---------- globals */

static s_network_time_globals network_time_globals;

/* ---------- public code */

void network_time_lock(
	bool locked)
{
	network_time_globals.time_locked = locked;
	network_time_globals.time_locked_timestamp = system_milliseconds();
}

unsigned long network_time_get(
	void)
{
	return network_time_globals.time_locked
		? network_time_globals.time_locked_timestamp
		: network_time_get_exact();
}

unsigned long network_time_get_exact(
	void)
{
	return system_milliseconds();
}

long network_time_difference_msec(
	unsigned long timestamp1,
	unsigned long timestamp2)
{
	return timestamp2 - timestamp1;
}

long network_time_since(
	unsigned long timestamp)
{
	return network_time_difference_msec(timestamp, network_time_get());
}

__int64 network_absolute_time_get(
	void)
{
	return main_time_get_absolute();
}

long network_absolute_time_get_rate(
	void)
{
	return main_time_get_absolute_rate();
}

void network_session_time_register_session_manager(
	c_network_session_manager *session_manager)
{
	match_assert(THIS_FILE, 106, network_time_globals.session_manager==NULL);
	network_time_globals.session_manager = session_manager;
}

void network_session_time_deregister_session_manager(
	void)
{
	match_assert(THIS_FILE, 113, network_time_globals.session_manager!=NULL);
	network_time_globals.session_manager = NULL;
}

bool network_session_time_exists(
	s_transport_secure_identifier const *session_id)
{
	bool exists = false;

	match_assert(THIS_FILE, 122, session_id);

	if (network_time_globals.session_manager != NULL)
	{
		c_network_session *session = network_time_globals.session_manager->get_session(session_id);
		if (session != NULL)
		{
			exists = session->time_exists();
		}
	}

	return exists;
}

unsigned long network_session_time_get_time(
	s_transport_secure_identifier const *session_id)
{
	unsigned long timestamp = 0;

	if (network_time_globals.session_manager != NULL)
	{
		match_assert(THIS_FILE, 145, session_id);

		c_network_session *session = network_time_globals.session_manager->get_session(session_id);
		if (session != NULL && session->time_exists())
		{
			timestamp = session->time_get();
		}
	}

	return timestamp;
}

bool network_session_time_get_id_and_time(
	long session_index,
	s_transport_secure_identifier *session_id,
	unsigned long *timestamp)
{
	bool found = false;

	if (network_time_globals.session_manager != NULL)
	{
		c_network_session *session = network_time_globals.session_manager->get_session(session_index);
		if (session != NULL && session->time_exists())
		{
			session->get_secure_key(session_id, NULL, NULL, NULL);
			*timestamp = session->time_get();
			found = true;
		}
	}

	return found;
}
