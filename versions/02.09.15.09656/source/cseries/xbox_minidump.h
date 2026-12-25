#ifndef __XBOX_MINIDUMP_H__
#define __XBOX_MINIDUMP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_exception_information;
struct s_file_reference;

/* ---------- prototypes */

long upload_minidump_start(long maximum_file_count, s_file_reference *out_file_list);
void upload_minidump_complete(void);
long minidump_from_exception(char const *minidump_file_name, char const *memory_stream_file_name, unsigned long exception_code, s_exception_information const *exception_information);
void minidump_now(char const *minidump_file_name, char const *memory_stream_file_name);

/* ---------- globals */

extern "C"
{
	extern char const *k_crash_minidump_file_path;
	extern char const *k_crash_minidump_memory_stream_file_path;
}

#endif // __XBOX_MINIDUMP_H__
