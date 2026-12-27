#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "cseries/async_helpers.h"
#include "cache/cache_file_header.h"
#include "cache/cache_file_compress_windows.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\async_helpers.cpp"
#define match_unreachable(file, line) match_vassert(file, line, false, "unreachable")

typedef int BOOL;
#define FALSE 0
#define TRUE 1
#define INVALID_HANDLE_VALUE ((void *)NONE)
#define INVALID_FILE_SIZE ((unsigned long)NONE)
#define INVALID_SET_FILE_POINTER ((unsigned long)NONE)
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 1
#define FILE_CURRENT 1
#define FILE_BEGIN 0
#define OPEN_EXISTING 3
#define FILE_ATTRIBUTE_NORMAL 0x80
#define ERROR_IO_PENDING 997

struct OVERLAPPED
{
	size_t Internal;
	size_t InternalHigh;
	unsigned long Offset;
	unsigned long OffsetHigh;
	void *hEvent;
};

union LARGE_INTEGER
{
	__int64 QuadPart;
	struct
	{
		unsigned long LowPart;
		long HighPart;
	};
};

extern "C"
{
	__declspec(dllimport) void *__stdcall CreateFileA(char const *, unsigned long, unsigned long, void *, unsigned long, unsigned long, void *);
	__declspec(dllimport) BOOL __stdcall CloseHandle(void *);
	__declspec(dllimport) BOOL __stdcall FlushFileBuffers(void *);
	__declspec(dllimport) BOOL __stdcall ReadFile(void *, void *, unsigned long, unsigned long *, OVERLAPPED *);
	__declspec(dllimport) BOOL __stdcall WriteFile(void *, void const *, unsigned long, unsigned long *, OVERLAPPED *);
	__declspec(dllimport) void *__stdcall CreateEventW(void *, BOOL, BOOL, wchar_t const *);
	__declspec(dllimport) BOOL __stdcall GetOverlappedResult(void *, OVERLAPPED *, unsigned long *, BOOL);
	__declspec(dllimport) unsigned long __stdcall GetLastError();
	__declspec(dllimport) BOOL __stdcall GetFileSizeEx(void *, LARGE_INTEGER *);
	__declspec(dllimport) BOOL __stdcall SetEndOfFile(void *);
	__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *, long, long *, unsigned long);
}

extern void (*g_async_profile_begin)(char const *);
extern void (*g_async_profile_end)();

class c_async_profile_scope
{
public:
	c_async_profile_scope(char const *name)
	{
		if (g_async_profile_begin)
		{
			g_async_profile_begin(name);
		}
	}

	~c_async_profile_scope()
	{
		if (g_async_profile_end)
		{
			g_async_profile_end();
		}
	}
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

// The caller allocates each task at its own size, even though async_task_add copies a full s_async_task.
struct s_create_file_task
{
	wchar_t const *file_name;
	void * volatile *file;
	unsigned long access_mode;
	unsigned long sharing_mode;
	unsigned long creation_disposition;
	unsigned long flags_and_attributes;
	bool create_directories;
	char unused[7];
};

struct s_copy_file_task
{
	s_file_handle source_file;
	s_file_handle dest_file;
	void *copy_buffer;
	bool volatile *success;
	e_copy_file_work_state state;
	unsigned long source_file_size;
	unsigned long bytes_read;
	unsigned long bytes_written;
};

struct s_read_position_task
{
	void *file;
	void *buffer;
	long volatile *bytes_read;
	OVERLAPPED overlapped;
	unsigned long size;
	unsigned long offset;
	unsigned long total_bytes_read;
};

struct s_write_position_task
{
	void *file;
	void *buffer;
	long volatile *bytes_written;
	unsigned long size;
	unsigned long offset;
	unsigned long total_bytes_written;
	c_write_position_flags flags;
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
};

struct s_set_file_size_task
{
	void *file;
	bool volatile *success;
	long size;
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
};

struct s_close_file_task
{
	void *file;
};

struct s_get_file_size_task
{
	void *file;
	unsigned long volatile *file_size;
};

struct s_async_flush_file_task
{
	void *file;
};

struct s_async_simple_callback_task
{
	e_async_completion (*callback)(s_async_task *, void *, long);
	unsigned char callback_data[54];
	char callback_data_size;
};

e_async_completion async_read_position_callback(s_async_task *in_task);
e_async_completion async_write_position_callback(s_async_task *in_task);
e_async_completion async_copy_position_callback(s_async_task *in_task);
e_async_completion set_file_size_callback(s_async_task *in_task);
e_async_completion read_entire_file_callback(s_async_task *in_task);
e_async_completion close_file_callback(s_async_task *in_task);
e_async_completion get_file_size_callback(s_async_task *in_task);
e_async_completion async_flush_file_callback(s_async_task *in_task);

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

void async_flush_file_blocking(s_file_handle file, e_async_category category)
{
	bool volatile done = false;

	async_flush_file(file, category, _async_priority_blocking_generic, &done);
	async_yield_until_done(&done, false);
}

long async_read_position(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done)
{
	long task_id;
	s_read_position_task task;
	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.buffer = buffer;
	task.size = size;
	task.offset = offset;
	task.bytes_read = bytes_read;
	task.overlapped.Offset = offset;

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_read_position_callback, "async_read_position", done);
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

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_write_position_callback, "async_write_position_ex", done);
	return task_id;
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

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_copy_position_callback, "async_copy_position", done);
	return task_id;
}

long async_set_file_size(s_file_handle file, long size, e_async_category category, e_async_priority priority, bool volatile *success, bool volatile *done)
{
	long task_id;
	s_set_file_size_task task;

	if (success != NULL)
	{
		*success = false;
	}

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.size = size;
	task.success = success;

	task_id = async_task_add(priority, (s_async_task *)&task, category, set_file_size_callback, "async_set_file_size", done);
	return task_id;
}

e_async_completion set_file_size_callback(s_async_task *in_task)
{
	c_async_profile_scope scope("set_file_size_callback");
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

	task_id = async_task_add(priority, (s_async_task *)&task, category, read_entire_file_callback, "async_read_entire_file", done);
	return task_id;
}

e_async_completion read_entire_file_callback(s_async_task *in_task)
{
	c_async_profile_scope scope("read_entire_file_callback");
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
		LARGE_INTEGER size;
		BOOL size_valid = GetFileSizeEx(task->file, &size);
		task->file_size = size.LowPart;
		success = size_valid != FALSE;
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
			match_assert(THIS_FILE, 1925, close_handle_success);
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

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;

	task_id = async_task_add(priority, (s_async_task *)&task, category, close_file_callback, "async_close_file", done);
	return task_id;
}

e_async_completion close_file_callback(s_async_task *in_task)
{
	s_close_file_task *task = (s_close_file_task *)in_task;
	CloseHandle(task->file);
	return _async_completion_done;
}

long async_get_file_size(s_file_handle file, unsigned long volatile *file_size, e_async_category category, e_async_priority priority, bool volatile *done)
{
	long task_id;
	s_get_file_size_task task;

	*file_size = 0;

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.file_size = file_size;

	task_id = async_task_add(priority, (s_async_task *)&task, category, get_file_size_callback, "async_get_file_size", done);
	return task_id;
}

e_async_completion get_file_size_callback(s_async_task *in_task)
{
	s_get_file_size_task *task = (s_get_file_size_task *)in_task;

	LARGE_INTEGER size;
	GetFileSizeEx(task->file, &size);
	*task->file_size = size.LowPart;

	return _async_completion_done;
}

long async_flush_file(s_file_handle file, e_async_category category, e_async_priority priority, bool volatile *done)
{
	long task_id;
	s_async_flush_file_task task;
	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_flush_file_callback, "async_flush_file", done);
	return task_id;
}

e_async_completion async_flush_file_callback(s_async_task *in_task)
{
	s_async_flush_file_task *task = (s_async_flush_file_task *)in_task;
	FlushFileBuffers(task->file);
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
			__int64 handle_offset_1 = (__int64)((s_read_position_task const *)task_1)->file;
			__int64 handle_offset_2 = (__int64)((s_read_position_task const *)task_2)->file;
			unsigned long file_offset_1 = ((s_read_position_task const *)task_1)->offset;
			unsigned long file_offset_2 = ((s_read_position_task const *)task_2)->offset;

			handle_offset_1 -= (__int64)compare_tasks_data->handle.handle;
			handle_offset_2 -= (__int64)compare_tasks_data->handle.handle;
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
	c_async_profile_scope scope("async_simple_callback_task_callback");
	s_async_simple_callback_task *task = (s_async_simple_callback_task *)in_task;

	return task->callback(in_task, task->callback_data, task->callback_data_size);
}

long async_queue_simple_callback(e_async_completion (*callback)(s_async_task *, void *, long), void const *data, long data_size, e_async_priority priority, bool volatile *done)
{
	s_async_simple_callback_task task;
	long task_id = NONE;
	csmemset(&task, 0, sizeof(task));

	match_assert(THIS_FILE, 2180, sizeof(task.callback_data)>=data_size);
	if (sizeof(task.callback_data) >= data_size)
	{
		task.callback = callback;
		csmemcpy(task.callback_data, data, data_size);
		task.callback_data_size = (char)data_size;

		task_id = async_task_add(priority, (s_async_task *)&task, _async_category_none, async_simple_callback_task_callback, "async_queue_simple_callback", done);
	}

	return task_id;
}

unsigned long k_maximum_async_read_size = 0x40000;
unsigned long k_maximum_async_write_size = 0x40000;

#define ERROR_INVALID_PARAMETER 87
#define ERROR_NEGATIVE_SEEK 131
#define ERROR_HANDLE_EOF 38
#define k_physical_memory_page_size 4096

static void report_io_error(bool success)
{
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

		case ERROR_HANDLE_EOF:
			error_string = "ERROR_HANDLE_EOF";
			break;
		}

		error(_error_silent, "io error: %d %s", error_code, error_string);
	}
}

e_async_completion async_copy_position_callback(s_async_task *in_task)
{
	c_async_profile_scope scope("async_copy_position_callback");
	e_async_completion result = _async_completion_retry;
	s_copy_position_task *copy_task = (s_copy_position_task *)in_task;
	unsigned long max_io_size = MIN(k_maximum_async_write_size, k_maximum_async_read_size);
	unsigned long io_size = MIN(copy_task->size - copy_task->total_bytes_copied, max_io_size);

	if (copy_task->state == _copy_position_state_read)
	{
		unsigned long set_file_pointer_result = set_file_position(copy_task->src, copy_task->src_offset);

		unsigned long bytes_read = 0;

		report_io_error(set_file_pointer_result != INVALID_SET_FILE_POINTER);
		if (set_file_pointer_result != INVALID_SET_FILE_POINTER)
		{
			unsigned long read_size = io_size;

			unsigned long page_size = k_physical_memory_page_size;

			BOOL read_file_success;

			if (((page_size - 1) & read_size) != 0)
			{
				read_size = ((page_size - 1) | read_size) + 1;
			}
			if (read_size > max_io_size)
			{
				read_size = max_io_size;
			}

			read_file_success = ReadFile(copy_task->src, copy_task->buffer + copy_task->total_bytes_copied, read_size, &bytes_read, NULL);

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

#define k_copy_file_buffer_size 0x10000
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define FILE_FLAG_NO_BUFFERING 0x20000000
#define FILE_FLAG_RANDOM_ACCESS 0x10000000
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000
#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000
#define FILE_ATTRIBUTE_TEMPORARY 0x00000100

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
		match_unreachable(THIS_FILE, 353);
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
		match_assert(THIS_FILE, 384, !TEST_BIT(flags_and_attributes, _file_flag_sequential_scan_bit));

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

	task_id = async_task_add(priority, (s_async_task *)&task, category, async_create_file_callback, "async_create_file", done);
	return task_id;
}

e_async_completion async_copy_file_callback(s_async_task *in_task)
{
	c_async_profile_scope scope("async_create_file_callback");
	match_unreachable(THIS_FILE, 447);

	bool failed = false;
	bool done = false;
	s_copy_file_task *task = (s_copy_file_task *)in_task;
	LARGE_INTEGER transfer_size;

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
			GetFileSizeEx(task->source_file.handle, &transfer_size);
			task->source_file_size = transfer_size.LowPart;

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
			transfer_size.LowPart = k_copy_file_buffer_size;
			failed = !WriteFile(task->dest_file.handle, task->copy_buffer, task->bytes_read, &transfer_size.LowPart, NULL);
			async_record_write(task->bytes_read);
			task->bytes_written += transfer_size.LowPart;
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
		match_vwarn(THIS_FILE, 526, false, "async copy state not handled");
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

		task_id = async_task_add(_async_priority_blocking_generic, (s_async_task *)&task, category, async_copy_file_callback, "async_copy_file_blocking", &done);
		async_yield_until_done(&done, false);
	}

finished:
	return success;
}

struct csstrtok_wide_data
{
	wchar_t *next_string;
};

wchar_t *csstrnzcpy(wchar_t *, wchar_t const *, size_t);
wchar_t *csstrtok(wchar_t *, wchar_t const *, bool, csstrtok_wide_data *);
wchar_t *ustrnzcpy(wchar_t *, wchar_t const *, long);
wchar_t *ustrnzcat(wchar_t *, wchar_t const *, long);

extern "C" __declspec(dllimport) void *__stdcall CreateFileW(wchar_t const *, unsigned long, unsigned long, void *, unsigned long, unsigned long, void *);
extern "C" __declspec(dllimport) BOOL __stdcall CreateDirectoryW(wchar_t const *, void *);

e_async_completion async_create_file_callback(s_async_task *in_task)
{
	c_async_profile_scope scope("async_create_file_callback");
	s_create_file_task *task = (s_create_file_task *)in_task;
	*task->file = CreateFileW(task->file_name, task->access_mode, task->sharing_mode, NULL, task->creation_disposition, task->flags_and_attributes, NULL);

	if ((!*task->file || *task->file == INVALID_HANDLE_VALUE) && task->create_directories)
	{
		csstrtok_wide_data data;
		wchar_t buffer[256];
		wchar_t const *next_directory;
		wchar_t directory_path[256];
		directory_path[0] = 0;
		csstrnzcpy(buffer, task->file_name, NUMBEROF(buffer));
		next_directory = csstrtok(buffer, L"\\", true, &data);
		ustrnzcpy(directory_path, L"", NUMBEROF(directory_path));

		while (next_directory)
		{
			ustrnzcat(directory_path, next_directory, NUMBEROF(directory_path));
			directory_path[NUMBEROF(directory_path) - 1] = 0;
			next_directory = csstrtok(NULL, L"\\", true, &data);
			if (next_directory)
			{
				CreateDirectoryW(directory_path, NULL);
			}
			ustrnzcat(directory_path, L"\\", NUMBEROF(directory_path));
			directory_path[NUMBEROF(directory_path) - 1] = 0;
		}

		*task->file = CreateFileW(task->file_name, task->access_mode, task->sharing_mode, NULL, task->creation_disposition, task->flags_and_attributes, NULL);
	}

	if (!*task->file || *task->file == INVALID_HANDLE_VALUE)
	{
		report_io_error(false);
	}
	if (!*task->file || *task->file == INVALID_HANDLE_VALUE)
	{
		error(_error_category_generic, _error_log, "async:create_file: failed in CreateFile for %S", task->file_name);
	}

	return _async_completion_done;
}

c_async_buffer_set::c_async_buffer_set(long buffer_count) : m_buffer_count(buffer_count)
{
	match_vassert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\async_helpers.h", 69, buffer_count < k_maximum_buffer_count, "buffer_count < m_buffers.get_count()");
	initialize_buffers();
	m_storage_initialized = false;
}

// The array bound check is inlined into get_buffer and the loops that index m_buffers directly.
template<>
__forceinline s_async_buffer &c_static_array<s_async_buffer, 3>::operator[](long index)
{
	match_assert(STATIC_ARRAYS_H, 32, valid(index));
	return m_data[index];
}

__declspec(noinline) s_async_buffer *c_async_buffer_set::get_buffer(long index)
{
	return &m_buffers[index];
}

void c_async_buffer_set::initialize_buffer(long index)
{
	s_async_buffer *buffer = get_buffer(index);
	buffer->bytes_transferred = 0;
	buffer->expected_bytes = 0;
	buffer->read_offset = 0;
	buffer->data_size = 0;
	buffer->async_ready = true;
}

void c_async_buffer_set::initialize_buffers()
{
	m_access = k_async_buffer_access_none;
	m_state = k_async_buffer_state_none;
	m_fatal_error = false;
	m_flush_pending = false;
	m_at_end_of_file = false;
	m_async_file_position = 0;
	m_file_position = 0;
	m_file_size = 0;
	m_buffer_index = 0;
	m_async_file_handle.handle = INVALID_HANDLE_VALUE;
	for (long i = 0; i < get_buffer_count(); i++)
	{
		initialize_buffer(i);
	}
}

void c_async_buffer_set::initialize()
{
	initialize_buffers();
}

bool c_async_buffer_set::at_end_of_file() const
{
	return m_at_end_of_file;
}

bool c_async_buffer_set::ready_to_read() const
{
	return file_handle_is_valid(m_async_file_handle) && (m_access == _async_buffer_access_read || m_access == _async_buffer_access_read_write);
}

bool c_async_buffer_set::ready_to_write() const
{
	return file_handle_is_valid(m_async_file_handle) && (m_access == _async_buffer_access_write || m_access == _async_buffer_access_read_write);
}

bool c_async_buffer_set::io_pending()
{
	bool pending = false;
	for (long i = 0; i < get_buffer_count(); i++)
	{
		if (!m_buffers[i].async_ready)
		{
			pending = true;
			break;
		}
	}
	return pending;
}

bool c_async_buffer_set::has_pending_writes()
{
	return async_usable() && is_open() && get_buffer(m_buffer_index)->data_size > 0;
}

long c_async_buffer_set::get_file_position() const
{
	if (async_usable() && is_open())
	{
		return m_file_position;
	}
	return NONE;
}

bool c_async_buffer_set::close_file()
{
	bool success = false;
	if (async_usable())
	{
		if (file_handle_is_valid(m_async_file_handle))
		{
			match_assert(THIS_FILE, 2485, m_storage_initialized);
			complete_pending_async_buffer_activity();
			bool volatile done = false;
			if (async_close_file(m_async_file_handle, _async_category_none, _async_priority_blocking_generic, &done) == NONE)
			{
				error(_error_category_generic, _error_silent, "async:double_buffer: failed to close file");
			}
			else
			{
				async_yield_until_done(&done, false);
				success = true;
			}
		}
		else if (m_access != k_async_buffer_access_none)
		{
			error(_error_category_generic, _error_silent, "async:double_buffer: c_async_buffer_set::close_file() - m_async_file_handle is not a valid file handle");
		}
	}
	initialize_buffers();
	return success;
}

void c_async_buffer_set::async_read(long index)
{
	s_async_buffer *buffer = get_buffer(index);
	match_assert(THIS_FILE, 3088, ready_to_read());
	match_assert(THIS_FILE, 3089, buffer->async_ready);

	buffer->expected_bytes = MIN(buffer->buffer_size, m_file_size - m_async_file_position);
	long task_id = async_read_position(m_async_file_handle, buffer->data, buffer->expected_bytes, m_async_file_position,
		_async_category_none, _async_priority_important_non_blocking, &buffer->bytes_transferred, &buffer->async_ready);
	if (task_id == NONE)
	{
		error(_error_category_generic, _error_silent, "async:double_buffer: failed to get a task index for an async read");
		close_file();
	}
	else
	{
		m_async_file_position += buffer->expected_bytes;
	}
}

void c_async_buffer_set::async_write(long index)
{
	s_async_buffer *buffer = get_buffer(index);
	match_assert(THIS_FILE, 3052, ready_to_write());
	match_assert(THIS_FILE, 3053, buffer->async_ready);
	match_assert(THIS_FILE, 3054, buffer->data_size > 0);

	buffer->expected_bytes = buffer->data_size;
	long task_id = async_write_position(m_async_file_handle, buffer->data, buffer->data_size, m_async_file_position,
		_async_category_none, _async_priority_important_non_blocking, &buffer->bytes_transferred, &buffer->async_ready);
	if (task_id == NONE)
	{
		error(_error_category_generic, _error_silent, "async:double_buffer: failed to get a task index for an async write");
		close_file();
	}
	else
	{
		m_async_file_position += buffer->expected_bytes;
		m_file_size = MAX(m_file_size, m_async_file_position);
	}
}

bool c_async_buffer_set::flush()
{
	if (async_usable() && ready_to_write())
	{
		if (get_buffer(m_buffer_index)->data_size > 0)
		{
			async_write(m_buffer_index);
			m_buffer_index = (m_buffer_index + 1) % get_buffer_count();
			m_flush_pending = true;
		}
		return true;
	}
	return false;
}

void c_async_buffer_set::block_until_flushed()
{
	if (async_usable() && is_open())
	{
		complete_pending_async_buffer_activity();
		flush();
		complete_pending_async_buffer_activity();
	}
}

long c_async_buffer_set::copy_to_buffer(void const *source, long bytes_to_write)
{
	s_async_buffer *buffer = get_buffer(m_buffer_index);
	long count = MIN(bytes_to_write, buffer->buffer_size - buffer->data_size);
	match_assert(THIS_FILE, 2660, buffer->async_ready);
	if (count > 0)
	{
		csmemcpy(buffer->data + buffer->data_size, source, count);
		buffer->data_size += count;
	}
	else
	{
		swap_buffers();
	}
	return count;
}

long c_async_buffer_set::copy_from_buffer(void *destination, long bytes_to_read)
{
	s_async_buffer *buffer = get_buffer(m_buffer_index);
	long bytes_available_to_read = buffer->bytes_transferred - buffer->read_offset;
	long count = MIN(bytes_to_read, bytes_available_to_read);
	match_assert(THIS_FILE, 2687, bytes_available_to_read >= 0);
	match_assert(THIS_FILE, 2688, buffer->async_ready);
	if (count > 0)
	{
		csmemcpy(destination, buffer->data + buffer->read_offset, count);
		buffer->read_offset += count;
	}
	else if (buffer->bytes_transferred != buffer->buffer_size)
	{
		m_at_end_of_file = true;
	}
	else
	{
		swap_buffers();
	}
	return count;
}

void c_async_buffer_set::swap_buffers()
{
	if (m_state == _async_buffer_state_write)
	{
		async_write(m_buffer_index);
		m_buffer_index = (m_buffer_index + 1) % get_buffer_count();
		s_async_buffer *buffer = get_buffer(m_buffer_index);
		async_yield_until_done(&buffer->async_ready, false);
		if (buffer->expected_bytes != buffer->bytes_transferred)
		{
			error(_error_category_generic, _error_log, "async:double_buffer: fatal error encountered during swap_buffers() write (expected byte count %ld != %ld)", buffer->expected_bytes, buffer->bytes_transferred);
			m_fatal_error = true;
		}
		else
		{
			initialize_buffer(m_buffer_index);
		}
	}
	else if (m_state == _async_buffer_state_read)
	{
		initialize_buffer(m_buffer_index);
		async_read(m_buffer_index);
		m_buffer_index = (m_buffer_index + 1) % get_buffer_count();
		async_yield_until_done(&get_buffer(m_buffer_index)->async_ready, false);
	}
	else
	{
		match_unreachable(THIS_FILE, 3162);
	}
}

void c_async_buffer_set::prime_buffers()
{
	if (async_usable() && ready_to_read())
	{
		match_assert(THIS_FILE, 2846, m_buffer_index == 0);
		complete_pending_async_buffer_activity();
		for (long i = 0; i < get_buffer_count(); i++)
		{
			async_read(i);
		}
		async_yield_until_done(&m_buffers[0].async_ready, false);
	}
}

bool c_async_buffer_set::set_file_position(long file_position)
{
	bool success = false;
	match_assert(THIS_FILE, 2868, file_position >= 0);
	if (async_usable() && is_open())
	{
		complete_pending_async_buffer_activity();
		for (long i = 0; i < get_buffer_count(); i++)
		{
			initialize_buffer(i);
		}
		if (is_open() && file_position <= m_file_size)
		{
			m_async_file_position = file_position;
			m_file_position = file_position;
			m_buffer_index = 0;
			m_at_end_of_file = false;
			if (m_state == _async_buffer_state_read)
			{
				prime_buffers();
			}
			success = true;
		}
	}
	return success;
}

bool c_async_buffer_set::set_state(e_async_buffer_state new_state)
{
	if (async_usable() && is_open())
	{
		return internal_set_state(new_state);
	}
	return false;
}

bool c_async_buffer_set::internal_set_state(e_async_buffer_state new_state)
{
	match_assert(THIS_FILE, 2786, new_state != k_async_buffer_state_none);
	bool success = false;
	if (async_usable())
	{
		switch (m_access)
		{
		case _async_buffer_access_read:
			if (new_state != _async_buffer_state_read)
			{
				error(_error_category_generic, _error_silent, "async:double_buffer: can't change state while reading");
			}
			else
			{
				success = true;
			}
			break;
		case _async_buffer_access_write:
			if (new_state != _async_buffer_state_write)
			{
				error(_error_category_generic, _error_silent, "async:double_buffer: can't change state while writing");
			}
			else
			{
				success = true;
			}
			break;
		case _async_buffer_access_read_write:
			if (m_state != new_state)
			{
				complete_pending_async_buffer_activity();
				m_async_file_position = m_file_position;
				m_buffer_index = 0;
				if (new_state == _async_buffer_state_read)
				{
					prime_buffers();
				}
				m_state = new_state;
			}
			success = true;
			break;
		default:
			match_unreachable(THIS_FILE, 2833);
			break;
		}
	}
	return success;
}

void c_async_buffer_set::use_storage(void **storage, long buffer_count, long buffer_size)
{
	match_assert(THIS_FILE, 2278, buffer_count == get_buffer_count());
	match_assert(THIS_FILE, 2279, buffer_size > 0);
	match_assert(THIS_FILE, 2280, !m_storage_initialized);

	for (long i = 0; i < get_buffer_count(); i++)
	{
		s_async_buffer *buffer = &m_buffers[i];
		buffer->data = (byte *)storage[i];
		buffer->buffer_size = buffer_size;
		buffer->externally_allocated = true;
	}
	m_storage_initialized = true;
}

void c_async_buffer_set::complete_pending_async_buffer_activity()
{
	if (m_state == _async_buffer_state_write)
	{
		match_assert(THIS_FILE, 2718, ready_to_write());
		for (long i = 0; i < get_buffer_count(); i++)
		{
			s_async_buffer *buffer = &m_buffers[i];
			if (buffer->async_ready && buffer->data_size > 0 && buffer->expected_bytes == 0)
			{
				async_write(i);
			}
			if (!buffer->async_ready)
			{
				async_yield_until_done(&buffer->async_ready, false);
				if (buffer->expected_bytes != buffer->bytes_transferred)
				{
					error(_error_category_generic, _error_log, "async:double_buffer: fatal error encountered during complete_pending_async_buffer_activity() write (expected byte count %ld != %ld)", buffer->expected_bytes, buffer->bytes_transferred);
					m_fatal_error = true;
				}
				else
				{
					initialize_buffer(i);
				}
			}
		}
	}
	else if (m_state == _async_buffer_state_read)
	{
		match_assert(THIS_FILE, 2756, ready_to_read());
		for (long i = 0; i < get_buffer_count(); i++)
		{
			async_yield_until_done(&m_buffers[i].async_ready, false);
		}
	}
	else if (m_state == k_async_buffer_state_none)
	{
		if (m_access != _async_buffer_access_read_write)
		{
			match_unreachable(THIS_FILE, 2770);
		}
	}
	else
	{
		match_unreachable(THIS_FILE, 2775);
	}
}

void c_async_buffer_set::read(void *destination, long bytes_to_read, long *bytes_read)
{
	long required_bytes = bytes_to_read;
	match_assert(THIS_FILE, 2596, destination);
	match_assert(THIS_FILE, 2597, bytes_to_read > 0);
	match_assert(THIS_FILE, 2598, bytes_read);

	*bytes_read = 0;
	if (async_usable() && ready_to_read() && internal_set_state(_async_buffer_state_read))
	{
		match_assert(THIS_FILE, 2606, m_storage_initialized);
		while (bytes_to_read > 0)
		{
			long count = copy_from_buffer(destination, bytes_to_read);
			*bytes_read += count;
			bytes_to_read -= count;
			destination = (byte *)destination + count;
			if (m_fatal_error)
			{
				error(_error_category_generic, _error_log, "async:double_buffer: fatal error encountered reading data, closing");
				close_file();
				break;
			}
			if (count == 0 && m_at_end_of_file)
			{
				break;
			}
		}
		m_file_position += *bytes_read;
	}
	if (*bytes_read != required_bytes)
	{
		if (m_at_end_of_file)
		{
			error(_error_category_generic, _error_silent, "async:double_buffer: end of file reached before being able to read all %d required bytes (%d bytes read)", required_bytes, *bytes_read);
		}
		else
		{
			error(_error_category_generic, _error_silent, "async:double_buffer: Could not read all %d required bytes (%d bytes read)", required_bytes, *bytes_read);
		}
	}
}

extern "C" __declspec(dllimport) int __stdcall MultiByteToWideChar(unsigned int, unsigned long, char const *, int, wchar_t *, int);

void async_create_file_from_reference_blocking(s_file_reference *file_reference, unsigned long desired_access, e_file_open_disposition creation_disposition, unsigned long flags_and_attributes, e_async_category category, s_file_handle volatile *file)
{
	long task_id;
	char file_path[256];
	bool volatile done;
	wchar_t file_path_wide[260];

	file_reference_get_path(file_reference, file_path);
	if (!MultiByteToWideChar(65001, 0, file_path, -1, file_path_wide, NUMBEROF(file_path_wide)))
	{
		match_assert(THIS_FILE, 292, false);
	}

	task_id = async_create_file(file_path_wide, desired_access, creation_disposition, flags_and_attributes, category, _async_priority_blocking_generic, file, &done);
	async_yield_until_done(&done, false);
}

void c_async_buffer_set::release_storage(c_allocation_base *allocator)
{
	if (m_storage_initialized)
	{
		close_file();
		for (long i = 0; i < get_buffer_count(); i++)
		{
			s_async_buffer *buffer = &m_buffers[i];
			match_assert(THIS_FILE, 2307, buffer->data);
			if (!buffer->externally_allocated)
			{
				match_assert(THIS_FILE, 2311, allocator);
				allocator->deallocate(buffer->data, THIS_FILE, 2314);
			}
			buffer->buffer_size = 0;
			buffer->externally_allocated = false;
		}
		m_storage_initialized = false;
	}
}

// Original engine scope is confirmed by the async_helpers.cpp assertion at line 1114.
struct s_async_nb_read_position_task
{
	void *file;
	void *buffer;
	long volatile *bytes_read;
	unsigned long size;
	unsigned long offset;
	unsigned long total_bytes_read;
	long request_index;
	bool started;
};

e_async_completion s3d_async_not_buffered_read_position_callback(s_async_task *in_task);

long async_nb_read_position(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done)
{
	match_assert(THIS_FILE, 1114, file_handle_is_valid(file));

	s_async_nb_read_position_task task;
	csmemset(&task, 0, sizeof(task));
	task.file = file.handle;
	task.buffer = buffer;
	task.bytes_read = bytes_read;
	task.size = size;
	task.offset = offset;

	return async_task_add(priority, (s_async_task *)&task, category, s3d_async_not_buffered_read_position_callback, "async_nb_read_position", done);
}

#define ERROR_IO_INCOMPLETE 996

unsigned long const k_async_read_history_count = 128;
unsigned long const k_async_read_history_buffer_size = 2 * 1024 * 1024;

struct s_async_read_history_entry
{
	s_async_task task;
	unsigned long time;
	void const *buffer;
	unsigned long size;
	byte *data;
};

byte g_async_read_data[k_async_read_history_buffer_size];
long g_async_read_data_offset;
long g_async_read_entry_index;
s_async_read_history_entry g_async_read_entries[k_async_read_history_count];

/* the copies in this part of the buffer are about to be overwritten */
static void async_read_history_invalidate(byte const *data, unsigned long size)
{
	if (size > 0)
	{
		byte const *last = data + (size - 1);

		for (long entry_index = 0; entry_index < NUMBEROF(g_async_read_entries); entry_index++)
		{
			s_async_read_history_entry *entry = &g_async_read_entries[entry_index];

			if (entry->data && data <= entry->data + (entry->size - 1) && last >= entry->data)
			{
				entry->data = NULL;
			}
		}
	}
}

static void async_read_history_add(s_async_task const *task, void const *buffer, unsigned long size)
{
	s_async_read_history_entry *entry = &g_async_read_entries[g_async_read_entry_index];

	g_async_read_entry_index = (g_async_read_entry_index + 1) % k_async_read_history_count;

	entry->task = *task;
	entry->time = system_milliseconds();
	entry->buffer = buffer;
	entry->size = size;
	entry->data = NULL;

	if (size <= k_async_read_history_buffer_size)
	{
		if (g_async_read_data_offset + size > k_async_read_history_buffer_size)
		{
			g_async_read_data_offset = 0;
		}

		byte *data = &g_async_read_data[g_async_read_data_offset];

		async_read_history_invalidate(data, size);
		g_async_read_data_offset += size;
		entry->data = data;
		csmemcpy(data, buffer, size);
	}
}

e_async_completion async_read_position_callback(s_async_task *in_task)
{
	s_read_position_task *read_task = (s_read_position_task *)in_task;
	bool pending = read_task->overlapped.hEvent != NULL;
	unsigned long bytes_read = 0;
	unsigned long read_size = MIN(read_task->size - read_task->total_bytes_read, k_maximum_async_read_size);

	c_async_profile_scope scope("async_read_position_callback");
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
				CloseHandle(read_task->overlapped.hEvent);
				read_task->overlapped.hEvent = NULL;
			}
		}
		else
		{
			pending = false;
			read_size = read_task->size;
			async_record_read(bytes_read);
			match_assert(THIS_FILE, 668, bytes_read==read_size);

			read_task->total_bytes_read += bytes_read;
			read_task->offset += bytes_read;

			if (read_task->bytes_read != NULL)
			{
				*read_task->bytes_read = read_task->total_bytes_read;
			}

			async_read_history_add(in_task, read_task->buffer, read_task->size);
			CloseHandle(read_task->overlapped.hEvent);
			read_task->overlapped.hEvent = NULL;
		}
	}
	else
	{
		void *destination = (byte *)read_task->buffer + read_task->total_bytes_read;
		bool read_file_success = false;

		if (read_task->overlapped.hEvent = CreateEventW(NULL, FALSE, FALSE, NULL))
		{
			read_size = read_task->size;
			read_file_success = ReadFile(read_task->file, destination, read_size, NULL, &read_task->overlapped) != FALSE;
			if (!read_file_success)
			{
				unsigned long error_code = GetLastError();

				if (error_code == ERROR_IO_PENDING)
				{
					pending = true;
				}
				else
				{
					report_io_error(false);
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
			report_io_error(false);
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

			async_read_history_add(in_task, destination, read_size);
		}
	}

	return !pending && (read_task->size == read_task->total_bytes_read || bytes_read < read_size) ? _async_completion_done : _async_completion_retry;
}

/* Name inferred from the corresponding Vista loop. */
bool async_read_position_blocking(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done)
{
	s_read_position_task task;
	e_async_completion completion = _async_completion_retry;

	match_assert(THIS_FILE, 1223, priority>=k_async_priorities_first_blocking && priority<=k_async_priorities_last_blocking);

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

struct s_async_compressed_read_task
{
	void *file;
	s_cache_file_compression_info const *compression_info;
	void *buffer;
	unsigned long size;
	unsigned long offset;
	long volatile *bytes_read;
	void *compressed_buffer;
	void *decompressed_buffer;
	unsigned long total_bytes_read;
	OVERLAPPED overlapped;
};
static_assert(sizeof(s_async_compressed_read_task) == sizeof(s_async_task), "compressed read task size");

extern void *blam_zlib_malloc(void *context, unsigned int count, unsigned int size);
extern void blam_zlib_free(void *context, void *pointer);

static void async_compressed_read_start(s_async_compressed_read_task *task)
{
	s_cache_file_compression_block const *block = task->compression_info->get_block(task->offset + task->total_bytes_read);
	long compressed_size = block->size < 0 ? -block->size : block->size;
	long compressed_offset = block->offset;
	match_assert(THIS_FILE, 1293, compressed_size > 0 && task->compression_info->m_block_size > 0);

	task->overlapped.Offset = compressed_offset;
	if (task->overlapped.hEvent = CreateEventW(NULL, FALSE, FALSE, NULL))
	{
		if (!task->compressed_buffer)
		{
			task->compressed_buffer = blam_zlib_malloc(NULL, task->compression_info->m_block_size, 1);
		}
		if (!task->decompressed_buffer)
		{
			task->decompressed_buffer = blam_zlib_malloc(NULL, task->compression_info->m_block_size, 1);
		}

		if (!ReadFile(task->file, task->compressed_buffer, compressed_size, NULL, &task->overlapped) && GetLastError() != ERROR_IO_PENDING)
		{
			report_io_error(false);
			CloseHandle(task->overlapped.hEvent);
			task->overlapped.hEvent = NULL;
		}
	}
	else
	{
		report_io_error(false);
	}
}

static void async_compressed_read_finish(s_async_compressed_read_task *task, unsigned long bytes_read)
{
	async_record_read(bytes_read);
	async_read_history_add((s_async_task *)task, task->compressed_buffer, bytes_read);

	void *source;
	long decompressed_size;
	s_cache_file_compression_block const *block = task->compression_info->get_block(task->offset + task->total_bytes_read);
	if (block->size > 0)
	{
		source = task->decompressed_buffer;
		decompressed_size = cache_file_decompress_block(task->compressed_buffer, bytes_read, source, task->compression_info->m_block_size);
	}
	else
	{
		match_assert(THIS_FILE, 1358, bytes_read <= task->compression_info->m_block_size);
		source = task->compressed_buffer;
		decompressed_size = bytes_read;
	}

	long out_buffer_bytes_free = task->size - task->total_bytes_read;
	long within_block_offset = task->compression_info->get_block_offset(task->offset + task->total_bytes_read);
	long within_block_size = MIN(out_buffer_bytes_free, decompressed_size - within_block_offset);
	match_assert(THIS_FILE, 1370, within_block_size <= out_buffer_bytes_free);
	csmemcpy((byte *)task->buffer + task->total_bytes_read, (byte *)source + within_block_offset, within_block_size);

	task->total_bytes_read += within_block_size;
	if (task->bytes_read)
	{
		*task->bytes_read = task->total_bytes_read;
	}

	CloseHandle(task->overlapped.hEvent);
	task->overlapped.hEvent = NULL;
	if (task->total_bytes_read < task->size)
	{
		async_compressed_read_start(task);
	}
}

e_async_completion async_compressed_read_position_callback(s_async_task *in_task)
{
	c_async_profile_scope scope("async_compressed_read_position_callback");
	s_async_compressed_read_task *task = (s_async_compressed_read_task *)in_task;
	if (task->overlapped.hEvent)
	{
		unsigned long bytes_read = 0;
		if (!GetOverlappedResult(task->file, &task->overlapped, &bytes_read, FALSE))
		{
			unsigned long error_code = GetLastError();
			if (error_code != ERROR_IO_INCOMPLETE && error_code != ERROR_IO_PENDING)
			{
				CloseHandle(task->overlapped.hEvent);
				task->overlapped.hEvent = NULL;
			}
		}
		else
		{
			async_compressed_read_finish(task, bytes_read);
		}
	}
	else
	{
		async_compressed_read_start(task);
	}

	bool pending = task->overlapped.hEvent != NULL;
	if (!pending)
	{
		if (task->compressed_buffer)
		{
			blam_zlib_free(NULL, task->compressed_buffer);
			task->compressed_buffer = NULL;
		}
		if (task->decompressed_buffer)
		{
			blam_zlib_free(NULL, task->decompressed_buffer);
			task->decompressed_buffer = NULL;
		}
	}

	return pending ? _async_completion_retry : _async_completion_done;
}

long async_comp_read_position(s_file_handle file, s_cache_file_compression_info const *compression_info, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done)
{
	s_async_compressed_read_task task;
	csmemset(&task, 0, sizeof(task));
	task.file = file.handle;
	task.compression_info = compression_info;
	task.buffer = buffer;
	task.size = size;
	task.offset = offset;
	task.bytes_read = bytes_read;
	match_assert(THIS_FILE, 1468, task.compression_info && task.compression_info->m_blocks);

	return async_task_add(priority, (s_async_task *)&task, category, async_compressed_read_position_callback, "async_comp_read_position", done);
}

// The callback's profile name retains the s3d prefix. Its allocation sites,
// asserts and destructor all name original\source\cseries\async_helpers.cpp.
// Names for the two cache buffers and their state flags are inferred.
void *debug_malloc(size_t size, long alignment_bits, char const *file, long line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *file, long line);

long const k_async_read_cache_size = 0xAA000;

struct s_async_read_cache_buffer
{
	byte *data;
	long size;
	long offset;

	bool contains(long position) const
	{
		return offset != NONE && size != NONE && offset <= position && offset + size >= position;
	}
};

void debug_memory_initialize_for_exit();

struct s_async_read_cache
{
	s_async_read_cache_buffer current;
	s_async_read_cache_buffer next;
	OVERLAPPED overlapped;
	bool initialized;
	bool busy;
	bool pending;
	bool next_ready;
	bool current_ready;
	bool at_eof;
	bool retry;

	s_async_read_cache() :
		current{ NULL, NONE, NONE },
		next{ NULL, NONE, NONE }
	{
		debug_memory_initialize_for_exit();
		overlapped.hEvent = INVALID_HANDLE_VALUE;
	}

	~s_async_read_cache()
	{
		if (current.data)
		{
			debug_free(current.data, THIS_FILE, 850);
		}
		current.data = NULL;
		if (next.data)
		{
			debug_free(next.data, THIS_FILE, 852);
		}
		next.data = NULL;
		if (overlapped.hEvent != INVALID_HANDLE_VALUE)
		{
			CloseHandle(overlapped.hEvent);
			overlapped.hEvent = INVALID_HANDLE_VALUE;
		}
	}

	void initialize()
	{
		if (!initialized)
		{
			current.data = (byte *)debug_malloc(k_async_read_cache_size, 12, THIS_FILE, 844, NULL, NULL, NULL);
			next.data = (byte *)debug_malloc(k_async_read_cache_size, 12, THIS_FILE, 845, NULL, NULL, NULL);
			initialized = true;
		}
	}

	void swap()
	{
		byte *data = current.data;
		current.offset = next.offset;
		current.size = next.size;
		current.data = next.data;
		next.offset = NONE;
		next.size = NONE;
		next.data = data;
		next_ready = false;
	}

	bool start_read(void *file, long offset);
	void update_read(void *file);
	bool seek(void *file, long offset);
};

s_async_read_cache g_static_read_cache;
long g_async_nb_read_request_index;

__declspec(noinline) bool s_async_read_cache::start_read(void *file, long offset)
{
	if (!pending && !next_ready)
	{
		next.offset = offset;
		next.size = k_async_read_cache_size;
		if (overlapped.hEvent != INVALID_HANDLE_VALUE)
		{
			CloseHandle(overlapped.hEvent);
			overlapped.hEvent = INVALID_HANDLE_VALUE;
		}
		overlapped.Offset = offset;
		overlapped.hEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
		if (overlapped.hEvent != INVALID_HANDLE_VALUE)
		{
			if (!ReadFile(file, next.data, k_async_read_cache_size, NULL, &overlapped))
			{
				unsigned long error_code = GetLastError();
				if (error_code != ERROR_IO_PENDING)
				{
					if (error_code == ERROR_HANDLE_EOF)
					{
						at_eof = true;
						CloseHandle(overlapped.hEvent);
						overlapped.hEvent = INVALID_HANDLE_VALUE;
						pending = false;
						return true;
					}
					report_io_error(false);
					CloseHandle(overlapped.hEvent);
					overlapped.hEvent = INVALID_HANDLE_VALUE;
					return false;
				}
			}
			pending = true;
			return true;
		}
		else
		{
			report_io_error(false);
		}
	}

	return false;
}

__declspec(noinline) void s_async_read_cache::update_read(void *file)
{
	if (at_eof)
	{
		at_eof = false;
		return;
	}
	if (!next_ready)
	{
		unsigned long bytes_read;
		if (!GetOverlappedResult(file, &overlapped, &bytes_read, FALSE))
		{
			unsigned long error_code = GetLastError();
			if (error_code == ERROR_IO_INCOMPLETE || error_code == ERROR_IO_PENDING)
			{
				pending = true;
				return;
			}
		}
		else
		{
			next.size = bytes_read;
			if (bytes_read < k_async_read_cache_size)
			{
				at_eof = true;
			}
			pending = false;
			next_ready = true;
		}
		CloseHandle(overlapped.hEvent);
		overlapped.hEvent = INVALID_HANDLE_VALUE;
	}
}

bool s_async_read_cache::seek(void *file, long offset)
{
	if (current.contains(offset))
	{
		return true;
	}
	if (next.contains(offset) && next_ready)
	{
		swap();
		return true;
	}
	if (!pending || !next.contains(offset))
	{
		if (pending)
		{
			unsigned long bytes_read;
			if (GetOverlappedResult(file, &overlapped, &bytes_read, FALSE))
			{
				CloseHandle(overlapped.hEvent);
				overlapped.hEvent = INVALID_HANDLE_VALUE;
				pending = false;
			}
			else
			{
				match_assert(THIS_FILE, 891, GetLastError() == ERROR_IO_PENDING || GetLastError() == ERROR_IO_INCOMPLETE);
				retry = true;
				return false;
			}
		}
		next_ready = false;
		if (!start_read(file, offset))
		{
			match_assert(THIS_FILE, 901, false);
		}
	}
	current_ready = false;
	return false;
}

e_async_completion s3d_async_not_buffered_read_position_copy(s_async_nb_read_position_task *read_task);

e_async_completion s3d_async_not_buffered_read_position_callback(s_async_task *in_task)
{
	c_async_profile_scope scope("s3d_async_not_buffered_read_position_callback");
	s_async_nb_read_position_task *read_task = (s_async_nb_read_position_task *)in_task;
	g_static_read_cache.initialize();
	if (!read_task->started)
	{
		if (g_static_read_cache.busy)
		{
			return _async_completion_retry;
		}
		read_task->request_index = g_async_nb_read_request_index++;
		read_task->started = true;
		g_static_read_cache.busy = true;
		if (!g_static_read_cache.seek(read_task->file, read_task->offset & ~(k_physical_memory_page_size - 1)))
		{
			if (g_static_read_cache.retry)
			{
				read_task->started = false;
				g_static_read_cache.busy = false;
				g_static_read_cache.retry = false;
			}
			return _async_completion_retry;
		}
	}

	if (!g_static_read_cache.current_ready)
	{
		g_static_read_cache.update_read(read_task->file);
		if (g_static_read_cache.next_ready == true)
		{
			g_static_read_cache.swap();
			g_static_read_cache.current_ready = true;
		}
		return _async_completion_retry;
	}

	return s3d_async_not_buffered_read_position_copy(read_task);
}

e_async_completion async_write_position_callback(s_async_task *in_task)
{
	c_async_profile_scope scope("async_write_position_callback");
	e_async_completion result = _async_completion_retry;
	unsigned long bytes_written = NONE;
	s_write_position_task *write_task = (s_write_position_task *)in_task;
	unsigned long set_file_pointer_result;

	set_file_pointer_result = set_file_position(write_task->file, write_task->offset);

	report_io_error(set_file_pointer_result != INVALID_SET_FILE_POINTER);

	match_assert(THIS_FILE, 1555, write_task->size >= write_task->total_bytes_written);

	if (set_file_pointer_result == INVALID_SET_FILE_POINTER)
	{
		result = _async_completion_done;
	}
	else
	{
		unsigned long write_size = MIN(write_task->size - write_task->total_bytes_written, k_maximum_async_write_size);
		void *source = (byte *)write_task->buffer + write_task->total_bytes_written;

		bool write_file_success = write_file_overlapped_blocking(write_task->file, source, write_size, &bytes_written, write_task->offset) != FALSE;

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

	if (result == _async_completion_done)
	{
		bool flush = write_task->flags.test(_write_position_flush_bit);
		if (flush)
		{
			FlushFileBuffers(write_task->file);
		}
	}

	return result;
}

bool c_async_buffer_set::open_file(char const *file_path, e_async_buffer_access access, e_async_buffer_disposition disposition)
{
	match_assert(THIS_FILE, 2337, m_storage_initialized);
	bool result = false;
	if (async_usable())
	{
		unsigned long desired_access = NONE;
		e_file_open_disposition creation_disposition = k_open_disposition_none;
		bool volatile done = false;
		match_assert(THIS_FILE, 2347, file_path);
		match_assert(THIS_FILE, 2348, !file_handle_is_valid(m_async_file_handle));

		switch (disposition)
		{
		case _async_buffer_create:
			creation_disposition = _open_disposition_open_create_always;
			break;
		case _async_buffer_open_existing:
			creation_disposition = _open_disposition_open_existing;
			break;
		default:
			match_unreachable(THIS_FILE, 2359);
			break;
		}

		switch (access)
		{
		case _async_buffer_access_write:
			desired_access = FLAG(_permission_write_bit);
			break;
		case _async_buffer_access_read:
			desired_access = FLAG(_permission_read_bit);
			break;
		case _async_buffer_access_read_write:
			desired_access = FLAG(_permission_read_bit) | FLAG(_permission_write_bit);
			break;
		default:
			match_unreachable(THIS_FILE, 2375);
			break;
		}

		wchar_t file_path_wide[260];
		if (!MultiByteToWideChar(65001, 0, file_path, -1, file_path_wide, NUMBEROF(file_path_wide)))
		{
			match_assert(THIS_FILE, 2382, false);
		}

		long task_id = async_create_file(file_path_wide, desired_access, creation_disposition, 0, _async_category_none, _async_priority_blocking_generic, &m_async_file_handle, &done);
		if (task_id == NONE)
		{
			error(_error_category_generic, _error_silent, "async:double_buffer: failed to open %s (invalid task id)", file_path);
			m_async_file_handle.handle = INVALID_HANDLE_VALUE;
		}
		else
		{
			async_yield_until_done(&done, false);
			if (!file_handle_is_valid(m_async_file_handle))
			{
				error(_error_category_generic, _error_silent, "async:double_buffer: file %s create/open failed", file_path);
			}
			else
			{
				bool success = false;
				m_access = access;
				if (disposition == _async_buffer_open_existing)
				{
					unsigned long volatile file_size = 0;
					bool volatile size_done = false;
					if (async_get_file_size(m_async_file_handle, &file_size, _async_category_none, _async_priority_blocking_generic, &size_done) == NONE)
					{
						error(_error_category_generic, _error_silent, "async:double_buffer: failed to get file size for %s", file_path);
					}
					else
					{
						async_yield_until_done(&size_done, false);
						m_file_size = file_size;
						success = true;
					}
				}
				else
				{
					success = true;
				}

				bool valid_access = true;
				if (access == _async_buffer_access_read)
				{
					m_state = _async_buffer_state_read;
					prime_buffers();
				}
				else if (access == _async_buffer_access_write)
				{
					m_state = _async_buffer_state_write;
				}
				else if (access != _async_buffer_access_read_write)
				{
					match_unreachable(THIS_FILE, 2464);
					valid_access = false;
				}

				result = valid_access && success;
			}
		}
	}

	return result;
}
