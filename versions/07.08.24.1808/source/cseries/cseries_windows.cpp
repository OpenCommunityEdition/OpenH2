/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "main/main.h"
#include "memory/static_arrays.h"
#include "text/unicode.h"

#include "cseries/system_headers.h"
#include "architect/h2alang/h2alang.h"
#ifdef _XBOX
#include <xbdm.h>
#else
#include <objbase.h>
#endif
#include <time.h>

/* ---------- macros */

#define THIS_FILE "..\\cseries\\cseries_windows.cpp"

/* ---------- types */

/* Sits right before the memory that system_malloc_aligned returns. */
struct s_aligned_allocation_header
{
	unsigned int size;
	long offset;
};

enum
{
	k_header_size = sizeof(s_aligned_allocation_header)
};

/* ---------- prototypes */

inline void *system_pointer_from_aligned_pointer(void *aligned_pointer);

/* ---------- globals */

extern bool force_crash_uploads;

/* what system_milliseconds adds to the clock of Windows; the name is ours */
static unsigned long g_system_milliseconds_offset;

/* set by hand in a debugger */
static bool volatile g_set_always_a_debugger_present;
static bool volatile g_set_never_a_debugger_present;

/* ---------- public code */

#ifndef _XBOX

/* A library in the directory "bin" next to the program is preferred. */
void *get_library_procedure(char const *library_name, char const *procedure_name)
{
	void *procedure = NULL;
	HMODULE library = NULL;
	char dll_path[MAX_PATH];

	if (GetModuleFileNameA(NULL, dll_path, sizeof(dll_path)))
	{
		char *separator = strrchr(dll_path, '\\');

		if (separator != NULL)
		{
			separator[1] = '\0';
			csstrnzcat(dll_path, "bin\\", sizeof(dll_path));
			csstrnzcat(dll_path, library_name, sizeof(dll_path));
			library = LoadLibraryA(dll_path);
		}
	}

	if (library == NULL)
	{
		library = LoadLibraryA(library_name);
	}

	if (library != NULL)
	{
		procedure = GetProcAddress(library, procedure_name);
	}

	return procedure;
}

void display_debug_string(char const *string)
{
	if (is_debugger_present())
	{
		c_static_string<4096> debug_string;

		debug_string.set(string);
		debug_string.append("\n");
#ifdef TAG_BUILD
		OutputDebugStringW(c_wide_string(debug_string.get_string()).c_str());
#else
		OutputDebugStringA(debug_string.get_string());
#endif
	}
}

bool debugging_dialogs_enabled(void)
{
	char dummy_string_space[2] = "";

	return GetEnvironmentVariableA("DONT_TREAD_ON_ME_WITH_DEBUGGING_DIALOGS", dummy_string_space, sizeof(dummy_string_space)) == 0;
}

bool tool_upload_spawning_enabled(void)
{
	char dummy_string_space[2] = "";

	return GetEnvironmentVariableA("DONT_SPAWN_TOOL_FOR_UPLOADS", dummy_string_space, sizeof(dummy_string_space)) == 0;
}

#endif

#ifdef DEBUG
void handle_fatal_error(unsigned long exception_code, char const *exception_string)
{
#ifndef _XBOX
	char info_message[512];

	csnzprintf(info_message, sizeof(info_message), "%s\nWould you like a programmer to debug this?\n(You can also view more extensive error messages in debug.txt)",
		exception_string ? exception_string : "<unknown error>");

	bool debug = debugging_dialogs_enabled()
		&& MessageBoxA(NULL, info_message, exception_code != NONE ? "FATAL EXECUTION ERROR" : "ASSERTION FAILED", MB_YESNO | MB_TASKMODAL) == IDYES;

	if (debug)
	{
		char command_line[520] = "";

		if (command_line[0] == '\0')
		{
			GetCurrentDirectoryA(sizeof(command_line), command_line);
			csnzappendf(command_line, sizeof(command_line), "\\bin\\windbg.exe.lnk -p %ld -e %ld -c \"~000 S\"",
				GetCurrentProcessId(), exception_code == NONE ? STATUS_BREAKPOINT : exception_code);
		}

		if (system(command_line) == 0)
		{
			while (!is_debugger_present())
			{
				Sleep(0);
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
	match_halt(THIS_FILE, 205);
#else
	match_assert(THIS_FILE, 219, sizeof(struct system_unique_identifier)==sizeof(GUID));

	csmemset(identifier, 0, sizeof(*identifier));

	if (CoCreateGuid((GUID *)identifier) == S_OK)
	{
		return;
	}

	match_halt(THIS_FILE, 228);
#endif
}

bool system_unique_identifiers_equal(system_unique_identifier const *identifier1, system_unique_identifier const *identifier2)
{
	system_unique_identifier default_identifier;

	csmemset(&default_identifier, 0, sizeof(default_identifier));

	return csmemcmp(identifier1, &default_identifier, sizeof(default_identifier)) != 0
		&& csmemcmp(identifier1, identifier2, sizeof(*identifier1)) == 0;
}

/* The clock starts so many milliseconds before it reaches 0x80000000, to test what becomes of the signs. The name is ours. */
void system_milliseconds_start_before_sign_change(unsigned long milliseconds)
{
	unsigned long sign_change = 0x80000000;
	unsigned long current_time = timeGetTime();
	unsigned long offset = 0x80000000 - current_time;

	g_system_milliseconds_offset = offset - milliseconds;
}

unsigned long system_milliseconds(void)
{
	unsigned long milliseconds = timeGetTime() + g_system_milliseconds_offset;

	return milliseconds;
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
	unsigned long length = size;

	if (!GetUserNameA(name, &length))
	{
		csstrnzcpy(name, "User Name", size);
		SetLastError(0);
	}
#endif
}

void system_get_date_and_time(char *string, short max_length, bool filename_format)
{
	SYSTEMTIME st;

	GetLocalTime(&st);
	if (filename_format)
	{
		csnzprintf(string, max_length, "%02d%02d%02d_%02d%02d%02d",
			st.wMonth, st.wDay, st.wYear % 100, st.wHour, st.wMinute, st.wSecond);
	}
	else
	{
		csnzprintf(string, max_length, "%02d.%02d.%02d %02d:%02d:%02d.%03d",
			st.wMonth, st.wDay, st.wYear % 100, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
	}
}

void *system_malloc_tracked(unsigned int size, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *result = system_malloc(size);

	return result;
}

void system_free_tracked(void *pointer, char const *source_file, long source_line)
{
	system_free(pointer);
}

void *system_malloc_aligned(unsigned int size, long alignment_bits)
{
	unsigned long const k_system_malloc_alignment_bits = system_memory_get_alignment_bits();
	unsigned long const k_system_malloc_alignment = 1 << k_system_malloc_alignment_bits;
	unsigned long const k_system_malloc_alignment_mask = k_system_malloc_alignment - 1;
	void *aligned_pointer = NULL;

	match_assert(THIS_FILE, 418, k_system_malloc_alignment>=k_header_size);
	match_assert(THIS_FILE, 419, size>0);
	match_assert(THIS_FILE, 420, size < LONG_MAX);

	{
		long alignment = MAX(k_system_malloc_alignment, (unsigned long)(1 << alignment_bits));
		unsigned int system_size = alignment + size;
		void *system_pointer = system_malloc(system_size);

		if (system_pointer)
		{
			unsigned int system_address = address_from_pointer(system_pointer);
			unsigned int aligned_address = (system_address + alignment) & ~(alignment - 1);
			long offset = aligned_address - system_address;

			match_assert(THIS_FILE, 433, (system_address&k_system_malloc_alignment_mask)==0);
			match_assert(THIS_FILE, 434, (aligned_address&(alignment-1))==0);
			match_assert(THIS_FILE, 435, system_address<=aligned_address-k_header_size);
			match_assert(THIS_FILE, 436, aligned_address+size<=system_address+system_size);

			aligned_pointer = pointer_from_address(aligned_address);
			((s_aligned_allocation_header *)aligned_pointer)[-1].size = size;
			((s_aligned_allocation_header *)aligned_pointer)[-1].offset = offset;
		}
	}

	return aligned_pointer;
}

void system_free_aligned(void *aligned_pointer)
{
	match_assert(THIS_FILE, 450, aligned_pointer);

	system_free(system_pointer_from_aligned_pointer(aligned_pointer));
}

inline void *system_pointer_from_aligned_pointer(void *aligned_pointer)
{
	return pointer_from_address(address_from_pointer(aligned_pointer) - ((s_aligned_allocation_header *)aligned_pointer)[-1].offset);
}

void *system_realloc_aligned(void *old_aligned_pointer, unsigned int new_size, long alignment_bits)
{
	void *new_aligned_pointer = NULL;

	match_assert(THIS_FILE, 465, new_size>=0);

	if (new_size > 0)
	{
		unsigned long const k_system_malloc_alignment_bits = system_memory_get_alignment_bits();
		unsigned long const k_system_malloc_alignment = 1 << k_system_malloc_alignment_bits;
		unsigned long const k_system_malloc_alignment_mask = k_system_malloc_alignment - 1;

		if (old_aligned_pointer)
		{
			unsigned int old_size = ((s_aligned_allocation_header *)old_aligned_pointer)[-1].size;
			long old_offset = ((s_aligned_allocation_header *)old_aligned_pointer)[-1].offset;
			void *old_system_pointer = system_pointer_from_aligned_pointer(old_aligned_pointer);
			long alignment = MAX(k_system_malloc_alignment, (unsigned long)(1 << alignment_bits));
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

				match_assert(THIS_FILE, 510, (new_system_address&k_system_malloc_alignment_mask)==0);
				match_assert(THIS_FILE, 511, (new_aligned_address&(alignment-1))==0);
				match_assert(THIS_FILE, 512, new_system_address<=new_aligned_address-k_header_size);
				match_assert(THIS_FILE, 513, new_aligned_address+new_size<=new_system_address+new_system_size);

				new_aligned_pointer = pointer_from_address(new_aligned_address);

				if (new_offset != old_offset)
				{
					unsigned int data_address = new_system_address + old_offset;
					unsigned int data_size = MIN(new_size, old_size);

					match_assert(THIS_FILE, 523, new_system_address<=data_address-k_header_size);
					match_assert(THIS_FILE, 524, data_address+data_size<=new_system_address+new_system_size);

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
#ifdef TAG_BUILD
	HCURSOR cursor = LoadCursorW(NULL, (LPCWSTR)IDC_WAIT);
#else
	HCURSOR cursor = LoadCursorA(NULL, (LPCSTR)IDC_WAIT);
#endif

	if (cursor)
	{
		SetCursor(cursor);
	}
#endif
}

void system_alert(char const *error_message)
{
#ifndef _XBOX
#ifdef TAG_BUILD
	MessageBoxA(NULL, error_message, c_string_converter(c_string_resource(585).c_str()).get_utf8(), MB_OK);
#else
	MessageBoxA(NULL, error_message, "Error", MB_OK);
#endif
#endif
}

void system_alert(wchar_t const *error_message)
{
#ifndef _XBOX
#ifdef TAG_BUILD
	MessageBoxW(NULL, error_message, c_string_converter(c_string_resource(585).c_str()).get_wide(), MB_OK);
#else
	MessageBoxW(NULL, error_message, L"Error", MB_OK);
#endif
#endif
}

#ifdef DEBUG
bool is_debugger_present(void)
{
	bool debugger_present = false;

#ifdef _XBOX
	if (!g_set_never_a_debugger_present && (g_set_always_a_debugger_present || DmIsDebuggerPresent()))
	{
		debugger_present = true;
	}
#else
	/* Windows 95 does not have the function */
	HMODULE library = LoadLibraryA("Kernel32.dll");

	if (library)
	{
		BOOL (WINAPI *is_debugger_present_procedure)(void) = (BOOL (WINAPI *)(void))GetProcAddress(library, "IsDebuggerPresent");

		if (is_debugger_present_procedure && is_debugger_present_procedure())
		{
			debugger_present = true;
		}

		FreeLibrary(library);
	}

	debugger_present |= g_set_always_a_debugger_present;
	debugger_present &= !g_set_never_a_debugger_present;
	debugger_present &= !force_crash_uploads;
#endif

	return debugger_present;
}
#endif
