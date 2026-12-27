/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "tag_files/files.h"
#ifndef TAG_BUILD
#include "cache/tnp_cache_engine.h"
#include "cseries/cseries_windows.h"
#endif

#include "cseries/system_headers.h"

/* ---------- constants */

enum
{
	k_copy_file_buffer_size = 0x10000,
#ifndef TAG_BUILD
	k_async_read_history_count = 128,
	k_async_read_history_buffer_size = 0x200000,
#endif

	/* a guess, as everything about these files: the tools only assert that there are none */
	k_maximum_temporary_file_count = 500
};

enum e_copy_file_work_state
{
	_copy_file_task_state_create_src = 0,
	_copy_file_task_state_create_dst,
	_copy_file_task_state_read,
	_copy_file_task_state_write,
	_copy_file_task_close,
	k_number_of_copy_file_work_states
};

enum e_copy_position_state
{
	_copy_position_state_read = 0,
	_copy_position_state_write
};

/* ---------- macros */

#define THIS_FILE "..\\cseries\\async_helpers.cpp"

/* ---------- types */

/* Every task is filled up to the size of an s_async_task. */
struct s_create_file_task
{
	wchar_t const *file_name;
	unsigned long access_mode;
	unsigned long sharing_mode;
	unsigned long creation_disposition;
	unsigned long flags_and_attributes;
	void * volatile *file;
	bool create_directories;
	char unused[23];
};

struct s_copy_file_task
{
	e_copy_file_work_state state;
	s_file_handle source_file;
	s_file_handle dest_file;
	unsigned long source_file_size;
	unsigned long bytes_read;
	unsigned long bytes_written;
	void *copy_buffer;
	bool volatile *success;
	long unused[4];
};

struct s_read_position_task
{
	void *file;
	void *buffer;
	unsigned long size;
	unsigned long offset;
	long volatile *bytes_read;
	unsigned long total_bytes_read;
	OVERLAPPED overlapped;
	long unused;
};

struct s_write_position_task
{
	void *file;
	void *buffer;
	unsigned long size;
	unsigned long offset;
	long volatile *bytes_written;
	unsigned long total_bytes_written;
	c_write_position_flags flags;
	long unused[5];
};

struct s_copy_position_task
{
	void *src;
	void *dst;
	unsigned long src_offset;
	unsigned long dst_offset;
	char *buffer;
	unsigned long size;
	long volatile *bytes_copied;
	unsigned long total_bytes_copied;
	e_copy_position_state state;
	long unused[3];
};

struct s_set_file_size_task
{
	void *file;
	long size;
	bool volatile *success;
	long unused[9];
};

struct s_read_entire_file_task
{
	char const *path;
	void *buffer;
	unsigned long buffer_size;
	unsigned long volatile *file_size_result;
	bool volatile *success;
	void *file;
	unsigned long file_size;
	long unused[5];
};

struct s_close_file_task
{
	void *file;
	long unused[11];
};

struct s_get_file_size_task
{
	void *file;
	unsigned long volatile *file_size;
	long unused[10];
};

struct s_async_flush_file_task
{
	void *file;
	long unused[11];
};

struct s_async_simple_callback_task
{
	e_async_completion (*callback)(s_async_task *, void *, long);
	unsigned char callback_data[35];
	c_enum<long, char, 0, 40> callback_data_size;
};

#ifndef TAG_BUILD
/* What was read last, with a copy of the data. Nothing looks at it, it is for the debugger; the names are ours. */
struct s_async_read_history_entry
{
	s_read_position_task task;
	unsigned long time;
	void const *buffer;
	unsigned long size;
	byte *data;
};

struct s_async_read_history
{
	s_async_read_history_entry entries[k_async_read_history_count];
	byte data[k_async_read_history_buffer_size];
	unsigned long data_offset;
	unsigned long entry_index;
};
#endif

/* ---------- prototypes */

/* Handles of files whose path ends with "tnptemp": "Tray and Play" writes the copies of the disc's files to them. The names are guesses. */
BOOL temporary_file_exists(void *file);
BOOL temporary_file_add(void *file);
void temporary_file_remove(void *file);
static unsigned long set_file_position(void *file, unsigned long offset);
#ifdef _XBOX
static void verify_writeable_memory(void *memory, long size);
#else
void verify_writeable_memory(void *memory, long size);
#endif
static void report_io_error(int success);
#ifndef TAG_BUILD
static void async_read_history_invalidate(byte const *data, unsigned long size);
static void async_read_history_add(s_read_position_task const *task, void const *buffer, unsigned long size);
#endif
static e_async_completion async_read_position_callback(s_async_task *in_task);
static e_async_completion async_write_position_callback(s_async_task *in_task);
static e_async_completion async_copy_position_callback(s_async_task *in_task);
static e_async_completion set_file_size_callback(s_async_task *in_task);
static e_async_completion read_entire_file_callback(s_async_task *in_task);
static e_async_completion close_file_callback(s_async_task *in_task);
static e_async_completion get_file_size_callback(s_async_task *in_task);
static e_async_completion async_flush_file_callback(s_async_task *in_task);

/* ---------- globals */

unsigned long k_maximum_async_read_size = 0x40000;
unsigned long k_maximum_async_write_size = 0x40000;

static void *temporary_files[k_maximum_temporary_file_count];
#ifndef TAG_BUILD
static s_async_read_history g_async_read_history;
#endif
static long temporary_file_count;
#ifndef TAG_BUILD
static c_tnp_compressed_file g_tnp_compressed_file;
#endif

/* ---------- code */

BOOL temporary_file_exists(void *file)
{
	long file_index;

	for (file_index = 0; file_index < temporary_file_count; file_index++)
	{
		if (file == temporary_files[file_index])
		{
			return TRUE;
		}
	}

	return FALSE;
}

BOOL temporary_file_add(void *file)
{
	if (temporary_file_exists(file) == TRUE)
	{
		return FALSE;
	}

	if (temporary_file_count < k_maximum_temporary_file_count && temporary_file_count >= 0)
	{
		temporary_files[temporary_file_count] = file;
		temporary_file_count++;

		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

void temporary_file_remove(void *file)
{
	long file_index = 0;
	BOOL found = FALSE;

	for (file_index = 0; file_index < temporary_file_count; file_index++)
	{
		if (file == temporary_files[file_index])
		{
			found = TRUE;
			break;
		}
	}

	if (found == TRUE)
	{
		for (long i = file_index; i < temporary_file_count - 1; i++)
		{
			temporary_files[i] = temporary_files[i + 1];
		}

		temporary_file_count--;
	}
}

#ifndef TAG_BUILD

/* the copies in this part of the buffer are about to be overwritten */
static void async_read_history_invalidate(byte const *data, unsigned long size)
{
	if (size > 0)
	{
		byte const *last = data + size - 1;

		for (unsigned long entry_index = 0; entry_index < k_async_read_history_count; entry_index++)
		{
			s_async_read_history_entry *entry = &g_async_read_history.entries[entry_index];

			if (entry->data && data <= entry->data + entry->size - 1 && last >= entry->data)
			{
				entry->data = NULL;
			}
		}
	}
}

static void async_read_history_add(s_read_position_task const *task, void const *buffer, unsigned long size)
{
	s_async_read_history_entry *entry = &g_async_read_history.entries[g_async_read_history.entry_index];

	g_async_read_history.entry_index = (g_async_read_history.entry_index + 1) % k_async_read_history_count;

	entry->task = *task;
	entry->time = system_milliseconds();
	entry->buffer = buffer;
	entry->size = size;
	entry->data = NULL;

	if (size <= k_async_read_history_buffer_size)
	{
		if (g_async_read_history.data_offset + size > k_async_read_history_buffer_size)
		{
			g_async_read_history.data_offset = 0;
		}

		byte *data = &g_async_read_history.data[g_async_read_history.data_offset];

		async_read_history_invalidate(data, size);
		g_async_read_history.data_offset += size;
		entry->data = data;
		csmemcpy(data, buffer, size);
	}
}

#endif

e_async_completion async_create_file_callback(s_async_task *in_task)
{
	s_create_file_task *task = (s_create_file_task *)in_task;
	wchar_t wszTemp[MAX_PATH];
	wcscpy_s(wszTemp, MAX_PATH, task->file_name);

	BOOL temporary_file = FALSE;

	if (task->access_mode & GENERIC_WRITE)
	{
		wchar_t const *extension = wcsstr(wszTemp, L"tnptemp");
		static unsigned int x_extension_length = wcslen(L"tnptemp");

		if (extension && x_extension_length == wcslen(extension))
		{
			temporary_file = TRUE;
		}
	}

	if (temporary_file == TRUE)
	{
#ifdef TAG_BUILD
		match_assert(THIS_FILE, 315, false);
#else
		g_tnp_cache_engine.open_file(wszTemp, task->access_mode, task->sharing_mode, task->creation_disposition, task->flags_and_attributes, task->file);
		temporary_file_add(*task->file);
#endif
	}
	else
	{
#ifndef TAG_BUILD
		wchar_t *cache_directory;

		g_tnp_cache_engine.get_cache_directory(&cache_directory);
		if (wcsstr(task->file_name, cache_directory) && wcsstr(task->file_name, L".dtz"))
		{
			g_tnp_compressed_file.close();
			g_tnp_compressed_file.open(task->file_name);
			*task->file = g_tnp_compressed_file.get_file();
		}
		else
#endif
		{
			*task->file = CreateFileW(task->file_name, task->access_mode, task->sharing_mode, NULL, task->creation_disposition, task->flags_and_attributes, NULL);
		}
	}

	if (*task->file == INVALID_HANDLE_VALUE && task->create_directories)
	{
		csstrtok_wide_data data;
		wchar_t buffer[256];
		wchar_t const *next_directory;
		c_static_wchar_string<256> directory_path;

		csstrnzcpy(buffer, task->file_name, NUMBEROF(buffer));
		next_directory = csstrtok(buffer, L"\\", true, &data);
		directory_path.set(L"");

		while (next_directory)
		{
			directory_path.append(next_directory);
			next_directory = csstrtok(NULL, L"\\", true, &data);
			if (next_directory)
			{
				CreateDirectoryW(directory_path.get_string(), NULL);
			}
			directory_path.append(L"\\");
		}

		if (temporary_file == TRUE)
		{
#ifdef TAG_BUILD
			match_assert(THIS_FILE, 375, false);
#else
			g_tnp_cache_engine.open_file(wszTemp, task->access_mode, task->sharing_mode, task->creation_disposition, task->flags_and_attributes, task->file);
#endif
		}
		else
		{
#ifndef TAG_BUILD
			wchar_t *cache_directory;

			g_tnp_cache_engine.get_cache_directory(&cache_directory);
			if (wcsstr(task->file_name, cache_directory) && wcsstr(task->file_name, L".dtz"))
			{
				g_tnp_compressed_file.close();
				g_tnp_compressed_file.open(task->file_name);
				*task->file = g_tnp_compressed_file.get_file();
			}
			else
#endif
			{
				*task->file = CreateFileW(task->file_name, task->access_mode, task->sharing_mode, NULL, task->creation_disposition, task->flags_and_attributes, NULL);
			}
		}
	}

	return _async_completion_done;
}

void async_create_file_from_reference_blocking(s_file_reference *file_reference, unsigned long desired_access, e_file_open_disposition creation_disposition, unsigned long flags_and_attributes, e_async_category category, s_file_handle volatile *file)
{
	long task_id;
	char file_path[256];
	bool volatile done;
	wchar_t file_path_wide[MAX_PATH];

	file_reference_get_path(file_reference, file_path);
	if (!MultiByteToWideChar(CP_UTF8, 0, file_path, -1, file_path_wide, NUMBEROF(file_path_wide)))
	{
		match_assert(THIS_FILE, 423, false);
	}

	task_id = async_create_file(file_path_wide, desired_access, creation_disposition, flags_and_attributes, category, _async_priority_blocking_generic, file, &done);
	async_yield_until_done(&done, false);
}

void async_flush_file_blocking(s_file_handle file, e_async_category category)
{
	bool volatile done = false;

	async_flush_file(file, category, _async_priority_blocking_generic, &done);
	async_yield_until_done(&done, false);
}

long async_create_file(wchar_t const *file_name, unsigned long desired_access, e_file_open_disposition creation_disposition, unsigned long flags_and_attributes, e_async_category category, e_async_priority priority, s_file_handle volatile *file, bool volatile *done)
{
	long task_id;
	s_create_file_task task;
	bool create_directories = false;
	unsigned long native_creation_disposition = 0;
	unsigned long native_access_mode = 0;
	unsigned long share_mode = 0;
	unsigned long native_flags_and_attributes = 0;
	csmemset(&task, 0, sizeof(task));

	switch (creation_disposition)
	{
	case _open_disposition_open_existing:
		native_creation_disposition = OPEN_EXISTING;
		break;

	case _open_disposition_open_create_always:
		native_creation_disposition = CREATE_ALWAYS;
		break;

	case _open_disposition_create_new:
		native_creation_disposition = CREATE_NEW;
		break;

	case _open_disposition_open_always:
	case _open_disposition_open_always_create_directories:
		native_creation_disposition = OPEN_ALWAYS;
		break;

	case _open_disposition_truncate_existing:
		native_creation_disposition = TRUNCATE_EXISTING;
		break;

	default:
		match_unreachable(THIS_FILE, 484);
		break;
	}

	switch (creation_disposition)
	{
	case _open_disposition_open_always_create_directories:
		create_directories = true;
		break;
	}

	if (TEST_BIT(desired_access, _permission_read_bit))
	{
		native_access_mode |= GENERIC_READ;
	}

	if (TEST_BIT(desired_access, _permission_write_bit))
	{
		native_access_mode |= GENERIC_WRITE;
	}
	else
	{
		share_mode = FILE_SHARE_READ;
	}

	if (TEST_BIT(flags_and_attributes, _file_flag_no_buffering_bit))
	{
		native_flags_and_attributes |= FILE_FLAG_NO_BUFFERING;
	}

	if (TEST_BIT(flags_and_attributes, _file_flag_random_access_bit))
	{
		match_assert(THIS_FILE, 515, !TEST_BIT(flags_and_attributes, _file_flag_sequential_scan_bit));

		native_flags_and_attributes |= FILE_FLAG_RANDOM_ACCESS;
	}
	else if (TEST_BIT(flags_and_attributes, _file_flag_sequential_scan_bit))
	{
		native_flags_and_attributes |= FILE_FLAG_SEQUENTIAL_SCAN;
	}

	if (TEST_BIT(flags_and_attributes, _file_flag_temporary_bit))
	{
		native_flags_and_attributes |= FILE_ATTRIBUTE_TEMPORARY;
	}

	if (TEST_BIT(flags_and_attributes, _file_flag_delete_on_close_bit))
	{
		native_flags_and_attributes |= FILE_FLAG_DELETE_ON_CLOSE;
	}

	task.file_name = file_name;
	task.access_mode = native_access_mode;
	task.sharing_mode = share_mode;
	task.creation_disposition = native_creation_disposition;
	task.flags_and_attributes = native_flags_and_attributes;
	task.file = &file->handle;
	task.create_directories = create_directories;

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_create_file_callback, done);
	return task_id;
}

e_async_completion async_copy_file_callback(s_async_task *in_task)
{
	match_unreachable(THIS_FILE, 577);

	bool failed = false;
	bool done = false;
	s_copy_file_task *task = (s_copy_file_task *)in_task;

	switch (task->state)
	{
	case _copy_file_task_state_create_src:
		if (task->source_file.handle == INVALID_HANDLE_VALUE)
		{
			failed = true;
		}
		else
		{
			task->state = _copy_file_task_state_create_dst;
			task->source_file_size = GetFileSize(task->source_file.handle, NULL);

			unsigned long position = 0;
			failed = set_file_position(task->source_file.handle, position) != position;
		}
		break;

	case _copy_file_task_state_create_dst:
		task->state = _copy_file_task_state_read;
		if (task->dest_file.handle == INVALID_HANDLE_VALUE)
		{
			failed = true;
		}
		else
		{
			unsigned long position = 0;
			failed = set_file_position(task->dest_file.handle, position) != position;
		}
		break;

	case _copy_file_task_state_read:
		failed = !ReadFile(task->source_file.handle, task->copy_buffer, k_copy_file_buffer_size, &task->bytes_read, NULL);
		async_record_read(k_copy_file_buffer_size);
		task->state = _copy_file_task_state_write;
		break;

	case _copy_file_task_state_write:
		{
			unsigned long bytes_written = k_copy_file_buffer_size;
			failed = !WriteFile(task->dest_file.handle, task->copy_buffer, task->bytes_read, &bytes_written, NULL);
			async_record_write(task->bytes_read);
			task->bytes_written += bytes_written;
			task->state = _copy_file_task_state_read;
			if (task->bytes_read < k_copy_file_buffer_size)
			{
				task->state = _copy_file_task_close;
			}
		}
		break;

	case _copy_file_task_close:
		done = true;
		break;

	default:
		match_vwarn(THIS_FILE, 654, false, "async copy state not handled");
		break;
	}

	if (failed)
	{
		*task->success = false;
		done = true;
	}
	else if (done)
	{
		*task->success = true;
	}

	return done ? _async_completion_done : _async_completion_retry;
}

static unsigned long set_file_position(void *file, unsigned long offset)
{
	static void *x_cached_file;

	long high_offset = 0;
	unsigned long start = SetFilePointer(file, 0, NULL, FILE_CURRENT);
	unsigned long result = SetFilePointer(file, offset, &high_offset, FILE_BEGIN);

	if (start != result || x_cached_file != file)
	{
		async_record_seek();
	}
	x_cached_file = file;

	return result;
}

bool async_copy_file_from_existing_file_blocking(s_file_handle source_file, s_file_handle dest_file, e_async_category category)
{
	bool success = false;
	bool done = false;

	if (!file_handle_is_valid(source_file))
	{
		goto finished;
	}

	if (!file_handle_is_valid(dest_file))
	{
		goto finished;
	}

	{
		char buffer[k_copy_file_buffer_size];
		long task_id;
		s_copy_file_task task;

		csmemset(&task, 0, sizeof(task));
		task.source_file.handle = source_file.handle;
		task.dest_file.handle = dest_file.handle;
		task.state = _copy_file_task_state_create_src;
		task.copy_buffer = buffer;
		task.success = &success;

		task_id = async_task_add(_async_priority_blocking_generic, (s_async_task *)&task, category, async_copy_file_callback, &done);
		async_yield_until_done(&done, false);
	}

finished:
	return success;
}

/* Nobody calls this one: the name is a guess. */
bool async_read_position_blocking(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done)
{
	s_read_position_task task;
	e_async_completion completion = _async_completion_retry;

	match_assert(THIS_FILE, 889, priority>=k_async_priorities_first_blocking && priority<=k_async_priorities_last_blocking);

	verify_writeable_memory(buffer, size);

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.buffer = buffer;
	task.size = size;
	task.offset = offset;
	task.bytes_read = bytes_read;
	task.overlapped.Offset = offset;

	while (completion != _async_completion_done)
	{
		completion = async_read_position_callback((s_async_task *)&task);
	}

	*done = true;

	return *done;
}

#ifdef _XBOX
static void verify_writeable_memory(void *memory, long size)
{
	static profile_section profile_section_async_verify_memory = { "async_verify_memory", NONE, true };
	c_profile_section_scoped scope(&profile_section_async_verify_memory);

	match_assert(THIS_FILE, 109, memory);

	for (long offset = 0; offset < size; offset += k_physical_memory_page_size)
	{
#ifdef DEBUG
		void *memory_address = offset_pointer(memory, offset);
		unsigned long protection = XQueryMemoryProtect(memory_address);

		match_assert(THIS_FILE, 123, (protection&PAGE_READONLY)==0 && (protection&PAGE_NOACCESS)==0 && (protection&PAGE_GUARD)==0);
#else
		char volatile *memory_address = (char volatile *)offset_pointer(memory, offset);
		*memory_address = *memory_address;
#endif
	}
}
#else
void verify_writeable_memory(void *memory, long size)
{
}
#endif

static e_async_completion async_read_position_callback(s_async_task *in_task)
{
	BOOL temporary_file = FALSE;
	s_read_position_task *read_task = (s_read_position_task *)in_task;
	bool pending = read_task->overlapped.hEvent != NULL;
	unsigned long bytes_read = 0;
	unsigned long read_size = MIN(read_task->size - read_task->total_bytes_read, k_maximum_async_read_size);

#ifndef TAG_BUILD
	if (g_tnp_compressed_file.get_file() == read_task->file)
	{
		temporary_file = TRUE;
	}

#endif
	if (pending)
	{
		BOOL result = GetOverlappedResult(read_task->file, &read_task->overlapped, &bytes_read, FALSE);

		if (!result)
		{
			unsigned long error_code = GetLastError();

			if (error_code == ERROR_IO_INCOMPLETE || error_code == ERROR_IO_PENDING)
			{
				pending = true;
			}
			else
			{
#ifdef TAG_BUILD
				report_io_error(TRUE);
#endif
				CloseHandle(read_task->overlapped.hEvent);
				read_task->overlapped.hEvent = NULL;
			}
		}
		else
		{
			pending = false;
			read_size = read_task->size;
			async_record_read(bytes_read);
			match_assert(THIS_FILE, 768, bytes_read==read_size);

			read_task->total_bytes_read += bytes_read;
			read_task->offset += bytes_read;

			if (read_task->bytes_read != NULL)
			{
				*read_task->bytes_read = read_task->total_bytes_read;
			}

#ifndef TAG_BUILD
			async_read_history_add(read_task, read_task->buffer, read_task->size);
#endif
			CloseHandle(read_task->overlapped.hEvent);
			read_task->overlapped.hEvent = NULL;
		}
	}
	else
	{
		unsigned long set_file_pointer_result = 0;

		if (!temporary_file)
		{
			/* an original bug: the result is lost */
			set_file_position(read_task->file, read_task->offset);
		}

		report_io_error(set_file_pointer_result != INVALID_SET_FILE_POINTER);

		if (set_file_pointer_result != INVALID_SET_FILE_POINTER)
		{
			void *destination = offset_pointer(read_task->buffer, read_task->total_bytes_read);
			BOOL read_file_success;

#ifndef TAG_BUILD
			if (temporary_file == TRUE)
			{
				bytes_read = g_tnp_compressed_file.read(read_task->offset, destination, read_size);
				read_file_success = bytes_read != 0;
			}
			else
#endif
			if (read_task->overlapped.hEvent = CreateEventW(NULL, FALSE, FALSE, NULL))
			{
				read_size = read_task->size;
				read_file_success = ReadFile(read_task->file, destination, read_size, NULL, &read_task->overlapped);
				if (!read_file_success)
				{
					unsigned long error_code = GetLastError();

					if (error_code == ERROR_IO_PENDING)
					{
						pending = true;
					}
					else
					{
						report_io_error(FALSE);
						CloseHandle(read_task->overlapped.hEvent);
						read_task->overlapped.hEvent = NULL;
					}
				}
				else
				{
					GetOverlappedResult(read_task->file, &read_task->overlapped, &bytes_read, TRUE);
					CloseHandle(read_task->overlapped.hEvent);
				}
			}
			else
			{
				report_io_error(FALSE);
			}

			if (!pending)
			{
				async_record_read(read_size);
				report_io_error(read_file_success);

				read_task->total_bytes_read += bytes_read;
				read_task->offset += bytes_read;

				if (read_task->bytes_read != NULL)
				{
					*read_task->bytes_read = read_task->total_bytes_read;
				}

#ifndef TAG_BUILD
				async_read_history_add(read_task, destination, read_size);
#endif
			}
		}
	}

	return !pending && (read_task->size == read_task->total_bytes_read || bytes_read < read_size) ? _async_completion_done : _async_completion_retry;
}

static void report_io_error(int success)
{
#ifdef DEBUG
	if (!success)
	{
		unsigned long error_code = GetLastError();
		char const *error_string = "";

		switch (error_code)
		{
		case ERROR_INVALID_PARAMETER:
			error_string = "ERROR_INVALID_PARAMETER";
			break;

		case ERROR_NEGATIVE_SEEK:
			error_string = "ERROR_NEGATIVE_SEEK";
			break;
		}

		error(_error_silent, "io error: %d %s", error_code, error_string);
	}
#endif
}

long async_read_position(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done)
{
	verify_writeable_memory(buffer, size);

	long task_id;
	s_read_position_task task;
	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.buffer = buffer;
	task.size = size;
	task.offset = offset;
	task.bytes_read = bytes_read;
	task.overlapped.Offset = offset;

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_read_position_callback, done);
	return task_id;
}

/* The two names are guesses. */
BOOL read_file_overlapped_blocking(void *file, void *buffer, unsigned long size, unsigned long *bytes_read, unsigned long offset)
{
	BOOL success = FALSE;
	OVERLAPPED overlapped = { 0 };

	overlapped.Offset = offset;
	overlapped.hEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
	if (overlapped.hEvent)
	{
		success = ReadFile(file, buffer, size, bytes_read, &overlapped);
		if (!success && GetLastError() == ERROR_IO_PENDING)
		{
			success = GetOverlappedResult(file, &overlapped, bytes_read, TRUE);
		}

		CloseHandle(overlapped.hEvent);
	}
	else
	{
		success = FALSE;
	}

	return success;
}

BOOL write_file_overlapped_blocking(void *file, void const *buffer, unsigned long size, unsigned long *bytes_written, unsigned long offset)
{
	BOOL success = FALSE;
	OVERLAPPED overlapped = { 0 };

	overlapped.Offset = offset;
	overlapped.hEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
	if (overlapped.hEvent)
	{
		success = WriteFile(file, buffer, size, bytes_written, &overlapped);
		if (!success && GetLastError() == ERROR_IO_PENDING)
		{
			success = GetOverlappedResult(file, &overlapped, bytes_written, TRUE);
		}

		CloseHandle(overlapped.hEvent);
	}
	else
	{
		success = FALSE;
	}

	return success;
}

long async_write_position_ex(s_file_handle file, void *buffer, long size, unsigned long offset, c_write_position_flags flags, e_async_category category, e_async_priority priority, long volatile *bytes_written, bool volatile *done)
{
	long task_id;
	s_write_position_task task;

	if (bytes_written != NULL)
	{
		*bytes_written = 0;
	}

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.buffer = buffer;
	task.size = size;
	task.offset = offset;
	task.bytes_written = bytes_written;
	task.flags = flags;

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_write_position_callback, done);
	return task_id;
}

static e_async_completion async_write_position_callback(s_async_task *in_task)
{
	e_async_completion result = _async_completion_retry;
	unsigned long bytes_written = NONE;
	s_write_position_task *write_task = (s_write_position_task *)in_task;
	unsigned long set_file_pointer_result;
	BOOL temporary_file = temporary_file_exists(write_task->file);

	if (!temporary_file)
	{
		set_file_pointer_result = set_file_position(write_task->file, write_task->offset);

		report_io_error(set_file_pointer_result != INVALID_SET_FILE_POINTER);

		match_assert(THIS_FILE, 1017, write_task->size >= write_task->total_bytes_written);
	}
	else
	{
		set_file_pointer_result = 3;
	}

	if (set_file_pointer_result == INVALID_SET_FILE_POINTER)
	{
		result = _async_completion_done;
	}
	else
	{
		unsigned long write_size = MIN(write_task->size - write_task->total_bytes_written, k_maximum_async_write_size);
		void *source = offset_pointer(write_task->buffer, write_task->total_bytes_written);
		BOOL write_file_success;

		if (temporary_file)
		{
#ifdef TAG_BUILD
			match_assert(THIS_FILE, 1040, false);
			write_file_success = FALSE;
#else
			write_file_success = g_tnp_cache_engine.write_file(write_task->file, source, write_size, &bytes_written, write_task->offset) >= 0;
#endif
		}
		else
		{
			write_file_success = write_file_overlapped_blocking(write_task->file, source, write_size, &bytes_written, write_task->offset);
		}

		async_record_write(write_size);
		report_io_error(write_file_success);

		write_task->total_bytes_written += bytes_written;
		write_task->offset += bytes_written;

		if (write_task->size == write_task->total_bytes_written || bytes_written < write_size)
		{
			if (write_task->bytes_written != NULL)
			{
				*write_task->bytes_written = write_task->total_bytes_written;
			}
			result = _async_completion_done;
		}
	}

	if (result == _async_completion_done && write_task->flags.test(_write_position_flush_bit))
	{
		if (!temporary_file)
		{
			FlushFileBuffers(write_task->file);
		}
		else
		{
#ifdef TAG_BUILD
			match_assert(THIS_FILE, 1079, false);
#else
			g_tnp_cache_engine.flush_file(write_task->file);
#endif
		}
	}

	return result;
}

long async_write_position(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_written, bool volatile *done)
{
	c_write_position_flags flags;
	flags.clear();

	long task_id = async_write_position_ex(file, buffer, size, offset, flags, category, priority, bytes_written, done);
	return task_id;
}

long async_copy_position(s_file_handle src, s_file_handle dst, void *buffer, long size, long src_offset, long dst_offset, e_async_category category, e_async_priority priority, long volatile *bytes_copied, bool volatile *done)
{
	if (bytes_copied != NULL)
	{
		*bytes_copied = 0;
	}

	verify_writeable_memory(buffer, size);

	long task_id;
	s_copy_position_task task;
	csmemset(&task, 0, sizeof(task));

	task.src = src.handle;
	task.dst = dst.handle;
	task.buffer = (char *)buffer;
	task.size = size;
	task.src_offset = src_offset;
	task.dst_offset = dst_offset;
	task.bytes_copied = bytes_copied;

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_copy_position_callback, done);
	return task_id;
}

static e_async_completion async_copy_position_callback(s_async_task *in_task)
{
	e_async_completion result = _async_completion_retry;
	s_copy_position_task *copy_task = (s_copy_position_task *)in_task;
	unsigned long max_io_size = MIN(k_maximum_async_write_size, k_maximum_async_read_size);
	unsigned long io_size = MIN(copy_task->size - copy_task->total_bytes_copied, max_io_size);

	if (copy_task->state == _copy_position_state_read)
	{
		BOOL temporary_file = FALSE;
		unsigned long set_file_pointer_result = 0;

#ifndef TAG_BUILD
		if (g_tnp_compressed_file.get_file() == copy_task->src)
		{
			temporary_file = TRUE;
		}
		else
#endif
		{
			set_file_pointer_result = set_file_position(copy_task->src, copy_task->src_offset);
		}

		unsigned long bytes_read = 0;

		report_io_error(set_file_pointer_result != INVALID_SET_FILE_POINTER);
		if (set_file_pointer_result != INVALID_SET_FILE_POINTER)
		{
			unsigned long read_size = io_size;
#ifdef TAG_BUILD
			unsigned long page_size = k_physical_memory_page_size;
#else
			unsigned long page_size;
#endif
			BOOL read_file_success;

#ifndef TAG_BUILD
			g_tnp_cache_engine.get_read_alignment(&page_size);
#endif

			if (((page_size - 1) & read_size) != 0)
			{
				read_size = ((page_size - 1) | read_size) + 1;
			}
			if (read_size > max_io_size)
			{
				read_size = max_io_size;
			}

			if (temporary_file == TRUE)
			{
#ifndef TAG_BUILD
				bytes_read = g_tnp_compressed_file.read(copy_task->src_offset, copy_task->buffer + copy_task->total_bytes_copied, read_size);
				read_file_success = bytes_read != 0;
#endif
			}
			else
			{
				read_file_success = ReadFile(copy_task->src, copy_task->buffer + copy_task->total_bytes_copied, read_size, &bytes_read, NULL);
			}

			async_record_read(io_size);
			report_io_error(read_file_success && io_size == bytes_read);
			bytes_read = read_file_success ? bytes_read : 0;
			copy_task->src_offset += bytes_read;
		}

		if (bytes_read < io_size)
		{
			result = _async_completion_done;
		}
		copy_task->state = _copy_position_state_write;
	}
	else
	{
		unsigned long bytes_written = 0;
		BOOL temporary_file = temporary_file_exists(copy_task->dst);

		if (!temporary_file)
		{
			unsigned long set_file_pointer_result = set_file_position(copy_task->dst, copy_task->dst_offset);

			report_io_error(set_file_pointer_result != INVALID_SET_FILE_POINTER);
			if (set_file_pointer_result != INVALID_SET_FILE_POINTER)
			{
				BOOL write_file_success = WriteFile(copy_task->dst, copy_task->buffer + copy_task->total_bytes_copied, io_size, &bytes_written, NULL);

				async_record_write(io_size);
				report_io_error(write_file_success && io_size == bytes_written);
				bytes_written = write_file_success ? bytes_written : 0;
				copy_task->total_bytes_copied += bytes_written;
				copy_task->dst_offset += bytes_written;
			}
		}
		else
		{
			BOOL write_file_success = FALSE;

#ifdef TAG_BUILD
			match_assert(THIS_FILE, 1276, false);
#else
			write_file_success = g_tnp_cache_engine.write_file(copy_task->dst, copy_task->buffer + copy_task->total_bytes_copied, io_size, &bytes_written, copy_task->dst_offset) >= 0;
#endif

			async_record_write(io_size);
			report_io_error(write_file_success && io_size == bytes_written);
			bytes_written = write_file_success ? bytes_written : 0;
			copy_task->total_bytes_copied += bytes_written;
			copy_task->dst_offset += bytes_written;
		}

		if (copy_task->size == copy_task->total_bytes_copied || bytes_written < io_size)
		{
			result = _async_completion_done;
		}
		copy_task->state = _copy_position_state_read;
	}

	if (copy_task->bytes_copied != NULL)
	{
		*copy_task->bytes_copied = copy_task->total_bytes_copied;
	}

	return result;
}

long async_set_file_size(s_file_handle file, long size, e_async_category category, e_async_priority priority, bool volatile *success, bool volatile *done)
{
	long task_id;
	s_set_file_size_task task;

	if (success != NULL)
	{
		*success = false;
	}

	match_assert(THIS_FILE, 1383, sizeof(task) == sizeof(s_async_task));

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.size = size;
	task.success = success;

	task_id = async_task_add(priority, (s_async_task *)&task, category, set_file_size_callback, done);
	return task_id;
}

static e_async_completion set_file_size_callback(s_async_task *in_task)
{
	bool success = true;
	s_set_file_size_task *task = (s_set_file_size_task *)in_task;

	success = set_file_position(task->file, task->size) != INVALID_SET_FILE_POINTER;
	if (success)
	{
		success = SetEndOfFile(task->file) != FALSE;
	}

	if (task->success != NULL)
	{
		*task->success = success;
	}

	return _async_completion_done;
}

long async_read_entire_file(char const *path, void *buffer, unsigned long size, unsigned long volatile *file_size, e_async_category category, e_async_priority priority, bool volatile *success, bool volatile *done)
{
	verify_writeable_memory(buffer, size);

	if (success != NULL)
	{
		*success = false;
	}
	if (file_size != NULL)
	{
		*file_size = 0;
	}

	long task_id;
	s_read_entire_file_task task;
	csmemset(&task, 0, sizeof(task));

	task.path = path;
	task.buffer = buffer;
	task.buffer_size = size;
	task.file_size_result = file_size;
	task.success = success;
	task.file = INVALID_HANDLE_VALUE;
	task.file_size = INVALID_FILE_SIZE;

	task_id = async_task_add(priority, (s_async_task *)&task, category, read_entire_file_callback, done);
	return task_id;
}

static e_async_completion read_entire_file_callback(s_async_task *in_task)
{
	bool done = false;
	bool success = true;
	s_read_entire_file_task *task = (s_read_entire_file_task *)in_task;

	if (task->file == INVALID_HANDLE_VALUE)
	{
		task->file = CreateFileA(task->path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		success = task->file != INVALID_HANDLE_VALUE;
	}
	else if (task->file_size == INVALID_FILE_SIZE)
	{
		task->file_size = GetFileSize(task->file, NULL);
		success = task->file_size != INVALID_FILE_SIZE;
		if (success)
		{
			if (task->file_size_result != NULL)
			{
				*task->file_size_result = task->file_size;
			}
		}
	}
	else
	{
		unsigned long bytes_to_read = MIN(task->file_size, task->buffer_size);
		unsigned long bytes_read;
		BOOL read_file_success = ReadFile(task->file, task->buffer, bytes_to_read, &bytes_read, NULL);

		async_record_read(bytes_to_read);

		success = read_file_success && bytes_read == bytes_to_read;
		done = true;
	}

	if (!success || done)
	{
		if (task->file != INVALID_HANDLE_VALUE)
		{
			BOOL close_handle_success = CloseHandle(task->file);
			match_assert(THIS_FILE, 1454, close_handle_success);
		}
		if (task->success != NULL)
		{
			*task->success = success;
		}
	}

	e_async_completion result = done || !success ? _async_completion_done : _async_completion_retry;
	return result;
}

long async_close_file(s_file_handle file, e_async_category category, e_async_priority priority, bool volatile *done)
{
	long task_id;
	s_close_file_task task;

	match_assert(THIS_FILE, 1542, sizeof(task) == sizeof(s_async_task));

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;

	task_id = async_task_add(priority, (s_async_task *)&task, category, close_file_callback, done);
	return task_id;
}

static e_async_completion close_file_callback(s_async_task *in_task)
{
	s_close_file_task *task = (s_close_file_task *)in_task;

	if (!temporary_file_exists(task->file))
	{
#ifndef TAG_BUILD
		if (g_tnp_compressed_file.get_file() == task->file)
		{
			g_tnp_compressed_file.close();
		}
		else
#endif
		{
			CloseHandle(task->file);
		}
	}
#ifndef TAG_BUILD
	else
	{
		g_tnp_cache_engine.close_file(task->file);
		temporary_file_remove(task->file);
	}
#endif

	return _async_completion_done;
}

long async_get_file_size(s_file_handle file, unsigned long volatile *file_size, e_async_category category, e_async_priority priority, bool volatile *done)
{
	long task_id;
	s_get_file_size_task task;

	*file_size = 0;

	match_assert(THIS_FILE, 1576, sizeof(task) == sizeof(s_async_task));

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.file_size = file_size;

	task_id = async_task_add(priority, (s_async_task *)&task, category, get_file_size_callback, done);
	return task_id;
}

static e_async_completion get_file_size_callback(s_async_task *in_task)
{
	s_get_file_size_task *task = (s_get_file_size_task *)in_task;

	*task->file_size = GetFileSize(task->file, NULL);

	return _async_completion_done;
}

long async_flush_file(s_file_handle file, e_async_category category, e_async_priority priority, bool volatile *done)
{
	long task_id;
	s_async_flush_file_task task;
	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_flush_file_callback, done);
	return task_id;
}

static e_async_completion async_flush_file_callback(s_async_task *in_task)
{
	s_async_flush_file_task *task = (s_async_flush_file_task *)in_task;

	if (!temporary_file_exists(task->file))
	{
		BOOL result = FlushFileBuffers(task->file);
	}
	else
	{
#ifdef TAG_BUILD
		match_assert(THIS_FILE, 1609, false);
#else
		g_tnp_cache_engine.flush_file(task->file);
#endif
	}

	return _async_completion_done;
}

void async_compare_tasks_start(s_compare_tasks_data *compare_task_data)
{
	csmemset(compare_task_data, 0, sizeof(*compare_task_data));
}

bool async_compare_tasks(s_compare_tasks_data *compare_tasks_data, e_async_completion (*callback_1)(s_async_task *), e_async_completion (*callback_2)(s_async_task *), e_async_priority async_priority_1, e_async_priority async_priority_2, s_async_task const *task_1, s_async_task const *task_2)
{
	bool result = false;

	if (async_priority_1 > async_priority_2)
	{
		result = true;
	}
	else if (async_priority_1 < async_priority_2)
	{
		result = false;
	}
	else if (callback_1 == async_read_position_callback && callback_2 != async_read_position_callback)
	{
		result = true;
	}
	else if (callback_1 != async_read_position_callback && callback_2 == async_read_position_callback)
	{
		result = false;
	}
	else if (callback_1 == async_read_position_callback && callback_2 == async_read_position_callback)
	{
		if (!compare_tasks_data->valid)
		{
			result = false;
		}
		else
		{
			unsigned long handle_offset_1 = (unsigned long)((s_read_position_task const *)task_1)->file;
			unsigned long handle_offset_2 = (unsigned long)((s_read_position_task const *)task_2)->file;
			unsigned long file_offset_1 = ((s_read_position_task const *)task_1)->offset;
			unsigned long file_offset_2 = ((s_read_position_task const *)task_2)->offset;

			handle_offset_1 -= (unsigned long)compare_tasks_data->handle.handle;
			handle_offset_2 -= (unsigned long)compare_tasks_data->handle.handle;
			file_offset_1 -= compare_tasks_data->offset;
			file_offset_2 -= compare_tasks_data->offset;

			if (handle_offset_1 < handle_offset_2)
			{
				result = true;
			}
			else if (handle_offset_1 > handle_offset_2)
			{
				result = false;
			}
			else
			{
				result = file_offset_1 < file_offset_2;
			}
		}
	}

	if (callback_2 == async_read_position_callback)
	{
		compare_tasks_data->handle.handle = ((s_read_position_task const *)task_2)->file;
		compare_tasks_data->offset = ((s_read_position_task const *)task_2)->offset;
		compare_tasks_data->valid = true;
	}

	return result;
}

e_async_completion async_simple_callback_task_callback(s_async_task *in_task)
{
	s_async_simple_callback_task *task = (s_async_simple_callback_task *)in_task;

	return task->callback(in_task, task->callback_data, task->callback_data_size);
}

long async_queue_simple_callback(e_async_completion (*callback)(s_async_task *, void *, long), void const *data, long data_size, e_async_priority priority, bool volatile *done)
{
	s_async_simple_callback_task task;
	long task_id = NONE;
	csmemset(&task, 0, sizeof(task));

	match_assert(THIS_FILE, 1740, sizeof(task.callback_data)>=data_size);
	if (sizeof(task.callback_data) >= data_size)
	{
		task.callback = callback;
		csmemcpy(task.callback_data, data, data_size);
		task.callback_data_size = data_size;

		task_id = async_task_add(priority, (s_async_task *)&task, _async_category_none, async_simple_callback_task_callback, done);
	}

	return task_id;
}
