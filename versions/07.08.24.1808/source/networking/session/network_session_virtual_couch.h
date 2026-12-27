/* The name of this file is a guess: no assertion shows it. */
#ifndef __NETWORK_SESSION_VIRTUAL_COUCH_H__
#define __NETWORK_SESSION_VIRTUAL_COUCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_constants.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- types */

/* an XSESSION_INFO */
struct s_xsession_info
{
	s_transport_secure_identifier session_id;
	s_transport_secure_address host_address;
	s_transport_secure_key session_key;
};

/* the online session of the players who go from game to game together */
struct s_network_session_virtual_couch
{
	long update_number;
	bool exists;
	s_xsession_info xsession_info;
	long xuid_count;
	unsigned __int64 xuids[k_network_maximum_players_per_session];
};

#endif // __NETWORK_SESSION_VIRTUAL_COUCH_H__
