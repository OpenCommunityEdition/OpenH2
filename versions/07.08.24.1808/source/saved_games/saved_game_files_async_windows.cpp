/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "filesys/pc_save_game.h"
#include "memory/static_arrays.h"
#include "saved_games/saved_game_files.h"
#include "saved_games/saved_game_files_async_windows.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"
#include <wincrypt.h>

/* ---------- constants */

#define THIS_FILE "..\\saved_games\\saved_game_files_async_windows.cpp"

#define NON_ROAMABLE_TITLE_DATA_PATH "bin\\blam"

enum e_saved_game_read_auxilary_state
{
	_saved_game_read_auxilary_state_header = 0,
	_saved_game_read_auxilary_state_data,
	_saved_game_read_auxilary_state_signature
};

enum e_saved_game_write_auxilary_state
{
	_saved_game_write_auxilary_state_open = 0,
	_saved_game_write_auxilary_state_data,
	_saved_game_write_auxilary_state_header,
	_saved_game_write_auxilary_state_signature
};

/* ---------- types */

struct s_saved_game_read_context
{
	void *buffer;
	long size;
	bool non_roamable;
	s_saved_game_io_completion *completion_reference;
};

struct s_saved_game_write_context
{
	void const *buffer;
	long size;
	bool non_roamable;
	s_saved_game_io_completion *completion_reference;
};

#pragma pack(push, 1)
struct s_saved_game_read_auxilary_context
{
	void *header;
	unsigned long header_size;
	void *data;
	unsigned long data_size;
	HANDLE file_handle;
	unsigned long data_bytes_read;
	HANDLE signature_handle;
	s_saved_game_io_completion *completion_reference;
	bool non_roamable;
	char state;
};

struct s_saved_game_write_auxilary_context
{
	e_saved_game_write_auxilary_state state;
	void const *header;
	unsigned long header_size;
	void const *data;
	unsigned long data_size;
	HANDLE file_handle;
	HANDLE signature_handle;
	s_saved_game_io_completion *completion_reference;
	bool non_roamable;
	bool clear_file;
};
#pragma pack(pop)

struct s_saved_game_read_title_data_context
{
	void *buffer;
	long size;
	s_mini_saved_game_io_completion *completion_reference;
};

struct s_saved_game_write_title_data_context
{
	void const *buffer;
	long size;
	s_mini_saved_game_io_completion *completion_reference;
};

/* ---------- prototypes */

static void saved_game_read_file_async_internal(s_file_reference *file, void *data, long data_size, bool non_roamable, s_mini_saved_game_io_completion *completion);
static void saved_game_write_file_async_internal(s_file_reference *file, void const *data, long data_size, bool non_roamable, s_mini_saved_game_io_completion *completion);
static e_async_completion saved_game_read_async_callback(s_async_task *task, void *data, long data_size);
static e_async_completion saved_game_write_async_callback(s_async_task *task, void *data, long data_size);
static e_async_completion saved_game_read_auxilary_async_callback(s_async_task *task, void *data, long data_size);
static e_async_completion saved_game_write_auxilary_async_callback(s_async_task *task, void *data, long data_size);
static e_async_completion saved_game_read_title_data_async_callback(s_async_task *task, void *data, long data_size);
static e_async_completion saved_game_write_title_data_async_callback(s_async_task *task, void *data, long data_size);

/* ---------- code */

bool saved_game_async_queue_read(char const *full_path, void *buffer, long size, bool non_roamable, s_saved_game_io_completion *completion)
{
	s_saved_game_read_context context;
	long async_task_id;

	match_assert(THIS_FILE, 78, full_path);
	match_assert(THIS_FILE, 79, buffer || size==0);
	match_assert(THIS_FILE, 80, completion);

	context.buffer = buffer;
	context.size = size;
	context.non_roamable = non_roamable;
	context.completion_reference = completion;

	completion->cancel = false;
	completion->success = false;
	completion->progress = -1.0f;
	csstrnzcpy(completion->full_path, full_path, sizeof(completion->full_path));

	async_task_id = async_queue_simple_callback(saved_game_read_async_callback, &context, sizeof(context), _async_priority_important_non_blocking, &completion->done);

	return async_task_id != INVALID_ASYNC_TASK_ID;
}

static e_async_completion saved_game_read_async_callback(s_async_task *task, void *data, long data_size)
{
	match_assert(THIS_FILE, 55, data_size==sizeof(s_saved_game_read_context));

	s_saved_game_read_context *context = (s_saved_game_read_context *)data;
	s_file_reference saved_game_file;

	match_assert(THIS_FILE, 57, context->completion_reference);

	context->completion_reference->success = false;
	context->completion_reference->error = _saved_game_file_error_unknown;

	if (file_reference_create_from_path(&saved_game_file, context->completion_reference->full_path, false))
	{
		saved_game_read_file_async_internal(&saved_game_file, context->buffer, context->size, context->non_roamable, context->completion_reference);
	}

	return _async_completion_done;
}

bool saved_game_async_queue_write(c_saved_game_metadata_updater *metadata_updater, void const *buffer, long size, bool non_roamable, s_saved_game_io_completion *completion)
{
	c_saved_game_metadata_updater *completion_metadata_updater;
	s_saved_game_write_context context;
	long async_task_id;

	match_assert(THIS_FILE, 158, metadata_updater);
	match_assert(THIS_FILE, 159, buffer || size==0);
	match_assert(THIS_FILE, 160, completion);

	completion_metadata_updater = get_metadata_updater_pointer(completion);
	match_assert(THIS_FILE, 165, completion_metadata_updater==metadata_updater);

	context.buffer = buffer;
	context.size = size;
	context.non_roamable = non_roamable;
	context.completion_reference = completion;

	completion->cancel = false;
	completion->success = false;
	completion->progress = -1.0f;

	async_task_id = async_queue_simple_callback(saved_game_write_async_callback, &context, sizeof(context), _async_priority_important_non_blocking, &completion->done);

	return async_task_id != INVALID_ASYNC_TASK_ID;
}

static e_async_completion saved_game_write_async_callback(s_async_task *task, void *data, long data_size)
{
	match_assert(THIS_FILE, 112, data_size==sizeof(s_saved_game_write_context));

	s_saved_game_write_context *context = (s_saved_game_write_context *)data;

	match_assert(THIS_FILE, 114, context->completion_reference);

	c_saved_game_metadata_updater *metadata_updater = get_metadata_updater_pointer(context->completion_reference);
	e_async_completion result = _async_completion_retry;
	e_saved_game_file_error saved_game_file_error;

	if (metadata_updater->update(&saved_game_file_error))
	{
		result = _async_completion_done;

		if (saved_game_file_error == _saved_game_file_error_none)
		{
			context->completion_reference->error = _saved_game_file_error_unknown;

			s_file_reference saved_game_file;
			c_static_wchar_string<256> full_filepath;

			metadata_updater->get_full_file_path(&full_filepath);

			c_static_string<256> full_filepath_char(full_filepath.get_string());

			if (file_reference_create_from_path(&saved_game_file, full_filepath_char, false))
			{
				saved_game_write_file_async_internal(&saved_game_file, context->buffer, context->size, context->non_roamable, context->completion_reference);
			}
		}
	}
	else if (saved_game_file_error != _saved_game_file_error_none)
	{
		/* file_error is lost here: the caller sees a failure without an error */
		result = _async_completion_done;
		context->completion_reference->error = _saved_game_file_error_none;
	}

	return result;
}

bool saved_game_queue_callback(e_async_completion (*callback)(s_async_task *, void *, long), void *data, long data_size, bool volatile *done)
{
	long async_task_id;

	match_assert(THIS_FILE, 191, callback);
	match_assert(THIS_FILE, 192, data || data_size==0);
	match_assert(THIS_FILE, 193, done);

	async_task_id = async_queue_simple_callback(callback, data, data_size, _async_priority_important_non_blocking, done);

	return async_task_id != INVALID_ASYNC_TASK_ID;
}

c_saved_game_metadata_updater::c_saved_game_metadata_updater(e_saved_game_metadata_title_parameter title) :
	m_saved_game_file_index(NONE),
	m_update_metadata(false),
	m_title_data(true),
	m_done(NULL),
	m_auxilary_buffer(NULL),
	m_state(_update_state_done)
{
}

c_saved_game_metadata_updater::c_saved_game_metadata_updater(long saved_game_file_index, s_enumerated_saved_game_file const *original_save_file) :
	m_saved_game_file_index(saved_game_file_index),
	m_update_metadata(false),
	m_title_data(false),
	m_done(NULL),
	m_auxilary_buffer(NULL),
	m_state(_update_state_done)
{
	match_assert(THIS_FILE, 223, original_save_file);

	m_save_file = *original_save_file;
}

c_saved_game_metadata_updater::c_saved_game_metadata_updater(long saved_game_file_index, s_enumerated_saved_game_file const *original_save_file, wchar_t const *new_display_name, c_static_array<unsigned char, 131072> *auxilary_buffer, bool volatile *done) :
	m_saved_game_file_index(saved_game_file_index),
	m_new_display_name(new_display_name),
	m_original_directory_path(original_save_file->directory_path),
	m_update_metadata(true),
	m_title_data(false),
	m_done(done),
	m_original_auxilary_file(INVALID_HANDLE_VALUE),
	m_new_auxilary_file(INVALID_HANDLE_VALUE),
	m_auxilary_buffer(auxilary_buffer),
	m_auxilary_file_size(INVALID_FILE_SIZE),
	m_auxilary_bytes_read(0),
	m_auxilary_bytes_written(0),
	m_state(_update_state_create_saved_game)
{
	match_assert(THIS_FILE, 249, original_save_file);

	m_save_file = *original_save_file;
}

bool c_saved_game_metadata_updater::create_saved_game()
{
	bool success = false;
	e_saved_game_file_type type = type_from_saved_game_file_index(m_saved_game_file_index);
	e_language display_language = get_current_language();
	unsigned long error_code = (unsigned long)E_FAIL;
	c_static_wchar_string<128> full_game_display_name;
	wchar_t directory_path[MAX_PATH] = L"";

	get_saved_game_full_display_name(m_new_display_name, type, display_language, &full_game_display_name);

	e_memory_unit memory_unit = memory_unit_from_saved_game_file_index(m_saved_game_file_index);

	{
		char ascii_drive[MAX_PATH];

		DEBUG_XBOX_MEMORY_CONSUMER("XCreateSaveGame", 265);
		error_code = XCreateSaveGame(saved_game_files_build_ascii_memory_unit_pathname(memory_unit, ascii_drive, sizeof(ascii_drive)), full_game_display_name.get_string(), CREATE_NEW, 0, directory_path, NUMBEROF(directory_path));
		xbox_memory_consumer_end();
	}

	if (error_code == ERROR_SUCCESS)
	{
		s_file_reference new_file;
		c_static_wchar_string<256> new_path;
		c_static_wchar_string<260> new_directory_path(directory_path);
		unsigned long file_error_code;

		get_saved_game_full_path(new_directory_path, type, &new_path);

		c_static_string<256> new_path_char(new_path.get_string());

		if (file_reference_create_from_path(&new_file, new_path_char, false) &&
			file_create(&new_file) &&
			file_open(&new_file, FLAG(_permission_write_bit), &file_error_code))
		{
			long size = saved_game_file_size(type);

			if (file_set_eof(&new_file, size))
			{
				m_save_file.directory_path = new_directory_path;
				success = true;
			}

			file_close(&new_file);
		}
	}

	return success;
}

bool c_saved_game_metadata_updater::update_metadata_image()
{
	e_saved_game_file_type type = type_from_saved_game_file_index(m_saved_game_file_index);

	return saved_game_create_metadata_image(m_save_file.directory_path, type);
}

bool c_saved_game_metadata_updater::create_auxilary_data(bool *out_start_auxilary_copy)
{
	match_assert(THIS_FILE, 321, out_start_auxilary_copy);

	bool success = false;
	c_static_wchar_string<256> auxilary_source_path(m_original_directory_path);

	auxilary_source_path.append(L"auxilary.bin");
	m_original_auxilary_file = CreateFileW(auxilary_source_path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);

	if (m_original_auxilary_file == INVALID_HANDLE_VALUE)
	{
		*out_start_auxilary_copy = false;
		success = true;
	}
	else
	{
		c_static_wchar_string<256> auxilary_destination_path(m_save_file.directory_path);

		auxilary_destination_path.append(L"auxilary.bin");
		m_new_auxilary_file = CreateFileW(auxilary_destination_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_SEQUENTIAL_SCAN, NULL);

		if (m_new_auxilary_file != INVALID_HANDLE_VALUE)
		{
			m_auxilary_file_size = GetFileSize(m_original_auxilary_file, NULL);

			if (m_auxilary_file_size != INVALID_FILE_SIZE)
			{
				SetFilePointer(m_new_auxilary_file, m_auxilary_file_size, NULL, FILE_BEGIN);

				if (GetLastError() == ERROR_SUCCESS && SetEndOfFile(m_new_auxilary_file))
				{
					*out_start_auxilary_copy = true;
					success = true;
				}
			}
		}
	}

	if (!success)
	{
		if (m_original_auxilary_file != INVALID_HANDLE_VALUE)
		{
			CloseHandle(m_original_auxilary_file);
			m_original_auxilary_file = INVALID_HANDLE_VALUE;
		}

		if (m_new_auxilary_file != INVALID_HANDLE_VALUE)
		{
			CloseHandle(m_new_auxilary_file);
			m_new_auxilary_file = INVALID_HANDLE_VALUE;
		}
	}

	return success;
}

bool c_saved_game_metadata_updater::read_auxilary_data()
{
	bool success = false;

	match_assert(THIS_FILE, 381, m_auxilary_bytes_read<m_auxilary_file_size);

	unsigned long copy_size = MIN(m_auxilary_buffer->get_count(), m_auxilary_file_size - m_auxilary_bytes_read);
	unsigned long bytes_read;

	if (SetFilePointer(m_original_auxilary_file, m_auxilary_bytes_read, NULL, FILE_BEGIN) == m_auxilary_bytes_read &&
		ReadFile(m_original_auxilary_file, m_auxilary_buffer->get_elements(), copy_size, &bytes_read, NULL) &&
		copy_size == bytes_read)
	{
		success = true;
		m_auxilary_bytes_read += bytes_read;
	}

	return success;
}

bool c_saved_game_metadata_updater::write_auxilary_data()
{
	bool success = false;

	match_assert(THIS_FILE, 400, m_auxilary_bytes_written<m_auxilary_file_size);

	unsigned long copy_size = MIN(m_auxilary_buffer->get_count(), m_auxilary_file_size - m_auxilary_bytes_written);
	unsigned long bytes_written;

	if (SetFilePointer(m_new_auxilary_file, m_auxilary_bytes_written, NULL, FILE_BEGIN) == m_auxilary_bytes_written &&
		WriteFile(m_new_auxilary_file, m_auxilary_buffer->get_elements(), copy_size, &bytes_written, NULL) &&
		copy_size == bytes_written)
	{
		success = true;
		m_auxilary_bytes_written += bytes_written;
	}

	return success;
}

void c_saved_game_metadata_updater::cleanup_old_save(bool success)
{
	e_memory_unit memory_unit = memory_unit_from_saved_game_file_index(m_saved_game_file_index);
	e_saved_game_file_type type = type_from_saved_game_file_index(m_saved_game_file_index);
	char ascii_drive[MAX_PATH];

	saved_game_files_build_ascii_memory_unit_pathname(memory_unit, ascii_drive, sizeof(ascii_drive));

	if (success)
	{
		c_static_wchar_string<128> full_display_name;

		get_saved_game_full_display_name(m_save_file.display_name, type, m_save_file.original_language, &full_display_name);

		DEBUG_XBOX_MEMORY_CONSUMER("XDeleteSaveGame", 424);
		if (XDeleteSaveGame(ascii_drive, full_display_name.get_string()) != ERROR_SUCCESS)
		{
			error(_error_silent, "XDeleteSaveGame() failed to delete old saved game metadata in rename_metadata_display_name()... ghost meta-data likely");
		}
		xbox_memory_consumer_end();

		m_save_file.display_name.set(m_new_display_name);
		m_save_file.original_language = get_current_language();
		update_cached_saved_game_file_entry(m_saved_game_file_index, &m_save_file);
	}
	else
	{
		c_static_wchar_string<128> full_display_name;

		get_saved_game_full_display_name(m_new_display_name, type, get_current_language(), &full_display_name);

		DEBUG_XBOX_MEMORY_CONSUMER("XDeleteSaveGame", 445);
		if (XDeleteSaveGame(ascii_drive, full_display_name.get_string()) != ERROR_SUCCESS)
		{
			error(_error_silent, "XDeleteSaveGame() failed to delete empty saved game metadata in rename_metadata_display_name()... ghost meta-data likely");
		}
		xbox_memory_consumer_end();
	}

	*m_done = true;
}

void c_saved_game_metadata_updater::cleanup_files()
{
	if (m_original_auxilary_file != INVALID_HANDLE_VALUE)
	{
		CloseHandle(m_original_auxilary_file);
		m_original_auxilary_file = INVALID_HANDLE_VALUE;
	}

	/* This resets the wrong file. */
	if (m_new_auxilary_file != INVALID_HANDLE_VALUE)
	{
		CloseHandle(m_new_auxilary_file);
		m_original_auxilary_file = INVALID_HANDLE_VALUE;
	}
}

bool c_saved_game_metadata_updater::update(e_saved_game_file_error *out_file_error)
{
	bool done = false;

	match_assert(THIS_FILE, 481, out_file_error);

	*out_file_error = _saved_game_file_error_none;

	switch (m_state)
	{
	case _update_state_create_saved_game:
		if (create_saved_game())
		{
			m_state = _update_state_update_metadata_image;
		}
		else
		{
			*out_file_error = _saved_game_file_error_need_more_space;
		}
		break;

	case _update_state_update_metadata_image:
		if (update_metadata_image())
		{
			m_state = _update_state_create_auxilary_data;
		}
		else
		{
			*out_file_error = _saved_game_file_error_need_more_space;
		}
		break;

	case _update_state_create_auxilary_data:
	{
		bool start_auxilary_copy = false;

		if (create_auxilary_data(&start_auxilary_copy))
		{
			if (start_auxilary_copy)
			{
				m_auxilary_bytes_read = 0;
				m_auxilary_bytes_written = 0;
				m_state = _update_state_read_auxilary_data;
			}
			else
			{
				m_state = _update_state_cleanup_old_save;
			}
		}
		else
		{
			*out_file_error = _saved_game_file_error_need_more_space;
		}
		break;
	}

	case _update_state_read_auxilary_data:
		if (read_auxilary_data())
		{
			m_state = _update_state_write_auxilary_data;
		}
		else
		{
			*out_file_error = _saved_game_file_error_unknown;
		}
		break;

	case _update_state_write_auxilary_data:
		if (write_auxilary_data())
		{
			if (m_auxilary_file_size > m_auxilary_bytes_written)
			{
				m_state = _update_state_read_auxilary_data;
			}
			else
			{
				cleanup_files();
				m_state = _update_state_cleanup_old_save;
			}
		}
		else
		{
			*out_file_error = _saved_game_file_error_unknown;
		}
		break;

	case _update_state_cleanup_old_save:
		cleanup_old_save(true);
		m_state = _update_state_done;
		break;

	case _update_state_done:
		done = true;
		break;
	}

	if (*out_file_error != _saved_game_file_error_none)
	{
		cleanup_files();
		cleanup_old_save(false);
	}

	return done;
}

void c_saved_game_metadata_updater::get_full_file_path(c_static_wchar_string<256> *out_full_path)
{
	match_assert(THIS_FILE, 585, out_full_path);

	if (m_title_data)
	{
		out_full_path->set_char(NON_ROAMABLE_TITLE_DATA_PATH);
	}
	else
	{
		get_saved_game_full_path(m_save_file.directory_path, m_save_file.type, out_full_path);
	}
}

c_saved_game_metadata_updater *get_metadata_updater_pointer(s_saved_game_io_completion *completion)
{
	match_assert(THIS_FILE, 601, completion);

	return (c_saved_game_metadata_updater *)completion->full_path;
}

bool saved_game_async_queue_auxilary_read(
	wchar_t const *full_path,
	void *header,
	long header_size,
	void *data,
	long data_size,
	bool non_roamable,
	s_saved_game_io_completion *completion)
{
	s_saved_game_read_auxilary_context context;
	long task_id;

	match_assert(THIS_FILE, 792, full_path);
	match_assert(THIS_FILE, 793, header || header_size==0);
	match_assert(THIS_FILE, 794, completion);

	completion->cancel = false;
	completion->success = false;
	completion->progress = 0.0f;
	completion->error = _saved_game_file_error_unknown;

	if (WideCharToMultiByte(CP_UTF8, 0, full_path, -1, completion->full_path, sizeof(completion->full_path), NULL, NULL) == 0)
	{
		match_assert(THIS_FILE, 802, false);
	}

	context.header = header;
	context.header_size = header_size;
	context.data = data;
	context.data_size = data_size;
	context.file_handle = INVALID_HANDLE_VALUE;
	context.data_bytes_read = 0;
	context.signature_handle = INVALID_HANDLE_VALUE;
	context.completion_reference = completion;
	context.non_roamable = non_roamable;
	context.state = _saved_game_read_auxilary_state_header;

	task_id = async_queue_simple_callback(saved_game_read_auxilary_async_callback, &context, sizeof(context), _async_priority_important_non_blocking, &completion->done);

	return task_id != INVALID_ASYNC_TASK_ID;
}

static e_async_completion saved_game_read_auxilary_async_callback(
	s_async_task *task,
	void *data,
	long data_size)
{
	match_assert(THIS_FILE, 640, data_size==sizeof(s_saved_game_read_auxilary_context));
	s_saved_game_read_auxilary_context *context = (s_saved_game_read_auxilary_context *)data;
	match_assert(THIS_FILE, 642, context->completion_reference);

	real total_size = (real)(context->header_size + context->data_size);
	e_async_completion result = _async_completion_done;

	context->completion_reference->error = _saved_game_file_error_unknown;

	if (!context->completion_reference->cancel)
	{
		switch (context->state)
		{
		case _saved_game_read_auxilary_state_header:
		{
			wchar_t wide_extra_storage[sizeof(context->completion_reference->full_path)];
			bool converted = MultiByteToWideChar(CP_UTF8, 0, context->completion_reference->full_path, -1, wide_extra_storage, NUMBEROF(wide_extra_storage)) != 0;
			unsigned long bytes_read;

			context->file_handle = converted ? CreateFileW(wide_extra_storage, GENERIC_READ, 0, NULL, OPEN_ALWAYS, 0, NULL) : INVALID_HANDLE_VALUE;
			if (context->file_handle != INVALID_HANDLE_VALUE &&
				ReadFile(context->file_handle, context->header, context->header_size, &bytes_read, NULL) &&
				bytes_read == context->header_size)
			{
				{
					context->completion_reference->progress = context->header_size / total_size;
					context->state = _saved_game_read_auxilary_state_data;
					result = _async_completion_retry;
				}
			}
			break;
		}

		case _saved_game_read_auxilary_state_data:
			if (context->data_bytes_read < context->data_size)
			{
				unsigned long size;
				void *read_buffer;
				unsigned long buffer_size;
				unsigned long file_offset;
				unsigned long bytes_read;

				if (context->data)
				{
					read_buffer = offset_pointer(context->data, context->data_bytes_read);
					size = context->data_size - context->data_bytes_read;
				}
				else
				{
					read_buffer = async_get_buffer(task, NULL);
					buffer_size = async_get_buffer_size();
					size = MIN(buffer_size, context->data_size - context->data_bytes_read);
				}

				file_offset = context->header_size + context->data_bytes_read;
				if (SetFilePointer(context->file_handle, file_offset, NULL, FILE_BEGIN) == file_offset &&
					ReadFile(context->file_handle, read_buffer, size, &bytes_read, NULL) &&
					bytes_read == size
					)
				{
					context->data_bytes_read += bytes_read;
					if (context->data_bytes_read >= context->data_size)
					{
						context->state = _saved_game_read_auxilary_state_signature;
					}
					context->completion_reference->progress = (context->header_size + context->data_bytes_read) / total_size;
					result = _async_completion_retry;
				}
			}
			else
			{
				context->state = _saved_game_read_auxilary_state_signature;
				result = _async_completion_retry;
			}
			break;

		case _saved_game_read_auxilary_state_signature:
		{
			context->completion_reference->success = true;
			context->completion_reference->progress = 1.0f;
			break;
		}

		default:
			match_unreachable(THIS_FILE, 760);
			break;
		}
	}

	if (result == _async_completion_done)
	{
		if (context->file_handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(context->file_handle);
		}
	}

	return result;
}

bool saved_game_async_queue_auxilary_write(
	wchar_t const *full_path,
	void const *header,
	long header_size,
	void const *data,
	long data_size,
	bool non_roamable,
	s_saved_game_io_completion *completion)
{
	s_saved_game_write_auxilary_context context;
	long task_id;

	match_assert(THIS_FILE, 1078, full_path);
	match_assert(THIS_FILE, 1079, completion);
	match_assert(THIS_FILE, 1081, (header!=NULL)==(data!=NULL));

	completion->cancel = false;
	completion->success = false;
	completion->progress = -1.0f;
	completion->error = _saved_game_file_error_unknown;

	if (WideCharToMultiByte(CP_UTF8, 0, full_path, -1, completion->full_path, sizeof(completion->full_path), NULL, NULL) == 0)
	{
		match_assert(THIS_FILE, 1090, false);
	}

	context.state = _saved_game_write_auxilary_state_open;
	context.header = header;
	context.header_size = header_size;
	context.data = data;
	context.data_size = data_size;
	context.file_handle = INVALID_HANDLE_VALUE;
	context.signature_handle = INVALID_HANDLE_VALUE;
	context.completion_reference = completion;
	context.non_roamable = non_roamable;
	context.clear_file = header == NULL;

	task_id = async_queue_simple_callback(saved_game_write_auxilary_async_callback, &context, sizeof(context), _async_priority_important_non_blocking, &completion->done);

	return task_id != INVALID_ASYNC_TASK_ID;
}

static e_async_completion saved_game_write_auxilary_async_callback(
	s_async_task *task,
	void *data,
	long data_size)
{
	match_assert(THIS_FILE, 859, data_size==sizeof(s_saved_game_write_auxilary_context));
	s_saved_game_write_auxilary_context *context = (s_saved_game_write_auxilary_context *)data;
	match_assert(THIS_FILE, 861, context->completion_reference);

	e_async_completion result = _async_completion_done;

	context->completion_reference->error = _saved_game_file_error_unknown;

	switch (context->state)
	{
	case _saved_game_write_auxilary_state_open:
	{
		wchar_t wide_extra_storage[sizeof(context->completion_reference->full_path)];
		bool converted = MultiByteToWideChar(CP_UTF8, 0, context->completion_reference->full_path, -1, wide_extra_storage, NUMBEROF(wide_extra_storage)) != 0;

		context->file_handle = converted ? CreateFileW(wide_extra_storage, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL) : INVALID_HANDLE_VALUE;
		if (context->file_handle != INVALID_HANDLE_VALUE)
		{
			if (context->clear_file)
			{
				unsigned long file_size = GetFileSize(context->file_handle, NULL);
				if (file_size != INVALID_FILE_SIZE)
				{
					unsigned long required_size = context->header_size + context->data_size;
					if (file_size < required_size)
					{
						context->state = _saved_game_write_auxilary_state_data;
					}
					else
					{
						context->completion_reference->error = _saved_game_file_error_none;
						context->completion_reference->success = true;
						break;
					}
				}
			}
			else
			{
				{
					context->state = _saved_game_write_auxilary_state_data;
				}
			}

			/* clear the header, so that the file is not valid until it is complete */
			{
				void *write_buffer = async_get_buffer(task, NULL);
				unsigned long buffer_size = async_get_buffer_size();
				csmemset(write_buffer, 0, MIN(buffer_size, context->header_size));

				bool success = true;
				for (unsigned long offset = 0; offset < context->header_size && success; offset += buffer_size)
				{
					unsigned long bytes_to_write = MIN(context->header_size - offset, buffer_size);
					unsigned long bytes_written;

					if (SetFilePointer(context->file_handle, offset, NULL, FILE_BEGIN) == offset &&
						WriteFile(context->file_handle, write_buffer, bytes_to_write, &bytes_written, NULL) &&
						bytes_written == bytes_to_write)
					{
						success = true;
					}
					else
					{
						success = false;
					}
				}

				if (success)
				{
					result = _async_completion_retry;
				}
			}
		}
		break;
	}

	case _saved_game_write_auxilary_state_data:
		if (context->clear_file)
		{
			void *write_buffer = async_get_buffer(task, NULL);
			long buffer_size = async_get_buffer_size();
			long offset = context->header_size + context->data_size - buffer_size;
			unsigned long write_size;
			unsigned long bytes_written;

			offset = MAX(offset, 0);
			csmemset(write_buffer, 0, buffer_size);
			write_size = MIN(context->header_size + context->data_size - offset, buffer_size);

			if (SetFilePointer(context->file_handle, offset, NULL, FILE_BEGIN) == offset &&
				WriteFile(context->file_handle, write_buffer, write_size, &bytes_written, NULL) &&
				write_size == bytes_written)
			{
				context->state = _saved_game_write_auxilary_state_header;
				result = _async_completion_retry;
			}
		}
		else
		{
			void const *source_buffer = context->data;
			unsigned long write_size = context->data_size;
			unsigned long offset = context->header_size;
			unsigned long bytes_written;

			if (SetFilePointer(context->file_handle, offset, NULL, FILE_BEGIN) == offset &&
				WriteFile(context->file_handle, source_buffer, write_size, &bytes_written, NULL) &&
				bytes_written == write_size
				)
			{
				context->state = _saved_game_write_auxilary_state_header;
				result = _async_completion_retry;
			}
		}
		break;

	case _saved_game_write_auxilary_state_header:
		if (context->clear_file)
		{
			context->state = _saved_game_write_auxilary_state_signature;
			result = _async_completion_retry;
		}
		else
		{
			unsigned long bytes_written;

			if (SetFilePointer(context->file_handle, 0, NULL, FILE_BEGIN) == 0 &&
				WriteFile(context->file_handle, context->header, context->header_size, &bytes_written, NULL) &&
				bytes_written == context->header_size)
			{
				context->state = _saved_game_write_auxilary_state_signature;
				result = _async_completion_retry;
			}
		}
		break;

	case _saved_game_write_auxilary_state_signature:
	{
		{
			context->completion_reference->error = _saved_game_file_error_none;
			context->completion_reference->success = true;
		}
		break;
	}

	default:
		match_unreachable(THIS_FILE, 1047);
		break;
	}

	if (result == _async_completion_done)
	{
		if (context->file_handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(context->file_handle);
		}
	}

	return result;
}

/* The files are encrypted for the user or the computer. A file of the expected size that is not is taken as it is. */
void saved_game_read_file_async_internal(
	s_file_reference *file,
	void *data,
	long data_size,
	bool non_roamable,
	s_mini_saved_game_io_completion *completion)
{
	unsigned long file_error_code;

	match_assert(THIS_FILE, 1121, file);
	match_assert(THIS_FILE, 1122, data);
	match_assert(THIS_FILE, 1123, completion);

	if (file_open(file, FLAG(_permission_read_bit) | FLAG(_file_open_silent_bit), &file_error_code))
	{
		unsigned long file_size;

		completion->error = _saved_game_file_error_corrupt;
		file_size = 0;
		if (file_get_size(file, &file_size))
		{
			DATA_BLOB usable_data = { 0 };
			DATA_BLOB encrypted_data = { 0 };

			encrypted_data.cbData = file_size;
			encrypted_data.pbData = (byte *)match_malloc(THIS_FILE, 1164, file_size);
			if (encrypted_data.pbData)
			{
				if (file_read(file, file_size, true, encrypted_data.pbData))
				{
					if (CryptUnprotectData(&encrypted_data, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &usable_data))
					{
						if (usable_data.cbData == data_size)
						{
							csmemcpy(data, usable_data.pbData, data_size);
							completion->success = true;
							completion->error = _saved_game_file_error_none;
						}
						LocalFree(usable_data.pbData);
					}

					if (!completion->success && file_size == data_size)
					{
						usable_data = encrypted_data;
						csmemcpy(data, usable_data.pbData, data_size);
						completion->success = true;
						completion->error = _saved_game_file_error_none;
					}
				}
				match_free(THIS_FILE, 1195, encrypted_data.pbData);
			}
		}
		file_close(file);
	}
}

void saved_game_write_file_async_internal(
	s_file_reference *file,
	void const *data,
	long data_size,
	bool non_roamable,
	s_mini_saved_game_io_completion *completion)
{
	unsigned long file_error_code;

	match_assert(THIS_FILE, 1213, file);
	match_assert(THIS_FILE, 1214, data || data_size==0);
	match_assert(THIS_FILE, 1215, completion);

	if (file_open(file, FLAG(_permission_write_bit), &file_error_code))
	{
		DATA_BLOB raw_data;

		completion->error = _saved_game_file_error_need_more_space;
		raw_data.cbData = data_size;
		raw_data.pbData = (byte *)data;

		DATA_BLOB encrypted_data = { 0 };
		unsigned long flags = non_roamable ? 0 : CRYPTPROTECT_LOCAL_MACHINE;
		if (CryptProtectData(&raw_data, NULL, NULL, NULL, NULL, flags, &encrypted_data))
		{
			if (file_write(file, encrypted_data.cbData, encrypted_data.pbData))
			{
				completion->success = true;
				completion->error = _saved_game_file_error_none;
			}
			LocalFree(encrypted_data.pbData);
		}
		file_close(file);
	}
}

bool saved_game_async_queue_title_read(
	void *buffer,
	long size,
	s_mini_saved_game_io_completion *completion)
{
	s_saved_game_read_title_data_context context;
	long task_id;

	match_assert(THIS_FILE, 1308, completion);
	match_assert(THIS_FILE, 1309, buffer || size==0);

	completion->cancel = false;
	completion->success = false;
	completion->error = _saved_game_file_error_unknown;

	context.buffer = buffer;
	context.size = size;
	context.completion_reference = completion;

	task_id = async_queue_simple_callback(saved_game_read_title_data_async_callback, &context, sizeof(context), _async_priority_important_non_blocking, &completion->done);

	return task_id != INVALID_ASYNC_TASK_ID;
}

static e_async_completion saved_game_read_title_data_async_callback(
	s_async_task *task,
	void *data,
	long data_size)
{
	match_assert(THIS_FILE, 1281, data_size==sizeof(s_saved_game_read_title_data_context));
	s_saved_game_read_title_data_context *context = (s_saved_game_read_title_data_context *)data;
	match_assert(THIS_FILE, 1283, context->completion_reference);

	s_file_reference saved_game_file;
	if (file_reference_create_from_path(&saved_game_file, NON_ROAMABLE_TITLE_DATA_PATH, false))
	{
		saved_game_read_file_async_internal(&saved_game_file, context->buffer, context->size, true, context->completion_reference);
		if (!context->completion_reference->success)
		{
			csmemset(context->buffer, 0, context->size);
			if (file_create(&saved_game_file))
			{
				saved_game_write_file_async_internal(&saved_game_file, context->buffer, context->size, true, context->completion_reference);
			}
		}
	}

	return _async_completion_done;
}

bool saved_game_async_queue_title_write(
	void const *buffer,
	long size,
	s_mini_saved_game_io_completion *completion)
{
	s_saved_game_write_title_data_context context;
	long task_id;

	match_assert(THIS_FILE, 1355, completion);
	match_assert(THIS_FILE, 1356, buffer || size==0);

	completion->cancel = false;
	completion->success = false;
	completion->error = _saved_game_file_error_unknown;

	context.buffer = buffer;
	context.size = size;
	context.completion_reference = completion;

	task_id = async_queue_simple_callback(saved_game_write_title_data_async_callback, &context, sizeof(context), _async_priority_important_non_blocking, &completion->done);

	return task_id != INVALID_ASYNC_TASK_ID;
}

static e_async_completion saved_game_write_title_data_async_callback(
	s_async_task *task,
	void *data,
	long data_size)
{
	match_assert(THIS_FILE, 1337, data_size==sizeof(s_saved_game_write_title_data_context));
	s_saved_game_write_title_data_context *context = (s_saved_game_write_title_data_context *)data;
	match_assert(THIS_FILE, 1339, context->completion_reference);

	s_file_reference saved_game_file;
	if (file_reference_create_from_path(&saved_game_file, NON_ROAMABLE_TITLE_DATA_PATH, false))
	{
		saved_game_write_file_async_internal(&saved_game_file, context->buffer, context->size, true, context->completion_reference);
	}

	return _async_completion_done;
}
