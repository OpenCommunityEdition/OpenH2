#ifndef __TAG_IMPORT_DEFINITIONS_H__
#define __TAG_IMPORT_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "tag_files/files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_FILES_PER_TAG_IMPORT_INFO = 1024,
	MAXIMUM_TAG_IMPORT_FILE_ZIPPED_DATA_SIZE_IN_BYTES = 128 * MEG,
	TAG_IMPORT_STRING_LENGTH = 32,
	TAG_IMPORT_LONG_STRING_LENGTH = 256
};

/* ---------- types */

/* a source file, as it was when the tag was imported */
struct tag_import_file
{
	char path[TAG_IMPORT_LONG_STRING_LENGTH];
	char modification_date[TAG_IMPORT_STRING_LENGTH];
	s_file_last_modification_date file_date;
	byte unused0[88];
	long checksum;
	long size;
	tag_data zipped_data;
	byte unused1[128];
};

/* who imported a tag, when, with which build and from which files */
struct tag_import_info
{
	long build;
	char version[TAG_IMPORT_LONG_STRING_LENGTH];
	char import_date[TAG_IMPORT_STRING_LENGTH];
	char culprit[TAG_IMPORT_STRING_LENGTH];
	byte unused0[96];
	char import_time[TAG_IMPORT_STRING_LENGTH];

	/* only between tag_import_begin() and tag_import_end() */
	long import_start_milliseconds;
	tag_block files;
	byte unused1[128];
};

/* ---------- prototypes */

#ifdef TAG_BUILD
bool tag_import_check_previous_version(tag_block const *import_info_block);
bool tag_import_begin(tag_block *import_info_block);
bool tag_import_add_file(tag_block *import_info_block, s_file_reference *file);
void tag_import_end(tag_block *import_info_block);
long tag_import_build_checksum(tag_import_info const *import_info);
bool tag_import_extract_to_file(tag_block const *import_info_block, long file_index, s_file_reference *file);

/* ---------- globals */

extern tag_block_definition global_tag_import_info_block;
#endif

#endif // __TAG_IMPORT_DEFINITIONS_H__
