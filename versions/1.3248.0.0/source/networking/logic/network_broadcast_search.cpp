#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_logic.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_messages.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\network_broadcast_search.cpp"

enum
{
	k_broadcast_search_interval_msec = 1500,
	k_broadcast_search_session_decay_msec = 2000,
};

/* ---------- types */

struct s_network_broadcast_search_globals
{
	bool initialized;
	c_network_link *link;
	c_network_message_gateway *message_gateway;
	bool search_active;
	bool sessions_updated;
	unsigned long last_broadcast_message_sent;
	s_transport_secure_nonce search_nonce;
	long maximum_session_count;
	s_available_session *session_storage;
};

/* ---------- globals */

static s_network_broadcast_search_globals g_broadcast_search_globals;

/* ---------- public code */

bool network_broadcast_search_initialize(
	c_network_link *link,
	c_network_message_gateway *message_gateway)
{
	match_assert(THIS_FILE, 52, !g_broadcast_search_globals.initialized);
	match_assert(THIS_FILE, 53, link && message_gateway);

	g_broadcast_search_globals.link = link;
	g_broadcast_search_globals.message_gateway = message_gateway;
	g_broadcast_search_globals.initialized = true;

	return g_broadcast_search_globals.initialized;
}

bool network_broadcast_search_active(
	s_transport_secure_nonce *search_nonce)
{
	match_assert(THIS_FILE, 111, g_broadcast_search_globals.initialized);

	if (g_broadcast_search_globals.search_active && search_nonce != NULL)
	{
		*search_nonce = g_broadcast_search_globals.search_nonce;
	}

	return g_broadcast_search_globals.search_active;
}

bool network_broadcast_search_sessions_updated()
{
	bool sessions_updated = false;

	match_assert(THIS_FILE, 266, g_broadcast_search_globals.initialized);

	if (g_broadcast_search_globals.search_active && g_broadcast_search_globals.sessions_updated)
	{
		sessions_updated = true;
		g_broadcast_search_globals.sessions_updated = false;
	}

	return sessions_updated;
}

void network_broadcast_search_end()
{
	match_assert(THIS_FILE, 282, g_broadcast_search_globals.initialized);

	if (g_broadcast_search_globals.search_active)
	{
		network_session_class_set_active(_network_session_class_offline, false);
		g_broadcast_search_globals.search_active = false;
	}
}
