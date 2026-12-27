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

struct file_reference;

/* ---------- types */

typedef void (*file_change_callback)(void *context, file_change_type type, file_reference const *file);

/* ---------- prototypes */

void file_change_watch_initialize(void);
void file_change_watch_dispose(void);
#ifdef SAPIEN_BUILD
void file_change_watch_update(bool *scenario_changed, bool *resources_saved);
#endif // SAPIEN_BUILD
unsigned long file_change_watch_create(file_reference const *directory);
void file_change_watch_delete(unsigned long watch);
void file_change_watch_do_work(unsigned long watch, file_change_callback callback, void *context, bool wait, bool *enter_pressed);
void file_change_watch_update(bool *scenario_changed, bool *resources_saved);

#endif // __FILE_CHANGE_WATCH_H__
