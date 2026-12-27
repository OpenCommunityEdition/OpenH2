/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#ifndef _XBOX
#include "cseries/cseries_windows_debug_pc.h"
#endif
#include "cseries/stack_walk_windows.h"
#ifndef _XBOX
#include "cseries/upload_debug.h"
#endif
#include "cseries/xbox_minidump.h"
#include "editor/editor_stubs.h"
#include "main/main.h"
#include "main/main_render.h"
#ifdef _XBOX
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#endif
#include "render/render.h"
#include "shell/shell.h"
#include "tag_files/files.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include "cseries/system_headers.h"
#ifdef _XBOX
#include <xmmintrin.h>
#endif
#include <float.h>
#include <stdio.h>

/* ---------- constants */

enum
{
	k_error_buffer_size = 0x6000
};

/* ---------- prototypes */

static char const *exception_code_get_string(unsigned long _exception_code);
#ifdef _XBOX
static void warn_user_and_create_minidump(unsigned long _exception_code, s_exception_information *exception_information);
#endif

/* ---------- globals */

#ifdef _XBOX
char const *k_screenshot_file = "d:\\crash_screenshot.bmp";
#else
char const *k_screenshot_file = "crash_screenshot.bmp";
#endif
unsigned long g_exception_time = 0;
s_exception_information g_exception_information;
#ifndef _XBOX
static _EXCEPTION_POINTERS *g_exception_pointers;
#endif

/* ---------- public code */

void build_exception_information(_EXCEPTION_POINTERS *source, s_exception_information *exception_information)
{
	if (exception_information)
	{
		csmemset(exception_information, 0, sizeof(*exception_information));
		if (source)
		{
			exception_information->ready = true;
			exception_information->context = *source->ContextRecord;
			exception_information->ExceptionCode = source->ExceptionRecord->ExceptionCode;
			exception_information->ExceptionFlags = source->ExceptionRecord->ExceptionFlags;
			exception_information->ExceptionAddress = source->ExceptionRecord->ExceptionAddress;
			if (source->ExceptionRecord->ExceptionInformation)
			{
				long count = MIN(NUMBEROF(exception_information->ExceptionInformation), source->ExceptionRecord->NumberParameters);

				exception_information->NumberParameters = count;
				csmemcpy(exception_information->ExceptionInformation, source->ExceptionRecord->ExceptionInformation, count * sizeof(unsigned long));
			}
		}
	}
}

void cache_exception_information(_EXCEPTION_POINTERS *exception_information)
{
	if (!g_exception_information.ready)
	{
		build_exception_information(exception_information, &g_exception_information);
#ifndef _XBOX
		g_exception_pointers = exception_information;
#endif
		g_exception_information.ready = true;
		g_exception_time = system_milliseconds();
	}
}

s_exception_information *get_cached_exception_information(void)
{
	return &g_exception_information;
}

bool has_cached_exception(void)
{
	return g_exception_information.ready;
}

int __stdcall generic_exception_filter(unsigned long not_used_exception_code, _EXCEPTION_POINTERS *input_exception_information)
{
	cache_exception_information(input_exception_information);

	return exceptions_update();
}

long exceptions_update(void)
{
	long result = EXCEPTION_CONTINUE_SEARCH;

	if (g_exception_information.ready)
	{
		unsigned long _exception_code = g_exception_information.ExceptionCode;
		char const *exception_code_string = exception_code_get_string(_exception_code);
		bool catch_exceptions = g_catch_exceptions;
		bool fatal = _exception_code != STACK_DUMP_EXCEPTION_CODE;

		if (catch_exceptions)
		{
			if (fatal)
			{
				unsigned long exception_address;
				char const *exception_location;

				_clearfp();
#ifdef _XBOX
				_mm_setcsr(_mm_getcsr() & ~_MM_EXCEPT_MASK);
#endif

				errors_flush();
				error(_error_log, "");
				error(_error_log, "FATAL ERROR ENCOUNTERED");
				stack_walk_with_context(NULL, 0, &g_exception_information.context);
				error(_error_log, "");
				error(_error_log, "");

				exception_address = (unsigned long)g_exception_information.ExceptionAddress;
				exception_location = symbol_name_from_address(exception_address, NULL, NULL);
				error(_error_log, "%s", shell_get_version());
				if (exception_code_string)
				{
					error(_error_log, "### RUNTIME ERROR: %s at %08lX", exception_code_string, exception_address);
					error(_error_log, "  (%s)", exception_location);
				}
				else
				{
					error(_error_log, "### RUNTIME ERROR: UNKNOWN EXCEPTION %08lX at %08lX", _exception_code, exception_address);
					error(_error_log, "  (%s)", exception_location);
				}

				if (_exception_code == EXCEPTION_ACCESS_VIOLATION && g_exception_information.NumberParameters >= 2)
				{
					error(_error_log, "  tried to %s address %08lx",
						g_exception_information.ExceptionInformation[0] == 0 ? "read" : "write",
						g_exception_information.ExceptionInformation[1]);
				}

				editor_save_progress();
				call_fatal_error_callbacks();
#ifdef _XBOX
				rasterizer_dump_target_to_bmp_file_safe(_rasterizer_target_display, k_screenshot_file);
				warn_user_and_create_minidump(_exception_code, &g_exception_information);
#else
				write_application_window_to_file(k_screenshot_file);
				create_windows_minidump(g_exception_pointers, false);
#endif

				if (!is_debugger_present())
				{
					main_halt_and_catch_fire();
					handle_fatal_error(_exception_code, exception_code_string);
				}
				else
				{
					debug_break();
				}

				result = is_debugger_present() ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_EXECUTE_HANDLER;
			}
			else
			{
#ifdef _XBOX
				rasterizer_dump_target_to_bmp_file_safe(_rasterizer_target_display, k_screenshot_file);
				warn_user_and_create_minidump(_exception_code, &g_exception_information);
#else
				write_application_window_to_file(k_screenshot_file);
				create_windows_minidump(g_exception_pointers, false);
#endif
				result = EXCEPTION_CONTINUE_EXECUTION;
			}
		}
		else
		{
			result = EXCEPTION_CONTINUE_SEARCH;
		}

		g_exception_information.ready = false;
	}
	else
	{
		result = EXCEPTION_CONTINUE_SEARCH;
	}

	return result;
}

/* ---------- private code */

static char const *exception_code_get_string(unsigned long _exception_code)
{
	char const *exception_code_string = NULL;

	switch (_exception_code)
	{
	case EXCEPTION_ACCESS_VIOLATION:
		exception_code_string = "EXCEPTION_ACCESS_VIOLATION";
		break;
	case EXCEPTION_BREAKPOINT:
		exception_code_string = "EXCEPTION_BREAKPOINT";
		break;
	case EXCEPTION_DATATYPE_MISALIGNMENT:
		exception_code_string = "EXCEPTION_DATATYPE_MISALIGNMENT";
		break;
	case EXCEPTION_SINGLE_STEP:
		exception_code_string = "EXCEPTION_SINGLE_STEP";
		break;
	case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
		exception_code_string = "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
		break;
	case EXCEPTION_FLT_DENORMAL_OPERAND:
		exception_code_string = "EXCEPTION_FLT_DENORMAL_OPERAND";
		break;
	case EXCEPTION_FLT_DIVIDE_BY_ZERO:
		exception_code_string = "EXCEPTION_FLT_DIVIDE_BY_ZERO";
		break;
	case EXCEPTION_FLT_INEXACT_RESULT:
		exception_code_string = "EXCEPTION_FLT_INEXACT_RESULT";
		break;
	case EXCEPTION_FLT_INVALID_OPERATION:
		exception_code_string = "EXCEPTION_FLT_INVALID_OPERATION";
		break;
	case EXCEPTION_FLT_OVERFLOW:
		exception_code_string = "EXCEPTION_FLT_OVERFLOW";
		break;
	case EXCEPTION_FLT_STACK_CHECK:
		exception_code_string = "EXCEPTION_FLT_STACK_CHECK";
		break;
	case EXCEPTION_FLT_UNDERFLOW:
		exception_code_string = "EXCEPTION_FLT_UNDERFLOW";
		break;
	case EXCEPTION_INT_DIVIDE_BY_ZERO:
		exception_code_string = "EXCEPTION_INT_DIVIDE_BY_ZERO";
		break;
	case EXCEPTION_INT_OVERFLOW:
		exception_code_string = "EXCEPTION_INT_OVERFLOW";
		break;
	case EXCEPTION_PRIV_INSTRUCTION:
		exception_code_string = "EXCEPTION_PRIV_INSTRUCTION";
		break;
	case EXCEPTION_NONCONTINUABLE_EXCEPTION:
		exception_code_string = "EXCEPTION_NONCONTINUABLE_EXCEPTION";
		break;
	case EXCEPTION_ILLEGAL_INSTRUCTION:
		exception_code_string = "EXCEPTION_ILLEGAL_INSTRUCTION";
		break;
	case STATUS_FLOAT_MULTIPLE_FAULTS:
		exception_code_string = "STATUS_FLOAT_MULTIPLE_FAULTS";
		break;
	case STATUS_FLOAT_MULTIPLE_TRAPS:
		exception_code_string = "STATUS_FLOAT_MULTIPLE_TRAPS";
		break;
	}

	return exception_code_string;
}

#ifdef _XBOX
static void warn_user_and_create_minidump(unsigned long _exception_code, s_exception_information *exception_information)
{
	static bool warned_user = false;

	if (!warned_user)
	{
		char buffer[k_error_buffer_size];
		s_file_reference file;

		warned_user = true;

		font_initialize_emergancy();
		draw_string_reset_state();
		rasterizer_reset_state();

		csstrnzcpy(buffer, error_get(), sizeof(buffer));
		csstrnzcat(buffer, "\r\nBuilding crash report, please wait...", sizeof(buffer));
		main_render_pregame(_main_pregame_frame_crash_uploading, buffer);
		render_frame_present(NULL);

		if (file_reference_create_from_path(&file, k_crash_minidump_file_path, false) && file_exists(&file))
		{
			file_delete(&file);
		}

		minidump_from_exception(k_crash_minidump_file_path, k_crash_minidump_memory_stream_file_path, _exception_code, exception_information);
	}
}
#endif
