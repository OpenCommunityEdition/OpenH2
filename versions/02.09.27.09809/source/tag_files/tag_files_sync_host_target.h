#ifndef __TAG_FILES_SYNC_HOST_TARGET_H__
#define __TAG_FILES_SYNC_HOST_TARGET_H__
#pragma once

/* The names of this file are inferred. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_sync_copy_file = 0,
	_sync_copy_directory
};

/* ---------- types */

struct sync_file_index_builder;

/* A file or a folder that is copied besides the tags. */
struct s_xbox_sync_file
{
	long type;
	char const *source_path;
	char const *destination_path;
	bool optional;
};

/* The place the tags are copied to. */
class c_sync_target
{
public:
	virtual bool copy_file_to(char const *local_path, char const *remote_path, bool only_if_modified) = 0;
	virtual bool copy_file_from(char const *remote_path, char const *local_path) = 0;
	virtual bool copy_directory_to(char const *local_path, char const *remote_path, bool recursive, bool only_if_modified) = 0;
	virtual bool delete_file(char const *remote_path) = 0;
	virtual bool rename_file(char const *old_remote_path, char const *new_remote_path) = 0;
	virtual bool file_exists(char const *remote_path) = 0;
	virtual bool create_file(char const *remote_path, unsigned long size, bool overwrite, bool always_set_size) = 0;
	virtual bool write_file(char const *remote_path, unsigned long offset, void const *buffer, unsigned long size) = 0;
	virtual bool read_file(char const *remote_path, unsigned long offset, void *buffer, unsigned long size, unsigned long *out_size_read) = 0;
};

/* ---------- prototypes */

bool tag_files_sync_to_target(
	unsigned long flags,
	char const *index_path,
	sync_file_index_builder *index_builder,
	s_xbox_sync_file const *extra_copy_parameters,
	long extra_copy_count,
	char const *target_name,
	char const *target_directory,
	c_sync_target *target);

/* of tag_files_sync_pc.cpp: tags that are never copied */
bool tag_files_sync_ignore_tag(unsigned long group_tag, char const *name);

#endif // __TAG_FILES_SYNC_HOST_TARGET_H__
