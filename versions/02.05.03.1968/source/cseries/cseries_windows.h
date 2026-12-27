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

/* ---------- forward declarations */

struct _CONTEXT;
struct _EXCEPTION_POINTERS;

/* ---------- prototypes */

#ifdef DEBUG
void handle_fatal_error(unsigned long exception_code, char const *exception_string);
#else
#define handle_fatal_error(exception_code, exception_string)
#endif
void system_unique_identifier_get(system_unique_identifier *identifier);
bool system_unique_identifiers_equal(system_unique_identifier const *identifier1, system_unique_identifier const *identifier2);
bool system_unique_identifier_to_string(system_unique_identifier const *in_identifier, char *out_string, long maximum_length);
bool system_unique_identifier_from_string(char const *string, system_unique_identifier *identifier);
void system_get_user_name(char *name, short size);
#ifndef _XBOX
int (__stdcall *get_proc_address(char const *library_name, char const *procedure_name))(void);
#endif
void *system_malloc_aligned(unsigned int size, long alignment_bits);
void system_free_aligned(void *aligned_pointer);
void *system_realloc_aligned(void *old_aligned_pointer, unsigned int new_size, long alignment_bits);
unsigned int system_get_used_memory_size_aligned(void *aligned_pointer);
void *system_pointer_from_aligned_pointer(void *aligned_pointer);
void system_memory_information_get(s_system_memory_information *information);
void system_show_wait_cursor(void);
void system_alert(char const *error_message);
unsigned long system_milliseconds(void);
unsigned long system_seconds(void);
int generic_exception_filter(unsigned long _exception_code, _EXCEPTION_POINTERS *exception_information);
void dump_execution_state(_CONTEXT *context);

#ifdef DEBUG
void display_debug_string(char const *string);
#endif

#endif // __CSERIES_WINDOWS_H__
