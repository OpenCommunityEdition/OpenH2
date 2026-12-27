#ifndef __USER_INTERFACE_MEMORY_H__
#define __USER_INTERFACE_MEMORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_ui_allocation_marker
{
	_ui_allocation_marker_dummy = 0
};

/* ---------- macros */

// Release versions leave out where the allocation was made.
#ifdef DEBUG
#define UI_NEW(file, line) new(file, line, _ui_allocation_marker_dummy)
#define UI_MALLOC(size, file, line) user_interface_malloc_tracked(size, file, line)
#else
#define UI_NEW(file, line) new(_ui_allocation_marker_dummy)
#define UI_MALLOC(size, file, line) user_interface_malloc(size)
#define user_interface_data_new_tracked(name, maximum_count, size, file, line) user_interface_data_new(name, maximum_count, size)
#endif

/* ---------- forward declarations */

class c_allocation_base;
enum e_map_memory_configuration;
struct s_data_array;

/* ---------- prototypes */

c_allocation_base *get_user_interface_allocation(void);
void user_interface_memory_initialize(e_map_memory_configuration memory_configuration);
void user_interface_memory_dispose(void);
void user_interface_memory_dump(char const *prefix);
void *user_interface_malloc_tracked(unsigned int size, char const *file, long line);
void *user_interface_calloc_tracked(unsigned int size, char const *file, long line);
void *user_interface_realloc_tracked(void *ptr, unsigned int size, char const *file, long line);
s_data_array *user_interface_data_new_tracked(char const *name, long maximum_count, long size, char const *file, long line);
#ifdef DEBUG
void *operator new(unsigned int size, char const *file, long line, e_ui_allocation_marker marker);
void operator delete(void *ptr, char const *file, long line, e_ui_allocation_marker marker);
#else
void *user_interface_malloc(unsigned int size);
void *operator new(unsigned int size, e_ui_allocation_marker marker);
void operator delete(void *ptr, e_ui_allocation_marker marker);
#endif
void user_interface_free(void *ptr);
c_allocation_base *user_interface_memory_allocation(void);

template<typename t_type>
inline void ui_track_delete(t_type *object)
{
	match_assert("e:\\h2v\\main\\source\\interface\\user_interface_memory.h", 74, object);
	object->~t_type();
	user_interface_free(object);
}

/* ---------- globals */

extern bool g_display_ui_memory;

#endif // __USER_INTERFACE_MEMORY_H__
