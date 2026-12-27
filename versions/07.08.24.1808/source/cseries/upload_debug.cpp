/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/cseries_windows_debug_pc.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "cseries/threads.h"
#endif
#include "cseries/upload_debug.h"
#ifndef TAG_BUILD
#include "cseries/xbox_minidump.h"
#include "interface/terminal.h"
#include "main/main.h"
#include "memory/static_arrays.h"
#include "networking/tools/network_debug_dump.h"
#include "tag_files/files.h"
#include "zlib/zip.h"

#include "cseries/system_headers.h"
#include <conio.h>
#include <process.h>
#include <string.h>

/* ---------- constants */

#define ROOT_DIRECTORY "d:\\"

enum
{
	k_maximum_upload_files = 64,
	k_maximum_bug_log_files = 20,
	k_maximum_bug_name_length = 128,
	k_crash_text_end_count = 2,
	k_crash_upload_file_count = 3
};

/* ---------- macros */

#define THIS_FILE "..\\cseries\\upload_debug.cpp"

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

/* the headers declare it only for Windows 2000 */
extern "C" WINBASEAPI HWND WINAPI GetConsoleWindow(void);

static void upload_debug_update_callback(long current_count, long total_count);
static void upload_debug_completion_callback(void *discard);
static void upload_crash_file_completion_callback(void *file_index);
static HWND find_application_window(void);
static HBITMAP create_window_bitmap(HWND window);
static bool write_window_to_bitmap(HWND window, HBITMAP bitmap);
static bool create_bitmap_info_header(HWND window, HBITMAP bitmap, BITMAPINFOHEADER *out_bitmap_info_header);
static bool write_window_bitmap_to_file(HWND window, char const *file_name, HBITMAP bitmap, HDC window_device_context);

/* ---------- globals */

char const *k_root_test_folder = "test\\bugs\\";
char const *k_crash_text_prompt = "\r\n\r\nAvoid Big Brother! Type what you were doing!(ENTER twice to submit):\r\n";
char const *k_crash_text_submitting = "uploading report to server...  ";
char const *k_crash_text_done = "done!";
char const *k_crash_file_archive = "crash_file_archive.zip";
char const *k_crash_text_out_file = "crash_user_input.txt";
char const *k_sapien_window_title = "Halo IDE";
char const *k_guerilla_window_title = "Guerilla";

s_upload_debug_datum g_upload_debug_table[] =
{
	{ upload_crash_related_files_start, upload_crash_related_files_complete },
	{ upload_error_file_start, upload_error_file_complete },
	{ upload_minidump_start, upload_minidump_complete },
	{ upload_screenshot_start, upload_screenshot_complete },
};

extern char const *k_netdebug_session_description_file_location;

char const *g_crash_upload_files[k_crash_upload_file_count] =
{
	k_netdebug_session_description_file_location,
	k_crash_file_archive,
	k_crash_text_out_file
};

s_crash_text g_crash_text;
_g_upload_debug_globals g_upload_debug_globals;
bool g_crash_upload_files_complete[k_crash_upload_file_count];
bool suppress_upload_debug = false;
_g_bug_creation_globals g_bug_creation_globals;
s_event_handle g_crash_upload_event = k_invalid_event_handle;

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
	g_upload_debug_globals.archive_upload_in_progress = false;
	g_upload_debug_globals.archive_upload_complete = true;
	progress_done();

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

		match_assert(THIS_FILE, 354, file_count<=NUMBEROF(debug_file_list));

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
	match_assert(THIS_FILE, 496, maximum_file_count>=1);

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
		match_free(THIS_FILE, 574, m_current_memory_block);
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
		match_free(THIS_FILE, 678, m_current_memory_block);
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
			m_current_memory_block = match_malloc(THIS_FILE, 695, m_current_memory_block_size);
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

				match_assert(THIS_FILE, 907, key->key_code!=NONE);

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

#endif

/* 2007 uploads no bugs: these four are empty. The tools have nothing else of this file. The names of the second and
   the third are those that 2004 has in this place. */

void create_and_upload_bug_files(char const *bug_name)
{
}

void create_and_upload_bug_files_no_minidump(char const *bug_name)
{
}

void create_and_upload_bug_files_auto_name(bool include_minidump)
{
}

void bug_notify_core_creation(char const *core_name, bool success)
{
}

#ifndef TAG_BUILD

bool upload_debug_create_crash_archive(void)
{
	errors_close_and_restrict_streaming();

	return upload_debug_create_archive();
}

void crash_user_input_prompt(void)
{
	if (debugging_dialogs_enabled())
	{
		char line[128];
		HWND console_window;
		size_t line_length;

		/* what _cgets wanted: the size of the buffer in its first byte. _cgets_s does not need it */
		line[0] = sizeof(line) - 1;

		AllocConsole();
		console_window = GetConsoleWindow();
		if (console_window)
		{
			SetForegroundWindow(console_window);
		}

		_cputs(k_crash_text_prompt);
		_cputs("\r\n");
		g_crash_text.buffer[0] = '\0';

		do
		{
			do
			{
				_cgets_s(line, sizeof(line) - 1, &line_length);
				csstrnzcat(g_crash_text.buffer, line, sizeof(g_crash_text.buffer));
				csstrnzcat(g_crash_text.buffer, "\r\n", sizeof(g_crash_text.buffer));
			} while (line_length != 0);
		} while (strlen(g_crash_text.buffer) == 0);

		write_crash_text_buffer_to_disk();
		FreeConsole();
	}
}

static void upload_crash_file_completion_callback(void *file_index)
{
	if ((long)file_index < k_crash_upload_file_count && !g_crash_upload_files_complete[(long)file_index])
	{
		long index;

		g_crash_upload_files_complete[(long)file_index] = true;

		for (index = 0; index < k_crash_upload_file_count; index++)
		{
			if (!g_crash_upload_files_complete[index])
			{
				return;
			}
		}
	}

	if (event_valid(g_crash_upload_event))
	{
		event_set(g_crash_upload_event);
	}
}

/* the command "upload-crash-files" of tool */
void upload_crash_files(char **arguments)
{
	g_crash_upload_event = event_create();
	csmemset(g_crash_upload_files_complete, 0, sizeof(g_crash_upload_files_complete));

	if (event_valid(g_crash_upload_event))
	{
		for (long file_index = 0; file_index < k_crash_upload_file_count; file_index++)
		{
			if (strcmp(g_crash_upload_files[file_index], k_crash_text_out_file) == 0 && !debugging_dialogs_enabled())
			{
				g_crash_upload_files_complete[file_index] = true;
			}
			else
			{
				netdebug_upload_file(NULL, g_crash_upload_files[file_index], NULL, upload_crash_file_completion_callback, (void *)file_index);
			}
		}
	}
	else
	{
		error(_error_silent, "could not create the synchronization event");
	}

	if (event_valid(g_crash_upload_event))
	{
		event_wait(g_crash_upload_event);
		event_dispose(g_crash_upload_event);
		g_crash_upload_event = k_invalid_event_handle;
	}
}

void upload_debug_launch_tool(void)
{
	bool success = false;
	char tool_path[512] = "";

	create_session_description();
	GetCurrentDirectoryA(sizeof(tool_path), tool_path);
	csnzappendf(tool_path, sizeof(tool_path), "\\tool.exe");

	if (tool_upload_spawning_enabled())
	{
		success = _spawnl(_P_DETACH, tool_path, tool_path, "upload-crash-files", NULL) == 0;
	}

	if (!success)
	{
		upload_crash_files(NULL);
	}
}

static HWND find_application_window(void)
{
	unsigned long window_process_id = 0;
	char window_title[1024] = "";
	unsigned long process_id = GetCurrentProcessId();
	HWND window = FindWindow(NULL, NULL);

	while (window != NULL)
	{
		if (GetParent(window) == NULL)
		{
			GetWindowThreadProcessId(window, &window_process_id);
			if (process_id == window_process_id)
			{
				GetWindowTextA(window, window_title, sizeof(window_title));
				if (strcmp(window_title, k_sapien_window_title) == 0 || strcmp(window_title, k_guerilla_window_title) == 0)
				{
					break;
				}
			}
		}

		window = GetWindow(window, GW_HWNDNEXT);
	}

	return window;
}

static HBITMAP create_window_bitmap(HWND window)
{
	HBITMAP bitmap = NULL;
	HDC window_device_context = NULL;
	RECT window_rectangle = { 0 };
	long width;
	long height;

	if (window == NULL)
	{
		error(_error_silent, "invalid parameter: window handle cannot be NULL");
		goto done;
	}

	window_device_context = GetWindowDC(window);
	if (window_device_context == NULL)
	{
		error(_error_silent, "could not get the window device context");
		goto done;
	}

	if (!GetWindowRect(window, &window_rectangle))
	{
		error(_error_silent, "could not get the window rectangle");
		goto done;
	}

	width = window_rectangle.right - window_rectangle.left;
	height = window_rectangle.bottom - window_rectangle.top;
	if (width <= 0 || height <= 0)
	{
		error(_error_silent, "invalid window width or height");
		goto done;
	}

	bitmap = CreateCompatibleBitmap(window_device_context, width, height);

done:
	if (window_device_context != NULL)
	{
		ReleaseDC(window, window_device_context);
	}

	return bitmap;
}

static bool write_window_to_bitmap(HWND window, HBITMAP bitmap)
{
	bool success = false;
	HDC window_device_context = NULL;
	HDC memory_device_context = NULL;
	RECT window_rectangle = { 0 };
	long width;
	long height;

	if (window == NULL)
	{
		error(_error_silent, "invalid parameter, window handle cannot be NULL");
		goto done;
	}

	if (bitmap == NULL)
	{
		error(_error_silent, "invalid parameter, handle to bitmap cannot be NULL");
		goto done;
	}

	window_device_context = GetWindowDC(window);
	if (window_device_context == NULL)
	{
		error(_error_silent, "could not get window device context for the window");
		goto done;
	}

	memory_device_context = CreateCompatibleDC(window_device_context);
	if (memory_device_context == NULL)
	{
		error(_error_silent, "could not create memory device context from window device context");
		goto done;
	}

	if (!GetWindowRect(window, &window_rectangle))
	{
		error(_error_silent, "could not get the window rectangle");
		goto done;
	}

	width = window_rectangle.right - window_rectangle.left;
	height = window_rectangle.bottom - window_rectangle.top;
	if (width <= 0 || height <= 0)
	{
		error(_error_silent, "invalid window width or height");
		goto done;
	}

	SelectObject(memory_device_context, bitmap);
	success = BitBlt(memory_device_context, 0, 0, width, height, window_device_context, 0, 0, SRCCOPY) == TRUE;

done:
	if (memory_device_context != NULL)
	{
		DeleteDC(memory_device_context);
	}

	if (window_device_context != NULL)
	{
		ReleaseDC(window, window_device_context);
	}

	return success;
}

static bool create_bitmap_info_header(HWND window, HBITMAP bitmap, BITMAPINFOHEADER *out_bitmap_info_header)
{
	bool success = false;
	BITMAP bitmap_object = { 0 };

	if (window == NULL)
	{
		error(_error_silent, "invalid parameter, window handle cannot be NULL");
	}
	else if (bitmap == NULL)
	{
		error(_error_silent, "invalid parameter, bitmap handle cannot be NULL");
	}
	else if (out_bitmap_info_header == NULL)
	{
		error(_error_silent, "invalid out parameter, out_bitmap_info_header cannot be NULL");
	}
	else if (!GetObject(bitmap, sizeof(bitmap_object), &bitmap_object))
	{
		error(_error_silent, "could not get the bitmap object from the bitmap handle");
	}
	else
	{
		word bit_count = bitmap_object.bmPlanes * bitmap_object.bmBitsPixel;

		if (bit_count == 24 || bit_count == 32)
		{
			csmemset(out_bitmap_info_header, 0, sizeof(*out_bitmap_info_header));
			out_bitmap_info_header->biSize = sizeof(*out_bitmap_info_header);
			out_bitmap_info_header->biWidth = bitmap_object.bmWidth;
			out_bitmap_info_header->biHeight = bitmap_object.bmHeight;
			out_bitmap_info_header->biPlanes = bitmap_object.bmPlanes;
			out_bitmap_info_header->biBitCount = bitmap_object.bmBitsPixel;
			out_bitmap_info_header->biCompression = BI_RGB;
			out_bitmap_info_header->biSizeImage = bit_count * bitmap_object.bmHeight * bitmap_object.bmWidth / 8;
			success = true;
		}
		else
		{
			error(_error_silent, "invalid bit depth used");
		}
	}

	return success;
}

static bool write_window_bitmap_to_file(HWND window, char const *file_name, HBITMAP bitmap, HDC window_device_context)
{
	bool success = false;
	BITMAPINFO bitmap_info = { 0 };
	BITMAPFILEHEADER bitmap_file_header = { 0 };
	s_file_reference file = { 0 };
	unsigned long file_open_error = 0;
	void *pixels = NULL;

	if (window == NULL)
	{
		error(_error_silent, "invalid parameter, window handle cannot be NULL");
		goto done;
	}

	if (file_name == NULL)
	{
		error(_error_silent, "invalid parameter, file_name cannot be NULL");
		goto done;
	}

	if (bitmap == NULL)
	{
		error(_error_silent, "invalid parameter, window bitmap handle cannot be NULL");
		goto done;
	}

	if (window_device_context == NULL)
	{
		error(_error_silent, "invalid parameter, window device context cannot be NULL");
		goto done;
	}

	if (!create_bitmap_info_header(window, bitmap, &bitmap_info.bmiHeader))
	{
		error(_error_silent, "could not create the bitmap info header");
		goto done;
	}

	pixels = match_malloc(THIS_FILE, 1941, bitmap_info.bmiHeader.biSizeImage);
	if (pixels == NULL)
	{
		error(_error_silent, "could not allocate memory for the bitmap");
		goto done;
	}

	csmemset(pixels, 0, bitmap_info.bmiHeader.biSizeImage);
	if (!GetDIBits(window_device_context, bitmap, 0, bitmap_info.bmiHeader.biHeight, pixels, &bitmap_info, DIB_RGB_COLORS))
	{
		error(_error_silent, "could not get the color array");
		goto done;
	}

	file_reference_create_from_path(&file, file_name, false);
	if (!file_create(&file))
	{
		error(_error_silent, "could not create bitmap file");
		goto done;
	}

	if (!file_open(&file, FLAG(_permission_write_bit), &file_open_error))
	{
		error(_error_silent, "could not open bitmap file");
		goto done;
	}

	bitmap_file_header.bfType = 'MB';
	bitmap_file_header.bfSize = sizeof(bitmap_file_header) + bitmap_info.bmiHeader.biSize + bitmap_info.bmiHeader.biSizeImage;
	bitmap_file_header.bfOffBits = sizeof(bitmap_file_header) + bitmap_info.bmiHeader.biSize;

	file_write(&file, sizeof(bitmap_file_header), &bitmap_file_header);
	file_write(&file, sizeof(bitmap_info), &bitmap_info);
	file_write(&file, bitmap_info.bmiHeader.biSizeImage, pixels);
	file_close(&file);
	success = true;

done:
	if (pixels != NULL)
	{
		match_free(THIS_FILE, 2004, pixels);
	}

	return success;
}

/* a picture of the window of sapien or guerilla */
bool write_application_window_to_file(char const *file_name)
{
	bool success = false;
	HWND window = NULL;
	HBITMAP bitmap = NULL;
	HDC window_device_context = NULL;
	s_file_reference file = { 0 };

	if (file_name == NULL)
	{
		error(_error_silent, "invalid parameter, file_name cannot be NULL");
		goto done;
	}

	file_reference_create_from_path(&file, file_name, false);
	if (file_exists(&file))
	{
		file_delete(&file);
	}

	window = find_application_window();
	if (window == NULL)
	{
		goto done;
	}

	bitmap = create_window_bitmap(window);
	if (bitmap == NULL)
	{
		error(_error_silent, "could not create a bitmap handle for the window");
		goto done;
	}

	if (!write_window_to_bitmap(window, bitmap))
	{
		error(_error_silent, "could not write window to bitmap");
		goto done;
	}

	window_device_context = GetWindowDC(window);
	if (window_device_context == NULL)
	{
		error(_error_silent, "could not get the device context for the window");
		goto done;
	}

	success = write_window_bitmap_to_file(window, file_name, bitmap, window_device_context);
	ReleaseDC(window, window_device_context);

done:
	if (bitmap != NULL)
	{
		DeleteObject(bitmap);
	}

	return success;
}

#endif
