#ifndef __ONLINE_TASK_H__
#define __ONLINE_TASK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "memory/data.h"

/* ---------- constants */

enum e_online_task_type
{
	_online_task_unknown_type = 0,
	_online_task_logon,
	_online_task_content_installation,
	_online_task_content_removal,
	_online_task_content_verification,
	_online_task_session_enumeration,
	_online_task_get_accepted_game_invites,
	_online_task_friends_startup,
	_online_task_friends_enumeration,
	_online_task_match_search,
	_online_task_session_create,
	_online_task_session_delete,
	_online_task_session_find_from_id,
	_online_task_session_update,
	_online_task_mutelist_startup,
	_online_task_mutelist_enumeration,
	_online_task_notification_enumerate,
	_online_task_notification_set_user_data,
	_online_task_offering_search_for_new,
	_online_task_offering_cancel,
	_online_task_offering_enumerate,
	_online_task_offering_get_details,
	_online_task_offering_install,
	_online_task_offering_remove,
	_online_task_title_update,
	_online_task_verify_nickname,
	_online_task_stats_get,
	_online_task_stats_set,
	_online_task_stats_reset,
	_online_task_leaderboard_query,
	_online_task_feedback_submission,
	k_number_of_online_task_types
};

/* the bits of s_online_task::flags */
enum e_online_task_flags
{
	_online_task_inactive_bit = 0,
	_online_task_active_bit,
	_online_task_results_available_bit,
	_online_task_complete_bit,
	_online_task_persistent_bit,
	_online_task_automatic_disposal_bit,
	k_number_of_online_task_flags
};

/* what online_task_get_status makes of the flags */
enum e_online_task_status
{
	_online_task_inactive = 0,
	_online_task_in_progress,
	_online_task_results_available,
	_online_task_complete,
	k_number_of_online_task_statuses
};

enum e_online_logon_result
{
	_online_logon_none = 0,
	_online_logon_pending,
	_online_logon_connection_established,
	_online_logon_update_required,
	_online_logon_cannot_access_service,
	_online_logon_connection_lost,
	_online_logon_invalid_user,
	_online_logon_kicked_by_duplicate_logon,
	_online_logon_servers_too_busy,
	_online_logon_service_not_authorized,
	_online_logon_service_temporarily_unavailable,
	_online_logon_failed,
	k_number_of_online_logon_results
};

/* ---------- types */

struct s_online_task
{
	s_datum_header header;
	e_online_task_type type;
	char controller_index;
	word flags;
	void *handle;
	char const *description;
};

#endif // __ONLINE_TASK_H__
