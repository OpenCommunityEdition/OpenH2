/* ---------- headers */

#include "cseries/cseries_platform.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cseries/stack_walk_windows.h"
#include "interface/terminal.h"
#include "math/color_math.h"
#include "shell/shell.h"
#include "tag_files/files.h"

/* ---------- constants */

enum
{
	ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE = 2048,
	MAXIMUM_ERROR_MESSAGE_LENGTH = 1024,
	MAXIMUM_FATAL_ERROR_CALLBACKS = 32,

	ERROR_IMMEDIATE_EXIT_CODE = -4998
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\cseries_errors.cpp"
#ifdef _XBOX
#define BUILD_TIME "00:11:07"
#define DEBUG_FILE_DIRECTORY "d:\\"
#else
#if defined(GUERILLA_BUILD)
#define BUILD_APPLICATION "guerilla"
#define BUILD_TIME "23:53:46"
#elif defined(SAPIEN_BUILD)
#define BUILD_APPLICATION "sapien"
#define BUILD_TIME "23:54:19"
#elif defined(BLAM_BUILD)
#define BUILD_APPLICATION "blam"
#define BUILD_TIME "23:54:34"
#else
#define BUILD_APPLICATION "tool"
#define BUILD_TIME "23:54:05"
#endif
#define DEBUG_FILE_DIRECTORY ""
#endif
#define DEBUG_FILE_NAME DEBUG_FILE_DIRECTORY "debug.txt"
#define UPLOADED_DEBUG_FILE_NAME "old_uploaded_debug.txt"

/* ---------- types */

struct upload_debug_global_data
{
	long unknown_00;
	long unknown_04;
};

struct error_global_data
{
	bool output_to_debug_file;
	bool display_state;
	bool recursion_lock;
	bool overflow_suppression;
	short message_buffer_size;
	char message_buffer[ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE];
	long callback_count;
	void (*callbacks[MAXIMUM_FATAL_ERROR_CALLBACKS])(void);
};

/* ---------- prototypes */

static void reset_error_state(void);

/* ---------- globals */

upload_debug_global_data upload_debug_globals;
error_global_data error_globals;

/* ---------- code */

void errors_initialize(void)
{
	error_globals.output_to_debug_file = true;
#if defined(_XBOX) || defined(BLAM_BUILD) || defined(SAPIEN_BUILD)
	error_globals.overflow_suppression = true;
#endif
	reset_error_state();
	stack_walk_initialize();
}

void errors_dispose(void)
{
	stack_walk_dispose();
}

bool errors_add_fatal_error_callback(void (*proc)(void))
{
	bool success = false;

	if (error_globals.callback_count < MAXIMUM_FATAL_ERROR_CALLBACKS)
	{
		error_globals.callbacks[error_globals.callback_count] = proc;
		error_globals.callback_count++;
		success = true;
	}
	else
	{
		match_vwarn(THIS_FILE, 119, false, NULL);
	}

	return success;
}

void call_fatal_error_callbacks(void)
{
	for (long callback_index = 0; callback_index < error_globals.callback_count; callback_index++)
	{
		if (error_globals.callbacks[callback_index])
		{
			error_globals.callbacks[callback_index]();
		}
	}
}

void error(error_priority priority, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	error_va(priority, format, arglist);
	va_end(arglist);
}

void __cdecl error_va(error_priority priority, char const *format, char *arglist)
{
	bool suppress = false;

	if (error_globals.overflow_suppression && priority == _error_silent)
	{
		static long last_error_time = 0;
		static long error_count = 0;
		long current_time = system_milliseconds();
		long error_interval = 900;
		long maximum_error_count = 10;

		if (current_time > error_interval + last_error_time)
		{
			error_count = 0;
		}

		last_error_time = current_time;

		if (maximum_error_count == error_count)
		{
			terminal_printf(global_real_argb_white, "too many errors, only printing to debug.txt");
		}

		error_count++;

		if (error_count >= maximum_error_count)
		{
			priority = _error_log;
		}
	}

	if (priority > _error_delayed)
	{
		suppress = profile_active();
	}

	if (!suppress && !error_globals.recursion_lock)
	{
		error_globals.recursion_lock = true;

		if (format)
		{
			char buffer[MAXIMUM_ERROR_MESSAGE_LENGTH];
			long new_size;

			vsprintf(buffer, format, arglist);
			display_debug_string(buffer);
			strcat(buffer, "\r\n");

			if (priority != _error_log)
			{
#if defined(_XBOX) || defined(BLAM_BUILD) || defined(SAPIEN_BUILD)
				terminal_printf(global_real_argb_white, "%s", buffer);
#else
				fprintf(stderr, buffer);
#endif
			}

			write_to_error_file(buffer, true);

			new_size = strlen(buffer);

			if (error_globals.message_buffer_size + new_size >= ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE)
			{
				char const *prefix = "[...too many errors to print...]\r\n";
				long prefix_size = strlen(prefix);
				long copy_offset;
				long copy_size;
				char *search_from = error_globals.message_buffer + PIN(prefix_size + new_size + ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE / 2, 0, error_globals.message_buffer_size - 1);
				char *copy_begin = strchr(search_from, '\n');

				if (copy_begin == NULL)
				{
					copy_offset = error_globals.message_buffer_size;
				}
				else
				{
					copy_offset = copy_begin - error_globals.message_buffer + 1;
				}

				copy_size = error_globals.message_buffer_size - copy_offset;

				match_assert(THIS_FILE, 252, prefix_size + copy_size + new_size < ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE);

				strncpy(error_globals.message_buffer, prefix, prefix_size);

				if (copy_size > 0)
				{
					csmemmove(error_globals.message_buffer + prefix_size, copy_begin, copy_size);
				}

				error_globals.message_buffer[prefix_size + copy_size] = '\0';
				error_globals.message_buffer_size = (short)(prefix_size + copy_size);
			}

			if (error_globals.message_buffer_size + new_size < ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE)
			{
				strcpy(error_globals.message_buffer + error_globals.message_buffer_size, buffer);
				error_globals.message_buffer_size += new_size;
			}
		}

		if (priority == _error_immediate)
		{
			call_fatal_error_callbacks();
#ifdef _XBOX
			debug_break();
#endif
			system_exit(ERROR_IMMEDIATE_EXIT_CODE);
		}

		error_globals.recursion_lock = false;
	}
}

void errors_output_to_debug_file(bool output_to_debug_file)
{
	error_globals.output_to_debug_file = output_to_debug_file;
}

void errors_overflow_suppression_enable(bool overflow_suppression)
{
	error_globals.overflow_suppression = overflow_suppression;
}

char const *error_get(void)
{
	return error_globals.message_buffer;
}

void errors_clear(void)
{
	reset_error_state();
}

void write_to_error_file(char *string, bool date)
{
	static bool first_line = true;

	if (first_line)
	{
		first_line = false;
		write_to_error_file("\r\n\r\n", false);
		write_to_error_file(BUILD_VERSION_STRING " ----------------------------------------------\r\n", true);
	}

	if (error_globals.output_to_debug_file)
	{
		FILE *handle = fopen(DEBUG_FILE_NAME, "a+b");

		if (handle)
		{
			if (date)
			{
				SYSTEMTIME st;

				GetLocalTime(&st);
				fprintf(handle, "%02d.%02d.%02d %02d:%02d:%02d.%03d  ", st.wMonth, st.wDay, st.wYear % 100, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
			}

			fprintf(handle, "%s", string);
			fclose(handle);
		}
	}
}

static void reset_error_state(void)
{
	error_globals.message_buffer_size = 0;
}

bool upload_error_file_start(file_reference *reference)
{
	file_reference_create_from_path(reference, DEBUG_FILE_NAME, false);

	return true;
}

bool upload_error_file_query(file_reference *reference)
{
	file_reference_create_from_path(reference, DEBUG_FILE_NAME, false);

	return true;
}

void upload_error_file_complete(void)
{
	file_reference debug_file;
	file_reference previous_debug_file;

	file_reference_create_from_path(&debug_file, DEBUG_FILE_NAME, false);
	file_reference_create_from_path(&previous_debug_file, DEBUG_FILE_DIRECTORY UPLOADED_DEBUG_FILE_NAME, false);

	if (file_exists(&previous_debug_file))
	{
		file_delete(&previous_debug_file);
	}

	file_rename(&debug_file, UPLOADED_DEBUG_FILE_NAME);
}
