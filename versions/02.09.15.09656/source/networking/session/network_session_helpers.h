#ifndef __NETWORK_SESSION_HELPERS_H__
#define __NETWORK_SESSION_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- types */

struct s_network_election_decision
{
	s_transport_secure_address previous_host_address;
	s_transport_secure_address host_address;
	long host_update_number;
	long host_peer;
	long host_upstream_bandwidth;
	long peer_count;
	s_transport_unique_identifier peer_identifiers[k_network_maximum_machines_per_session];
	dword connected_peer_mask;
	dword agreeing_peer_mask;
};

#endif // __NETWORK_SESSION_HELPERS_H__
