#ifndef __TAG_FILE_SYSTEM_H__
#define __TAG_FILE_SYSTEM_H__
#pragma once

/* ---------- constants */

enum
{
	TAG_FILE_SYSTEM_SIGNATURE = 'tfs!',
	TAG_FILE_SYSTEM_VERSION = 0
};

/* ---------- types */

class c_persist_stream;
class c_sync_target;

/* What stands before the index in the file of a tag file system: the index of the tags, and the index of the tag file cache behind it. */
struct s_tag_file_system_header
{
	unsigned long signature;
	long version;
	unsigned long index_offset;
	unsigned long index_size;
	unsigned long cache_index_size;
	unsigned long cache_index_offset;
};

/* ---------- prototypes */

bool tag_file_system_read_index(c_persist_stream *persist_stream, s_tag_file_system_header *header, void **out_tag_file_index);

#ifdef TAG_BUILD
/* The name is a guess: does the target have a tag file system with this index? */
bool tag_file_system_matches_target(void const *tag_file_index, c_sync_target *target, char const *file_name);
#endif

#endif // __TAG_FILE_SYSTEM_H__
