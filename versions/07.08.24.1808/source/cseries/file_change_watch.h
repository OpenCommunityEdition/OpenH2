#ifndef __FILE_CHANGE_WATCH_H__
#define __FILE_CHANGE_WATCH_H__
#pragma once

/* ---------- constants */

enum file_change_type
{
	_file_change_type_none = 0,
	_file_change_type_added,
	_file_change_type_removed,
	_file_change_type_modified,
	_file_change_type_renamed_from,
	_file_change_type_renamed_to
};

/* ---------- forward declarations */

struct s_file_reference;

/* ---------- types */

typedef void (*file_change_callback)(void *context, file_change_type type, s_file_reference const *file);

/* ---------- prototypes */

void file_change_watch_initialize(void);
void file_change_watch_dispose(void);
unsigned long file_change_watch_create(s_file_reference const *directory, bool recursive);
void file_change_watch_delete(unsigned long watch);
void file_change_watch_do_work(unsigned long watch, file_change_callback callback, void *context, bool wait, bool *enter_pressed);

#endif // __FILE_CHANGE_WATCH_H__
