#ifndef __SAVED_GAME_FILES_ASYNC_WINDOWS_H__
#define __SAVED_GAME_FILES_ASYNC_WINDOWS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "saved_games/saved_game_files.h"

/* ---------- constants */

enum e_saved_game_metadata_title_parameter
{
	_saved_game_metadata_title = 0
};

/* ---------- forward declarations */

enum e_async_completion;
struct s_async_task;

/* ---------- classes */

class c_saved_game_metadata_updater
{
public:
	c_saved_game_metadata_updater(e_saved_game_metadata_title_parameter title);
	c_saved_game_metadata_updater(long saved_game_file_index, s_enumerated_saved_game_file const *original_save_file);
	c_saved_game_metadata_updater(long saved_game_file_index, s_enumerated_saved_game_file const *original_save_file, wchar_t const *new_display_name, c_static_array<unsigned char, 131072> *auxilary_buffer, bool volatile *done);

	bool update(e_saved_game_file_error *out_file_error);
	void get_full_file_path(c_static_string<256> *out_full_path);
#ifdef OPENH2_NATIVE
	/* port: a rejected submission has no worker to release the metadata lock. */
	void release_metadata_lock();

	/* port: keep the original until the desktop profile write finishes. */
	void finish_metadata_update(bool success);
#endif

private:
	enum e_update_state
	{
		_update_state_create_saved_game = 0,
		_update_state_create_auxilary_data,
		_update_state_read_auxilary_data,
		_update_state_write_auxilary_data,
		_update_state_update_metadata_image,
		_update_state_cleanup_old_save,
		_update_state_done
	};

#ifdef OPENH2_NATIVE
	/* port: open the verified campaign and its unpublished copy together. */
	bool begin_profile_rename(bool *out_start_auxilary_copy);
#endif
	bool create_saved_game();
	bool update_metadata_image();
	bool create_auxilary_data(bool *out_start_auxilary_copy);
	bool read_auxilary_data();
	bool write_auxilary_data();
	void cleanup_old_save(bool success);
	void cleanup_files();

	long m_saved_game_file_index;
	s_enumerated_saved_game_file m_save_file;
	c_static_wchar_string<17> m_new_display_name;
	c_static_string<20> m_original_directory_path;
	bool m_update_metadata;

	/* Nothing sets or reads this one. */
	bool m_unused;
	bool m_title_data;
	bool volatile *m_done;
	void *m_original_auxilary_file;
	void *m_new_auxilary_file;
	c_static_array<unsigned char, 131072> *m_auxilary_buffer;
	unsigned long m_auxilary_file_size;
	unsigned long m_auxilary_bytes_read;
	unsigned long m_auxilary_bytes_written;
	e_update_state m_state;
};

/* ---------- prototypes */

bool saved_game_async_queue_read(char const *full_path, void *buffer, long size, bool non_roamable, s_saved_game_io_completion *completion);
bool saved_game_async_queue_write(c_saved_game_metadata_updater *metadata_updater, void const *buffer, long size, bool non_roamable, s_saved_game_io_completion *completion);
bool saved_game_queue_callback(e_async_completion (*callback)(s_async_task *, void *, long), void *data, long data_size, bool volatile *done);
c_saved_game_metadata_updater *get_metadata_updater_pointer(s_saved_game_io_completion *completion);
bool saved_game_async_queue_auxilary_read(char const *full_path, void *header, long header_size, void *data, long data_size, bool non_roamable, s_saved_game_io_completion *completion);
bool saved_game_async_queue_auxilary_write(char const *full_path, void const *header, long header_size, void const *data, long data_size, bool non_roamable, s_saved_game_io_completion *completion);
bool saved_game_async_queue_title_read(void *buffer, long size, s_mini_saved_game_io_completion *completion);
bool saved_game_async_queue_title_write(void const *buffer, long size, s_mini_saved_game_io_completion *completion);

#endif // __SAVED_GAME_FILES_ASYNC_WINDOWS_H__
