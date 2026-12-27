/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_error.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport_security.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_messaging_xbox.cpp"

enum
{
	k_chatter_message_expire_minutes = 14 * 24 * 60
};

enum
{
	E_FAIL = 0x80004005
};

enum
{
	XONLINE_PROP_VOICE_DATA_CODEC_WMAVOICE_V90 = 1
};

enum
{
	XONLINE_MSG_PROP_VOICE_DATA = 0x09C1,
	XONLINE_MSG_PROP_VOICE_DATA_CODEC = 0x03C2,
	XONLINE_MSG_PROP_VOICE_DATA_DURATION = 0x04C3,
	XONLINE_MSG_PROP_TEXT = 0x06C4,
	XONLINE_MSG_PROP_TEXT_LANGUAGE = 0x04C5,
	XONLINE_MSG_PROP_SESSION_ID = 0x0581,
	XONLINE_MSG_PROP_TEAM_NAME = 0x0681,
	XONLINE_MSG_PROP_SYSTEM_TEXT = 0x0B81,
	XONLINE_MSG_PROP_COMP_DATASET = 0x0481,
	XONLINE_MSG_PROP_COMP_NAME = 0x0682,
	XONLINE_MSG_PROP_COMP_START = 0x0783,
	XONLINE_MSG_PROP_COMP_ROUND = 0x0384,
	XONLINE_MSG_PROP_COMP_OPPONENT = 0x0B85,
	XONLINE_MSG_PROP_COMP_ADMIN = 0x0586,
	XONLINE_MSG_PROP_COMP_REG_CLOSE = 0x0787,
	XONLINE_MSG_PROP_COMP_PRIVATE_SLOTS = 0x0388,
	XONLINE_MSG_PROP_COMP_PUBLIC_SLOTS = 0x0389,
	XONLINE_MSG_PROP_COMP_UNITS = 0x038A,
	XONLINE_MSG_PROP_COMP_INTERVAL = 0x038B,
	XONLINE_MSG_PROP_COMP_DAYMASK = 0x038C,
	XONLINE_MSG_PROP_COMP_DESCRIPTION = 0x068D,
	XONLINE_MSG_PROP_COMP_URL = 0x068E,
	XONLINE_MSG_PROP_COMP_EVENT_ID = 0x0590,
	XONLINE_MSG_PROP_COMP_EVENT_START = 0x0791
};

/* ---------- macros */

#define INVALID_HANDLE_VALUE ((void *)-1)

/* ---------- types */

typedef unsigned __int64 qword;

struct _XONLINE_MSG_SUMMARY
{
	s_xuid xuidSender;
	byte bMsgType;
	unsigned __int64 qwMessageContext;
	s_file_time ftSentTime;
	dword dwMessageID;
	dword dwMessageFlags;
	dword dwSenderTitleID;
	word wExpireMinutes;
	word cbDetails;
	char szSenderName[XONLINE_GAMERTAG_SIZE];
};

/* ---------- prototypes */

static void xonline_msg_summary_to_s_message_summary(_XONLINE_MSG_SUMMARY *src, s_message_summary *dst);
static dword online_message_property_to_xbox_live_message_property(e_online_message_property_type property);
static bool online_message_property_size_matches_type(e_online_message_property_type property, dword size);

extern "C"
{
	dword __stdcall XGetLanguage(void);
	long __stdcall XOnlineMessageEnumerate(dword user_index, _XONLINE_MSG_SUMMARY *summaries, long *count);
	long __stdcall XOnlineMessageDelete(dword user_index, dword message_id, int block_sender);
	long __stdcall XOnlineMessageDetails(
		dword user_index,
		dword message_id,
		dword message_flags_to_set,
		dword message_flags_to_clear,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineMessageDetailsGetResultsProperty(
		void *task_handle,
		word property_id,
		dword buffer_size,
		void *buffer,
		dword *out_size,
		void *reserved);
	long __stdcall XOnlineMessageDownloadAttachmentToMemory(
		void *task_handle,
		word property_id,
		void *buffer,
		dword buffer_size,
		void *work_event,
		void **download_task_handle);
	long __stdcall XOnlineMessageDownloadAttachmentToMemoryGetResults(
		void *task_handle,
		void **buffer,
		dword *buffer_size,
		dword *total_attachment_size);
	long __stdcall XOnlineMessageCreate(
		byte message_type,
		word property_count,
		word expected_values_size,
		unsigned __int64 message_context,
		dword message_flags,
		word expire_minutes,
		void **message_handle);
	long __stdcall XOnlineMessageSetProperty(
		void *message_handle,
		word property_id,
		dword property_size,
		void const *property_data,
		dword attachment_flags);
	long __stdcall XOnlineMessageDestroy(void *message_handle);
	long __stdcall XOnlineMessageSend(
		dword user_index,
		void *message_handle,
		long recipient_count,
		s_xuid const *recipients,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineGameInviteSend(
		dword user_index,
		dword invited_player_count,
		s_xuid const *invited_players,
		unsigned __int64 session_id,
		dword flags,
		void *message_handle,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineFriendsRequestEx(
		dword user_index,
		s_xuid target_xuid,
		void *message_handle,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineFriendsRequestByNameEx(
		dword user_index,
		char const *gamertag,
		void *message_handle,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineTeamMemberRecruit(
		dword user_index,
		s_xuid team_xuid,
		s_xuid target_xuid,
		s_clan_member_properties const *member_properties,
		void *message_handle,
		void *work_event,
		void **task_handle);
	long __stdcall XOnlineTeamMemberRecruitByName(
		dword user_index,
		s_xuid team_xuid,
		char const *gamertag,
		s_clan_member_properties const *member_properties,
		void *message_handle,
		void *work_event,
		void **task_handle);
}

/* ---------- code */

void online_received_messages_enumerate(e_controller_index controller, s_message_summary *summaries, long *in_out_count)
{
	match_assert(THIS_FILE, 44, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 45, summaries!=NULL);
	match_assert(THIS_FILE, 46, in_out_count!=NULL);
	match_assert(THIS_FILE, 47, 0<*in_out_count && *in_out_count<=k_maximum_number_of_messages);

	*in_out_count = 0;

	if (online_connection_established())
	{
		_XONLINE_MSG_SUMMARY xonline_summaries[k_maximum_number_of_messages];
		long count;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageEnumerate", 57);
		long hr = XOnlineMessageEnumerate(controller, xonline_summaries, &count);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			for (dword index = 0; index < (dword)count; index++)
			{
				xonline_msg_summary_to_s_message_summary(&xonline_summaries[index], &summaries[index]);
			}

			NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageEnumerate returned #%d messages for controller #%d", count, controller));

			*in_out_count = count;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageEnumerate failed w/ error 0x%08lX", hr));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageEnumerate() not called because there is no connection to Live"));
	}
}

bool online_messages_received_from_user(e_controller_index controller, s_xuid const *user, e_player_selection_type selection_type)
{
	bool result = false;
	long count = k_maximum_number_of_messages;
	s_message_summary summaries[k_maximum_number_of_messages];

	match_assert(THIS_FILE, 94, user!=NULL);
	match_assert(THIS_FILE, 95, user->userid!=0);

	online_received_messages_enumerate(controller, summaries, &count);

	for (long index = 0; index < count; index++)
	{
		if (summaries[index].sender.xuid.userid == user->userid &&
			(selection_type == _player_selection_type_friend || !online_message_is_friend_invite(&summaries[index])) &&
			(selection_type == _player_selection_type_clanmate || !online_message_is_clan_recruit(&summaries[index])) &&
			(selection_type != _player_selection_type_player || online_message_is_game_invite(&summaries[index])) &&
			(selection_type != _player_selection_type_pcr || online_message_is_game_invite(&summaries[index])))
		{
			result = true;
			break;
		}
	}

	return result;
}

bool online_messages_received_from_user_includes_friend_invite(e_controller_index controller, s_xuid const *user)
{
	bool result = false;
	long count = k_maximum_number_of_messages;
	s_message_summary summaries[k_maximum_number_of_messages];

	match_assert(THIS_FILE, 122, user!=NULL);
	match_assert(THIS_FILE, 123, user->userid!=0);

	online_received_messages_enumerate(controller, summaries, &count);

	for (long index = 0; index < count; index++)
	{
		if (summaries[index].sender.xuid.userid == user->userid && online_message_is_friend_invite(&summaries[index]))
		{
			result = true;
			break;
		}
	}

	return result;
}

bool online_messages_received_from_team(e_controller_index controller, s_xuid const *team)
{
	bool found = false;
	long count = k_maximum_number_of_messages;
	s_message_summary summaries[k_maximum_number_of_messages];

	match_assert(THIS_FILE, 147, team!=NULL);
	match_assert(THIS_FILE, 148, team->userid!=0);

	online_received_messages_enumerate(controller, summaries, &count);

	for (long index = 0; index < count; index++)
	{
		if (summaries[index].sender.xuid.userid == team->userid)
		{
			found = true;
			break;
		}
	}

	return found;
}

void online_received_message_delete(e_controller_index controller, dword message_id, bool block_sender)
{
	match_assert(THIS_FILE, 168, 0<=controller && controller<k_number_of_controllers);

	if (online_connection_established())
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageDelete", 172);
		long hr = XOnlineMessageDelete(controller, message_id, block_sender);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageDelete succeeded for controller #%d", controller));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageDelete() failed w/ error 0x%08lX", hr));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageDelete() not called because there is no connection to Live"));
	}
}

long online_received_message_get_details(e_controller_index controller, s_message_summary const *summary)
{
	long task_index = online_get_new_task();
	s_online_task *message_details_task = online_task_try_and_get(task_index);

	match_assert(THIS_FILE, 200, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 201, summary!=NULL);

	if (message_details_task != NULL)
	{
		dword flags_to_set = XONLINE_MSG_FLAG_READ;
		dword flags_to_clear = 0;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageDetails", 209);
		long hr = XOnlineMessageDetails(controller, summary->message_id, flags_to_set, flags_to_clear, NULL, &message_details_task->handle);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			online_task_setup(message_details_task, _online_task_message_details_retrieve, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageDetails task initiated successfully for controller #%d", controller));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageDetails() failed w/ error 0x%08lX", hr));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:messages: failed to allocate task resources for XOnlineMessageDetails task"));
	}

	return task_index;
}

bool online_received_message_retrieve_property(
	long details_task,
	e_online_message_property_type property,
	void *buffer,
	dword buffer_size,
	bool *requires_download,
	dword *download_size)
{
	bool found = false;

	match_assert(THIS_FILE, 253, buffer!=NULL);
	match_assert(THIS_FILE, 254, requires_download!=NULL);
	match_assert(THIS_FILE, 255, download_size!=NULL);
	match_assert(THIS_FILE, 256, online_task_get_status(details_task)==_online_task_complete_success);
	match_assert(THIS_FILE, 257, online_message_property_size_matches_type(property, buffer_size));

	if (buffer_size > 0)
	{
		csmemset(buffer, 0, buffer_size);
	}

	*requires_download = false;
	*download_size = 0;

	s_online_task *task = online_task_try_and_get(details_task);
	if (task != NULL && online_connection_established())
	{
		dword xbox_property = online_message_property_to_xbox_live_message_property(property);

		match_assert(THIS_FILE, 273, task->type==_online_task_message_details_retrieve);

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageDetailsGetResultsProperty", 275);
		long hresult = XOnlineMessageDetailsGetResultsProperty(
			task->handle,
			(word)xbox_property,
			buffer_size,
			buffer,
			&buffer_size,
			NULL);
		xbox_memory_consumer_end();

		found = hresult >= 0;
		if (!found)
		{
			switch ((dword)hresult)
			{
			case XONLINE_E_MESSAGE_PROPERTY_NOT_FOUND:
				break;
			case XONLINE_E_MESSAGE_PROPERTY_DOWNLOAD_REQUIRED:
				*requires_download = true;
				*download_size = buffer_size;
				break;
			case XONLINE_E_OVERFLOW:
				NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageDetailsGetResultsProperty failed w/ XONLINE_E_OVERFLOW (supplied buffer is too small!)"));
				break;
			default:
				NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageDetailsGetResultsProperty failed w/ error 0x%08lX", hresult));
				break;
			}
		}
	}

	return found;
}

long online_received_message_download_attachment(
	long details_task_index,
	e_online_message_property_type property,
	void *buffer,
	dword buffer_size)
{
	long download_task_index = NONE;

	match_assert(THIS_FILE, 318, buffer!=NULL);
	match_assert(THIS_FILE, 319, online_message_property_size_matches_type(property, buffer_size));

	if (online_task_get_status(details_task_index) == _online_task_complete_success)
	{
		s_online_task *details_task = online_task_try_and_get(details_task_index);
		if (details_task != NULL && online_connection_established())
		{
			download_task_index = online_get_new_task();
			s_online_task *download_task = online_task_try_and_get(download_task_index);
			if (download_task != NULL)
			{
				dword property_id = online_message_property_to_xbox_live_message_property(property);

				match_assert(THIS_FILE, 335, details_task->type==_online_task_message_details_retrieve);

				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageDownloadAttachmentToMemory", 337);
				long hr = XOnlineMessageDownloadAttachmentToMemory(
					details_task->handle,
					(word)property_id,
					buffer,
					buffer_size,
					NULL,
					&download_task->handle);
				xbox_memory_consumer_end();

				if (hr >= 0)
				{
					online_task_setup(download_task, _online_task_message_attachment_download, FLAG(_online_task_active_bit), details_task->controller_index);

					NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageDownloadAttachmentToMemory retrieval initiated successfully"));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageDownloadAttachmentToMemory failed w/ error 0x%08lX", hr));

					online_task_dispose(download_task_index);
					download_task_index = NONE;
				}
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:messages: cannot begin message properties download until the details retrieval task is finished!"));
	}

	return download_task_index;
}

bool online_received_message_attachment_download_succeeded(
	long download_task_index,
	void **buffer,
	dword *buffer_size,
	dword *total_attachment_size)
{
	bool result = false;

	match_assert(THIS_FILE, 380, buffer!=NULL);
	match_assert(THIS_FILE, 381, buffer_size!=NULL);
	match_assert(THIS_FILE, 382, total_attachment_size!=NULL);

	*buffer = NULL;
	*buffer_size = 0;
	*total_attachment_size = 0;

	if (online_task_get_status(download_task_index) == _online_task_complete_success)
	{
		s_online_task *download_task = online_task_try_and_get(download_task_index);
		if (download_task != NULL && online_connection_established())
		{
			match_assert(THIS_FILE, 395, download_task->type==_online_task_message_attachment_download);

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageDownloadAttachmentToMemoryGetResults", 397);
			long hr = XOnlineMessageDownloadAttachmentToMemoryGetResults(
				download_task->handle,
				buffer,
				buffer_size,
				total_attachment_size);
			xbox_memory_consumer_end();

			if (hr >= 0)
			{
				result = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageDownloadAttachmentToMemoryGetResults failed w/ error 0x%08lX", hr));
			}
		}
	}

	return result;
}

bool online_message_is_friend_invite(s_message_summary const *message)
{
	match_assert(THIS_FILE, 422, message!=NULL);

	return TEST_FLAG(message->flags, _online_message_friend_invite_bit);
}

bool online_message_is_game_invite(s_message_summary const *message)
{
	match_assert(THIS_FILE, 430, message!=NULL);

	return TEST_FLAG(message->flags, _online_message_game_invite_bit);
}

bool online_message_is_clan_recruit(s_message_summary const *message)
{
	match_assert(THIS_FILE, 438, message!=NULL);

	return TEST_FLAG(message->flags, _online_message_clan_recruit_bit);
}

bool online_message_is_tournament_reminder(s_message_summary const *message)
{
	match_assert(THIS_FILE, 446, message!=NULL);

	return TEST_FLAG(message->flags, _online_message_tournament_reminder_bit);
}

bool online_message_is_tournament_game_invite(s_message_summary const *message)
{
	match_assert(THIS_FILE, 454, message!=NULL);

	return TEST_FLAG(message->flags, _online_message_tournament_game_invite_bit);
}

bool online_message_is_system(s_message_summary const *message)
{
	match_assert(THIS_FILE, 462, message!=NULL);

	return TEST_FLAG(message->flags, _online_message_system_bit);
}

bool online_message_is_title_specific_custom(s_message_summary const *message)
{
	match_assert(THIS_FILE, 470, message!=NULL);

	return TEST_FLAG(message->flags, _online_message_title_specific_custom_bit);
}

char const *online_message_summary_get_sender_gamertag(s_message_summary const *message)
{
	match_assert(THIS_FILE, 478, message!=NULL);

	return online_user_compact_get_gamertag(&message->sender);
}

s_xuid const *online_message_summary_get_sender_xuid(s_message_summary const *message)
{
	match_assert(THIS_FILE, 486, message!=NULL);

	return online_user_compact_get_xuid(&message->sender);
}

unsigned __int64 online_message_get_context(s_message_summary const *message)
{
	match_assert(THIS_FILE, 494, message!=NULL);

	return message->context;
}

static void xonline_msg_summary_to_s_message_summary(_XONLINE_MSG_SUMMARY *src, s_message_summary *dst)
{
	csmemset(dst, 0, sizeof(*dst));
	csmemcpy(&dst->sender.xuid, &src->xuidSender, sizeof(dst->sender.xuid));
	csstrnzcpy(dst->sender.gamertag, src->szSenderName, XONLINE_GAMERTAG_SIZE);

	SET_FLAG(dst->flags, _online_message_required_bit, (src->dwMessageFlags & XONLINE_MSG_FLAG_REQUIRED) != 0);
	SET_FLAG(dst->flags, _online_message_recommended_bit, (src->dwMessageFlags & XONLINE_MSG_FLAG_RECOMMENDED) != 0);
	SET_FLAG(dst->flags, _online_message_has_voice_bit, (src->dwMessageFlags & XONLINE_MSG_FLAG_HAS_VOICE) != 0);
	SET_FLAG(dst->flags, _online_message_has_text_bit, (src->dwMessageFlags & XONLINE_MSG_FLAG_HAS_TEXT) != 0);
	SET_FLAG(dst->flags, _online_message_read_bit, (src->dwMessageFlags & XONLINE_MSG_FLAG_READ) != 0);
	SET_FLAG(dst->flags, _online_message_non_exportable_bit, (src->dwMessageFlags & XONLINE_MSG_FLAG_NON_EXPORTABLE) != 0);
	SET_FLAG(dst->flags, _online_message_clan_context_bit, (src->dwMessageFlags & XONLINE_MSG_FLAG_TEAM_CONTEXT) != 0);
	SET_FLAG(dst->flags, _online_message_tournament_context_bit, (src->dwMessageFlags & XONLINE_MSG_FLAG_COMP_CONTEXT) != 0);
	SET_FLAG(dst->flags, _online_message_alternate_title_bit, (src->dwMessageFlags & XONLINE_MSG_FLAG_ALTERNATE_TITLE) != 0);
	SET_FLAG(dst->flags, _online_message_title_reserved_bit, (src->dwMessageFlags & XONLINE_MSG_FLAGS_TITLE_RESERVED) != 0);

	switch (src->bMsgType)
	{
	case XONLINE_MSG_TYPE_FRIEND_REQUEST:
		SET_FLAG(dst->flags, _online_message_friend_invite_bit, true);
		break;
	case XONLINE_MSG_TYPE_GAME_INVITE:
		SET_FLAG(dst->flags, _online_message_game_invite_bit, true);
		break;
	case XONLINE_MSG_TYPE_TEAM_RECRUIT:
		SET_FLAG(dst->flags, _online_message_clan_recruit_bit, true);
		break;
	case XONLINE_MSG_TYPE_COMP_REMINDER:
		SET_FLAG(dst->flags, _online_message_tournament_reminder_bit, true);
		break;
	case XONLINE_MSG_TYPE_COMP_REQUEST:
		SET_FLAG(dst->flags, _online_message_tournament_game_invite_bit, true);
		break;
	case XONLINE_MSG_TYPE_LIVE_MESSAGE:
		SET_FLAG(dst->flags, _online_message_system_bit, true);
		break;
	case XONLINE_MSG_TYPE_TITLE_CUSTOM:
		SET_FLAG(dst->flags, _online_message_title_specific_custom_bit, true);
		break;
	}

	dst->message_id = src->dwMessageID;
	dst->title_id = src->dwSenderTitleID;
	dst->context = src->qwMessageContext;
	dst->sent_time.low_date_time = src->ftSentTime.low_date_time;
	dst->sent_time.high_date_time = src->ftSentTime.high_date_time;
	dst->expire_minutes = src->wExpireMinutes;
	dst->details_size = src->cbDetails;
}

static dword online_message_property_to_xbox_live_message_property(e_online_message_property_type property)
{
	dword result;

	switch (property)
	{
	case _online_message_property_voice_data:
		result = XONLINE_MSG_PROP_VOICE_DATA;
		break;
	case _online_message_property_voice_codec:
		result = XONLINE_MSG_PROP_VOICE_DATA_CODEC;
		break;
	case _online_message_property_voice_duration:
		result = XONLINE_MSG_PROP_VOICE_DATA_DURATION;
		break;
	case _online_message_property_text:
		result = XONLINE_MSG_PROP_TEXT;
		break;
	case _online_message_property_language:
		result = XONLINE_MSG_PROP_TEXT_LANGUAGE;
		break;
	case _online_message_property_session_id:
		result = XONLINE_MSG_PROP_SESSION_ID;
		break;
	case _online_message_property_clan_name:
		result = XONLINE_MSG_PROP_TEAM_NAME;
		break;
	case _online_message_property_system_text:
		result = XONLINE_MSG_PROP_SYSTEM_TEXT;
		break;
	case _online_message_property_tournament_dataset:
		result = XONLINE_MSG_PROP_COMP_DATASET;
		break;
	case _online_message_property_tournament_name:
		result = XONLINE_MSG_PROP_COMP_NAME;
		break;
	case _online_message_property_tournament_start_time:
		result = XONLINE_MSG_PROP_COMP_START;
		break;
	case _online_message_property_tournament_round:
		result = XONLINE_MSG_PROP_COMP_ROUND;
		break;
	case _online_message_property_tournament_opponent:
		result = XONLINE_MSG_PROP_COMP_OPPONENT;
		break;
	case _online_message_property_tournament_admin:
		result = XONLINE_MSG_PROP_COMP_ADMIN;
		break;
	case _online_message_property_tournament_registration_close_time:
		result = XONLINE_MSG_PROP_COMP_REG_CLOSE;
		break;
	case _online_message_property_tournament_private_slots:
		result = XONLINE_MSG_PROP_COMP_PRIVATE_SLOTS;
		break;
	case _online_message_property_tournament_public_slots:
		result = XONLINE_MSG_PROP_COMP_PUBLIC_SLOTS;
		break;
	case _online_message_property_tournament_units:
		result = XONLINE_MSG_PROP_COMP_UNITS;
		break;
	case _online_message_property_tournament_interval:
		result = XONLINE_MSG_PROP_COMP_INTERVAL;
		break;
	case _online_message_property_tournament_day_mask:
		result = XONLINE_MSG_PROP_COMP_DAYMASK;
		break;
	case _online_message_property_tournament_description:
		result = XONLINE_MSG_PROP_COMP_DESCRIPTION;
		break;
	case _online_message_property_tournament_url:
		result = XONLINE_MSG_PROP_COMP_URL;
		break;
	case _online_message_property_tournament_event_id:
		result = XONLINE_MSG_PROP_COMP_EVENT_ID;
		break;
	case _online_message_property_tournament_event_start_time:
		result = XONLINE_MSG_PROP_COMP_EVENT_START;
		break;
	default:
		result = (dword)NONE;
		break;
	}

	return result;
}

static bool online_message_property_size_matches_type(e_online_message_property_type property, dword size)
{
	bool result;

	switch (property)
	{
	case _online_message_property_voice_data:
		result = size > 0;
		break;
	case _online_message_property_voice_codec:
		result = size == sizeof(word);
		break;
	case _online_message_property_voice_duration:
		result = size == sizeof(dword);
		break;
	case _online_message_property_text:
		result = (size > 0) && ((size & 1) == 0);
		break;
	case _online_message_property_language:
		result = size == sizeof(dword);
		break;
	case _online_message_property_session_id:
		result = size == sizeof(unsigned __int64);
		break;
	case _online_message_property_clan_name:
		result = (size > 0) && ((size & 1) == 0);
		break;
	case _online_message_property_system_text:
		result = size == sizeof(dword);
		break;
	case _online_message_property_tournament_dataset:
		result = size == sizeof(dword);
		break;
	case _online_message_property_tournament_name:
		result = (size > 0) && ((size & 1) == 0);
		break;
	case _online_message_property_tournament_start_time:
		result = size == sizeof(unsigned __int64);
		break;
	case _online_message_property_tournament_round:
		result = size == sizeof(word);
		break;
	case _online_message_property_tournament_opponent:
		result = size == sizeof(dword);
		break;
	case _online_message_property_tournament_admin:
		result = size == sizeof(unsigned __int64);
		break;
	case _online_message_property_tournament_registration_close_time:
		result = size == sizeof(unsigned __int64);
		break;
	case _online_message_property_tournament_private_slots:
		result = size == sizeof(word);
		break;
	case _online_message_property_tournament_public_slots:
		result = size == sizeof(word);
		break;
	case _online_message_property_tournament_units:
		result = size == sizeof(word);
		break;
	case _online_message_property_tournament_interval:
		result = size == sizeof(word);
		break;
	case _online_message_property_tournament_day_mask:
		result = size == sizeof(word);
		break;
	case _online_message_property_tournament_description:
		result = (size > 0) && ((size & 1) == 0);
		break;
	case _online_message_property_tournament_url:
		result = (size > 0) && ((size & 1) == 0);
		break;
	case _online_message_property_tournament_event_id:
		result = size == sizeof(unsigned __int64);
		break;
	case _online_message_property_tournament_event_start_time:
		result = size == sizeof(unsigned __int64);
		break;
	default:
		result = false;
		break;
	}

	return result;
}

c_online_message_send::c_online_message_send(void) :
	m_initialized(false),
	m_text_attachment()
{
	initialize();
}

c_online_message_send::~c_online_message_send(void)
{
	if (m_initialized)
	{
		dispose();
	}
}

void c_online_message_send::initialize(void)
{
	match_assert(THIS_FILE, 698, !m_initialized);

	m_text_attachment.clear();
	m_voice_size_in_bytes = 0;
	m_voice_data = NULL;
	m_online_message_type = _message_type_none;
	m_message_status = _message_status_none;
	m_handle = NULL;
	m_task_index = NONE;
	m_initialized = true;
}

void c_online_message_send::dispose(void)
{
	match_assert(THIS_FILE, 718, m_initialized);

	if (m_task_index != NONE)
	{
		online_task_dispose(m_task_index);
		m_task_index = NONE;
	}

	if (m_handle != NULL && m_handle != INVALID_HANDLE_VALUE)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageDestroy", 731);
		long hr = XOnlineMessageDestroy(m_handle);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageDestroy succeeded"));

			m_handle = NULL;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageDestroy() failed w/ error 0x%08lX", hr));
		}
	}

	m_text_attachment.clear();
	m_voice_data = NULL;
	m_initialized = false;
}

void c_online_message_send::attach_text(wchar_t const *text)
{
	match_assert(THIS_FILE, 757, text);

	m_text_attachment.set(text);
}

void c_online_message_send::clear_text_attachment(void)
{
	m_text_attachment.clear();
}

void c_online_message_send::attach_voice(byte const *voice_data, long voice_size_in_bytes, long voice_duration_in_milliseconds)
{
	match_assert(THIS_FILE, 777, voice_data);
	match_assert(THIS_FILE, 778, voice_size_in_bytes);
	match_assert(THIS_FILE, 779, voice_duration_in_milliseconds);

	if (voice_size_in_bytes >= k_maximum_voice_attachment_size)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:message_send: voice attachment exceeds size %d>=%d", voice_size_in_bytes, k_maximum_voice_attachment_size));
	}
	else
	{
		m_voice_data = voice_data;
		m_voice_size_in_bytes = voice_size_in_bytes;
		m_voice_duration_in_milliseconds = voice_duration_in_milliseconds;
	}
}

void c_online_message_send::clear_voice_attachment(void)
{
	m_voice_data = NULL;
	m_voice_size_in_bytes = 0;
}

void c_online_message_send::set_type(e_online_message_type type)
{
	m_online_message_type = type;
}

long c_online_message_send::send_message_by_gamertag(e_controller_index controller_index, char const *gamertag)
{
	long task_index = NONE;

	match_assert(THIS_FILE, 821, m_task_index==NONE);
	match_assert(THIS_FILE, 822, IN_RANGE(controller_index, _controller0, _controller3));
	match_assert(THIS_FILE, 823, gamertag!=NULL);
	match_assert(THIS_FILE, 825, m_online_message_type==_message_type_friend_request || m_online_message_type==_message_type_clan_request);

	switch (m_online_message_type)
	{
	case _message_type_friend_request:
	case _message_type_clan_request:
		create_message(controller_index);
		break;
	default:
		NETWORK_EVENT(_network_event_level_error, ("online:message: invalid message type type %d", m_online_message_type));
		break;
	}

	if (m_message_status != _message_status_created)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:message: failed to create message"));
	}
	else
	{
		attach_attachments_to_message(controller_index);

		if (m_message_status != _message_status_attachments)
		{
			NETWORK_EVENT(_network_event_level_error, ("online:message: failed attach attachments to message"));
		}
		else
		{
			actually_send_message(controller_index, NULL, 1, gamertag);
		}
	}

	task_index = get_task_index();
	if (task_index == NONE)
	{
		ui_track_delete(this);
	}

	return task_index;
}

inline long c_online_message_send::get_task_index(void) const
{
	return m_task_index;
}

long c_online_message_send::send_message(e_controller_index controller_index, s_xuid const *recipient_xuids, long recipient_count)
{
	long task_index = NONE;

	match_assert(THIS_FILE, 875, m_task_index==NONE);
	match_assert(THIS_FILE, 876, IN_RANGE(controller_index, _controller0, _controller3));
	match_assert(THIS_FILE, 877, recipient_xuids);
	match_assert(THIS_FILE, 878, IN_RANGE(recipient_count, 1, k_maximum_number_of_message_recipients));

	switch (m_online_message_type)
	{
	case _message_type_chatter:
		if (!voice_attached() && !text_attached())
		{
			NETWORK_EVENT(_network_event_level_status, ("online:message: can't send a chatter message with no attachments"));
			break;
		}
	case _message_type_friend_request:
	case _message_type_clan_request:
	case _message_type_game_invite:
		create_message(controller_index);
		break;
	default:
		NETWORK_EVENT(_network_event_level_error, ("online:message: invalid message type type %d", m_online_message_type));
		break;
	}

	if (m_message_status != _message_status_created)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:message: failed to create message"));
	}
	else
	{
		attach_attachments_to_message(controller_index);

		if (m_message_status != _message_status_attachments)
		{
			NETWORK_EVENT(_network_event_level_error, ("online:message: failed attach attachments to message"));
		}
		else
		{
			actually_send_message(controller_index, recipient_xuids, recipient_count, NULL);
		}
	}

	task_index = get_task_index();
	if (task_index == NONE)
	{
		ui_track_delete(this);
	}

	return task_index;
}

inline bool c_online_message_send::text_attached(void) const
{
	return ustrlen(m_text_attachment) > 0;
}

inline bool c_online_message_send::voice_attached(void) const
{
	return m_voice_size_in_bytes > 0;
}

void c_online_message_send::create_message(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 934, m_message_status==_message_status_none);

	if (online_connection_established())
	{
		byte xbox_message_type = build_xbox_online_message_type();
		dword xonline_message_flags = build_xbox_online_message_flags();
		word property_count = build_property_count();
		unsigned __int64 xonline_message_context = build_message_context(controller_index);
		word expire_minutes = 0;

		if (m_online_message_type == _message_type_chatter)
		{
			expire_minutes = k_chatter_message_expire_minutes;
		}

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageCreate", 954);
		long hr = XOnlineMessageCreate(xbox_message_type, property_count, 0, xonline_message_context, xonline_message_flags, expire_minutes, &m_handle);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageCreate successfully created message of type 0x%08lX", m_online_message_type));

			m_message_status = _message_status_created;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageCreate failed to create a message of type 0x%08lX", m_online_message_type));

			m_handle = NULL;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageCreate() not called because we are not connected to Live"));
	}
}

void c_online_message_send::attach_attachments_to_message(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 987, m_message_status==_message_status_created);

	if (text_attached())
	{
		long len = ustrlen(m_text_attachment.get_string()) + 1;
		dword size = len * sizeof(wchar_t);
		dword lang = XGetLanguage();

		add_property(_online_message_property_text, m_text_attachment.get_string(), size);
		add_property(_online_message_property_language, &lang, sizeof(lang));
	}

	if (voice_attached())
	{
		word codec = XONLINE_PROP_VOICE_DATA_CODEC_WMAVOICE_V90;

		add_property(_online_message_property_voice_data, m_voice_data, m_voice_size_in_bytes);
		add_property(_online_message_property_voice_codec, &codec, sizeof(codec));
		add_property(_online_message_property_voice_duration, &m_voice_duration_in_milliseconds, sizeof(m_voice_duration_in_milliseconds));
	}

	if (m_online_message_type == _message_type_game_invite)
	{
		s_transport_secure_identifier const *session_id = network_squad_session_get_gateway_session_id();
		if (session_id != NULL)
		{
			add_property(_online_message_property_session_id, session_id, sizeof(*session_id));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("online:message: can't add session_id to message, network_squad_session_get_gateway_session_id() returned an invalid session_id_reference"));

			m_message_status = _message_status_error;
		}
	}
	else if (m_online_message_type == _message_type_clan_request)
	{
		s_online_clan clan;
		if (user_interface_controller_get_xbox_live_clan(controller_index, &clan))
		{
			long len = ustrlen(clan.data.name) + 1;
			dword size = len * sizeof(wchar_t);

			add_property(_online_message_property_clan_name, clan.data.name, size);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("online:messages: tried to add clan name property to a message sent by a non clan member"));

			m_message_status = _message_status_error;
		}
	}

	if (m_message_status != _message_status_error)
	{
		m_message_status = _message_status_attachments;
	}
}

void c_online_message_send::actually_send_message(
	e_controller_index controller_index,
	s_xuid const *recipient_xuids,
	long recipient_count,
	char const *gamertag)
{
	void *handle = NULL;
	dword hresult = E_FAIL;

	match_assert(THIS_FILE, 1056, m_task_index==NONE);
	match_assert(THIS_FILE, 1057, m_message_status==_message_status_attachments);
	match_assert(THIS_FILE, 1058, m_handle);

	handle = m_handle;

	switch (m_online_message_type)
	{
	case _message_type_friend_request:
		match_assert(THIS_FILE, 1066, recipient_count==1);
		hresult = send_friend_request_message(controller_index, recipient_xuids, gamertag);
		break;
	case _message_type_game_invite:
		{
			s_transport_secure_identifier const *session_id = network_squad_session_get_gateway_session_id();
			hresult = send_player_invite_message(controller_index, session_id, recipient_xuids, (word)recipient_count);
		}
		break;
	case _message_type_chatter:
		hresult = send_online_message(controller_index, recipient_xuids, recipient_count);
		break;
	case _message_type_clan_request:
		match_assert(THIS_FILE, 1084, recipient_count==1);
		hresult = send_clan_request_message(controller_index, recipient_xuids, gamertag);
		break;
	}

	if (m_task_index == NONE)
	{
		e_ui_error error_code = online_error_to_game_error_condition(hresult);

		NETWORK_EVENT(_network_event_level_error, ("online:message: failed to send message type %d", m_online_message_type));

		display_error_dialog_ok(
			_user_interface_channel_game_error,
			error_code,
			_console_window,
			(short)FLAG(controller_index),
			NULL,
			NULL);
	}
	else
	{
		m_message_status = _message_status_sent;
		user_interface_display_task_progress_dialog(
			m_task_index,
			controller_index,
			online_message_send_update_function,
			NULL,
			this);
	}
}

byte c_online_message_send::build_xbox_online_message_type(void) const
{
	byte result = 0;

	switch (m_online_message_type)
	{
	case _message_type_friend_request:
		result = XONLINE_MSG_TYPE_FRIEND_REQUEST;
		break;
	case _message_type_game_invite:
		result = XONLINE_MSG_TYPE_GAME_INVITE;
		break;
	case _message_type_chatter:
		result = XONLINE_MSG_TYPE_TITLE_CUSTOM;
		break;
	case _message_type_clan_request:
		result = XONLINE_MSG_TYPE_TEAM_RECRUIT;
		break;
	default:
		match_vassert(THIS_FILE, 1141, false, "invalid message type");
		result = XONLINE_MSG_TYPE_TITLE_CUSTOM;
		break;
	}

	return result;
}

dword c_online_message_send::build_xbox_online_message_flags(void) const
{
	dword flags = 0;

	if (voice_attached())
	{
		flags |= XONLINE_MSG_FLAG_HAS_VOICE;
	}

	if (text_attached())
	{
		flags |= XONLINE_MSG_FLAG_HAS_TEXT;
	}

	if (clan_invite())
	{
		flags |= XONLINE_MSG_FLAG_TEAM_CONTEXT;
	}

	return flags;
}

inline bool c_online_message_send::clan_invite(void) const
{
	return m_online_message_type == _message_type_clan_request;
}

word c_online_message_send::build_property_count(void) const
{
	word count = 0;

	if (voice_attached())
	{
		count += 3;
	}

	if (text_attached())
	{
		count += 2;
	}

	if (m_online_message_type == _message_type_game_invite || m_online_message_type == _message_type_clan_request)
	{
		count++;
	}

	return count;
}

unsigned __int64 c_online_message_send::build_message_context(e_controller_index controller_index) const
{
	unsigned __int64 context = 0;

	if (m_online_message_type == _message_type_clan_request)
	{
		s_online_clan clan;
		if (user_interface_controller_get_xbox_live_clan(controller_index, &clan))
		{
			context = clan.xuid.userid;
		}
		else
		{
			error(_error_silent, "clan recruit message is going to fail because you are not in a clan!");
		}
	}

	return context;
}

dword c_online_message_send::message_property_to_xbox_live_message_property(e_online_message_property_type property)
{
	dword result;

	switch (property)
	{
	case _online_message_property_voice_data:
		result = XONLINE_MSG_PROP_VOICE_DATA;
		break;
	case _online_message_property_voice_codec:
		result = XONLINE_MSG_PROP_VOICE_DATA_CODEC;
		break;
	case _online_message_property_voice_duration:
		result = XONLINE_MSG_PROP_VOICE_DATA_DURATION;
		break;
	case _online_message_property_text:
		result = XONLINE_MSG_PROP_TEXT;
		break;
	case _online_message_property_language:
		result = XONLINE_MSG_PROP_TEXT_LANGUAGE;
		break;
	case _online_message_property_session_id:
		result = XONLINE_MSG_PROP_SESSION_ID;
		break;
	case _online_message_property_clan_name:
		result = XONLINE_MSG_PROP_TEAM_NAME;
		break;
	default:
		result = (dword)NONE;
		break;
	}

	return result;
}

bool c_online_message_send::property_size_matches_type(e_online_message_property_type property, dword size)
{
	bool result;

	switch (property)
	{
	case _online_message_property_voice_data:
		result = size > 0;
		break;
	case _online_message_property_voice_codec:
		result = size == sizeof(word);
		break;
	case _online_message_property_voice_duration:
		result = size == sizeof(dword);
		break;
	case _online_message_property_text:
		result = (size > 0) && ((size & 1) == 0);
		break;
	case _online_message_property_language:
		result = size == sizeof(dword);
		break;
	case _online_message_property_session_id:
		result = size == sizeof(unsigned __int64);
		break;
	case _online_message_property_clan_name:
		result = (size > 0) && ((size & 1) == 0);
		break;
	default:
		result = false;
		break;
	}

	return result;
}

void c_online_message_send::add_property(e_online_message_property_type property_type, void const *property, dword property_size)
{
	dword xbox_property = message_property_to_xbox_live_message_property(property_type);
	bool size_valid = property_size_matches_type(property_type, property_size);

	match_assert(THIS_FILE, 1315, m_handle!=NULL && m_handle!=INVALID_HANDLE_VALUE);
	match_assert(THIS_FILE, 1316, property!=NULL);
	match_assert(THIS_FILE, 1317, property_size>0);

	if (xbox_property == (dword)NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("online:messages: unknown property type %d, size %d", property_type, property_size));

		m_message_status = _message_status_error;
	}
	else if (!size_valid)
	{
		NETWORK_EVENT(_network_event_level_error, ("online:messages: property size mismatch type:%d size:%d", property_type, property_size));

		m_message_status = _message_status_error;
	}
	else if (online_connection_established())
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageSetProperty", 1339);
		long hr = XOnlineMessageSetProperty(m_handle, (word)xbox_property, property_size, property, 0);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageSetProperty successful"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageSetProperty() failed w/ hr= 0x%08lX", hr));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:messages: XOnlineMessageSetProperty() not called because we are not connected to Live"));
	}
}

dword c_online_message_send::send_clan_request_message(e_controller_index controller_index, s_xuid const *xuid, char const *gamertag)
{
	dword hr = E_FAIL;

	match_assert(THIS_FILE, 1373, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 1374, xuid!=NULL || gamertag!=NULL);
	match_assert(THIS_FILE, 1375, m_task_index==NONE);

	m_task_index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(m_task_index);

	if (task != NULL)
	{
		s_online_clan clan;
		if (user_interface_controller_get_xbox_live_clan(controller_index, &clan))
		{
			bool by_xuid = true;
			s_clan_member_properties member_properties;
			member_properties.privileges = FLAG(_clan_privilege_recruit_members_bit);
			member_properties.data_size = 0;

			if (xuid != NULL)
			{
				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamMemberRecruit", 1397);
				hr = XOnlineTeamMemberRecruit(
					controller_index,
					clan.xuid,
					*xuid,
					&member_properties,
					m_handle,
					NULL,
					&task->handle);
				xbox_memory_consumer_end();
			}
			else if (gamertag != NULL)
			{
				by_xuid = false;
				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineTeamMemberRecruitByName", 1413);
				hr = XOnlineTeamMemberRecruitByName(
					controller_index,
					clan.xuid,
					gamertag,
					&member_properties,
					m_handle,
					NULL,
					&task->handle);
				xbox_memory_consumer_end();
			}

			if ((long)hr >= 0)
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:clan: XOnlineTeamMemberRecruit succeeded"));

				online_task_setup(
					task,
					by_xuid ? _online_task_clan_member_recuit : _online_task_clan_member_recruit_by_gamertag,
					FLAG(_online_task_active_bit),
					controller_index);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:clan: XOnlineTeamMemberRecruit() failed w/ error 0x%08lX", hr));

				online_task_dispose(m_task_index);
				m_task_index = NONE;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:clan: failed to call XOnlineTeamMemberRecruitByName because user is not in a clan"));

			online_task_dispose(m_task_index);
			m_task_index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:clan: failed to allocate task resources for XOnlineTeamMemberRecruit"));

		m_task_index = NONE;
	}

	return hr;
}

dword c_online_message_send::send_friend_request_message(e_controller_index controller_index, s_xuid const *xuid, char const *gamertag)
{
	dword hr = E_FAIL;

	match_assert(THIS_FILE, 1465, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 1466, xuid!=NULL || gamertag!=NULL);
	match_assert(THIS_FILE, 1467, m_task_index==NONE);

	m_task_index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(m_task_index);

	if (task != NULL)
	{
		bool by_xuid = true;

		if (xuid != NULL)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsRequestEx", 1478);
			hr = XOnlineFriendsRequestEx(
				controller_index,
				*xuid,
				m_handle,
				NULL,
				&task->handle);
			xbox_memory_consumer_end();
		}
		else if (gamertag != NULL)
		{
			by_xuid = false;
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsRequestByNameEx", 1491);
			hr = XOnlineFriendsRequestByNameEx(
				controller_index,
				gamertag,
				m_handle,
				NULL,
				&task->handle);
			xbox_memory_consumer_end();
		}

		if ((long)hr >= 0)
		{
			online_task_setup(
				task,
				by_xuid ? _online_task_friends_invite : _online_task_friends_invite_by_gamertag,
				FLAG(_online_task_active_bit),
				controller_index);

			NETWORK_EVENT(_network_event_level_verbose, ("online:message: XOnlineFriendsRequestEx succeeded for controller #%d", controller_index));
		}
		else
		{
			online_task_dispose(m_task_index);
			m_task_index = NONE;

			NETWORK_EVENT(_network_event_level_error, ("online:message: XOnlineFriendsRequestEx() failed w/ error 0x%08lX", hr));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:friends: failed to allocate task resources for XOnlineFriendsRequestEx"));

		m_task_index = NONE;
	}

	return hr;
}

dword c_online_message_send::send_player_invite_message(
	e_controller_index controller_index,
	s_transport_secure_identifier const *session_id,
	s_xuid const *invited_players,
	word number_of_invited_players)
{
	dword hr = E_FAIL;

	match_assert(THIS_FILE, 1540, controller_index<k_number_of_controllers);
	match_assert(THIS_FILE, 1541, session_id!=NULL);
	match_assert(THIS_FILE, 1542, *((qword *)session_id)!=0);
	match_assert(THIS_FILE, 1543, invited_players!=NULL);
	match_assert(THIS_FILE, 1544, number_of_invited_players>0);
	match_assert(THIS_FILE, 1545, m_task_index==NONE);

	m_task_index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(m_task_index);

	if (task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineGameInviteSend", 1552);
		hr = XOnlineGameInviteSend(
			controller_index,
			number_of_invited_players,
			invited_players,
			*(unsigned __int64 *)session_id,
			0,
			m_handle,
			NULL,
			&task->handle);
		xbox_memory_consumer_end();

		if ((long)hr >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:message: XOnlineGameInviteSend succeeded, #%d friends invited", number_of_invited_players));

			online_task_setup(task, _online_task_message_game_invite_send, FLAG(_online_task_active_bit), controller_index);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:message: XOnlineGameInviteSend() failed w/ error 0x%08lX", hr));

			online_task_dispose(m_task_index);
			m_task_index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:message: failed to allocate task resources for game invite message"));

		m_task_index = NONE;
	}

	return hr;
}

dword c_online_message_send::send_online_message(e_controller_index controller, s_xuid const *recipients, long recipient_count)
{
	dword hr = E_FAIL;

	match_assert(THIS_FILE, 1597, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 1598, recipients!=NULL);
	match_assert(THIS_FILE, 1599, 0<recipient_count && recipient_count <= k_maximum_number_of_message_recipients);
	match_assert(THIS_FILE, 1600, m_task_index==NONE);

	m_task_index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(m_task_index);

	if (task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMessageSend", 1609);
		hr = XOnlineMessageSend(
			controller,
			m_handle,
			recipient_count,
			recipients,
			NULL,
			&task->handle);
		xbox_memory_consumer_end();

		if ((long)hr >= 0)
		{
			online_task_setup(task, _online_task_message_send, FLAG(_online_task_active_bit), controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageSend task initiated successfully for controller #%d", controller));

			online_continue_task(task);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:messages: XOnlineMessageSend() failed w/ error 0x%08lX", hr));

			online_task_dispose(m_task_index);
			m_task_index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:messages: failed to allocate task resources for XOnlineMessageSend task"));

		m_task_index = NONE;
	}

	return hr;
}

void c_online_message_send::online_message_send_update_function(c_screen_xbox_live_task_progress_dialog *dialog)
{
	match_assert(THIS_FILE, 1648, dialog!=NULL);

	long index = dialog->get_task_index();
	bool done = false;
	bool error = false;
	e_ui_error error_code = _ui_error_xblive_message_send_failure;

	if (index != NONE)
	{
		e_online_task_status status = online_task_get_status(index);
		switch (status)
		{
		case _online_task_complete_success:
			done = true;
			break;
		case _online_task_complete_failure:
		case _online_task_inactive:
		case _online_task_invalid:
			{
				s_online_task *task = online_task_try_and_get(index);
				if (task != NULL)
				{
					dword hresult = online_get_latest_hresult(task);
					error_code = online_error_to_game_error_condition(hresult);
				}

				error = true;
				done = error;
			}
			break;
		}
	}
	else
	{
		done = true;
	}

	if (done)
	{
		c_online_message_send *data = (c_online_message_send *)dialog->get_data();
		if (data != NULL && data->clan_invite())
		{
			online_menu_clear_driver_clan_data();
		}

		ui_track_delete(data);
		dialog->close_dialog();

		if (error && error_code != _ui_error_recipient_has_blocked_you)
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				error_code,
				_console_window,
				dialog->get_controller_mask(),
				NULL,
				NULL);
		}
	}
}

void online_message_send_test(long controller_from, long controller_to, char const *message)
{
	if (IN_RANGE(controller_from, _controller0, _controller3) &&
		IN_RANGE(controller_to, _controller0, _controller3) &&
		message != NULL &&
		user_interface_controller_xbox_live_account_signed_in((e_controller_index)controller_from) &&
		user_interface_controller_xbox_live_account_signed_in((e_controller_index)controller_to))
	{
		c_online_message_send *outgoing_message = UI_NEW(THIS_FILE, 1732) c_online_message_send();
		if (outgoing_message != NULL)
		{
			_XONLINE_USER account;
			s_xuid recipient;
			wchar_t text[128];

			user_interface_controller_get_xbox_live_account((e_controller_index)controller_to, &account);
			csmemcpy(&recipient, &account.xuid, sizeof(recipient));
			ascii_string_to_wchar_string(message, text, NUMBEROF(text));
			outgoing_message->attach_text(text);
			outgoing_message->set_type(_message_type_chatter);
			outgoing_message->send_message((e_controller_index)controller_from, &recipient, 1);
		}
	}
}
