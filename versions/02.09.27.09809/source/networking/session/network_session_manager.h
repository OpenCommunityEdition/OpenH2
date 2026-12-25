#ifndef __NETWORK_SESSION_MANAGER_H__
#define __NETWORK_SESSION_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/session/network_session.h"

/* ---------- forward declarations */

struct s_transport_secure_identifier;

/* ---------- types */

class c_network_session_manager
{
public:
	bool initialize_session_manager();
	void destroy_session_manager();
	void register_session(c_network_session *session);
	void deregister_session(c_network_session *session);
	c_network_session *get_session(s_transport_secure_identifier const *session_id);
	c_network_session *get_session(long session_index);

private:
	c_network_session *m_sessions[k_network_maximum_sessions];
};

#endif // __NETWORK_SESSION_MANAGER_H__
