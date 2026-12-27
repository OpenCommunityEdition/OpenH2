/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "game/players.h"
#include "input/controllers.h"
#include "networking/network_event.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_statistics.h"
#include "networking/online/online_statistics_xbox.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_statistics_xbox.cpp"

enum
{
	k_maximum_arbitration_report_procedures = 1000
};

enum
{
	XONLINE_ARB_REGISTER_FLAG_TIME_EXTENDABLE = 0x00000004,
	XONLINE_ARB_REGISTER_FLAG_HOST_FORWARDS_PACKETS = 0x00000008,
	XONLINE_ARB_REGISTER_FLAG_TEAMS = 0x00000010,

	XONLINE_ARB_REPORT_FLAG_WAS_HOST = 0x00000001,
	XONLINE_ARB_REPORT_FLAG_VOLUNTARILY_QUITTING = 0x00000002
};

/* ---------- macros */

#define VALID_HANDLE(handle) ((handle) != NULL && (handle) != (void *)NONE)

/* ---------- types */

struct s_online_arbitration_session_id
{
	s_transport_secure_identifier session_id;
	unsigned __int64 round_id;
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XOnlineStatRead(dword dwNumStatSpecs, s_online_stat_spec *pStatSpecs, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineStatReadGetResult(void *hTask, dword dwNumStatSpecs, s_online_stat_spec *pStatSpecs, dword dwExtraBufferSize, byte *pExtraBuffer);
	long __stdcall XOnlineStatWrite(dword dwNumStatSpecs, s_online_stat_spec *pStatSpecs, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineStatWriteGetResult(void *hTask, void **phServerFileReference, void **prgReferences, dword *pdwReferences);
	long __stdcall XOnlineStatReset(s_xuid xuidUser, dword dwLeaderBoardID, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineStatLeaderEnumerate(_XONLINE_STAT_USER const *pUserPivot, dword dwPageStart, dword dwUserCount, dword dwLeaderBoardID, dword dwStatCount, word *pStatIDs, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineStatLeaderEnumerateGetResults(void *hTask, dword dwUserCount, _XONLINE_STAT_USER *pUsers, dword dwStatCount, s_online_stat *pStats, dword *pdwLeaderboardSize, dword *pdwReturnedResults, dword dwExtraBufferSize, byte *pExtraBuffer);
	long __stdcall XOnlineArbitrationCreateRoundID(s_online_arbitration_round_id *pqwRoundID);
	long __stdcall XOnlineArbitrationRegister(s_online_arbitration_session_id const *pArbID, word wMaxRoundSeconds, dword dwFlags, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineArbitrationReport(s_online_arbitration_session_id const *pArbID, dword dwNumStatProcs, s_online_stat_procedure const *pStatProcs, void const *pReportData, dword dwFlags, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineArbitrationExtendRound(s_online_arbitration_session_id const *pArbID, word wMaxSecondsFromNow, void *hWorkEvent, void **phTask);
}

/* ---------- public code */

long online_statsblock_retrieve(s_online_stat_spec *const player_stats, word player_count)
{
	long task_index = NONE;
	bool valid_players = true;

	match_assert(THIS_FILE, 33, player_stats!= NULL);
	match_assert(THIS_FILE, 34, player_count>0);

	for (long i = 0; i < player_count; i++)
	{
		if (player_identifier_is_fake(&player_stats[i].identifier))
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: online_statsblock_retrieve() called with fake player identifier, failing"));
			valid_players = false;
			break;
		}

		if (player_identifier_is_guest(&player_stats[i].identifier))
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: online_statsblock_retrieve() called with guest player identifier, failing"));
			valid_players = false;
			break;
		}
	}

	if (valid_players)
	{
		task_index = online_get_new_task();
		s_online_task *task = online_task_try_and_get(task_index);

		if (task != NULL)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStatRead", 63);
			long result = XOnlineStatRead(player_count, player_stats, NULL, &task->handle);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				online_task_setup(task, _online_task_stats_get, FLAG(_online_task_active_bit), k_no_controller);

				NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineStatRead task initialized successfully"));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineStatRead() failed w/ error 0x%08lX", result));

				online_task_dispose(task_index);
				task_index = NONE;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: failed to allocate task resources for XOnlineStatRead"));
		}
	}

	return task_index;
}

bool online_statsblock_retrieved(long task_index, s_online_stat_spec *const player_stats, word player_count, byte *buffer, word buffer_size)
{
	s_online_task *task = online_task_try_and_get(task_index);
	bool success = false;

	match_assert(THIS_FILE, 105, player_stats!=NULL);
	match_assert(THIS_FILE, 106, player_count>0);

	if (task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 111, task->type==_online_task_stats_get);
		match_assert(THIS_FILE, 112, VALID_HANDLE(task->handle));

		if ((task->flags & FLAG(_online_task_partial_results_bit)) || (task->flags & FLAG(_online_task_complete_bit)))
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStatReadGetResult", 122);
			long result = XOnlineStatReadGetResult(task->handle, player_count, player_stats, buffer_size, buffer);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineStatsReadGetResult succeeded"));
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineStatReadGetResult() failed w/ error 0x%08lX", result));
			}
		}
	}

	return success;
}

long online_statsblock_set(s_online_stat_spec *const player_stats, word player_count)
{
	long index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(index);

	match_assert(THIS_FILE, 150, player_stats!= NULL);
	match_assert(THIS_FILE, 151, player_count>0);

	if (task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStatWrite", 157);
		long result = XOnlineStatWrite(player_count, player_stats, NULL, &task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(task, _online_task_stats_set, FLAG(_online_task_active_bit), k_no_controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineStatWrite task initialized successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineStatWrite() failed w/ error 0x%08lX", result));

			online_task_dispose(index);
			index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: failed to allocate task resources for XOnlineStatWrite"));
	}

	return index;
}

bool online_statsblock_set_complete(long task_index, s_online_stat_spec *const player_stats)
{
	s_online_task *task = online_task_try_and_get(task_index);
	bool success = false;

	match_assert(THIS_FILE, 195, player_stats!=NULL);

	if (task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 200, task->type==_online_task_stats_set);
		match_assert(THIS_FILE, 201, VALID_HANDLE(task->handle));

		if ((task->flags & FLAG(_online_task_partial_results_bit)) || (task->flags & FLAG(_online_task_complete_bit)))
		{
			dword reference_count;
			void *references;
			void *server_file_reference;

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStatWriteGetResult", 214);
			long result = XOnlineStatWriteGetResult(task->handle, &server_file_reference, &references, &reference_count);
			xbox_memory_consumer_end();

			if (result >= 0)
			{
				NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineStatWriteGetResult succeeded"));
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineStatWriteGetResult() failed w/ error 0x%08lX", result));
			}
		}
	}

	return success;
}

bool online_player_stats_reset(s_player_identifier const *player_identifier, s_leaderboard_identifier const *leaderboard_identifier)
{
	bool success = false;
	long index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(index);

	match_assert(THIS_FILE, 241, player_identifier!=NULL);
	match_assert(THIS_FILE, 242, leaderboard_identifier!=NULL);

	if (task != NULL)
	{
		s_xuid user;
		csmemset(&user, 0, sizeof(user));
		csmemcpy(&user, player_identifier, sizeof(s_player_identifier));
		dword leaderboard = leaderboard_identifier->value;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStatReset", 256);
		long result = XOnlineStatReset(user, leaderboard, NULL, &task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(task, _online_task_stats_reset, FLAG(_online_task_active_bit) | FLAG(_online_task_automatic_disposal_bit), k_no_controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineStatReset task initialized successfully"));
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineStatReset() failed w/ error 0x%08lX", result));

			online_task_dispose(index);
			index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: failed to allocate task resources for XOnlineStatReset"));
	}

	return success;
}

long online_begin_leaderboard_query_absolute_range(dword leaderboard_id, word player_count, word *const statids, word stat_count)
{
	long index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(index);

	match_assert(THIS_FILE, 335, player_count>0);
	match_assert(THIS_FILE, 336, statids!=NULL);
	match_assert(THIS_FILE, 337, stat_count>0);

	if (task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStatLeaderEnumerate", 343);
		long result = XOnlineStatLeaderEnumerate(NULL, 0, player_count, leaderboard_id, stat_count, statids, NULL, &task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(task, _online_task_leaderboard_query, FLAG(_online_task_active_bit), k_no_controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineStatLeaderEnumerate task initialized successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineStatLeaderEnumerate() failed w/ error 0x%08lX", result));

			online_task_dispose(index);
			index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: failed to allocate task resources for XOnlineStatsLeaderEnumerate"));
	}

	return index;
}

long online_begin_leaderboard_query_relative_range(dword leaderboard_id, _XONLINE_STAT_USER const *base_player, word player_count, word *const statids, word stat_count)
{
	long index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(index);

	match_assert(THIS_FILE, 390, base_player!=NULL);
	match_assert(THIS_FILE, 391, player_count>0);
	match_assert(THIS_FILE, 392, statids!=NULL);
	match_assert(THIS_FILE, 393, stat_count>0);

	if (task != NULL)
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStatLeaderEnumerate", 399);
		long result = XOnlineStatLeaderEnumerate(base_player, 0, player_count, leaderboard_id, stat_count, statids, NULL, &task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(task, _online_task_leaderboard_query, FLAG(_online_task_active_bit), k_no_controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineStatLeaderEnumerate task initialized successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineStatLeaderEnumerate() failed w/ error 0x%08lX", result));

			online_task_dispose(index);
			index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: failed to allocate task resources for XOnlineStatsLeaderEnumerate"));
	}

	return index;
}

void online_leaderboard_query_get_results(long query_task_index, word maximum_player_count, _XONLINE_STAT_USER *const players, word stat_count, s_online_stat *const player_stats, word *number_of_returned_players, dword *total_players_in_leaderboard)
{
	s_online_task *query_task = online_task_try_and_get(query_task_index);

	match_assert(THIS_FILE, 447, maximum_player_count>0);
	match_assert(THIS_FILE, 448, players!=NULL);
	match_assert(THIS_FILE, 449, stat_count>0);
	match_assert(THIS_FILE, 450, player_stats!=NULL);
	match_assert(THIS_FILE, 451, number_of_returned_players!=NULL);
	match_assert(THIS_FILE, 452, total_players_in_leaderboard!=NULL);

	*number_of_returned_players = 0;
	*total_players_in_leaderboard = 0;

	if (query_task != NULL && online_connection_established())
	{
		match_assert(THIS_FILE, 462, query_task->type==_online_task_leaderboard_query);
		match_assert(THIS_FILE, 463, VALID_HANDLE(query_task->handle));
		match_assert(THIS_FILE, 464, online_task_get_status(query_task_index)==_online_task_complete_success);

		dword returned_players;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStatLeaderEnumerateGetResults", 466);
		long result = XOnlineStatLeaderEnumerateGetResults(query_task->handle, maximum_player_count, players, stat_count, player_stats, total_players_in_leaderboard, &returned_players, 0, NULL);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineStatLeaderEnumerateGetResults succeeded & returned #%d\\%d players", returned_players, total_players_in_leaderboard));
			*number_of_returned_players = static_cast<word>(returned_players);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("XOnlineStatLeaderEnumerateGetResults() failed w/ error 0x%08lX", result));
			*number_of_returned_players = 0;
			*total_players_in_leaderboard = 0;
		}
	}
}

bool online_arbitration_create_round_id(s_online_arbitration_round_id *id)
{
	bool success = false;

	match_assert(THIS_FILE, 502, id!=NULL);

	if (online_connection_established())
	{
		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineArbitrationCreateRoundID", 507);
		long result = XOnlineArbitrationCreateRoundID(id);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineArbitrationCreateRoundID succeeded & returned %016I64x", id->value));
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineArbitrationCreateRoundID() failed w/ error 0x%08lX", result));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineArbitrationCreateRoundID() not called because we are not connected to Live"));
	}

	return success;
}

long online_arbitration_register(s_transport_secure_identifier const *session_id, s_online_arbitration_round_id const *round_id, long round_length_seconds, bool is_clan_based)
{
	long index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(index);

	match_assert(THIS_FILE, 540, session_id!= NULL);
	match_assert(THIS_FILE, 541, round_id>0);
	match_assert(THIS_FILE, 542, round_length_seconds<k_unsigned_short_max);

	if (task != NULL)
	{
		s_online_arbitration_session_id arb_id;
		csmemcpy(&arb_id.session_id, session_id, sizeof(s_transport_secure_identifier));
		arb_id.round_id = round_id->value;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineArbitrationRegister", 555);
		long result = XOnlineArbitrationRegister(&arb_id, static_cast<word>(round_length_seconds), (is_clan_based ? XONLINE_ARB_REGISTER_FLAG_TEAMS : 0) | (XONLINE_ARB_REGISTER_FLAG_TIME_EXTENDABLE | XONLINE_ARB_REGISTER_FLAG_HOST_FORWARDS_PACKETS), NULL, &task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(task, _online_task_stats_get, FLAG(_online_task_active_bit), k_no_controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineArbitrationRegister task initialized successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineArbitrationRegister() failed w/ error 0x%08lX", result));

			online_task_dispose(index);
			index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: failed to allocate task resources for XOnlineArbitrationRegister"));
	}

	return index;
}

long online_arbitration_report(s_transport_secure_identifier const *session_id, s_online_arbitration_round_id const *round_id, long procedure_count, s_online_stat_procedure *procedures, bool is_host, bool voluntarily_quitting)
{
	bool valid_players = true;
	long index = NONE;

	for (long i = 0; i < procedure_count; i++)
	{
		s_player_identifier const *player = NULL;

		if (procedures[i].type == _online_stat_procedure_update_replace || procedures[i].type == _online_stat_procedure_update_increment)
		{
			player = &procedures[i].identifier;
		}
		else if (procedures[i].type == _online_stat_procedure_conditional)
		{
			player = &procedures[i].identifier;
		}

		if (player_identifier_is_fake(player))
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: online_arbitration_report() called with fake player identifier"));
			valid_players = false;
			break;
		}

		if (player_identifier_is_guest(player))
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: online_arbitration_report() called with guest player identifier"));
			valid_players = false;
			break;
		}
	}

	if (valid_players)
	{
		if (procedure_count <= k_maximum_arbitration_report_procedures)
		{
			index = online_get_new_task();
			s_online_task *task = online_task_try_and_get(index);

			match_assert(THIS_FILE, 648, session_id!= NULL);
			match_assert(THIS_FILE, 649, round_id>0);

			if (task != NULL)
			{
				s_online_arbitration_session_id arb_id;
				csmemcpy(&arb_id.session_id, session_id, sizeof(s_transport_secure_identifier));
				arb_id.round_id = round_id->value;

				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineArbitrationReport", 677);
				long result = XOnlineArbitrationReport(
					&arb_id,
					voluntarily_quitting ? 0 : procedure_count,
					procedures,
					NULL,
					(is_host ? XONLINE_ARB_REPORT_FLAG_WAS_HOST : 0) | (voluntarily_quitting ? XONLINE_ARB_REPORT_FLAG_VOLUNTARILY_QUITTING : 0),
					NULL,
					&task->handle);
				xbox_memory_consumer_end();

				if (result >= 0)
				{
					online_task_setup(task, _online_task_stats_get, FLAG(_online_task_active_bit), k_no_controller);

					NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineArbitrationReport task initialized successfully"));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineArbitrationReport() failed w/ error 0x%08lX", result));

					online_task_dispose(index);
					index = NONE;
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("online:stats: failed to allocate task resources for XOnlineArbitrationReport"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: attempting to report [%d] stat procedures, limit is %d", procedure_count, k_maximum_arbitration_report_procedures));
		}
	}

	return index;
}

bool online_arbitration_extend_is_failure_ignorable(long index)
{
	bool ignorable = false;
	s_online_task *task = NULL;

	match_assert(THIS_FILE, 724, index!=NONE);

	task = online_task_try_and_get(index);
	long result = online_continue_task(task);

	if (result == XONLINE_E_ARBITRATION_TIME_EXTENSION_NOT_ALLOWED)
	{
		ignorable = true;
	}

	return ignorable;
}

long online_arbitration_extend(s_transport_secure_identifier const *session_id, s_online_arbitration_round_id const *round_id, long round_extension_seconds)
{
	long index = online_get_new_task();
	s_online_task *task = online_task_try_and_get(index);

	match_assert(THIS_FILE, 746, session_id!= NULL);
	match_assert(THIS_FILE, 747, round_id!=NULL);
	match_assert(THIS_FILE, 748, round_extension_seconds<k_unsigned_short_max);

	if (task != NULL)
	{
		s_online_arbitration_session_id arb_id;
		csmemcpy(&arb_id.session_id, session_id, sizeof(s_transport_secure_identifier));
		arb_id.round_id = round_id->value;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineArbitrationExtendRound", 761);
		long result = XOnlineArbitrationExtendRound(&arb_id, static_cast<word>(round_extension_seconds), NULL, &task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(task, _online_task_stats_get, FLAG(_online_task_active_bit), k_no_controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:stats: XOnlineArbitrationExtendRound task initialized successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:stats: XOnlineArbitrationExtendRound() failed w/ error 0x%08lX", result));

			online_task_dispose(index);
			index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:stats: failed to allocate task resources for XOnlineArbitrationExtendRound"));
	}

	return index;
}
