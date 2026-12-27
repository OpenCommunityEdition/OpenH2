#ifndef __SORT_H__
#define __SORT_H__
#pragma once

/* ---------- types */

typedef bool (*sort_2byte_compare_function)(short a, short b, void const *compare_data);
typedef bool (*sort_4byte_compare_function)(long a, long b, void const *compare_data);
typedef bool (*sort_elements_compare_function)(void const *a, void const *b, void const *compare_data);

typedef long (*bsearch_4byte_compare_function)(long key, long value, void const *compare_data);
typedef long (*bsearch_elements_compare_function)(void const *key, void const *element, void const *compare_data);

/* ---------- prototypes */

void qsort_4byte(void *base, unsigned int num, bool (*compare)(long, long, void const *), void const *compare_data);
void qsort_2byte(void *base, unsigned int num, bool (*compare)(short, short, void const *), void const *compare_data);
void qsort_elements(void *base, unsigned int num, unsigned int element_size, bool (*compare)(void const *, void const *, void const *), void const *compare_data);
long bsearch_4byte(long key_val, long const *base, long count, long (*compare)(long, long, void const *), void const *compare_data);
long bsearch_elements(void const *key_val, void const *base, long count, long element_size, long (*compare)(void const *, void const *, void const *), void const *compare_data);

#endif // __SORT_H__
