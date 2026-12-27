/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "interface/user_interface_guide.h"
#include "networking/network_event.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/transport/transport_security.h"

#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\networking\\panorama\\panorama_friends.cpp"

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

void c_panorama_friends::initialize(void)
{
}

void c_panorama_friends::dispose(void)
{
	cancel();

	for (long i = 0; i < k_panorama_friends_block_count; i++)
	{
		if (m_friends_block[i].buffer)
		{
			match_assert(THIS_FILE, 47, m_friends_block[i].buffer_size > 0);
			match_free(THIS_FILE, 48, m_friends_block[i].buffer);
			m_friends_block[i].buffer = NULL;
			m_friends_block[i].buffer_size = 0;
		}
	}
}

void c_panorama_friends::update(void)
{
	if (m_state)
	{
		(this->*m_state)();
	}
}

void c_panorama_friends::start_enumeration(void)
{
	cancel();

	if (user_interface_guide_get()->has_multiplayer_privilege())
	{
		m_state = &c_panorama_friends::create_enumerator;
	}
}

bool c_panorama_friends::enumeration_active(void) const
{
	return m_state != NULL;
}

void c_panorama_friends::cancel(void)
{
	if (m_op_pending)
	{
		if (xlive_overlapped_is_pending(&m_overlapped))
		{
			XCancelOverlapped(&m_overlapped);
		}

		csmemset(&m_overlapped, 0, sizeof(m_overlapped));
		m_op_pending = false;
	}

	m_state = NULL;
	m_valid = false;

	if (m_enumerator != INVALID_HANDLE_VALUE)
	{
		XCloseHandle(m_enumerator);
		m_enumerator = INVALID_HANDLE_VALUE;
	}
}

long c_panorama_friends::get_update_number(void) const
{
	return m_update_number;
}

void c_panorama_friends::enumeration_completed(void)
{
	s_panorama_friends_block *previous_friends_block = m_current_friends_block;

	m_current_friends_block = m_pending_friends_block;
	m_pending_friends_block = previous_friends_block;
	m_valid = true;
	m_state = NULL;

	match_assert(THIS_FILE, 130, m_enumerator != INVALID_HANDLE_VALUE);

	XCloseHandle(m_enumerator);
	m_enumerator = INVALID_HANDLE_VALUE;
	m_update_number++;
}

void c_panorama_friends::create_enumerator(void)
{
	unsigned long buffer_size = 0;
	unsigned long result;

	match_assert(THIS_FILE, 146, m_pending_friends_block != NULL);
	match_assert(THIS_FILE, 147, m_enumerator == INVALID_HANDLE_VALUE);

	result = XFriendsCreateEnumerator(0, 0, k_xlive_maximum_friends, &buffer_size, &m_enumerator);
	if (result != ERROR_SUCCESS || buffer_size == 0)
	{
		if (result == ERROR_SUCCESS || result == ERROR_NO_MORE_FILES)
		{
			m_pending_friends_block->friend_count = 0;
			enumeration_completed();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online friends: XFriendsCreateEnumerator failed: 0x%x", result));
			cancel();
		}
	}

	if (m_pending_friends_block->buffer_size < buffer_size)
	{
		if (m_pending_friends_block->buffer)
		{
			match_free(THIS_FILE, 183, m_pending_friends_block->buffer);
		}

		m_pending_friends_block->buffer = (s_xlive_friend *)match_malloc(THIS_FILE, 185, buffer_size);
		if (!m_pending_friends_block->buffer)
		{
			m_pending_friends_block->buffer_size = 0;
			NETWORK_EVENT(_network_event_level_error, ("friends: failed to allocate memory for friends list"));
			cancel();
		}
		else
		{
			m_pending_friends_block->buffer_size = buffer_size;
		}
	}

	if (m_state)
	{
		m_state = &c_panorama_friends::begin_enumeration;
	}
}

void c_panorama_friends::begin_enumeration(void)
{
	unsigned long result;

	match_assert(THIS_FILE, 212, !m_op_pending);
	match_assert(THIS_FILE, 213, m_enumerator != INVALID_HANDLE_VALUE);
	match_assert(THIS_FILE, 214, m_pending_friends_block != NULL);
	match_assert(THIS_FILE, 215, m_pending_friends_block->buffer_size > 0);
	match_assert(THIS_FILE, 216, m_pending_friends_block->buffer != NULL);

	result = XEnumerate(m_enumerator, m_pending_friends_block->buffer, m_pending_friends_block->buffer_size, NULL, &m_overlapped);
	if (result == ERROR_IO_PENDING)
	{
		m_op_pending = true;
		m_state = &c_panorama_friends::update_enumeration;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("friends: XEnumerate failed to retrieve friends list: 0x%x", result));
		cancel();
	}
}

void c_panorama_friends::update_enumeration(void)
{
	unsigned long friend_count = 0;
	unsigned long result;

	match_assert(THIS_FILE, 246, m_op_pending);
	match_assert(THIS_FILE, 247, m_enumerator != INVALID_HANDLE_VALUE);
	match_assert(THIS_FILE, 248, m_pending_friends_block != NULL);
	match_assert(THIS_FILE, 249, m_pending_friends_block->buffer_size > 0);
	match_assert(THIS_FILE, 250, m_pending_friends_block->buffer != NULL);

	result = XGetOverlappedResult(&m_overlapped, &friend_count, false);
	if (result == ERROR_SUCCESS || result == ERROR_NO_MORE_FILES)
	{
		m_pending_friends_block->friend_count = friend_count;
		enumeration_completed();
	}
	else if (result != ERROR_IO_INCOMPLETE)
	{
		unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);
		if (extended_error == k_xlive_result_no_more_files)
		{
			m_pending_friends_block->friend_count = 0;
			enumeration_completed();
			cancel();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("friends: async failed result=0x%08X, extended_error=0x%08X", result, extended_error));
			cancel();
		}
	}
}

long c_panorama_friends::get_friend_count(void) const
{
	return m_valid ? m_current_friends_block->friend_count : 0;
}

unsigned long c_panorama_friends::count_friends_in_session(s_transport_secure_identifier const *session_id, bool any) const
{
	unsigned long friend_count = 0;
	s_transport_secure_identifier const invalid_session_id = { 0 };

	/* only the first byte is compared, as in the original */
	if (m_valid && csmemcmp(session_id, &invalid_session_id, sizeof(invalid_session_id.data[0])) != 0)
	{
		for (unsigned long friend_index = 0; friend_index < m_current_friends_block->friend_count; friend_index++)
		{
			if (csmemcmp(m_current_friends_block->buffer[friend_index].session_id, session_id, sizeof(*session_id)) == 0)
			{
				friend_count++;
				if (any)
				{
					break;
				}
			}
		}
	}

	return friend_count;
}

bool c_panorama_friends::session_has_friends(s_transport_secure_identifier const *session_id) const
{
	return count_friends_in_session(session_id, true) > 0;
}

unsigned long c_panorama_friends::get_friend_count_in_session(s_transport_secure_identifier const *session_id) const
{
	return count_friends_in_session(session_id, false);
}

bool c_panorama_friends::is_friend(t_xuid const *xuid) const
{
	long friend_index = get_friend_count();

	while (--friend_index >= 0)
	{
		if (*xuid == m_current_friends_block->buffer[friend_index].xuid)
		{
			return true;
		}
	}

	return false;
}

unsigned long c_panorama_friends::get_friend_sessions(s_transport_secure_identifier *session_ids, unsigned long maximum_session_count) const
{
	unsigned long session_count = 0;
	s_transport_secure_identifier const invalid_session_id = { 0 };

	if (m_valid)
	{
		for (unsigned long friend_index = 0; friend_index < m_current_friends_block->friend_count; friend_index++)
		{
			if (friend_index >= maximum_session_count)
			{
				NETWORK_EVENT(_network_event_level_warning, ("friends: not all %u friends returned because input array too small (%u)", m_current_friends_block->friend_count, maximum_session_count));
				break;
			}

			if (csmemcmp(m_current_friends_block->buffer[friend_index].session_id, &invalid_session_id, sizeof(invalid_session_id)) != 0)
			{
				csmemcpy(&session_ids[friend_index], m_current_friends_block->buffer[friend_index].session_id, sizeof(session_ids[friend_index]));
				session_count++;
			}
		}
	}

	return session_count;
}
