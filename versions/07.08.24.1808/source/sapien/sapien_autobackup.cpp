/* ---------- headers */

#include "stdafx.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "main/main_game.h"
#include "sapien/editor.h"
#include "sapien/editor_save.h"
#include "sapien/ide_frame.h"
#include "sapien/sapien_autobackup.h"
#include "tag_files/tag_groups.h"

#include <time.h>
#include <vector>

/* The names of this file's functions are not in the program. */

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\architect\\sapien\\sapien_autobackup.cpp"

#define IDS_AUTOBACKUP_SAVING 282
#define IDS_AUTOBACKUP_SAVED 283
#define IDS_AUTOBACKUP_FAILED 284

enum
{
	k_maximum_path_length = 260,

	k_default_interval = 10,
	k_default_limit = 5,
	k_milliseconds_without_options = 10 * 60 * 1000
};

/* ---------- prototypes */

static void autobackup_thread(void);
static bool autobackup_load_options(void);
static void autobackup_delete_old_backups(void);

/* ---------- globals */

extern CMainFrame *main_frame;

/* see architect/sapien/sapien_loading_window.h */
extern bool main_map_load_thread_is_running;

static CRITICAL_SECTION autobackup_critical_section;
static bool autobackup_thread_stopping = false;
static s_sapien_autobackup_options *sapien_autobackup_options = NULL;
static HANDLE autobackup_thread_handle = NULL;
static DWORD autobackup_thread_id;

/* ---------- code */

/* Copies between strings of both widths. The length does not count towards a terminator: the last character of the destination is always 0. */
bool string_convert(char const *source, long length, char *destination, long size)
{
	if (length > size)
	{
		return false;
	}

	if (!source || !destination)
	{
		return false;
	}

	if (size <= 0)
	{
		return false;
	}

	if (length == 0)
	{
		if (size > 0)
		{
			*destination = 0;
		}

		return true;
	}

	if (!csstrnzcpy(destination, source, length))
	{
		destination[size - 1] = 0;

		return false;
	}

	destination[size - 1] = 0;

	return true;
}

bool string_convert(wchar_t const *source, long length, char *destination, long size)
{
	if (length > size)
	{
		return false;
	}

	if (!source || !destination)
	{
		return false;
	}

	if (length == 0)
	{
		if (size > 0)
		{
			*destination = 0;
		}

		return true;
	}

	if (!WideCharToMultiByte(CP_ACP, 0, source, length, destination, size, "X", NULL))
	{
		destination[size - 1] = 0;

		return false;
	}

	destination[size - 1] = 0;

	return true;
}

bool string_convert(char const *source, long length, wchar_t *destination, long size)
{
	if (length > size)
	{
		return false;
	}

	if (!source || !destination)
	{
		return false;
	}

	if (length == 0)
	{
		if (size > 0)
		{
			*destination = 0;
		}

		return true;
	}

	if (!MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, source, length, destination, size))
	{
		destination[size - 1] = 0;

		return false;
	}

	destination[size - 1] = 0;

	return true;
}

bool string_convert(wchar_t const *source, long length, wchar_t *destination, long size)
{
	if (length > size)
	{
		return false;
	}

	if (!source || !destination)
	{
		return false;
	}

	if (length == 0)
	{
		if (size > 0)
		{
			*destination = 0;
		}

		return true;
	}

	/* the result of wcscpy_s is 0 when it worked: a bug of the original */
	if (!wcscpy_s(destination, size, source))
	{
		destination[size - 1] = 0;

		return false;
	}

	destination[size - 1] = 0;

	return true;
}

bool string_convert(CStringA const &source, CStringA &destination)
{
	destination = source;

	return true;
}

bool string_convert(CStringA const &source, CStringW &destination)
{
	bool success = false;

	if (source == "")
	{
		destination = L"";

		return true;
	}

	long size = MultiByteToWideChar(CP_ACP, 0, source, source.GetLength(), NULL, 0) + 1;
	wchar_t *buffer = destination.GetBuffer(size);

	if (!buffer)
	{
		destination = L"";

		return false;
	}

	if (!MultiByteToWideChar(CP_ACP, 0, source, source.GetLength(), buffer, size))
	{
		success = false;
	}

	buffer[size - 1] = 0;
	destination.ReleaseBuffer(size);

	return success;
}

bool string_convert(CStringW const &source, CStringW &destination)
{
	destination = source;

	return true;
}

bool string_convert(CStringW const &source, CStringA &destination)
{
	bool success = true;

	if (source == L"")
	{
		destination = "";

		return true;
	}

	long size = WideCharToMultiByte(CP_ACP, 0, source, source.GetLength(), NULL, 0, NULL, NULL) + 1;
	char *buffer = destination.GetBuffer(size);

	if (!WideCharToMultiByte(CP_ACP, 0, source, source.GetLength(), buffer, size, "X", NULL))
	{
		success = false;
	}

	buffer[size - 1] = 0;
	destination.ReleaseBuffer(size);

	return success;
}

/* Saves the scenario under another name from time to time. */
static void autobackup_thread(void)
{
	match_line_base(68);
	s_sapien_autobackup_options *options = NULL;
	CStatusBarCtrl status_bar(main_frame->m_hWndStatusBar);
	CString autobackup_status;

	while (true)
	{
		options = sapien_autobackup_get_options();
		if (options && !autobackup_thread_stopping)
		{
			if (options->enable && main_game_globals.game_loaded_status == _game_loaded_status_map_loaded && !main_map_load_thread_is_running)
			{
				time_t timer;
				struct tm tm;

				time(&timer);
				localtime_s(&tm, &timer);

				CStringA timestamp;
				char backup_filename[k_maximum_path_length];

				asctime_s(timestamp.GetBuffer(k_maximum_path_length), k_maximum_path_length, &tm);
				timestamp.ReleaseBuffer();
				timestamp.TrimRight('\n');
				timestamp.Replace(':', '-');
				sprintf_s(backup_filename, k_maximum_path_length, "%s (Auto-Backup %s)", c_string_converter(options->path).get_utf8(), timestamp);

				BOOL loaded = autobackup_status.LoadString(IDS_AUTOBACKUP_SAVING);

				if (loaded)
				{
					autobackup_status += _T(" \"");
					autobackup_status += backup_filename;
					autobackup_status += _T(".scenario\"");
					status_bar.SetText(0, autobackup_status);
				}

				EnterCriticalSection(&autobackup_critical_section);
				if (tag_rename(editor_get_current_tag_index(), backup_filename))
				{
					char scenario_path_char[k_maximum_path_length];

					if (tag_save(editor_get_current_tag_index()))
					{
						loaded = autobackup_status.LoadString(IDS_AUTOBACKUP_SAVED);
						autobackup_delete_old_backups();
					}
					else
					{
						loaded = autobackup_status.LoadString(IDS_AUTOBACKUP_FAILED);
					}

					if (!WideCharToMultiByte(CP_UTF8, 0, editor_globals.options.scenario_path, -1, scenario_path_char, k_maximum_path_length, NULL, NULL))
					{
						match_assert(THIS_FILE, __LINE__Var + 68, false);
					}
					tag_rename(editor_get_current_tag_index(), scenario_path_char);
				}
				LeaveCriticalSection(&autobackup_critical_section);

				if (loaded)
				{
					autobackup_status += " \"";
					autobackup_status += backup_filename;
					autobackup_status += ".scenario\"";
					status_bar.SetText(0, autobackup_status);
				}
			}
			Sleep(options->interval * 60 * 1000);
		}
		else
		{
			Sleep(k_milliseconds_without_options);
		}
	}
}

bool sapien_autobackup_initialize(void)
{
	sapien_autobackup_options = new s_sapien_autobackup_options;
	if (!sapien_autobackup_options)
	{
		return false;
	}

	if (!autobackup_load_options())
	{
		::MessageBox(NULL, c_string_resource(2110).c_str(), c_string_resource(2111).c_str(), MB_OK);

		return false;
	}

	InitializeCriticalSection(&autobackup_critical_section);
	autobackup_thread_handle = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)autobackup_thread, NULL, 0, &autobackup_thread_id);
	if (!autobackup_thread_handle)
	{
		::MessageBox(NULL, c_string_resource(2112).c_str(), c_string_resource(2111).c_str(), MB_OK);

		return false;
	}

	return true;
}

bool sapien_autobackup_dispose(void)
{
	if (sapien_autobackup_options)
	{
		autobackup_thread_stopping = true;
		DeleteCriticalSection(&autobackup_critical_section);
		sapien_autobackup_save_options();
		if (sapien_autobackup_options->path)
		{
			delete[] sapien_autobackup_options->path;
		}
		delete sapien_autobackup_options;
		sapien_autobackup_options = NULL;

		return true;
	}

	return false;
}

/* Nothing calls it. */
bool sapien_autobackup_reset_options(void)
{
	s_sapien_autobackup_options *options = sapien_autobackup_get_options();

	if (options)
	{
		options->enable = true;
		options->use_path = true;
		options->interval = k_default_interval;
		options->use_limit = true;
		options->limit = k_default_limit;

		if (options->path)
		{
			CString ascii_path;

			architect_get_personal_directory(ascii_path.GetBuffer(k_maximum_path_length), k_maximum_path_length);
			ascii_path.ReleaseBuffer();
			csstrnzcpy(options->path, c_string_converter(ascii_path).get_wide(), k_maximum_path_length);
		}

		return true;
	}
	else
	{
		return false;
	}
}

bool sapien_autobackup_save_options(void)
{
	s_sapien_autobackup_options *options = sapien_autobackup_get_options();
	bool success = true;

	if (options)
	{
		success = success && editor_set_registry_data(L"autobackup_enable", options->enable);
		success = success && editor_set_registry_data(L"autobackup_use_path", options->use_path);
		success = success && editor_set_registry_string(L"autobackup_path", options->path);
		success = success && editor_set_registry_data(L"autobackup_interval", options->interval);
		success = success && editor_set_registry_data(L"autobackup_use_limit", options->use_limit);
		success = success && editor_set_registry_data(L"autobackup_limit", options->limit);
	}

	return success;
}

static bool autobackup_load_options(void)
{
	s_sapien_autobackup_options *options = sapien_autobackup_get_options();

	if (options)
	{
		if (!editor_get_registry_data(L"autobackup_enable", &options->enable))
		{
			options->enable = true;
		}
		if (!editor_get_registry_data(L"autobackup_use_path", &options->use_path))
		{
			options->use_path = true;
		}
		if (!editor_get_registry_data(L"autobackup_interval", &options->interval))
		{
			options->interval = k_default_interval;
		}
		if (!editor_get_registry_data(L"autobackup_use_limit", &options->use_limit))
		{
			options->use_limit = true;
		}
		if (!editor_get_registry_data(L"autobackup_limit", &options->limit))
		{
			options->limit = k_default_limit;
		}

		options->path = new wchar_t[k_maximum_path_length];
		if (options->use_path)
		{
			sapien_autobackup_reset_path();
		}
		else
		{
			int path_length = k_maximum_path_length;

			if (!editor_get_registry_string(L"autobackup_path", options->path, &path_length))
			{
				CString ascii_path;

				architect_get_personal_directory(ascii_path.GetBuffer(k_maximum_path_length), k_maximum_path_length);
				ascii_path.ReleaseBuffer();
				csstrnzcpy(options->path, c_string_converter(ascii_path).get_wide(), k_maximum_path_length);
			}
		}

		return true;
	}

	return false;
}

/* The path of the scenario that is open becomes that of the backups. */
void sapien_autobackup_reset_path(void)
{
	s_sapien_autobackup_options *options = sapien_autobackup_get_options();

	if (options && options->use_path)
	{
		CString ascii_string;

		wcscpy_s(ascii_string.GetBuffer(k_maximum_path_length), k_maximum_path_length, editor_globals.options.scenario_path);
		ascii_string.ReleaseBuffer();
		csstrnzcpy(options->path, c_string_converter(ascii_string).get_wide(), k_maximum_path_length);
	}
}

static void autobackup_delete_old_backups(void)
{
	match_line_base(380);
	s_sapien_autobackup_options *options = sapien_autobackup_get_options();

	if (options && options->enable && options->use_limit)
	{
		CString backup_pattern(options->path);

		backup_pattern += " (auto-backup *.scenario";

		CString search_path;
		char *dir_tag_save = new char[k_maximum_path_length];

		match_assert(THIS_FILE, __LINE__Var + 14, dir_tag_save);
		architect_get_root_directory(dir_tag_save, k_maximum_path_length);
		search_path = dir_tag_save;
		delete[] dir_tag_save;
		search_path += "\\tags\\" + backup_pattern;

		CString backup_path = search_path.Left(search_path.ReverseFind('\\') + 1);
		WIN32_FIND_DATA file_info;
		HANDLE find = FindFirstFile(search_path, &file_info);
		std::vector<CString> file_names;

		if (find != INVALID_HANDLE_VALUE)
		{
			file_names.push_back(file_info.cFileName);
			while (FindNextFile(find, &file_info))
			{
				file_names.push_back(file_info.cFileName);
			}
			FindClose(find);
		}

		if (file_names.size() > options->limit)
		{
			for (unsigned int file_index = 0; file_index < file_names.size() - options->limit; file_index++)
			{
				DeleteFile(backup_path + file_names[file_index]);
			}
		}
	}
}

s_sapien_autobackup_options *sapien_autobackup_get_options(void)
{
	match_line_base(435);

	match_assert(THIS_FILE, __LINE__Var + 1, sapien_autobackup_options);

	return sapien_autobackup_options;
}
