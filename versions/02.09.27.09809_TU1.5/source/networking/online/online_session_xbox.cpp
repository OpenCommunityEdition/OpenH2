/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "networking/network_event.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_error.h"
#include "networking/online/online_session_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/online/title_specific_matchmaking.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_session_xbox.cpp"

enum
{
	k_maximum_query_parameter_attributes = 12,
	k_maximum_title_attributes = 15,
	k_matchmaking_search_procedure_index = 1,
	k_maximum_concurrent_session_tasks = 2
};

/* ---------- macros */

#define VALID_HANDLE(handle) ((handle) != NULL && (handle) != INVALID_HANDLE_VALUE)

/* ---------- types */

struct _XONLINE_MATCH_SEARCHRESULT
{
	dword dwLength;
	s_transport_secure_identifier SessionID;
	s_transport_secure_address HostAddress;
	s_transport_secure_key KeyExchangeKey;
	dword dwPublicOpen;
	dword dwPrivateOpen;
	dword dwPublicFilled;
	dword dwPrivateFilled;
	dword dwNumAttributes;
};

/* ---------- prototypes */

static bool online_session_dispose_failure_is_ignorable(long result);
long online_session_find(s_transport_secure_identifier const *session_id);

extern "C"
{
	long __stdcall XOnlineMatchSearch(dword dwProcedureIndex, dword dwNumResults, dword dwNumAttributes, _XONLINE_ATTRIBUTE const *pAttributes, dword dwResultsLen, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineMatchSearchGetResults(void *hTask, _XONLINE_MATCH_SEARCHRESULT ***prgpSearchResults, dword *pdwReturnedResults);
	long __stdcall XOnlineMatchSearchParse(_XONLINE_MATCH_SEARCHRESULT const *pSearchResult, dword dwNumAttributes, _XONLINE_ATTRIBUTE_SPEC const *pAttributeSpecs, void *pvResult);
	dword __stdcall XOnlineMatchSearchResultsLen(dword dwNumResults, dword dwNumAttributes, _XONLINE_ATTRIBUTE_SPEC const *pAttributeSpecs);
	long __stdcall XOnlineMatchSessionCreate(dword dwPublicCurrent, dword dwPublicAvailable, dword dwPrivateCurrent, dword dwPrivateAvailable, dword dwNumAttributes, _XONLINE_ATTRIBUTE const *pAttributes, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineMatchSessionDelete(s_transport_secure_identifier SessionID, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineMatchSessionFindFromID(s_transport_secure_identifier SessionID, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineMatchSessionGetInfo(void *hTask, s_transport_secure_identifier *pSessionID, s_transport_secure_key *pKeyExchangeKey);
	long __stdcall XOnlineMatchSessionUpdate(s_transport_secure_identifier SessionID, dword dwPublicCurrent, dword dwPublicAvailable, dword dwPrivateCurrent, dword dwPrivateAvailable, dword dwNumAttributes, _XONLINE_ATTRIBUTE const *pAttributes, void *hWorkEvent, void **phTask);
}

/* ---------- code */

long online_session_search(long maximum_results, s_query_parameters const *parameters)
{
	long search_task_index;

	if (online_task_count_by_type_and_controller(_online_task_match_search, k_any_controller) > k_maximum_concurrent_session_tasks)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:session: two session searches are already in progress!"));

		search_task_index = NONE;
	}
	else
	{
		search_task_index = online_get_new_task();
		s_online_task *search_task = online_task_try_and_get(search_task_index);

		if (search_task != NULL)
		{
			_XONLINE_ATTRIBUTE parameter_attributes[k_maximum_query_parameter_attributes];
			long parameter_attribute_count = matchmaking_query_build_xonline_parameters(
				parameters,
				NUMBEROF(parameter_attributes),
				parameter_attributes);

			match_assert(THIS_FILE, 55, parameter_attribute_count<=NUMBEROF(parameter_attributes));

			dword results_length = XOnlineMatchSearchResultsLen(
				k_maximum_enumerated_online_sessions,
				NUMBEROF(g_query_result_attributes),
				g_query_result_attributes);

			long result_limit = PIN(maximum_results, 1, k_maximum_enumerated_online_sessions);
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMatchSearch", 64);
			long result = XOnlineMatchSearch(
				k_matchmaking_search_procedure_index,
				result_limit,
				parameter_attribute_count,
				parameter_attributes,
				results_length,
				NULL,
				&search_task->handle);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:session: session search task initiated"));

				online_task_setup(search_task, _online_task_match_search, FLAG(_online_task_active_bit), k_no_controller);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:session: XOnlineMatchSearch() failed w/ error 0x%08lX", result));

				online_task_dispose(search_task_index);
				search_task_index = NONE;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:session: unable to allocate task resources for XOnlineMatchSearch"));
		}
	}

	return search_task_index;
}

void online_sessions_enumerate(
	long search_task_index,
	s_advertised_game_session *const sessions,
	unsigned short *session_count)
{
	/* Binding the result keeps the task index in edi across the assertions in VC7.1. */
	s_online_task *const &search_task = online_task_try_and_get(search_task_index);

	match_assert(THIS_FILE, 108, sessions!=NULL);
	match_assert(THIS_FILE, 109, session_count!=NULL);
	match_assert(THIS_FILE, 110, *session_count>0);

	if (search_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 115, search_task->type==_online_task_match_search);
		match_assert(THIS_FILE, 116, VALID_HANDLE(search_task->handle));
		match_assert(THIS_FILE, 118, online_task_get_status(search_task_index)==_online_task_partial_results_available || online_task_get_status(search_task_index)==_online_task_complete_success);

		_XONLINE_MATCH_SEARCHRESULT **results;
		dword result_count;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMatchSearchGetResults", 124);
		long error = XOnlineMatchSearchGetResults(search_task->handle, &results, &result_count);
		xbox_memory_consumer_end();

		if (error >= 0)
		{
			match_assert(THIS_FILE, 132, result_count<=k_maximum_enumerated_online_sessions);

			result_count = MIN(*session_count, result_count);

			long enumerated_count;
			long i;
			for (i = enumerated_count = 0; i < result_count; i++)
			{
				match_assert(THIS_FILE, 139, i<*session_count);

				csmemcpy(&sessions[enumerated_count].key, &results[i]->KeyExchangeKey, sizeof(s_transport_secure_key));
				csmemcpy(&sessions[enumerated_count].id, &results[i]->SessionID, sizeof(s_transport_secure_identifier));
				csmemcpy(&sessions[enumerated_count].host_address, &results[i]->HostAddress, sizeof(s_transport_secure_address));
				sessions[enumerated_count].attributes.public_filled = results[i]->dwPublicFilled;
				sessions[enumerated_count].attributes.public_open = results[i]->dwPublicOpen;
				sessions[enumerated_count].attributes.private_filled = results[i]->dwPrivateFilled;
				sessions[enumerated_count].attributes.private_open = results[i]->dwPrivateOpen;

				if (results[i]->dwNumAttributes == NUMBEROF(g_query_result_attributes))
				{
					s_query_results query_results;

					error = XOnlineMatchSearchParse(
						results[i],
						results[i]->dwNumAttributes,
						g_query_result_attributes,
						&query_results);

					if (error >= 0)
					{
						matchmaking_query_build_title_attributes(&query_results, &sessions[enumerated_count].attributes.title_attributes);

						NETWORK_EVENT(_network_event_level_verbose, (
							"online:session: session search parse found a session\t%d/%d public slots\t%d/%d private slots",
							sessions[enumerated_count].attributes.public_filled,
							sessions[enumerated_count].attributes.public_open,
							sessions[enumerated_count].attributes.private_filled,
							sessions[enumerated_count].attributes.private_open));

						enumerated_count++;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("online:session: XOnlineMatchSearchParse() failed to obtain title-specific session attributes"));
					}
				}
				else
				{
					if (online_task_get_status(search_task_index) == _online_task_partial_results_available)
					{
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, (
							"online:session: XOnlineMatchSearchGetResults() enumerated session [#%d] of [%d] had wrong number of attributes [%d!=%d]",
							i,
							result_count,
							results[i]->dwNumAttributes,
							NUMBEROF(g_query_result_attributes)));
					}
				}
			}

			*session_count = (unsigned short)enumerated_count;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:session: XOnlineMatchSearchGetResults() failed w/ error 0x%08lX", error));

			*session_count = 0;
		}
	}
	else
	{
		*session_count = 0;
	}
}

long online_session_create(s_advertised_game_session const *session)
{
	long task_index = NONE;

	if (online_task_count_by_type_and_controller(_online_task_session_create, k_any_controller) > k_maximum_concurrent_session_tasks)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:session: two session creation tasks are already in progress"));
	}
	else
	{
		task_index = online_get_new_task();
		s_online_task *task = online_task_try_and_get(task_index);

		if (task != NULL)
		{
			_XONLINE_ATTRIBUTE title_attributes[k_maximum_title_attributes];
			long title_attribute_count = matchmaking_session_build_title_xonline_attributes(
				&session->attributes.title_attributes,
				NUMBEROF(title_attributes),
				title_attributes);

			match_assert(THIS_FILE, 231, title_attribute_count<=NUMBEROF(title_attributes));

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMatchSessionCreate", 233);
			long result = XOnlineMatchSessionCreate(
				session->attributes.public_filled,
				session->attributes.public_open,
				session->attributes.private_filled,
				session->attributes.private_open,
				title_attribute_count,
				title_attributes,
				NULL,
				&task->handle);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				online_task_setup(task, _online_task_session_create, FLAG(_online_task_active_bit), k_no_controller);

				NETWORK_EVENT(_network_event_level_verbose, (
					"online:session: online session created\t%d\\%d public slots\t%d\\%d private slots",
					session->attributes.public_filled,
					session->attributes.public_open,
					session->attributes.private_filled,
					session->attributes.private_open));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:session: XOnlineMatchSessionCreate() failed with error 0x%08lX", result));

				online_task_dispose(task_index);
				task_index = NONE;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:session: unable to allocate task resources for XOnlineMatchSessionCreate"));
		}
	}

	return task_index;
}

bool online_session_create_complete(
	long session_hosting_task_index,
	s_advertised_game_session *session)
{
	s_online_task *session_hosting_task = online_task_try_and_get(session_hosting_task_index);
	bool complete = true;

	match_assert(THIS_FILE, 284, session!=NULL);

	if (session_hosting_task != NULL)
	{
		match_assert(THIS_FILE, 288, session_hosting_task->type==_online_task_session_create);
		match_assert(THIS_FILE, 289, VALID_HANDLE(session_hosting_task->handle));

		if (TEST_FLAG(session_hosting_task->flags, _online_task_complete_bit))
		{
			bool succeeded = false;

			if (!TEST_FLAG(session_hosting_task->flags, _online_task_failed_bit))
			{
				if (online_connection_established())
				{
					DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMatchSessionGetInfo", 300);
					long result = XOnlineMatchSessionGetInfo(
						session_hosting_task->handle,
						&session->id,
						&session->key);
					xbox_memory_consumer_end();

					if (result >= 0)
					{
						NETWORK_EVENT(_network_event_level_verbose, ("online:session: XOnlineMatchSessionCreate task completed successfully"));

						XNetGetTitleXnAddr((XNADDR *)&session->host_address);
						succeeded = true;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("online:session: XOnlineMatchSessionGetInfo() failed w/ error 0x%08lX", result));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:session: XOnlineMatchSessionGetInfo() not called because we are not connected to Live"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:session: failed to create online session, online task experienced an error"));
			}

			if (!succeeded)
			{
				csmemset(session, 0, sizeof(s_advertised_game_session));
			}

			complete = true;
		}
		else
		{
			complete = false;
		}
	}
	else
	{
		complete = true;
	}

	return complete;
}

long online_session_update(s_advertised_game_session const *session)
{
	long task_index = NONE;

	match_assert(THIS_FILE, 353, session!=NULL);

	if (*((unsigned __int64 const *)&session->id) == 0)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:session: XOnlineMatchSessionUpdate would have failed because our session_id is ZERO"));
	}
	else if (online_task_count_by_type_and_controller(_online_task_session_update, k_any_controller) > k_maximum_concurrent_session_tasks)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:session: XOnlineMatchSessionUpdate two tasks are already in progress"));
	}
	else
	{
		task_index = online_get_new_task();
		s_online_task *task = online_task_try_and_get(task_index);

		if (task != NULL)
		{
			_XONLINE_ATTRIBUTE title_attributes[k_maximum_title_attributes];
			long title_attribute_count = matchmaking_session_build_title_xonline_attributes(
				&session->attributes.title_attributes,
				NUMBEROF(title_attributes),
				title_attributes);

			match_assert(THIS_FILE, 377, title_attribute_count<=NUMBEROF(title_attributes));

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMatchSessionUpdate", 379);
			long result = XOnlineMatchSessionUpdate(
				session->id,
				session->attributes.public_filled,
				session->attributes.public_open,
				session->attributes.private_filled,
				session->attributes.private_open,
				title_attribute_count,
				title_attributes,
				NULL,
				&task->handle);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				online_task_setup(task, _online_task_session_update, FLAG(_online_task_active_bit), k_no_controller);

				NETWORK_EVENT(_network_event_level_verbose, ("online:session: XOnlineMatchSessionUpdate task initiated successfully"));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:session: XOnlineMatchSessionUpdate() failed w/ error 0x%08lX", result));

				online_task_dispose(task_index);
				task_index = NONE;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:session: unable to allocate task resources for XOnlineMatchSessionUpdate"));
		}
	}

	return task_index;
}

bool online_session_update_complete(
	long session_update_task_index,
	bool *out_update_success)
{
	s_online_task *session_update_task = online_task_try_and_get(session_update_task_index);
	bool update_success = false;
	bool complete;

	match_assert(THIS_FILE, 425, out_update_success);

	if (session_update_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 430, session_update_task->type==_online_task_session_update);

		if (TEST_FLAG(session_update_task->flags, _online_task_complete_bit))
		{
			update_success = !TEST_FLAG(session_update_task->flags, _online_task_failed_bit);
			complete = true;
		}
		else
		{
			complete = false;
		}
	}
	else
	{
		complete = true;
	}

	*out_update_success = update_success;

	return complete;
}

bool online_session_dispose_has_genuine_failure(long index)
{
	bool failure = false;
	s_online_task *task = NULL;

	match_assert(THIS_FILE, 474, index!=NONE);

	task = online_task_try_and_get(index);
	long result = online_continue_task(task);

	if (result < 0 && !online_session_dispose_failure_is_ignorable(result))
	{
		failure = true;
	}

	return failure;
}

static bool online_session_dispose_failure_is_ignorable(long result)
{
	bool ignorable = false;

	if (result >= 0 || result == (long)XONLINE_E_MATCH_INVALID_SESSION_ID)
	{
		ignorable = true;
	}

	return ignorable;
}

long online_session_dispose(
	s_advertised_game_session const *session,
	bool *out_disposed_session)
{
	bool disposed = false;

	match_assert(THIS_FILE, 499, session!=NULL);
	match_assert(THIS_FILE, 500, out_disposed_session);

	if (online_task_count_by_type_and_controller(_online_task_session_delete, k_any_controller) > k_maximum_concurrent_session_tasks)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:session: more then one XOnlineMatchSessionDelete tasks are in progress!"));
	}

	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	if (online_task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMatchSessionDelete", 512);
		long result = XOnlineMatchSessionDelete(session->id, NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_session_delete, FLAG(_online_task_active_bit), k_no_controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:session: XOnlineMatchSessionDelete task initiated successfully"));
		}
		else
		{
			if (online_session_dispose_failure_is_ignorable(result))
			{
				NETWORK_EVENT(_network_event_level_verbose, (
					"online:session: XOnlineMatchSessionDelete task failed to initiate but has ignorable failure %s",
					online_error_get_string(result)));

				disposed = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"online:session: XOnlineMatchSessionDelete() failed w/ error %s",
					online_error_get_string(result)));
			}

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:session: failed to create XOnlineMatchSessionDelete disposal task"));
	}

	*out_disposed_session = disposed;

	return task_index;
}

long online_session_find(s_transport_secure_identifier const *session_id)
{
	long task_index;

	match_assert(THIS_FILE, 558, session_id!=NULL);

	if (online_task_count_by_type_and_controller(_online_task_session_find_from_id, k_any_controller) > k_maximum_concurrent_session_tasks)
	{
		NETWORK_EVENT(_network_event_level_warning, ("online:session: two XOnlineMatchSessionFindFromID tasks are already in progress"));

		task_index = NONE;
	}
	else
	{
		task_index = online_get_new_task();
		s_online_task *task = online_task_try_and_get(task_index);

		if (task != NULL)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMatchSessionFindFromID", 574);
			long result = XOnlineMatchSessionFindFromID(*session_id, NULL, &task->handle);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				online_task_setup(task, _online_task_session_find_from_id, FLAG(_online_task_active_bit), k_no_controller);

				NETWORK_EVENT(_network_event_level_verbose, ("online:session: XOnlineMatchSessionFindFromID task initiated successfully"));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:session: XOnlineMatchSessionFindFromID() failed w/ error 0x%08lX", result));

				online_task_dispose(task_index);
				task_index = NONE;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:session: failed to create XOnlineMatchSessionFindFromID task"));
		}
	}

	return task_index;
}

bool online_session_found(
	long task_index,
	s_advertised_game_session *session)
{
	s_online_task *task = online_task_try_and_get(task_index);
	bool found_session = false;

	match_assert(THIS_FILE, 609, session!=NULL);

	if (task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 614, task->type==_online_task_session_find_from_id);

		if (TEST_FLAG(task->flags, _online_task_complete_bit))
		{
			_XONLINE_MATCH_SEARCHRESULT **results;
			dword count;

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineMatchSearchGetResults", 622);
			long result = XOnlineMatchSearchGetResults(task->handle, &results, &count);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				if (count > 0)
				{
					csmemset(session, 0, sizeof(s_advertised_game_session));
					csmemcpy(&session->host_address, &results[0]->HostAddress, sizeof(s_transport_secure_address));
					csmemcpy(&session->key, &results[0]->KeyExchangeKey, sizeof(s_transport_secure_key));
					csmemcpy(&session->id, &results[0]->SessionID, sizeof(s_transport_secure_identifier));
					session->attributes.public_filled = results[0]->dwPublicFilled;
					session->attributes.public_open = results[0]->dwPublicOpen;
					session->attributes.private_filled = results[0]->dwPrivateFilled;
					session->attributes.private_open = results[0]->dwPrivateOpen;
					found_session = true;

					if (results[0]->dwNumAttributes == NUMBEROF(g_query_result_attributes))
					{
						s_query_results query_results;

						result = XOnlineMatchSearchParse(
							results[0],
							results[0]->dwNumAttributes,
							g_query_result_attributes,
							&query_results);

						if (result >= 0)
						{
							matchmaking_query_build_title_attributes(&query_results, &session->attributes.title_attributes);

							NETWORK_EVENT(_network_event_level_verbose, (
								"online:session: XOnlineMatchSessionFind successful\t%d\\%d public slots\t%d\\%d private slots",
								session->attributes.public_filled,
								session->attributes.public_open,
								session->attributes.private_filled,
								session->attributes.private_open));
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("online:session: XOnlineMatchSearchParse() failed to obtain title-specific session attributes for returned session"));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_verbose, (
							"online:session: XOnlineMatchSearchGetResults() found session but it had unexpected number of attributes (%d!=%d)",
							results[0]->dwNumAttributes,
							NUMBEROF(g_query_result_attributes)));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_verbose, ("online:session: XOnlineMatchSessionFind completed, session not found"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"online:session: XOnlineMatchSearchGetResults() failed w/ error 0x%08lX, #found sessions= [#%d]",
					result,
					count));
			}
		}
	}

	return found_session;
}

long online_session_find_friends_game_session(_XONLINE_FRIEND const *online_friend)
{
	match_assert(THIS_FILE, 702, online_friend!=NULL);

	return online_session_find(&online_friend->sessionID);
}
