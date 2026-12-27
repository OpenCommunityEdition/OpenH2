#ifndef __SOURCE_CONTROL_H__
#define __SOURCE_CONTROL_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"

/* ---------- constants */

/* the status of a file */
enum
{
	_source_control_file_controlled_bit = 0,
	_source_control_file_checked_out_bit,
	_source_control_file_checked_out_by_others_bit,
	_source_control_file_different_bit
};

/* ---------- types */

struct s_source_control_path
{
	operator char *()
	{
		return path;
	}

	char path[256];
};

struct s_source_control_file
{
	char name[256];
	unsigned long flags;
};

/* ---------- prototypes/SOURCE_CONTROL_SOURCE_DEPOT.CPP */

void source_control_initialize(void);
void source_control_dispose(void);
bool source_control_initialized(void);
bool source_control_connect(bool connect);
bool source_control_logged_on(void);
char const *source_control_get_error(void);

bool source_control_get_directory_contents(char const *path, array_template<s_source_control_path> *directories, array_template<s_source_control_file> *files);
void source_control_show_history(char const *path);
unsigned long source_control_get_file_flags(char const *path);
bool source_control_get_files_flags(array_template<s_source_control_path> const *paths, array_template<unsigned long> *flags);
bool source_control_read_file(char const *path, array_template<byte> *contents);

bool source_control_get_latest_file(char const *path);
bool source_control_checkout_file(char const *path);
#ifdef TAG_BUILD
/* the library of Source Depot is loaded at first use */
void source_control_initialize(void);
bool source_control_connect(bool connect);
void source_control_dispose(void);
void source_control_set_silent(bool silent);
bool source_control_silent(void);
#endif
bool source_control_undo_checkout_file(char const *path);
bool source_control_checkin_file(char const *path);
bool source_control_update_file(char const *path);
bool source_control_move_file(char const *old_path, char const *new_path);

bool source_control_get_latest_files(array_template<s_source_control_path> const *paths);
bool source_control_checkout_files(array_template<s_source_control_path> const *paths);
bool source_control_undo_checkout_files(array_template<s_source_control_path> const *paths);
bool source_control_checkin_files(array_template<s_source_control_path> const *paths);

/* what only blam has */
void source_control_clear_error(void);
void source_control_reconnect(void);
bool source_control_update_files(array_template<s_source_control_path> const *paths);
bool source_control_add_files(array_template<s_source_control_path> const *paths);
bool source_control_checkin_and_checkout_files(array_template<s_source_control_path> const *paths);

#endif // __SOURCE_CONTROL_H__
