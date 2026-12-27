#ifndef __ONLINE_SESSION_XBOX_H__
#define __ONLINE_SESSION_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/title_specific_matchmaking.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

enum
{
	k_maximum_enumerated_online_sessions = 50
};

/* ---------- forward declarations */

struct _XONLINE_FRIEND;

/* ---------- types */

struct s_advertisement_attributes
{
	long public_filled;
	long public_open;
	long private_filled;
	long private_open;
	s_title_advertisement_attributes title_attributes;
};

struct s_advertised_game_session
{
	s_transport_secure_key key;
	s_transport_secure_identifier id;
	s_transport_secure_address host_address;
	s_advertisement_attributes attributes;
};

/* ---------- prototypes */

long online_session_find_friends_game_session(_XONLINE_FRIEND const *online_friend);
bool online_session_found(long task_index, s_advertised_game_session *session);
long online_session_create(s_advertised_game_session const *session);
bool online_session_create_complete(long session_hosting_task_index, s_advertised_game_session *session);
long online_session_dispose(s_advertised_game_session const *session, bool *out_disposed_session);
bool online_session_dispose_has_genuine_failure(long index);
long online_session_update(s_advertised_game_session const *session);
bool online_session_update_complete(long session_update_task_index, bool *out_update_success);
long online_session_search(long maximum_results, s_query_parameters const *parameters);
void online_sessions_enumerate(long search_task_index, s_advertised_game_session *const sessions, unsigned short *session_count);

#endif // __ONLINE_SESSION_XBOX_H__
