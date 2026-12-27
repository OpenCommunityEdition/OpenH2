#ifndef __CSERIES_WINDOWS_H__
#define __CSERIES_WINDOWS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- macros */

#ifndef DEBUG
#define display_debug_string(string) ((void)0)
#endif

/* ---------- types */

struct system_unique_identifier
{
	byte data[16];
};

struct s_system_memory_information
{
	long free;
	long total;
	long tracked_heap_size;
	long tracked_nonheap_size;
};

/* ---------- prototypes */

#ifdef DEBUG
void handle_fatal_error(unsigned long exception_code, char const *exception_string);
#else
#define handle_fatal_error(exception_code, exception_string)
#endif
void system_unique_identifier_get(system_unique_identifier *identifier);
#ifdef TAG_BUILD
bool system_unique_identifier_to_string(system_unique_identifier const *in_identifier, char *out_string, long maximum_length);
#endif
bool system_unique_identifiers_equal(system_unique_identifier const *identifier1, system_unique_identifier const *identifier2);
void system_get_user_name(char *name, short size);
void *system_malloc_tracked(unsigned int size, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void system_free_tracked(void *pointer, char const *source_file, long source_line);
void *system_malloc_aligned(unsigned int size, long alignment_bits);
void system_free_aligned(void *aligned_pointer);
void *system_realloc_aligned(void *old_aligned_pointer, unsigned int new_size, long alignment_bits);
unsigned int system_get_used_memory_size_aligned(void *aligned_pointer);
void system_memory_information_get(s_system_memory_information *information);
void system_show_wait_cursor(void);
void system_alert(char const *error_message);
void system_alert(wchar_t const *error_message);
void system_milliseconds_start_before_sign_change(unsigned long milliseconds);
unsigned long system_milliseconds(void);
unsigned long system_seconds(void);
void system_get_date_and_time(char *string, short max_length, bool filename_format);
#ifndef _XBOX
void *get_library_procedure(char const *library_name, char const *procedure_name);
bool debugging_dialogs_enabled(void);
bool tool_upload_spawning_enabled(void);
#endif

#ifdef DEBUG
void display_debug_string(char const *string);
#endif

#endif // __CSERIES_WINDOWS_H__
