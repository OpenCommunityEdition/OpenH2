#ifndef __LIGHTMAP_MEMORY_H__
#define __LIGHTMAP_MEMORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/track_memory.h"

#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <vector>

/* ---------- constants */

#ifndef LIGHTMAP_MEMORY_FILE
#define LIGHTMAP_MEMORY_FILE "..\\..\\source\\tool\\lightmaps\\lightmap_memory.h"
#endif

enum
{
	k_lightmap_block_array_bits = 5
};

/* ---------- classes */

/* Lets the containers of the standard library use the tracked memory. */
template<class T> class c_lightmap_allocator
{
public:
	typedef unsigned int size_type;
	typedef int difference_type;
	typedef T *pointer;
	typedef T const *const_pointer;
	typedef T &reference;
	typedef T const &const_reference;
	typedef T value_type;

	template<class T_other> struct rebind
	{
		typedef c_lightmap_allocator<T_other> other;
	};

	c_lightmap_allocator()
	{
	}

	template<class T_other> c_lightmap_allocator(c_lightmap_allocator<T_other> const &)
	{
	}

	pointer address(reference element) const
	{
		return &element;
	}

	const_pointer address(const_reference element) const
	{
		return &element;
	}

	pointer allocate(size_type count, void const *hint = NULL)
	{
		pointer result = (pointer)debug_malloc(count * sizeof(T), 0, LIGHTMAP_MEMORY_FILE, 37, "STL", NULL, NULL);

		if (!result)
		{
			printf("ERROR: lightmapper ran out of memory!  you sick bastard!\n");
			exit(-1);
		}

		return result;
	}

	void deallocate(pointer elements, size_type count)
	{
		if (elements)
		{
			debug_free(elements, LIGHTMAP_MEMORY_FILE, 54);
		}
	}

	void construct(pointer element, T const &value)
	{
		new ((void *)element) T(value);
	}

	void destroy(pointer element)
	{
		element->~T();
	}

	size_type max_size() const
	{
		return (size_type)-1;
	}
};

template<class T1, class T2> inline bool operator==(c_lightmap_allocator<T1> const &, c_lightmap_allocator<T2> const &)
{
	return true;
}

template<class T1, class T2> inline bool operator!=(c_lightmap_allocator<T1> const &, c_lightmap_allocator<T2> const &)
{
	return false;
}

/* A vector whose memory is tracked. */
template<class T> class c_lightmap_vector : public std::vector<T, c_lightmap_allocator<T> >
{
public:
	c_lightmap_vector()
	{
	}

	explicit c_lightmap_vector(unsigned int count) : std::vector<T, c_lightmap_allocator<T> >(count)
	{
	}

	c_lightmap_vector(unsigned int count, T const &value) : std::vector<T, c_lightmap_allocator<T> >(count, value)
	{
	}

	/* clear() keeps the memory */
	void free_memory()
	{
		_Tidy();
	}
};

/* A few elements that need no memory of their own. push_back returns the index of the new element. */
template<class T, long max_count> class c_lightmap_static_array
{
public:
	c_lightmap_static_array()
	{
		m_element_count = 0;
	}

	long size() const
	{
		return m_element_count;
	}

	T const &operator[](long offset) const
	{
		match_assert(LIGHTMAP_MEMORY_FILE, 100, offset>=0 && offset<m_element_count);

		return m_elements[offset];
	}

	long push_back(T const &element)
	{
		match_assert(LIGHTMAP_MEMORY_FILE, 113, m_element_count<max_count);
		m_elements[m_element_count] = element;

		return m_element_count++;
	}

private:
	long m_element_count;
	T m_elements[max_count];
};

/* Grows block by block, so that its elements never move and never need one large piece of memory. */
template<class T, long block_bits = k_lightmap_block_array_bits> class c_lightmap_block_array
{
public:
	enum
	{
		k_elements_per_block = 1 << block_bits
	};

	c_lightmap_block_array()
	{
		m_element_count = 0;
		m_block_count = 0;
	}

	~c_lightmap_block_array()
	{
		clear();
	}

	long size() const
	{
		return m_element_count;
	}

	bool empty() const
	{
		return m_element_count == 0;
	}

	void resize(long new_size, T element)
	{
		clear();
		for (long offset = 0; offset < new_size; offset++)
		{
			push_back(element);
		}
		match_assert(LIGHTMAP_MEMORY_FILE, 191, m_element_count==new_size);
	}

	void clear()
	{
		long block_count = m_blocks.size();

		for (long block_index = 0; block_index < block_count; block_index++)
		{
			match_delete_array(LIGHTMAP_MEMORY_FILE, 204, m_blocks[block_index]);
		}
		m_blocks.resize(0);
		m_block_count = 0;
		m_element_count = 0;
	}

	T const &operator[](long offset) const
	{
		long block_index = offset >> block_bits;
		long element_index = offset & (k_elements_per_block - 1);

		match_assert(LIGHTMAP_MEMORY_FILE, 239, offset<m_element_count);

		return m_blocks[block_index][element_index];
	}

	T &operator[](long offset)
	{
		long block_index = offset >> block_bits;
		long element_index = offset & (k_elements_per_block - 1);

		match_assert(LIGHTMAP_MEMORY_FILE, 251, offset<m_element_count);

		T *block = m_blocks[block_index];

		return block[element_index];
	}

	T const *get_element(long offset) const
	{
		return &(*this)[offset];
	}

	T *get_element(long offset)
	{
		return &(*this)[offset];
	}

	long push_back(T const &element)
	{
		long block_index = m_element_count >> block_bits;
		long element_index = m_element_count & (k_elements_per_block - 1);

		if (block_index >= m_block_count)
		{
			T *block = match_new_array(LIGHTMAP_MEMORY_FILE, 280, T, k_elements_per_block);

			if (!block)
			{
				printf("ERROR: lightmapper ran out of memory!  you sick bastard!\n");
				exit(-1);
			}
			m_blocks.push_back(block);
			m_block_count++;
			match_assert(LIGHTMAP_MEMORY_FILE, 291, m_block_count==m_blocks.size());
		}
		m_blocks[block_index][element_index] = element;

		return m_element_count++;
	}

private:
	std::vector<T *, c_lightmap_allocator<T *> > m_blocks;
	long m_element_count;
	long m_block_count;
};

#endif // __LIGHTMAP_MEMORY_H__
