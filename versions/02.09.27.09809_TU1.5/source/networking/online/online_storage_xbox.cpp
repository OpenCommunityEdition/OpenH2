/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_storage.h"
#include "networking/online/online_storage_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_storage_xbox.cpp"

enum
{
	k_server_path_length = 256,
	k_build_number = 9809,
};

enum
{
	XONLINESTORAGE_FACILITY_TEAMS = 3,
	XONLINESTORAGE_FACILITY_PER_TITLE = 4,
	XONLINESTORAGE_FACILITY_PER_USER_TITLE = 5
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XOnlineStorageCreateServerPath(dword dwFacility, unsigned __int64 qwUserID, unsigned __int64 qwTeamID, wchar_t const *wszStorageFileName, wchar_t *wszStorageServerPath, dword *pcchStorageServerPath);
	long __stdcall XOnlineStorageUploadFromMemory(dword dwFacility, dword dwUserIndex, wchar_t const *wszStorageFileName, s_file_time ftServerExpirationDate, byte *pbDataToUpload, dword cbDataToUpload, dword dwUploadFlags, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineStorageDownloadToMemory(dword dwFacility, dword dwUserIndex, wchar_t const *wszStoragePath, byte *pbReceiveBuffer, dword cbReceiveBuffer, dword dwDownloadFlags, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineStorageDownloadToMemoryGetResults(void *hTask, byte **ppbReceivedData, dword *pcbReceivedData, dword *pcbDataTotal, unsigned __int64 *pqwOwnerPuid, s_file_time *pftCreationDate);
	long __stdcall XOnlineStorageUploadByServerPath(dword dwFacility, dword dwUserIndex, wchar_t const *wszStorageFileName, s_file_time ftServerExpirationDate, char const *szDirectory, dword dwUploadFlags, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineStorageDownload(dword dwFacility, dword dwUserIndex, wchar_t const *wszStoragePath, char const *szInstallDirectory, dword dwDownloadFlags, void *hWorkEvent, void **phTask);
	long __stdcall XOnlineStorageGetProgress(void *hTask, dword *pdwPercentDone, unsigned __int64 *pqwNumerator, unsigned __int64 *pqwDenominator);
}

static dword get_xbox_live_facility(e_online_storage_location location);
static bool create_online_storage_server_path(
	e_online_storage_location location,
	s_xuid source_id,
	wchar_t const *filename,
	wchar_t *server_path,
	dword *server_path_length);

/* ---------- globals */

wchar_t const *k_online_storage_prerelease_folder_name = L"test";

/* ---------- private code */

static dword get_xbox_live_facility(e_online_storage_location location)
{
	dword facility = 0;

	switch (location)
	{
	case _online_storage_location_title:
		facility = XONLINESTORAGE_FACILITY_PER_TITLE;
		break;
	case _online_storage_location_user:
		facility = XONLINESTORAGE_FACILITY_PER_USER_TITLE;
		break;
	case _online_storage_location_team:
		facility = XONLINESTORAGE_FACILITY_TEAMS;
		break;
	default:
		match_unreachable(THIS_FILE, 43);
		break;
	}

	return facility;
}

static bool create_online_storage_server_path(
	e_online_storage_location location,
	s_xuid source_id,
	wchar_t const *filename,
	wchar_t *server_path,
	dword *server_path_length)
{
	match_assert(THIS_FILE, 57, filename);
	match_assert(THIS_FILE, 58, server_path);
	match_assert(THIS_FILE, 59, server_path_length>0);

	bool result = true;
	dword facility = get_xbox_live_facility(location);
	unsigned __int64 user_identifier = 0;
	unsigned __int64 team_identifier = 0;
	wchar_t folder[k_server_path_length];
	wchar_t server_filename[k_server_path_length];

	if (facility == XONLINESTORAGE_FACILITY_PER_TITLE)
	{
		if (online_should_use_prerelease_settings() || false)
		{
			ustrnzcpy(folder, k_online_storage_prerelease_folder_name, k_server_path_length);
		}
		else
		{
			usnzprintf(folder, k_server_path_length, L"%d", k_build_number);
		}
	}
	else
	{
		ustrnzcpy(folder, L"", k_server_path_length);
	}

	if (ustrnlen(folder, k_server_path_length) > 0)
	{
		usnzprintf(server_filename, k_server_path_length, L"%s/%s", folder, filename);
	}
	else
	{
		ustrnzcpy(server_filename, filename, k_server_path_length);
	}

	if (facility == XONLINESTORAGE_FACILITY_TEAMS)
	{
		team_identifier = source_id.userid;
	}
	else
	{
		user_identifier = source_id.userid;
	}

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStorageCreateServerPath", 110);
	long hr = XOnlineStorageCreateServerPath(
		facility,
		user_identifier,
		team_identifier,
		server_filename,
		server_path,
		server_path_length);
	xbox_memory_consumer_end();

	if (hr < 0)
	{
		result = false;

		switch (hr)
		{
		case XONLINE_E_STORAGE_INVALID_FACILITY:
			NETWORK_EVENT(_network_event_level_error, ("online:storage: XOnlineStorageCreateServerPath() failed w/ error XONLINE_E_STORAGE_INVALID_FACILITY"));
			break;
		case ERROR_INSUFFICIENT_BUFFER:
			NETWORK_EVENT(_network_event_level_error, ("online:storage: XOnlineStorageCreateServerPath() failed w/ error ERROR_INSUFFICIENT_BUFFER"));
			break;
		default:
			NETWORK_EVENT(_network_event_level_error, ("online:storage: XOnlineStorageCreateServerPath() failed w/ error 0x%08lX", hr));
			break;
		}
	}

	return result;
}

/* ---------- public code */

e_online_storage_request_results online_storage_start_buffer_upload(
	e_controller_index controller_index,
	e_online_storage_location location,
	s_xuid source_id,
	wchar_t const *filename,
	byte *source_buffer,
	long source_buffer_length,
	long *result_index)
{
	match_assert(THIS_FILE, 149, source_buffer);
	match_assert(THIS_FILE, 150, source_buffer_length>0);
	match_assert(THIS_FILE, 151, result_index);

	e_online_storage_request_results result = _online_storage_request_unknown_error;
	*result_index = NONE;

	dword facility = get_xbox_live_facility(location);
	wchar_t server_path[k_server_path_length];
	dword server_path_length = k_server_path_length;

	if (create_online_storage_server_path(location, source_id, filename, server_path, &server_path_length))
	{
		long task_index = online_get_new_task();
		s_online_task *online_task = online_task_try_and_get(task_index);

		if (online_task != NULL)
		{
			s_file_time filetime;
			filetime.low_date_time = 0;
			filetime.high_date_time = 0;

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStorageUploadFromMemory", 172);
			long hr = XOnlineStorageUploadFromMemory(
				facility,
				controller_index,
				server_path,
				filetime,
				source_buffer,
				source_buffer_length,
				0,
				NULL,
				&online_task->handle);
			xbox_memory_consumer_end();

			if (hr >= 0)
			{
				*result_index = task_index;
				result = _online_storage_request_success;
				online_task_setup(online_task, _online_task_network_storage_upload_buffer, FLAG(_online_task_active_bit), controller_index);

				NETWORK_EVENT(_network_event_level_message, (
					"online:storage: XOnlineStorageUploadFromMemory task initialized, %d bytes to facility 0x%08X path %S",
					source_buffer_length,
					facility,
					server_path));
			}
			else
			{
				switch (hr)
				{
				case E_OUTOFMEMORY:
				case XONLINE_E_NO_SESSION:
				case XONLINE_E_USER_NOT_LOGGED_ON:
				case XONLINE_E_NOT_INITIALIZED:
				case XONLINE_E_NO_USER:
				case XONLINE_E_OUT_OF_MEMORY:
					result = _online_storage_request_service_error;
					break;
				case XONLINE_E_NO_GUEST_ACCESS:
				case XONLINE_E_STORAGE_ACCESS_DENIED:
					result = _online_storage_request_permission_error;
					break;
				case XONLINE_E_STORAGE_CANNOT_FIND_PATH:
				case XONLINE_E_STORAGE_INVALID_STORAGE_PATH:
				case XONLINE_E_STORAGE_INVALID_FACILITY:
					result = _online_storage_request_location_error;
					break;
				default:
					result = _online_storage_request_unknown_error;
					break;
				}

				NETWORK_EVENT(_network_event_level_error, ("online:storage: XOnlineStorageUploadFromMemory() failed w/ error 0x%08lX", hr));

				online_task_dispose(task_index);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:storage: failed to allocate task resources for XOnlineStorageUploadFromMemory"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:storage: failed to create_online_storage_server_path for XOnlineStorageUploadFromMemory"));
	}

	return result;
}

e_online_storage_request_results online_storage_start_buffer_download(
	e_controller_index controller_index,
	e_online_storage_location location,
	s_xuid source_id,
	wchar_t const *filename,
	byte *desintation_buffer,
	long desintation_buffer_length,
	long *result_index)
{
	match_assert(THIS_FILE, 256, desintation_buffer);
	match_assert(THIS_FILE, 257, desintation_buffer_length>0);
	match_assert(THIS_FILE, 258, result_index);

	*result_index = NONE;
	e_online_storage_request_results result = _online_storage_request_unknown_error;

	dword facility = get_xbox_live_facility(location);
	wchar_t server_path[k_server_path_length];
	dword server_path_length = k_server_path_length;

	if (create_online_storage_server_path(location, source_id, filename, server_path, &server_path_length))
	{
		long task_index = online_get_new_task();
		s_online_task *online_task = online_task_try_and_get(task_index);

		if (online_task != NULL)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStorageDownloadToMemory", 275);
			long hr = XOnlineStorageDownloadToMemory(
				facility,
				controller_index,
				server_path,
				desintation_buffer,
				desintation_buffer_length,
				0,
				NULL,
				&online_task->handle);
			xbox_memory_consumer_end();

			if (hr >= 0)
			{
				*result_index = task_index;
				result = _online_storage_request_success;
				online_task_setup(online_task, _online_task_network_storage_download_buffer, FLAG(_online_task_active_bit), controller_index);

				NETWORK_EVENT(_network_event_level_message, (
					"online:storage: XOnlineStorageDownloadToMemory task initialized from facility 0x%08X path %S",
					facility,
					server_path));
			}
			else
			{
				switch (hr)
				{
				case E_OUTOFMEMORY:
				case XONLINE_E_NO_SESSION:
				case XONLINE_E_USER_NOT_LOGGED_ON:
				case XONLINE_E_NOT_INITIALIZED:
				case XONLINE_E_NO_USER:
				case XONLINE_E_OUT_OF_MEMORY:
					result = _online_storage_request_service_error;
					break;
				case XONLINE_E_NO_GUEST_ACCESS:
				case XONLINE_E_STORAGE_ACCESS_DENIED:
					result = _online_storage_request_permission_error;
					break;
				case XONLINE_E_STORAGE_CANNOT_FIND_PATH:
				case XONLINE_E_STORAGE_INVALID_STORAGE_PATH:
				case XONLINE_E_STORAGE_INVALID_FACILITY:
					result = _online_storage_request_location_error;
					break;
				case XONLINE_E_STORAGE_FILE_NOT_FOUND:
				case XONLINE_E_STORAGE_FILE_IS_ELSEWHERE:
					result = _online_storage_request_file_not_found;
					break;
				default:
					result = _online_storage_request_unknown_error;
					break;
				}

				NETWORK_EVENT(_network_event_level_error, ("online:storage: XOnlineStorageDownloadToMemory() failed w/ error 0x%08lX", hr));

				online_task_dispose(task_index);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:storage: failed to allocate task resources for XOnlineStorageDownloadToMemory"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:storage: failed to create_online_storage_server_path for XOnlineStorageDownloadToMemory"));
	}

	return result;
}

e_online_storage_request_results online_storage_conclude_buffer_download_task(
	long index,
	dword *bytes_found,
	dword *bytes_recieved)
{
	s_online_task *task = online_task_try_and_get(index);
	match_assert(THIS_FILE, 357, task);

	byte *data = NULL;
	unsigned __int64 owner;
	s_file_time creation_date;
	e_online_storage_request_results result = _online_storage_request_success;

	DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStorageDownloadToMemoryGetResults", 364);
	long hr = XOnlineStorageDownloadToMemoryGetResults(
		task->handle,
		&data,
		bytes_recieved,
		bytes_found,
		&owner,
		&creation_date);
	xbox_memory_consumer_end();

	if (hr >= 0)
	{
		NETWORK_EVENT(_network_event_level_message, (
			"online:storage: XOnlineStorageDownloadToMemory task succeeded, %d bytes received (%d bytes found)",
			*bytes_recieved,
			*bytes_found));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("XOnlineStorageDownloadToMemoryGetResults failed w/ error 0x%08lX", hr));

		SET_FLAG(task->flags, _online_task_failed_bit, true);

		/* an original bug: this result hides the one that is returned, so the caller always hears of success */
		e_online_storage_request_results result = _online_storage_request_unknown_error;
		switch (hr)
		{
		case 0:
		case XONLINETASK_S_SUCCESS:
			result = _online_storage_request_success;
			break;
		case E_OUTOFMEMORY:
		case XONLINE_E_NO_SESSION:
		case XONLINE_E_USER_NOT_LOGGED_ON:
		case XONLINE_E_NOT_INITIALIZED:
		case XONLINE_E_NO_USER:
		case XONLINE_E_OUT_OF_MEMORY:
			result = _online_storage_request_service_error;
			break;
		case XONLINE_E_NO_GUEST_ACCESS:
		case XONLINE_E_STORAGE_ACCESS_DENIED:
			result = _online_storage_request_permission_error;
			break;
		case XONLINE_E_STORAGE_CANNOT_FIND_PATH:
		case XONLINE_E_STORAGE_INVALID_STORAGE_PATH:
		case XONLINE_E_STORAGE_INVALID_FACILITY:
			result = _online_storage_request_location_error;
			break;
		case XONLINE_E_STORAGE_FILE_NOT_FOUND:
		case XONLINE_E_STORAGE_FILE_IS_ELSEWHERE:
			result = _online_storage_request_file_not_found;
			break;
		default:
			result = _online_storage_request_unknown_error;
			break;
		}
	}

	return result;
}

e_online_storage_request_results online_storage_start_package_upload(
	e_controller_index controller_index,
	e_online_storage_location location,
	s_xuid source_id,
	wchar_t const *filename,
	char const *local_source_folder,
	long *result_index)
{
	match_assert(THIS_FILE, 434, local_source_folder);
	match_assert(THIS_FILE, 435, result_index);

	*result_index = NONE;
	e_online_storage_request_results result = _online_storage_request_unknown_error;

	dword facility = get_xbox_live_facility(location);
	wchar_t server_path[k_server_path_length];
	dword server_path_length = k_server_path_length;

	if (create_online_storage_server_path(location, source_id, filename, server_path, &server_path_length))
	{
		long task_index = online_get_new_task();
		s_online_task *online_task = online_task_try_and_get(task_index);

		if (online_task != NULL)
		{
			s_file_time filetime;
			csmemset(&filetime, 0, sizeof(filetime));

			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStorageUploadByServerPath", 456);
			long hr = XOnlineStorageUploadByServerPath(
				facility,
				controller_index,
				server_path,
				filetime,
				local_source_folder,
				0,
				NULL,
				&online_task->handle);
			xbox_memory_consumer_end();

			if (hr >= 0)
			{
				*result_index = task_index;
				result = _online_storage_request_success;
				/* the original has the type of the download here as well */
				online_task_setup(online_task, _online_task_network_storage_download_package, FLAG(_online_task_active_bit), controller_index);

				NETWORK_EVENT(_network_event_level_message, (
					"online:storage: XOnlineStorageUploadByServerPath task initialized, folder %s to facility 0x%08X path %S",
					local_source_folder,
					facility,
					server_path));
			}
			else
			{
				switch (hr)
				{
				case E_OUTOFMEMORY:
				case XONLINE_E_NO_SESSION:
				case XONLINE_E_USER_NOT_LOGGED_ON:
				case XONLINE_E_NOT_INITIALIZED:
				case XONLINE_E_NO_USER:
				case XONLINE_E_OUT_OF_MEMORY:
					result = _online_storage_request_service_error;
					break;
				case XONLINE_E_NO_GUEST_ACCESS:
				case XONLINE_E_STORAGE_ACCESS_DENIED:
					result = _online_storage_request_permission_error;
					break;
				case XONLINE_E_STORAGE_CANNOT_FIND_PATH:
				case XONLINE_E_STORAGE_INVALID_STORAGE_PATH:
				case XONLINE_E_STORAGE_INVALID_FACILITY:
					result = _online_storage_request_location_error;
					break;
				case XONLINE_E_STORAGE_FILE_NOT_FOUND:
				case XONLINE_E_STORAGE_FILE_IS_ELSEWHERE:
					result = _online_storage_request_file_not_found;
					break;
				default:
					result = _online_storage_request_unknown_error;
					break;
				}

				NETWORK_EVENT(_network_event_level_error, ("online:storage: XOnlineStorageUploadByServerPath() failed w/ error 0x%08lX", hr));

				online_task_dispose(task_index);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:storage: failed to allocate task resources for XOnlineStorageUploadByServerPath"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:storage: failed to create_online_storage_server_path for XOnlineStorageUploadByServerPath"));
	}

	return result;
}

e_online_storage_request_results online_storage_start_package_download(
	e_controller_index controller_index,
	e_online_storage_location location,
	s_xuid source_id,
	wchar_t const *filename,
	char const *local_destination_folder,
	long *result_index)
{
	match_assert(THIS_FILE, 540, local_destination_folder);
	match_assert(THIS_FILE, 541, result_index);

	*result_index = NONE;
	e_online_storage_request_results result = _online_storage_request_unknown_error;

	dword facility = get_xbox_live_facility(location);
	wchar_t server_path[k_server_path_length];
	dword server_path_length = k_server_path_length;

	if (create_online_storage_server_path(location, source_id, filename, server_path, &server_path_length))
	{
		long task_index = online_get_new_task();
		s_online_task *online_task = online_task_try_and_get(task_index);

		if (online_task != NULL)
		{
			DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStorageDownload", 558);
			long hr = XOnlineStorageDownload(
				facility,
				controller_index,
				server_path,
				local_destination_folder,
				0,
				NULL,
				&online_task->handle);
			xbox_memory_consumer_end();

			if (hr >= 0)
			{
				*result_index = task_index;
				result = _online_storage_request_success;
				online_task_setup(online_task, _online_task_network_storage_download_package, FLAG(_online_task_active_bit), controller_index);

				NETWORK_EVENT(_network_event_level_message, (
					"online:storage: XOnlineStorageDownload task initialized to folder %s from facility 0x%08X path %S",
					local_destination_folder,
					facility,
					server_path));
			}
			else
			{
				switch (hr)
				{
				case E_OUTOFMEMORY:
				case XONLINE_E_NO_SESSION:
				case XONLINE_E_USER_NOT_LOGGED_ON:
				case XONLINE_E_NOT_INITIALIZED:
				case XONLINE_E_NO_USER:
				case XONLINE_E_OUT_OF_MEMORY:
					result = _online_storage_request_service_error;
					break;
				case XONLINE_E_NO_GUEST_ACCESS:
				case XONLINE_E_STORAGE_ACCESS_DENIED:
					result = _online_storage_request_permission_error;
					break;
				case XONLINE_E_STORAGE_CANNOT_FIND_PATH:
				case XONLINE_E_STORAGE_INVALID_STORAGE_PATH:
				case XONLINE_E_STORAGE_INVALID_FACILITY:
					result = _online_storage_request_location_error;
					break;
				case XONLINE_E_STORAGE_FILE_NOT_FOUND:
				case XONLINE_E_STORAGE_FILE_IS_ELSEWHERE:
					result = _online_storage_request_file_not_found;
					break;
				default:
					result = _online_storage_request_unknown_error;
					break;
				}

				NETWORK_EVENT(_network_event_level_error, ("online:storage: XOnlineStorageDownload() failed w/ error 0x%08lX", hr));

				online_task_dispose(task_index);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:storage: failed to allocate task resources for XOnlineStorageDownload"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:storage: failed to create_online_storage_server_path for XOnlineStorageDownload"));
	}

	return result;
}

bool online_storage_get_progress_ratio(long index, real *progress_ratio)
{
	match_assert(THIS_FILE, 638, progress_ratio);

	bool result = false;
	*progress_ratio = 0.0f;

	s_online_task *task = online_task_try_and_get(index);
	if (task != NULL)
	{
		dword percent;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineStorageGetProgress", 647);
		long hr = XOnlineStorageGetProgress(task->handle, &percent, NULL, NULL);
		xbox_memory_consumer_end();

		if (hr >= 0)
		{
			*progress_ratio = (real)percent / 100.0f;
			result = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:storage: XOnlineStorageGetProgress() failed w/ error 0x%08lX", hr));
		}
	}

	return result;
}
