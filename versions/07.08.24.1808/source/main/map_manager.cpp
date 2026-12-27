/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "filesys/pc_file_system.h"
#include "main/map_manager.h"
#ifndef TAG_BUILD
#include "cache/map_file_validation.h"
#endif
#include "shell/shell.h"
#include "tag_files/files.h"
#include "text/unicode.h"

#include <new>
#include <string.h>
#include <windows.h>
#include <shlwapi.h>

/* ---------- constants */

#define THIS_FILE "..\\main\\map_manager.cpp"

enum
{
	k_maximum_number_of_multiplayer_maps = k_map_repository_maximum_map_count
};

/* ---------- types */

/* a map file that was found and has to be hashed */
struct s_map_synchronize_entry
{
	s_map_synchronize_entry *next;
	map_descriptor map;
	bool started;
	long async_id;
	bool hashed;
	bool done;
};

/* what async_hash_and_validate_map gets, in place of an s_async_task. The original has 12 bytes, of which only the pointer is used. */
struct s_map_hash_task
{
	s_map_synchronize_entry *entry;
	long unused[2];
};

/* ---------- prototypes */

static e_async_completion async_hash_and_validate_map(s_async_task *in_task);

/* ---------- globals */

c_map_manager g_map_manager;

/* ---------- code */

c_map_manager::c_map_manager(void)
{
	m_synchronize_entries = NULL;
	wcsncpy_s(m_map_path, L"", _TRUNCATE);
}

bool c_map_manager::initialize(void)
{
	return load();
}

bool c_map_manager::save_maps(void)
{
	return save();
}

bool c_map_manager::import_map(map_descriptor *map)
{
	bool success = true;
	char utf8_name[256];
	s_file_reference file;

	map->marked_for_removal = false;
	csmemset(&map->hash, 0, sizeof(map->hash));
	csmemset(&map->modification_date, 0, sizeof(map->modification_date));

	if (success)
	{
		if (!WideCharToMultiByte(CP_UTF8, 0, map->file_path, -1, utf8_name, sizeof(utf8_name), NULL, NULL))
		{
			error(_error_silent, "c_map_manager::import_map: failed to encode map path in UTF-8");
			success = false;
		}
		else
		{
			file_reference_create_from_path(&file, utf8_name, false);
			if (!file_get_last_modification_date(&file, &map->modification_date))
			{
				error(_error_silent, "c_map_manager::import_map: could not determine last modification date of map");
				success = false;
			}
		}
	}

	if (success && !crypto_hash_file(map->file_path, &map->hash))
	{
		error(_error_silent, "c_map_manager::import_map: failed to hash map");
		success = false;
	}

	if (success && find_duplicates(map))
	{
		error(_error_silent, "c_map_manager::import_map: map already in repository");
		success = false;
	}

	if (success && !register_map(map))
	{
		error(_error_silent, "c_map_manager::import_map: failed to register map");
		success = false;
	}

	if (success)
	{
		save_maps();
	}

	return success;
}

bool c_map_manager::replace_map(map_descriptor *map)
{
	bool success = true;
	map_descriptor *maps[k_maximum_number_of_multiplayer_maps];
	long existing_maps;

	existing_maps = get_maps_by_path(map->file_path, maps, k_maximum_number_of_multiplayer_maps);
	match_assert(THIS_FILE, 112, existing_maps <= k_maximum_number_of_multiplayer_maps);
	for (long path_index = 0; path_index < existing_maps; path_index++)
	{
		remove_map(maps[path_index]);
	}

	existing_maps = get_maps_by_name_and_hash(map->name, &map->hash, maps, k_maximum_number_of_multiplayer_maps);
	match_assert(THIS_FILE, 120, existing_maps <= k_maximum_number_of_multiplayer_maps);
	for (long hash_index = 0; hash_index < existing_maps; hash_index++)
	{
		remove_map(maps[hash_index]);
	}

	if (success)
	{
		success = import_map(map);
	}

	return success;
}

void c_map_manager::reimport_map_from_descriptor(map_descriptor *map)
{
	map_descriptor *maps[k_maximum_number_of_multiplayer_maps];
	long existing_maps;

	existing_maps = get_maps_by_path(map->file_path, maps, k_maximum_number_of_multiplayer_maps);
	match_assert(THIS_FILE, 142, existing_maps <= k_maximum_number_of_multiplayer_maps);
	for (long path_index = 0; path_index < existing_maps; path_index++)
	{
		remove_map(maps[path_index]);
	}

	existing_maps = get_maps_by_name_and_hash(map->name, &map->hash, maps, k_maximum_number_of_multiplayer_maps);
	match_assert(THIS_FILE, 150, existing_maps <= k_maximum_number_of_multiplayer_maps);
	for (long hash_index = 0; hash_index < existing_maps; hash_index++)
	{
		remove_map(maps[hash_index]);
	}

	if (!register_map(map))
	{
		error(_error_silent, "c_map_manager::reimport_map_from_descriptor: failed to register map");
	}
}

/* the name of a map is that of its file without directory and extension */
bool c_map_manager::create_map_name(wchar_t const *filename, wchar_t *map_name, unsigned long map_name_length)
{
	wchar_t const *start;
	wchar_t const *end;
	unsigned long length;

	match_assert(THIS_FILE, 165, filename);
	match_assert(THIS_FILE, 166, map_name);

	if (*filename == 0)
	{
		return false;
	}

	for (start = filename + wcslen(filename) - 1; start >= filename; start--)
	{
		if (*start == L'\\' || *start == L'/')
		{
			break;
		}
	}
	start++;

	for (end = start; *end != 0; end++)
	{
		if (*end == L'.')
		{
			break;
		}
	}

	if (*end == 0)
	{
		end = start + wcslen(start);
	}

	length = end - start;
	if (end <= start || length >= map_name_length)
	{
		return false;
	}

	memcpy_s(map_name, map_name_length * sizeof(wchar_t), start, length * sizeof(wchar_t));
	map_name[length] = 0;

	return true;
}

void c_map_manager::set_map_path(wchar_t const *map_path)
{
	wcsncpy_s(m_map_path, map_path, _TRUNCATE);
}

wchar_t const *c_map_manager::get_map_path(void)
{
	return m_map_path;
}

void c_map_manager::start_map_synchronize(void)
{
	bool success = true;
	char map_dir[260];
	wchar_t map_dir_wide[260];

	if (wcscmp(m_map_path, L"") == 0)
	{
		if (!pc_file_system_get_path(_file_type_maps, L"", map_dir_wide, true))
		{
			error(_error_silent, "c_map_manager::start_map_synchronize: could not get user map dir");
			success = false;
		}
		wcsncpy_s(m_map_path, map_dir_wide, _TRUNCATE);
	}
	else
	{
		error(_error_silent, "c_map_manager::start_map_synchronize: map path explicitly set to '%S'", m_map_path);
		wcsncpy_s(map_dir_wide, m_map_path, _TRUNCATE);
		PathAddBackslashW(map_dir_wide);
	}

	if (!WideCharToMultiByte(CP_UTF8, 0, map_dir_wide, -1, map_dir, sizeof(map_dir), NULL, NULL))
	{
		success = false;
	}

	if (success)
	{
		char map_file[256];
		wchar_t map_file_wide[256];
		s_file_reference map_dir_ref;
		s_file_reference map_file_ref;
		s_find_file_data find_file;
		unsigned long count;
		map_descriptor *map_descriptor;
		s_file_last_modification_date modification_time;

		file_reference_create_from_path(&map_dir_ref, map_dir, true);
		find_files_start_with_search_spec(&find_file, 0, &map_dir_ref, "*.map");
		mark_maps_for_removal();

		while (find_files_next(&find_file, &map_file_ref, &modification_time))
		{
			file_reference_get_fullpath(&map_file_ref, map_file);
			if (!MultiByteToWideChar(CP_UTF8, 0, map_file, -1, map_file_wide, NUMBEROF(map_file_wide)))
			{
				continue;
			}

			count = get_maps_by_path(map_file_wide, &map_descriptor, 1);
			match_assert(THIS_FILE, 293, count == 0 || count == 1);

			if (count == 0 || file_compare_last_modification_dates(&map_descriptor->modification_date, &modification_time) != 0)
			{
				s_map_synchronize_entry *entry;

				if (wcslen(map_file_wide) >= NUMBEROF(map_descriptor->file_path))
				{
					error(_error_silent, "c_map_manager::start_map_synchronize: found map name that's too long");
					continue;
				}

				entry = new s_map_synchronize_entry;
				if (entry == NULL)
				{
					error(_error_silent, "c_map_manager::start_map_synchronize: out of memory enumerating maps");
					break;
				}

				csmemset(entry, 0, sizeof(*entry));

				if (!create_map_name(map_file_wide, entry->map.name, NUMBEROF(entry->map.name)))
				{
					error(_error_silent, "c_map_manager::start_map_synchronize: failed to create map name");
					delete entry;
					continue;
				}

				wcscpy_s(entry->map.file_path, NUMBEROF(entry->map.file_path), map_file_wide);
				entry->map.modification_date = modification_time;
				entry->done = false;
				entry->hashed = false;
				entry->async_id = NONE;
				entry->started = false;
				entry->next = m_synchronize_entries;
				m_synchronize_entries = entry;
			}
		}

		find_files_end(&find_file);

		if (remove_marked_maps() && m_synchronize_entries == NULL)
		{
			save_maps();
		}
	}
}

void c_map_manager::map_synchronize_process(bool asynchronous)
{
	do
	{
		if (m_synchronize_entries == NULL)
		{
			break;
		}

		if (!m_synchronize_entries->started)
		{
			s_map_hash_task task;

			match_assert(THIS_FILE, 363, sizeof(task) <= sizeof(s_async_task));

			task.entry = m_synchronize_entries;
			if (asynchronous)
			{
				m_synchronize_entries->async_id = async_task_add(_async_priority_background_loading, (s_async_task *)&task, (e_async_category)9, async_hash_and_validate_map, &m_synchronize_entries->done);
				m_synchronize_entries->started = true;
			}
			else
			{
				async_hash_and_validate_map((s_async_task *)&task);
				m_synchronize_entries->started = true;
				m_synchronize_entries->done = true;
			}
		}

		if (m_synchronize_entries->done)
		{
			if (m_synchronize_entries->hashed)
			{
				reimport_map_from_descriptor(&m_synchronize_entries->map);
			}
			else
			{
				map_descriptor *descriptor;

				if (get_maps_by_path(m_synchronize_entries->map.file_path, &descriptor, 1) > 0)
				{
					error(_error_silent, "c_map_manager::map_synchronize_process: removing map from repository!");
					remove_map(descriptor);
				}
			}

			s_map_synchronize_entry *next = m_synchronize_entries->next;
			delete m_synchronize_entries;
			m_synchronize_entries = next;

			if (next == NULL)
			{
				save_maps();
			}
		}
	}
	while (!asynchronous);
}

static e_async_completion async_hash_and_validate_map(s_async_task *in_task)
{
	s_map_synchronize_entry *entry = ((s_map_hash_task *)in_task)->entry;
	unsigned long start_time = system_milliseconds();
	unsigned long end_time;

	entry->hashed = crypto_hash_file(entry->map.file_path, &entry->map.hash);
	end_time = system_milliseconds();
	error(_error_silent, "c_map_manager::async_hash_and_validate_map: time to hash: %ums", end_time - start_time);

	if (!entry->hashed)
	{
		error(_error_silent, "c_map_manager::async_hash_and_validate_map: failed to hash map");
	}

	if (entry->hashed)
	{
		start_time = end_time;
#ifdef TAG_BUILD
		/* the tools do not validate the file, so no map gets into the repository this way */
		entry->hashed = false;
#else
		entry->hashed = validate_map_file(&entry->map);
#endif
		end_time = system_milliseconds();
		error(_error_silent, "c_map_manager::async_hash_and_validate_map: time to validate: %ums", end_time - start_time);

		if (!entry->hashed)
		{
			error(_error_silent, "c_map_manager::async_hash_and_validate_map: map file validation failed!");
		}
	}

	return _async_completion_done;
}

bool c_map_manager::open_map_file(s_map_id const *map_id, s_file_reference *out_file_reference)
{
	map_descriptor *map_details = NULL;
	unsigned long map_count = 0;
	unsigned long error_code = 0;
	char utf8_name[256];

	match_assert(THIS_FILE, 464, map_id);
	match_assert(THIS_FILE, 465, out_file_reference);

	map_count = get_maps_by_name_and_hash(map_id->map_name, &map_id->hash, &map_details, 1);
	if (map_count < 1)
	{
		error(_error_delayed, "c_map_manager::open_map_file: no matching map found (name: %S)", map_id->map_name);
		return false;
	}

	if (!WideCharToMultiByte(CP_UTF8, 0, map_details->file_path, -1, utf8_name, sizeof(utf8_name), NULL, NULL))
	{
		error(_error_silent, "c_map_manager::open_map_file: failed to encode map path in UTF-8");
		return false;
	}

	file_reference_create_from_path(out_file_reference, utf8_name, false);
	if (!file_open(out_file_reference, FLAG(_permission_read_bit), &error_code))
	{
		error(_error_silent, "c_map_manager::open_map_file: error opening map file (0x%x)", error_code);
		file_reference_remove_name(out_file_reference);
		return false;
	}

	return true;
}

bool c_map_manager::get_map_details(s_map_id const *in_map_id, map_descriptor **out_map_details)
{
	unsigned long map_count = 0;

	match_assert(THIS_FILE, 505, in_map_id!=NULL);
	match_assert(THIS_FILE, 506, out_map_details!=NULL);

	if (shell_command_line_flag_is_set((e_shell_command_line_flag)18))
	{
		map_count = get_maps_by_name(in_map_id->map_name, out_map_details, 1);
	}
	else
	{
		map_count = get_maps_by_hash(&in_map_id->hash, out_map_details, 1);
	}

	if (map_count < 1)
	{
		return false;
	}

	return true;
}

unsigned long c_map_manager::get_map_ids(s_map_id *out_map_ids, unsigned long maximum_map_count)
{
	unsigned long map_count = 0;

	if (out_map_ids && maximum_map_count > 0)
	{
		map_descriptor *map_descriptors[k_maximum_number_of_multiplayer_maps];

		map_count = get_maps(map_descriptors, k_maximum_number_of_multiplayer_maps);
		for (unsigned long map_index = 0; map_index < map_count && map_index < maximum_map_count; map_index++)
		{
			csmemcpy(&out_map_ids[map_index].hash, &map_descriptors[map_index]->hash, sizeof(out_map_ids[map_index].hash));
			ustrnzcpy(out_map_ids[map_index].map_name, map_descriptors[map_index]->name, NUMBEROF(out_map_ids[map_index].map_name));
		}
	}
	else
	{
		map_count = get_maps(NULL, 0);
	}

	return map_count;
}

unsigned long c_map_manager::get_map_ids_by_name(wchar_t const *in_map_name, s_map_id *out_map_ids, unsigned long maximum_map_count)
{
	unsigned long map_count = 0;

	match_assert(THIS_FILE, 552, in_map_name!=NULL);

	if (out_map_ids && maximum_map_count > 0)
	{
		map_descriptor *map_descriptors[k_maximum_number_of_multiplayer_maps];

		map_count = get_maps_by_name(in_map_name, map_descriptors, k_maximum_number_of_multiplayer_maps);
		for (unsigned long map_index = 0; map_index < map_count && map_index < maximum_map_count; map_index++)
		{
			csmemcpy(&out_map_ids[map_index].hash, &map_descriptors[map_index]->hash, sizeof(out_map_ids[map_index].hash));
			ustrnzcpy(out_map_ids[map_index].map_name, map_descriptors[map_index]->name, NUMBEROF(out_map_ids[map_index].map_name));
		}
	}
	else
	{
		map_count = get_maps_by_name(in_map_name, NULL, 0);
	}

	return map_count;
}
