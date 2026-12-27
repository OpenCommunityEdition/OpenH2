#ifndef __TAG_FILE_CACHE_BUILDER_H__
#define __TAG_FILE_CACHE_BUILDER_H__
#pragma once

/* The names of this file are inferred. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"

/* ---------- types */

class c_persist_stream;
class c_sync_target;
struct tag_file_index_file;

/* Holds the resources of the tags that were postprocessed for the game, in one file on the target. */
class c_tag_file_cache_builder
{
public:
	virtual ~c_tag_file_cache_builder() {}
	virtual void clear() = 0;
	virtual void flush(c_sync_target *target) = 0;
	virtual bool file_is_valid(tag_file_index_file const *file) const = 0;
	virtual bool get_dirty_group_tags(array_template<unsigned long> *out_dirty_group_tags) const = 0;
	virtual bool remove_file(tag_file_index_file *file) = 0;
	virtual bool add_file(tag_file_index_file *file, c_sync_target *target, char const *remote_path) = 0;
	virtual bool persist(c_persist_stream *persist_stream) const = 0;
};

/* ---------- prototypes */

c_tag_file_cache_builder *tag_file_cache_builder_new(unsigned long flags, c_persist_stream *persist_stream, char const *cache_file_name);
void tag_file_cache_builder_delete(c_tag_file_cache_builder *builder);

#endif // __TAG_FILE_CACHE_BUILDER_H__
