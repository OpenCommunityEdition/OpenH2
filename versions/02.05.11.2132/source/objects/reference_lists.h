#ifndef __REFERENCE_LISTS_H__
#define __REFERENCE_LISTS_H__
#pragma once

/* ---------- headers */

#include "memory/data.h"

/* ---------- forward declarations */

struct s_data_array;

/* ---------- types */

struct data_reference
{
	short identifier;
	long datum_index;
	long next_reference_index;
};

/* ---------- prototypes */

void reference_list_delete(s_data_array *array, long first_reference_index);
s_data_array *reference_list_new(char const *name, long maximum_count);
long reference_list_get_next_datum_index(s_data_array *array, long *reference_index);
void reference_list_add(s_data_array *array, long *first_reference_index, long datum_index);
void reference_list_remove(s_data_array *array, long *first_reference_index, long datum_index);
void reference_list_copy(s_data_array *result, s_data_array const *source);

#endif // __REFERENCE_LISTS_H__
