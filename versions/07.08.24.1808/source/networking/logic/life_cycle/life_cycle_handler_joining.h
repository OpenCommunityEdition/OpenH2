#ifndef __LIFE_CYCLE_HANDLER_JOINING_H__
#define __LIFE_CYCLE_HANDLER_JOINING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#include "networking/locator/network_locator_search.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/network_logic.h"
#include "networking/session/network_session_parameters_session.h"

/* ---------- forward declarations */

struct s_network_squad_status_data;

/* ---------- types */

class c_life_cycle_state_handler_joining :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	void join_game(
		s_network_squad_status_data const *remote_squad_status,
		long local_player_count,
		s_player_identifier const *local_players,
		wchar_t const *const *local_player_names);
	/* the names of the first and the last parameter are ours; of an invited session only the identifier of its virtual couch is known */
	void join_session(
		bool invited,
		s_transport_secure_identifier const *session_id,
		s_transport_secure_key const *session_key,
		s_transport_secure_address const *host_address,
		s_network_squad_status_data const *remote_squad_status,
		long local_player_count,
		s_player_identifier const *local_players,
		wchar_t const *const *local_player_names,
		bool from_message);
	void join_abort();

	e_life_cycle_join_result get_join_result()
	{
		return m_join_result;
	}

	virtual bool update();
	virtual void enter(c_life_cycle_state_handler *from, long entry_data_size, void *entry_data);
	virtual void exit(c_life_cycle_state_handler *to);
	virtual char const *get_state_string() { return "joining"; }

private:
	void cleanup();
	void check_pre_conditions(bool joining_session);
	void check_remote_pre_conditions(long local_player_count, s_network_squad_status_data const *squad_status);
	void update_find_session();
	void update_migration();
	void request_migration_abort();
	void request_migration_start();
	void update_migration_start();
	void update_migration_joining();
	void update_migration_waiting();
	void update_migration_disbanding();
	void update_squadless_join_initiation();
	void update_squadless_join_completion();
	void update_squadless_join();
	bool initiate_join(bool use_active_squad_membership, bool join_as_group);

	bool m_remote_join_data_valid;
	bool m_find_session_in_progress;
	bool m_joining_via_invite;
	s_network_session_remote_session_join_data m_remote_join_data;
	long m_local_player_count;
	s_player_identifier m_local_players[k_number_of_users];
	wchar_t m_local_player_names[k_number_of_users][32];
	dword m_last_migration_start_request_time;
	bool m_migration_started;
	bool m_join_aborted;
	dword m_last_migration_abort_request_time;
	long m_find_online_friend_task_index;
	long m_query_session_qos_index;
	bool m_join_complete;
	bool m_squadless_join_initiated;
	bool m_session_search_started;
	c_network_locator_search m_session_search;
	dword m_migration_wait_start_time;
	dword m_migration_disband_start_time;
	e_life_cycle_join_result m_join_result;
};

#endif // __LIFE_CYCLE_HANDLER_JOINING_H__
