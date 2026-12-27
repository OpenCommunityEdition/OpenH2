#ifndef __TRACK_MEMORY_H__
#define __TRACK_MEMORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"

/* ---------- macros */

#define match_new(file, line, type) new (file, line, 0) type
#define match_new_array(file, line, type, count) new (file, line, 0) type[count]
#define match_delete_array(file, line, array) track_delete_array_internal(file, line, array)

/* ---------- inline code */

inline void *operator new(unsigned int size, char const *file, long line, long alignment_bits)
{
	return debug_malloc(size, alignment_bits, file, line, NULL, NULL, NULL);
}

inline void operator delete(void *pointer, char const *file, long line, long alignment_bits)
{
	debug_free(pointer, file, line);
}

inline void *operator new[](unsigned int size, char const *file, long line, long alignment_bits)
{
	return debug_malloc(size, alignment_bits, file, line, NULL, NULL, NULL);
}

inline void operator delete[](void *pointer, char const *file, long line, long alignment_bits)
{
	debug_free(pointer, file, line);
}

/* ---------- templates */

/* Destroys the elements of an array and frees it. The compiler puts the number of elements before those of a type with a destructor. */
template<typename T> void track_delete_array_internal(char const *file, long line, T *array)
{
	long *block = (long *)array - 1;

	if (debug_pointer_valid(block))
	{
		unsigned int size = debug_get_used_memory_size(block, file, line);
		long array_count = *block;

		match_assert("..\\..\\source\\cseries\\cseries.h", 1123, size == sizeof(long) + array_count * sizeof(T));

		for (long index = 0; index < array_count; index++)
		{
			array[index].~T();
		}

		debug_free(block, file, line);
	}
	else
	{
		debug_free(array, file, line);
	}
}

#endif // __TRACK_MEMORY_H__
