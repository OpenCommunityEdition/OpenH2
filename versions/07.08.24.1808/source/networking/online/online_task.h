#ifndef __ONLINE_TASK_H__
#define __ONLINE_TASK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "memory/data.h"

/* ---------- constants */

#define ONLINE_TASK_H "e:\\h2v\\main\\source\\networking\\online\\online_task.h"

enum e_online_task_type
{
	_online_task_logon = 0,
	_online_task_change_logon_users,
	_online_task_friends_startup,
	_online_task_friends_enumeration,
	_online_task_friends_invite,
	_online_task_friends_invite_by_gamertag,
	_online_task_match_search,
	_online_task_session_create,
	_online_task_session_delete,
	_online_task_session_find_from_id,
	_online_task_session_update,
	_online_task_mutelist_startup,
	_online_task_mutelist_enumeration,
	_online_task_offering_search_for_new,
	_online_task_offering_enumerate,
	_online_task_offering_get_details,
	_online_task_offering_install,
	_online_task_offering_remove,
	_online_task_stats_get,
	_online_task_stats_set,
	_online_task_stats_reset,
	_online_task_leaderboard_query,
	_online_task_feedback_submission,
	_online_task_clans_enumerate,
	_online_task_clan_create,
	_online_task_clan_delete,
	_online_task_clan_update,
	_online_task_clan_member_recuit,
	_online_task_clan_member_recruit_by_gamertag,
	_online_task_clan_answer_recruit,
	_online_task_clan_member_change_properties,
	_online_task_clan_member_remove,
	_online_task_clan_members_enumerate,
	_online_task_presence,
	_online_task_message_delete,
	_online_task_message_send,
	_online_task_message_game_invite_send,
	_online_task_message_game_invite_answer,
	_online_task_message_details_retrieve,
	_online_task_message_attachment_download,
	_online_task_query_search,
	_online_task_network_storage_upload_buffer,
	_online_task_network_storage_download_buffer,
	_online_task_network_storage_upload_package,
	_online_task_network_storage_download_package,
	_online_task_string_verify,
	k_number_of_online_task_types
};

/* the bits of s_online_task::flags */
enum e_online_task_flags
{
	_online_task_active_bit = 0,
	_online_task_partial_results_bit,
	_online_task_complete_bit,
	_online_task_automatic_disposal_bit,
	_online_task_pending_disposal_bit,
	_online_task_failed_bit,
	_online_task_recommended_messages_bit,
	k_number_of_online_task_flags
};

/* what online_task_get_status makes of the flags */
enum e_online_task_status
{
	_online_task_in_progress = 0,
	_online_task_partial_results_available,
	_online_task_complete_success,
	_online_task_complete_failure,
	_online_task_inactive,
	_online_task_invalid,
	k_number_of_online_task_statuses
};

enum e_online_logon_result
{
	_online_logon_pending = 0,
	_online_logon_connection_established,
	_online_logon_account_requires_management,
	_online_logon_update_required,
	_online_logon_cannot_access_service,
	_online_logon_connection_lost,
	_online_logon_invalid_user,
	_online_logon_kicked_by_duplicate_logon,
	_online_logon_servers_too_busy,
	_online_logon_no_network_connection,
	_online_logon_failed,
	k_number_of_online_logon_results
};

/* the worst result of the users of a logon */
enum e_online_logon_user_result
{
	_online_logon_user_ok = 0,
	_online_logon_user_has_message,
	_online_logon_user_account_requires_management,
	k_number_of_online_logon_user_results
};

/* ---------- types */

struct s_online_task
{
	s_datum_header header;
	word flags;
	e_online_task_type type;
	e_controller_index controller_index;
	void *handle;
	dword allocated_time;
	dword accessed_time;
	e_online_logon_result logon_result;
};

/* ---------- inline code */

inline void online_task_setup(s_online_task *task, e_online_task_type task_type, word flags, e_controller_index controller_index)
{
	match_assert(ONLINE_TASK_H, 187, task!=NULL);

	task->flags = flags;
	task->type = task_type;
	task->controller_index = controller_index;
}

#endif // __ONLINE_TASK_H__
