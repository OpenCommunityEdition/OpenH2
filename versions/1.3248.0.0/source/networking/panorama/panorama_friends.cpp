#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "interface/user_interface_guide.h"
#include "networking/network_event.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/transport/transport_security.h"

#include <windows.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\panorama\\panorama_friends.cpp"

/* ---------- public code */

c_panorama_friends::c_panorama_friends(void)
{
	m_state = NULL;
	m_enumerator = INVALID_HANDLE_VALUE;
	m_update_number = 0;
	m_valid = false;
	m_op_pending = false;
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));

	for (long i = 0; i < k_panorama_friends_block_count; i++)
	{
		csmemset(&m_friends_block[i], 0, sizeof(m_friends_block[i]));
	}

	m_current_friends_block = &m_friends_block[0];
	m_pending_friends_block = &m_friends_block[1];
}

void c_panorama_friends::start_enumeration(void)
{
	cancel();

	if (user_interface_guide_get()->has_multiplayer_privilege())
	{
		m_state = &c_panorama_friends::create_enumerator;
	}
}
