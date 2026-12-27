#ifndef __MAP_MANAGER_H__
#define __MAP_MANAGER_H__
#pragma once

/* ---------- headers */

#include "main/map_repository.h"

/* ---------- constants */

enum
{
	k_map_path_length = 260
};

/* ---------- types */

struct s_map_synchronize_entry;

/* The names in the texts of the errors: import_map, reimport_map_from_descriptor, start_map_synchronize, map_synchronize_process, async_hash_and_validate_map, open_map_file. */
class c_map_manager : public c_map_repository
{
public:
	c_map_manager(void);

	bool initialize(void);
	bool save_maps(void);

	bool import_map(map_descriptor *map);
	bool replace_map(map_descriptor *map);
	void reimport_map_from_descriptor(map_descriptor *map);

	void set_map_path(wchar_t const *map_path);
	wchar_t const *get_map_path(void);

	/* looks for the map files in the user's folder; map_synchronize_process then hashes those that are new or have changed */
	void start_map_synchronize(void);
	void map_synchronize_process(bool asynchronous);

	bool open_map_file(s_map_id const *map_id, s_file_reference *out_file_reference);
	bool get_map_details(s_map_id const *in_map_id, map_descriptor **out_map_details);
	unsigned long get_map_ids(s_map_id *out_map_ids, unsigned long maximum_map_count);
	unsigned long get_map_ids_by_name(wchar_t const *in_map_name, s_map_id *out_map_ids, unsigned long maximum_map_count);

private:
	bool create_map_name(wchar_t const *filename, wchar_t *map_name, unsigned long map_name_length);

	s_map_synchronize_entry *m_synchronize_entries;
	wchar_t m_map_path[k_map_path_length];
};

/* ---------- globals */

extern c_map_manager g_map_manager;

#endif // __MAP_MANAGER_H__
