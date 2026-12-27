/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "cache/cache_files.h"
#include "memory/static_arrays.h"
#include "shell/shell_xbox.h"
#include "tag_files/file_change_watch.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_sync_host_target.h"
#include "tag_files/tag_files_sync_pc.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tool_files_windows.h"
#include "tool/xsync.h"

#include <windows.h>
#include <shlwapi.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\tag_files\\tag_files_sync_pc.cpp"

enum
{
	k_maximum_tracked_tags = 10000,
	k_maximum_xsync_targets = 32,
	k_xbox_sector_size_bits = 9,
	_file_change_modified = 3
};

/* ---------- types */

/* The names of the types and most functions of this file are inferred. */

struct s_changed_tag
{
	unsigned long group_tag;
	char name[256];
};

class c_changed_tag_iterator
{
public:
	virtual void reset() = 0;
	virtual bool next() = 0;
	virtual bool get(s_changed_tag *changed_tag) = 0;
};

/* the tags whose files have changed since the last time */
class c_changed_tags : public c_changed_tag_iterator
{
public:
	virtual void reset()
	{
		tag_iterator_new(&m_iterator, NONE);
	}

	virtual bool next()
	{
		while (tag_iterator_next(&m_iterator) != NONE && !m_changed.test(m_iterator.data_iterator.get_absolute_index()))
		{
		}

		return get_valid();
	}

	virtual bool get(s_changed_tag *changed_tag)
	{
		bool success = false;

		if (get_valid())
		{
			csstrnzcpy(changed_tag->name, tag_get_name(m_iterator.data_iterator.get_index()), sizeof(changed_tag->name));
			changed_tag->group_tag = tag_get_group_tag(m_iterator.data_iterator.get_index());
			success = true;
		}

		return success;
	}

	void clear()
	{
		m_changed.clear();
	}

	void mark_changed(long tag_index)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		if (PIN(absolute_index, 0, k_maximum_tracked_tags - 1) == absolute_index)
		{
			m_changed.set(absolute_index, true);
		}
	}

private:
	bool get_valid() const
	{
		long absolute_index = m_iterator.data_iterator.get_absolute_index();

		return PIN(absolute_index, 0, k_maximum_tracked_tags - 1) == absolute_index && m_changed.test(absolute_index);
	}

	tag_iterator m_iterator;
	c_static_flags<k_maximum_tracked_tags> m_changed;
};

struct s_tag_files_sync_globals
{
	c_file_change_monitor *file_change_monitor;
	c_changed_tags changed_tags;
};

/* the xbox itself */
class c_xbox_sync_target : public c_sync_target
{
public:
	virtual bool copy_file_to(char const *local_path, char const *remote_path, bool only_if_modified);
	virtual bool copy_file_from(char const *remote_path, char const *local_path);
	virtual bool copy_directory_to(char const *local_path, char const *remote_path, bool recursive, bool only_if_modified);
	virtual bool delete_file(char const *remote_path);
	virtual bool rename_file(char const *old_remote_path, char const *new_remote_path);
	virtual bool file_exists(char const *remote_path);
	virtual bool create_file(char const *remote_path, unsigned long size, bool overwrite, bool always_set_size);
	virtual bool write_file(char const *remote_path, unsigned long offset, void const *buffer, unsigned long size);
	virtual bool read_file(char const *remote_path, unsigned long offset, void *buffer, unsigned long size, unsigned long *out_size_read);
};

/* copies nothing, only counts what would be copied */
class c_counting_sync_target : public c_sync_target
{
public:
	c_counting_sync_target() :
		m_total_size_on_disk(0),
		m_total_size(0),
		m_cache_size(0),
		m_file_count(0)
	{
	}

	~c_counting_sync_target()
	{
		if (m_file_count > 0 || m_cache_size > 0 || m_total_size_on_disk > 0)
		{
			error(_error_silent, "total scattered files: %d (%I64d bytes) (%u cached bytes)", m_file_count, m_total_size_on_disk, m_cache_size);
		}
	}

	virtual bool copy_file_to(char const *local_path, char const *remote_path, bool only_if_modified);
	virtual bool copy_file_from(char const *remote_path, char const *local_path);
	virtual bool copy_directory_to(char const *local_path, char const *remote_path, bool recursive, bool only_if_modified);
	virtual bool delete_file(char const *remote_path);
	virtual bool rename_file(char const *old_remote_path, char const *new_remote_path);
	virtual bool file_exists(char const *remote_path);
	virtual bool create_file(char const *remote_path, unsigned long size, bool overwrite, bool always_set_size);
	virtual bool write_file(char const *remote_path, unsigned long offset, void const *buffer, unsigned long size);
	virtual bool read_file(char const *remote_path, unsigned long offset, void *buffer, unsigned long size, unsigned long *out_size_read);

private:
	__int64 m_total_size_on_disk;
	__int64 m_total_size;
	unsigned long m_cache_size;
	long m_file_count;
};

/* ---------- prototypes */

void tag_files_sync_platform_initialize(void);
void tag_files_sync_platform_dispose(void);
void tag_files_sync_platform_idle(void);
bool tag_files_sync_platform_tags_changed(void);
void tag_files_sync_platform_begin(void);
/* blam.exe has this function here. Nothing calls it and no map names it: name and parameters are unknown. */
void tag_files_sync_platform_unknown0(void)
{
}

c_changed_tag_iterator *tag_files_sync_platform_iterator_new(void);
void tag_files_sync_platform_iterator_delete(c_changed_tag_iterator *iterator);
void tag_files_sync_platform_end(void);
bool tag_files_sync_disabled(void);
bool xbox_sync_files(s_xbox_sync_file const *files, long file_count, bool cache_targets);
void xbox_set_root_directory(char const *root_directory);
unsigned long tag_checksum(long tag_index);

static void tag_file_changed(void *context, long action, s_file_reference const *file);
static HANDLE xsync_mutex_new(void);
static long xsync_read_targets(char const *file_name, char *target_names, long maximum_count, long maximum_length);
static long xsync_get_targets(bool cache_targets, char *target_names, long maximum_count, long maximum_length);
static bool xsync(unsigned long flags, sync_file_index_builder *index_builder, s_xbox_sync_file const *files, long file_count);

/* ---------- globals */

static char const *g_xsync_targets_file_name = "xsync-to.txt";
static char const *g_cache_xsync_targets_file_name = "prefs\\cache_xsync.txt";
static s_tag_files_sync_globals g_tag_files_sync_globals;

/* ---------- code */

void tag_files_sync_platform_initialize(
	void)
{
	s_file_reference directory;

	file_change_monitor_initialize();
	g_tag_files_sync_globals.changed_tags.clear();
	file_reference_create_from_path(&directory, tag_files_get_root_directory_path(), true);
	g_tag_files_sync_globals.file_change_monitor = file_change_monitor_new(&directory, false);
}

void tag_files_sync_platform_dispose(
	void)
{
	file_change_monitor_delete(g_tag_files_sync_globals.file_change_monitor);
	file_change_monitor_dispose();
}

void tag_files_sync_platform_idle(
	void)
{
}

bool tag_files_sync_platform_tags_changed(
	void)
{
	bool changed = false;

	file_change_monitor_update(g_tag_files_sync_globals.file_change_monitor, tag_file_changed, &changed, false, NULL);

	return changed;
}

void tag_files_sync_platform_begin(
	void)
{
}

c_changed_tag_iterator *tag_files_sync_platform_iterator_new(
	void)
{
	g_tag_files_sync_globals.changed_tags.reset();

	return &g_tag_files_sync_globals.changed_tags;
}

void tag_files_sync_platform_iterator_delete(
	c_changed_tag_iterator *iterator)
{
}

void tag_files_sync_platform_end(
	void)
{
	g_tag_files_sync_globals.changed_tags.clear();
}

static void tag_file_changed(
	void *context,
	long action,
	s_file_reference const *file)
{
	match_assert(THIS_FILE, 183, context);

	if (action == _file_change_modified)
	{
		char extension[256];

		file_reference_get_name(file, FLAG(_name_extension_bit), extension);
		csstrnlwr(extension, sizeof(extension));

		unsigned long group_tag = group_name_to_group_tag(extension);

		if (group_tag != NONE)
		{
			char const *root_directory = tag_files_get_root_directory_path();
			long root_directory_length = strlen(root_directory);
			char path[256];

			file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), path);
			csstrnlwr(path, sizeof(path));
			if (strstr(path, root_directory) == path && path[root_directory_length] == '\\')
			{
				char const *name = &path[root_directory_length + 1];
				long tag_index = tag_loaded(group_tag, name);
				unsigned long checksum;

				if (tag_index != NONE && tag_file_checksum(group_tag, name, &checksum))
				{
					if (tag_read_only(tag_index) != tag_file_read_only(group_tag, name) || checksum != tag_checksum(tag_index))
					{
						g_tag_files_sync_globals.changed_tags.mark_changed(tag_index);
						*(bool *)context = true;
					}
				}
			}
		}
	}
}

void tag_files_sync_get_xbox_directory(
	char *directory,
	long maximum_length)
{
	FILE *file = fopen("prefs\\xsync.txt", "r");

	csstrnzcpy(directory, "", maximum_length);
	if (file)
	{
		char line[256];

		if (fgets(line, sizeof(line), file))
		{
			sscanf(line, "%s", directory);
		}
		fclose(file);
	}
	if (!strlen(directory))
	{
		csstrnzcpy(directory, "halo2", maximum_length);
	}
}

bool tag_files_sync_ignore_tag(
	unsigned long group_tag,
	char const *name)
{
	return strchr(name, '$') ||
		(csstrnicmp(name, "temp_scenario", 13) == 0 && (name[13] == '\\' || name[13] == '/'));
}

bool tag_files_sync_disabled(
	void)
{
	s_file_reference file;

	return file_exists(file_reference_create_from_path(&file, g_xsync_targets_file_name, false));
}

static HANDLE xsync_mutex_new(
	void)
{
	s_file_reference tag_directory;
	char tag_path[256];
	char name[MAX_PATH];

	tag_file_get_file_reference(&tag_directory, NONE, NULL);
	file_reference_get_fullpath(&tag_directory, tag_path);
	GetCurrentDirectoryA(sizeof(name), name);
	PathAppendA(name, tag_path);

	/* the name of a mutex must not contain a backslash */
	for (char *separator = strchr(name, '\\'); separator; separator = strchr(separator, '\\'))
	{
		*separator = '/';
	}
	csstrnlwr(name, sizeof(name));

	return CreateMutexA(NULL, FALSE, name);
}

static long xsync_read_targets(
	char const *file_name,
	char *target_names,
	long maximum_count,
	long maximum_length)
{
	FILE *file = fopen(file_name, "r");
	long target_count = 0;

	if (file)
	{
		char line[256];

		while (fgets(line, sizeof(line), file))
		{
			char target_name[256];

			if (target_count < maximum_count && sscanf(line, "%s", target_name) > 0)
			{
				csstrnzcpy(target_names + target_count * maximum_length, target_name, maximum_length);
				target_count++;
			}
		}
		fclose(file);
	}

	return target_count;
}

static long xsync_get_targets(
	bool cache_targets,
	char *target_names,
	long maximum_count,
	long maximum_length)
{
	long target_count = 0;

	if (cache_targets)
	{
		target_count = xsync_read_targets(g_cache_xsync_targets_file_name, target_names, maximum_count, maximum_length);
	}
	if (!target_count)
	{
		target_count = xsync_read_targets(g_xsync_targets_file_name, target_names, maximum_count, maximum_length);
	}

	return target_count;
}

static bool xsync(
	unsigned long flags,
	sync_file_index_builder *index_builder,
	s_xbox_sync_file const *files,
	long file_count)
{
	bool success = false;
	unsigned long wait_result;
	HANDLE system_xsync_mutex = xsync_mutex_new();

	match_assert(THIS_FILE, 590, system_xsync_mutex);

	if (shell_has_console_window())
	{
		progress_new("Synchronizing xsync (press Enter to safely terminate xsync)");

		HANDLE console_input = GetStdHandle(STD_INPUT_HANDLE);

		while (true)
		{
			HANDLE handles[2] = { system_xsync_mutex, console_input };

			wait_result = WaitForMultipleObjects(NUMBEROF(handles), handles, FALSE, INFINITE);
			if (wait_result == WAIT_OBJECT_0 || wait_result == WAIT_ABANDONED_0)
			{
				break;
			}

			INPUT_RECORD input;
			DWORD event_count;

			if (PeekConsoleInputA(console_input, &input, 1, &event_count) && event_count == 1 &&
				ReadConsoleInputA(console_input, &input, 1, &event_count) &&
				input.EventType == KEY_EVENT &&
				input.Event.KeyEvent.bKeyDown &&
				input.Event.KeyEvent.wVirtualKeyCode == VK_RETURN)
			{
				break;
			}
		}
	}
	else
	{
		progress_new("Synchronizing xsync");
		wait_result = WaitForSingleObject(system_xsync_mutex, INFINITE);
	}
	progress_done();

	bool acquired = wait_result == WAIT_OBJECT_0 || wait_result == WAIT_ABANDONED_0;
	bool cancelled = wait_result == WAIT_OBJECT_0 + 1;

	if (acquired)
	{
		bool target_results[k_maximum_xsync_targets];
		char target_names[k_maximum_xsync_targets][256];

		success = true;

		long target_count = xsync_get_targets(TEST_BIT(flags, _tag_files_sync_cache_targets_bit), target_names[0], k_maximum_xsync_targets, sizeof(target_names[0]));
		long target_index = 0;

		do
		{
			char const *target_name = target_count > 0 ? target_names[target_index] : NULL;
			bool target_success;

			xbox_terminate_connection();
			if (xbox_initialize_connection(target_name))
			{
				char system_name[32];
				char index_path[256];
				char target_directory[256];

				if (!target_name)
				{
					target_name = xbox_get_target_system_name(system_name, sizeof(system_name)) ? system_name : NULL;
				}
				if (!target_count)
				{
					csstrnzcpy(index_path, "bin\\tag_file_index_3.dat", sizeof(index_path));
				}
				else
				{
					csnzprintf(index_path, sizeof(index_path), "bin\\%s_tag_file_index_3.dat", target_name);
				}

				tag_files_sync_get_xbox_directory(target_directory, sizeof(target_directory));
				xbox_set_root_directory(target_directory);

				c_xbox_sync_target xbox_target;
				c_counting_sync_target counting_target;

				target_success = tag_files_sync_to_target(
					flags,
					index_path,
					index_builder,
					files,
					file_count,
					target_name,
					target_directory,
					TEST_BIT(flags, _tag_files_sync_custom_bit) ? (c_sync_target *)&counting_target : (c_sync_target *)&xbox_target);
			}
			else
			{
				error(_error_silent, "### COULDN'T ESTABLISH CONNECTION TO XBOX:");
				if (target_name)
				{
					error(_error_silent, " %s", target_name);
				}
				target_success = false;
			}

			if (target_count > 0)
			{
				target_results[target_index] = target_success;
			}
			target_index++;
			if (!target_success)
			{
				success = false;
			}
		}
		while (target_index < target_count);

		if (target_count > 0)
		{
			for (target_index = 0; target_index < target_count; target_index++)
			{
				printf("xsync to %s: %s\n", target_names[target_index], target_results[target_index] ? "SUCCESS" : "FAILED");
			}
		}

		xbox_terminate_connection();
		ReleaseMutex(system_xsync_mutex);
	}
	else if (!cancelled)
	{
		error(_error_silent, "xsync failed");
		error(_error_delayed, "failed to acquire xsync mutex!!!");
	}

	CloseHandle(system_xsync_mutex);

	return success;
}

void tag_files_sync(
	unsigned long flags)
{
	xsync(flags, NULL, NULL, 0);
}

void tag_files_sync_custom(
	unsigned long flags,
	sync_file_index_builder *builder)
{
	xsync(flags, builder, NULL, 0);
}

bool xbox_sync_files(
	s_xbox_sync_file const *files,
	long file_count,
	bool cache_targets)
{
	return xsync(FLAG(_tag_files_sync_misc_bit) | (cache_targets ? FLAG(_tag_files_sync_cache_targets_bit) : 0), NULL, files, file_count);
}

bool c_counting_sync_target::copy_file_to(
	char const *local_path,
	char const *remote_path,
	bool only_if_modified)
{
	WIN32_FILE_ATTRIBUTE_DATA file_attributes;

	if (!only_if_modified && GetFileAttributesExA(local_path, GetFileExInfoStandard, &file_attributes))
	{
		match_assert(THIS_FILE, 390, file_attributes.nFileSizeHigh==0);

		m_file_count++;
		m_total_size_on_disk += align_up(file_attributes.nFileSizeLow, k_xbox_sector_size_bits);
		m_total_size += file_attributes.nFileSizeLow;
	}

	return true;
}

bool c_counting_sync_target::copy_file_from(
	char const *remote_path,
	char const *local_path)
{
	return xbox_copy_file_from(remote_path, local_path);
}

bool c_counting_sync_target::copy_directory_to(
	char const *local_path,
	char const *remote_path,
	bool recursive,
	bool only_if_modified)
{
	return true;
}

bool c_counting_sync_target::delete_file(
	char const *remote_path)
{
	return true;
}

bool c_counting_sync_target::rename_file(
	char const *old_remote_path,
	char const *new_remote_path)
{
	return true;
}

bool c_counting_sync_target::file_exists(
	char const *remote_path)
{
	return true;
}

bool c_counting_sync_target::create_file(
	char const *remote_path,
	unsigned long size,
	bool overwrite,
	bool always_set_size)
{
	return true;
}

bool c_counting_sync_target::write_file(
	char const *remote_path,
	unsigned long offset,
	void const *buffer,
	unsigned long size)
{
	error(_error_silent, "=> write_file_partial: '%s' 0x%08x:0x%08x", remote_path, offset, size);
	m_cache_size = MAX(offset + size, m_cache_size);

	return true;
}

bool c_counting_sync_target::read_file(
	char const *remote_path,
	unsigned long offset,
	void *buffer,
	unsigned long size,
	unsigned long *out_size_read)
{
	return false;
}

bool c_xbox_sync_target::copy_file_to(
	char const *local_path,
	char const *remote_path,
	bool only_if_modified)
{
	return xbox_copy_file_to(local_path, remote_path, only_if_modified);
}

bool c_xbox_sync_target::copy_file_from(
	char const *remote_path,
	char const *local_path)
{
	return xbox_copy_file_from(remote_path, local_path);
}

bool c_xbox_sync_target::copy_directory_to(
	char const *local_path,
	char const *remote_path,
	bool recursive,
	bool only_if_modified)
{
	return xbox_copy_directory_to(local_path, remote_path, recursive, only_if_modified);
}

bool c_xbox_sync_target::delete_file(
	char const *remote_path)
{
	return xbox_delete_file(remote_path);
}

bool c_xbox_sync_target::rename_file(
	char const *old_remote_path,
	char const *new_remote_path)
{
	return xbox_rename_file(old_remote_path, new_remote_path);
}

bool c_xbox_sync_target::file_exists(
	char const *remote_path)
{
	return xbox_file_exists(remote_path);
}

bool c_xbox_sync_target::create_file(
	char const *remote_path,
	unsigned long size,
	bool overwrite,
	bool always_set_size)
{
	unsigned long flags = 0;

	SET_BIT(flags, _xbox_create_file_overwrite_bit, overwrite);
	SET_BIT(flags, _xbox_create_file_always_set_size_bit, always_set_size);

	return xbox_create_file(remote_path, size, flags);
}

bool c_xbox_sync_target::write_file(
	char const *remote_path,
	unsigned long offset,
	void const *buffer,
	unsigned long size)
{
	return xbox_write_file(remote_path, offset, buffer, size);
}

bool c_xbox_sync_target::read_file(
	char const *remote_path,
	unsigned long offset,
	void *buffer,
	unsigned long size,
	unsigned long *out_size_read)
{
	return xbox_read_file(remote_path, offset, buffer, size, out_size_read);
}
