#ifndef __STL_TRACKED_ALLOCATOR_H__
#define __STL_TRACKED_ALLOCATOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"

#include <memory>

/* ---------- constants */

#define STL_TRACKED_ALLOCATOR_H "..\\..\\source\\toolbox\\stl_tracked_allocator.h"

/* ---------- classes */

/* An allocator for the containers of the standard library, that counts the bytes in use. */
template<typename t_type>
class stl_tracked_allocator : public std::allocator<t_type>
{
public:
	typedef t_type value_type;
	typedef t_type *pointer;
	typedef t_type &reference;
	typedef t_type const *const_pointer;
	typedef t_type const &const_reference;
	typedef unsigned int size_type;
	typedef int difference_type;

	template<typename t_other>
	struct rebind
	{
		typedef stl_tracked_allocator<t_other> other;
	};

	stl_tracked_allocator(unsigned long *allocated_size) :
		m_allocated_size(allocated_size)
	{
		match_assert(STL_TRACKED_ALLOCATOR_H, 42, m_allocated_size);
	}

	stl_tracked_allocator(stl_tracked_allocator const &other) :
		m_allocated_size(other.m_allocated_size)
	{
	}

	template<typename t_other>
	stl_tracked_allocator(stl_tracked_allocator<t_other> const &other) :
		m_allocated_size(other.m_allocated_size)
	{
	}

	pointer address(reference value) const
	{
		return &value;
	}

	const_pointer address(const_reference value) const
	{
		return &value;
	}

	void deallocate(pointer elements, size_type count)
	{
		*m_allocated_size -= count * sizeof(t_type);
		match_free(STL_TRACKED_ALLOCATOR_H, 65, elements);
	}

	pointer allocate(size_type count)
	{
		*m_allocated_size += count * sizeof(t_type);
		return (pointer)match_malloc(STL_TRACKED_ALLOCATOR_H, 71, count * sizeof(t_type));
	}

	pointer allocate(size_type count, void const *hint)
	{
		return allocate(count);
	}

	void construct(pointer element, const_reference value)
	{
		std::_Construct(element, value);
	}

	void destroy(pointer element)
	{
		std::_Destroy(element);
	}

	size_type max_size() const
	{
		size_type count = (size_type)(-1) / sizeof(t_type);

		return count > 0 ? count : 1;
	}

	unsigned long *m_allocated_size;
};

template<typename t_type, typename t_other>
inline bool operator==(stl_tracked_allocator<t_type> const &a, stl_tracked_allocator<t_other> const &b)
{
	return a.m_allocated_size == b.m_allocated_size;
}

template<typename t_type, typename t_other>
inline bool operator!=(stl_tracked_allocator<t_type> const &a, stl_tracked_allocator<t_other> const &b)
{
	return !(a == b);
}

#endif // __STL_TRACKED_ALLOCATOR_H__
