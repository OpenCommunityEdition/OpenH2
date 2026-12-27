#pragma once

#include "cseries/cseries.h"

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

void handle_fatal_error(unsigned long exception_code, char const *exception_string);
void *system_malloc_tracked(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
void system_free_tracked(void *pointer, char const *file, long line);
void *system_malloc_aligned(size_t size, long alignment_bits, char const *file, long line);
void *system_realloc_aligned(void *pointer, size_t size, long alignment_bits, char const *file, long line);
void system_free_aligned(void *pointer);
unsigned long system_milliseconds(void);
unsigned long system_seconds(void);
void system_get_date_and_time(char *string, short max_length, bool filename_format);
bool debugging_dialogs_enabled(void);
bool tool_upload_spawning_enabled(void);
void display_debug_string(char const *string);
void *get_library_procedure(char const *library_name, char const *procedure_name, void **out_library);
void system_unique_identifier_get(system_unique_identifier *identifier);
bool system_unique_identifiers_equal(system_unique_identifier const *identifier1, system_unique_identifier const *identifier2);
void system_get_user_name(char *name, short size);
size_t system_get_used_memory_size_aligned(void *pointer);
void system_memory_information_get(s_system_memory_information *information);
void system_show_wait_cursor(void);
void system_alert(char const *error_message);
void system_milliseconds_start_before_sign_change(unsigned long milliseconds);
__int64 system_performance_counter(void);
__int64 system_performance_frequency(void);
