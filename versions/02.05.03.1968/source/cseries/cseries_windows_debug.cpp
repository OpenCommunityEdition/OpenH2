/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"

#include <dbghelp.h>
#include <stdio.h>

/* ---------- constants */

#define DEBUG_DUMP_FILENAME ".\\debug.dmp"

enum
{
	k_dead_mans_handle_poll_milliseconds = 250,
	k_dead_mans_handle_key = VK_F11
};

/* ---------- types */

typedef BOOL (__stdcall *minidump_write_dump_proc)(HANDLE process, unsigned long process_id, HANDLE file, MINIDUMP_TYPE dump_type, MINIDUMP_EXCEPTION_INFORMATION *exception_information, MINIDUMP_USER_STREAM_INFORMATION *user_stream_information, MINIDUMP_CALLBACK_INFORMATION *callback_information);

/* ---------- prototypes */

static unsigned long __stdcall dead_mans_debugging_handle_thread_proc(void *parameter);

/* ---------- globals */

static HANDLE dead_mans_handle_event = INVALID_HANDLE_VALUE;

/* ---------- public code */

void runtime_debug_initialize(void)
{
	dead_mans_handle_event = CreateEvent(NULL, TRUE, FALSE, NULL);
	CreateThread(NULL, 0, dead_mans_debugging_handle_thread_proc, NULL, 0, NULL);
}

void runtime_debug_dispose(void)
{
	SetEvent(dead_mans_handle_event);
}

bool runtime_debug_dump_information(_EXCEPTION_POINTERS *exception_pointers, bool interactive)
{
	bool success = false;
	char const *result = NULL;
	char result_buffer[MAX_PATH];
	minidump_write_dump_proc minidump_write_dump = (minidump_write_dump_proc)get_proc_address("dbghelp.dll", "MiniDumpWriteDump");

	if (minidump_write_dump)
	{
		char filename[MAX_PATH];

		strcpy(filename, DEBUG_DUMP_FILENAME);

		if (!interactive || MessageBox(NULL, "Something bad happened in your program, would you like to save a diagnostic file?", "Uh oh...", MB_YESNO) == IDYES)
		{
			HANDLE file = CreateFile(filename, GENERIC_WRITE, FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

			if (file != INVALID_HANDLE_VALUE)
			{
				MINIDUMP_EXCEPTION_INFORMATION exception_information;

				exception_information.ThreadId = GetCurrentThreadId();
				exception_information.ExceptionPointers = exception_pointers;
				exception_information.ClientPointers = FALSE;

				if (minidump_write_dump(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpWithDataSegs, exception_pointers ? &exception_information : NULL, NULL, NULL))
				{
					sprintf(result_buffer, "Saved dump file to '%s'", filename);
					result = result_buffer;
					success = true;
				}
				else
				{
					sprintf(result_buffer, "Failed to save dump file to '%s' (error %d)", filename, GetLastError());
					result = result_buffer;
				}

				CloseHandle(file);
			}
			else
			{
				sprintf(result_buffer, "Failed to create dump file '%s' (error %d)", filename, GetLastError());
				result = result_buffer;
			}
		}
	}
	else
	{
		result = "can't dump";
	}

	if (interactive && result)
	{
		MessageBox(NULL, result, "Well...", MB_OK);
	}

	return success;
}

/* ---------- private code */

/* Saves a dump when somebody presses the key, also when the program itself hangs. */
static unsigned long __stdcall dead_mans_debugging_handle_thread_proc(void *parameter)
{
	unsigned long wait_result;

	do
	{
		HWND foreground_window;
		unsigned long process_id;
		unsigned long foreground_process_id;

		wait_result = WaitForSingleObject(dead_mans_handle_event, k_dead_mans_handle_poll_milliseconds);
		process_id = GetCurrentProcessId();
		foreground_window = GetForegroundWindow();
		GetWindowThreadProcessId(foreground_window, &foreground_process_id);

		if (!is_debugger_present() && foreground_process_id == process_id)
		{
			if (wait_result == WAIT_OBJECT_0)
			{
				break;
			}

			if (GetAsyncKeyState(k_dead_mans_handle_key) & 0x8000)
			{
				runtime_debug_dump_information(NULL, true);
			}
		}
	}
	while (wait_result != WAIT_OBJECT_0);

	return 0;
}
