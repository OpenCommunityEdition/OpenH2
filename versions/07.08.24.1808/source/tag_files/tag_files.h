#ifndef __TAG_FILES_H__
#define __TAG_FILES_H__
#pragma once

#ifdef TAG_BUILD

/* ---------- constants */

enum
{
	TAG_STRING_LENGTH = 31,
	TAG_FILE_NAME_LENGTH = 255,
	k_tag_file_name_length = TAG_FILE_NAME_LENGTH + 1
};

#endif

/* ---------- forward declarations */

#ifdef TAG_BUILD
struct byte_swap_definition;
struct s_file_reference;
#endif


enum string_id;

/* ---------- types */

#ifndef TAG_BUILD
class c_single_tag_file
{
private:
	static long const k_max_buffer_size;
};
#endif // TAG_BUILD

/* ---------- prototypes */

bool tag_file_report_error(bool fatal, long *worst_error, long error);
string_id string_id_number(long index);
char const *tag_name_strip_path(char const *name);
wchar_t const *tag_name_strip_path(wchar_t const *name);

#ifdef TAG_BUILD
bool tag_files_open(void);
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
bool tag_file_has_old_string_ids(void);
bool tag_file_has_useless_padding(void);
bool tag_file_read_failed(void);
unsigned long group_name_to_group_tag(char const *group_name);
char const *tag_files_get_root_directory_path(void);
bool tag_file_get_file_reference(s_file_reference *reference, unsigned long group_tag, char const *name);
#ifdef TAG_BUILD
bool tag_file_set_writeable(unsigned long group_tag, char const *name, bool writeable);
#endif
bool tag_file_report_error(bool fatal, long *worst_error, long error);
bool tag_file_read_only(unsigned long group_tag, char const *name);
bool tag_file_has_old_string_ids(void);
bool tag_file_has_useless_padding(void);
bool tag_file_set_writeable(unsigned long group_tag, char const *name, bool writeable);
bool tag_file_create_unique_name(unsigned long group_tag, char const *base_name, char *out_tag_name, char *out_path);
bool tag_file_checksum(unsigned long group_tag, char const *name, unsigned long *out_checksum);
bool tag_file_exists(unsigned long group_tag, char const *name);
void tag_file_get_path(unsigned long group_tag, char const *name, char *path);

/* ---------- globals */

extern byte_swap_definition tag_header_bs_definition;
#endif

#endif // __TAG_FILES_H__
