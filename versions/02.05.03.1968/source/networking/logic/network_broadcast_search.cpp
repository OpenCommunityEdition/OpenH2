/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_broadcast_search.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_messages.h"
#include "networking/network_time.h"
#include "networking/transport/transport_security.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\logic\\network_broadcast_search.cpp"

enum
{
	k_broadcast_search_interval_msec = 2000,
	k_broadcast_search_session_decay_msec = 6000,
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
	s_broadcast_session *session_storage;
};

/* ---------- globals */

static s_network_broadcast_search_globals broadcast_search_globals;

/* ---------- public code */

bool network_broadcast_search_initialize(c_network_link *link, c_network_message_gateway *message_gateway)
{
	match_assert(THIS_FILE, 50, !broadcast_search_globals.initialized);
	match_assert(THIS_FILE, 51, link && message_gateway);

	broadcast_search_globals.link = link;
	broadcast_search_globals.message_gateway = message_gateway;
	broadcast_search_globals.initialized = true;

	return broadcast_search_globals.initialized;
}

void network_broadcast_search_dispose()
{
	csmemset(&broadcast_search_globals, 0, sizeof(broadcast_search_globals));
}

bool network_broadcast_search_begin(long maximum_session_count, s_broadcast_session *session_storage)
{
	match_assert(THIS_FILE, 75, broadcast_search_globals.initialized);
	match_assert(THIS_FILE, 76, maximum_session_count>0);
	match_assert(THIS_FILE, 77, session_storage);

	if (!broadcast_search_globals.search_active)
	{
		if (broadcast_search_globals.link->physical_link_available())
		{
			broadcast_search_globals.search_active = true;
			broadcast_search_globals.sessions_updated = false;
			broadcast_search_globals.last_broadcast_message_sent = 0;
			transport_secure_nonce_generate(&broadcast_search_globals.search_nonce);
			broadcast_search_globals.maximum_session_count = maximum_session_count;
			broadcast_search_globals.session_storage = session_storage;
		}
		else
		{
			error(_error_silent, "### NET network_broadcast_search_begin: no physical link available");
		}
	}

	return broadcast_search_globals.search_active;
}

bool network_broadcast_search_active(s_transport_secure_nonce *search_nonce)
{
	match_assert(THIS_FILE, 105, broadcast_search_globals.initialized);

	if (broadcast_search_globals.search_active && search_nonce != NULL)
	{
		*search_nonce = broadcast_search_globals.search_nonce;
	}

	return broadcast_search_globals.search_active;
}

void network_broadcast_search_update()
{
	match_assert(THIS_FILE, 121, broadcast_search_globals.initialized);

	if (broadcast_search_globals.search_active)
	{
		if (network_time_since(broadcast_search_globals.last_broadcast_message_sent) > k_broadcast_search_interval_msec)
		{
			s_network_message_broadcast_search message;
			csmemset(&message, 0, sizeof(message));
			message.protocol_version = k_network_protocol_version;
			message.search_nonce = broadcast_search_globals.search_nonce;
			broadcast_search_globals.message_gateway->send_message_broadcast(
				_network_message_broadcast_search,
				sizeof(message),
				&message);
			broadcast_search_globals.last_broadcast_message_sent = network_time_get();
		}

		for (long session_index = 0; session_index < broadcast_search_globals.maximum_session_count; session_index++)
		{
			s_broadcast_session *session = &broadcast_search_globals.session_storage[session_index];
			if (session->session_valid)
			{
				if (network_time_since(session->last_update_timestamp) > k_broadcast_search_session_decay_msec)
				{
					csmemset(session, 0, sizeof(*session));
					broadcast_search_globals.sessions_updated = true;
				}
			}
		}
	}
}

void network_broadcast_search_handle_reply(transport_address const *incoming_address, s_network_message_broadcast_reply const *message)
{
	match_assert(THIS_FILE, 165, broadcast_search_globals.initialized);

	if (broadcast_search_globals.search_active)
	{
		long existing_session_index = NONE;
		long free_session_index = NONE;
		long session_index;

		for (session_index = 0; session_index < broadcast_search_globals.maximum_session_count; session_index++)
		{
			s_broadcast_session const *session = &broadcast_search_globals.session_storage[session_index];
			if (!session->session_valid)
			{
				if (free_session_index == NONE)
				{
					free_session_index = session_index;
				}
			}
			else if (csmemcmp(&session->session_id, &message->session_id, sizeof(session->session_id)) == 0)
			{
				match_assert(THIS_FILE, 189, existing_session_index==NONE);
				existing_session_index = session_index;
				break;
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
		else
		{
			session_index = NONE;
		}

		if (session_index != NONE)
		{
			s_broadcast_session *session = &broadcast_search_globals.session_storage[session_index];
			s_broadcast_session previous_session = *session;

			session->session_type = message->session_type;
			session->platform = message->platform;
			session->session_id = message->session_id;
			session->session_key = message->session_key;
			session->host_address = message->host_address;
			ustrnzcpy(session->session_name, message->session_name, k_network_session_peer_name_length);
			csstrnzcpy(session->map_name, message->map_name, sizeof(session->map_name));
			session->game_engine = message->game_engine;
			session->machine_count = message->machine_count;
			session->player_count = message->player_count;
			session->maximum_player_count = message->maximum_player_count;
			session->score_to_win = message->score_to_win;
			session->open = message->open;
			session->teams = message->teams;
			session->terminator = message->terminator;

			if (csmemcmp(session, &previous_session, sizeof(*session)) != 0)
			{
				broadcast_search_globals.sessions_updated = true;
			}

			session->session_valid = true;
			session->last_update_timestamp = network_time_get();
		}
		else
		{
			error(_error_silent, "### NET network_broadcast_search_handle_reply: too many games on the network, can't display them all");
		}
	}
}

bool network_broadcast_search_sessions_updated()
{
	bool sessions_updated = false;

	match_assert(THIS_FILE, 260, broadcast_search_globals.initialized);

	if (broadcast_search_globals.search_active && broadcast_search_globals.sessions_updated)
	{
		sessions_updated = true;
		broadcast_search_globals.sessions_updated = false;
	}

	return sessions_updated;
}

bool network_broadcast_search_session_valid(s_broadcast_session const *session)
{
	bool valid = true;

	valid = valid && session != NULL;
	valid = valid && session->session_valid;

	return valid;
}

void network_broadcast_search_end()
{
	match_assert(THIS_FILE, 290, broadcast_search_globals.initialized);

	if (broadcast_search_globals.search_active)
	{
		broadcast_search_globals.search_active = false;
	}
}
