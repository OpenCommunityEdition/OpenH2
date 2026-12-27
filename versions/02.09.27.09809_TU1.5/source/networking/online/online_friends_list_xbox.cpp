/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "interface/screens/generic_online_task_process.h"
#include "interface/user_interface.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_error.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport_security.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_friends_list_xbox.cpp"

enum
{
	XONLINE_REQUEST_NO = 0,
	XONLINE_REQUEST_YES = 1,
	XONLINE_REQUEST_BLOCK = 2
};

enum
{
	XONLINE_GAMEINVITE_NO = 0,
	XONLINE_GAMEINVITE_YES = 1,
	XONLINE_GAMEINVITE_REMOVE = 2
};

enum
{
	XONLINE_FEEDBACK_NEG_NICKNAME = 0,
	XONLINE_FEEDBACK_NEG_GAMEPLAY = 1,
	XONLINE_FEEDBACK_NEG_SCREAMING = 2,
	XONLINE_FEEDBACK_NEG_HARASSMENT = 3,
	XONLINE_FEEDBACK_NEG_LEWDNESS = 4,
	XONLINE_FEEDBACK_POS_ATTITUDE = 5,
	XONLINE_FEEDBACK_POS_SESSION = 6,
	XONLINE_FEEDBACK_NEG_MESSAGE_INAPPROPRIATE = 10,
	XONLINE_FEEDBACK_NEG_MESSAGE_SPAM = 11,
	XONLINE_FEEDBACK_NEG_TEAM_NAME = 12
};

/* ---------- types */

struct s_game_invite_info
{
	s_xuid host_xuid;
	char gamertag[XONLINE_GAMERTAG_SIZE];
	dword title_id;
	s_transport_secure_identifier session_id;
	s_file_time invite_time;
};

/* XOnlineGameInviteAnswer takes one record beginning with the host identifier. */
typedef char t_game_invite_info_layout[
	sizeof(s_game_invite_info) == 0x30 &&
	offsetof(s_game_invite_info, gamertag) == 0xC &&
	offsetof(s_game_invite_info, title_id) == 0x1C &&
	offsetof(s_game_invite_info, session_id) == 0x20 &&
	offsetof(s_game_invite_info, invite_time) == 0x28 ? 1 : -1];

/* ---------- prototypes */

dword online_build_presence_flags_from_friend_state(dword friend_state, dword title_id);

extern "C"
{
	dword __stdcall XGetLanguage(void);
	long __stdcall XOnlineFriendsStartup(void *hWorkEvent, void **phTask);
	long __stdcall XOnlineFriendsEnumerate(dword dwUserIndex, void *hWorkEvent, void **phTask);
	word __stdcall XOnlineFriendsGetLatest(dword dwUserIndex, dword dwMaxFriends, _XONLINE_FRIEND *pFriendList);
	long __stdcall XOnlineFriendsRemove(dword dwUserIndex, _XONLINE_FRIEND const *pFriend);
	long __stdcall XOnlineFriendsAnswerRequest(dword dwUserIndex, _XONLINE_FRIEND const *pFriend, dword dwAnswer);
	long __stdcall XOnlineFriendsRevokeGameInvite(dword dwUserIndex, s_transport_secure_identifier session_id, dword dwFriendCount, _XONLINE_FRIEND const *pFriends);
	long __stdcall XOnlineFriendsAnswerGameInvite(dword dwUserIndex, _XONLINE_FRIEND const *pFriend, dword dwAnswer);
	long __stdcall XOnlineGameInviteAnswer(dword dwUserIndex, s_game_invite_info const *pGameInviteAnswerInfo, dword dwAnswer, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineFriendsGetTitleName(dword dwTitleID, dword dwLanguage, dword dwMaxTitleNameLength, wchar_t *pwszTitleName);
	int __stdcall XOnlineTitleIdIsSamePublisher(dword dwTitleID);
	long __stdcall XOnlineFeedbackSend(dword dwUserIndex, s_xuid xuidTarget, dword dwFeedbackType, void *pParams, void *hWorkEvent, void **phTask);
}

/* ---------- public code */

long online_buddylist_startup(e_controller_index controller_index)
{
	s_online_task *task = NULL;
	long online_task_index = online_task_find_by_type_and_controller(_online_task_friends_startup, k_any_controller);

	if (online_task_index != NONE)
	{
		task = online_task_get(online_task_index);

		if (task != NULL)
		{
			if (TEST_BIT(task->flags, _online_task_complete_bit) || TEST_BIT(task->flags, _online_task_failed_bit))
			{
				online_task_recycle(online_task_index);
				task = online_task_get(online_task_index);
			}
			else
			{
				task = NULL;
			}
		}
		else
		{
			match_assert(THIS_FILE, 51, task!=NULL);
		}
	}
	else
	{
		online_task_index = online_get_new_task();
		if (online_task_index != NONE)
		{
			task = online_task_get(online_task_index);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: failed to allocate task resources for XOnlineFriendsStartup() task"));
		}
	}

	if (task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsStartup", 70);
		long result = XOnlineFriendsStartup(NULL, &task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(task, _online_task_friends_startup, FLAG(_online_task_active_bit), k_any_controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineFriendsStartup() task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsStartup() task failed w/ error 0x%08lX for controller [#%d]", result, controller_index));

			online_task_dispose(online_task_index);
			online_task_index = NONE;
		}
	}

	return online_task_index;
}

long online_buddylist_enumerate(e_controller_index controller_index)
{
	long online_task_index = online_get_new_task();
	s_online_task *enumeration_task = online_task_try_and_get(online_task_index);

	match_assert(THIS_FILE, 101, controller_index<k_number_of_controllers);

	if (enumeration_task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsEnumerate", 107);
		long result = XOnlineFriendsEnumerate(controller_index, NULL, &enumeration_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(enumeration_task, _online_task_friends_enumeration, FLAG(_online_task_active_bit), controller_index);

			NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineFriendsEnumerate task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsEnumerate() failed w/ error 0x%08lX", result));

			online_task_dispose(online_task_index);
			online_task_index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:friends: failed to allocate task resources for XOnlineFriendsEnumerate"));
	}

	return online_task_index;
}

word online_buddylist_get(long task_index, _XONLINE_FRIEND *const buddies)
{
	s_online_task *enumeration_task = online_task_try_and_get(task_index);
	word buddy_count = 0;

	match_assert(THIS_FILE, 142, buddies!=NULL);

	if (enumeration_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 147, enumeration_task->type==_online_task_friends_enumeration);
		match_assert(THIS_FILE, 148, enumeration_task->controller_index<k_number_of_controllers);

		if (online_task_get_status(task_index) == _online_task_partial_results_available ||
			online_task_get_status(task_index) == _online_task_complete_success)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsGetLatest", 153);
			buddy_count = XOnlineFriendsGetLatest(enumeration_task->controller_index, MAX_FRIENDS, buddies);
			xbox_memory_consumer_end();
		}
	}

	return buddy_count;
}

void online_buddylist_remove(e_controller_index controller_index, _XONLINE_FRIEND const *old_buddy)
{
	_XONLINE_FRIEND buddy;

	match_assert(THIS_FILE, 173, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 174, old_buddy!=NULL);

	csmemcpy(&buddy, old_buddy, sizeof(_XONLINE_FRIEND));
	buddy.dwFriendState &= XONLINE_FRIENDSTATE_FLAG_RECEIVEDREQUEST;

	if (online_connection_established())
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsRemove", 183);
		long result = XOnlineFriendsRemove(controller_index, &buddy);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineFriendsRemove succeeded for controller #%d, friend= '%s'", controller_index, buddy.szGamertag));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsRequest() failed w/ error 0x%08lX", result));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendRequest() not called because we are not connected to Live"));
	}
}

void online_buddylist_answer_request(e_controller_index controller_index, _XONLINE_FRIEND const *prospective_buddy, e_online_peer_reply reply)
{
	_XONLINE_FRIEND buddy;
	dword answer;

	match_assert(THIS_FILE, 214, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 215, prospective_buddy!=NULL);

	csmemcpy(&buddy, prospective_buddy, sizeof(_XONLINE_FRIEND));
	buddy.dwFriendState &= XONLINE_FRIENDSTATE_FLAG_RECEIVEDREQUEST;

	switch (reply)
	{
	case _online_peer_reply_no:
		answer = XONLINE_REQUEST_NO;
		break;

	case _online_peer_reply_yes:
		answer = XONLINE_REQUEST_YES;
		break;

	case _online_peer_reply_never:
		answer = XONLINE_REQUEST_BLOCK;
		break;

	default:
		match_unreachable(THIS_FILE, 227);
		break;
	}

	if (online_connection_established())
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsAnswerRequest", 232);
		long result = XOnlineFriendsAnswerRequest(controller_index, &buddy, answer);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineFriendsAnswerRequest succeeded for controller #%d", controller_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsAnswerRequest() failed w/ error 0x%08lX", result));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsAnswerRequest() not called because we are not connected to Live"));
	}
}

dword online_buddylist_get_friend_presence_stats_flags(_XONLINE_FRIEND const *buddy)
{
	dword flags;

	match_assert(THIS_FILE, 259, buddy!=NULL);

	flags = online_build_presence_flags_from_friend_state(buddy->dwFriendState, buddy->dwTitleID);

	return flags;
}

void online_buddylist_build_presence_for_friend(_XONLINE_FRIEND const *buddy, s_online_user_presence *presence)
{
	match_assert(THIS_FILE, 269, buddy!=NULL);
	match_assert(THIS_FILE, 270, presence!=NULL);

	csmemcpy(&presence->xuid, &buddy->xuid, sizeof(s_xuid));
	presence->flags = online_buddylist_get_friend_presence_stats_flags(buddy);
	csmemcpy(&presence->session_id, &buddy->sessionID, sizeof(presence->session_id));
	presence->title_id = buddy->dwTitleID;
	presence->state_data_size = 0;
}

dword online_build_presence_flags_from_friend_state(dword friend_state, dword title_id)
{
	dword result = 0;
	bool same_title = false;

	if (friend_state & XONLINE_FRIENDSTATE_FLAG_ONLINE)
	{
		same_title = online_presence_title_id_is_same(title_id);
		SET_FLAG(result, _online_presence_online_bit, true);
	}

	if (friend_state & XONLINE_FRIENDSTATE_FLAG_JOINABLE)
	{
		SET_FLAG(result, _online_presence_joinable_bit, true);
	}

	if (friend_state & XONLINE_FRIENDSTATE_FLAG_RECEIVEDREQUEST)
	{
		SET_FLAG(result, _online_presence_received_friend_request_bit, true);
	}

	if (friend_state & XONLINE_FRIENDSTATE_FLAG_SENTREQUEST)
	{
		SET_FLAG(result, _online_presence_sent_friend_request_bit, true);
	}

	if (friend_state & XONLINE_FRIENDSTATE_FLAG_PLAYING)
	{
		SET_FLAG(result, _online_presence_playing_bit, true);
	}

	if (friend_state & XONLINE_FRIENDSTATE_FLAG_RECEIVEDINVITE)
	{
		SET_FLAG(result, _online_presence_received_game_invite_bit, true);
		SET_FLAG(result, _online_presence_received_game_invite_same_title_bit, same_title);
	}

	if ((friend_state & XONLINE_FRIENDSTATE_FLAG_SENTINVITE) &&
		!(friend_state & XONLINE_FRIENDSTATE_FLAG_INVITEREJECTED))
	{
		SET_FLAG(result, _online_presence_sent_game_invite_bit, true);
	}

	if (friend_state & XONLINE_FRIENDSTATE_FLAG_VOICE)
	{
		SET_FLAG(result, _online_presence_voice_bit, true);
	}

	return result;
}

dword online_build_friend_state_flags_from_presence(dword presence_flags)
{
	dword result = 0;

	if (TEST_BIT(presence_flags, _online_presence_online_bit))
	{
		result |= XONLINE_FRIENDSTATE_FLAG_ONLINE;
	}

	if (TEST_BIT(presence_flags, _online_presence_joinable_bit))
	{
		result |= XONLINE_FRIENDSTATE_FLAG_JOINABLE;
	}

	if (TEST_BIT(presence_flags, _online_presence_received_friend_request_bit) ||
		TEST_BIT(presence_flags, _online_presence_received_clan_request_bit))
	{
		result |= XONLINE_FRIENDSTATE_FLAG_RECEIVEDREQUEST;
	}

	if (TEST_BIT(presence_flags, _online_presence_sent_friend_request_bit))
	{
		result |= XONLINE_FRIENDSTATE_FLAG_SENTREQUEST;
	}

	if (TEST_BIT(presence_flags, _online_presence_playing_bit))
	{
		result |= XONLINE_FRIENDSTATE_FLAG_PLAYING;
	}

	if (TEST_BIT(presence_flags, _online_presence_received_game_invite_bit))
	{
		result |= XONLINE_FRIENDSTATE_FLAG_RECEIVEDINVITE;
	}

	if (TEST_BIT(presence_flags, _online_presence_sent_game_invite_bit))
	{
		result |= XONLINE_FRIENDSTATE_FLAG_SENTINVITE;
	}

	if (TEST_BIT(presence_flags, _online_presence_voice_bit))
	{
		result |= XONLINE_FRIENDSTATE_FLAG_VOICE;
	}

	return result;
}

void online_respond_to_buddylist_invitation(e_controller_index controller_index, _XONLINE_FRIEND const *prospective_buddy, e_invitation_response invitation_response)
{
	dword responses[3] = { XONLINE_REQUEST_YES, XONLINE_REQUEST_NO, XONLINE_REQUEST_BLOCK };

	match_assert(THIS_FILE, 408, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 409, prospective_buddy!=NULL);
	match_assert(THIS_FILE, 410, invitation_response<NUMBEROF(responses));

	if (online_connection_established())
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsAnswerRequest", 414);
		long result = XOnlineFriendsAnswerRequest(controller_index, prospective_buddy, responses[invitation_response]);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineFriendsAnswerRequest succeeded for controller #%d, friend= '%s'", controller_index, prospective_buddy->szGamertag));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsAnswerRequest() failed w/ error 0x%08lX", result));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsAnswerRequest() not called because we are not connected to Live"));
	}
}

void online_cancel_game_invitation(e_controller_index controller_index, _XONLINE_FRIEND const *buddy)
{
	if (online_connection_established())
	{
		s_transport_secure_identifier session_id = *network_squad_session_get_gateway_session_id();

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsRevokeGameInvite", 446);
		long result = XOnlineFriendsRevokeGameInvite(controller_index, session_id, 1, buddy);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineFriendsRevokeGameInvite succeeded for controller #%d", controller_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsRevokeGameInvite() failed w/ error %s", online_error_get_string(result)));
		}
	}
}

void online_respond_to_friend_game_invitation(e_controller_index controller_index, _XONLINE_FRIEND const *hosting_player, e_invitation_response invitation_response)
{
	dword response[3] = { XONLINE_GAMEINVITE_YES, XONLINE_GAMEINVITE_NO, XONLINE_GAMEINVITE_REMOVE };

	match_assert(THIS_FILE, 475, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 476, hosting_player!=NULL);
	match_assert(THIS_FILE, 477, invitation_response<NUMBEROF(response));

	if (online_connection_established())
	{
		if (hosting_player->dwFriendState & XONLINE_FRIENDSTATE_FLAG_RECEIVEDINVITE)
		{
			if (hosting_player->dwFriendState & XONLINE_FRIENDSTATE_FLAG_ONLINE)
			{
				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsAnswerGameInvite", 485);
				long result = XOnlineFriendsAnswerGameInvite(controller_index, hosting_player, response[invitation_response]);
				xbox_memory_consumer_end();

				if (result >= 0)
				{
					NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineFriendsAnswerGameInvite succeeded for controller #%d", controller_index));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsAnswerGameInvite() failed w/ error %s", online_error_get_string(result)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:friends: online_respond_to_friend_game_invitation() failed because XONLINE_FRIENDSTATE_FLAG_ONLINE not set"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: online_respond_to_friend_game_invitation() failed because XONLINE_FRIENDSTATE_FLAG_RECEIVEDINVITE not set"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsAnswerGameInvite() not called because we are not connected to Live"));
	}
}

void online_respond_to_game_invitation(e_controller_index controller_index, _XONLINE_FRIEND const *hosting_player, e_invitation_response invitation_response)
{
	dword response[3] = { XONLINE_PEER_ANSWER_YES, XONLINE_PEER_ANSWER_NO, XONLINE_PEER_ANSWER_NEVER };

	match_assert(THIS_FILE, 532, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 533, hosting_player!=NULL);
	match_assert(THIS_FILE, 534, invitation_response<NUMBEROF(response));

	if (online_connection_established())
	{
		long online_task_index = online_get_new_task();
		s_online_task *task = online_task_try_and_get(online_task_index);
		long result;

		if (task != NULL)
		{
			s_game_invite_info invite_info;

			invite_info.title_id = hosting_player->dwTitleID;
			invite_info.invite_time = hosting_player->gameinviteTime;
			invite_info.session_id = hosting_player->sessionID;
			strncpy_debug(invite_info.gamertag, hosting_player->szGamertag, sizeof(invite_info.gamertag));
			invite_info.host_xuid = hosting_player->xuid;

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGameInviteAnswer", 552);
			result = XOnlineGameInviteAnswer(controller_index, &invite_info, response[invitation_response], NULL, &task->handle);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineGameInviteAnswer succeeded for controller #%d", controller_index));

				online_task_setup(task, _online_task_message_game_invite_answer, FLAG(_online_task_active_bit), controller_index);
				user_interface_display_task_progress_dialog(online_task_index, controller_index, online_generic_task_update_function, NULL, NULL);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineGameInviteAnswer() failed w/ error 0x%08lX", result));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: failed to allocate task resources for XOnlineGameInviteAnswer"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineGameInviteAnswer() not called because we are not connected to Live"));
	}
}

bool online_buddylist_friend_playing_same_title(_XONLINE_FRIEND const *buddy)
{
	match_assert(THIS_FILE, 596, buddy!=NULL);

	return online_presence_title_id_is_same(buddy->dwTitleID);
}

void online_buddylist_get_friend_current_title_name(_XONLINE_FRIEND const *buddy, wchar_t *title_name, short maximum_title_name_length)
{
	match_assert(THIS_FILE, 608, buddy!=NULL);
	match_assert(THIS_FILE, 609, title_name!=NULL);
	match_assert(THIS_FILE, 610, maximum_title_name_length>0);

	title_name[0] = 0;

	dword flags = online_buddylist_get_friend_presence_stats_flags(buddy);
	if (TEST_BIT(flags, _online_presence_online_bit))
	{
		if (online_connection_established())
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsGetTitleName", 618);
			long result = XOnlineFriendsGetTitleName(buddy->dwTitleID, XGetLanguage(), maximum_title_name_length, title_name);
			xbox_memory_consumer_end();

			if (result < 0)
			{
				NETWORK_EVENT(_network_event_level_warning, ("online:friends: XOnlineFriendsGetTitleName() failed for friend '%s'", buddy->szGamertag));

				title_name[0] = 0;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsGetTitleName() not called because we are not connected to Live"));
		}
	}
}

void online_build_online_user_from_online_friend(_XONLINE_USER *online_user, _XONLINE_FRIEND const *online_friend)
{
	match_assert(THIS_FILE, 644, online_user!=NULL);
	match_assert(THIS_FILE, 645, online_friend!=NULL);

	csmemset(online_user, 0, sizeof(_XONLINE_USER));
	csmemcpy(&online_user->xuid, &online_friend->xuid, sizeof(s_xuid));
	csstrnzcpy(online_user->szGamertag, online_friend->szGamertag, sizeof(online_user->szGamertag));
}

void online_build_online_friend_from_online_user(_XONLINE_FRIEND *online_friend, _XONLINE_USER const *online_user)
{
	match_assert(THIS_FILE, 662, online_friend!=NULL);
	match_assert(THIS_FILE, 663, online_user!=NULL);

	csmemset(online_friend, 0, sizeof(_XONLINE_FRIEND));
	csmemcpy(&online_friend->xuid, &online_user->xuid, sizeof(s_xuid));
	csstrnzcpy(online_friend->szGamertag, online_user->szGamertag, sizeof(online_friend->szGamertag));
}

char const *online_get_friend_gamertag(_XONLINE_FRIEND const *buddy)
{
	match_assert(THIS_FILE, 681, buddy!=NULL);

	return buddy->szGamertag;
}

bool online_friend_is_playing_mgs_title(_XONLINE_FRIEND const *online_friend, s_halo_state_data *out_friend_state_data)
{
	bool is_playing_mgs_title = false;

	match_assert(THIS_FILE, 695, online_friend!=NULL);
	match_assert(THIS_FILE, 696, out_friend_state_data!=NULL);

	csmemset(out_friend_state_data, 0, sizeof(s_halo_state_data));

	dword flags = online_buddylist_get_friend_presence_stats_flags(online_friend);
	if (TEST_BIT(flags, _online_presence_online_bit))
	{
		long same_publisher;

		if (online_connection_established())
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTitleIdIsSamePublisher", 709);
			same_publisher = XOnlineTitleIdIsSamePublisher(online_friend->dwTitleID);
			xbox_memory_consumer_end();
		}
		else
		{
			same_publisher = 0;
		}

		if (same_publisher && online_friend->StateDataSize >= (long)sizeof(s_halo_state_data_wire))
		{
			dword magic = k_halo_state_data_magic;

			if (csmemcmp(online_friend->StateData, &magic, sizeof(word)) == 0)
			{
				short value;
				byte state_byte;
				byte time_byte;

				is_playing_mgs_title = true;

				time_byte = online_friend->StateData[2];
				if (time_byte >= 0 && time_byte <= 59)
				{
					value = time_byte + 1;
					out_friend_state_data->elapsed_time = value;
				}
				else if (time_byte >= 60 && time_byte <= 83)
				{
					value = time_byte - 59;
					out_friend_state_data->elapsed_time = value * 5 + 60;
				}
				else if (time_byte >= 84 && time_byte <= 125)
				{
					value = time_byte - 83;
					out_friend_state_data->elapsed_time = value * 10 + 180;
				}
				else if (time_byte == 126)
				{
					out_friend_state_data->elapsed_time = 600;
				}
				else if (time_byte >= 127 && time_byte <= 186)
				{
					value = time_byte - 126;
					out_friend_state_data->remaining_time = value;
				}
				else if (time_byte >= 187 && time_byte <= 210)
				{
					value = time_byte - 186;
					out_friend_state_data->remaining_time = value * 5 + 60;
				}
				else if (time_byte >= 211 && time_byte <= 252)
				{
					value = time_byte - 210;
					out_friend_state_data->remaining_time = value * 10 + 180;
				}
				else
				{
					out_friend_state_data->remaining_time = 600;
				}

				state_byte = online_friend->StateData[3];
				if (state_byte & FLAG(_halo_state_data_in_game_bit))
				{
					if (state_byte & FLAG(_halo_state_data_multiplayer_bit))
					{
						out_friend_state_data->player_state = _mgs_player_state_multiplayer_game;
					}
					else
					{
						out_friend_state_data->player_state = _mgs_player_state_solo_game;
					}
				}
				else if (state_byte & FLAG(_halo_state_data_menu_activity_low_bit))
				{
					if (state_byte & FLAG(_halo_state_data_menu_activity_high_bit))
					{
						out_friend_state_data->player_state = _mgs_player_state_searching_for_games;
					}
					else
					{
						out_friend_state_data->player_state = _mgs_player_state_downloading;
					}
				}
				else if (state_byte & FLAG(_halo_state_data_menu_activity_high_bit))
				{
					out_friend_state_data->player_state = _mgs_player_state_replay;
				}
				else
				{
					out_friend_state_data->player_state = _mgs_player_state_in_menu;
				}

				if (online_friend->StateDataSize == (long)sizeof(s_halo_state_data_wire))
				{
					dword const *packed = (dword const *)online_friend->StateData;
					out_friend_state_data->party_state = (e_party_state)((*packed >> 28) & 0x3);
					out_friend_state_data->game_state = (e_game_state)((*packed >> 30) & 0x3);
				}
			}
		}
	}

	return is_playing_mgs_title;
}

void online_user_feedback(e_controller_index controller_index, s_xuid const *xuid, e_online_player_feedback feedback)
{
	dword feedback_types[k_number_of_online_feedback_types] =
	{
		XONLINE_FEEDBACK_POS_ATTITUDE,
		XONLINE_FEEDBACK_POS_SESSION,
		XONLINE_FEEDBACK_NEG_NICKNAME,
		XONLINE_FEEDBACK_NEG_GAMEPLAY,
		XONLINE_FEEDBACK_NEG_SCREAMING,
		XONLINE_FEEDBACK_NEG_HARASSMENT,
		XONLINE_FEEDBACK_NEG_LEWDNESS,
		XONLINE_FEEDBACK_NEG_TEAM_NAME,
		XONLINE_FEEDBACK_NEG_MESSAGE_SPAM,
		XONLINE_FEEDBACK_NEG_MESSAGE_INAPPROPRIATE,
	};

	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 866, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 867, xuid!=NULL);
	match_assert(THIS_FILE, 868, feedback<k_number_of_online_feedback_types);

	if (online_task != NULL)
	{
		dword params;
		csmemset(&params, 0, sizeof(params));

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFeedbackSend", 877);
		long result = XOnlineFeedbackSend(controller_index, *xuid, feedback_types[feedback], &params, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_feedback_submission, FLAG(_online_task_active_bit) | FLAG(_online_task_automatic_disposal_bit), controller_index);

			NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineFeedbackSend successful for controller #%d", controller_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFeedbackSend() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:friends: failed to allocate task resources for XOnlineFeedbackSend"));
	}
}
