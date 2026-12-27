/* ---------- headers */

#ifdef SAPIEN_BUILD
#include "sapien/stdafx.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/scenario_save.h"
#include "main/console.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"
#else
#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "wtl/atlmisc.h"
#include "tag_files/files.h"
#endif
#include "cseries/file_change_watch.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	/* A renamed file gives two entries: its old name and its new one. */
	k_file_change_buffer_size = 2 * (sizeof(FILE_NOTIFY_INFORMATION) + MAX_PATH * sizeof(wchar_t))
};

/* ---------- types */

typedef BOOL (__stdcall *read_directory_changes_proc)(HANDLE directory, void *buffer, unsigned long buffer_size, BOOL watch_subtree, unsigned long notify_filter, unsigned long *bytes_returned, OVERLAPPED *overlapped, void (__stdcall *completion_routine)(unsigned long error_code, unsigned long bytes_transferred, OVERLAPPED *overlapped));

#ifndef SAPIEN_BUILD
class file_change_watch_datum
{
public:
	file_change_watch_datum(file_reference const *directory, HANDLE directory_handle, HANDLE event);

	void reset_watch(void);
	bool wait_for_change(bool wait) const;

	file_reference m_directory;
	OVERLAPPED m_overlapped;
	HANDLE m_event;
	HANDLE m_directory_handle;
	unsigned char m_buffer[k_file_change_buffer_size];
};
#endif // !SAPIEN_BUILD

#ifdef SAPIEN_BUILD

/* ---------- prototypes */

bool path_to_name_and_group(char const *path, WTL::CString &name, tag_group const **group);

unsigned long tag_checksum(long tag_index);
bool tag_file_checksum(unsigned long group_tag, char const *name, unsigned long *out_checksum);
long tag_reload(unsigned long group_tag, char const *name, bool *is_part_of_scenario);

#endif // SAPIEN_BUILD

/* ---------- globals */

unsigned char file_change_buffer[k_file_change_buffer_size];
HANDLE tags_directory;
HANDLE file_change_event;
OVERLAPPED file_change_overlapped;
read_directory_changes_proc ReadDirectoryChangesWFunc;

#ifndef SAPIEN_BUILD
static HANDLE console_input;

/* ---------- inline code */

inline file_change_watch_datum::file_change_watch_datum(file_reference const *directory, HANDLE directory_handle, HANDLE event)
{
	m_event = event;
	m_directory_handle = directory_handle;
	file_reference_copy(&m_directory, directory);
	reset_watch();
}

inline void file_change_watch_datum::reset_watch(void)
{
	csmemset(m_buffer, 0, sizeof(m_buffer));
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));
	ResetEvent(m_event);
	m_overlapped.hEvent = m_event;
	ReadDirectoryChangesWFunc(m_directory_handle, m_buffer, sizeof(m_buffer), TRUE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE, NULL, &m_overlapped, NULL);
}

/* A key in the console ends the wait as well. */
inline bool file_change_watch_datum::wait_for_change(bool wait) const
{
	HANDLE handles[2];

	handles[0] = m_overlapped.hEvent;
	handles[1] = console_input;

	return WaitForMultipleObjects(NUMBEROF(handles), handles, FALSE, wait ? INFINITE : 0) == WAIT_OBJECT_0;
}
#endif // !SAPIEN_BUILD

/* ---------- code */

void file_change_watch_initialize(void)
{
	/* Windows 98 does not have the function */
	HMODULE module = LoadLibrary("Kernel32.dll");

	if (module != INVALID_HANDLE_VALUE)
	{
		ReadDirectoryChangesWFunc = (read_directory_changes_proc)GetProcAddress(module, "ReadDirectoryChangesW");
		FreeLibrary(module);

		if (ReadDirectoryChangesWFunc)
		{
			file_change_event = CreateEvent(NULL, TRUE, FALSE, NULL);
			tags_directory = CreateFile("tags", FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
			csmemset(&file_change_overlapped, 0, sizeof(file_change_overlapped));
			file_change_overlapped.hEvent = file_change_event;
			ReadDirectoryChangesWFunc(tags_directory, file_change_buffer, sizeof(file_change_buffer), TRUE, FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_LAST_WRITE, NULL, &file_change_overlapped, NULL);
		}

#ifndef SAPIEN_BUILD
		console_input = CreateFile("CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
#endif // !SAPIEN_BUILD
	}
}

void file_change_watch_dispose(void)
{
	CloseHandle(file_change_event);
	CloseHandle(tags_directory);
}

#ifdef SAPIEN_BUILD

bool path_to_name_and_group(char const *path, WTL::CString &name, tag_group const **group)
{
	name = path;

	int extension = name.ReverseFind('.');

	if (extension != -1)
	{
		*group = tags_interface::find_tag_group(name.Right(name.GetLength() - extension - 1));
		name = name.Left(extension);

		return *group != NULL;
	}

	return false;
}

void file_change_watch_update(bool *scenario_changed, bool *resources_saved)
{
	if (scenario_changed)
	{
		*scenario_changed = false;
	}

	if (ReadDirectoryChangesWFunc)
	{
		unsigned long bytes_transferred;
		bool any_reloaded = false;

		while (GetOverlappedResult(tags_directory, &file_change_overlapped, &bytes_transferred, FALSE))
		{
			ResetEvent(file_change_event);

			FILE_NOTIFY_INFORMATION *information = (FILE_NOTIFY_INFORMATION *)file_change_buffer;
			unsigned long next_offset = 0;
			bool saved = false;

			do
			{
				information = (FILE_NOTIFY_INFORMATION *)((unsigned char *)information + next_offset);
				next_offset = information->NextEntryOffset;

				wchar_t wide_name[MAX_PATH + 1];
				unsigned long length = MIN(MAX_PATH, information->FileNameLength / sizeof(wchar_t));

				wcsncpy(wide_name, information->FileName, length);
				wide_name[length] = 0;

				WTL::CString path(wide_name);

				if (information->Action == FILE_ACTION_MODIFIED)
				{
					WTL::CString name;
					tag_group const *group;

					if (path_to_name_and_group(path, name, &group) && tag_loaded_exact(group->group_tag, name) != NONE)
					{
						bool reload = true;
						bool is_part_of_scenario;
						long tag_index = tag_loaded_exact(group->group_tag, name);

						if (tag_is_scenario_resource(tag_index))
						{
							unsigned long checksum;

							if (tag_file_exists(group->group_tag, name) &&
								tag_file_checksum(group->group_tag, name, &checksum) &&
								(tag_read_only(tag_index) != tag_file_read_only(group->group_tag, name) || checksum != tag_checksum(tag_index)))
							{
								if (!saved)
								{
									editor_save_scenario_resources(global_scenario_index, false, false);
									*resources_saved = true;
									saved = true;
								}

								*scenario_changed = true;
							}
							else
							{
								reload = false;
							}
						}

						name.MakeLower();

						if (reload && tag_reload(group->group_tag, name, &is_part_of_scenario) != NONE)
						{
							any_reloaded = true;
							console_printf("'%s.%s' reloaded", (char const *)name, group->name);
						}

						if (is_part_of_scenario && group->group_tag == STRUCTURE_BSP_TAG && scenario_changed)
						{
							*scenario_changed = is_part_of_scenario;
						}
					}
				}
			}
			while (next_offset);

			file_change_overlapped.hEvent = file_change_event;
			ReadDirectoryChangesWFunc(tags_directory, file_change_buffer, sizeof(file_change_buffer), TRUE, FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_LAST_WRITE, NULL, &file_change_overlapped, NULL);
		}

		if (any_reloaded)
		{
			global_editor_facade->reset_views(false);
		}
	}
}

#else

unsigned long file_change_watch_create(file_reference const *directory)
{
	unsigned long watch = NONE;

	if (ReadDirectoryChangesWFunc && file_exists(directory))
	{
		char name[MAX_PATH + 1];
		HANDLE directory_handle;
		HANDLE event;

		file_reference_get_name(directory, FLAG(_name_directory_bit), name);
		directory_handle = CreateFile(name, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
		event = CreateEvent(NULL, TRUE, FALSE, NULL);

		if (directory_handle != INVALID_HANDLE_VALUE && event != INVALID_HANDLE_VALUE)
		{
			watch = (unsigned long)new file_change_watch_datum(directory, directory_handle, event);
		}
		else
		{
			CloseHandle(directory_handle);
			CloseHandle(event);
		}
	}

	return watch;
}

void file_change_watch_delete(unsigned long watch)
{
	file_change_watch_datum *datum = (file_change_watch_datum *)watch;

	if (datum)
	{
		CloseHandle(datum->m_directory_handle);
		CloseHandle(datum->m_event);
		delete datum;
	}
}

void file_change_watch_do_work(unsigned long watch, file_change_callback callback, void *context, bool wait, bool *enter_pressed)
{
	file_change_watch_datum *datum = (file_change_watch_datum *)watch;

	if (datum->wait_for_change(wait))
	{
		FILE_NOTIFY_INFORMATION *information = (FILE_NOTIFY_INFORMATION *)datum->m_buffer;
		unsigned long next_offset = 0;

		do
		{
			information = (FILE_NOTIFY_INFORMATION *)((unsigned char *)information + next_offset);
			next_offset = information->NextEntryOffset;

			wchar_t wide_name[MAX_PATH + 1];
			unsigned long length = MIN(MAX_PATH, information->FileNameLength / sizeof(wchar_t));

			wcsncpy(wide_name, information->FileName, length);
			wide_name[length] = 0;

			WTL::CString name(wide_name);
			file_change_type type = _file_change_type_none;

			switch (information->Action)
			{
			case FILE_ACTION_ADDED:
				type = _file_change_type_added;
				break;
			case FILE_ACTION_REMOVED:
				type = _file_change_type_removed;
				break;
			case FILE_ACTION_MODIFIED:
				type = _file_change_type_modified;
				break;
			case FILE_ACTION_RENAMED_OLD_NAME:
				type = _file_change_type_renamed_from;
				break;
			case FILE_ACTION_RENAMED_NEW_NAME:
				type = _file_change_type_renamed_to;
				break;
			}

			if (type != _file_change_type_none)
			{
				file_reference file;

				file_reference_copy(&file, &datum->m_directory);
				file_reference_set_name(&file, name);

				if (file_exists(&file))
				{
					callback(context, type, &file);
				}
			}
		}
		while (next_offset);

		datum->reset_watch();
	}

	if (enter_pressed && wait)
	{
		INPUT_RECORD input;
		unsigned long count;

		if (PeekConsoleInput(console_input, &input, 1, &count) && count == 1 &&
			ReadConsoleInput(console_input, &input, 1, &count) && input.EventType == KEY_EVENT && input.Event.KeyEvent.bKeyDown)
		{
			*enter_pressed = input.Event.KeyEvent.wVirtualKeyCode == VK_RETURN;
		}
	}
}

#endif // SAPIEN_BUILD
