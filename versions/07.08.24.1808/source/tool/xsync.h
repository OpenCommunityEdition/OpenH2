#ifndef __XSYNC_H__
#define __XSYNC_H__
#pragma once

/* ---------- headers */

#include "tag_files/files.h"

/* ---------- constants */

/* flags of tag_files_sync() */
enum
{
	_tag_files_sync_clean_bit = 0,
	_tag_files_sync_misc_bit,
	_tag_files_sync_unknown2_bit,
	_tag_files_sync_custom_bit,
	_tag_files_sync_cache_targets_bit,
	_tag_files_sync_recache_failed_tags_bit,
	_tag_files_sync_import_bit
};

/* ---------- types */

struct sync_file_index_builder
{
	void *user_data;
	bool (*next_proc)(void *user_data, s_file_reference *file, s_file_last_modification_date *date);
	void (*reset_proc)(void *user_data);
	bool update_existing_files;
};

/* ---------- prototypes */

/* of tag_files_sync_pc.cpp and import_file_index_builder.cpp; the names are guesses */
void tag_files_sync(unsigned long flags);
void tag_files_sync_custom(unsigned long flags, sync_file_index_builder *builder);
void sync_files(s_file_reference const *file_references, long file_reference_count, bool update_existing_files, unsigned long flags);

void xsync(char **arguments);
void xsync_clean(char **arguments);
void xsync_misc(char **arguments);
void xsync_magic(char **arguments);
void xsync_track_debug(char **arguments);
void xsync_recache_failed_tags(char **arguments);
void xsync_list(char **arguments);
void xsync_list_only_newer(char **arguments);

#endif // __XSYNC_H__
