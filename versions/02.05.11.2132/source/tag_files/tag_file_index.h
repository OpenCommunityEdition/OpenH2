#ifndef __TAG_FILE_INDEX_H__
#define __TAG_FILE_INDEX_H__
#pragma once

/* ---------- headers */

#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	TAG_FILE_INDEX_VERSION = 2,
	MAXIMUM_TAG_FILES_PER_INDEX = 24000
};

/* ---------- types */

/* An entry of the index file ends after the two strings, this is the largest it can be. */
struct tag_file_index_file
{
	unsigned long group_tag;
	file_last_modification_date last_modification_date;
	char name[TAG_FILE_NAME_LENGTH + 1];
	char short_name[TAG_FILE_NAME_LENGTH + 1];
};

struct tag_file_index_accelerator;

struct tag_file_index_iterator
{
	void const *index;
	unsigned long offset;
	tag_group const *group;
	char const *key_name;
	bool match_path_prefix;
};

struct tag_file_indices_difference
{
	void const *old_index;
	void const *new_index;
	tag_file_index_iterator new_iterator;
	tag_file_index_iterator old_iterator;
	bool old_file_valid;
	tag_file_index_file old_file;
};

/* Where the files of a new index come from. */
typedef bool (*tag_file_index_builder_next_proc)(void *user_data, file_reference *file, file_last_modification_date *date);

struct s_tag_file_index_builder
{
	void *user_data;
	tag_file_index_builder_next_proc next_proc;
	bool update_existing_files;
};

/* ---------- prototypes */

void *tag_file_index_load(char const *path);
bool tag_file_index_save(void const *tag_file_index, char const *path);
void *tag_file_index_build(void const *old_index, char const *target_system_name, char const *directory, bool verbose);
void *tag_file_index_build_custom(void const *old_index, char const *target_system_name, s_tag_file_index_builder *index_builder, bool verbose);
void tag_file_index_free(void const *tag_file_index);
long tag_file_index_size(void const *tag_file_index);
void tag_file_index_set(void const *tag_file_index);
void const *tag_file_index_get();
void tag_file_index_iterator_new(tag_file_index_iterator *iterator, void const *tag_file_index, unsigned long key_group_tag, char const *key_name, bool match_path_prefix);
bool tag_file_index_iterator_next(tag_file_index_iterator *iterator, tag_file_index_file *file);
bool tag_file_indices_creator_tags_equal(void const *index0, void const *index1);
bool tag_file_indices_target_systems_equal(void const *tag_file_index, char const *target_system_name);
void tag_file_indices_difference_new(tag_file_indices_difference *difference, void const *old_index, void const *new_index);
bool tag_file_indices_difference_next(tag_file_indices_difference *difference, tag_file_index_file *file);
tag_file_index_accelerator *tag_file_index_accelerator_new(void const *tag_file_index);
void tag_file_index_accelerator_delete(tag_file_index_accelerator *accelerator);
char const *tag_file_index_accelerator_lookup_short_filename(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name);
bool tag_file_index_accelerator_lookup_last_modification_date(tag_file_index_accelerator const *accelerator, unsigned long group_tag, char const *name, file_last_modification_date *date);

#endif // __TAG_FILE_INDEX_H__
