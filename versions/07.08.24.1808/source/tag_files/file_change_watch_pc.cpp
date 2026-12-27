/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "memory/array.h"
#include "tag_files/file_change_watch.h"
#include "tag_files/files.h"

#include <atlstr.h>
#include <set>

#include "guerilla/ansi_string.h"

/* ---------- constants */

#define THIS_FILE "..\\tag_files\\file_change_watch_pc.cpp"
#define INVALID_FILE_CHANGE_MONITOR ((c_file_change_monitor *)NONE)

enum
{
	k_file_change_buffer_size = 64 * 1024,
	k_file_change_name_length = 260,
	k_file_change_timeout_milliseconds = 500
};

enum e_file_change_wait_result
{
	_file_change_wait_console_input = 0,
	_file_change_wait_change,
	_file_change_wait_timeout
};

/* the numbers of FILE_ACTION_ADDED and so on; the names are ours */
enum
{
	_file_change_action_unknown = 0,
	_file_change_action_added,
	_file_change_action_removed,
	_file_change_action_modified,
	_file_change_action_renamed_old_name,
	_file_change_action_renamed_new_name
};

/* ---------- types */

typedef BOOL (WINAPI *read_directory_changes_proc)(HANDLE directory, void *buffer, DWORD buffer_length, BOOL watch_subtree, DWORD notify_filter, DWORD *bytes_returned, OVERLAPPED *overlapped, LPOVERLAPPED_COMPLETION_ROUTINE completion_routine);

class c_file_change_monitor
{
public:
	c_file_change_monitor(DWORD filter, s_file_reference const *directory, HANDLE directory_handle, HANDLE event);
	~c_file_change_monitor();

	void start();
	s_file_reference const *get_directory() const;
	void const *get_changes();
	e_file_change_wait_result wait(bool wait_for_console, DWORD milliseconds);
	void add_file(CString name, s_file_reference const *file);
	void report_files(void *user_data, file_change_callback callback);

private:
	DWORD m_filter;
	s_file_reference m_directory;
	OVERLAPPED m_overlapped;
	HANDLE m_event;
	HANDLE m_directory_handle;
	byte m_buffer[k_file_change_buffer_size];
	array_template<s_file_reference> m_files;
	std::set<CString> m_file_names;
};

/* ---------- prototypes */

/* ---------- globals */

static HANDLE g_console_input;
static read_directory_changes_proc g_read_directory_changes;

/* ---------- code */

void file_change_monitor_initialize(void)
{
	g_read_directory_changes = (read_directory_changes_proc)get_library_procedure("Kernel32.dll", "ReadDirectoryChangesW");
	g_console_input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
}

void file_change_monitor_dispose(void)
{
	if (g_console_input != INVALID_HANDLE_VALUE)
	{
		CloseHandle(g_console_input);
	}

	g_console_input = INVALID_HANDLE_VALUE;
}

c_file_change_monitor *file_change_monitor_new(s_file_reference const *directory, bool names)
{
	c_file_change_monitor *monitor = INVALID_FILE_CHANGE_MONITOR;

	if (g_read_directory_changes && file_exists(directory))
	{
		char directory_name[k_file_change_name_length + 1];
		DWORD filter;
		HANDLE directory_handle;
		HANDLE event;

		file_reference_get_directory(directory, directory_name);
		filter = names ? FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE : FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_LAST_WRITE;
		directory_handle = CreateFileA(directory_name, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
		event = CreateEvent(NULL, TRUE, FALSE, NULL);

		if (directory_handle != INVALID_HANDLE_VALUE && event != INVALID_HANDLE_VALUE)
		{
			c_file_change_monitor *new_monitor = new c_file_change_monitor(filter, directory, directory_handle, event);

			monitor = new_monitor;
		}
		else
		{
			CloseHandle(directory_handle);
			CloseHandle(event);
		}
	}

	return monitor;
}

void file_change_monitor_delete(c_file_change_monitor *monitor)
{
	if (monitor != INVALID_FILE_CHANGE_MONITOR)
	{
		c_file_change_monitor *old_monitor = monitor;

		delete old_monitor;
	}
}

void file_change_monitor_update(c_file_change_monitor *monitor, file_change_callback callback, void *user_data, bool wait, bool *return_pressed)
{
	c_file_change_monitor *file_change_monitor = monitor;
	e_file_change_wait_result wait_result = file_change_monitor->wait(wait, k_file_change_timeout_milliseconds);

	switch (wait_result)
	{
	case _file_change_wait_change:
	{
		FILE_NOTIFY_INFORMATION *change = (FILE_NOTIFY_INFORMATION *)file_change_monitor->get_changes();
		DWORD offset = 0;

		do
		{
			long action;

			change = (FILE_NOTIFY_INFORMATION *)offset_pointer(change, offset);
			offset = change->NextEntryOffset;

			switch (change->Action)
			{
			case FILE_ACTION_ADDED:
				action = _file_change_action_added;
				break;
			case FILE_ACTION_REMOVED:
				action = _file_change_action_removed;
				break;
			case FILE_ACTION_MODIFIED:
				action = _file_change_action_modified;
				break;
			case FILE_ACTION_RENAMED_OLD_NAME:
				action = _file_change_action_renamed_old_name;
				break;
			case FILE_ACTION_RENAMED_NEW_NAME:
				action = _file_change_action_renamed_new_name;
				break;
			default:
				action = _file_change_action_unknown;
				break;
			}

			if (action != _file_change_action_unknown)
			{
				wchar_t temp_str[k_file_change_name_length + 1];
				long path_length = MIN(k_file_change_name_length, change->FileNameLength / sizeof(wchar_t));

				match_assert(THIS_FILE, 336, path_length > 0);
				wcsncpy_s(temp_str, change->FileName, path_length);

				CString file_name(temp_str);
				s_file_reference changed_file;

				file_name.MakeLower();
				file_reference_copy(&changed_file, file_change_monitor->get_directory());
				file_reference_set_name(&changed_file, c_ansi_string(file_name).c_str());

				if (file_exists(&changed_file))
				{
					file_change_monitor->add_file(file_name, &changed_file);
				}
			}
		} while (offset);

		file_change_monitor->start();
		break;
	}
	case _file_change_wait_timeout:
		file_change_monitor->report_files(user_data, callback);
		break;
	default:
		break;
	}

	if (return_pressed && wait)
	{
		INPUT_RECORD input_record;
		DWORD records_read;

		if (PeekConsoleInput(g_console_input, &input_record, 1, &records_read) &&
			records_read == 1 &&
			ReadConsoleInput(g_console_input, &input_record, 1, &records_read) &&
			input_record.EventType == KEY_EVENT &&
			input_record.Event.KeyEvent.bKeyDown)
		{
			*return_pressed = input_record.Event.KeyEvent.wVirtualKeyCode == VK_RETURN;
		}
	}
}

c_file_change_monitor::c_file_change_monitor(DWORD filter, s_file_reference const *directory, HANDLE directory_handle, HANDLE event) :
	m_filter(filter),
	m_event(event),
	m_directory_handle(directory_handle)
{
	file_reference_copy(&m_directory, directory);
	start();
}

c_file_change_monitor::~c_file_change_monitor()
{
	CloseHandle(m_directory_handle);
	CloseHandle(m_event);
}

void c_file_change_monitor::start()
{
	csmemset(m_buffer, 0, sizeof(m_buffer));
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));
	ResetEvent(m_event);
	m_overlapped.hEvent = m_event;

	g_read_directory_changes(m_directory_handle, m_buffer, sizeof(m_buffer), TRUE, m_filter, NULL, &m_overlapped, NULL);
}

s_file_reference const *c_file_change_monitor::get_directory() const
{
	return &m_directory;
}

void const *c_file_change_monitor::get_changes()
{
	DWORD bytes_transferred;

	GetOverlappedResult(m_directory_handle, &m_overlapped, &bytes_transferred, TRUE);

	return m_buffer;
}

e_file_change_wait_result c_file_change_monitor::wait(bool wait_for_console, DWORD milliseconds)
{
	e_file_change_wait_result result = _file_change_wait_timeout;
	DWORD wait_result = WAIT_TIMEOUT;

	if (wait_for_console)
	{
		HANDLE handles_to_wait_for[2] = { m_overlapped.hEvent, g_console_input };

		wait_result = WaitForMultipleObjects(NUMBEROF(handles_to_wait_for), handles_to_wait_for, FALSE, wait_for_console ? (m_files.size() ? milliseconds : INFINITE) : 0);
	}
	else
	{
		wait_result = WaitForSingleObject(m_overlapped.hEvent, 0);
	}

	switch (wait_result)
	{
	case WAIT_OBJECT_0:
		result = _file_change_wait_change;
		break;
	case WAIT_OBJECT_0 + 1:
		result = _file_change_wait_console_input;
		break;
	case WAIT_TIMEOUT:
		result = _file_change_wait_timeout;
		break;
	}

	return result;
}

void c_file_change_monitor::add_file(CString name, s_file_reference const *file)
{
	if (m_file_names.find(name) == m_file_names.end())
	{
		m_file_names.insert(name);
		m_files.new_element() = *file;
	}

	return;
}

void c_file_change_monitor::report_files(void *user_data, file_change_callback callback)
{
	for (long file_index = 0, file_count = m_files.size(); file_index < file_count; file_index++)
	{
		s_file_reference const *file = &m_files.element(file_index);

		if (file_exists(file))
		{
			callback(user_data, FILE_ACTION_MODIFIED, file);
		}
	}

	m_files.clear();
	m_file_names.clear();
}
