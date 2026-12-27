#ifndef __TOOL_FILES_WINDOWS_H__
#define __TOOL_FILES_WINDOWS_H__
#pragma once

/* ---------- prototypes */

bool xbox_initialize_connection(char const *xbox_name);
bool xbox_terminate_connection(void);
bool xbox_get_target_system_name(char *name, long maximum_length);
void xbox_set_root_directory(char const *root_directory);
bool xbox_copy_file_from(char const *remote_file_name, char const *local_file_name);
bool xbox_copy_file_to(char const *local_file_name, char const *remote_file_name, bool only_if_modified);
bool xbox_copy_directory_to(char const *local_directory, char const *remote_directory, bool recursive, bool only_if_modified);
bool xbox_make_directory(char const *remote_directory);
bool xbox_delete_file(char const *remote_file_name);
bool xbox_is_secure(void);
bool xbox_add_user_access(char const *user_name, unsigned long access);
void get_machine_list_from_source_safe(char **local_path_to_machine_list);
bool update_xbox_security_with_machine_list(char const *xbox_name, char const *machine_list_file_name);

#endif // __TOOL_FILES_WINDOWS_H__
