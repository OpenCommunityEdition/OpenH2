#ifndef __TAG_FILES_SYNC_H__
#define __TAG_FILES_SYNC_H__
#pragma once

/* ---------- prototypes */

#ifdef TAG_BUILD
void tag_files_sync_initialize(void);
void tag_files_sync_dispose(void);
#endif
void tag_files_sync_idle(void);

#ifdef TAG_BUILD
void tag_files_sync_get_xbox_directory(char *directory, long maximum_length);
bool xbox_initialize_connection(char const *xbox_name);
void xbox_set_root_directory(char const *root_directory);
#endif

#endif // __TAG_FILES_SYNC_H__
