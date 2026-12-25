#ifndef __OBJECT_LISTS_H__
#define __OBJECT_LISTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void object_lists_initialize(void);
void object_lists_initialize_for_new_map(void);
void object_lists_dispose_from_old_map(void);
void object_lists_dispose(void);
long object_list_new(void);
short object_list_count(long object_list_index);
short object_list_count_not_dead(long object_list_index);
void object_list_add_reference(long object_list_index);
void object_list_remove_reference(long object_list_index);
void object_list_gc(void);
void object_list_delete(long list_index);
void object_list_add(long object_list_index, long object_index);
bool object_list_remove(long object_list_index, long object_index);
long object_list_get_first(long object_list_index, long *reference_index);
long object_list_get_next(long object_list_index, long *reference_index);

#endif // __OBJECT_LISTS_H__
