/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/online.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\online\\online_pc.cpp"

enum e_online_notification_type
{
	_online_notification_none = 0
};

/* ---------- forward declarations */

enum e_invitation_response;
enum e_online_player_feedback;
struct s_advertised_game_session;
struct s_online_friend;
struct s_online_mute;
struct s_online_offering_details;
struct s_online_offering_info;
struct s_online_offering_parameters;
struct s_online_stat;
struct s_online_stat_spec;
struct s_online_stat_user;
struct s_stored_game_invite;

/* ---------- code */

void online_initialize(void)
{
}

void online_dispose(void)
{
}

void online_update(void)
{
}

void online_begin_title_update(void)
{
	match_vassert(THIS_FILE, 42, false, "content update not available on the pc");
}

e_online_task_status online_task_get_status(long task_index)
{
	return _online_task_inactive;
}

void online_task_dispose(long task_index)
{
}

word online_enumerate_accounts(char controller_index, s_online_user accounts[])
{
	return 0;
}

bool online_account_requires_passcode(s_online_user *account)
{
	return false;
}

byte online_gamepad_button_to_passcode_byte(byte button)
{
	return 0;
}

void online_set_pin_for_user(char controller_index, byte pin[])
{
}

long online_logon_players(s_online_user players[k_number_of_controllers])
{
	return NONE;
}

e_online_logon_result online_get_player_logon_results(long task_index)
{
	return _online_logon_cannot_access_service;
}

void online_logout_players(long task_index)
{
}

void online_update_player_status(char controller_index, dword flags)
{
}

e_online_notification_type online_notification_retrieve(char controller_index)
{
	return _online_notification_none;
}

bool online_get_logged_in_player(char controller_index, s_online_user *online_user)
{
	return false;
}

bool online_search_for_stored_game_invite(s_stored_game_invite *stored_invite)
{
	return false;
}

long online_session_search(void)
{
	return NONE;
}

void online_sessions_enumerate(long search_task_index, s_advertised_game_session sessions[], word *session_count)
{
	*session_count = 0;
}

long online_session_create(s_advertised_game_session const *session)
{
	return NONE;
}

bool online_session_create_complete(long task_index, s_advertised_game_session const *session)
{
	return false;
}

void online_session_update(s_advertised_game_session const *session)
{
}

void online_session_dispose(s_advertised_game_session const *session)
{
}

long online_session_find(s_transport_secure_identifier const *session_id)
{
	return NONE;
}

bool online_session_found(long task_index, s_advertised_game_session *session)
{
	return false;
}

long online_buddylist_enumerate(char controller_index)
{
	return NONE;
}

word online_buddylist_get(long task_index, s_online_friend buddies[])
{
	return 0;
}

void online_buddylist_invite_into_game(char controller_index, s_transport_secure_identifier const *session_id, s_online_friend buddies[], word buddy_count)
{
}

void online_buddylist_befriend(char controller_index, s_online_user const *new_buddy)
{
}

void online_buddylist_remove(char controller_index, s_online_friend const *old_buddy)
{
}

void online_respond_to_buddylist_invitation(char controller_index, s_online_friend const *prospective_buddy, e_invitation_response invitation_response)
{
}

void online_respond_to_game_invitation(char controller_index, s_online_friend const *hosting_player, e_invitation_response invitation_response)
{
}

long online_mutelist_get(char controller_index, s_online_mute players[], dword *player_count)
{
	*player_count = 0;

	return NONE;
}

void online_mutelist_add(char controller_index, s_online_mute const *player)
{
}

void online_mutelist_remove(char controller_index, s_online_mute const *player)
{
}

void online_user_feedback(char controller_index, s_online_user const *user, e_online_player_feedback feedback)
{
}

long online_statsblock_retrieve(s_online_stat_spec player_stats[], word player_count)
{
	return NONE;
}

bool online_statsblock_retrieved(long task_index, s_online_stat_spec player_stats[], word player_count, byte *buffer, word buffer_size)
{
	return false;
}

void online_statsblock_set(s_online_stat_spec player_stats[], word player_count)
{
}

void online_player_stats_reset(s_online_stat_user const *player, dword leaderboard_id)
{
}

long online_begin_leaderboard_query_absolute_range(dword leaderboard_id, word player_count, word statids[], word stat_count)
{
	return NONE;
}

long online_begin_leaderboard_query_relative_range(dword leaderboard_id, s_online_stat_user const *base_player, word player_count, word statids[], word stat_count)
{
	return 0;
}

void online_leaderboard_query_get_results(long query_task_index, word maximum_player_count, s_online_stat_user players[], word stat_count, s_online_stat player_stats[], word *returned_player_count, dword *leaderboard_size)
{
	*returned_player_count = 0;
	*leaderboard_size = 0;
}

long online_content_search_for_new_content(dword offering_types)
{
	return NONE;
}

bool online_content_new_content_is_available(long task_index)
{
	return false;
}

long online_content_enumerate_initialize(char controller_index, s_online_offering_parameters const *parameters)
{
	return NONE;
}

void online_content_enumeration_begin(long task_index)
{
}

bool online_content_enumerate_get_next_result(long task_index, s_online_offering_info *offering)
{
	return false;
}

void online_content_enumeration_end(long task_index)
{
}

long online_content_begin_details_retrieval(char controller_index, s_online_offering_info const *offering)
{
	return NONE;
}

void online_content_get_details(long task_index, s_online_offering_details *details)
{
}

long online_content_begin_download(unsigned __int64 offering_id)
{
	return NONE;
}

real online_content_download_get_progress(long task_index)
{
	return 0.0f;
}

void online_content_cancel(char controller_index, unsigned __int64 offering_id)
{
}
