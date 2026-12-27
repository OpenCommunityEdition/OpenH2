/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_windows.h"
#include "tag_files/files.h"

#include "cseries/cseries_platform.h"

/* ---------- constants */

enum
{
	k_maximum_async_read_size = 0x20000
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

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\async_helpers.cpp"

/* ---------- types */

/* Every task is filled up to the size of an async_task. */
struct s_create_file_task
{
	char const *file_name;
	unsigned long access_mode;
	unsigned long sharing_mode;
	unsigned long creation_disposition;
	unsigned long flags_and_attributes;
	void * volatile *file;
	long unused[4];
};

struct s_background_copy_file_task
{
	e_copy_file_work_state volatile state;
	void *src_file;
	void *dst_file;
	char const *src_path;
	unsigned long src_file_size;
	unsigned long bytes_read;
	unsigned long bytes_written;
	long unused;
	async_copy_progress *progress;
	bool const volatile *cancel;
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

struct s_write_position_task
{
	void *file;
	void *buffer;
	unsigned long size;
	unsigned long offset;
	long volatile *bytes_written;
	long unused[5];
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

/* ---------- prototypes */

static async_completion async_read_position_callback(async_task *in_task);
static async_completion async_write_position_callback(async_task *in_task);
static async_completion set_file_size_callback(async_task *in_task);
static async_completion read_entire_file_callback(async_task *in_task);
static async_completion close_file_callback(async_task *in_task);
static async_completion get_file_size_callback(async_task *in_task);

/* ---------- code */

async_completion async_create_file_callback(async_task *in_task)
{
	s_create_file_task *task = (s_create_file_task *)in_task;

	*task->file = CreateFileA(task->file_name, task->access_mode, task->sharing_mode, NULL, task->creation_disposition, task->flags_and_attributes, NULL);

	return _async_completion_done;
}

long async_create_file(char const *file_name, unsigned long desired_access, file_open_disposition creation_disposition, unsigned long flags_and_attributes, async_category category, async_priority priority, file_handle volatile *file, bool volatile *done)
{
	s_create_file_task task;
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
		native_creation_disposition = OPEN_ALWAYS;
		break;

	case _open_disposition_truncate_existing:
		native_creation_disposition = TRUNCATE_EXISTING;
		break;

	default:
		match_unreachable(THIS_FILE, 66);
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
		match_assert(THIS_FILE, 90, !TEST_FLAG(flags_and_attributes, _file_flag_sequential_scan_bit));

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

	long task_id = async_task_add(priority, (async_task *)&task, category, async_create_file_callback, done);
	return task_id;
}

async_completion async_background_copy_file_callback(async_task *in_task)
{
	bool failed = false;
	bool done = false;
	bool virgin_buffer;
	unsigned long maximum_copy_size = async_get_buffer_size();
	s_background_copy_file_task *task = (s_background_copy_file_task *)in_task;
	void *buffer = async_get_buffer(in_task, &virgin_buffer);
	short copy_status = _async_copy_failed;

	done = task->cancel && *task->cancel;
	if (done)
	{
		task->state = _copy_file_task_close;
	}

	/* Somebody else has used the buffer since it was filled: read again. */
	if (task->state == _copy_file_task_state_write && !virgin_buffer)
	{
		task->state = _copy_file_task_state_read;
		SetFilePointer(task->src_file, task->bytes_written, NULL, FILE_BEGIN);
	}

	switch (task->state)
	{
	case _copy_file_task_state_create_src:
		if (task->src_path)
		{
			match_assert(THIS_FILE, 168, task->src_file==INVALID_HANDLE_VALUE);

			task->src_file = CreateFileA(task->src_path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
		}

		if (task->src_file == INVALID_HANDLE_VALUE)
		{
			failed = true;
			copy_status = _async_copy_failed_to_open_source;
		}
		else
		{
			unsigned long position;

			task->state = _copy_file_task_state_create_dst;
			task->src_file_size = GetFileSize(task->src_file, NULL);
			position = task->progress ? task->progress->bytes_copied : 0;
			failed = SetFilePointer(task->src_file, position, NULL, FILE_BEGIN) != position;
		}
		break;

	case _copy_file_task_state_create_dst:
		task->state = _copy_file_task_state_read;
		if (task->dst_file == INVALID_HANDLE_VALUE)
		{
			failed = true;
			copy_status = _async_copy_failed_to_open_destination;
		}
		else
		{
			unsigned long position = task->progress ? task->progress->bytes_copied : 0;

			failed = SetFilePointer(task->dst_file, position, NULL, FILE_BEGIN) != position;
		}
		break;

	case _copy_file_task_state_read:
		{
			unsigned long start_time = system_milliseconds();
			unsigned long end_time;

			failed = !ReadFile(task->src_file, buffer, maximum_copy_size, &task->bytes_read, NULL);
			end_time = system_milliseconds();
			copy_status = _async_copy_failed_to_read;
			task->state = _copy_file_task_state_write;

			if (task->progress && !failed)
			{
				unsigned long elapsed_time = end_time - start_time;

				task->progress->read_milliseconds += elapsed_time;
				task->progress->read_bytes_per_millisecond = (real)task->bytes_read / (real)elapsed_time;
			}
		}
		break;

	case _copy_file_task_state_write:
		{
			bool finished = false;
			unsigned long bytes_written = maximum_copy_size;
			unsigned long write_start;
			unsigned long write_end;

			if (task->progress)
			{
				bytes_written = MIN(bytes_written, task->progress->total_bytes - task->progress->bytes_copied);
			}

			write_start = system_milliseconds();
			failed = !WriteFile(task->dst_file, buffer, task->bytes_read, &bytes_written, NULL);
			write_end = system_milliseconds();
			copy_status = _async_copy_failed_to_write;
			task->bytes_written += bytes_written;
			task->state = _copy_file_task_state_read;

			if (task->progress)
			{
				task->progress->bytes_copied += task->bytes_read;
				finished = task->progress->bytes_copied >= task->progress->total_bytes;

				if (!failed)
				{
					unsigned long elapsed_time = write_end - write_start;

					task->progress->write_milliseconds += elapsed_time;
					task->progress->write_bytes_per_millisecond = (real)bytes_written / (real)elapsed_time;
				}
			}

			if (task->bytes_read < maximum_copy_size || finished)
			{
				task->state = _copy_file_task_close;
			}
		}
		break;

	case _copy_file_task_close:
		if (task->progress)
		{
			task->progress->status = done ? _async_copy_cancelled : _async_copy_succeeded;
		}
		if (task->src_file != INVALID_HANDLE_VALUE && task->src_path)
		{
			CloseHandle(task->src_file);
		}
		done = true;
		break;

	default:
		match_vwarn(THIS_FILE, 289, false, "async copy state not handled");
		break;
	}

	if (task->progress)
	{
		match_assert(THIS_FILE, 294, task->src_file_size);

		task->progress->fraction_done = PIN((real)task->bytes_written / (real)task->src_file_size, 0.0f, 1.0f);
	}

	if (failed)
	{
		if (task->src_file != INVALID_HANDLE_VALUE && task->src_path)
		{
			CloseHandle(task->src_file);
		}

		if (task->progress)
		{
			if (!in_range(copy_status, _async_copy_first_failure, _async_copy_last_failure))
			{
				copy_status = _async_copy_failed;
			}
			task->progress->status = copy_status;
		}

		done = true;
	}
	else if (!done)
	{
		task->progress->status = _async_copy_in_progress;
	}

	async_release_buffer();

	return done ? _async_completion_done : _async_completion_retry;
}

long async_background_copy_file(char const *src_path, void *dst_file, async_category category, async_priority priority, async_copy_progress *progress, bool const volatile *cancel, bool volatile *done)
{
	s_background_copy_file_task task;
	long task_id;

	match_vwarn(THIS_FILE, 339, priority == _async_priority_background, "background copying should be done at the lowest priority, if not lower.");

	csmemset(&task, 0, sizeof(task));
	task.src_file = INVALID_HANDLE_VALUE;
	task.src_path = src_path;
	task.dst_file = dst_file;
	task.cancel = cancel;
	task.progress = progress;
	task.state = _copy_file_task_state_create_src;
	task_id = async_task_add(priority, (async_task *)&task, category, async_background_copy_file_callback, done);

	return task_id;
}

long async_background_copy_file_from_existing_file(file_handle src_file, file_handle dst_file, async_category category, async_priority priority, async_copy_progress *progress, bool const volatile *cancel, bool volatile *done)
{
	s_background_copy_file_task task;
	long task_id;

	match_vwarn(THIS_FILE, 367, priority == _async_priority_background, "background copying should be done at the lowest priority, if not lower.");

	csmemset(&task, 0, sizeof(task));
	task.src_file = src_file.handle;
	task.src_path = NULL;
	task.dst_file = dst_file.handle;
	task.cancel = cancel;
	task.progress = progress;
	task.state = _copy_file_task_state_create_src;
	task_id = async_task_add(priority, (async_task *)&task, category, async_background_copy_file_callback, done);

	return task_id;
}

long async_read_position(file_handle file, void *buffer, long size, long offset, async_category category, async_priority priority, long volatile *bytes_read, bool volatile *done)
{
	s_read_position_task task;
	long task_id;

	match_assert(THIS_FILE, 467, sizeof(task) == sizeof(async_task));

	csmemset(&task, 0, sizeof(task));
	task.file = file.handle;
	task.buffer = buffer;
	task.size = size;
	task.offset = offset;
	task.bytes_read = bytes_read;
	task_id = async_task_add(priority, (async_task *)&task, category, async_read_position_callback, done);

	return task_id;
}

static async_completion async_read_position_callback(async_task *in_task)
{
	unsigned long bytes_read = NONE;
	s_read_position_task *read_task = (s_read_position_task *)in_task;
	unsigned long read_size;
	BOOL read_file_success;
	unsigned long set_file_pointer_result = SetFilePointer(read_task->file, read_task->offset, NULL, FILE_BEGIN);

#ifdef DEBUG
	if (set_file_pointer_result == INVALID_SET_FILE_POINTER)
	{
		unsigned long error_code = GetLastError();
		char const *error_name = "";

		switch (error_code)
		{
		case ERROR_INVALID_PARAMETER:
			error_name = "ERROR_INVALID_PARAMETER";
			break;

		case ERROR_NEGATIVE_SEEK:
			error_name = "ERROR_NEGATIVE_SEEK";
			break;
		}

		match_vassert(THIS_FILE, 432, false, "INVALID_SET_FILE_POINTER != set_file_pointer_result");
	}
#endif

	read_size = MIN(read_task->size - read_task->total_bytes_read, k_maximum_async_read_size);
	read_file_success = ReadFile(read_task->file, offset_pointer(read_task->buffer, read_task->total_bytes_read), read_size, &bytes_read, NULL);
#ifdef DEBUG
	if (!read_file_success)
	{
		unsigned long error_code = GetLastError();

		match_assert(THIS_FILE, 447, read_file_success);
	}
#endif

	read_task->total_bytes_read += bytes_read;
	read_task->offset += bytes_read;

	if (read_task->size == read_task->total_bytes_read && read_task->bytes_read != NULL)
	{
		*read_task->bytes_read = read_task->total_bytes_read;
	}

	return read_task->size == read_task->total_bytes_read || bytes_read < read_size ? _async_completion_done : _async_completion_retry;
}

long async_write_position(file_handle file, void *buffer, long size, long offset, async_category category, async_priority priority, long volatile *bytes_written, bool volatile *done)
{
	s_write_position_task task;
	long task_id;

	match_assert(THIS_FILE, 540, sizeof(task) == sizeof(async_task));

	csmemset(&task, 0, sizeof(task));
	task.file = file.handle;
	task.buffer = buffer;
	task.size = size;
	task.offset = offset;
	task.bytes_written = bytes_written;
	task_id = async_task_add(priority, (async_task *)&task, category, async_write_position_callback, done);

	return task_id;
}

static async_completion async_write_position_callback(async_task *in_task)
{
	unsigned long bytes_written = NONE;
	s_write_position_task *write_task = (s_write_position_task *)in_task;
	BOOL write_file_success;
	unsigned long set_file_pointer_result = SetFilePointer(write_task->file, write_task->offset, NULL, FILE_BEGIN);

#ifdef DEBUG
	if (set_file_pointer_result == INVALID_SET_FILE_POINTER)
	{
		unsigned long error_code = GetLastError();

		match_assert(THIS_FILE, 508, INVALID_SET_FILE_POINTER != set_file_pointer_result);
	}
#endif

	write_file_success = WriteFile(write_task->file, write_task->buffer, write_task->size, &bytes_written, NULL);
#ifdef DEBUG
	if (!write_file_success)
	{
		unsigned long error_code = GetLastError();

		match_assert(THIS_FILE, 523, write_file_success);
	}
#endif

	if (write_task->bytes_written != NULL)
	{
		*write_task->bytes_written = bytes_written;
	}

	return _async_completion_done;
}

long async_set_file_size(file_handle file, long size, async_category category, async_priority priority, bool volatile *success, bool volatile *done)
{
	s_set_file_size_task task;
	long task_id;

	match_assert(THIS_FILE, 590, sizeof(task) == sizeof(async_task));

	csmemset(&task, 0, sizeof(task));
	task.file = file.handle;
	task.size = size;
	task.success = success;
	task_id = async_task_add(priority, (async_task *)&task, category, set_file_size_callback, done);

	return task_id;
}

static async_completion set_file_size_callback(async_task *in_task)
{
	bool success = true;
	s_set_file_size_task *task = (s_set_file_size_task *)in_task;

	success = SetFilePointer(task->file, task->size, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER;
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

long async_read_entire_file(char const *path, void *buffer, unsigned long size, unsigned long volatile *file_size, async_category category, async_priority priority, bool volatile *success, bool volatile *done)
{
	s_read_entire_file_task task;
	long task_id;

	match_assert(THIS_FILE, 679, sizeof(task) == sizeof(async_task));

	csmemset(&task, 0, sizeof(task));
	task.path = path;
	task.buffer = buffer;
	task.buffer_size = size;
	task.file_size_result = file_size;
	task.success = success;
	task.file = INVALID_HANDLE_VALUE;
	task.file_size = INVALID_FILE_SIZE;
	task_id = async_task_add(priority, (async_task *)&task, category, read_entire_file_callback, done);

	return task_id;
}

static async_completion read_entire_file_callback(async_task *in_task)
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

		success = read_file_success && bytes_read == bytes_to_read;
		done = true;
	}

	if (!success || done)
	{
		if (task->file != INVALID_HANDLE_VALUE)
		{
			BOOL close_handle_success = CloseHandle(task->file);
			match_assert(THIS_FILE, 660, close_handle_success);
		}
		if (task->success != NULL)
		{
			*task->success = success;
		}
	}

	async_completion result = done || !success ? _async_completion_done : _async_completion_retry;
	return result;
}

long async_close_file(file_handle file, async_category category, async_priority priority, bool volatile *done)
{
	s_close_file_task task;
	long task_id;

	match_assert(THIS_FILE, 717, sizeof(task) == sizeof(async_task));

	csmemset(&task, 0, sizeof(task));
	task.file = file.handle;
	task_id = async_task_add(priority, (async_task *)&task, category, close_file_callback, done);

	return task_id;
}

static async_completion close_file_callback(async_task *in_task)
{
	s_close_file_task *task = (s_close_file_task *)in_task;

	CloseHandle(task->file);

	return _async_completion_done;
}

long async_get_file_size(file_handle file, unsigned long volatile *file_size, async_category category, async_priority priority, bool volatile *done)
{
	s_get_file_size_task task;
	long task_id;

	match_assert(THIS_FILE, 749, sizeof(task) == sizeof(async_task));

	csmemset(&task, 0, sizeof(task));
	task.file = file.handle;
	task.file_size = file_size;
	task_id = async_task_add(priority, (async_task *)&task, category, get_file_size_callback, done);

	return task_id;
}

static async_completion get_file_size_callback(async_task *in_task)
{
	s_get_file_size_task *task = (s_get_file_size_task *)in_task;

	*task->file_size = GetFileSize(task->file, NULL);

	return _async_completion_done;
}
