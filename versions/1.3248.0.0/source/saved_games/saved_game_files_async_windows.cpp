#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "saved_games/saved_game_windows.h"
#include "filesys/pc_save_game.h"
#include "memory/static_arrays.h"
#include "saved_games/saved_game_files.h"
#include "saved_games/saved_game_files_async_windows.h"
#include "tag_files/files.h"

#include "cseries/system_headers.h"
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000
#define GENERIC_WRITE 0x40000000
#define CREATE_ALWAYS 2
#define FILE_BEGIN 0
#define INVALID_FILE_SIZE 0xFFFFFFFF
#define E_FAIL 0x80004005L

extern "C"
{
	__declspec(dllimport) HANDLE WINAPI CreateFileW(wchar_t const *, DWORD, DWORD, _SECURITY_ATTRIBUTES *, DWORD, DWORD, HANDLE);
	__declspec(dllimport) BOOL WINAPI GetFileSizeEx(HANDLE, LARGE_INTEGER *);
	__declspec(dllimport) DWORD WINAPI SetFilePointer(HANDLE, LONG, LONG *, DWORD);
	__declspec(dllimport) BOOL WINAPI SetEndOfFile(HANDLE);
	__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE, void const *, DWORD, DWORD *, _OVERLAPPED *);
}

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\saved_game_files_async_windows.cpp"

#define NON_ROAMABLE_TITLE_DATA_PATH "bin\\blam"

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

/* ---------- prototypes */

e_async_completion saved_game_read_async_callback(s_async_task *task, void *data, long data_size);
e_async_completion saved_game_write_async_callback(s_async_task *task, void *data, long data_size);
/* ---------- code */

bool saved_game_async_queue_read(char const *full_path, void *buffer, long size, bool non_roamable, s_saved_game_io_completion *completion)
{
	s_saved_game_read_context context;
	long async_task_id;

	match_assert(THIS_FILE, 81, full_path);
	match_assert(THIS_FILE, 82, buffer || size==0);
	match_assert(THIS_FILE, 83, completion);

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

bool saved_game_async_queue_write(c_saved_game_metadata_updater *metadata_updater, void const *buffer, long size, bool non_roamable, s_saved_game_io_completion *completion)
{
	c_saved_game_metadata_updater *completion_metadata_updater;
	s_saved_game_write_context context;
	long async_task_id;

	match_assert(THIS_FILE, 161, metadata_updater);
	match_assert(THIS_FILE, 162, buffer || size==0);
	match_assert(THIS_FILE, 163, completion);

	completion_metadata_updater = get_metadata_updater_pointer(completion);
	match_assert(THIS_FILE, 168, completion_metadata_updater==metadata_updater);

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

bool saved_game_queue_callback(e_async_completion (*callback)(s_async_task *, void *, long), void *data, long data_size, bool volatile *done)
{
	long async_task_id;

	match_assert(THIS_FILE, 194, callback);
	match_assert(THIS_FILE, 195, data || data_size==0);
	match_assert(THIS_FILE, 196, done);

	async_task_id = async_queue_simple_callback(callback, data, data_size, _async_priority_important_non_blocking, done);

	return async_task_id != INVALID_ASYNC_TASK_ID;
}

c_saved_game_metadata_updater::c_saved_game_metadata_updater(long saved_game_file_index, s_enumerated_saved_game_file const *original_save_file, bool autosave) :
	m_saved_game_file_index(saved_game_file_index),
	m_update_metadata(false),
	m_title_data(false),
	m_done(NULL),
	m_auxilary_buffer(NULL),
	m_state(_update_state_done),
	m_autosave(autosave)
{
	match_assert(THIS_FILE, 229, original_save_file);

	m_save_file = *original_save_file;
}

c_saved_game_metadata_updater::c_saved_game_metadata_updater(long saved_game_file_index, s_enumerated_saved_game_file const *original_save_file, wchar_t const *new_display_name, c_static_array<unsigned char, 131072> *auxilary_buffer, bool volatile *done, bool autosave) :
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
	m_state(_update_state_create_saved_game),
	m_autosave(autosave)
{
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

bool c_saved_game_metadata_updater::create_auxilary_data(bool *out_start_auxilary_copy)
{
	match_assert(THIS_FILE, 323, out_start_auxilary_copy);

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
			LARGE_INTEGER file_size;
			BOOL got_file_size = GetFileSizeEx(m_original_auxilary_file, &file_size);
			m_auxilary_file_size = (unsigned long)file_size.QuadPart;

			if (got_file_size)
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

	match_assert(THIS_FILE, 385, m_auxilary_bytes_read<m_auxilary_file_size);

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

	match_assert(THIS_FILE, 404, m_auxilary_bytes_written<m_auxilary_file_size);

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

	match_assert(THIS_FILE, 485, out_file_error);

	*out_file_error = _saved_game_file_error_none;

	switch (m_state)
	{
	case _update_state_create_saved_game:
		if (create_saved_game())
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
	match_assert(THIS_FILE, 578, out_full_path);

	if (m_title_data)
	{
		out_full_path->set_char(NON_ROAMABLE_TITLE_DATA_PATH);
	}
	else if (m_autosave)
	{
		*out_full_path = c_static_wchar_string<256>(m_save_file.directory_path.get_string());
		out_full_path->append(L"\\");
		out_full_path->append(m_save_file.display_name);
	}
	else
	{
		get_saved_game_full_path(m_save_file.directory_path, m_save_file.type, out_full_path);
	}
}

__declspec(noinline) c_saved_game_metadata_updater *get_metadata_updater_pointer(s_saved_game_io_completion *completion)
{
	match_assert(THIS_FILE, 608, completion);

	return (c_saved_game_metadata_updater *)completion->full_path;
}
