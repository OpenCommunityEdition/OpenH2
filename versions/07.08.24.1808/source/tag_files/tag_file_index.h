#ifndef __TAG_FILE_INDEX_H__
#define __TAG_FILE_INDEX_H__
#pragma once

/* ---------- headers */

#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

class c_persist_stream;
class c_sync_target;

/* ---------- constants */

enum
{
	TAG_FILE_INDEX_VERSION = 3,
	k_maximum_tag_files_per_index = 48000
};

/* ---------- types */

/* A file of the index with its names, as the iterators return it. */
struct tag_file_index_file
{
	unsigned long group_tag;
	s_file_last_modification_date last_modification_date;
	long cache_file_block_index;
	char name[k_tag_file_name_length];
	char short_name[k_tag_file_name_length];
};

struct tag_file_index_accelerator;

struct tag_file_index_iterator
{
	void const *index;
	long next_file_index;
	long file_index;
	tag_group const *group;
	char const *key_name;
	bool match_path_prefix;
};

struct tag_file_indices_difference
{
	void const *old_index;
	void const *new_index;
	unsigned long const *forced_group_tags;
	long forced_group_tag_count;
	tag_file_index_iterator new_iterator;
	tag_file_index_iterator old_iterator;
	bool old_file_valid;
	tag_file_index_file old_file;
	bool found_in_old_index;
};

/* Where the files of a new index come from. */
typedef bool (*tag_file_index_builder_next_proc)(void *user_data, s_file_reference *file, s_file_last_modification_date *date);

struct s_tag_file_index_builder
{
	void *user_data;
	tag_file_index_builder_next_proc next_proc;
	void (*new_proc)(void *user_data);
	bool update_existing_files;
};

/* ---------- prototypes */

void *tag_file_index_load(char const *path);
void *tag_file_index_load_from_stream(c_persist_stream *persist_stream);
void tag_file_index_file_invalidate(tag_file_index_file *in_out_entry);
bool tag_file_index_save_to_stream(void const *tag_file_index, c_persist_stream *persist_stream);
long tag_file_index_file_count(void const *tag_file_index);
bool tag_file_index_get_file(void const *tag_file_index, long file_index, tag_file_index_file *file);
bool tag_file_index_update_file(void *tag_file_index, long file_index, tag_file_index_file const *file);
bool tag_file_index_save(void const *tag_file_index, char const *path);
void *tag_file_index_build(void const *old_index, char const *target_system_name, char const *directory_name, bool verbose);
void *tag_file_index_build_update(void const *old_index, char const *target_system_name, char const *directory_name, bool verbose);
void *tag_file_index_build_custom(void const *old_index, char const *target_system_name, s_tag_file_index_builder *index_builder, bool verbose);
void tag_file_index_free(void const *tag_file_index);
long tag_file_index_size(void const *tag_file_index);
void tag_file_index_set(void const *tag_file_index);
void const *tag_file_index_get();
void tag_file_index_iterator_new(tag_file_index_iterator *iterator, void const *tag_file_index, unsigned long key_group_tag, char const *key_name, bool match_path_prefix);
bool tag_file_index_iterator_next(tag_file_index_iterator *iterator, tag_file_index_file *file);
bool tag_file_indices_creator_tags_equal(void const *index0, void const *index1);
#ifdef TAG_BUILD
bool tag_file_index_matches_target(void const *tag_file_index, c_sync_target *target, unsigned long index_offset, char const *file_name);
#endif
bool tag_file_indices_target_systems_equal(void const *tag_file_index, char const *target_system_name);
void tag_file_indices_difference_new(tag_file_indices_difference *difference, void const *old_index, void const *new_index);
void tag_file_indices_difference_new_with_forced_groups(tag_file_indices_difference *difference, void const *old_index, void const *new_index, unsigned long const *forced_group_tags, long forced_group_tag_count);
bool tag_file_indices_difference_next(tag_file_indices_difference *difference, tag_file_index_file *file);
tag_file_index_accelerator *tag_file_index_accelerator_new(void const *tag_file_index);
void tag_file_index_accelerator_delete(tag_file_index_accelerator *accelerator);
char const *tag_file_index_accelerator_lookup_short_filename(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name);
bool tag_file_index_accelerator_lookup_last_modification_date(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name, s_file_last_modification_date *date);
long tag_file_index_accelerator_lookup_version(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name);

#endif // __TAG_FILE_INDEX_H__
