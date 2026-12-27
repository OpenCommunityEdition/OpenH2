#ifndef __MAP_REPOSITORY_H__
#define __MAP_REPOSITORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/level_definitions.h"
#include "math/crypto_windows.h"
#include "tag_files/files.h"

/* ---------- constants */

enum
{
	k_map_repository_maximum_map_count = 50
};

/* ---------- forward declarations */

struct bitmap_data;
struct _RTL_CRITICAL_SECTION;

/* ---------- types */

/* Names in assertions: map_descriptor, compressed_thumbnail, uncompressed_thumbnail, s_map_repository_registry, m_map_array, m_map_count, validate_descriptor_array.
   The names of the other members and functions are ours, after the texts of the errors. */

/* what is known of a map file in the user's folder */
struct map_descriptor
{
	crypto_hash hash;
	wchar_t name[k_level_name_length];
	wchar_t description[k_language_count][k_level_description_length];
	bitmap_data *compressed_thumbnail;
	bitmap_data *uncompressed_thumbnail;
	byte maximum_teams[k_level_game_engine_count];
	unsigned __int64 file_id; /* the file with the thumbnail is named after it */
	wchar_t file_path[k_level_path_length];
	s_file_last_modification_date modification_date;
	bool marked_for_removal;
};

/* the value in the registry */
struct s_map_repository_registry
{
	unsigned __int64 last_file_id;
	unsigned short map_count;
	map_descriptor maps[k_map_repository_maximum_map_count];
};

class c_map_repository
{
public:
	c_map_repository(void);
	~c_map_repository(void);

	bool find_duplicates(map_descriptor const *map);
	bool register_map(map_descriptor *map);
	bool remove_map(map_descriptor *map);
	void mark_maps_for_removal(void);
	bool remove_marked_maps(void);

	/* These return how many maps there are, also when there are more than maximum_map_count. A map that is asked for loses its mark. */
	unsigned long get_maps(map_descriptor **out_maps, unsigned long maximum_map_count);
	unsigned long get_maps_by_name(wchar_t const *map_name, map_descriptor **out_maps, unsigned long maximum_map_count);
	unsigned long get_maps_by_hash(crypto_hash const *hash, map_descriptor **out_maps, unsigned long maximum_map_count);
	unsigned long get_maps_by_name_and_hash(wchar_t const *map_name, crypto_hash const *hash, map_descriptor **out_maps, unsigned long maximum_map_count);
	unsigned long get_maps_by_path(wchar_t const *file_path, map_descriptor **out_maps, unsigned long maximum_map_count);

	bool validate_descriptor_array(map_descriptor const *maps, unsigned long size);

	bool load(void);
	bool save(void);

private:
	bool thumbnail_is_valid(bitmap_data const *bitmap);
	bool file_data_size_is_valid(unsigned long size);
	void assign_file_id(map_descriptor *map);
	void hide_data_directory(void);
	bool decompress_thumbnail(map_descriptor *map);
	bool build_data_file_path(map_descriptor *map, wchar_t *file_path, long file_path_length);
	bool encode_registry(void *registry_data, unsigned long *registry_data_size);
	bool delete_data_file(map_descriptor *map);
	bool encode_data_files(void);
	bool encode_data_file(map_descriptor const *map, void *file_data, unsigned long *file_data_size);
	bool decode_registry(void const *registry_data, unsigned long registry_data_size);
	bool decode_data_files(void);
	bool decode_data_file(map_descriptor *map, void const *file_data, unsigned long file_data_size);

	_RTL_CRITICAL_SECTION *m_pcs;
	unsigned __int64 m_last_file_id;
	map_descriptor m_map_array[k_map_repository_maximum_map_count];
	unsigned short m_map_count;
};

#endif // __MAP_REPOSITORY_H__
