#ifndef __XSESSION_MANAGER_H__
#define __XSESSION_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_constants.h"
#include "networking/panorama/xlive_interface.h"
#include "networking/session/network_session_virtual_couch.h"

/* ---------- constants */

/* the steps of c_xsession_manager::update_xuids; the assertions show only the first name */
enum e_xuid_update_state
{
	_xuid_update_state_none = 0,
	_xuid_update_state_leave_local,
	_xuid_update_state_leave_remote,
	_xuid_update_state_join_local,
	_xuid_update_state_join_remote,
	k_xuid_update_state_count
};

/* ---------- types */

/* Keeps one online session (an XSESSION) in step with the players of the couch. The assertions and events name the class, session_valid(), busy() and most of what they check; the other names are ours. */
class c_xsession_manager
{
public:
	c_xsession_manager();
	~c_xsession_manager();

	bool session_valid() const;
	bool busy() const;
	bool failed() const;
	s_xsession_info const *get_session_info() const;
	long get_xuids(t_xuid const **xuids) const;
	void update();
	void cancel();
	void create_session(bool uses_live, s_xsession_info const *session_info);
	void end_session();
	void update_xuids(long player_count, unsigned long local_player_mask, t_xuid const *xuids);

private:
	enum e_operation
	{
		_operation_none = 0,
		_operation_create,
		_operation_delete,
		_operation_update_xuids,
		_operation_start,
		_operation_end
	};

	static bool xuid_exists_in_list(t_xuid const *xuid, bool local_player, long player_count, unsigned long local_player_mask, t_xuid const *xuids);
	void operation_complete();
	void create_session_complete();
	void delete_session();
	void delete_session_complete();
	void start_session();
	void start_session_complete();
	void end_session_complete();
	void update_xuids_continue();
	void update_xuids_complete();

	bool m_is_host;
	void *m_session_handle;
	s_xsession_info m_session_info;
	unsigned __int64 m_session_nonce;
	unsigned long m_operation_timestamp;
	bool m_session_valid;
	bool m_operation_failed;
	bool m_uses_live;
	long m_player_count;
	unsigned long m_local_player_mask;
	t_xuid m_xuids[k_network_maximum_players_per_session];
	long m_updating_player_count;
	unsigned long m_updating_local_player_mask;
	t_xuid m_updating_xuids[k_network_maximum_players_per_session];
	long m_xuid_update_state;

	/* what the service reads while an operation is under way */
	union
	{
		struct
		{
			unsigned long user_index;
			int private_slot;
		} m_local_update;

		struct
		{
			unsigned long player_count;
			t_xuid xuids[k_network_maximum_players_per_session];
			int private_slots[k_network_maximum_players_per_session];
		} m_remote_update;
	};

	s_xlive_overlapped m_overlapped;
	long m_operation;
};

#endif // __XSESSION_MANAGER_H__
