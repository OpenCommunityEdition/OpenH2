/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_clan_xbox.cpp"

enum
{
	k_maximum_clans_per_player = 8,
	k_maximum_clan_members = 100
};

enum
{
	_clan_member_flag_sent_recruitment_message_bit = 0,
	_clan_member_flag_is_recruit_bit = 2
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XOnlineTeamEnumerateByUserXUID(
		dword user_index,
		s_xuid user_xuid,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineTeamEnumerateGetResults(
		void *task_handle,
		long *team_count,
		s_xuid team_xuids[]);
	long __stdcall XOnlineTeamGetDetails(
		void *task_handle,
		s_xuid team_xuid,
		s_online_clan *team);
	long __stdcall XOnlineTeamCreate(
		dword user_index,
		s_online_clan_data const *team_data,
		s_clan_member_properties const *leader_properties,
		dword max_members,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineTeamCreateGetResults(
		void *task_handle,
		s_online_clan *team);
	long __stdcall XOnlineTeamDelete(
		dword user_index,
		s_xuid team_xuid,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineTeamSetProperties(
		dword user_index,
		s_xuid team_xuid,
		s_online_clan_data const *team_data,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineTeamMemberAnswerRecruit(
		dword user_index,
		s_xuid team_xuid,
		dword answer,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineTeamMemberRemove(
		dword user_index,
		s_xuid team_xuid,
		s_xuid member_xuid,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineTeamMembersEnumerate(
		dword user_index,
		s_xuid team_xuid,
		dword flags,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineTeamMembersEnumerateGetResults(
		void *task_handle,
		long *member_count,
		s_xuid member_xuids[]);
	long __stdcall XOnlineTeamMemberGetDetails(
		void *task_handle,
		s_xuid member_xuid,
		s_clan_member *member);
	long __stdcall XOnlineTeamMemberSetProperties(
		dword user_index,
		s_xuid team_xuid,
		s_xuid member_xuid,
		s_clan_member_properties const *properties,
		void *work_event,
		void **task_handle);
}

/* ---------- public code */

long online_user_get_clans(e_controller_index controller, s_xuid const *player_xuid)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 33, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 34, player_xuid!=NULL);

	if (online_task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamEnumerateByUserXUID", 38);
		long result = XOnlineTeamEnumerateByUserXUID(controller, *player_xuid, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_clans_enumerate, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:clan: XOnlineTeamEnumerateByUserXUID task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamEnumerateByUserXUID() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}

	return task_index;
}

void online_clan_enumerate_for_user(long task_index, long *count, s_xuid *const clan_xuids)
{
	s_online_task *enumeration_task = online_task_try_and_get(task_index);
	long temp_count = 0;

	match_assert(THIS_FILE, 69, count!=NULL);
	match_assert(THIS_FILE, 70, *count>=k_maximum_clans_per_player);
	match_assert(THIS_FILE, 71, clan_xuids!=NULL);

	if (enumeration_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 76, enumeration_task->type==_online_task_clans_enumerate);

		if (online_task_get_status(task_index) == _online_task_partial_results_available ||
			online_task_get_status(task_index) == _online_task_complete_success)
		{
			temp_count = *count;

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamEnumerateGetResults", 83);
			long result = XOnlineTeamEnumerateGetResults(enumeration_task->handle, &temp_count, clan_xuids);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamEnumerateGetResults() failed w/ error 0x%08lX", result));
			}
		}
	}

	*count = temp_count;
}

void online_clan_get_details(long task_index, s_xuid const *clan_xuid, s_online_clan *clan)
{
	s_online_task *enumeration_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 110, clan_xuid!=NULL);
	match_assert(THIS_FILE, 111, clan!=NULL);

	csmemset(clan, 0, sizeof(s_online_clan));

	if (enumeration_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 118, enumeration_task->type==_online_task_clans_enumerate);

		if (online_task_get_status(task_index) == _online_task_partial_results_available ||
			online_task_get_status(task_index) == _online_task_complete_success)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamGetDetails", 123);
			long result = XOnlineTeamGetDetails(enumeration_task->handle, *clan_xuid, clan);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamGetDetails() failed w/ error 0x%08lX", result));
			}
		}
	}
}

long online_clan_create(e_controller_index controller, s_online_clan_data const *clan_data)
{
	long task_index = online_get_new_task();
	long result;
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 150, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 151, clan_data!=NULL);

	if (online_task != NULL)
	{
		s_clan_member_properties leader_properties;
		leader_properties.privileges = 0xffffffff;
		leader_properties.data_size = 0;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamCreate", 162);
		result = XOnlineTeamCreate(controller, clan_data, &leader_properties, k_maximum_clan_members, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_clan_create, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:clan: XOnlineTeamCreate task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamCreate() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}

	return task_index;
}

bool online_clan_creation_complete(long task_index, bool *succeeded)
{
	s_online_task *creation_task = online_task_try_and_get(task_index);
	bool is_complete = false;
	bool success = false;
	long result;

	match_assert(THIS_FILE, 198, succeeded!=NULL);

	if (creation_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 203, creation_task->type==_online_task_clan_create);

		if (online_task_get_status(task_index) == _online_task_complete_success)
		{
			s_online_clan created_clan;

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamCreateGetResults", 209);
			result = XOnlineTeamCreateGetResults(creation_task->handle, &created_clan);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamCreateGetResults() failed w/ error 0x%08lX", result));
			}

			is_complete = true;
		}
	}
	else
	{
		is_complete = true;
	}

	if (is_complete)
	{
		*succeeded = success;
	}

	return is_complete;
}

long online_clan_delete(e_controller_index controller, s_xuid const *clan_xuid)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 246, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 247, clan_xuid!=NULL);

	if (online_task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamDelete", 251);
		long result = XOnlineTeamDelete(controller, *clan_xuid, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_clan_delete, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:clan: XOnlineTeamDelete task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamDelete() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}

	return task_index;
}

long online_clan_update(e_controller_index controller, s_xuid const *clan_xuid, s_online_clan_data const *clan_data)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 282, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 283, clan_xuid!=NULL);
	match_assert(THIS_FILE, 284, clan_data!=NULL);

	if (online_task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamSetProperties", 288);
		long result = XOnlineTeamSetProperties(controller, *clan_xuid, clan_data, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_clan_update, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:clan: XOnlineTeamSetProperties task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamSetProperties() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}

	return task_index;
}

long online_clan_answer_membership_request(e_controller_index controller, s_xuid const *clan_xuid, e_online_peer_reply reply)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 323, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 324, clan_xuid!=NULL);

	if (online_task != NULL)
	{
		dword answer;
		switch (reply)
		{
		case _online_peer_reply_no:
			answer = XONLINE_PEER_ANSWER_NO;
			break;
		case _online_peer_reply_yes:
			answer = XONLINE_PEER_ANSWER_YES;
			break;
		case _online_peer_reply_never:
			answer = XONLINE_PEER_ANSWER_NEVER;
			break;
		default:
			match_unreachable(THIS_FILE, 335);
			break;
		}

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamMemberAnswerRecruit", 338);
		long result = XOnlineTeamMemberAnswerRecruit(controller, *clan_xuid, answer, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_clan_answer_recruit, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:clan: XOnlineTeamMemberAnswerRecruit succeeded for controller #%d", controller));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamMemberAnswerRecruit() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}

	return task_index;
}

long online_clan_remove(e_controller_index controller, s_xuid const *clan_xuid, s_xuid const *member_xuid)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 370, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 371, clan_xuid!=NULL);
	match_assert(THIS_FILE, 372, member_xuid!=NULL);

	if (online_task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamMemberRemove", 376);
		long result = XOnlineTeamMemberRemove(controller, *clan_xuid, *member_xuid, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_clan_member_remove, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:clan: XOnlineTeamMemberRemove task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamMemberRemove() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}

	return task_index;
}

long online_clan_members_get(e_controller_index controller, s_xuid const *clan_xuid)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);
	dword flags = 1;

	match_assert(THIS_FILE, 411, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 412, clan_xuid!=NULL);

	if (online_task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamMembersEnumerate", 416);
		long result = XOnlineTeamMembersEnumerate(controller, *clan_xuid, flags, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_clan_members_enumerate, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:clan: XOnlineTeamMembersEnumerate task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamMembersEnumerate() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}

	return task_index;
}

void online_clan_members_enumerate(long task_index, long *count, s_xuid *const member_list)
{
	s_online_task *enumeration_task = online_task_try_and_get(task_index);
	long temp_count = 0;

	match_assert(THIS_FILE, 451, count!=NULL);
	match_assert(THIS_FILE, 452, *count>0);
	match_assert(THIS_FILE, 453, member_list!=NULL);

	if (enumeration_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 458, enumeration_task->type==_online_task_clan_members_enumerate);

		if (online_task_get_status(task_index) == _online_task_complete_success)
		{
			temp_count = *count;

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamMembersEnumerateGetResults", 464);
			long result = XOnlineTeamMembersEnumerateGetResults(enumeration_task->handle, &temp_count, member_list);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamMembersEnumerateGetResults() failed w/ error 0x%08lX", result));
			}
		}
	}

	*count = temp_count;
}

void online_clan_member_get_details(long task_index, s_xuid const *member_xuid, s_clan_member *member_data)
{
	s_online_task *enumeration_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 491, member_xuid!=NULL);
	match_assert(THIS_FILE, 492, member_data!=NULL);

	csmemset(member_data, 0, sizeof(s_clan_member));

	if (enumeration_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 499, enumeration_task->type==_online_task_clan_members_enumerate);

		if (online_task_get_status(task_index) == _online_task_complete_success)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamMemberGetDetails", 503);
			long result = XOnlineTeamMemberGetDetails(enumeration_task->handle, *member_xuid, member_data);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				dword privileges = member_data->properties.privileges;

				if (TEST_BIT(privileges, _clan_privilege_delete_bit) &&
					TEST_BIT(privileges, _clan_privilege_modify_data_bit) &&
					TEST_BIT(privileges, _clan_privilege_modify_member_permissions_bit) &&
					TEST_BIT(privileges, _clan_privilege_delete_member_bit) &&
					TEST_BIT(privileges, _clan_privilege_recruit_members_bit))
				{
					member_data->properties.privilege_level = _game_clan_privilege_level_overlord;
				}
				else if (TEST_BIT(privileges, _clan_privilege_modify_member_permissions_bit) &&
					TEST_BIT(privileges, _clan_privilege_delete_member_bit) &&
					TEST_BIT(privileges, _clan_privilege_recruit_members_bit))
				{
					member_data->properties.privilege_level = _game_clan_privilege_level_staff;
				}
				else if (TEST_BIT(privileges, _clan_privilege_recruit_members_bit))
				{
					member_data->properties.privilege_level = _game_clan_privilege_level_member;
				}
				else
				{
					member_data->properties.privilege_level = _game_clan_privilege_level_recruit;
				}
			}
			else
			{
				csmemset(member_data, 0, sizeof(s_clan_member));

				NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamMemberGetDetails() failed w/ error 0x%08lX", result));
			}
		}
	}
}

long online_clan_member_set_details(e_controller_index controller, s_xuid const *clan_xuid, s_clan_member const *member_data)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 559, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 560, clan_xuid!=NULL);
	match_assert(THIS_FILE, 561, member_data!=NULL);

	if (online_task != NULL)
	{
		s_clan_member_properties properties;

		csmemcpy(&properties, &member_data->properties, sizeof(s_clan_member_properties));
		properties.privileges = 0;

		switch (member_data->properties.privilege_level)
		{
		case _game_clan_privilege_level_overlord:
			properties.privileges = 0xffffffff;
			break;
		case _game_clan_privilege_level_staff:
			properties.privileges |= FLAG(_clan_privilege_modify_member_permissions_bit);
			properties.privileges |= FLAG(_clan_privilege_delete_member_bit);
		case _game_clan_privilege_level_member:
			properties.privileges |= FLAG(_clan_privilege_recruit_members_bit);
		case _game_clan_privilege_level_recruit:
			break;
		default:
			match_unreachable(THIS_FILE, 586);
			break;
		}

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamMemberSetProperties", 589);
		long result = XOnlineTeamMemberSetProperties(controller, *clan_xuid, member_data->xuid, &properties, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_clan_member_change_properties, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:clan: XOnlineTeamMemberSetProperties task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamMemberSetProperties() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}

	return task_index;
}

bool online_clan_member_is_recruit(s_clan_member const *member)
{
	match_assert(THIS_FILE, 620, member!=NULL);

	return (member->flags & FLAG(_clan_member_flag_is_recruit_bit)) ? true : false;
}

bool online_clan_member_has_sent_recruitment_message(s_clan_member const *member)
{
	match_assert(THIS_FILE, 628, member!=NULL);

	return (member->flags & FLAG(_clan_member_flag_sent_recruitment_message_bit)) ? true : false;
}

void online_clan_member_to_online_user(s_clan_member const *member, _XONLINE_USER *user)
{
	match_assert(THIS_FILE, 637, member!=NULL);
	match_assert(THIS_FILE, 638, user!=NULL);

	/* an original bug: this clears the size of the pointer only */
	csmemset(user, 0, sizeof(user));
	csmemcpy(&user->xuid, &member->xuid, sizeof(s_xuid));
	csstrnzcpy(user->szGamertag, member->gamertag, XONLINE_GAMERTAG_SIZE);
}

void online_clan_member_to_online_friend(
	s_clan_member const *member,
	s_online_user_presence const *member_presence,
	_XONLINE_FRIEND *_friend)
{
	match_assert(THIS_FILE, 652, member!=NULL);
	match_assert(THIS_FILE, 653, member_presence!=NULL);
	match_assert(THIS_FILE, 654, _friend!=NULL);

	csmemset(_friend, 0, sizeof(_XONLINE_FRIEND));
	csmemcpy(&_friend->xuid, &member->xuid, sizeof(s_xuid));
	csstrnzcpy(_friend->szGamertag, member->gamertag, XONLINE_GAMERTAG_SIZE);
	_friend->dwFriendState = online_build_friend_state_flags_from_presence(member_presence->flags);
	csmemcpy(&_friend->sessionID, &member_presence->session_id, sizeof(_friend->sessionID));
	_friend->dwTitleID = member_presence->title_id;
}

dword online_clan_build_magical_flags_for_someone_who_sent_us_a_clan_invite(void)
{
	return FLAG(_clan_member_flag_sent_recruitment_message_bit);
}
