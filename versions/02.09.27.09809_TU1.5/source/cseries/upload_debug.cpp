/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "cseries/upload_debug.h"
#include "cseries/xbox_minidump.h"
#include "data_mining/data_mining.h"
#include "debug/menu/debug_menu_main.h"
#include "game/game.h"
#include "game/game_options.h"
#include "input/input.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/main.h"
#include "memory/static_arrays.h"
#include "networking/tools/network_debug_dump.h"
#include "networking/tools/telnet_console.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "saved_games/game_state.h"
#include "tag_files/files.h"
#include "zlib/zip.h"

#include <stdarg.h>
#include <string.h>

/* ---------- constants */

#define ROOT_DIRECTORY "d:\\"

enum
{
	k_maximum_upload_files = 64,
	k_maximum_bug_log_files = 20,
	k_maximum_bug_name_length = 128,
	k_crash_text_end_count = 2
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\main\\source\\cseries\\upload_debug.cpp"

/* ---------- types */

struct s_upload_debug_datum
{
	long (*init_proc)(long maximum_file_count, s_file_reference *out_file_list);
	void (*cleanup_proc)(void);
};

struct s_crash_text
{
	terminal_gets_state input_state;
	short end_count;
	char buffer[1024];
	bool upload_in_progress;
	bool upload_completed;
};

struct _g_upload_debug_globals
{
	bool volatile archive_upload_in_progress;
	bool volatile archive_upload_complete;
	long volatile current_count;
	long volatile total_count;
};

struct _g_bug_creation_globals
{
	bool bug_upload_in_progress;
	bool bug_creation_pending;
	bool include_minidump;
	char bug_name[k_maximum_bug_name_length];
	long auto_bug_index;
};

/* ---------- prototypes */

static void upload_debug_update_callback(long current_count, long total_count);
static void upload_debug_completion_callback(void *discard);
static void create_and_upload_bug_files_internal(char const *bug_name, bool include_minidump);
static void upload_bug_zip_file(char const *bug_name, c_static_string<128> *bug_folder_path);
static void build_bug_zip_file_name(char const *bug_name, c_static_string<128> *bug_folder_path, c_static_string<128> *bug_zip_out);
static void bug_zip_file_upload_callback(void *discard);
static bool create_zip_from_files_in_bug_folder(char const *bug_name, c_static_string<128> *bug_folder_path);
static bool bug_add_file_to_zip(zipFile zf, s_file_reference *file);
static void create_bug_files(char const *bug_name, c_static_string<128> *bug_folder_path, bool include_minidump);
static void create_bug_minidump(char const *bug_name, c_static_string<128> *bug_folder_path);
static void create_bug_screenshot(c_static_string<128> *bug_folder_path);
static void create_bug_core_file(char const *bug_name, c_static_string<128> *bug_folder_path);
static void create_bug_logs(c_static_string<128> *bug_folder_path);
static void create_bug_camera_location(c_static_string<128> *bug_folder_path);
static bool create_bug_folder(char const *bug_name, c_static_string<128> *bug_folder_path);
static void build_bug_folder_path_by_bug_name(char const *bug_name, c_static_string<128> *bug_path_out);

/* ---------- globals */

char const *k_root_test_folder = "d:\\test\\bugs\\";
char const *k_crash_text_prompt = "\r\n\r\nAvoid Big Brother! Type what you were doing!(ENTER twice to submit):\r\n";
char const *k_crash_text_submitting = "uploading report to server...  ";
char const *k_crash_text_done = "done!";
char const *k_crash_text_out_file = "d:\\crash_user_input.txt";
char const *k_crash_file_archive = "d:\\crash_file_archive.zip";

s_upload_debug_datum g_upload_debug_table[] =
{
	{ upload_error_file_start, upload_error_file_complete },
	{ upload_minidump_start, upload_minidump_complete },
	{ upload_screenshot_start, upload_screenshot_complete },
#ifdef DEBUG
	{ upload_heap_dump_start, upload_heap_dump_complete },
	{ game_state_upload_debug_init, game_state_upload_debug_cleanup },
#endif
	{ data_mine_upload_debug_init, data_mine_upload_debug_cleanup }
};

s_crash_text g_crash_text;
_g_upload_debug_globals g_upload_debug_globals;
bool suppress_upload_debug = false;
_g_bug_creation_globals g_bug_creation_globals;

/* ---------- code */

bool upload_debug_start(void)
{
	g_upload_debug_globals.archive_upload_complete = false;
	g_upload_debug_globals.archive_upload_in_progress = false;

	if (!suppress_upload_debug)
	{
		create_session_description();
		errors_close_and_restrict_streaming();

		if (upload_debug_create_archive())
		{
			g_upload_debug_globals.archive_upload_in_progress = true;
			g_upload_debug_globals.current_count = 0;
			g_upload_debug_globals.total_count = 100;
			progress_new("uploading crash files");
			progress_update(0, 1);
			netdebug_upload_file(NULL, k_crash_file_archive, upload_debug_update_callback, upload_debug_completion_callback, NULL);
		}
		else
		{
			upload_debug_completion_callback(NULL);
		}

		errors_allow_streaming();
	}

	return g_upload_debug_globals.archive_upload_in_progress;
}

static void upload_debug_update_callback(long current_count, long total_count)
{
	g_upload_debug_globals.current_count = current_count;
	g_upload_debug_globals.total_count = total_count;
}

static void upload_debug_completion_callback(void *discard)
{
	char *message = "### automation crash upload completed";

	g_upload_debug_globals.archive_upload_in_progress = false;
	g_upload_debug_globals.archive_upload_complete = true;
	progress_done();
	telnet_console_print(message);

	for (long table_index = 0; table_index < NUMBEROF(g_upload_debug_table); table_index++)
	{
		s_upload_debug_datum const *upload_datum = &g_upload_debug_table[table_index];

		upload_datum->cleanup_proc();
	}
}

bool upload_debug_complete(void)
{
	return !g_upload_debug_globals.archive_upload_in_progress && g_upload_debug_globals.archive_upload_complete == true;
}

bool upload_debug_get_output(char *buffer, long buffer_length)
{
	bool success = true;

	if (buffer != NULL && buffer_length != 0)
	{
		*buffer = '\0';

		if (g_upload_debug_globals.archive_upload_complete)
		{
			csnzappendf(buffer, buffer_length, "\r\nuploading files to server, please wait... done (safe to reboot)");
		}
		else
		{
			csnzappendf(buffer, buffer_length, "\r\nuploading files to server, please wait... %i %%",
				(long)(g_upload_debug_globals.total_count == 0
					? 0.0f
					: (real)g_upload_debug_globals.current_count / (real)g_upload_debug_globals.total_count * 100.0f));
		}
	}

	return success;
}

bool upload_debug_create_archive(void)
{
	bool success = false;
	zipFile zf = NULL;
	int zip_error = 0;
	unsigned long const k_zip_write_buffer_size = 10240;
	s_file_reference zip_file_reference;

	file_reference_create_from_path(&zip_file_reference, k_crash_file_archive, false);
	if (file_exists(&zip_file_reference))
	{
		file_delete(&zip_file_reference);
	}

	zf = zipOpen(k_crash_file_archive, 0);
	if (zf == NULL)
	{
		error(_error_silent, "failed to open zip archive for writing");
		goto done;
	}

	for (long table_index = 0; table_index < NUMBEROF(g_upload_debug_table); table_index++)
	{
		s_file_reference debug_file_list[k_maximum_upload_files];
		s_upload_debug_datum const *upload_datum = &g_upload_debug_table[table_index];
		long file_count = upload_datum->init_proc(NUMBEROF(debug_file_list), debug_file_list);

		match_assert(THIS_FILE, 319, file_count<=NUMBEROF(debug_file_list));

		for (long file_index = 0; file_index < file_count; file_index++)
		{
			if (file_exists(&debug_file_list[file_index]))
			{
				zip_fileinfo zfi = { 0 };
				unsigned long file_open_error = 0;
				unsigned long file_size = 0;
				long compression_setting = Z_BEST_SPEED;
				byte file_buffer[k_zip_write_buffer_size];
				char file_name[256];

				file_reference_get_fullpath(&debug_file_list[file_index], file_name);
				success = file_open(&debug_file_list[file_index], FLAG(_permission_read_bit), &file_open_error);
				if (!success)
				{
					error(_error_silent, "failed to open file %s to write to zip", file_name);
					continue;
				}

				zip_error = zipOpenNewFileInZip(zf, file_name, &zfi, NULL, 0, NULL, 0, NULL, Z_DEFLATED, compression_setting);
				if (zip_error != ZIP_OK)
				{
					error(_error_silent, "failed to open new zip file in archive for writing");
					goto done;
				}

				file_get_size(&debug_file_list[file_index], &file_size);
				while (file_size > 0)
				{
					unsigned long bytes_read = file_size >= k_zip_write_buffer_size ? k_zip_write_buffer_size : file_size;

					if (!file_read(&debug_file_list[file_index], bytes_read, true, file_buffer))
					{
						error(_error_silent, "failed to read from file");
						goto done;
					}

					zip_error = zipWriteInFileInZip(zf, file_buffer, bytes_read);
					if (zip_error != ZIP_OK)
					{
						error(_error_silent, "failed to write to zip file in archive");
						goto done;
					}

					file_size -= bytes_read;
				}

				zip_error = zipCloseFileInZip(zf);
				if (zip_error != ZIP_OK)
				{
					error(_error_silent, "failed to close zip file in archive");
					goto done;
				}

				/* debug_file_list[file_index] stays open */
			}
		}
	}

	zip_error = zipClose(zf, NULL);
	if (zip_error != ZIP_OK)
	{
		error(_error_silent, "filed to close zip archive");
		goto done;
	}

	success = true;

done:
	return success;
}

void crash_text_buffer_upload_callback(void *discard)
{
	g_crash_text.upload_completed = true;
}

bool write_crash_text_buffer_to_disk(void)
{
	s_file_reference out_file_reference;
	bool success = false;
	unsigned long file_open_error = 0;

	file_reference_create_from_path(&out_file_reference, k_crash_text_out_file, false);
	success = file_create(&out_file_reference);
	if (!success)
	{
		error(_error_silent, "failed to create destination file for user crash input");
	}

	success = success && file_open(&out_file_reference, FLAG(_permission_write_bit), &file_open_error);
	if (!success)
	{
		error(_error_silent, "cannot open the destination file for writing user crash input");
	}

	g_crash_text.buffer[NUMBEROF(g_crash_text.buffer) - 1] = '\0';
	file_write(&out_file_reference, strlen_debug(g_crash_text.buffer), g_crash_text.buffer);
	file_close(&out_file_reference);

	return success;
}

void upload_crash_text_buffer(void)
{
	g_crash_text.upload_in_progress = true;
	netdebug_upload_file(NULL, k_crash_text_out_file, NULL, crash_text_buffer_upload_callback, NULL);
}

long upload_screenshot_start(long maximum_file_count, s_file_reference *out_file_list)
{
	match_assert(THIS_FILE, 459, maximum_file_count>=1);

	file_reference_create_from_path(out_file_list, k_screenshot_file, false);

	return 1;
}

void upload_screenshot_complete(void)
{
}

c_minidump_stream::c_minidump_stream(char const *stream_file_name)
{
	m_memory_block_count = 0;
	m_reading_from_stream = true;
	m_current_memory_block_index = 0;
	m_current_memory_block_size = 0;
	m_current_memory_block = NULL;

	if (stream_file_name != NULL && file_reference_create_from_path(&m_stream_file_reference, stream_file_name, false))
	{
		m_file_reference_initialized = open_stream_for_reading();
		if (!m_file_reference_initialized)
		{
			m_memory_block_count = 0;
			m_current_memory_block_index = 0;
			m_current_memory_block_size = 0;
			m_current_memory_block = NULL;
		}
	}
}

c_minidump_stream::c_minidump_stream(char const *stream_file_name, long memory_block_count)
{
	m_memory_block_count = 0;
	m_reading_from_stream = false;
	m_current_memory_block_index = 0;
	m_current_memory_block_size = 0;
	m_current_memory_block = NULL;

	if (stream_file_name != NULL && memory_block_count > 0 && file_reference_create_from_path(&m_stream_file_reference, stream_file_name, false))
	{
		m_memory_block_count = memory_block_count;
		m_file_reference_initialized = open_stream_for_writing();
		if (!m_file_reference_initialized)
		{
			m_memory_block_count = 0;
			m_current_memory_block_index = 0;
			m_current_memory_block_size = 0;
			m_current_memory_block = NULL;
		}
	}
}

c_minidump_stream::~c_minidump_stream()
{
	if (m_current_memory_block != NULL)
	{
		match_free(THIS_FILE, 537, m_current_memory_block);
		m_current_memory_block = NULL;
	}

	if (m_file_reference_initialized)
	{
		file_close(&m_stream_file_reference);
	}
}

bool c_minidump_stream::open_stream_for_reading()
{
	bool success = false;

	if (file_exists(&m_stream_file_reference))
	{
		unsigned long file_open_error = 0;

		success = file_open(&m_stream_file_reference, FLAG(_permission_read_bit), &file_open_error) && read_stream_header();
	}

	return success;
}

bool c_minidump_stream::open_stream_for_writing()
{
	bool success = false;

	if (file_exists(&m_stream_file_reference))
	{
		file_delete(&m_stream_file_reference);
	}

	if (file_create(&m_stream_file_reference))
	{
		unsigned long file_open_error = 0;

		success = file_open(&m_stream_file_reference, FLAG(_permission_write_bit), &file_open_error) && write_stream_header();
	}

	return success;
}

bool c_minidump_stream::write_stream_header()
{
	bool success = false;

	success = file_write(&m_stream_file_reference, sizeof(m_memory_block_count), &m_memory_block_count);

	return success;
}

bool c_minidump_stream::read_stream_header()
{
	bool success = false;

	success = file_read(&m_stream_file_reference, sizeof(m_memory_block_count), false, &m_memory_block_count);

	return success;
}

void c_minidump_stream::write_memory_block_to_stream(void const *address, long block_size)
{
	if (address != NULL && block_size > 0 && m_file_reference_initialized && m_current_memory_block_index < m_memory_block_count)
	{
		__int64 address64 = (__int64)address;

		file_write(&m_stream_file_reference, sizeof(block_size), &block_size);
		file_write(&m_stream_file_reference, sizeof(address64), &address64);
		file_write(&m_stream_file_reference, block_size, address);
		m_current_memory_block_index++;
	}
}

long c_minidump_stream::get_memory_block_count()
{
	return m_memory_block_count;
}

void *c_minidump_stream::read_memory_from_stream(long *memory_block_size_out, __int64 *address_out)
{
	if (m_current_memory_block != NULL)
	{
		match_free(THIS_FILE, 641, m_current_memory_block);
		m_current_memory_block = NULL;
	}

	if (m_file_reference_initialized && memory_block_size_out != NULL && address_out != NULL && m_current_memory_block_index < m_memory_block_count)
	{
		*memory_block_size_out = 0;
		*address_out = 0;
		file_read(&m_stream_file_reference, sizeof(m_current_memory_block_size), true, &m_current_memory_block_size);
		file_read(&m_stream_file_reference, sizeof(m_current_address), true, &m_current_address);

		if (m_current_memory_block_size > 0)
		{
			m_current_memory_block = match_malloc(THIS_FILE, 658, m_current_memory_block_size);
			if (m_current_memory_block == NULL)
			{
				m_current_memory_block = NULL;
			}
			else
			{
				file_read(&m_stream_file_reference, m_current_memory_block_size, true, m_current_memory_block);
				*memory_block_size_out = m_current_memory_block_size;
				*address_out = m_current_address;
				m_current_memory_block_index++;
			}
		}
	}

	return m_current_memory_block;
}

long crash_user_input_get_offset(long line_index, long *out_line_index, char const *buffer, long buffer_length)
{
	long offset = 0;

	if (buffer != NULL && buffer_length > 0 && out_line_index != NULL)
	{
		long current_line_index = 0;

		while (offset < buffer_length && buffer[offset] != '\0' && current_line_index < line_index)
		{
			if (buffer[offset] == '\n')
			{
				current_line_index++;
			}

			offset++;
		}

		*out_line_index = current_line_index;
	}

	return offset;
}

void create_and_upload_bug_files_auto_name(bool include_minidump)
{
	c_static_string<128> bug_name;
	char const *mission_segment = data_mine_get_mission_segment();

	if (game_in_progress() && game_options_get()->map_id != NONE)
	{
		bug_name.print("%d", game_options_get()->map_id);
	}
	else
	{
		bug_name.set("NONE");
	}

	if (mission_segment != NULL)
	{
		bug_name.append_print("@%s", mission_segment);
	}
	else
	{
		bug_name.append("@NONE");
	}

	bug_name.append_print("@%d", g_bug_creation_globals.auto_bug_index);
	g_bug_creation_globals.auto_bug_index++;

	debug_menu_close();

	if (include_minidump)
	{
		create_and_upload_bug_files(bug_name.get_string());
	}
	else
	{
		create_and_upload_bug_files_no_minidump(bug_name.get_string());
	}
}

void create_and_upload_bug_files(char const *bug_name)
{
	if (g_bug_creation_globals.bug_upload_in_progress)
	{
		console_printf("bug upload in progress, can't upload new bug");
	}
	else if (g_bug_creation_globals.bug_creation_pending)
	{
		console_printf("bug creation pending, can't upload new bug");
	}
	else
	{
		g_bug_creation_globals.bug_creation_pending = true;
		g_bug_creation_globals.include_minidump = true;
		csstrnzcpy(g_bug_creation_globals.bug_name, bug_name, sizeof(g_bug_creation_globals.bug_name));
		main_save_core_name(bug_name);
	}
}

void create_and_upload_bug_files_no_minidump(char const *bug_name)
{
	if (g_bug_creation_globals.bug_upload_in_progress)
	{
		console_printf("bug upload in progress, can't upload new bug");
	}
	else if (g_bug_creation_globals.bug_creation_pending)
	{
		console_printf("bug creation pending, can't upload new bug");
	}
	else
	{
		g_bug_creation_globals.bug_creation_pending = true;
		g_bug_creation_globals.include_minidump = false;
		csstrnzcpy(g_bug_creation_globals.bug_name, bug_name, sizeof(g_bug_creation_globals.bug_name));
		main_save_core_name(bug_name);
	}
}

void bug_notify_core_creation(char const *core_name, bool success)
{
	if (g_bug_creation_globals.bug_creation_pending &&
		strncmp_debug(g_bug_creation_globals.bug_name, core_name, sizeof(g_bug_creation_globals.bug_name)) == 0)
	{
		match_assert(THIS_FILE, 810, !g_bug_creation_globals.bug_upload_in_progress);

		if (success)
		{
			create_and_upload_bug_files_internal(g_bug_creation_globals.bug_name, g_bug_creation_globals.include_minidump);
		}
		else
		{
			console_printf("core creation failed, not uploading bug files");
		}

		g_bug_creation_globals.bug_creation_pending = false;
	}
}

void crash_user_input_update(char *buffer, long buffer_length, long *line_index)
{
	static bool initialized = false;

	if (!initialized)
	{
		terminal_gets_begin(&g_crash_text.input_state);
		g_crash_text.input_state.result[0] = '\0';
		g_crash_text.buffer[0] = '\0';
		g_crash_text.upload_in_progress = false;
		g_crash_text.upload_completed = false;
		initialized = true;
	}

	if (buffer != NULL && buffer_length > 0)
	{
		if (g_crash_text.upload_in_progress)
		{
			csstrnzcat(buffer, k_crash_text_prompt, buffer_length);
			csstrnzcat(buffer, g_crash_text.buffer, buffer_length);
			csstrnzcat(buffer, k_crash_text_submitting, buffer_length);
			if (g_crash_text.upload_completed)
			{
				csstrnzcat(buffer, k_crash_text_done, buffer_length);
			}
		}
		else
		{
			for (long key_index = 0; key_index < g_crash_text.input_state.key_count; key_index++)
			{
				key_stroke const *key = &g_crash_text.input_state.keys[key_index];

				match_assert(THIS_FILE, 867, key->key_code!=NONE);

				switch (key->key_code)
				{
				case _key_return:
				case _keypad_enter:
					csstrnzcat(g_crash_text.buffer, g_crash_text.input_state.result, sizeof(g_crash_text.buffer));
					csstrnzcat(g_crash_text.buffer, "\r\n", sizeof(g_crash_text.buffer));
					g_crash_text.input_state.result[0] = '\0';
					g_crash_text.end_count++;
					break;
				case _key_down_arrow:
					(*line_index)++;
					break;
				case _key_up_arrow:
					(*line_index)--;
					break;
				default:
					if (g_crash_text.end_count > 0)
					{
						g_crash_text.end_count--;
					}
					break;
				}

				if (g_crash_text.end_count >= k_crash_text_end_count)
				{
					break;
				}
			}

			if (g_crash_text.end_count >= k_crash_text_end_count)
			{
				write_crash_text_buffer_to_disk();
				upload_crash_text_buffer();
			}
			else
			{
				csstrnzcat(buffer, k_crash_text_prompt, buffer_length);
				csstrnzcat(buffer, g_crash_text.buffer, buffer_length);
				csstrnzcat(buffer, g_crash_text.input_state.result, buffer_length);
			}
		}
	}
}

static void create_and_upload_bug_files_internal(char const *bug_name, bool include_minidump)
{
	c_static_string<128> bug_folder_path;

	match_assert(THIS_FILE, 1056, bug_name);
	match_assert(THIS_FILE, 1057, g_bug_creation_globals.bug_creation_pending);
	match_assert(THIS_FILE, 1058, !g_bug_creation_globals.bug_upload_in_progress);

	if (!create_bug_folder(bug_name, &bug_folder_path))
	{
		error(_error_silent, "failed to create bug folder, not uploading bug files");
	}
	else
	{
		bool success = false;

		create_bug_files(bug_name, &bug_folder_path, include_minidump);
		success = create_zip_from_files_in_bug_folder(bug_name, &bug_folder_path);
		if (!success)
		{
			console_printf("failed to create bug zip file for uploading");
		}
		else
		{
			upload_bug_zip_file(bug_name, &bug_folder_path);
		}
	}
}

static void upload_bug_zip_file(char const *bug_name, c_static_string<128> *bug_folder_path)
{
	c_static_string<128> bug_zip_file_name;

	build_bug_zip_file_name(bug_name, bug_folder_path, &bug_zip_file_name);
	g_bug_creation_globals.bug_upload_in_progress = true;
	netdebug_upload_file(NULL, bug_zip_file_name.get_string(), NULL, bug_zip_file_upload_callback, NULL);
}

static void build_bug_zip_file_name(char const *bug_name, c_static_string<128> *bug_folder_path, c_static_string<128> *bug_zip_out)
{
	match_assert(THIS_FILE, 1088, bug_name);
	match_assert(THIS_FILE, 1089, bug_folder_path);
	match_assert(THIS_FILE, 1090, bug_zip_out);

	bug_zip_out->print("%s\\bug_%s.zip", bug_folder_path->get_string(), bug_name);
}

static void bug_zip_file_upload_callback(void *discard)
{
	g_bug_creation_globals.bug_upload_in_progress = false;
	console_printf("bug uploaded to debug server");
}

static bool create_zip_from_files_in_bug_folder(char const *bug_name, c_static_string<128> *bug_folder_path)
{
	s_file_reference files[k_maximum_upload_files];
	s_file_reference directory_reference;
	long file_count = 0;
	bool success = false;

	match_assert(THIS_FILE, 1218, bug_folder_path);
	match_assert(THIS_FILE, 1219, bug_name);

	file_reference_create_from_path(&directory_reference, bug_folder_path->get_string(), true);
	file_count = find_files(0, &directory_reference, NUMBEROF(files), files);
	if (file_count > 0)
	{
		zipFile zf = NULL;
		int zip_error = 0;
		c_static_string<128> bug_zip_file_name;

		build_bug_zip_file_name(bug_name, bug_folder_path, &bug_zip_file_name);
		zf = zipOpen(bug_zip_file_name.get_string(), 0);
		if (zf != NULL)
		{
			for (long file_index = 0; file_index < file_count; file_index++)
			{
				bug_add_file_to_zip(zf, &files[file_index]);
			}
		}

		zip_error = zipClose(zf, NULL);
		if (zip_error != ZIP_OK)
		{
			error(_error_silent, "filed to close zip archive");
		}
		else
		{
			success = true;
		}
	}

	return success;
}

static bool bug_add_file_to_zip(zipFile zf, s_file_reference *file)
{
	bool success = false;
	unsigned long const k_zip_write_buffer_size = 10240;
	zip_fileinfo zfi = { 0 };
	unsigned long file_open_error = 0;
	unsigned long file_size = 0;
	int zip_error = 0;
	byte file_buffer[k_zip_write_buffer_size];
	char file_name[256];

	match_assert(THIS_FILE, 1110, zf);
	match_assert(THIS_FILE, 1111, file);

	file_reference_get_filename(file, file_name);
	success = file_open(file, FLAG(_permission_read_bit), &file_open_error);
	if (!success)
	{
		error(_error_silent, "failed to open file to write to zip");
		file_close(file);
		goto done;
	}

	zip_error = zipOpenNewFileInZip(zf, file_name, &zfi, NULL, 0, NULL, 0, NULL, Z_DEFLATED, Z_BEST_SPEED);
	if (zip_error != ZIP_OK)
	{
		error(_error_silent, "failed to open new zip file in archive for writing");
		file_close(file);
		goto done;
	}

	file_get_size(file, &file_size);
	while (file_size > 0)
	{
		unsigned long bytes_read = file_size >= k_zip_write_buffer_size ? k_zip_write_buffer_size : file_size;

		if (!file_read(file, bytes_read, true, file_buffer))
		{
			error(_error_silent, "failed to read from file");
			goto done;
		}

		zip_error = zipWriteInFileInZip(zf, file_buffer, bytes_read);
		if (zip_error != ZIP_OK)
		{
			error(_error_silent, "failed to write to zip file in archive");
			file_close(file);
			goto done;
		}

		file_size -= bytes_read;
	}

	zip_error = zipCloseFileInZip(zf);
	if (zip_error != ZIP_OK)
	{
		error(_error_silent, "failed to close zip file in archive");
		file_close(file);
		goto done;
	}

	file_close(file);
	success = true;

done:
	return success;
}

static void create_bug_files(char const *bug_name, c_static_string<128> *bug_folder_path, bool include_minidump)
{
	match_assert(THIS_FILE, 1262, bug_folder_path);

	if (include_minidump)
	{
		create_bug_minidump(bug_name, bug_folder_path);
	}

	create_bug_screenshot(bug_folder_path);
	create_bug_core_file(bug_name, bug_folder_path);
	create_bug_logs(bug_folder_path);
	create_bug_camera_location(bug_folder_path);
}

static void create_bug_minidump(char const *bug_name, c_static_string<128> *bug_folder_path)
{
	c_static_string<256> minidump_name;
	c_static_string<256> memory_stream_name;

	match_assert(THIS_FILE, 935, bug_name);
	match_assert(THIS_FILE, 936, bug_folder_path);

	minidump_name.print("%s\\%s_minidump.dmp", bug_folder_path->get_string(), bug_name);
	memory_stream_name.print("%s\\%s_memory_stream.stream", bug_folder_path->get_string(), bug_name);
	minidump_now(minidump_name.get_string(), memory_stream_name.get_string());
}

static void create_bug_screenshot(c_static_string<128> *bug_folder_path)
{
	c_static_string<256> screenshot_file_name;

	match_assert(THIS_FILE, 951, bug_folder_path);

	screenshot_file_name.print("%s\\bug_screenshot.bmp", bug_folder_path->get_string());
	rasterizer_dump_target_to_bmp_file_safe(_rasterizer_target_display, screenshot_file_name.get_string());
}

static void create_bug_core_file(char const *bug_name, c_static_string<128> *bug_folder_path)
{
	c_static_string<256> bug_file_path;
	game_options options = { 0 };
	s_file_reference core_file_reference;

	match_assert(THIS_FILE, 969, bug_name);
	match_assert(THIS_FILE, 970, bug_folder_path);

	if (game_state_get_game_options_from_core(bug_name, &options))
	{
		s_file_reference bug_core_file_reference;

		bug_file_path.print("%s\\core_info_user_%s.txt", bug_folder_path->get_string(), bug_name);
		create_file_from_buffer(bug_file_path.get_string(), options.scenario_path);

		game_state_get_core_file_reference(bug_name, &core_file_reference);
		bug_file_path.print("%s\\%s.bin", bug_folder_path->get_string(), bug_name);
		file_reference_create_from_path(&bug_core_file_reference, bug_file_path.get_string(), false);
		file_copy_to(&core_file_reference, &bug_core_file_reference, true);
	}
	else
	{
		console_printf("bug core looks invalid, you may want to upload another bug");
	}
}

static void create_bug_logs(c_static_string<128> *bug_folder_path)
{
	s_file_reference log_files[k_maximum_bug_log_files] = { 0 };
	long file_count = 0;
	c_static_string<256> bug_file_path;

	match_assert(THIS_FILE, 1000, bug_folder_path);

	errors_close_and_restrict_streaming();

	file_count = upload_error_file_start(NUMBEROF(log_files), log_files);
	if (file_count > 0)
	{
		s_file_reference bug_log_file_reference;

		for (long file_index = 0; file_index < file_count; file_index++)
		{
			char log_name[256] = { 0 };

			file_reference_get_name(&log_files[file_index], FLAG(_name_filename_bit) | FLAG(_name_extension_bit), log_name);
			bug_file_path.print("%s\\%s", bug_folder_path->get_string(), log_name);
			file_reference_create_from_path(&bug_log_file_reference, bug_file_path.get_string(), false);
			file_copy_to(&log_files[file_index], &bug_log_file_reference, true);
		}
	}

	errors_allow_streaming();
}

static void create_bug_camera_location(c_static_string<128> *bug_folder_path)
{
	c_static_string<128> camera_name;
	char const *root_position = strstr(bug_folder_path->get_string(), ROOT_DIRECTORY);

	if (root_position != NULL)
	{
		camera_name.set(root_position + strlen_debug(ROOT_DIRECTORY));
		camera_name.append("\\bug_now_debug_camera");
		director_save_camera_named(camera_name.get_string());
	}
}

static bool create_bug_folder(char const *bug_name, c_static_string<128> *bug_folder_path)
{
	bool success = false;
	s_file_reference directory_reference;

	match_assert(THIS_FILE, 1283, bug_name);
	match_assert(THIS_FILE, 1284, bug_folder_path);

	build_bug_folder_path_by_bug_name(bug_name, bug_folder_path);
	file_reference_create_from_path(&directory_reference, bug_folder_path->get_string(), true);
	file_create_parent_directories_if_not_present(&directory_reference);
	directory_create_or_delete_contents(bug_folder_path->get_string());
	if (file_exists(&directory_reference))
	{
		success = true;
	}

	return success;
}

static void build_bug_folder_path_by_bug_name(char const *bug_name, c_static_string<128> *bug_path_out)
{
	match_assert(THIS_FILE, 920, bug_name);
	match_assert(THIS_FILE, 921, bug_path_out);

	bug_path_out->print("%s%s", k_root_test_folder, bug_name);
}
