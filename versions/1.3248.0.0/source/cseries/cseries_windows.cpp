#include "cseries/cseries.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries_windows.cpp"
#define LONG_MAX 0x7fffffffL
#define STATUS_BREAKPOINT 0x80000003UL
#define IDC_WAIT ((char const *)32514)

enum
{
	S_OK = 0,
	MB_OK = 0,
	MB_YESNO = 4,
	MB_TASKMODAL = 8192,
	IDYES = 6,
	MAX_PATH = 260
};

typedef void *HMODULE;
typedef void *HCURSOR;
typedef char const *LPCSTR;
typedef system_unique_identifier GUID;

struct SYSTEMTIME
{
	word wYear, wMonth, wDayOfWeek, wDay;
	word wHour, wMinute, wSecond, wMilliseconds;
};

struct MEMORYSTATUSEX
{
	dword dwLength, dwMemoryLoad;
	unsigned __int64 ullTotalPhys, ullAvailPhys;
	unsigned __int64 ullTotalPageFile, ullAvailPageFile;
	unsigned __int64 ullTotalVirtual, ullAvailVirtual;
	unsigned __int64 ullAvailExtendedVirtual;
};

struct WIN32_FILE_ATTRIBUTE_DATA
{
	dword dwFileAttributes;
	dword ftCreationTime[2];
	dword ftLastAccessTime[2];
	dword ftLastWriteTime[2];
	dword nFileSizeHigh;
	dword nFileSizeLow;
};

extern "C"
{
	int memcmp(void const *, void const *, size_t);
	__declspec(dllimport) __declspec(noreturn) void exit(int);
	__declspec(dllimport) int system(char const *);
	__declspec(dllimport) __int64 _time64(__int64 *);
	__declspec(dllimport) int QueryPerformanceCounter(__int64 *);
	__declspec(dllimport) int QueryPerformanceFrequency(__int64 *);
	__declspec(dllimport) int GlobalMemoryStatusEx(MEMORYSTATUSEX *);
	__declspec(dllimport) dword GetEnvironmentVariableA(char const *, char *, dword);
	__declspec(dllimport) int MessageBoxA(void *, char const *, char const *, unsigned int);
	__declspec(dllimport) dword GetCurrentDirectoryA(dword, char *);
	__declspec(dllimport) int GetFileAttributesExA(char const *, int, WIN32_FILE_ATTRIBUTE_DATA *);
	__declspec(dllimport) HMODULE LoadLibraryW(wchar_t const *);
	__declspec(dllimport) void *GetProcAddress(HMODULE, char const *);
	__declspec(dllimport) dword GetCurrentProcessId(void);
	__declspec(dllimport) void Sleep(dword);
	__declspec(dllimport) int IsDebuggerPresent(void);
	__declspec(dllimport) void OutputDebugStringA(char const *);
	__declspec(dllimport) long CoCreateGuid(GUID *);
	__declspec(dllimport) dword timeGetTime(void);
	__declspec(dllimport) int GetUserNameA(char *, dword *);
	__declspec(dllimport) void SetLastError(dword);
	__declspec(dllimport) void GetLocalTime(SYSTEMTIME *);
	__declspec(dllimport) HCURSOR LoadCursorA(void *, char const *);
	__declspec(dllimport) HCURSOR SetCursor(HCURSOR);
}

// The name of the host lookup is inferred.
void *shell_get_game_engine(void);
void debug_memory_get_tracked_sizes(long *current_heap_size, long *current_nonheap_size);
char *csstrnzcat(char *s1, char const *s2, size_t size);
char *csnzappendf(char *buffer, size_t size, char const *format, ...);
void ascii_string_to_wchar_string(char const *src, wchar_t *dst, long count);

inline size_t address_from_pointer(void const *pointer)
{
	return (size_t)pointer;
}

inline void *pointer_from_address(size_t address)
{
	return (void *)address;
}

inline void *offset_pointer(void *pointer, long offset)
{
	return (byte *)pointer + offset;
}

inline long pointer_difference(void const *start, void const *end)
{
	return (long)((byte const *)end - (byte const *)start);
}

/* Sits right before the memory that system_malloc_aligned returns. */
struct s_aligned_allocation_header
{
	long size;
	long offset;
};

enum
{
	k_header_size = sizeof(s_aligned_allocation_header)
};

/* ---------- prototypes */

inline void *system_pointer_from_aligned_pointer(void *aligned_pointer);

extern bool force_crash_uploads;

/* what system_milliseconds adds to the clock of Windows; the name is ours */
static unsigned long g_system_milliseconds_offset;

/* set by hand in a debugger */
static bool volatile g_set_always_a_debugger_present;
static bool volatile g_set_never_a_debugger_present;

static __int64 g_system_start_ticks;

void system_exit(int code)
{
	__debugbreak();
	exit(code);
}

static __forceinline bool debugger_present_internal(void)
{
	bool debugger_present = false;
	if (IsDebuggerPresent())
	{
		debugger_present = true;
	}

	debugger_present |= g_set_always_a_debugger_present;
	debugger_present &= !g_set_never_a_debugger_present;
	debugger_present &= !force_crash_uploads;

	return debugger_present;
}

bool is_debugger_present(void)
{
	return debugger_present_internal();
}

// This translation unit inlines the debugger check even within large allocation routines.
#define is_debugger_present() debugger_present_internal()

void display_debug_string(char const *string)
{
	if (is_debugger_present())
	{
		char debug_string[4096];
		debug_string[0] = 0;
		csstrnzcpy(debug_string, string, sizeof(debug_string));
		csstrnzcat(debug_string, "\n", sizeof(debug_string));
		OutputDebugStringA(debug_string);
	}
}

class c_wide_string
{
public:
	explicit c_wide_string(char const *string)
	{
		m_buffer[0] = 0;
		ascii_string_to_wchar_string(string, m_buffer, NUMBEROF(m_buffer));
	}

	wchar_t const *c_str(void) const
	{
		return m_buffer;
	}

private:
	wchar_t m_buffer[256];
};

void *get_library_procedure(char const *library_name, char const *procedure_name, HMODULE *out_library)
{
	void *procedure = NULL;
	HMODULE library = NULL;
	char dll_path[MAX_PATH] = "";

	if (GetCurrentDirectoryA(sizeof(dll_path), dll_path))
	{
		WIN32_FILE_ATTRIBUTE_DATA attributes;
		if (GetFileAttributesExA(".\\bin", 0, &attributes))
		{
			csstrnzcat(dll_path, "\\bin\\", sizeof(dll_path));
		}

		csstrnzcat(dll_path, library_name, sizeof(dll_path));
		library = LoadLibraryW(c_wide_string(dll_path).c_str());
	}

	if (!library)
	{
		library = LoadLibraryW(c_wide_string(library_name).c_str());
	}

	if (library)
	{
		procedure = GetProcAddress(library, procedure_name);
	}
	if (out_library)
	{
		*out_library = library;
	}

	return procedure;
}

bool debugging_dialogs_enabled(void)
{
	if (shell_get_game_engine())
	{
		return false;
	}

	char dummy_string_space[2] = "";

	return GetEnvironmentVariableA("DONT_TREAD_ON_ME_WITH_DEBUGGING_DIALOGS", dummy_string_space, sizeof(dummy_string_space)) == 0;
}

bool tool_upload_spawning_enabled(void)
{
	char dummy_string_space[2] = "";

	return GetEnvironmentVariableA("DONT_SPAWN_TOOL_FOR_UPLOADS", dummy_string_space, sizeof(dummy_string_space)) == 0;
}

void handle_fatal_error(unsigned long exception_code, char const *exception_string)
{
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
}

void system_unique_identifier_get(system_unique_identifier *identifier)
{
	csmemset(identifier, 0, sizeof(*identifier));

	if (CoCreateGuid((GUID *)identifier) == S_OK)
	{
		return;
	}

	match_vassert(THIS_FILE, 272, false, "halt()");
}

bool system_unique_identifiers_equal(system_unique_identifier const *identifier1, system_unique_identifier const *identifier2)
{
	system_unique_identifier default_identifier;

	csmemset(&default_identifier, 0, sizeof(default_identifier));

	return memcmp(identifier1, &default_identifier, sizeof(default_identifier)) != 0
		&& memcmp(identifier1, identifier2, sizeof(*identifier1)) == 0;
}

// The name of this clock offset helper is inferred.
void system_milliseconds_start_before_sign_change(unsigned long milliseconds)
{
	unsigned long current_time = timeGetTime();
	unsigned long offset = 0x80000000 - current_time;

	g_system_milliseconds_offset = offset - milliseconds;
}

__int64 system_performance_counter(void)
{
	__int64 ticks;
	QueryPerformanceCounter(&ticks);
	return ticks;
}

__int64 system_performance_frequency(void)
{
	__int64 frequency;
	QueryPerformanceFrequency(&frequency);
	return frequency;
}

unsigned long system_milliseconds(void)
{
	__int64 elapsed = system_performance_counter() - g_system_start_ticks;
	return (unsigned long)(elapsed / (system_performance_frequency() / 1000)) + g_system_milliseconds_offset;
}

unsigned long system_seconds(void)
{
	return (unsigned long)_time64(NULL);
}

void system_get_user_name(char *name, short size)
{
	unsigned long length = size;

	if (!GetUserNameA(name, &length))
	{
		csstrnzcpy(name, "User Name", size);
		SetLastError(0);
	}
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

void *system_malloc_tracked(size_t size, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	void *result = system_malloc(size, source_file, source_line);

	return result;
}

void system_free_tracked(void *pointer, char const *source_file, long source_line)
{
	system_free(pointer);
}

void *system_malloc_aligned(size_t size, long alignment_bits, char const *file, long line)
{
	unsigned long const k_system_malloc_alignment_bits = system_memory_get_alignment_bits();
	unsigned long const k_system_malloc_alignment = 1 << k_system_malloc_alignment_bits;
	unsigned long const k_system_malloc_alignment_mask = k_system_malloc_alignment - 1;
	void *aligned_pointer = NULL;

	match_assert(THIS_FILE, 485, k_system_malloc_alignment>=k_header_size);
	match_assert(THIS_FILE, 486, size>0);
	match_assert(THIS_FILE, 487, size < LONG_MAX);

	{
		long alignment = MAX(k_system_malloc_alignment, (unsigned long)(1 << alignment_bits));
		size_t system_size = alignment + size;
		void *system_pointer = system_malloc(system_size, file, line);

		if (system_pointer)
		{
			size_t system_address = address_from_pointer(system_pointer);
			size_t aligned_address = (system_address + alignment) & ~(alignment - 1);
			long offset = aligned_address - system_address;

			match_assert(THIS_FILE, 500, (system_address&k_system_malloc_alignment_mask)==0);
			match_assert(THIS_FILE, 501, (aligned_address&(alignment-1))==0);
			match_assert(THIS_FILE, 502, system_address<=aligned_address-k_header_size);
			match_assert(THIS_FILE, 503, aligned_address+size<=system_address+system_size);

			aligned_pointer = pointer_from_address(aligned_address);
			((s_aligned_allocation_header *)aligned_pointer)[-1].size = size;
			((s_aligned_allocation_header *)aligned_pointer)[-1].offset = offset;
		}
	}

	return aligned_pointer;
}

void system_free_aligned(void *aligned_pointer)
{
	match_assert(THIS_FILE, 517, aligned_pointer);

	system_free(system_pointer_from_aligned_pointer(aligned_pointer));
}

inline void *system_pointer_from_aligned_pointer(void *aligned_pointer)
{
	return pointer_from_address(address_from_pointer(aligned_pointer) - ((s_aligned_allocation_header *)aligned_pointer)[-1].offset);
}

void *system_realloc_aligned(void *old_aligned_pointer, size_t new_size, long alignment_bits, char const *file, long line)
{
	void *new_aligned_pointer = NULL;

	if (new_size > 0)
	{
		unsigned long const k_system_malloc_alignment_bits = system_memory_get_alignment_bits();
		unsigned long const k_system_malloc_alignment = 1 << k_system_malloc_alignment_bits;
		unsigned long const k_system_malloc_alignment_mask = k_system_malloc_alignment - 1;

		if (old_aligned_pointer)
		{
			size_t old_size = ((s_aligned_allocation_header *)old_aligned_pointer)[-1].size;
			long old_offset = ((s_aligned_allocation_header *)old_aligned_pointer)[-1].offset;
			void *old_system_pointer = system_pointer_from_aligned_pointer(old_aligned_pointer);
			long alignment = MAX(k_system_malloc_alignment, (unsigned long)(1 << alignment_bits));
			size_t new_system_size = alignment + new_size;
			void *new_system_pointer;

			// The original comparison leaves data in place when shrinking would cut it off.
			if (alignment < old_offset && old_offset + old_size < alignment + new_size)
			{
				memmove(offset_pointer(old_system_pointer, alignment), old_aligned_pointer, old_size);
				old_offset = alignment;
			}

			new_system_pointer = system_realloc(old_system_pointer, new_system_size, file, line);
			if (new_system_pointer)
			{
				size_t new_system_address = address_from_pointer(new_system_pointer);
				size_t new_aligned_address = (new_system_address + alignment) & ~(alignment - 1);
				long new_offset = new_aligned_address - new_system_address;

				match_assert(THIS_FILE, 574, (new_system_address&k_system_malloc_alignment_mask)==0);
				match_assert(THIS_FILE, 575, (new_aligned_address&(alignment-1))==0);
				match_assert(THIS_FILE, 576, new_system_address<=new_aligned_address-k_header_size);
				match_assert(THIS_FILE, 577, new_aligned_address+new_size<=new_system_address+new_system_size);

				new_aligned_pointer = pointer_from_address(new_aligned_address);

				if (new_offset != old_offset)
				{
					size_t data_address = new_system_address + old_offset;
					size_t data_size = MIN(new_size, old_size);

					match_assert(THIS_FILE, 587, new_system_address<=data_address-k_header_size);
					match_assert(THIS_FILE, 588, data_address+data_size<=new_system_address+new_system_size);

					memmove(new_aligned_pointer, pointer_from_address(data_address), data_size);
				}

				((s_aligned_allocation_header *)new_aligned_pointer)[-1].size = new_size;
				((s_aligned_allocation_header *)new_aligned_pointer)[-1].offset = new_offset;
			}
			else if (old_aligned_pointer != offset_pointer(old_system_pointer, old_offset))
			{
				// Restore the old memory on failure.
				memmove(old_aligned_pointer, offset_pointer(old_system_pointer, old_offset), old_size);
				((s_aligned_allocation_header *)old_aligned_pointer)[-1].size = old_size;
				((s_aligned_allocation_header *)old_aligned_pointer)[-1].offset = pointer_difference(old_system_pointer, old_aligned_pointer);
			}
		}
		else
		{
			new_aligned_pointer = system_malloc_aligned(new_size, alignment_bits, file, line);
		}
	}
	else if (old_aligned_pointer)
	{
		system_free_aligned(old_aligned_pointer);
	}

	return new_aligned_pointer;
}

size_t system_get_used_memory_size_aligned(void *aligned_pointer)
{
	return system_get_used_memory_size(system_pointer_from_aligned_pointer(aligned_pointer));
}

void system_memory_information_get(s_system_memory_information *information)
{
	MEMORYSTATUSEX status;

	csmemset(information, 0, sizeof(*information));
	csmemset(&status, 0, sizeof(status));
	status.dwLength = sizeof(status);
	GlobalMemoryStatusEx(&status);

	information->free = (long)MIN(status.ullAvailVirtual, LONG_MAX);
	information->total = (long)MIN(status.ullTotalVirtual, LONG_MAX);
	debug_memory_get_tracked_sizes(&information->tracked_heap_size, &information->tracked_nonheap_size);
}

void system_show_wait_cursor(void)
{
	HCURSOR cursor = LoadCursorA(NULL, (LPCSTR)IDC_WAIT);

	if (cursor)
	{
		SetCursor(cursor);
	}
}

void system_alert(char const *error_message)
{
	MessageBoxA(NULL, error_message, "Error", MB_OK);
}
