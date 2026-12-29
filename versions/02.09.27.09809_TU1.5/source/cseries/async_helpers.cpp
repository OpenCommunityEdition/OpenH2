/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "tag_files/files.h"

#ifdef OPENH2_NATIVE
/* port: the task callbacks use mounted files and the native page map. */
#include "xbox/files.h"
#include "xbox/physical_memory.h"
using namespace xbox;
#else
#include <xtl.h>
#endif

/* ---------- constants */

enum
{
	k_copy_file_buffer_size = 0x10000,
	k_async_read_history_count = 128,
	k_async_read_history_buffer_size = 0x200000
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

#define THIS_FILE "\\halo2\\main\\source\\cseries\\async_helpers.cpp"

/* ---------- types */

/* Every task is filled up to the size of an s_async_task. */
struct s_create_file_task
{
	char const *file_name;
	unsigned long access_mode;
	unsigned long sharing_mode;
	unsigned long creation_disposition;
	unsigned long flags_and_attributes;
	void * volatile *file;
	bool create_directories;
	char unused[15];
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
	long unused[2];
};

struct s_read_position_task
{
	void *file;
	void *buffer;
	unsigned long size;
	unsigned long offset;
	long volatile *bytes_read;
	unsigned long total_bytes_read;
	long unused[4];
};

struct s_async_read_history_entry
{
	s_read_position_task task;
	unsigned long time;
	void const *buffer;
	unsigned long size;
	byte *copy;
};

struct s_async_read_history_globals
{
	byte buffer[k_async_read_history_buffer_size];
	unsigned long buffer_offset;
	unsigned long next_entry;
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
	long unused[3];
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
	long unused;
};

struct s_set_file_size_task
{
	void *file;
	long size;
	bool volatile *success;
	long unused[7];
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
	long unused[3];
};

struct s_close_file_task
{
	void *file;
	long unused[9];
};

struct s_get_file_size_task
{
	void *file;
	unsigned long volatile *file_size;
	long unused[8];
};

struct s_async_flush_file_task
{
	void *file;
	long unused[9];
};

struct s_async_simple_callback_task
{
	e_async_completion (*callback)(s_async_task *, void *, long);
	unsigned char callback_data[35];
	c_enum<long, char, 0, 40> callback_data_size;
};

/* ---------- prototypes */

static unsigned long set_file_position(void *file, unsigned long offset);
static void verify_writeable_memory(void *memory, long size);
static void report_io_error(int success);
static void async_read_history_clear_overlapping_copies(byte *buffer, unsigned long size);
static void async_read_history_record(s_read_position_task const *task, void const *buffer, unsigned long size);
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

static s_async_read_history_entry g_async_read_history[k_async_read_history_count];
static s_async_read_history_globals g_async_read_history_globals;

/* ---------- code */

e_async_completion async_create_file_callback(s_async_task *in_task)
{
	s_create_file_task *task = (s_create_file_task *)in_task;

	*task->file = CreateFileA(task->file_name, task->access_mode, task->sharing_mode, NULL, task->creation_disposition, task->flags_and_attributes, NULL);
	if (*task->file == INVALID_HANDLE_VALUE && task->create_directories)
	{
		c_static_string<256> directory_path;
		char buffer[256];
		csstrtok_data data;
		char const *next_directory;

		csstrnzcpy(buffer, task->file_name, NUMBEROF(buffer));
		next_directory = csstrtok(buffer, "\\", true, &data);
		directory_path.set("");

		while (next_directory)
		{
			directory_path.append(next_directory);
			next_directory = csstrtok(NULL, "\\", true, &data);
			if (next_directory)
			{
				CreateDirectoryA(directory_path.get_string(), NULL);
			}
			directory_path.append("\\");
		}

		*task->file = CreateFileA(task->file_name, task->access_mode, task->sharing_mode, NULL, task->creation_disposition, task->flags_and_attributes, NULL);
	}

	return _async_completion_done;
}

void async_create_file_from_reference_blocking(s_file_reference *file_reference, unsigned long desired_access, e_file_open_disposition creation_disposition, unsigned long flags_and_attributes, e_async_category category, s_file_handle volatile *file)
{
	bool volatile done;
	char file_path[256];
	file_reference_get_path(file_reference, file_path);

	long task_id = async_create_file(file_path, desired_access, creation_disposition, flags_and_attributes, category, _async_priority_blocking_generic, file, &done);
	async_yield_until_done(&done, false);
}

void async_flush_file_blocking(s_file_handle file, e_async_category category)
{
	bool volatile done = false;

	async_flush_file(file, category, _async_priority_blocking_generic, &done);
	async_yield_until_done(&done, false);
}

long async_create_file(char const *file_name, unsigned long desired_access, e_file_open_disposition creation_disposition, unsigned long flags_and_attributes, e_async_category category, e_async_priority priority, s_file_handle volatile *file, bool volatile *done)
{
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
		match_unreachable(THIS_FILE, 320);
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
		match_assert(THIS_FILE, 351, !TEST_BIT(flags_and_attributes, _file_flag_sequential_scan_bit));

		native_flags_and_attributes |= FILE_FLAG_RANDOM_ACCESS;
	}
	else if (TEST_BIT(flags_and_attributes, _file_flag_sequential_scan_bit))
	{
		native_flags_and_attributes |= FILE_FLAG_SEQUENTIAL_SCAN;
	}

	task.file_name = file_name;
	task.access_mode = native_access_mode;
	task.sharing_mode = share_mode;
	task.creation_disposition = native_creation_disposition;
	task.flags_and_attributes = native_flags_and_attributes;
	task.file = &file->handle;
	task.create_directories = create_directories;

	long task_id = async_task_add(priority, (s_async_task *)&task, category, async_create_file_callback, done);
	return task_id;
}

e_async_completion async_copy_file_callback(s_async_task *in_task)
{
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
		match_vwarn(THIS_FILE, 477, false, "async copy state not handled");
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
	}
	else if (!file_handle_is_valid(dest_file))
	{
	}
	else
	{
		s_copy_file_task task;
		char buffer[k_copy_file_buffer_size];

		csmemset(&task, 0, sizeof(task));
		task.source_file = source_file;
		task.dest_file = dest_file;
		task.state = _copy_file_task_state_create_src;
		task.copy_buffer = buffer;
		task.success = &success;

		long task_id = async_task_add(_async_priority_blocking_generic, (s_async_task *)&task, category, async_copy_file_callback, &done);
		async_yield_until_done(&done, false);
	}

	return success;
}

long async_read_position(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done)
{
	verify_writeable_memory(buffer, size);

	s_read_position_task task;
	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.buffer = buffer;
	task.size = size;
	task.offset = offset;
	task.bytes_read = bytes_read;

	long task_id = async_task_add(priority, (s_async_task *)&task, category, async_read_position_callback, done);
	return task_id;
}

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

static void async_read_history_clear_overlapping_copies(byte *buffer, unsigned long size)
{
	if (size > 0)
	{
		unsigned int first = address_from_pointer(buffer);
		unsigned int last = first + size - 1;

		for (unsigned long entry_index = 0; entry_index < k_async_read_history_count; entry_index++)
		{
			s_async_read_history_entry *entry = &g_async_read_history[entry_index];
			unsigned int copy = address_from_pointer(entry->copy);

			if (copy != 0 && first <= copy + entry->size - 1 && last >= copy)
			{
				entry->copy = NULL;
			}
		}
	}
}

static void async_read_history_record(s_read_position_task const *task, void const *buffer, unsigned long size)
{
	s_async_read_history_globals &history = g_async_read_history_globals;
	s_async_read_history_entry *entry = &g_async_read_history[history.next_entry];
	history.next_entry = (history.next_entry + 1) % k_async_read_history_count;

	entry->task = *task;
	entry->time = system_milliseconds();
	entry->buffer = buffer;
	entry->size = size;
	entry->copy = NULL;

	if (size <= sizeof(history.buffer))
	{
		if (history.buffer_offset + size > sizeof(history.buffer))
		{
			history.buffer_offset = 0;
		}

		byte *copy = history.buffer + history.buffer_offset;
		async_read_history_clear_overlapping_copies(copy, size);
		entry->copy = copy;
		history.buffer_offset += size;
		csmemcpy(copy, buffer, size);
	}
}

static e_async_completion async_read_position_callback(s_async_task *in_task)
{
	s_read_position_task *read_task = (s_read_position_task *)in_task;
	unsigned long read_size = MIN(read_task->size - read_task->total_bytes_read, k_maximum_async_read_size);
	unsigned long bytes_read = 0;
	unsigned long set_file_pointer_result = set_file_position(read_task->file, read_task->offset);

	report_io_error(set_file_pointer_result != INVALID_SET_FILE_POINTER);

	if (set_file_pointer_result != INVALID_SET_FILE_POINTER)
	{
		void *buffer = offset_pointer(read_task->buffer, read_task->total_bytes_read);
		BOOL read_file_success = ReadFile(read_task->file, buffer, read_size, &bytes_read, NULL);

		async_record_read(read_size);
		report_io_error(read_file_success);

		read_task->total_bytes_read += bytes_read;
		read_task->offset += bytes_read;

		if (read_task->bytes_read != NULL)
		{
			*read_task->bytes_read = read_task->total_bytes_read;
		}

		async_read_history_record(read_task, buffer, read_size);
	}

	return read_task->size == read_task->total_bytes_read || bytes_read < read_size ? _async_completion_done : _async_completion_retry;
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

long async_write_position_ex(s_file_handle file, void *buffer, long size, unsigned long offset, c_write_position_flags flags, e_async_category category, e_async_priority priority, long volatile *bytes_written, bool volatile *done)
{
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

	long task_id = async_task_add(priority, (s_async_task *)&task, category, async_write_position_callback, done);
	return task_id;
}

static e_async_completion async_write_position_callback(s_async_task *in_task)
{
	e_async_completion result = _async_completion_retry;
	unsigned long bytes_written = NONE;
	s_write_position_task *write_task = (s_write_position_task *)in_task;
	unsigned long set_file_pointer_result = set_file_position(write_task->file, write_task->offset);

	report_io_error(set_file_pointer_result != INVALID_SET_FILE_POINTER);

	match_assert(THIS_FILE, 625, write_task->size >= write_task->total_bytes_written);

	if (set_file_pointer_result == INVALID_SET_FILE_POINTER)
	{
		result = _async_completion_done;
	}
	else
	{
		unsigned long write_size = MIN(write_task->size - write_task->total_bytes_written, k_maximum_async_write_size);
		void *source = offset_pointer(write_task->buffer, write_task->total_bytes_written);
		BOOL write_file_success = WriteFile(write_task->file, source, write_size, &bytes_written, NULL);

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
		FlushFileBuffers(write_task->file);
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

	s_copy_position_task task;
	csmemset(&task, 0, sizeof(task));

	task.src = src.handle;
	task.dst = dst.handle;
	task.buffer = (char *)buffer;
	task.size = size;
	task.src_offset = src_offset;
	task.dst_offset = dst_offset;
	task.bytes_copied = bytes_copied;

	long task_id = async_task_add(priority, (s_async_task *)&task, category, async_copy_position_callback, done);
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
		unsigned long bytes_read = 0;
		unsigned long set_file_pointer_result = set_file_position(copy_task->src, copy_task->src_offset);

		report_io_error(set_file_pointer_result != INVALID_SET_FILE_POINTER);
		if (set_file_pointer_result != INVALID_SET_FILE_POINTER)
		{
			BOOL read_file_success = ReadFile(copy_task->src, copy_task->buffer + copy_task->total_bytes_copied, io_size, &bytes_read, NULL);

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

long async_set_file_size(s_file_handle file, long size, e_async_category category, e_async_priority priority, bool volatile *success, bool volatile *done)
{
	s_set_file_size_task task;

	if (success != NULL)
	{
		*success = false;
	}

	match_assert(THIS_FILE, 787, sizeof(task) == sizeof(s_async_task));

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.size = size;
	task.success = success;

	long task_id = async_task_add(priority, (s_async_task *)&task, category, set_file_size_callback, done);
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

	s_read_entire_file_task task;
	csmemset(&task, 0, sizeof(task));

	task.path = path;
	task.buffer = buffer;
	task.buffer_size = size;
	task.file_size_result = file_size;
	task.success = success;
	task.file = INVALID_HANDLE_VALUE;
	task.file_size = INVALID_FILE_SIZE;

	long task_id = async_task_add(priority, (s_async_task *)&task, category, read_entire_file_callback, done);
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
		unsigned long bytes_read;
		unsigned long bytes_to_read = MIN(task->file_size, task->buffer_size);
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
			match_assert(THIS_FILE, 960, close_handle_success);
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
	s_close_file_task task;

	match_assert(THIS_FILE, 927, sizeof(task) == sizeof(s_async_task));

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;

	long task_id = async_task_add(priority, (s_async_task *)&task, category, close_file_callback, done);
	return task_id;
}

static e_async_completion close_file_callback(s_async_task *in_task)
{
	s_close_file_task *task = (s_close_file_task *)in_task;

	CloseHandle(task->file);

	return _async_completion_done;
}

long async_get_file_size(s_file_handle file, unsigned long volatile *file_size, e_async_category category, e_async_priority priority, bool volatile *done)
{
	s_get_file_size_task task;

	*file_size = 0;

	match_assert(THIS_FILE, 961, sizeof(task) == sizeof(s_async_task));

	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;
	task.file_size = file_size;

	long task_id = async_task_add(priority, (s_async_task *)&task, category, get_file_size_callback, done);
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
	s_async_flush_file_task task;
	csmemset(&task, 0, sizeof(task));

	task.file = file.handle;

	long task_id = async_task_add(priority, (s_async_task *)&task, category, async_flush_file_callback, done);
	return task_id;
}

static e_async_completion async_flush_file_callback(s_async_task *in_task)
{
	s_async_flush_file_task *task = (s_async_flush_file_task *)in_task;

	BOOL result = FlushFileBuffers(task->file);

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
	long task_id;
	s_async_simple_callback_task task;
	csmemset(&task, 0, sizeof(task));

	match_assert(THIS_FILE, 1216, sizeof(task.callback_data)>=data_size);
	if (sizeof(task.callback_data) >= data_size)
	{
		task.callback = callback;
		csmemcpy(task.callback_data, data, data_size);
		task.callback_data_size = data_size;

		task_id = async_task_add(priority, (s_async_task *)&task, _async_category_none, async_simple_callback_task_callback, done);
	}

	return task_id;
}
