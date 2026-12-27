#ifndef __ARRAY_H__
#define __ARRAY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/sort.h"

#include <new>

/* ---------- constants */

#define ARRAY_H "e:\\h2v\\main\\source\\memory\\array.h"

#define MAXIMUM_ARRAY_SIZE 0x8000000

/* ---------- types */

struct dynamic_array
{
	long element_size;
	long count;
	void *elements;
};

struct map_sort_data
{
	void const *element_base;
	long element_count;
	long element_size;
	sort_elements_compare_function compare;
	void const *compare_data;
};

/* ---------- prototypes */

void dynamic_array_new(dynamic_array *array, long element_size);
void dynamic_array_delete(dynamic_array *array);
bool dynamic_array_resize(dynamic_array *array, long count);
bool dynamic_array_resize_fill(dynamic_array *array, long count, long fill_value);
long dynamic_array_add_element(dynamic_array *array);
bool dynamic_array_insert_element(dynamic_array *array, long index);
void dynamic_array_delete_element(dynamic_array *array, long index);
void dynamic_array_swap_elements(dynamic_array *array0, dynamic_array *array1);
void *dynamic_array_get_element(dynamic_array const *array, long index, long element_size);
#ifdef TAG_BUILD
long dynamic_array_get_size_in_bytes(dynamic_array const *array);
#endif
bool map_sort_compare_function(long inA, long inB, void const *compare_data);

/* ---------- templates */

/* A dynamic_array whose elements have a type. */
template<typename t_type>
struct array_template
{
	array_template()
	{
		dynamic_array_new((dynamic_array *)this, sizeof(t_type));
	}

	~array_template()
	{
		resize(0);
		dynamic_array_delete((dynamic_array *)this);
	}

	array_template<t_type> &operator=(array_template<t_type> const &source)
	{
		resize_fill(source.count, 0);
		csmemcpy(elements, source.elements, source.count * source.element_size);

		return *this;
	}

	void throw_out_of_memory()
	{
		throw "out of memory";
	}

	unsigned int size() const
	{
		return count;
	}

#ifdef ARRAY_TEMPLATE_HAS_EMPTY
	/* only for string_editor_base.cpp: one more declaration here changes the registers of functions in many other files */
	bool empty() const
	{
		return size() == 0;
	}
#endif

	t_type *begin()
	{
		return size() != 0 ? get_element(0) : NULL;
	}

	t_type *end()
	{
		return begin() + size();
	}

	t_type const *begin() const
	{
		return size() != 0 ? get_element(0) : NULL;
	}

	t_type const *end() const
	{
		return begin() + size();
	}

	bool is_valid_index(long index) const
	{
		return VALID_INDEX(index, count);
	}

	t_type *get_element(long index)
	{
		return (t_type *)dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type));
	}

	t_type const *get_element(long index) const
	{
		return (t_type const *)dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type));
	}

	t_type *try_and_get_element(long index)
	{
		if (is_valid_index(index))
		{
			return (t_type *)dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type));
		}
		else
		{
			return NULL;
		}
	}

	t_type &element(long index)
	{
		return *(t_type *)dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type));
	}

	t_type const &element(long index) const
	{
		return *(t_type const *)dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type));
	}

	long get_size_in_bytes() const
	{
		return count * element_size;
	}

	t_type *get_elements()
	{
		return elements;
	}

	t_type const *get_elements() const
	{
		return elements;
	}

	t_type &operator[](long index)
	{
		return elements[index];
	}

	t_type const &operator[](long index) const
	{
		return elements[index];
	}

	long new_element_index()
	{
		long index = dynamic_array_add_element((dynamic_array *)this);

		if (index == NONE)
		{
			throw_out_of_memory();
		}

		new ((t_type *)dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type))) t_type;

		return index;
	}

	long add_element(t_type const *source)
	{
		long index = new_element_index();

		if (index != NONE)
		{
			t_type *element = (t_type *)dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type));

			*element = *source;
		}

		return index;
	}

	t_type *get_new_element()
	{
		return get_element(new_element_index());
	}

	t_type &new_element()
	{
		return element(new_element_index());
	}

	void insert_element_index(long index)
	{
		if (!dynamic_array_insert_element((dynamic_array *)this, index))
		{
			throw_out_of_memory();
		}

		new (dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type))) t_type;
	}

	t_type &insert_element(long index)
	{
		insert_element_index(index);

		return element(index);
	}

	void delete_element(long index)
	{
		((t_type *)dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type)))->~t_type();
		dynamic_array_delete_element((dynamic_array *)this, index);
	}

	void bit_vector_clear()
	{
		if (count > 0)
		{
			csmemset(elements, 0, BIT_VECTOR_SIZE_IN_LONGS(count * LONG_BITS) * sizeof(unsigned long));
		}
	}

	void bit_vector_set()
	{
		if (count > 0)
		{
			csmemset(elements, NONE, BIT_VECTOR_SIZE_IN_LONGS(count * LONG_BITS) * sizeof(unsigned long));
		}
	}

	void bit_vector_resize(long bit_count)
	{
		match_assert(ARRAY_H, 225, bit_count>=0);

		resize(BIT_VECTOR_SIZE_IN_LONGS(bit_count));

		if (bit_count > 0)
		{
			csmemset(elements, 0, BIT_VECTOR_SIZE_IN_LONGS(count * LONG_BITS) * sizeof(unsigned long));
		}
	}

	bool bit_vector_test_flag(long bit) const
	{
		match_assert(ARRAY_H, 256, bit>=0 && bit<count*LONG_BITS);

		return BIT_VECTOR_TEST_FLAG(match_assert_return(ARRAY_H, 258, elements), bit);
	}

	void bit_vector_set_flag(long bit, bool value)
	{
		match_assert(ARRAY_H, 265, bit>=0 && bit<count*LONG_BITS);

		BIT_VECTOR_SET_FLAG(match_assert_return(ARRAY_H, 267, elements), bit, value);
	}

	void clear()
	{
		resize(0);
	}

	void resize(long new_count)
	{
		resize_fill(new_count, 0);
	}

	void fill(long value)
	{
		if (count > 0)
		{
			csmemset(elements, value, count * element_size);
		}
	}

	void resize_fill(long new_count, long fill)
	{
		long old_count = count;
		long index;

		match_assert(ARRAY_H, 290, (new_count >= 0) && (new_count < MAXIMUM_ARRAY_SIZE));

		for (index = new_count; index < old_count; index++)
		{
			((t_type *)dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type)))->~t_type();
		}

		if (!dynamic_array_resize_fill((dynamic_array *)this, new_count, fill))
		{
			throw_out_of_memory();
		}

		for (index = old_count; index < new_count; index++)
		{
			new (dynamic_array_get_element((dynamic_array const *)this, index, sizeof(t_type))) t_type;
		}
	}

	long grow_fill(long add_count, long fill)
	{
		long old_count = count;

		match_assert(ARRAY_H, 308, add_count>=0);

		resize_fill(count + add_count, fill);

		return old_count;
	}

#ifdef TAG_BUILD
	long grow(long add_count)
	{
		return grow_fill(add_count, 0);
	}
#endif

	static void swap(array_template<t_type> *array0, array_template<t_type> *array1)
	{
		dynamic_array_swap_elements((dynamic_array *)array0, (dynamic_array *)array1);
	}

	void swap(array_template<t_type> *other)
	{
		swap(this, other);
	}

	/* takes the elements of an array, which is empty afterwards */
	void move_from(array_template<t_type> *source)
	{
		source->clear();
		swap(source, this);
	}

	void copy_from(void const *source, long source_count)
	{
		resize(source_count);

		if (source_count > 0)
		{
			match_assert(ARRAY_H, 354, source);

			csmemcpy(elements, source, count * element_size);
		}
	}

	void copy_from(array_template<t_type> const *source)
	{
		match_assert(ARRAY_H, 362, source);

		resize(source->count);

		if (source->count > 0)
		{
			match_assert(ARRAY_H, 366, source->count>=count);
			match_assert(ARRAY_H, 367, source->element_size==element_size);

			csmemcpy(elements, source->elements, count * element_size);
		}
	}

	void append(void const *source, long source_count)
	{
		if (source_count > 0)
		{
			long old_count = count;

			match_assert(ARRAY_H, 380, source);

			grow(source_count);
			csmemcpy(get_element(old_count), source, source_count * element_size);
		}
	}

	void append(array_template<t_type> const *source)
	{
		match_assert(ARRAY_H, 389, source);

		if (source->count > 0)
		{
			long old_count = count;

			match_assert(ARRAY_H, 394, source->element_size==element_size);

			grow(source->count);
			csmemcpy(get_element(old_count), source->elements, source->count * element_size);
		}
	}

	void sort(bool (*compare)(t_type const *a, t_type const *b, void const *compare_data), void const *compare_data)
	{
		qsort_elements(elements, count, element_size, (sort_elements_compare_function)compare, compare_data);
	}

	/* sorts the elements; inverse_map_table: old index of each new element, forward_map_table: new index of each old element */
	void map_sort(bool (*compare)(t_type const *a, t_type const *b, void const *compare_data), void const *compare_data, array_template<long> *inverse_map_table, array_template<long> *forward_map_table)
	{
		match_assert(ARRAY_H, 432, inverse_map_table);

		inverse_map_table->resize(count);

		if (forward_map_table)
		{
			forward_map_table->clear();
			forward_map_table->resize_fill(count, NONE);
		}

		if (count > 0)
		{
			long index;
			map_sort_data data;
			byte *temp_buffer;

			for (index = 0; index < count; index++)
			{
				inverse_map_table->element(index) = index;
			}

			data.element_base = get_elements();
			data.element_count = count;
			data.element_size = element_size;
			data.compare_data = compare_data;
			data.compare = (sort_elements_compare_function)compare;

			qsort_4byte(inverse_map_table->get_elements(), count, map_sort_compare_function, &data);

			temp_buffer = new byte[count * element_size];

			match_assert(ARRAY_H, 469, temp_buffer);

			for (index = 0; index < count; index++)
			{
				long map_index = inverse_map_table->element(index);

				match_assert(ARRAY_H, 476, map_index>=0 && map_index<count);

				csmemcpy(temp_buffer + index * element_size, get_element(map_index), element_size);

				if (forward_map_table)
				{
					match_assert(ARRAY_H, 484, forward_map_table->element(map_index)==NONE);

					forward_map_table->element(map_index) = index;
				}
			}

			csmemcpy(get_elements(), temp_buffer, count * element_size);
			delete [] temp_buffer;
		}
	}

	long search(void const *key, long (*const compare)(void const *key, void const *element, void const *compare_data), void const *compare_data)
	{
		match_assert(ARRAY_H, 511, key);

		long index = bsearch_elements(key, elements, count, element_size, compare, compare_data);

		return index;
	}

	long element_size;
	long count;
	t_type *elements;
};

#endif // __ARRAY_H__
