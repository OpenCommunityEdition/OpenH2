/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/couch/xsession_manager.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- constants */

enum
{
	k_xsession_manager_operation_timeout_msec = 5000,
};

/* the flags of XSessionCreate */
enum
{
	_xsession_create_host = 0x01,
	_xsession_create_uses_presence = 0x02,
	_xsession_create_uses_stats = 0x04,
	_xsession_create_uses_matchmaking = 0x08,
	_xsession_create_uses_peer_network = 0x20,
};

enum
{
	_xlive_context_game_type = 0x800a,
	_xlive_context_game_type_standard = 1,
};

/* properties of the game's own */
enum
{
	_xsession_property_executable_type = 0x10000001,
	_xsession_property_executable_version,
	_xsession_property_compatible_version,
};

/* ---------- macros */

#define THIS_FILE "..\\networking\\couch\\xsession_manager.cpp"

/* ---------- prototypes */

extern "C"
{
	void __stdcall XUserSetContext(unsigned long user_index, unsigned long context_id, unsigned long context_value);
	void __stdcall XUserSetProperty(unsigned long user_index, unsigned long property_id, unsigned long value_size, void const *value);
	unsigned long __stdcall XSessionCreate(unsigned long flags, unsigned long user_index, unsigned long maximum_public_slots, unsigned long maximum_private_slots, unsigned __int64 *session_nonce, s_xsession_info *session_info, s_xlive_overlapped *overlapped, void **session_handle);
	unsigned long __stdcall XSessionStart(void *session_handle, unsigned long flags, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XSessionEnd(void *session_handle, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XSessionDelete(void *session_handle, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XSessionJoinLocal(void *session_handle, unsigned long user_count, unsigned long const *user_indices, int const *private_slots, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XSessionJoinRemote(void *session_handle, unsigned long xuid_count, t_xuid const *xuids, int const *private_slots, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XSessionLeaveLocal(void *session_handle, unsigned long user_count, unsigned long const *user_indices, s_xlive_overlapped *overlapped);
	unsigned long __stdcall XSessionLeaveRemote(void *session_handle, unsigned long xuid_count, t_xuid const *xuids, s_xlive_overlapped *overlapped);
}

/* ---------- public code */

c_xsession_manager::c_xsession_manager()
{
	m_is_host = false;
	m_session_handle = NULL;
	csmemset(&m_session_info, 0, sizeof(m_session_info));
	m_session_nonce = 0;
	m_operation_timestamp = 0;
	m_session_valid = false;
	m_operation_failed = false;
	m_uses_live = false;
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));
	m_operation = _operation_none;
	csmemset(m_xuids, 0, sizeof(m_xuids));
	m_player_count = 0;
	m_local_player_mask = 0;
	m_updating_player_count = 0;
	m_updating_local_player_mask = 0;
	csmemset(m_updating_xuids, 0, sizeof(m_updating_xuids));
	m_xuid_update_state = _xuid_update_state_none;
}

bool c_xsession_manager::session_valid() const
{
	return m_session_valid;
}

bool c_xsession_manager::busy() const
{
	return m_operation != _operation_none;
}

bool c_xsession_manager::failed() const
{
	return m_operation_failed;
}

c_xsession_manager::~c_xsession_manager()
{
	match_assert(THIS_FILE, 41, !session_valid());
	match_assert(THIS_FILE, 42, !busy());
	match_assert(THIS_FILE, 43, m_session_handle==NULL);
}

s_xsession_info const *c_xsession_manager::get_session_info() const
{
	if (!session_valid())
	{
		return NULL;
	}

	return &m_session_info;
}

long c_xsession_manager::get_xuids(
	t_xuid const **xuids) const
{
	if (!session_valid())
	{
		*xuids = NULL;
		return 0;
	}

	*xuids = m_xuids;
	return m_player_count;
}

void c_xsession_manager::update()
{
	if (busy())
	{
		if (xlive_overlapped_is_pending(&m_overlapped))
		{
			if (network_time_since(m_operation_timestamp) > k_xsession_manager_operation_timeout_msec)
			{
				NETWORK_EVENT(_network_event_level_message, ("xsession_manager:completion: overlapped operation timed out after %dms.", k_xsession_manager_operation_timeout_msec));
				cancel();
			}
		}
		else
		{
			unsigned long overlapped_result = 0;
			unsigned long result = XGetOverlappedResult(&m_overlapped, &overlapped_result, false);
			unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);

			if (result != 0)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"xsession_manager:completion: overlapped operation failed. result=0x%08x, overlapped result=0x%08x, extended error=0x%08x",
					result,
					overlapped_result,
					extended_error));
				m_operation_failed = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("xsession_manager:completion: overlapped operation completed successfully."));
			}

			operation_complete();
		}
	}
}

void c_xsession_manager::cancel()
{
	NETWORK_EVENT(_network_event_level_message, ("xsession_manager:cancel: overlapped operation cancelled."));
	match_assert(THIS_FILE, 101, busy());
	XCancelOverlapped(&m_overlapped);
}

void c_xsession_manager::operation_complete()
{
	match_assert(THIS_FILE, 107, busy());

	long operation = m_operation;
	m_operation = _operation_none;

	switch (operation)
	{
	case _operation_create:
		create_session_complete();
		break;
	case _operation_delete:
		delete_session_complete();
		break;
	case _operation_update_xuids:
		update_xuids_complete();
		break;
	case _operation_start:
		start_session_complete();
		break;
	case _operation_end:
		end_session_complete();
		break;
	default:
		match_unreachable(THIS_FILE, 135);
		break;
	}
}

void c_xsession_manager::create_session(
	bool uses_live,
	s_xsession_info const *session_info)
{
	if (session_valid())
	{
		match_assert(THIS_FILE, 146, false);
		return;
	}
	else if (busy())
	{
		match_assert(THIS_FILE, 152, false);
		return;
	}
	else
	{
		m_session_valid = false;
		m_session_nonce = 0;
		m_uses_live = uses_live;
		m_operation_failed = false;
		m_session_handle = NULL;
		csmemset(&m_overlapped, 0, sizeof(m_overlapped));

		if (session_info == NULL)
		{
			m_is_host = true;
			csmemset(&m_session_info, 0, sizeof(m_session_info));
		}
		else
		{
			m_is_host = false;
			m_session_info = *session_info;
		}

		unsigned long flags = m_uses_live ? _xsession_create_uses_peer_network | _xsession_create_uses_presence : _xsession_create_uses_peer_network;

		if (m_is_host)
		{
			flags |= _xsession_create_host;
			if (m_uses_live)
			{
				flags |= _xsession_create_uses_stats | _xsession_create_uses_matchmaking;
			}
		}

		long executable_type;
		long executable_version;
		long compatible_version;

		XUserSetContext(0, _xlive_context_game_type, _xlive_context_game_type_standard);
		network_get_build_identifiers(&executable_type, &executable_version, &compatible_version);
		XUserSetProperty(0, _xsession_property_executable_type, sizeof(executable_type), &executable_type);
		XUserSetProperty(0, _xsession_property_executable_version, sizeof(executable_version), &executable_version);
		XUserSetProperty(0, _xsession_property_compatible_version, sizeof(compatible_version), &compatible_version);

		NETWORK_EVENT(_network_event_level_message, ("xsession_manager:create: creating a new xsession, flags=0x%08x", flags));

		unsigned long result = XSessionCreate(
			flags,
			0,
			k_network_maximum_players_per_session,
			k_network_maximum_players_per_session,
			&m_session_nonce,
			&m_session_info,
			&m_overlapped,
			&m_session_handle);

		if (result == 0)
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:create_session: XSessionCreate succeeded synchronously."));
			create_session_complete();
		}
		else if (result == k_xlive_error_io_pending)
		{
			m_operation = _operation_create;
			m_operation_timestamp = network_time_get();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:create_session: XSessionCreate returned 0x%08x", result));
			m_operation_failed = true;
			create_session_complete();
		}
	}
}

void c_xsession_manager::create_session_complete()
{
	if (!m_operation_failed)
	{
		start_session();
	}
	else
	{
		m_session_handle = NULL;
	}
}

void c_xsession_manager::delete_session()
{
	if (busy())
	{
		match_assert(THIS_FILE, 245, false);
	}
	else
	{
		match_assert(THIS_FILE, 250, !session_valid());

		m_operation_failed = false;
		m_session_valid = false;
		csmemset(&m_overlapped, 0, sizeof(m_overlapped));

		NETWORK_EVENT(_network_event_level_message, ("xsession_manager:delete: deleting xsession"));

		unsigned long result = XSessionDelete(m_session_handle, &m_overlapped);

		if (result == 0)
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:delete_session: XSessionDelete succeeded synchronously."));
			delete_session_complete();
		}
		else if (result == k_xlive_error_io_pending)
		{
			m_operation = _operation_delete;
			m_operation_timestamp = network_time_get();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:delete_session: XSessionDelete returned 0x%08x", result));
			m_operation_failed = true;
			delete_session_complete();
		}
	}
}

void c_xsession_manager::delete_session_complete()
{
	if (m_session_handle != NULL)
	{
		XCloseHandle(m_session_handle);
		m_session_handle = NULL;
	}
}

void c_xsession_manager::start_session()
{
	if (busy())
	{
		match_assert(THIS_FILE, 290, false);
	}
	else
	{
		unsigned long flags = 0;

		m_operation_failed = false;
		csmemset(&m_overlapped, 0, sizeof(m_overlapped));

		NETWORK_EVENT(_network_event_level_message, ("xsession_manager:start: starting a new xsession, flags=0x%08x", flags));

		unsigned long result = XSessionStart(m_session_handle, flags, &m_overlapped);

		if (result == 0)
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:start_session: XSessionStart succeeded synchronously."));
			start_session_complete();
		}
		else if (result == k_xlive_error_io_pending)
		{
			m_operation = _operation_start;
			m_operation_timestamp = network_time_get();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:start_session: XSessionStart returned 0x%08x", result));
			m_operation_failed = true;
			start_session_complete();
		}
	}
}

void c_xsession_manager::start_session_complete()
{
	m_session_valid = true;
	m_player_count = 0;
	m_local_player_mask = 0;
	csmemset(m_xuids, 0, sizeof(m_xuids));
}

void c_xsession_manager::end_session()
{
	if (busy())
	{
		match_assert(THIS_FILE, 332, false);
		return;
	}
	else if (!session_valid())
	{
		match_assert(THIS_FILE, 338, false);
		return;
	}
	else
	{
		m_operation_failed = false;
		m_session_valid = false;
		csmemset(&m_overlapped, 0, sizeof(m_overlapped));

		NETWORK_EVENT(_network_event_level_message, ("xsession_manager:end: ending xsession"));

		unsigned long result = XSessionEnd(m_session_handle, &m_overlapped);

		if (result == 0)
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:end_session: XSessionEnd succeeded synchronously."));
			end_session_complete();
		}
		else if (result == k_xlive_error_io_pending)
		{
			m_operation = _operation_end;
			m_operation_timestamp = network_time_get();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:end_session: XSessionEnd returned 0x%08x", result));
			m_operation_failed = true;
			end_session_complete();
		}
	}
}

void c_xsession_manager::end_session_complete()
{
	delete_session();
}

void c_xsession_manager::update_xuids(
	long player_count,
	unsigned long local_player_mask,
	t_xuid const *xuids)
{
	if (!session_valid())
	{
		match_assert(THIS_FILE, 392, false);
		return;
	}
	else if (busy())
	{
		match_assert(THIS_FILE, 398, false);
		return;
	}
	else
	{
		match_assert(THIS_FILE, 402, m_xuid_update_state==_xuid_update_state_none);
		match_assert(THIS_FILE, 403, m_updating_player_count==0);
		match_assert(THIS_FILE, 404, player_count>=0 && player_count<=_countof(m_updating_xuids));

		m_updating_player_count = player_count;
		m_updating_local_player_mask = local_player_mask;

		for (long player_index = 0; player_index < player_count; player_index++)
		{
			m_updating_xuids[player_index] = xuids[player_index];
		}

		m_xuid_update_state = _xuid_update_state_leave_local;
		update_xuids_continue();
	}
}

void c_xsession_manager::update_xuids_continue()
{
	while (!busy())
	{
		switch (m_xuid_update_state)
		{
		case _xuid_update_state_none:
		{
			m_player_count = m_updating_player_count;
			m_local_player_mask = m_updating_local_player_mask;
			csmemset(m_xuids, 0, sizeof(m_xuids));

			for (long player_index = 0; player_index < m_player_count; player_index++)
			{
				m_xuids[player_index] = m_updating_xuids[player_index];
			}

			m_updating_player_count = 0;
			m_updating_local_player_mask = 0;
			csmemset(m_updating_xuids, 0, sizeof(m_updating_xuids));
			return;
		}

		case _xuid_update_state_leave_local:
		{
			for (long player_index = 0; player_index < m_player_count; player_index++)
			{
				if (TEST_BIT(m_local_player_mask, player_index) &&
					!xuid_exists_in_list(&m_xuids[player_index], true, m_updating_player_count, m_updating_local_player_mask, m_updating_xuids))
				{
					m_local_update.user_index = 0;
					m_operation_failed = false;
					csmemset(&m_overlapped, 0, sizeof(m_overlapped));

					NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: calling XSessionLeaveLocal"));

					unsigned long result = XSessionLeaveLocal(m_session_handle, 1, &m_local_update.user_index, &m_overlapped);

					if (result == 0)
					{
						NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveLocal succeeded synchronously"));
					}
					else if (result == k_xlive_error_io_pending)
					{
						m_operation = _operation_update_xuids;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveLocal failed synchronously, 0x%08x", result));
					}

					break;
				}
			}

			if (!busy())
			{
				m_xuid_update_state = _xuid_update_state_leave_remote;
			}
			break;
		}

		case _xuid_update_state_leave_remote:
		{
			m_remote_update.player_count = 0;
			csmemset(m_remote_update.xuids, 0, sizeof(m_remote_update.xuids));

			for (long player_index = 0; player_index < m_player_count; player_index++)
			{
				if (!TEST_BIT(m_local_player_mask, player_index) &&
					!xuid_exists_in_list(&m_xuids[player_index], false, m_updating_player_count, m_updating_local_player_mask, m_updating_xuids))
				{
					m_remote_update.xuids[m_remote_update.player_count] = m_xuids[player_index];
					m_remote_update.player_count++;
				}
			}

			if ((long)m_remote_update.player_count > 0)
			{
				m_operation_failed = false;
				csmemset(&m_overlapped, 0, sizeof(m_overlapped));

				NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: calling XSessionLeaveRemote with %d XUIDs", m_remote_update.player_count));

				unsigned long result = XSessionLeaveRemote(m_session_handle, m_remote_update.player_count, m_remote_update.xuids, &m_overlapped);

				if (result == 0)
				{
					NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveRemote succeeded synchronously"));
				}
				else if (result == k_xlive_error_io_pending)
				{
					m_operation = _operation_update_xuids;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveRemote failed synchronously, 0x%08x", result));
				}
			}

			if (!busy())
			{
				m_xuid_update_state = _xuid_update_state_join_local;
			}
			break;
		}

		case _xuid_update_state_join_local:
		{
			for (long player_index = 0; player_index < m_updating_player_count; player_index++)
			{
				if (TEST_BIT(m_updating_local_player_mask, player_index) &&
					!xuid_exists_in_list(&m_updating_xuids[player_index], true, m_player_count, m_local_player_mask, m_xuids))
				{
					m_local_update.user_index = 0;
					m_local_update.private_slot = false;
					m_operation_failed = false;
					csmemset(&m_overlapped, 0, sizeof(m_overlapped));

					NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: calling XSessionJoinLocal"));

					unsigned long result = XSessionJoinLocal(m_session_handle, 1, &m_local_update.user_index, &m_local_update.private_slot, &m_overlapped);

					if (result == 0)
					{
						NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionJoinLocal succeeded synchronously"));
					}
					else if (result == k_xlive_error_io_pending)
					{
						m_operation = _operation_update_xuids;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionJoinLocal failed synchronously, 0x%08x", result));
					}

					break;
				}
			}

			if (!busy())
			{
				m_xuid_update_state = _xuid_update_state_join_remote;
			}
			break;
		}

		case _xuid_update_state_join_remote:
		{
			m_remote_update.player_count = 0;
			csmemset(m_remote_update.xuids, 0, sizeof(m_remote_update.xuids));
			csmemset(m_remote_update.private_slots, 0, sizeof(m_remote_update.private_slots));

			for (long player_index = 0; player_index < m_updating_player_count; player_index++)
			{
				if (!TEST_BIT(m_updating_local_player_mask, player_index) &&
					!xuid_exists_in_list(&m_updating_xuids[player_index], false, m_player_count, m_local_player_mask, m_xuids))
				{
					m_remote_update.xuids[m_remote_update.player_count] = m_updating_xuids[player_index];
					m_remote_update.private_slots[m_remote_update.player_count] = false;
					m_remote_update.player_count++;
				}
			}

			if ((long)m_remote_update.player_count > 0)
			{
				m_operation_failed = false;
				csmemset(&m_overlapped, 0, sizeof(m_overlapped));

				NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: calling XSessionJoinRemote with %d XUIDs", m_remote_update.player_count));

				unsigned long result = XSessionJoinRemote(m_session_handle, m_remote_update.player_count, m_remote_update.xuids, m_remote_update.private_slots, &m_overlapped);

				/* the original says "leave" in both of these */
				if (result == 0)
				{
					NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveRemote succeeded synchronously"));
				}
				else if (result == k_xlive_error_io_pending)
				{
					m_operation = _operation_update_xuids;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveRemote failed synchronously, 0x%08x", result));
				}
			}

			if (!busy())
			{
				m_xuid_update_state = _xuid_update_state_none;
			}
			break;
		}

		default:
			match_unreachable(THIS_FILE, 617);
			break;
		}
	}
}

void c_xsession_manager::update_xuids_complete()
{
	switch (m_xuid_update_state)
	{
	case _xuid_update_state_leave_local:
		m_xuid_update_state = _xuid_update_state_leave_remote;
		if (m_operation_failed)
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveLocal failed asynchronously"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveLocal succeeded asynchronously"));
		}
		break;

	case _xuid_update_state_leave_remote:
		m_xuid_update_state = _xuid_update_state_join_local;
		if (m_operation_failed)
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveRemote failed asynchronously"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionLeaveRemote succeeded asynchronously"));
		}
		break;

	case _xuid_update_state_join_local:
		m_xuid_update_state = _xuid_update_state_join_remote;
		if (m_operation_failed)
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionJoinLocal failed asynchronously"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionJoinLocal succeeded asynchronously"));
		}
		break;

	case _xuid_update_state_join_remote:
		m_xuid_update_state = _xuid_update_state_none;
		if (m_operation_failed)
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionJoinRemote failed asynchronously"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("xsession_manager:xuids: XSessionJoinRemote succeeded asynchronously"));
		}
		break;

	default:
		match_unreachable(THIS_FILE, 675);
		break;
	}

	update_xuids_continue();
}

/* ---------- private code */

bool c_xsession_manager::xuid_exists_in_list(
	t_xuid const *xuid,
	bool local_player,
	long player_count,
	unsigned long local_player_mask,
	t_xuid const *xuids)
{
	for (long player_index = 0; player_index < player_count; player_index++)
	{
		if (TEST_BIT(local_player_mask, player_index) == local_player && csmemcmp(xuid, &xuids[player_index], sizeof(*xuid)) == 0)
		{
			return true;
		}
	}

	return false;
}
