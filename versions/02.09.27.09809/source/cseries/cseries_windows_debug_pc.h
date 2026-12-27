#ifndef __CSERIES_WINDOWS_DEBUG_PC_H__
#define __CSERIES_WINDOWS_DEBUG_PC_H__
#pragma once

/* ---------- headers */

#include "tag_files/files.h"

/* ---------- forward declarations */

struct _EXCEPTION_POINTERS;

/* ---------- prototypes */

bool create_windows_minidump(_EXCEPTION_POINTERS *exception_pointers, bool interactive);
void minidump_inject_memory_stream(char const *minidump_file_name, char const *memory_stream_file_name);
void minidump_inject_memory_streams(char **arguments);
void crash_related_file_push(char const *file_name);
void crash_related_file_pop(void);
long upload_crash_related_files_start(long maximum_file_count, s_file_reference *out_file_list);
void upload_crash_related_files_complete(void);

#endif // __CSERIES_WINDOWS_DEBUG_PC_H__
