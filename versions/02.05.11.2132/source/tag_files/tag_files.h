#ifndef __TAG_FILES_H__
#define __TAG_FILES_H__
#pragma once

/* ---------- constants */

enum
{
	TAG_STRING_LENGTH = 31,
	TAG_FILE_NAME_LENGTH = 255
};

/* ---------- types */

struct file_reference;

/* ---------- globals */

#ifdef TAG_BUILD
struct byte_swap_definition;

extern byte_swap_definition tag_header_bs_definition;
#endif

/* ---------- prototypes */

void tag_files_open(void);
void tag_files_close(void);
void tag_files_flush(void);
bool tag_file_new(unsigned long group_tag, char const *name);
bool tag_file_open(unsigned long group_tag, char const *name, bool *read_only, unsigned long *checksum, bool fail_silently, long *result_code);
bool tag_file_seek(long position);
bool tag_file_read(long position, long size, bool fail_silently, void *buffer);
bool tag_file_write(long position, long size, void *buffer);
bool tag_file_current_checksum(unsigned long *out_checksum);
bool tag_file_needs_byteswapping(void);
bool tag_file_has_broken_field_set_definitions(void);
unsigned long group_name_to_group_tag(char const *group_name);
char const *tag_files_get_root_directory_path(void);
bool tag_file_get_file_reference(file_reference *reference, unsigned long group_tag, char const *name);
char const *tag_name_strip_path(char const *name);
bool tag_file_report_error(bool fatal, long *worst_error, long error);
bool tag_file_read_only(unsigned long group_tag, char const *name);
bool tag_file_exists(unsigned long group_tag, char const *name);
void tag_file_get_path(unsigned long group_tag, char const *name, char *path);

#endif // __TAG_FILES_H__
