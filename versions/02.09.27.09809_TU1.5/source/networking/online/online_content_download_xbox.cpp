/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "main/console.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "networking/online/online_content_download_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\online_content_download_xbox.cpp"

enum
{
	ERROR_FILE_NOT_FOUND = 2,
	ERROR_NO_MORE_FILES = 18
};

enum
{
	k_downloaded_content_filter = 1
};

#define INVALID_HANDLE_VALUE ((void *)-1)

/* ---------- types */

struct _WIN32_FIND_DATAA
{
	dword dwFileAttributes;
	s_file_time ftCreationTime;
	s_file_time ftLastAccessTime;
	s_file_time ftLastWriteTime;
	dword nFileSizeHigh;
	dword nFileSizeLow;
	dword dwReserved0;
	dword dwReserved1;
	char cFileName[260];
	char cAlternateFileName[14];
};

struct _XCONTENT_FIND_DATA
{
	_WIN32_FIND_DATAA wfd;
	unsigned __int64 qwOfferingId;
	dword dwFlags;
	char szContentDirectory[260];
	wchar_t szDisplayName[128];
};

/* ---------- prototypes */

extern "C"
{
	dword __stdcall GetLastError(void);
	void __stdcall SetLastError(dword error_code);
	int __stdcall XFindClose(void *find_handle);
	void *__stdcall XFindFirstContent(char const *root_path, dword flag_filter, _XCONTENT_FIND_DATA *find_data);
	int __stdcall XFindNextContent(void *find_handle, _XCONTENT_FIND_DATA *find_data);
	long __stdcall XOnlineOfferingIsNewContentAvailable(dword bit_filter, void *work_event, void **task_handle);
}

static void xbox_to_halo_downloaded_content(_XCONTENT_FIND_DATA *find_data, s_downloaded_content *content);
static dword halo_to_xbox_content_filter(long content_filter);

/* ---------- globals */

static bool g_new_content_available = false;

/* ---------- code */

long online_content_search_for_new_content(void)
{
	long task_index = online_get_new_task();
	s_online_task *online_task = online_task_try_and_get(task_index);

	if (online_task != NULL)
	{
		g_new_content_available = false;

		DEBUG_XBOX_MEMORY_CONSUMER("XOnlineOfferingIsNewContentAvailable", 44);
		long result = XOnlineOfferingIsNewContentAvailable(halo_to_xbox_content_filter(k_downloaded_content_filter), NULL, &online_task->handle);
		xbox_memory_consumer_end();

		if (result >= 0)
		{
			online_task_setup(online_task, _online_task_offering_search_for_new, FLAG(_online_task_active_bit) | FLAG(_online_task_automatic_disposal_bit), k_no_controller);

			NETWORK_EVENT(_network_event_level_verbose, ("online:content: XOnlineOfferingIsNewContentAvailable task initiated successfully"));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("online:content: XOnlineOfferingIsNewContentAvailable() failed w/ error 0x%08lX", result));

			online_task_dispose(task_index);
			task_index = NONE;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("online:content: failed to allocate task resources for XOnlineOfferingIsNewContentAvaialble task"));
	}

	return task_index;
}

void online_content_search_notify_new_content_results(long result)
{
	switch (result)
	{
	case XONLINETASK_S_RUNNING:
		error(_error_silent, "content task was marked complete but seems to still be running?!");
		break;
	case XONLINE_S_OFFERING_NEW_CONTENT:
		console_printf("Woowoo, new content available!");
		g_new_content_available = true;
		break;
	case XONLINE_S_OFFERING_NO_NEW_CONTENT:
		console_printf("Sorry, no new content available.");
		break;
	default:
		error(_error_silent, "XOnlineOfferingIsNewContentAvailable() finished w/ error 0x%08lX", result);
		break;
	}
}

bool online_content_search_new_content_is_available(void)
{
	return g_new_content_available;
}

bool downloaded_content_find_first(s_downloaded_content_find **find_handle, s_downloaded_content *content)
{
	bool result = false;

	DEBUG_XBOX_MEMORY_CONSUMER("downloaded_content_find_first", 117);
	{
		SetLastError(0);

		_XCONTENT_FIND_DATA find_data;
		void *handle = XFindFirstContent("t:\\", halo_to_xbox_content_filter(k_downloaded_content_filter), &find_data);

		*find_handle = NULL;
		csmemset(content, 0, sizeof(*content));

		if (handle == INVALID_HANDLE_VALUE)
		{
			dword error_code = GetLastError();
			if (error_code != ERROR_FILE_NOT_FOUND)
			{
				error(_error_silent, "XFindFirstContent error code %d", error_code);
				user_interface_set_bad_download_flag(true);
			}
		}
		else if (handle != INVALID_HANDLE_VALUE)
		{
			xbox_to_halo_downloaded_content(&find_data, content);
			*find_handle = (s_downloaded_content_find *)handle;
			result = true;
		}
	}
	xbox_memory_consumer_end();

	return result;
}

bool downloaded_content_find_next(s_downloaded_content_find *find_handle, s_downloaded_content *content)
{
	bool result = false;

	DEBUG_XBOX_MEMORY_CONSUMER("downloaded_content_find_next", 161);
	{
		csmemset(content, 0, sizeof(*content));

		_XCONTENT_FIND_DATA find_data;
		if (XFindNextContent(find_handle, &find_data))
		{
			xbox_to_halo_downloaded_content(&find_data, content);
			result = true;
		}
		else
		{
			dword error_code = GetLastError();
			if (error_code != ERROR_NO_MORE_FILES)
			{
				error(_error_silent, "XFindNextContent error code %d", error_code);
				user_interface_set_bad_download_flag(true);
			}

			XFindClose(find_handle);
		}
	}
	xbox_memory_consumer_end();

	return result;
}

/* ---------- private code */

static void xbox_to_halo_downloaded_content(_XCONTENT_FIND_DATA *find_data, s_downloaded_content *content)
{
	content->content_dir.set(find_data->szContentDirectory);
	content->display_name.set(find_data->szDisplayName);
}

static dword halo_to_xbox_content_filter(long content_filter)
{
	return (dword)content_filter;
}
