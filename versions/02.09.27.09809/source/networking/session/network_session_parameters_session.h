#ifndef __NETWORK_SESSION_PARAMETERS_SESSION_H__
#define __NETWORK_SESSION_PARAMETERS_SESSION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_external.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- types */

struct s_network_session_remote_session_join_data
{
	e_transport_platform platform;
	s_transport_secure_identifier session_id;
	s_transport_secure_key session_key;
	s_transport_secure_address host_secure_address;
	e_network_session_class session_class;
};

#endif // __NETWORK_SESSION_PARAMETERS_SESSION_H__
