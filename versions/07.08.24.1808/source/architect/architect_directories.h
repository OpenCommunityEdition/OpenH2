#ifndef __ARCHITECT_DIRECTORIES_H__
#define __ARCHITECT_DIRECTORIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

/* The assertions name only the file architect\architect_directories.cpp; the names of the functions are ours.
   A size is in characters, the maximum is MAX_PATH. */

bool architect_find_file(wchar_t const *file_name, wchar_t *full_path);
bool architect_set_override_directory(wchar_t const *path);
bool architect_get_override_directory(wchar_t *path, unsigned long const &size);
bool architect_dispose_override_directory(void);
bool architect_get_personal_directory(wchar_t *path, unsigned long const &size);
wchar_t const *architect_personal_directory(void);
bool architect_get_tools_directory(wchar_t *path, unsigned long const &size);
wchar_t const *architect_tools_directory(void);
bool architect_get_root_directory(wchar_t *path, unsigned long const &size);
bool architect_get_root_directory(char *path, unsigned long const &size);
wchar_t const *architect_root_directory(void);
bool architect_set_root_directory(wchar_t const *path);

#endif // __ARCHITECT_DIRECTORIES_H__
