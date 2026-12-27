/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "memory/array.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\array.cpp"

/* ---------- public code */

bool map_sort_compare_function(long inA, long inB, void const *compare_data)
{
	map_sort_data const *data = static_cast<map_sort_data const *>(compare_data);
	void const *elementA;
	void const *elementB;

	match_assert(THIS_FILE, 28, data);
	match_assert(THIS_FILE, 29, data->element_size>0 && data->element_count>=0);
	match_assert(THIS_FILE, 30, !data->element_base || data->element_count>0);
	match_assert(THIS_FILE, 31, inA>=0 && inA<data->element_count);
	match_assert(THIS_FILE, 32, inB>=0 && inB<data->element_count);

	elementA = static_cast<byte const *>(data->element_base) + inA*data->element_size;
	elementB = static_cast<byte const *>(data->element_base) + inB*data->element_size;

	return data->compare(elementA, elementB, data->compare_data);
}

/* the memory holds 2^n - 1 elements, so that it does not have to grow with every new one */
long dynamic_array_actual_count(long count)
{
	long allocated_count = 0;

	while (allocated_count<count)
	{
		allocated_count = (allocated_count<<1) | 1;
	}

	return allocated_count;
}

inline void *dynamic_array_realloc(dynamic_array *array, long count)
{
	void *elements;
	long actual_count = dynamic_array_actual_count(count);
	long old_count = dynamic_array_actual_count(array->count);

	if (actual_count!=old_count)
	{
		elements = match_realloc(THIS_FILE, 72, array->elements, actual_count*array->element_size);
	}
	else
	{
		elements = array->elements;
	}

	return elements;
}

void dynamic_array_new(dynamic_array *array, long element_size)
{
	match_assert(THIS_FILE, 80, array);
	match_assert(THIS_FILE, 81, element_size>0);

	array->element_size = element_size;
	array->count = 0;
	array->elements = NULL;
}

bool dynamic_array_resize(dynamic_array *array, long count)
{
	return dynamic_array_resize_fill(array, count, 0);
}

bool dynamic_array_resize_fill(dynamic_array *array, long count, long fill_value)
{
	static profile_section profile_section_memory_dynamic_array_resize = { "memory_dynamic_array_resize", NONE, true };

	bool result = false;

	match_assert(THIS_FILE, 106, array);
	match_assert(THIS_FILE, 107, array->element_size>0);
	match_assert(THIS_FILE, 108, array->count>=0);
	match_assert(THIS_FILE, 109, (array->count!=0)==(array->elements!=NULL));

	profile_enter(profile_section_memory_dynamic_array_resize);

	if (count>=0 && count<=LONG_MAX)
	{
		if (count!=array->count)
		{
			void *new_elements = dynamic_array_realloc(array, count);

			if ((count!=0)==(new_elements!=NULL))
			{
				if (count>array->count)
				{
					csmemset(static_cast<byte *>(new_elements) + array->count*array->element_size, fill_value, (count-array->count)*array->element_size);
				}

				array->count = count;
				array->elements = new_elements;
				result = true;
			}
		}
		else
		{
			result = true;
		}
	}

	profile_exit(profile_section_memory_dynamic_array_resize);

	return result;
}

void dynamic_array_delete(dynamic_array *array)
{
	void *elements;

	match_assert(THIS_FILE, 146, array);
	match_assert(THIS_FILE, 147, array->count>=0);
	match_assert(THIS_FILE, 148, (array->count!=0)==(array->elements!=NULL));

	elements = array->elements;
	array->element_size = NONE;
	array->count = NONE;

	if (elements)
	{
		array->elements = match_realloc(THIS_FILE, 155, elements, 0);
	}
}

long dynamic_array_add_element(dynamic_array *array)
{
	static profile_section profile_section_memory_dynamic_array_add_element = { "memory_dynamic_array_add_element", NONE, true };

	long new_index = NONE;

	match_assert(THIS_FILE, 166, array);
	match_assert(THIS_FILE, 167, array->element_size>0);
	match_assert(THIS_FILE, 168, array->count>=0);
	match_assert(THIS_FILE, 169, (array->count!=0)==(array->elements!=NULL));

	profile_enter(profile_section_memory_dynamic_array_add_element);

	if (array->count<LONG_MAX)
	{
		long new_count = array->count + 1;
		void *new_elements = dynamic_array_realloc(array, new_count);

		if (new_elements)
		{
			new_index = array->count;
			csmemset(static_cast<byte *>(new_elements) + new_index*array->element_size, 0, array->element_size);
			array->count = new_count;
			array->elements = new_elements;
		}
	}

	profile_exit(profile_section_memory_dynamic_array_add_element);

	return new_index;
}

bool dynamic_array_insert_element(dynamic_array *array, long index)
{
	bool result = false;

	match_assert(THIS_FILE, 199, array);
	match_assert(THIS_FILE, 200, array->element_size>0);
	match_assert(THIS_FILE, 201, array->count>=0);
	match_assert(THIS_FILE, 202, (array->count!=0)==(array->elements!=NULL));
	match_vassert(THIS_FILE, 203, index>=0 && index<=array->count, csprintf(temporary, "index %d outside array range [0,%d]", index, array->count));

	if (dynamic_array_add_element(array)!=NONE)
	{
		if (index+1<array->count)
		{
			csmemmove(dynamic_array_get_element(array, index+1, array->element_size), dynamic_array_get_element(array, index, array->element_size), (array->count-index-1)*array->element_size);
		}

		csmemset(static_cast<byte *>(array->elements) + index*array->element_size, 0, array->element_size);
		result = true;
	}

	return result;
}

void *dynamic_array_get_element(dynamic_array const *array, long index, long element_size)
{
	match_assert(THIS_FILE, 223, array);
	match_assert(THIS_FILE, 224, array->element_size>0);
	match_assert(THIS_FILE, 225, array->element_size==element_size);
	match_assert(THIS_FILE, 226, array->count>=0);
	match_assert(THIS_FILE, 227, (array->count!=0)==(array->elements!=NULL));
	match_assert(THIS_FILE, 228, index>=0 && index<array->count);

	return static_cast<byte *>(array->elements) + index*array->element_size;
}

void dynamic_array_delete_element(dynamic_array *array, long index)
{
	static profile_section profile_section_memory_dynamic_array_delete_element = { "memory_dynamic_array_delete_element", NONE, true };

	match_assert(THIS_FILE, 237, array);
	match_assert(THIS_FILE, 238, array->element_size>0);
	match_assert(THIS_FILE, 239, array->count>=0);
	match_assert(THIS_FILE, 240, (array->count!=0)==(array->elements!=NULL));
	match_assert(THIS_FILE, 241, index>=0 && index<array->count);

	profile_enter(profile_section_memory_dynamic_array_delete_element);

	if (array->count>0)
	{
		long new_count = array->count - 1;

		if (index<new_count)
		{
			byte *element = static_cast<byte *>(array->elements) + index*array->element_size;

			csmemmove(element, element + array->element_size, (new_count-index)*array->element_size);
		}

		array->elements = dynamic_array_realloc(array, new_count);
		array->count = new_count;
		match_assert(THIS_FILE, 259, (array->count!=0)==(array->elements!=NULL));
	}

	profile_exit(profile_section_memory_dynamic_array_delete_element);
}

void dynamic_array_swap_elements(dynamic_array *array0, dynamic_array *array1)
{
	dynamic_array swap;

	match_assert(THIS_FILE, 273, array0);
	match_assert(THIS_FILE, 274, array0->element_size>0);
	match_assert(THIS_FILE, 275, array0->count>=0);
	match_assert(THIS_FILE, 276, (array0->count!=0)==(array0->elements!=NULL));

	match_assert(THIS_FILE, 278, array1);
	match_assert(THIS_FILE, 279, array1->element_size>0);
	match_assert(THIS_FILE, 280, array1->count>=0);
	match_assert(THIS_FILE, 281, (array1->count!=0)==(array1->elements!=NULL));

	match_assert(THIS_FILE, 283, array0->element_size==array1->element_size);

	swap = *array0;
	*array0 = *array1;
	*array1 = swap;
}
