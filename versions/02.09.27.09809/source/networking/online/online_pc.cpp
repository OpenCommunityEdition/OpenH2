/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_mute_list_xbox.h"
#include "networking/online/online_nat.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_session_xbox.h"
#include "networking/online/online_statistics_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\online\\online_pc.cpp"

enum
{
	E_FAIL = 0x80004005
};

enum e_country_code
{
	_country_code_none = 0
};

/* ---------- code */

void online_initialize(void)
{
}

void online_dispose(void)
{
}

bool online_logon_task_active_without_error(void)
{
	return false;
}

bool online_logon_task_in_progress(e_online_logon_result *result)
{
	if (result != NULL)
	{
		*result = _online_logon_failed;
	}

	return false;
}

bool online_change_logon_users_task_in_progress(void)
{
	return false;
}

bool online_connection_established(void)
{
	return false;
}

bool online_service_granted(dword service_id)
{
	return false;
}

bool online_get_recommended_message_available(void)
{
	return false;
}

void online_set_recommended_message_available(bool recommended_message_available)
{
}

void online_update(void)
{
}

void online_begin_title_update(void)
{
	match_vassert(THIS_FILE, 95, false, "content update not available on the pc");
}

e_online_nat_type online_get_nat_type(void)
{
	return _online_nat_type_none;
}

bool online_should_use_prerelease_settings(void)
{
	return true;
}

void online_get_title_name_string(
	dword title_id,
	wchar_t *string,
	long length)
{
	usnzprintf(string, length, L"%08lX", title_id);
}

e_online_task_status online_task_get_status(long task_index)
{
	return _online_task_inactive;
}

void online_task_dispose(long task_index)
{
}

void online_task_display_active_tasks(void)
{
	NETWORK_EVENT(_network_event_level_verbose, ("online:task: task display not implemented on pc"));
}

void online_task_set_for_auomtatic_disposal(long task_index)
{
}

long online_enumerate_accounts(
	e_controller_index controller_index,
	_XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS])
{
	return 0;
}

bool online_account_requires_passcode(_XONLINE_USER *account)
{
	return false;
}

byte online_gamepad_button_to_passcode_byte(byte button)
{
	return 0;
}

bool online_get_auto_logon_allowed(void)
{
	return false;
}

long online_logon_one_controller(
	e_controller_index controller_index,
	_XONLINE_USER *player)
{
	return NONE;
}

long online_logon_players(_XONLINE_USER players[k_number_of_controllers])
{
	return NONE;
}

void online_logout(void)
{
}

long online_logout_one_controller(e_controller_index controller_index)
{
	return NONE;
}

e_online_logon_result online_get_logon_task_result(long task_index)
{
	return _online_logon_failed;
}

void online_get_logged_on_users(_XONLINE_USER players[k_number_of_controllers])
{
}

void online_set_mgs_title_friend_state_data(
	s_halo_state_data_wire *user_data_wire,
	s_halo_state_data const *user_data)
{
}

void online_update_player_status(
	e_controller_index controller_index,
	s_transport_secure_identifier const *session_id,
	s_halo_state_data_wire *state_data_wire,
	dword state_flags)
{
}

bool online_notification_retrieve(
	e_controller_index controller_index,
	s_online_notification *notification)
{
	return false;
}

bool online_get_logged_in_player(
	e_controller_index controller_index,
	_XONLINE_USER *online_user)
{
	return false;
}

bool online_search_for_stored_game_invite(_XONLINE_ACCEPTED_GAMEINVITE *stored_invite)
{
	return false;
}

bool online_get_online_user_by_gamertag(
	char const *gamertag,
	_XONLINE_USER *account)
{
	return false;
}

bool online_xuid_voice_banned(s_xuid const *xuid)
{
	return false;
}

bool online_xuid_purchase_banned(s_xuid const *xuid)
{
	return false;
}

bool online_xuid_nickname_banned(s_xuid const *xuid)
{
	return false;
}

bool online_xuid_is_guest_account(s_xuid const *xuid)
{
	return false;
}

short online_xuid_get_guest_account_number(s_xuid const *xuid)
{
	return 0;
}

e_country_code online_xuid_get_country(s_xuid const *xuid)
{
	return _country_code_none;
}

long online_session_search(s_query_parameters const *parameters)
{
	return NONE;
}

void online_sessions_enumerate(
	long search_task_index,
	s_advertised_game_session *const sessions,
	unsigned short *session_count)
{
	*session_count = 0;
}

long online_session_create(s_advertised_game_session const *session)
{
	return NONE;
}

bool online_session_create_complete(
	long session_hosting_task_index,
	s_advertised_game_session *session)
{
	return false;
}

long online_session_update(s_advertised_game_session const *session)
{
	return NONE;
}

bool online_session_update_complete(
	long session_update_task_index,
	bool *out_update_success)
{
	return false;
}

long online_session_dispose(
	s_advertised_game_session const *session,
	bool *out_disposed_session)
{
	match_assert(THIS_FILE, 365, out_disposed_session);
	*out_disposed_session = true;

	return NONE;
}

bool online_session_dispose_has_genuine_failure(long index)
{
	return false;
}

long online_session_find(s_transport_secure_identifier const *session_id)
{
	return NONE;
}

bool online_session_found(
	long task_index,
	s_advertised_game_session *session)
{
	return false;
}

long online_session_find_friends_game_session(_XONLINE_FRIEND const *online_friend)
{
	return NONE;
}

long online_buddylist_startup(e_controller_index controller_index)
{
	return NONE;
}

void online_mutelist_startup(e_controller_index controller_index)
{
}

void online_mutelist_dispose(e_controller_index controller_index)
{
}

void online_mutelist_initialize(e_controller_index controller_index)
{
}

long online_buddylist_enumerate(e_controller_index controller_index)
{
	return NONE;
}

void online_buddylist_dispose(e_controller_index controller_index)
{
}

word online_buddylist_get(
	long task_index,
	_XONLINE_FRIEND *const buddies)
{
	return 0;
}

void online_buddylist_remove(
	e_controller_index controller_index,
	_XONLINE_FRIEND const *old_buddy)
{
}

void online_buddylist_answer_request(
	e_controller_index controller_index,
	_XONLINE_FRIEND const *prospective_buddy,
	e_online_peer_reply reply)
{
}

dword online_buddylist_get_friend_presence_stats_flags(_XONLINE_FRIEND const *buddy)
{
	return 0;
}

void online_buddylist_build_presence_for_friend(
	_XONLINE_FRIEND const *buddy,
	s_online_user_presence *presence)
{
}

dword online_build_presence_flags_from_friend_state(
	dword friend_state,
	dword title_id)
{
	return 0;
}

dword online_build_friend_state_flags_from_presence(dword presence_flags)
{
	return 0;
}

void online_respond_to_buddylist_invitation(
	e_controller_index controller_index,
	_XONLINE_FRIEND const *prospective_buddy,
	e_invitation_response invitation_response)
{
}

void online_cancel_game_invitation(
	e_controller_index controller_index,
	_XONLINE_FRIEND const *buddy)
{
}

void online_respond_to_friend_game_invitation(
	e_controller_index controller_index,
	_XONLINE_FRIEND const *hosting_player,
	e_invitation_response invitation_response)
{
}

bool online_buddylist_friend_playing_same_title(_XONLINE_FRIEND const *buddy)
{
	return false;
}

void online_buddylist_get_friend_current_title_name(
	_XONLINE_FRIEND const *buddy,
	wchar_t *title_name,
	short maximum_title_name_length)
{
	*title_name = L'\0';
}

void online_build_online_user_from_online_friend(
	_XONLINE_USER *online_user,
	_XONLINE_FRIEND const *online_friend)
{
}

void online_build_online_friend_from_online_user(
	_XONLINE_FRIEND *online_friend,
	_XONLINE_USER const *online_user)
{
}

char const *online_get_friend_gamertag(_XONLINE_FRIEND const *buddy)
{
	return NULL;
}

bool online_friend_is_playing_mgs_title(
	_XONLINE_FRIEND const *online_friend,
	s_halo_state_data *out_friend_state_data)
{
	match_assert(THIS_FILE, 557, out_friend_state_data!=NULL);
	csmemset(&out_friend_state_data, 0, sizeof(out_friend_state_data));

	return false;
}

long online_user_get_clans(
	e_controller_index controller,
	s_xuid const *player_xuid)
{
	return NONE;
}

void online_clan_enumerate_for_user(
	long task_index,
	long *count,
	s_xuid *const clan_xuids)
{
	match_assert(THIS_FILE, 577, *count!=NULL);
	*count = 0;
}

void online_clan_get_details(
	long task_index,
	s_xuid const *clan_xuid,
	s_online_clan *clan)
{
}

long online_clan_create(
	e_controller_index controller,
	s_online_clan_data const *clan_data)
{
	return NONE;
}

bool online_clan_creation_complete(
	long task_index,
	bool *succeeded)
{
	return false;
}

long online_clan_delete(
	e_controller_index controller,
	s_xuid const *clan_xuid)
{
	return NONE;
}

long online_clan_update(
	e_controller_index controller,
	s_xuid const *clan_xuid,
	s_online_clan_data const *clan_data)
{
	return NONE;
}

long online_clan_answer_membership_request(
	e_controller_index controller,
	s_xuid const *clan_xuid,
	e_online_peer_reply reply)
{
	return NONE;
}

long online_clan_remove(
	e_controller_index controller,
	s_xuid const *clan_xuid,
	s_xuid const *member_xuid)
{
	return NONE;
}

long online_clan_members_get(
	e_controller_index controller,
	s_xuid const *clan_xuid)
{
	return NONE;
}

void online_clan_members_enumerate(
	long task_index,
	long *count,
	s_xuid *const member_list)
{
	match_assert(THIS_FILE, 648, count!=NULL);
	*count = 0;
}

void online_clan_member_get_details(
	long task_index,
	s_xuid const *member_xuid,
	s_clan_member *member_data)
{
}

long online_clan_member_set_details(
	e_controller_index controller,
	s_xuid const *clan_xuid,
	s_clan_member const *member_data)
{
	return NONE;
}

bool online_clan_member_is_recruit(s_clan_member const *member)
{
	return false;
}

bool online_clan_member_has_sent_recruitment_message(s_clan_member const *member)
{
	return false;
}

void online_clan_member_to_online_user(
	s_clan_member const *member,
	_XONLINE_USER *user)
{
}

void online_clan_member_to_online_friend(
	s_clan_member const *member,
	s_online_user_presence const *member_presence,
	_XONLINE_FRIEND *_friend)
{
}

dword online_clan_build_magical_flags_for_someone_who_sent_us_a_clan_invite(void)
{
	return 0;
}

long online_presence_task_initialize(e_controller_index controller)
{
	return NONE;
}

void online_presence_add_group(
	long task_index,
	dword group_index,
	dword user_count,
	s_xuid const *xuids)
{
}

void online_presence_submit_task(long task_index)
{
}

void online_presence_get_latest(
	long task_index,
	dword group_index,
	dword user_count,
	s_online_user_presence *const presence_data)
{
}

bool online_presence_title_id_is_same(dword title_id)
{
	return false;
}

void online_presence_clear(long task_index)
{
}

void online_mutelist_get(e_controller_index controller_index)
{
}

void online_mutelist_add(
	e_controller_index controller_index,
	_XONLINE_MUTELISTUSER const *player)
{
}

void online_mutelist_remove(
	e_controller_index controller_index,
	_XONLINE_MUTELISTUSER const *player)
{
}

long online_mutelist_get_count(e_controller_index controller_index)
{
	return 0;
}

bool online_mutelist_controller_muting_player(
	e_controller_index controller_index,
	s_xuid const *xuid)
{
	return false;
}

void online_user_feedback(
	e_controller_index controller_index,
	s_xuid const *xuid,
	e_online_player_feedback feedback)
{
}

long online_statsblock_retrieve(
	s_online_stat_spec *const player_stats,
	word player_count)
{
	return NONE;
}

bool online_statsblock_retrieved(
	long task_index,
	s_online_stat_spec *const player_stats,
	word player_count,
	byte *buffer,
	word buffer_size)
{
	return false;
}

long online_statsblock_set(
	s_online_stat_spec *const player_stats,
	word player_count)
{
	return NONE;
}

bool online_statsblock_set_complete(
	long task_index,
	s_online_stat_spec *const player_stats)
{
	return false;
}

bool online_player_stats_reset(
	s_player_identifier const *player_identifier,
	s_leaderboard_identifier const *leaderboard_identifier)
{
	return false;
}

long online_begin_leaderboard_query_absolute_range(
	dword leaderboard_id,
	word player_count,
	word *const statids,
	word stat_count)
{
	return NONE;
}

long online_begin_leaderboard_query_relative_range(
	dword leaderboard_id,
	_XONLINE_STAT_USER const *base_player,
	word player_count,
	word *const statids,
	word stat_count)
{
	return NONE;
}

void online_leaderboard_query_get_results(
	long query_task_index,
	word maximum_player_count,
	_XONLINE_STAT_USER *const players,
	word stat_count,
	s_online_stat *const player_stats,
	word *number_of_returned_players,
	dword *total_players_in_leaderboard)
{
	*number_of_returned_players = 0;
	*total_players_in_leaderboard = 0;
}

bool online_arbitration_create_round_id(s_online_arbitration_round_id *id)
{
	return false;
}

long online_arbitration_register(
	s_transport_secure_identifier const *session_id,
	s_online_arbitration_round_id const *round_id,
	long round_length_seconds,
	bool is_clan_based)
{
	return NONE;
}

long online_arbitration_report(
	s_transport_secure_identifier const *session_id,
	s_online_arbitration_round_id const *round_id,
	long procedure_count,
	s_online_stat_procedure *procedures,
	bool is_host,
	bool voluntarily_quitting)
{
	return NONE;
}

long online_arbitration_extend(
	s_transport_secure_identifier const *session_id,
	s_online_arbitration_round_id const *round_id,
	long round_extension_seconds)
{
	return NONE;
}

bool online_arbitration_extend_is_failure_ignorable(long index)
{
	return false;
}

long online_get_new_logon_task(void)
{
	return NONE;
}

long online_get_new_task(void)
{
	return NONE;
}

void online_task_recycle(long generic_task_index)
{
}

e_online_task_type online_task_get_type(long task_index)
{
	return (e_online_task_type)NONE;
}

char *online_task_type_to_string(e_online_task_type task_type)
{
	return "";
}

long online_task_find_by_type_and_controller(
	e_online_task_type task_type,
	e_controller_index controller_index)
{
	return NONE;
}

long online_task_count_by_type_and_controller(
	e_online_task_type task_type,
	e_controller_index controller_index)
{
	return 0;
}

s_online_task *online_task_get(long task_index)
{
	return NULL;
}

s_online_task *online_task_try_and_get(long task_index)
{
	return NULL;
}

void online_stop_all_tasks(void)
{
}

string_id online_task_get_primary_string_id(long task_index)
{
	return _string_id_empty_string;
}

string_id online_task_get_secondary_string_id(long task_index)
{
	return _string_id_empty_string;
}

dword online_get_latest_hresult(s_online_task *task)
{
	return E_FAIL;
}

long online_continue_task(s_online_task *task)
{
	return E_FAIL;
}

void online_task_process_until_complete(long task_index)
{
}

void online_received_messages_enumerate(
	e_controller_index controller,
	s_message_summary *summaries,
	long *in_out_count)
{
}

bool online_messages_received_from_user(
	e_controller_index controller,
	s_xuid const *user,
	e_player_selection_type selection_type)
{
	return false;
}

bool online_messages_received_from_user_includes_friend_invite(
	e_controller_index controller,
	s_xuid const *user)
{
	return false;
}

bool online_messages_received_from_team(
	e_controller_index controller,
	s_xuid const *team)
{
	return false;
}

void online_received_message_delete(
	e_controller_index controller,
	dword message_id,
	bool block_sender)
{
}

long online_received_message_get_details(
	e_controller_index controller,
	s_message_summary const *summary)
{
	return NONE;
}

bool online_received_message_retrieve_property(
	long details_task,
	e_online_message_property_type property,
	void *buffer,
	dword buffer_size,
	bool *requires_download,
	dword *download_size)
{
	*requires_download = false;
	*download_size = 0;

	return false;
}

long online_received_message_download_attachment(
	long details_task_index,
	e_online_message_property_type property,
	void *buffer,
	dword buffer_size)
{
	return NONE;
}

bool online_received_message_attachment_download_succeeded(
	long download_task_index,
	void **buffer,
	dword *buffer_size,
	dword *total_attachment_size)
{
	return false;
}

bool online_message_is_friend_invite(s_message_summary const *message)
{
	return false;
}

bool online_message_is_game_invite(s_message_summary const *message)
{
	return false;
}

bool online_message_is_clan_recruit(s_message_summary const *message)
{
	return false;
}

bool online_message_is_tournament_reminder(s_message_summary const *message)
{
	return false;
}

bool online_message_is_tournament_game_invite(s_message_summary const *message)
{
	return false;
}

bool online_message_is_system(s_message_summary const *message)
{
	return false;
}

bool online_message_is_title_specific_custom(s_message_summary const *message)
{
	return false;
}

char const *online_message_summary_get_sender_gamertag(s_message_summary const *message)
{
	return "";
}

s_xuid const *online_message_summary_get_sender_xuid(s_message_summary const *message)
{
	return NULL;
}

unsigned __int64 online_message_get_context(s_message_summary const *message)
{
	return 0;
}

c_online_message_send::c_online_message_send(void)
{
}

c_online_message_send::~c_online_message_send(void)
{
}

void c_online_message_send::initialize(void)
{
}

void c_online_message_send::dispose(void)
{
}

void c_online_message_send::attach_text(wchar_t const *text)
{
}

void c_online_message_send::clear_text_attachment(void)
{
}

void c_online_message_send::attach_voice(
	byte const *voice_data,
	long voice_size_in_bytes,
	long voice_duration_in_milliseconds)
{
}

void c_online_message_send::clear_voice_attachment(void)
{
}

void c_online_message_send::set_type(e_online_message_type type)
{
}

long c_online_message_send::send_message_by_gamertag(
	e_controller_index controller_index,
	char const *gamertag)
{
	return NONE;
}

long c_online_message_send::send_message(
	e_controller_index controller_index,
	s_xuid const *recipient_xuids,
	long recipient_count)
{
	return NONE;
}

void online_transport_shutdown(void *unused)
{
}
