#define CSERIES_ASSERT_ACTION_LOOP
/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h"

/* ---------- constants */

enum
{
	/* both from the CRT's qsort.c */
	k_sort_cutoff = 8,
	k_sort_stack_size = 30
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\sort.cpp"

/* Uses int_copy and element_size of the function it is in. */
#define swap_elements(a, b, line) \
	if (int_copy) \
	{ \
		long c = element_size / sizeof(long); \
		long *pa = (long *)(a); \
		long *pb = (long *)(b); \
		\
		match_assert(THIS_FILE, line, c > 0); \
		do \
		{ \
			long t = *pa; \
			\
			*pa++ = *pb; \
			*pb++ = t; \
		} \
		while (--c > 0); \
	} \
	else \
	{ \
		long c = element_size; \
		char *pa = (char *)(a); \
		char *pb = (char *)(b); \
		\
		match_assert(THIS_FILE, line, c > 0); \
		do \
		{ \
			char t = *pa; \
			\
			*pa++ = *pb; \
			*pb++ = t; \
		} \
		while (--c > 0); \
	}

/* ---------- types */

template<typename t_type>
class templated_sort
{
public:
	void qsort(t_type *base, unsigned long num, bool (*compare)(t_type, t_type, void const *), void const *compare_data);
	void shortsort(t_type *lo, t_type *hi, bool (*compare)(t_type, t_type, void const *), void const *compare_data);
};

/* ---------- prototypes */

static void shortsort_elements(char *lo, char *hi, unsigned int element_size, bool int_copy, sort_elements_compare_function compare, void const *compare_data);

/* ---------- code */

void qsort_4byte(void *base, unsigned int num, sort_4byte_compare_function compare, void const *compare_data)
{
	templated_sort<long> sort;

	sort.qsort((long *)base, num, compare, compare_data);
}

void qsort_2byte(void *base, unsigned int num, sort_2byte_compare_function compare, void const *compare_data)
{
	templated_sort<short> sort;

	sort.qsort((short *)base, num, compare, compare_data);
}

void qsort_elements(void *base, unsigned int num, unsigned int element_size, sort_elements_compare_function compare, void const *compare_data)
{
	char *lo, *hi;
	char *mid;
	char *loguy, *higuy;
	unsigned long size;
	char *lostk[k_sort_stack_size], *histk[k_sort_stack_size];
	long stkptr;
	bool int_copy;

	if (num < 2 || element_size == 0)
	{
		return;
	}

	stkptr = 0;
	int_copy = element_size % sizeof(long) == 0 && (size_t)base % sizeof(long) == 0;

	lo = (char *)base;
	hi = (char *)base + (num - 1) * element_size;

recurse:

	size = (hi - lo) / element_size + 1;

	if (size <= k_sort_cutoff)
	{
		shortsort_elements(lo, hi, element_size, int_copy, compare, compare_data);
	}
	else
	{
		mid = lo + (size / 2) * element_size;
		swap_elements(mid, lo, 338);

		loguy = lo;
		higuy = hi + element_size;

		for (;;)
		{
			do
			{
				loguy += element_size;
			}
			while (loguy <= hi && !compare(loguy, lo, compare_data));

			do
			{
				higuy -= element_size;
			}
			while (higuy > lo && !compare(lo, higuy, compare_data));

			if (higuy < loguy)
			{
				break;
			}

			swap_elements(loguy, higuy, 387);
		}

		swap_elements(lo, higuy, 401);

		if (higuy - 1 - lo >= hi - loguy)
		{
			if (lo + element_size < higuy)
			{
				lostk[stkptr] = lo;
				histk[stkptr] = higuy - element_size;
				++stkptr;
			}

			if (loguy < hi)
			{
				lo = loguy;
				goto recurse;
			}
		}
		else
		{
			if (loguy < hi)
			{
				lostk[stkptr] = loguy;
				histk[stkptr] = hi;
				++stkptr;
			}

			if (lo + element_size < higuy)
			{
				hi = higuy - element_size;
				goto recurse;
			}
		}
	}

	--stkptr;
	if (stkptr >= 0)
	{
		lo = lostk[stkptr];
		hi = histk[stkptr];
		goto recurse;
	}
}

static void shortsort_elements(char *lo, char *hi, unsigned int element_size, bool int_copy, sort_elements_compare_function compare, void const *compare_data)
{
	char *p, *max;

	while (hi > lo)
	{
		max = lo;
		for (p = lo + element_size; p <= hi; p += element_size)
		{
			if (compare(p, max, compare_data))
			{
				max = p;
			}
		}

		swap_elements(max, hi, 497);
		hi -= element_size;
	}
}

long bsearch_4byte(long key_val, long const *base, long count, bsearch_4byte_compare_function compare, void const *compare_data)
{
	long const key = key_val;
	long const *base_ptr = base;
	long const *ptr;
	long limit;
	long cmp_val;

	for (limit = count; limit != 0; limit >>= 1)
	{
		ptr = base_ptr + (limit >> 1);
		cmp_val = compare(key, *ptr, compare_data);
		if (cmp_val == 0)
		{
			return ptr - base;
		}
		else if (cmp_val > 0)
		{
			base_ptr = ptr + 1;
			limit--;
		}
	}

	return NONE;
}

long bsearch_elements(void const *key_val, void const *base, long count, long element_size, bsearch_elements_compare_function compare, void const *compare_data)
{
	char const *base_ptr = (char const *)base;
	char const *ptr;
	long limit;
	long cmp_val;

	for (limit = count; limit != 0; limit >>= 1)
	{
		ptr = base_ptr + (limit >> 1) * element_size;
		cmp_val = compare(key_val, ptr, compare_data);
		if (cmp_val == 0)
		{
			return (ptr - (char const *)base) / element_size;
		}
		else if (cmp_val > 0)
		{
			base_ptr = ptr + element_size;
			limit--;
		}
	}

	return NONE;
}

/* ---------- templates */

template<typename t_type>
void templated_sort<t_type>::qsort(t_type *base, unsigned long num, bool (*compare)(t_type, t_type, void const *), void const *compare_data)
{
	t_type swap_space;
	t_type *lo, *hi;
	t_type *mid;
	t_type *loguy, *higuy;
	unsigned long size;
	t_type *lostk[k_sort_stack_size], *histk[k_sort_stack_size];
	long stkptr;

	if (num < 2)
	{
		return;
	}
	else
	{
		stkptr = 0;

		lo = base;
		hi = base + (num - 1);

recurse:

		size = (hi - lo) + 1;

		if (size <= k_sort_cutoff)
		{
			shortsort(lo, hi, compare, compare_data);
		}
		else
		{
			mid = lo + size / 2;
			swap_space = *mid;
			*mid = *lo;
			*lo = swap_space;

			loguy = lo;
			higuy = hi + 1;

			for (;;)
			{
				do
				{
					loguy++;
				}
				while (loguy <= hi && !compare(*loguy, *lo, compare_data));

				do
				{
					higuy--;
				}
				while (higuy > lo && !compare(*lo, *higuy, compare_data));

				if (higuy < loguy)
				{
					break;
				}

				swap_space = *loguy;
				*loguy = *higuy;
				*higuy = swap_space;
			}

			swap_space = *lo;
			*lo = *higuy;
			*higuy = swap_space;

			if (higuy - 1 - lo >= hi - loguy)
			{
				if (lo + 1 < higuy)
				{
					lostk[stkptr] = lo;
					histk[stkptr] = higuy - 1;
					++stkptr;
				}

				if (loguy < hi)
				{
					lo = loguy;
					goto recurse;
				}
			}
			else
			{
				if (loguy < hi)
				{
					lostk[stkptr] = loguy;
					histk[stkptr] = hi;
					++stkptr;
				}

				if (lo + 1 < higuy)
				{
					hi = higuy - 1;
					goto recurse;
				}
			}
		}

		--stkptr;
		if (stkptr >= 0)
		{
			lo = lostk[stkptr];
			hi = histk[stkptr];
			goto recurse;
		}
	}
}

template<typename t_type>
inline void templated_sort<t_type>::shortsort(t_type *lo, t_type *hi, bool (*compare)(t_type, t_type, void const *), void const *compare_data)
{
	t_type swap_space;
	t_type *p, *max;

	while (hi > lo)
	{
		max = lo;
		for (p = lo + 1; p <= hi; p++)
		{
			if (compare(*p, *max, compare_data))
			{
				max = p;
			}
		}

		swap_space = *max;
		*max = *hi;
		*hi = swap_space;
		hi--;
	}
}

// The name is inferred. Equal keys advance the insertion point.
long upper_bound_elements(void const *key_val, void const *base, long count, long element_size, bsearch_elements_compare_function compare, void const *compare_data)
{
	char const *base_ptr = (char const *)base;

	for (long limit = count; limit != 0; limit >>= 1)
	{
		char const *ptr = base_ptr + (limit >> 1) * element_size;
		if (compare(key_val, ptr, compare_data) >= 0)
		{
			base_ptr = ptr + element_size;
			limit--;
		}
	}
	return (base_ptr - (char const *)base) / element_size;
}
