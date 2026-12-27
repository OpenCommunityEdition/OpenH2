#ifndef __HASHTABLE_H__
#define __HASHTABLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

typedef unsigned long (*hash_table_hash_function)(void const *key);
typedef bool (*hash_table_compare_function)(void const *key1, void const *key2);

struct s_hash_table;

/* ---------- prototypes */

s_hash_table *hash_table_new(long number_of_buckets, long maximum_elements, hash_table_hash_function hash_function, hash_table_compare_function compare_function);
void hash_table_delete(s_hash_table *table);
void hash_table_reset(s_hash_table *table);
bool hash_table_add(s_hash_table *table, void const *key, unsigned long user_data);
void const *hash_table_find(s_hash_table *table, void const *key_to_find, unsigned long *out_user_data);
unsigned long string_hash_table_hash_function(void const *string);
bool string_hash_table_compare_function(void const *string1, void const *string2);

#endif // __HASHTABLE_H__
