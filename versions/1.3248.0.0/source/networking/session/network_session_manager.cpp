#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/transport/transport_security.h"

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\session\\network_session_manager.cpp"

/* ---------- public code */

void c_network_session_manager::destroy_session_manager()
{
	for (long session_index = 0; session_index < NUMBEROF(m_sessions); session_index++)
	{
		match_assert(THIS_FILE, 25, m_sessions[session_index]==NULL);
	}
}

c_network_session *c_network_session_manager::get_session(
	s_transport_secure_identifier const *session_id)
{
	c_network_session *result = NULL;

	for (long session_index = 0; session_index < NUMBEROF(m_sessions); session_index++)
	{
		if (m_sessions[session_index] != NULL)
		{
			s_transport_secure_identifier id;
			if (m_sessions[session_index]->get_secure_key(&id, NULL, NULL, NULL) &&
				csmemcmp(&id, session_id, sizeof(id)) == 0)
			{
				result = m_sessions[session_index];
				break;
			}
		}
	}

	return result;
}

c_network_session *c_network_session_manager::get_session(
	long session_index)
{
	match_assert(THIS_FILE, 92, session_index>=0 && session_index<NUMBEROF(m_sessions));
	return m_sessions[session_index];
}

bool c_network_session_manager::initialize_session_manager()
{
	memset(m_sessions, 0, sizeof(m_sessions));
	return true;
}

void c_network_session_manager::register_session(
	c_network_session *session)
{
	match_assert(THIS_FILE, 37, session);

	long session_index = session->session_index();

	match_assert(THIS_FILE, 41, session_index<NUMBEROF(m_sessions));
	match_assert(THIS_FILE, 42, m_sessions[session_index]==NULL);

	m_sessions[session_index] = session;
}

void c_network_session_manager::deregister_session(
	c_network_session *session)
{
	match_assert(THIS_FILE, 54, session);

	long session_index = session->session_index();

	match_assert(THIS_FILE, 58, session_index<NUMBEROF(m_sessions));
	match_assert(THIS_FILE, 59, m_sessions[session_index]==session);

	m_sessions[session_index] = NULL;
}
