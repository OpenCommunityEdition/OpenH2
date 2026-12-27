#ifndef __TAG_FILES_XBOX_H__
#define __TAG_FILES_XBOX_H__
#pragma once

/* ---------- constants */

enum
{
	_tag_files_xbox_synchronize_clean_bit = 0,
	_tag_files_xbox_synchronize_robust_bit,
	_tag_files_xbox_synchronize_misc_bit,
	NUMBER_OF_TAG_FILES_XBOX_SYNCHRONIZE_FLAGS
};

/* ---------- forward declarations */

struct s_tag_file_index_builder;
struct file_last_modification_date;

/* ---------- prototypes */

void tag_files_xbox_load_index_file(void);
void tag_files_xbox_unload_index_file(void);
char const *tag_files_xbox_long_name_to_short_name(unsigned long group_tag, char const *long_name);
bool tag_files_xbox_synchronize_xbox_with_pc(unsigned long flags);
#ifndef _XBOX
bool tag_files_xbox_get_last_modification_date(unsigned long group_tag, char const *long_name, file_last_modification_date *date);
bool tag_files_xbox_synchronize_xbox_with_pc_custom(unsigned long flags, s_tag_file_index_builder *index_builder);
void xsync_get_directory(char *directory);
#endif
void tag_files_xbox_reload_changed_tags(void);

#endif // __TAG_FILES_XBOX_H__
