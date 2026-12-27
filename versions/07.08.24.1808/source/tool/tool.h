#ifndef __TOOL_H__
#define __TOOL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"

/* ---------- macros */

#define tool_tag_block_resize(file, line, block, element_count) \
	tool_tag_block_resize_internal(block, element_count, #element_count, file, line)

#define tool_tag_block_add_element(file, line, block) \
	tool_tag_block_add_element_internal(block, file, line)

#define tool_duplicate_recursive_tag_block_elements(file, line, source_block, destination_block) \
	tool_duplicate_recursive_tag_block_elements_internal(source_block, destination_block, file, line)

#define tool_tag_data_resize(file, line, data, size) \
	tool_tag_data_resize_internal(data, size, #size, file, line)

/* ---------- types */

typedef bool (*import_file_proc)(s_file_reference *file, void *user_data);
typedef void (*import_done_proc)(void *user_data);
typedef bool (*import_get_tag_file_proc)(s_file_reference const *file, s_file_reference *tag_file);

struct import_definition
{
	char const *name; // the extension of the files to take, without the dot; an empty one takes every file
	import_file_proc import_file;
	import_done_proc import_done;
	import_get_tag_file_proc get_tag_file;
};

/* ---------- prototypes */

bool tool_can_save_tag(long tag_index, bool silent);

void tool_tag_block_resize_internal(tag_block *block, long element_count, char const *element_count_string, char const *file, long line);
long tool_tag_block_add_element_internal(tag_block *block, char const *file, long line);
void tool_duplicate_recursive_tag_block_elements_internal(tag_block const *source_block, tag_block *destination_block, char const *file, long line);
void tool_tag_data_resize_internal(tag_data *data, unsigned long size, char const *size_string, char const *file, long line);

bool tool_build_paths(wchar_t const *source_name, char const *data_directory_name, s_file_reference *directory, wchar_t *tag_directory_name, wchar_t *tag_name);
bool tool_import_file_needed(tag_block const *import_info_block, s_file_reference const *file);
bool tool_import_files_needed(tag_block const *import_info_block, import_definition const *definitions, short definition_count, s_file_reference const *directory);

import_definition *get_import_definition_from_definitions(import_definition *definitions, short definition_count, s_file_reference const *file);
bool use_import_definitions(import_definition *definitions, short definition_count, s_file_reference const *directory, void *user_data, bool only_last_file);
void data_change_watch_with_import_definitions(import_definition *definitions, short definition_count, s_file_reference const *directory, void *user_data);

void tool_progress_initialize(void);
void tool_progress_dispose(void);
void tool_progress_set_persistent(bool persistent);

#endif // __TOOL_H__
