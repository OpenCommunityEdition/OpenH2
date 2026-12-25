#ifndef __NETWORK_DEBUG_DUMP_H__
#define __NETWORK_DEBUG_DUMP_H__
#pragma once

/* ---------- forward declarations */

struct s_file_reference;

/* ---------- prototypes */

void create_session_description(void);
void netdebug_upload_file(
	char const *custom_directory,
	char const *path,
	void (*update_routine)(long, long),
	void (*completion_routine)(void *),
	void *args);
inline char *file_reference_get_filename(s_file_reference const *reference, char *name);
char const *netdebug_get_sessionid(void);
char const *netdebug_get_build(void);
char const *netdebug_get_title(void);
char const *netdebug_get_system(void);
void netdebug_prefer_internet(bool prefer_internet);
bool netdebug_initialize(char const *title_string, char const *build_identifier_string, char const *system_identifier_string);
void netdebug_dispose(void);

/* ---------- inline functions */

inline char *file_reference_get_filename(
	s_file_reference const *reference,
	char *name)
{
	return file_reference_get_name(reference, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name);
}

#endif // __NETWORK_DEBUG_DUMP_H__
