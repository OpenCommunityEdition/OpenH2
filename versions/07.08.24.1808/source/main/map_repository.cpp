/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/wdp.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "filesys/pc_file_system.h"
#include "main/map_repository.h"
#include "shell/shell.h"
#include "tag_files/files.h"

#ifdef TAG_BUILD
#include <new>
#endif
#include <stdio.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\main\\map_repository.cpp"

#ifdef TAG_BUILD
#define MAP_REPOSITORY_REGISTRY_KEY "Software\\Microsoft\\Halo 2"
#define MAP_REPOSITORY_REGISTRY_VALUE "Map Set"
#else
#define MAP_REPOSITORY_REGISTRY_KEY map_repository_registry_key
#define MAP_REPOSITORY_REGISTRY_VALUE map_repository_registry_value
#endif

enum
{
	k_maximum_number_of_multiplayer_maps = k_map_repository_maximum_map_count,
	k_map_repository_max_file_data_size = 512 * 1024,

	/* less than the offset of the maps, which are aligned to 8 bytes: the last bytes of the last map are not written */
	k_registry_header_size = sizeof(unsigned __int64) + sizeof(unsigned short),

	k_thumbnail_width = 2 * k_level_bitmap_width,
	k_thumbnail_height = 2 * k_level_bitmap_height
};

/* ---------- globals */

#ifndef TAG_BUILD
/* arrays in the game; the names are ours */
static char map_repository_registry_key[] = "Software\\Microsoft\\Halo 2";
static char map_repository_registry_value[] = "Map Set";
#endif

/* ---------- macros */

#define LOCK_CRITICAL_SECTION(pcs) c_critical_section_lock __xxx_##pcs(pcs)

/* ---------- types */

class c_critical_section_lock
{
public:
	c_critical_section_lock(CRITICAL_SECTION *critical_section);
	~c_critical_section_lock(void);

private:
	CRITICAL_SECTION *m_critical_section;
};

/* ---------- public code */

c_map_repository::c_map_repository(void)
{
	m_last_file_id = 0;
	m_map_count = 0;
	m_pcs = new CRITICAL_SECTION;
	InitializeCriticalSection(m_pcs);
}

c_map_repository::~c_map_repository(void)
{
	for (unsigned long map_index = 0; map_index < m_map_count; map_index++)
	{
		map_descriptor *map = &m_map_array[map_index];

		if (map->uncompressed_thumbnail)
		{
			if (!is_dedicated_server())
			{
				bitmap_delete(map->uncompressed_thumbnail);
			}
			else if (map->uncompressed_thumbnail->base_address)
			{
				delete[] (byte *)map->uncompressed_thumbnail->base_address;
				map->uncompressed_thumbnail->base_address = NULL;
			}

			delete map->uncompressed_thumbnail;
			map->uncompressed_thumbnail = NULL;
		}

		if (map->compressed_thumbnail)
		{
			if (!is_dedicated_server())
			{
				bitmap_delete(map->compressed_thumbnail);
			}
			else if (map->compressed_thumbnail->base_address)
			{
				delete[] (byte *)map->compressed_thumbnail->base_address;
				map->compressed_thumbnail->base_address = NULL;
			}

			delete map->compressed_thumbnail;
			map->compressed_thumbnail = NULL;
		}
	}

	DeleteCriticalSection(m_pcs);
	delete m_pcs;
}

bool c_map_repository::find_duplicates(map_descriptor const *map)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	unsigned long duplicate_count = 0;

	match_assert(THIS_FILE, 91, map != NULL);

	duplicate_count = get_maps_by_path(map->file_path, NULL, 0);
	match_assert(THIS_FILE, 100, duplicate_count <= 1);
	if (duplicate_count > 0)
	{
		return true;
	}

	duplicate_count = get_maps_by_name_and_hash(map->name, &map->hash, NULL, 0);
	match_assert(THIS_FILE, 113, duplicate_count <= k_maximum_number_of_multiplayer_maps);
	if (duplicate_count > 0)
	{
		return true;
	}

	return false;
}

c_critical_section_lock::c_critical_section_lock(CRITICAL_SECTION *critical_section)
{
	m_critical_section = critical_section;
	EnterCriticalSection(critical_section);
}

c_critical_section_lock::~c_critical_section_lock(void)
{
	LeaveCriticalSection(m_critical_section);
}

bool c_map_repository::register_map(map_descriptor *map)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	bool duplicates_found = false;

	match_assert(THIS_FILE, 133, map != NULL);
	if (map == NULL)
	{
		return false;
	}

	match_assert(THIS_FILE, 143, m_map_count < k_maximum_number_of_multiplayer_maps);
	if (m_map_count >= k_maximum_number_of_multiplayer_maps)
	{
		return false;
	}

	if (!validate_descriptor_array(map, sizeof(map_descriptor)))
	{
		return false;
	}

	duplicates_found = find_duplicates(map);
	match_assert(THIS_FILE, 165, !duplicates_found);
	if (duplicates_found)
	{
		return false;
	}

	if (!is_dedicated_server())
	{
		decompress_thumbnail(map);
	}

	assign_file_id(map);
	csmemcpy(&m_map_array[m_map_count], map, sizeof(map_descriptor));
	m_map_count++;

	return true;
}

bool c_map_repository::remove_map(map_descriptor *map)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	bool removed = false;

	match_assert(THIS_FILE, 202, map != NULL);
	if (map == NULL)
	{
		return false;
	}

	for (long map_index = 0; map_index < m_map_count; map_index++)
	{
		if (csmemcmp(map, &m_map_array[map_index], sizeof(map_descriptor)) == 0)
		{
			delete_data_file(map);
			csmemmove(&m_map_array[map_index], &m_map_array[map_index + 1], (m_map_count - 1 - map_index) * sizeof(map_descriptor));
			m_map_count--;
			removed = true;
			break;
		}
	}

	return removed;
}

void c_map_repository::mark_maps_for_removal(void)
{
	LOCK_CRITICAL_SECTION(m_pcs);

	for (long map_index = 0; map_index < m_map_count; map_index++)
	{
		m_map_array[map_index].marked_for_removal = true;
	}
}

bool c_map_repository::remove_marked_maps(void)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	long map_index;
	long new_map_count = 0;

	for (map_index = 0; map_index < m_map_count; map_index++)
	{
		if (!m_map_array[map_index].marked_for_removal)
		{
			if (map_index != new_map_count)
			{
				csmemmove(&m_map_array[new_map_count], &m_map_array[map_index], sizeof(map_descriptor));
			}

			new_map_count++;
		}
		else
		{
			delete_data_file(&m_map_array[map_index]);
		}
	}

	m_map_count = (unsigned short)new_map_count;

	return map_index != new_map_count;
}

unsigned long c_map_repository::get_maps(map_descriptor **out_maps, unsigned long maximum_map_count)
{
	LOCK_CRITICAL_SECTION(m_pcs);

	if (out_maps)
	{
		for (long map_index = 0; map_index < m_map_count; map_index++)
		{
			m_map_array[map_index].marked_for_removal = false;

			if (map_index < maximum_map_count)
			{
				out_maps[map_index] = &m_map_array[map_index];
			}
		}
	}

	return m_map_count;
}

unsigned long c_map_repository::get_maps_by_name(wchar_t const *map_name, map_descriptor **out_maps, unsigned long maximum_map_count)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	unsigned long map_count = 0;

	match_assert(THIS_FILE, 300, map_name != NULL);
	if (map_name == NULL)
	{
		return 0;
	}

	for (long map_index = 0; map_index < m_map_count; map_index++)
	{
		map_descriptor *map = &m_map_array[map_index];

		if (_wcsnicmp(map->name, map_name, NUMBEROF(map->name)) == 0)
		{
			m_map_array[map_index].marked_for_removal = false;

			if (out_maps && maximum_map_count > map_count)
			{
				out_maps[map_count] = map;
			}

			map_count++;
		}
	}

	return map_count;
}

unsigned long c_map_repository::get_maps_by_hash(crypto_hash const *hash, map_descriptor **out_maps, unsigned long maximum_map_count)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	unsigned long map_count = 0;

	match_assert(THIS_FILE, 334, hash != NULL);
	if (hash == NULL)
	{
		return 0;
	}

	for (long map_index = 0; map_index < m_map_count; map_index++)
	{
		map_descriptor *map = &m_map_array[map_index];

		if (csmemcmp(&map->hash, hash, sizeof(crypto_hash)) == 0)
		{
			m_map_array[map_index].marked_for_removal = false;

			if (out_maps && maximum_map_count > map_count)
			{
				out_maps[map_count] = map;
			}

			map_count++;
		}
	}

	return map_count;
}

unsigned long c_map_repository::get_maps_by_name_and_hash(wchar_t const *map_name, crypto_hash const *hash, map_descriptor **out_maps, unsigned long maximum_map_count)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	unsigned long map_count = 0;

	match_assert(THIS_FILE, 370, hash != NULL);
	if (hash == NULL)
	{
		return 0;
	}

	for (long map_index = 0; map_index < m_map_count; map_index++)
	{
		map_descriptor *map = &m_map_array[map_index];

		if (csmemcmp(&map->hash, hash, sizeof(crypto_hash)) == 0 && _wcsnicmp(map->name, map_name, NUMBEROF(map->name)) == 0)
		{
			m_map_array[map_index].marked_for_removal = false;

			if (out_maps && maximum_map_count > map_count)
			{
				out_maps[map_count] = map;
			}

			map_count++;
		}
	}

	return map_count;
}

unsigned long c_map_repository::get_maps_by_path(wchar_t const *file_path, map_descriptor **out_maps, unsigned long maximum_map_count)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	unsigned long map_count = 0;

	match_assert(THIS_FILE, 406, file_path != NULL);
	if (file_path == NULL)
	{
		return 0;
	}

	for (long map_index = 0; map_index < m_map_count; map_index++)
	{
		map_descriptor *map = &m_map_array[map_index];

		if (_wcsnicmp(map->file_path, file_path, NUMBEROF(map->file_path)) == 0)
		{
			m_map_array[map_index].marked_for_removal = false;

			if (out_maps && maximum_map_count > map_count)
			{
				out_maps[map_count] = map;
			}

			map_count++;
		}
	}

	return map_count;
}

bool c_map_repository::validate_descriptor_array(map_descriptor const *maps, unsigned long size)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	/* August 14, 2006 as a FILETIME */
	static unsigned __int64 const k_minimum_modification_date = 0x01C6BF5263400000;
	unsigned long map_count = size / sizeof(map_descriptor);
	unsigned long map_index = 0;

	for (map_descriptor const *map = maps; map_index < map_count; map_index++, map++)
	{
		long name_index;
		long path_index;

		for (name_index = 0; name_index < k_level_name_length; name_index++)
		{
			if (map->name[name_index] == 0)
			{
				break;
			}
		}

		if (name_index == k_level_name_length)
		{
			error(_error_silent, "map descriptor set failed validation: map name not null-terminated");
			return false;
		}

		for (path_index = 0; path_index < k_level_path_length; path_index++)
		{
			if (map->file_path[path_index] == 0)
			{
				break;
			}
		}

		if (path_index == k_level_path_length)
		{
			error(_error_silent, "map descriptor set failed validation: file path not null-terminated");
			return false;
		}

		s_file_last_modification_date current_date = { 0 };

		get_current_file_time(&current_date);
		if (file_compare_last_modification_dates(&current_date, &map->modification_date) < 0)
		{
			error(_error_silent, "map descriptor set failed validation: timestamp in the future");
			return false;
		}

		csmemcpy(&current_date, &k_minimum_modification_date, sizeof(current_date));
		if (file_compare_last_modification_dates(&current_date, &map->modification_date) > 0)
		{
			error(_error_silent, "map descriptor set failed validation: timestamp before 2006");
			return false;
		}
	}

	return true;
}

/* ---------- private code */

bool c_map_repository::thumbnail_is_valid(bitmap_data const *bitmap)
{
	bool valid = true;

	valid = valid && bitmap != NULL;
	valid = valid && bitmap->height == k_thumbnail_height;
	valid = valid && bitmap->width == k_thumbnail_width;

	return valid;
}

bool c_map_repository::file_data_size_is_valid(unsigned long size)
{
	return size <= k_map_repository_max_file_data_size;
}

void c_map_repository::assign_file_id(map_descriptor *map)
{
	match_assert(THIS_FILE, 543, map!=NULL);

	if (map->file_id == 0)
	{
		m_last_file_id++;
		map->file_id = m_last_file_id;
	}
}

void c_map_repository::hide_data_directory(void)
{
	wchar_t wide_folder_path[260];
	char folder_path[260];
	s_file_reference data_dir_ref;

	if (pc_file_system_get_path(_file_type_map_data_files, L"", wide_folder_path, true)
		&& WideCharToMultiByte(CP_UTF8, 0, wide_folder_path, -1, folder_path, sizeof(folder_path), NULL, NULL))
	{
		file_reference_create_from_path(&data_dir_ref, folder_path, true);
		file_set_hidden(&data_dir_ref, true);
	}
}

bool c_map_repository::decompress_thumbnail(map_descriptor *map)
{
	match_assert(THIS_FILE, 575, map != NULL);
	match_assert(THIS_FILE, 576, !is_dedicated_server());

	bool success = false;

	if (map && map->compressed_thumbnail)
	{
		match_assert(THIS_FILE, 582, map->uncompressed_thumbnail == NULL);

		if (thumbnail_is_valid(map->compressed_thumbnail))
		{
			map->uncompressed_thumbnail = new bitmap_data;
			if (map->uncompressed_thumbnail)
			{
				*map->uncompressed_thumbnail = *map->compressed_thumbnail;

				HRESULT result = wdp_decompress_bitmap(map->uncompressed_thumbnail, true);
				if (SUCCEEDED(result))
				{
					bitmap_rebuild(map->uncompressed_thumbnail);
					success = true;
				}
				else
				{
					if (map->compressed_thumbnail->base_address)
					{
						delete[] (byte *)map->compressed_thumbnail->base_address;
						map->compressed_thumbnail->base_address = NULL;
					}

					delete map->compressed_thumbnail;
					map->compressed_thumbnail = NULL;
					delete map->uncompressed_thumbnail;
					map->uncompressed_thumbnail = NULL;
				}
			}
		}
		else
		{
			error(_error_silent, "map repository: bitmap dimensions are invalid (%ux%u)", map->compressed_thumbnail->width, map->compressed_thumbnail->height);
		}
	}

	return success;
}

bool c_map_repository::build_data_file_path(map_descriptor *map, wchar_t *file_path, long file_path_length)
{
	bool success = false;
	wchar_t relative_path[256];

	csmemset(file_path, 0, file_path_length * sizeof(wchar_t));
	csmemset(relative_path, 0, sizeof(relative_path));

	assign_file_id(map);

	if (map->file_id <= m_last_file_id)
	{
		if (_snwprintf_s(relative_path, NUMBEROF(relative_path), _TRUNCATE, L"%I64X.h2mdat", map->file_id) > 0)
		{
			if (pc_file_system_get_path(_file_type_map_data_files, relative_path, file_path, false))
			{
				success = true;
			}
		}
	}
	else
	{
		map->file_id = 0;
	}

	return success;
}

bool c_map_repository::encode_registry(void *registry_data, unsigned long *registry_data_size)
{
	s_map_repository_registry *registry;

	match_assert(THIS_FILE, 669, registry_data!=NULL);
	match_assert(THIS_FILE, 670, registry_data_size!=NULL);
	match_assert(THIS_FILE, 671, *registry_data_size==sizeof(s_map_repository_registry));

	registry = (s_map_repository_registry *)registry_data;
	registry->last_file_id = m_last_file_id;
	registry->map_count = m_map_count;
	csmemcpy(registry->maps, m_map_array, sizeof(m_map_array));

	for (unsigned long map_index = 0; map_index < m_map_count; map_index++)
	{
		registry->maps[map_index].compressed_thumbnail = NULL;
		registry->maps[map_index].uncompressed_thumbnail = NULL;
	}

	*registry_data_size = m_map_count * sizeof(map_descriptor) + k_registry_header_size;

	return true;
}

bool c_map_repository::delete_data_file(map_descriptor *map)
{
	bool success = false;
	wchar_t map_data_filename_wide[260];
	char map_data_filename[260];
	s_file_reference data_file_ref;

	if (is_dedicated_server())
	{
		return false;
	}

	if (build_data_file_path(map, map_data_filename_wide, NUMBEROF(map_data_filename_wide)))
	{
		if (WideCharToMultiByte(CP_UTF8, 0, map_data_filename_wide, -1, map_data_filename, sizeof(map_data_filename), NULL, NULL))
		{
			file_reference_create_from_path(&data_file_ref, map_data_filename, false);
			success = file_delete(&data_file_ref);
			if (!success)
			{
				error(_error_silent, "map repository: failed to delete file from filesystem: %S", map_data_filename_wide);
			}
		}
	}
	else
	{
		error(_error_silent, "map repository encode: failed to build path to delete file id %I64", map->file_id);
	}

	return success;
}

bool c_map_repository::encode_data_files(void)
{
	bool success = false;
	void *file_data;

	hide_data_directory();

	file_data = match_malloc(THIS_FILE, 748, k_map_repository_max_file_data_size);
	if (file_data == NULL)
	{
		error(_error_silent, "map repository encode: failed to allocate %u bytes for file buffer", k_map_repository_max_file_data_size);
		return false;
	}

	for (unsigned long map_index = 0; map_index < m_map_count; map_index++)
	{
		wchar_t map_data_filename_wide[260];
		char map_data_filename[260];

		if (build_data_file_path(&m_map_array[map_index], map_data_filename_wide, NUMBEROF(map_data_filename_wide)))
		{
			if (WideCharToMultiByte(CP_UTF8, 0, map_data_filename_wide, -1, map_data_filename, sizeof(map_data_filename), NULL, NULL))
			{
				unsigned long file_data_size = k_map_repository_max_file_data_size;

				if (encode_data_file(&m_map_array[map_index], file_data, &file_data_size))
				{
					s_file_reference data_file_ref;
					unsigned long file_error_code;

					match_assert(THIS_FILE, 771, file_data_size <= k_map_repository_max_file_data_size);

					file_error_code = 0;
					file_reference_create_from_path(&data_file_ref, map_data_filename, false);

					if ((file_exists(&data_file_ref) || file_create(&data_file_ref)) && file_set_writeable(&data_file_ref, true))
					{
						file_set_hidden(&data_file_ref, true);

						if (file_open(&data_file_ref, FLAG(_permission_write_bit), &file_error_code))
						{
							if (file_write(&data_file_ref, file_data_size, file_data))
							{
								success = true;
							}
							else
							{
								error(_error_silent, "map repository encode: failed to write %u bytes to file: %S", file_data_size, map_data_filename_wide);
							}

							file_close(&data_file_ref);
						}
						else
						{
							error(_error_silent, "map repository encode: failed to open data file: 0x%08X, %S", file_error_code, map_data_filename_wide);
						}
					}
					else
					{
						error(_error_silent, "map repository encode: failed to create data file: %S", map_data_filename_wide);
					}
				}
				else
				{
					error(_error_silent, "map repository encode: failed to encode map file data");
				}
			}
		}
		else
		{
			error(_error_silent, "map repository encode: failed to lookup/generate map file name (index %u)", map_index);
		}
	}

	match_free(THIS_FILE, 820, file_data);

	return success;
}

bool c_map_repository::encode_data_file(map_descriptor const *map, void *file_data, unsigned long *file_data_size)
{
	bool success = false;

	if (map->compressed_thumbnail)
	{
		match_assert(THIS_FILE, 834, bitmap_verify(map->compressed_thumbnail, false));
		match_assert(THIS_FILE, 835, map->compressed_thumbnail->base_address!=NULL);

		unsigned long header_size = sizeof(bitmap_data);
		unsigned long pixels_size = map->compressed_thumbnail->pixels_size[0];

		match_vassert(THIS_FILE, 840, header_size < ULONG_MAX - pixels_size, "arithmetic overflow");

		if (header_size + pixels_size <= *file_data_size)
		{
			csmemcpy(file_data, map->compressed_thumbnail, header_size);
			csmemcpy((byte *)file_data + header_size, map->compressed_thumbnail->base_address, pixels_size);
			*file_data_size = header_size + pixels_size;
			success = true;
		}
		else
		{
			error(_error_silent, "map repository encode: file data too large (%u + %u = %u)", header_size, pixels_size, header_size + pixels_size);
		}
	}

	return success;
}

bool c_map_repository::decode_registry(void const *registry_data, unsigned long registry_data_size)
{
	bool success = false;
	s_map_repository_registry const *registry = NULL;
	unsigned long expected_size = k_registry_header_size;

	if (registry_data_size > expected_size)
	{
		registry = (s_map_repository_registry const *)registry_data;

		if ((unsigned long)registry->map_count <= k_maximum_number_of_multiplayer_maps)
		{
			unsigned long maps_size = 0;

			maps_size = registry->map_count * sizeof(map_descriptor);
			expected_size += maps_size;

			if (registry_data_size == expected_size)
			{
				if (validate_descriptor_array(registry->maps, maps_size))
				{
					m_map_count = registry->map_count;
					m_last_file_id = registry->last_file_id;
					csmemset(m_map_array, 0, sizeof(m_map_array));
					csmemcpy(m_map_array, registry->maps, maps_size);
					success = true;
				}
			}
			else
			{
				error(_error_silent, "map repository decode: map count doesn't match descriptor count");
			}
		}
		else
		{
			error(_error_silent, "map repository decode: map count too large");
		}
	}
	else
	{
		error(_error_silent, "map repository decode: registry value too small");
	}

	return success;
}

bool c_map_repository::decode_data_files(void)
{
	bool success = true;

	hide_data_directory();

	for (unsigned long map_index = 0; map_index < m_map_count; map_index++)
	{
		wchar_t map_data_filename_wide[260];
		bool file_success = false;

		m_map_array[map_index].compressed_thumbnail = NULL;
		m_map_array[map_index].uncompressed_thumbnail = NULL;

		if (is_dedicated_server())
		{
			continue;
		}

		if (build_data_file_path(&m_map_array[map_index], map_data_filename_wide, NUMBEROF(map_data_filename_wide)))
		{
			char map_data_filename[260];

			if (WideCharToMultiByte(CP_UTF8, 0, map_data_filename_wide, -1, map_data_filename, sizeof(map_data_filename), NULL, NULL))
			{
				s_file_reference data_file_ref;
				unsigned long file_error_code = 0;
				void *file_buffer = NULL;
				unsigned long file_buffer_size = 0;

				file_reference_create_from_path(&data_file_ref, map_data_filename, false);

				if (file_get_size(&data_file_ref, &file_buffer_size))
				{
					if (file_data_size_is_valid(file_buffer_size))
					{
						file_buffer = match_malloc(THIS_FILE, 963, file_buffer_size);
						if (file_buffer == NULL)
						{
							error(_error_silent, "map repository decode: failed to allocate %u bytes for file read", file_buffer_size);
						}
					}
					else
					{
						error(_error_silent, "map repository decode: file size (%u bytes) invalid", file_buffer_size);
					}
				}
				else
				{
					error(_error_silent, "map repository decode: failed to get file size for file: %S", map_data_filename_wide);
				}

				if (file_buffer)
				{
					if (file_open(&data_file_ref, FLAG(_permission_read_bit) | FLAG(8), &file_error_code))
					{
						if (file_read(&data_file_ref, file_buffer_size, false, file_buffer))
						{
							file_success = decode_data_file(&m_map_array[map_index], file_buffer, file_buffer_size);
						}
						else
						{
							error(_error_silent, "map repository decode: failed to read data file: %S", map_data_filename_wide);
						}

						file_close(&data_file_ref);
					}
					else
					{
						error(_error_silent, "map repository decode: failed to open data file: 0x%08X, %S", file_error_code, map_data_filename_wide);
					}

					match_free(THIS_FILE, 1000, file_buffer);
				}
			}
		}
		else
		{
			error(_error_silent, "map repository decode: failed to lookup/generate map file name (index %u)", map_index);
		}

		success = success && file_success;
	}

	return success;
}

bool c_map_repository::decode_data_file(map_descriptor *map, void const *file_data, unsigned long file_data_size)
{
	bool success = false;
	unsigned long header_size = sizeof(bitmap_data);
	unsigned long pixels_size = 0;

	match_assert(THIS_FILE, 1033, map != NULL);

	map->uncompressed_thumbnail = NULL;
	map->compressed_thumbnail = new bitmap_data;
	if (map->compressed_thumbnail == NULL)
	{
		error(_error_silent, "map repository decode: failed to allocate bitmap_data");
		return false;
	}

	csmemset(map->compressed_thumbnail, 0, header_size);

	if (file_data_size > header_size)
	{
		csmemcpy(map->compressed_thumbnail, file_data, header_size);
		map->compressed_thumbnail->base_address = NULL;

		if (bitmap_verify(map->compressed_thumbnail, false))
		{
			pixels_size = map->compressed_thumbnail->pixels_size[0];

			if (file_data_size - header_size == pixels_size)
			{
				map->compressed_thumbnail->base_address = new byte[pixels_size];
				if (map->compressed_thumbnail->base_address)
				{
					csmemcpy(map->compressed_thumbnail->base_address, (byte const *)file_data + header_size, pixels_size);
					success = decompress_thumbnail(map);
					if (!success)
					{
						error(_error_silent, "map repository decode: failed to decompress and cache bitmap");
					}
				}
				else
				{
					error(_error_silent, "map repository decode: failed to allocate pixel data buffer (%u bytes)", pixels_size);
				}
			}
			else
			{
				error(_error_silent, "map repository decode: expected pixel data size (%u bytes) doesn't match size on disk (%u bytes)", pixels_size, file_data_size - header_size);
			}
		}
		else
		{
			error(_error_silent, "map repository decode: bitmap_data failed verification");
		}
	}

	if (!success && map->compressed_thumbnail)
	{
		delete[] (byte *)map->compressed_thumbnail->base_address;
		delete map->compressed_thumbnail;
		map->compressed_thumbnail = NULL;
	}

	return success;
}

bool c_map_repository::load(void)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	bool success = false;
	long result = ERROR_SUCCESS;
	HKEY key_handle = NULL;
	unsigned long data_type = REG_NONE;
	s_map_repository_registry registry = { 0 };
	unsigned long registry_data_length = sizeof(registry);

	if (is_dedicated_server())
	{
		return false;
	}

	result = RegOpenKeyExA(HKEY_CURRENT_USER, MAP_REPOSITORY_REGISTRY_KEY, 0, KEY_READ, &key_handle);
	if (result != ERROR_SUCCESS)
	{
		error(_error_silent, "map repository load: failed to open registry key for reading: 0x%x", result);
		return false;
	}

	result = RegQueryValueExA(key_handle, MAP_REPOSITORY_REGISTRY_VALUE, NULL, &data_type, (BYTE *)&registry, &registry_data_length);
	if (result != ERROR_SUCCESS)
	{
		/* no map was saved yet */
	}
	else if (data_type == REG_BINARY)
	{
		if (decode_registry(&registry, registry_data_length))
		{
			decode_data_files();
			success = true;
			error(_error_delayed, "map repository load: successfully loaded %u maps", m_map_count);
		}
		else
		{
			error(_error_silent, "map repository load: registry data failed validation");
		}
	}
	else
	{
		error(_error_silent, "map repository load: registry value is an incorrect data type");
	}

	RegCloseKey(key_handle);

	return success;
}

bool c_map_repository::save(void)
{
	LOCK_CRITICAL_SECTION(m_pcs);
	bool success = false;
	long result = ERROR_SUCCESS;
	HKEY key_handle = NULL;
	s_map_repository_registry registry = { 0 };
	unsigned long registry_write_size = sizeof(registry);

	match_assert(THIS_FILE, 1191, validate_descriptor_array(m_map_array, m_map_count * sizeof(map_descriptor)));

	if (is_dedicated_server())
	{
		return false;
	}

	if (encode_registry(&registry, &registry_write_size))
	{
		match_assert(THIS_FILE, 1209, registry_write_size <= sizeof(registry));

		result = RegCreateKeyExA(HKEY_CURRENT_USER, MAP_REPOSITORY_REGISTRY_KEY, 0, NULL, 0, KEY_WRITE, NULL, &key_handle, NULL);
		if (result != ERROR_SUCCESS)
		{
			error(_error_silent, "map repository save: failed to open registry key for writing: 0x%x", result);
			return false;
		}

		result = RegSetValueExA(key_handle, MAP_REPOSITORY_REGISTRY_VALUE, 0, REG_BINARY, (BYTE const *)&registry, registry_write_size);
		RegCloseKey(key_handle);

		if (result == ERROR_SUCCESS)
		{
			if (encode_data_files())
			{
				success = true;
				error(_error_delayed, "map repository save: successfully saved %u maps", m_map_count);
			}
			else
			{
				error(_error_silent, "map repository save: failed to write file data");
			}
		}
		else
		{
			error(_error_silent, "map repository save: failed to write registry value: 0x%x", result);
		}
	}
	else
	{
		error(_error_silent, "map repository save: failed to encode registry data");
	}

	return success;
}
