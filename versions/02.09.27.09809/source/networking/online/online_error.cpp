/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "networking/online/online_error.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport_endpoint_set_winsock.h"

/* ---------- types */

struct s_online_error_entry
{
	dword error_code;
	e_ui_error ui_error;
	char const *name;
};

/* ---------- globals */

s_online_error_entry k_online_error_table[] =
{
	{ XONLINE_E_TEAMS_SERVER_BUSY, _ui_error_teams_server_busy, "XONLINE_E_TEAMS_SERVER_BUSY" },
	{ XONLINE_E_TEAMS_TEAM_FULL, _ui_error_teams_team_full, "XONLINE_E_TEAMS_TEAM_FULL" },
	{ XONLINE_E_TEAMS_MEMBER_PENDING, _ui_error_teams_member_pending, "XONLINE_E_TEAMS_MEMBER_PENDING" },
	{ XONLINE_E_TEAMS_TOO_MANY_REQUESTS, _ui_error_teams_too_many_requests, "XONLINE_E_TEAMS_TOO_MANY_REQUESTS" },
	{ XONLINE_E_TEAMS_USER_ALREADY_EXISTS, _ui_error_teams_user_already_exists, "XONLINE_E_TEAMS_USER_ALREADY_EXISTS" },
	{ XONLINE_E_TEAMS_USER_NOT_FOUND, _ui_error_teams_user_not_found, "XONLINE_E_TEAMS_USER_NOT_FOUND" },
	{ XONLINE_E_TEAMS_USER_TEAMS_FULL, _ui_error_teams_user_teams_full, "XONLINE_E_TEAMS_USER_TEAMS_FULL" },
	{ XONLINE_E_TEAMS_NO_TASK, _ui_error_teams_no_task, "XONLINE_E_TEAMS_NO_TASK" },
	{ XONLINE_E_TEAMS_TOO_MANY_TEAMS, _ui_error_teams_too_many_teams, "XONLINE_E_TEAMS_TOO_MANY_TEAMS" },
	{ XONLINE_E_TEAMS_TEAM_ALREADY_EXISTS, _ui_error_teams_team_already_exists, "XONLINE_E_TEAMS_TEAM_ALREADY_EXISTS" },
	{ XONLINE_E_TEAMS_TEAM_NOT_FOUND, _ui_error_teams_team_not_found, "XONLINE_E_TEAMS_TEAM_NOT_FOUND" },
	{ XONLINE_E_TEAMS_INSUFFICIENT_PRIVILEGES, _ui_error_teams_insufficient_privileges, "XONLINE_E_TEAMS_INSUFFICIENT_PRIVILEGES" },
	{ XONLINE_E_TEAMS_NAME_CONTAINS_BAD_WORDS, _ui_error_teams_name_contains_bad_words, "XONLINE_E_TEAMS_NAME_CONTAINS_BAD_WORDS" },
	{ XONLINE_E_TEAMS_DESCRIPTION_CONTAINS_BAD_WORDS, _ui_error_teams_description_contains_bad_words, "XONLINE_E_TEAMS_DESCRIPTION_CONTAINS_BAD_WORDS" },
	{ XONLINE_E_TEAMS_MOTTO_CONTAINS_BAD_WORDS, _ui_error_teams_motto_contains_bad_words, "XONLINE_E_TEAMS_MOTTO_CONTAINS_BAD_WORDS" },
	{ XONLINE_E_TEAMS_URL_CONTAINS_BAD_WORDS, _ui_error_teams_url_contains_bad_words, "XONLINE_E_TEAMS_URL_CONTAINS_BAD_WORDS" },
	{ XONLINE_E_TEAMS_NOT_A_MEMBER, _ui_error_teams_not_a_member, "XONLINE_E_TEAMS_NOT_A_MEMBER" },
	{ XONLINE_E_TEAMS_NO_ADMIN, _ui_error_teams_no_admin, "XONLINE_E_TEAMS_NO_ADMIN" },
	{ XONLINE_E_NOTIFICATION_LIST_FULL, _ui_error_player_list_full, "XONLINE_E_NOTIFICATION_LIST_FULL" },
	{ XONLINE_E_NOTIFICATION_BLOCKED, _ui_error_recipient_has_blocked_you, "XONLINE_E_NOTIFICATION_BLOCKED" },
	{ XONLINE_E_NOTIFICATION_FRIEND_PENDING, _ui_error_friend_pending, "XONLINE_E_NOTIFICATION_FRIEND_PENDING" },
	{ XONLINE_E_NOTIFICATION_TOO_MANY_REQUESTS, _ui_error_too_many_requests, "XONLINE_E_NOTIFICATION_TOO_MANY_REQUESTS" },
	{ XONLINE_E_NOTIFICATION_USER_ALREADY_EXISTS, _ui_error_player_already_in_list, "XONLINE_E_NOTIFICATION_USER_ALREADY_EXISTS" },
	{ XONLINE_E_NOTIFICATION_USER_NOT_FOUND, _ui_error_gamertag_not_found, "XONLINE_E_NOTIFICATION_USER_NOT_FOUND" },
	{ XONLINE_E_NOTIFICATION_OTHER_LIST_FULL, _ui_error_recipient_list_full, "XONLINE_E_NOTIFICATION_OTHER_LIST_FULL" },
	{ XONLINE_E_NOTIFICATION_SELF, _ui_error_cannot_message_self, "XONLINE_E_NOTIFICATION_SELF" },
	{ XONLINE_E_LOGON_NO_NETWORK_CONNECTION, _ui_error_xblive_cannot_access_service, "XONLINE_E_LOGON_NO_NETWORK_CONNECTION" },
	{ XONLINE_E_LOGON_CANNOT_ACCESS_SERVICE, _ui_error_xblive_cannot_access_service, "XONLINE_E_LOGON_CANNOT_ACCESS_SERVICE" },
	{ XONLINE_E_LOGON_UPDATE_REQUIRED, _ui_error_xblive_title_update_required, "XONLINE_E_LOGON_UPDATE_REQUIRED" },
	{ XONLINE_E_LOGON_SERVERS_TOO_BUSY, _ui_error_xblive_servers_too_busy, "XONLINE_E_LOGON_SERVERS_TOO_BUSY" },
	{ XONLINE_E_LOGON_CONNECTION_LOST, _ui_error_xblive_connection_to_xbox_live_lost, "XONLINE_E_LOGON_CONNECTION_LOST" },
	{ XONLINE_E_LOGON_KICKED_BY_DUPLICATE_LOGON, _ui_error_xblive_duplicate_logon, "XONLINE_E_LOGON_KICKED_BY_DUPLICATE_LOGON" },
	{ XONLINE_E_LOGON_INVALID_USER, _ui_error_xblive_invalid_user, "XONLINE_E_LOGON_INVALID_USER" },
	{ XONLINE_E_LOGON_SERVICE_NOT_AUTHORIZED, _ui_error_xblive_user_not_authorized, "XONLINE_E_LOGON_SERVICE_NOT_AUTHORIZED" },
	{ XONLINE_S_LOGON_USER_HAS_MESSAGE, _ui_error_warning_xblive_recommended_messages_available, "XONLINE_S_LOGON_USER_HAS_MESSAGE" },
	{ XONLINE_E_LOGON_USER_ACCOUNT_REQUIRES_MANAGEMENT, _ui_error_xblive_account_management_required, "XONLINE_E_LOGON_USER_ACCOUNT_REQUIRES_MANAGEMENT" },
	{ XONLINE_E_SIGNATURE_BANNED_XBOX, _ui_error_xblive_banned_xbox, "XONLINE_E_SIGNATURE_BANNED_XBOX" },
	{ XONLINE_E_SIGNATURE_BANNED_USER, _ui_error_xblive_banned_user, "XONLINE_E_SIGNATURE_BANNED_USER" },
	{ XONLINE_E_SIGNATURE_BANNED_TITLE, _ui_error_xblive_banned_title, "XONLINE_E_SIGNATURE_BANNED_TITLE" },
	{ XONLINE_E_LOGON_CHANGE_USER_FAILED, _ui_error_xblive_user_not_authorized, "XONLINE_E_LOGON_CHANGE_USER_FAILED" },
};

static char unknown_error_string[256];

/* ---------- public code */

e_ui_error online_error_to_game_error_condition(dword error)
{
	e_ui_error result = _ui_error_live_unknown;

#ifdef _XBOX
	for (unsigned int index = 0; index < NUMBEROF(k_online_error_table); index++)
	{
		if (k_online_error_table[index].error_code == error)
		{
			result = k_online_error_table[index].ui_error;
			break;
		}
	}
#endif // _XBOX

	return result;
}

char const *online_error_get_string(dword hresult)
{
	char const *result = NULL;

#ifdef _XBOX
	for (unsigned int index = 0; index < NUMBEROF(k_online_error_table); index++)
	{
		if (k_online_error_table[index].error_code == hresult)
		{
			result = k_online_error_table[index].name;
			break;
		}
	}

	if ((hresult & 0xFFFF0000) == 0x80070000)
	{
		int winsock_error = hresult & 0xFFFF;
		result = winsock_error_to_string(winsock_error);
	}
#endif // _XBOX

	if (result == NULL)
	{
		csnzprintf(
			unknown_error_string,
			sizeof(unknown_error_string),
			"<unknown %s 0x%08X>",
			((long)hresult >= 0) ? "success" : "error",
			hresult);
		result = unknown_error_string;
	}

	return result;
}
