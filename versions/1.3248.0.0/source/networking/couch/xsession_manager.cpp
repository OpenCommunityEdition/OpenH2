#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\couch\\xsession_manager.cpp"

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

c_xsession_manager::~c_xsession_manager()
{
	match_assert(THIS_FILE, 41, !session_valid());
	match_assert(THIS_FILE, 42, !busy());
	match_assert(THIS_FILE, 43, m_session_handle==NULL);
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

void c_xsession_manager::delete_session_complete()
{
	if (m_session_handle != NULL)
	{
		XCloseHandle(m_session_handle);
		m_session_handle = NULL;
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
		match_unreachable(THIS_FILE, 586);
		break;
	}

	update_xuids_continue();
}
