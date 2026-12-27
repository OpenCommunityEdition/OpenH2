/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/stack_walk_windows.h"
#include "editor/editor_stubs.h"
#include "main/main.h"
#include "shell/shell.h"
#ifndef _XBOX
#include "text/unicode.h"
#endif

#include "cseries/cseries_platform.h"
#ifdef _XBOX
#include <xbdm.h>
#else
#include <objbase.h>
#endif
#include <stdio.h>
#include <time.h>

/* ---------- constants */

#define STACK_DUMP_EXCEPTION_CODE 'stk'

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\cseries_windows.cpp"
#ifdef _XBOX
#define BUILD_TIME "23:54:04"
#else
#define BUILD_APPLICATION "blamlib"
#define BUILD_TIME "23:53:33"
#endif

/* ---------- types */

/* Sits right before the memory that system_malloc_aligned returns. */
struct s_aligned_allocation_header
{
	unsigned int size;
	long offset;
};

enum
{
	k_header_size = sizeof(s_aligned_allocation_header),

#ifdef _XBOX
	k_global_alloc_alignment_bits = 4,
#else
	k_global_alloc_alignment_bits = 3,
#endif
	k_global_alloc_alignment = FLAG(k_global_alloc_alignment_bits),
	k_global_alloc_alignment_mask = k_global_alloc_alignment - 1
};

/* ---------- prototypes */

inline void *system_pointer_from_aligned_pointer(void *aligned_pointer);
static char *exception_code_get_string(unsigned long _exception_code);

/* ---------- public code */

#ifndef _XBOX
FARPROC get_proc_address(char const *library_name, char const *procedure_name)
{
	HMODULE library = NULL;
	char path[MAX_PATH];

	if (GetModuleFileName(NULL, path, sizeof(path)))
	{
		char *separator = strrchr(path, '\\');

		if (separator)
		{
			char *file_name = separator + 1;

			strcpy(file_name, "bin\\");
			strcat(file_name, library_name);
			library = LoadLibrary(path);
		}
	}

	if (!library)
	{
		library = LoadLibrary(library_name);
	}

	return library ? GetProcAddress(library, procedure_name) : NULL;
}
#endif

#ifdef DEBUG
void display_debug_string(char const *string)
{
	if (is_debugger_present())
	{
		char buffer[4096];

		csstrnzcpy(buffer, string, sizeof(buffer) - 1);
		csstrnzcat(buffer, "\n", sizeof(buffer));
		OutputDebugString(buffer);
	}
}

void handle_fatal_error(unsigned long exception_code, char const *exception_string)
{
#ifndef _XBOX
	char info_message[512];
	char value[2];

	_snprintf(info_message, sizeof(info_message), "%s\nWould you like a programmer to debug this?\n(You can also view more extensive error messages in debug.txt)",
		exception_string ? exception_string : "<unknown error>");
	info_message[sizeof(info_message) - 1] = '\0';

	if (!GetEnvironmentVariable("DONT_TREAD_ON_ME_WITH_DEBUGGING_DIALOGS", value, sizeof(value)))
	{
		if (MessageBox(NULL, info_message, exception_code != NONE ? "FATAL EXECUTION ERROR" : "ASSERTION FAILED", MB_YESNO) == IDYES)
		{
			char command_line[2 * MAX_PATH] = "";

			if (command_line[0] == '\0')
			{
				long length = GetCurrentDirectory(sizeof(command_line), command_line);

				_snprintf(command_line + length, sizeof(command_line) - length, "\\bin\\windbg.exe.lnk -p %ld -e %ld -c \"~000 S\"",
					GetCurrentProcessId(), exception_code == NONE ? EXCEPTION_BREAKPOINT : exception_code);
			}

			if (system(command_line) == 0)
			{
				while (!is_debugger_present())
				{
					Sleep(0);
				}
			}
		}
	}
#endif
}
#endif

void system_exit(int code)
{
#ifdef _XBOX
	main_halt_and_catch_fire();
#else
	exit(code);
#endif
}

void system_unique_identifier_get(system_unique_identifier *identifier)
{
#ifdef _XBOX
	match_vassert(THIS_FILE, 180, false, NULL);
#else
	csmemset(identifier, 0, sizeof(*identifier));

	if (CoCreateGuid((GUID *)identifier) != S_OK)
	{
		match_halt(THIS_FILE, 191);
	}
#endif
}

bool system_unique_identifiers_equal(system_unique_identifier const *identifier1, system_unique_identifier const *identifier2)
{
	system_unique_identifier default_identifier;

	csmemset(&default_identifier, 0, sizeof(default_identifier));

	return csmemcmp(identifier1, &default_identifier, sizeof(default_identifier)) != 0
		&& csmemcmp(identifier1, identifier2, sizeof(*identifier1)) == 0;
}

bool system_unique_identifier_to_string(system_unique_identifier const *in_identifier, char *out_string, long maximum_length)
{
	bool success = false;

#ifdef _XBOX
	match_vwarn(THIS_FILE, 205, false, NULL);
#else
	wchar_t wide_string[64];

	match_assert(THIS_FILE, 208, in_identifier);
	match_assert(THIS_FILE, 209, out_string);

	if (StringFromGUID2(*(GUID const *)in_identifier, wide_string, maximum_length - 1) >= 0 &&
		wide_to_ascii(wide_string, out_string, maximum_length))
	{
		success = true;
	}
#endif

	return success;
}

bool system_unique_identifier_from_string(char const *string, system_unique_identifier *identifier)
{
	bool success = false;

#ifdef _XBOX
	match_vwarn(THIS_FILE, 231, false, NULL);
#else
	wchar_t wide_string[64];

	if (ascii_to_wide(string, wide_string, sizeof(wide_string)))
	{
		success = SUCCEEDED(CLSIDFromString(wide_string, (CLSID *)identifier));
	}
#endif

	return success;
}

unsigned long system_milliseconds(void)
{
	return GetTickCount();
}

unsigned long system_seconds(void)
{
	return time(NULL);
}

void system_get_user_name(char *name, short size)
{
#ifdef _XBOX
	strncpy_debug(name, "xbox", size);
#else
	unsigned long buffer_size = size;

	if (!GetUserName(name, &buffer_size))
	{
		strcpy(name, "User Name");
		SetLastError(ERROR_SUCCESS);
	}
#endif
}

void *system_malloc(unsigned int size)
{
	match_assert(THIS_FILE, 366, size>0);

	return GlobalAlloc(GMEM_FIXED, size);
}

void system_free(void *pointer)
{
	match_assert(THIS_FILE, 374, pointer);

	GlobalFree(pointer);
}

void *system_realloc(void *pointer, unsigned int size)
{
	void *result = NULL;

	match_assert(THIS_FILE, 387, size>=0);

	if (size > 0)
	{
		if (pointer)
		{
			result = GlobalReAlloc(pointer, size, GMEM_MOVEABLE);
		}
		else
		{
			result = GlobalAlloc(GMEM_FIXED, size);
		}
	}
	else if (pointer)
	{
		GlobalFree(pointer);
	}

	return result;
}

unsigned int system_get_used_memory_size(void *pointer)
{
	match_assert(THIS_FILE, 414, pointer);

	return GlobalSize(pointer);
}

void *system_malloc_aligned(unsigned int size, long alignment_bits)
{
	void *aligned_pointer = NULL;

	match_assert(THIS_FILE, 452, size>0);

	{
		long alignment = MAX(k_global_alloc_alignment, 1 << alignment_bits);
		unsigned int system_size = alignment + size;
		void *system_pointer = system_malloc(system_size);

		if (system_pointer)
		{
			unsigned int system_address = address_from_pointer(system_pointer);
			unsigned int aligned_address = (system_address + alignment) & ~(alignment - 1);
			long offset = aligned_address - system_address;

			match_assert(THIS_FILE, 464, (system_address&k_global_alloc_alignment_mask)==0);
			match_assert(THIS_FILE, 465, (aligned_address&(alignment-1))==0);
			match_assert(THIS_FILE, 466, system_address<=aligned_address-k_header_size);
			match_assert(THIS_FILE, 467, aligned_address+size<=system_address+system_size);

			aligned_pointer = pointer_from_address(aligned_address);
			((s_aligned_allocation_header *)aligned_pointer)[-1].size = size;
			((s_aligned_allocation_header *)aligned_pointer)[-1].offset = offset;
		}
	}

	return aligned_pointer;
}

void system_free_aligned(void *aligned_pointer)
{
	match_assert(THIS_FILE, 481, aligned_pointer);

	system_free(system_pointer_from_aligned_pointer(aligned_pointer));
}

inline void *system_pointer_from_aligned_pointer(void *aligned_pointer)
{
	return pointer_from_address(address_from_pointer(aligned_pointer) - ((s_aligned_allocation_header *)aligned_pointer)[-1].offset);
}

void *system_realloc_aligned(void *old_aligned_pointer, unsigned int new_size, long alignment_bits)
{
	void *new_aligned_pointer = NULL;

	match_assert(THIS_FILE, 495, new_size>=0);

	if (new_size > 0)
	{
		if (old_aligned_pointer)
		{
			unsigned int old_size = ((s_aligned_allocation_header *)old_aligned_pointer)[-1].size;
			long old_offset = ((s_aligned_allocation_header *)old_aligned_pointer)[-1].offset;
			void *old_system_pointer = system_pointer_from_aligned_pointer(old_aligned_pointer);
			long alignment = MAX(k_global_alloc_alignment, 1 << alignment_bits);
			unsigned int new_system_size = alignment + new_size;
			void *new_system_pointer;

			/* an original bug: the second test is the wrong way round, so the data is not moved down when the smaller block cuts it off */
			if (alignment < old_offset && old_offset + old_size < alignment + new_size)
			{
				csmemmove(offset_pointer(old_system_pointer, alignment), old_aligned_pointer, old_size);
				old_offset = alignment;
			}

			new_system_pointer = system_realloc(old_system_pointer, new_system_size);
			if (new_system_pointer)
			{
				unsigned int new_system_address = address_from_pointer(new_system_pointer);
				unsigned int new_aligned_address = (new_system_address + alignment) & ~(alignment - 1);
				long new_offset = new_aligned_address - new_system_address;

				match_assert(THIS_FILE, 535, (new_system_address&k_global_alloc_alignment_mask)==0);
				match_assert(THIS_FILE, 536, (new_aligned_address&(alignment-1))==0);
				match_assert(THIS_FILE, 537, new_system_address<=new_aligned_address-k_header_size);
				match_assert(THIS_FILE, 538, new_aligned_address+new_size<=new_system_address+new_system_size);

				new_aligned_pointer = pointer_from_address(new_aligned_address);

				if (new_offset != old_offset)
				{
					unsigned int data_address = new_system_address + old_offset;
					unsigned int data_size = MIN(new_size, old_size);

					match_assert(THIS_FILE, 548, new_system_address<=data_address-k_header_size);
					match_assert(THIS_FILE, 549, data_address+data_size<=new_system_address+new_system_size);

					csmemmove(new_aligned_pointer, pointer_from_address(data_address), data_size);
				}

				((s_aligned_allocation_header *)new_aligned_pointer)[-1].size = new_size;
				((s_aligned_allocation_header *)new_aligned_pointer)[-1].offset = new_offset;
			}
			else if (old_aligned_pointer != offset_pointer(old_system_pointer, old_offset))
			{
				/* The old memory is still there: undo the move. */
				csmemmove(old_aligned_pointer, offset_pointer(old_system_pointer, old_offset), old_size);
				((s_aligned_allocation_header *)old_aligned_pointer)[-1].size = old_size;
				((s_aligned_allocation_header *)old_aligned_pointer)[-1].offset = pointer_difference(old_system_pointer, old_aligned_pointer);
			}
		}
		else
		{
			new_aligned_pointer = system_malloc_aligned(new_size, alignment_bits);
		}
	}
	else if (old_aligned_pointer)
	{
		system_free_aligned(old_aligned_pointer);
	}

	return new_aligned_pointer;
}

unsigned int system_get_used_memory_size_aligned(void *aligned_pointer)
{
	return system_get_used_memory_size(system_pointer_from_aligned_pointer(aligned_pointer));
}

void system_memory_information_get(s_system_memory_information *information)
{
	MEMORYSTATUS status;

	csmemset(&status, 0, sizeof(status));
	status.dwLength = sizeof(status);
	GlobalMemoryStatus(&status);

	csmemset(information, 0, sizeof(*information));
	information->free = status.dwAvailPhys;
	information->total = status.dwTotalPhys;
	debug_memory_get_tracked_sizes(&information->tracked_heap_size, &information->tracked_nonheap_size);
}

void system_show_wait_cursor(void)
{
#ifndef _XBOX
	HCURSOR cursor = LoadCursor(NULL, IDC_WAIT);

	if (cursor)
	{
		SetCursor(cursor);
	}
#endif
}

void system_alert(char const *error_message)
{
#ifndef _XBOX
	MessageBox(NULL, error_message, "Error", MB_OK);
#endif
}

#ifdef DEBUG
bool is_debugger_present(void)
{
	bool debugger_present = false;

#ifdef _XBOX
	if (DmIsDebuggerPresent())
	{
		debugger_present = true;
	}
#else
	HMODULE kernel = LoadLibrary("Kernel32.dll");

	if (kernel != INVALID_HANDLE_VALUE)
	{
		BOOL (WINAPI *is_debugger_present_proc)(void) = (BOOL (WINAPI *)(void))GetProcAddress(kernel, "IsDebuggerPresent");

		if (is_debugger_present_proc && is_debugger_present_proc())
		{
			debugger_present = true;
		}

		FreeLibrary(kernel);
	}
#endif

	return debugger_present;
}
#endif

int generic_exception_filter(unsigned long _exception_code, _EXCEPTION_POINTERS *exception_information)
{
	char const *exception_code_string = exception_code_get_string(_exception_code);
	bool catch_exceptions = true;
	bool fatal = _exception_code != STACK_DUMP_EXCEPTION_CODE;

	if (catch_exceptions)
	{
		if (fatal)
		{
			unsigned long exception_address;
			char const *exception_location;

			error(_error_delayed, "");
			error(_error_delayed, "FATAL ERROR ENCOUNTERED");
			stack_walk_with_context(NULL, 0, exception_information->ContextRecord);
			error(_error_delayed, "");
			error(_error_delayed, "");

			exception_address = (unsigned long)exception_information->ExceptionRecord->ExceptionAddress;
			exception_location = symbol_name_from_address(exception_address, NULL, NULL);
			error(_error_delayed, "%s", BUILD_VERSION_STRING);
			if (exception_code_string)
			{
				error(_error_delayed, "### RUNTIME ERROR: %s at %08lX", exception_code_string, exception_address);
				error(_error_delayed, "  (%s)", exception_location);
			}
			else
			{
				error(_error_delayed, "### RUNTIME ERROR: UNKNOWN EXCEPTION %08lX at %08lX", _exception_code, exception_address);
				error(_error_delayed, "  (%s)", exception_location);
			}

			editor_save_progress();
			call_fatal_error_callbacks();

			if (!is_debugger_present())
			{
				handle_fatal_error(_exception_code, exception_code_string);
			}
			else
			{
				debug_break();
			}

			main_halt_and_catch_fire();

			return is_debugger_present() ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_EXECUTE_HANDLER;
		}
		else
		{
			return EXCEPTION_CONTINUE_EXECUTION;
		}
	}
	else
	{
		return EXCEPTION_CONTINUE_SEARCH;
	}
}

/* ---------- private code */

static char *exception_code_get_string(unsigned long _exception_code)
{
	char *exception_code_string = NULL;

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
	}

	return exception_code_string;
}

void dump_execution_state(_CONTEXT *context)
{
}
