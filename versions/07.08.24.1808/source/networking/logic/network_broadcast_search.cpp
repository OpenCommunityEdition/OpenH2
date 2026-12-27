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

#define THIS_FILE "..\\networking\\logic\\network_broadcast_search.cpp"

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
	match_assert(THIS_FILE, 51, !g_broadcast_search_globals.initialized);
	match_assert(THIS_FILE, 52, link && message_gateway);

	g_broadcast_search_globals.link = link;
	g_broadcast_search_globals.message_gateway = message_gateway;
	g_broadcast_search_globals.initialized = true;

	return g_broadcast_search_globals.initialized;
}

void network_broadcast_search_dispose()
{
	csmemset(&g_broadcast_search_globals, 0, sizeof(g_broadcast_search_globals));
}

bool network_broadcast_search_begin(
	long maximum_session_count,
	s_available_session *session_storage)
{
	match_assert(THIS_FILE, 76, g_broadcast_search_globals.initialized);
	match_assert(THIS_FILE, 77, maximum_session_count>0);
	match_assert(THIS_FILE, 78, session_storage);

	if (!g_broadcast_search_globals.search_active)
	{
		network_session_class_set_active(_network_session_class_offline, true);

		if (g_broadcast_search_globals.link->physical_link_available())
		{
			g_broadcast_search_globals.search_active = true;
			g_broadcast_search_globals.sessions_updated = false;
			g_broadcast_search_globals.last_broadcast_message_sent = 0;
			transport_secure_nonce_generate(&g_broadcast_search_globals.search_nonce);
			g_broadcast_search_globals.maximum_session_count = maximum_session_count;
			g_broadcast_search_globals.session_storage = session_storage;
			csmemset(
				g_broadcast_search_globals.session_storage,
				0,
				sizeof(s_available_session) * g_broadcast_search_globals.maximum_session_count);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:broadcast-search: no physical link available"));
		}
	}

	return g_broadcast_search_globals.search_active;
}

bool network_broadcast_search_active(
	s_transport_secure_nonce *search_nonce)
{
	match_assert(THIS_FILE, 110, g_broadcast_search_globals.initialized);

	if (g_broadcast_search_globals.search_active && search_nonce != NULL)
	{
		*search_nonce = g_broadcast_search_globals.search_nonce;
	}

	return g_broadcast_search_globals.search_active;
}

void network_broadcast_search_update()
{
	match_assert(THIS_FILE, 126, g_broadcast_search_globals.initialized);

	if (g_broadcast_search_globals.search_active)
	{
		if (network_time_since(g_broadcast_search_globals.last_broadcast_message_sent) > k_broadcast_search_interval_msec
			|| g_broadcast_search_globals.last_broadcast_message_sent == 0)
		{
			s_network_message_broadcast_search message;
			csmemset(&message, 0, sizeof(message));
			message.protocol_version = k_network_protocol_version;
			message.search_nonce = g_broadcast_search_globals.search_nonce;
			g_broadcast_search_globals.message_gateway->send_message_broadcast(
				_network_message_broadcast_search,
				sizeof(message),
				&message);
			g_broadcast_search_globals.last_broadcast_message_sent = network_time_get();
		}

		for (long session_index = 0; session_index < g_broadcast_search_globals.maximum_session_count; session_index++)
		{
			s_available_session *session = &g_broadcast_search_globals.session_storage[session_index];
			if (session->session_valid)
			{
				if (network_time_since(session->last_update_timestamp) > k_broadcast_search_session_decay_msec)
				{
					csmemset(session, 0, sizeof(*session));
					g_broadcast_search_globals.sessions_updated = true;
				}
			}
		}
	}
}

void network_broadcast_search_handle_reply(
	transport_address const *incoming_address,
	s_network_message_broadcast_reply const *message)
{
	match_assert(THIS_FILE, 171, g_broadcast_search_globals.initialized);

	if (g_broadcast_search_globals.search_active)
	{
		long existing_session_index = NONE;
		long free_session_index = NONE;
		long replace_session_index = NONE;
		long session_index;

		for (session_index = 0; session_index < g_broadcast_search_globals.maximum_session_count; session_index++)
		{
			s_available_session const *session = &g_broadcast_search_globals.session_storage[session_index];
			if (!session->session_valid)
			{
				if (free_session_index == NONE)
				{
					free_session_index = session_index;
				}
			}
			else if (transport_secure_address_compare(
				&session->status_data.host_address,
				&message->status_data.host_address))
			{
				match_assert(THIS_FILE, 196, existing_session_index==NONE);
				existing_session_index = session_index;
				break;
			}
			else if (message->status_data.life_cycle_state != _life_cycle_state_none &&
				message->status_data.session_privacy_mode == _network_game_privacy_open &&
				message->status_data.life_cycle_state < session->status_data.life_cycle_state)
			{
				replace_session_index = session_index;
			}
		}

		if (existing_session_index != NONE)
		{
			session_index = existing_session_index;
		}
		else if (free_session_index != NONE)
		{
			session_index = free_session_index;
		}
		else if (replace_session_index != NONE)
		{
			session_index = replace_session_index;
		}
		else
		{
			session_index = NONE;
		}

		if (session_index != NONE)
		{
			s_available_session *session = &g_broadcast_search_globals.session_storage[session_index];
			if (session_index != existing_session_index)
			{
				csmemset(session, 0, sizeof(*session));
			}

			if (csmemcmp(&session->status_data, &message->status_data, sizeof(session->status_data)) != 0)
			{
				session->status_data = message->status_data;
				session->status_data_valid = true;
				g_broadcast_search_globals.sessions_updated = true;
			}

			session->session_valid = true;
			session->last_update_timestamp = network_time_get();
			session->connect_established = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("logic:broadcast-search: too many games on the network, can't store reply"));
		}
	}
}

bool network_broadcast_search_sessions_updated()
{
	bool sessions_updated = false;

	match_assert(THIS_FILE, 265, g_broadcast_search_globals.initialized);

	if (g_broadcast_search_globals.search_active && g_broadcast_search_globals.sessions_updated)
	{
		sessions_updated = true;
		g_broadcast_search_globals.sessions_updated = false;
	}

	return sessions_updated;
}

void network_broadcast_search_end()
{
	match_assert(THIS_FILE, 281, g_broadcast_search_globals.initialized);

	if (g_broadcast_search_globals.search_active)
	{
		network_session_class_set_active(_network_session_class_offline, false);
		g_broadcast_search_globals.search_active = false;
	}
}
