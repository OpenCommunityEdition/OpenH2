#ifndef __PC_FILE_SYSTEM_H__
#define __PC_FILE_SYSTEM_H__
#pragma once

/* ---------- constants */

/* The assertions name only k_file_type_count; the other names are ours, after the folders in the table of pc_file_system.cpp. */
enum e_file_type
{
	_file_type_saved_games = 0,      /* local application data, "Microsoft\Halo 2\Saved Games" */
	_file_type_local_maps,           /* local application data, "Microsoft\Halo 2\Maps" */
	_file_type_secondary,            /* local application data, "Microsoft\Halo 2\Secondary" */
	_file_type_documents,            /* documents, "Halo 2" */
	_file_type_maps,                 /* documents, "My Games\Halo 2\Maps" */
	_file_type_my_games,             /* documents, "My Games\Halo 2" */
	_file_type_screenshots,          /* documents, "My Games\Halo 2\Screenshots" */
	_file_type_map_data_files,       /* documents, "My Games\Halo 2\Maps\Data Files" */
	k_file_type_count
};

/* ---------- prototypes */

/* Builds the path of a file of that type in a buffer of 260 characters and creates its directories. */
bool pc_file_system_get_path(e_file_type type, wchar_t const *file_name, wchar_t *full_path, bool append_separator);
bool pc_file_system_get_root(e_file_type type, wchar_t *root_path);

#endif // __PC_FILE_SYSTEM_H__
