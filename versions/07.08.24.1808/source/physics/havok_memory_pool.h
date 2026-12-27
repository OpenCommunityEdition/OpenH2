#ifndef __HAVOK_MEMORY_POOL_H__
#define __HAVOK_MEMORY_POOL_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#include <hkbase/memoryclasses/hkMemoryClassDefinitions.h>

/* ---------- constants */

#define HAVOK_MEMORY_POOL_H "e:\\h2v\\main\\source\\physics\\havok_memory_pool.h"

enum e_havok_memory_condition_type
{
	_havok_memory_condition_type_green = 0,
	_havok_memory_condition_type_yellow,
	_havok_memory_condition_type_orange,
	_havok_memory_condition_type_red,

	k_havok_memory_condition_type_count
};

/* ---------- forward declarations */

struct hkMemoryStatistics;
class hkOstream;

/* ---------- types */

/* Bungie's hkMemory, which differs from the one in the SDK. */
class hkMemory
{
public:
	hkMemory();

	virtual void *allocate(int nbytes, HK_MEMORY_CLASS cl) = 0;
	virtual void deallocate(void *ptr) = 0;
	virtual void *alignedAllocate(int alignment, int nbytes, HK_MEMORY_CLASS cl) = 0;
	virtual void alignedDeallocate(void *ptr) = 0;
	virtual void *allocateChunk(int nbytes, HK_MEMORY_CLASS cl) = 0;
	virtual void deallocateChunk(void *ptr, int nbytes, HK_MEMORY_CLASS cl) = 0;

	inline void *allocateStack(int nbytes);
	inline void deallocateStack(void *ptr, int nbytes);
	void setStackArea(void *buf, int nbytes);

	virtual void printStatistics(hkOstream *c) = 0;
	virtual void getStatSynopsis(hkMemoryStatistics *in) = 0;

	static inline hkMemory &getInstance();

	inline void addReference();
	inline void removeReference();

#ifndef _XBOX
	friend void havok_memory_dispose();
#endif

protected:
	virtual ~hkMemory()
	{
	}
	virtual void *onStackOverflow(int nbytes);
	virtual void onStackUnderflow(void *p, int nbytes);

	struct Stack
	{
		Stack() :
			m_current(NULL),
			m_freebytes(0),
			m_prev(NULL),
			m_base((char *)(-1))
		{
		}

		__declspec(align(16)) char *m_current;
		int m_freebytes;
		Stack *m_prev;
		char *m_base;
	};

	static hkMemory *s_instance;

	int m_referenceCount;
	Stack m_stack;
};

class c_havok_memory_pool :
	public hkMemory
{
public:
	struct s_allocation
	{
		unsigned long address;
		unsigned long count;
	};

	c_havok_memory_pool(char *buffer, long buffer_count);
	virtual ~c_havok_memory_pool();

	virtual void *allocate(int nbytes, HK_MEMORY_CLASS cl);
	virtual void deallocate(void *ptr);
	virtual void *alignedAllocate(int alignment, int nbytes, HK_MEMORY_CLASS cl);
	virtual void alignedDeallocate(void *ptr);
	virtual void *allocateChunk(int nbytes, HK_MEMORY_CLASS cl);
	virtual void deallocateChunk(void *ptr, int nbytes, HK_MEMORY_CLASS cl);
	virtual void printStatistics(hkOstream *c);
	virtual void getStatSynopsis(hkMemoryStatistics *in);

	unsigned long get_total_bytes_allocated();
	bool can_create_additional_allocation_record();
	s_allocation *get_allocation(long allocation_index);
	s_allocation *add_allocation();

private:
	void debug_verify_allocations();
	void *alignedAllocateInSpace(s_allocation *allocation, long alignment, long nbytes, long start_address, long end_address);
	long calculate_next_buffer_count();
	long calculate_buffer_count();

protected:
	char *m_buffer;
	long m_buffer_count;
	long m_current_allocation_count;
};

/* ---------- inlines */

inline hkMemory::hkMemory() :
	m_referenceCount(1)
{
}

hkMemory &hkMemory::getInstance()
{
	return *s_instance;
}

void hkMemory::addReference()
{
	++m_referenceCount;
}

void hkMemory::removeReference()
{
	--m_referenceCount;
	if (m_referenceCount == 0)
	{
		delete this;
	}
}

/* The stack is kept aligned to 16 bytes. */
void *hkMemory::allocateStack(int nbytes)
{
	int aligned_size = (nbytes + 15) & ~15;

	if (aligned_size > m_stack.m_freebytes)
	{
		return onStackOverflow(aligned_size);
	}
	else
	{
		void *ptr = m_stack.m_current;

		m_stack.m_current += aligned_size;
		m_stack.m_freebytes -= aligned_size;

		return ptr;
	}
}

void hkMemory::deallocateStack(void *ptr, int nbytes)
{
	int aligned_size = (nbytes + 15) & ~15;

	if (aligned_size != 0 && (ptr == m_stack.m_base || m_stack.m_base == NULL))
	{
		onStackUnderflow(ptr, aligned_size);
	}
	else
	{
		m_stack.m_current -= aligned_size;
		m_stack.m_freebytes += aligned_size;
	}
}

inline c_havok_memory_pool::c_havok_memory_pool(char *buffer, long buffer_count) :
	m_buffer(buffer),
	m_buffer_count(buffer_count & 0xFFFFFFC),
	m_current_allocation_count(0)
{
	match_vassert(HAVOK_MEMORY_POOL_H, 31, static_cast<long>(reinterpret_cast<long>(m_buffer)&0xFFFFFFF0)==reinterpret_cast<long>(m_buffer), "the buffer we have been passed must be 16 byte aligned.");
}

inline c_havok_memory_pool::~c_havok_memory_pool()
{
	match_assert(HAVOK_MEMORY_POOL_H, 37, m_current_allocation_count==0);
}

inline void *c_havok_memory_pool::allocate(int nbytes, HK_MEMORY_CLASS cl)
{
	return alignedAllocate(1, nbytes, cl);
}

inline void c_havok_memory_pool::deallocate(void *ptr)
{
	alignedDeallocate(ptr);
}

inline void *c_havok_memory_pool::alignedAllocate(int alignment, int nbytes, HK_MEMORY_CLASS cl)
{
	void *result = NULL;
	long start_address = 0;

	if (can_create_additional_allocation_record())
	{
		for (long allocation_index = 0; allocation_index < m_current_allocation_count; allocation_index++)
		{
			long const end_address = get_allocation(allocation_index)->address;
			s_allocation allocation;

			match_assert(HAVOK_MEMORY_POOL_H, 83, end_address>=start_address);

			if (end_address >= start_address + nbytes)
			{
				result = alignedAllocateInSpace(&allocation, alignment, nbytes, start_address, end_address);
				if (result)
				{
					m_current_allocation_count++;

					for (long expand_allocation_index = m_current_allocation_count - 1; expand_allocation_index > allocation_index; expand_allocation_index--)
					{
						*get_allocation(expand_allocation_index) = *get_allocation(expand_allocation_index - 1);
					}

					match_assert(HAVOK_MEMORY_POOL_H, 95, allocation.count==static_cast<dword>(nbytes));
					*get_allocation(allocation_index) = allocation;
					break;
				}
			}

			start_address = end_address + get_allocation(allocation_index)->count;
		}

		if (!result)
		{
			s_allocation allocation;

			result = alignedAllocateInSpace(&allocation, alignment, nbytes, start_address, calculate_next_buffer_count());
			if (result)
			{
				match_assert(HAVOK_MEMORY_POOL_H, 113, allocation.count==static_cast<dword>(nbytes));
				*add_allocation() = allocation;
			}
		}
	}

	debug_verify_allocations();

	return result;
}

inline void c_havok_memory_pool::alignedDeallocate(void *ptr)
{
	bool found = false;

	match_assert(HAVOK_MEMORY_POOL_H, 132, m_buffer!=NULL);
	match_assert(HAVOK_MEMORY_POOL_H, 133, IN_RANGE(reinterpret_cast<long>(ptr), reinterpret_cast<long>(m_buffer), reinterpret_cast<long>(m_buffer)+calculate_next_buffer_count()-1));

	for (long allocation_index = 0; allocation_index < m_current_allocation_count; allocation_index++)
	{
		if (m_buffer + get_allocation(allocation_index)->address == ptr)
		{
			for (long compact_allocation_index = allocation_index; compact_allocation_index < m_current_allocation_count - 1; compact_allocation_index++)
			{
				*get_allocation(compact_allocation_index) = *get_allocation(compact_allocation_index + 1);
			}

			m_current_allocation_count--;
			match_assert(HAVOK_MEMORY_POOL_H, 146, !found);
			found = true;
			break;
		}
	}

	match_assert(HAVOK_MEMORY_POOL_H, 154, found);

	debug_verify_allocations();
}

inline void *c_havok_memory_pool::allocateChunk(int nbytes, HK_MEMORY_CLASS cl)
{
	return alignedAllocate(16, nbytes, cl);
}

inline void c_havok_memory_pool::deallocateChunk(void *ptr, int nbytes, HK_MEMORY_CLASS cl)
{
	alignedDeallocate(ptr);
}

inline void c_havok_memory_pool::printStatistics(hkOstream *c)
{
}

inline void c_havok_memory_pool::getStatSynopsis(hkMemoryStatistics *in)
{
	match_vassert(HAVOK_MEMORY_POOL_H, 187, false, "hkMemoryStatistics data is not set");
}

inline bool c_havok_memory_pool::can_create_additional_allocation_record()
{
	long start_address = 0;

	if (m_current_allocation_count > 0)
	{
		s_allocation const *last_allocation = get_allocation(m_current_allocation_count - 1);

		start_address = last_allocation->address + last_allocation->count;
	}

	return start_address < calculate_next_buffer_count();
}

inline c_havok_memory_pool::s_allocation *c_havok_memory_pool::get_allocation(long allocation_index)
{
	match_assert(HAVOK_MEMORY_POOL_H, 209, IN_RANGE(allocation_index, 0, m_current_allocation_count-1));

	return &reinterpret_cast<s_allocation *>(m_buffer + m_buffer_count)[-allocation_index - 1];
}

inline c_havok_memory_pool::s_allocation *c_havok_memory_pool::add_allocation()
{
	m_current_allocation_count++;

	return get_allocation(m_current_allocation_count - 1);
}

inline void c_havok_memory_pool::debug_verify_allocations()
{
#ifdef DEBUG
	long last_end = 0;

	for (long allocation_index = 0; allocation_index < m_current_allocation_count; allocation_index++)
	{
		long start = get_allocation(allocation_index)->address;
		long count = get_allocation(allocation_index)->count;

		match_assert(HAVOK_MEMORY_POOL_H, 236, count>=0);
		match_assert(HAVOK_MEMORY_POOL_H, 237, IN_RANGE(start, 0, calculate_buffer_count()));
		match_assert(HAVOK_MEMORY_POOL_H, 238, IN_RANGE(start+count, 0, calculate_buffer_count()));
		match_assert(HAVOK_MEMORY_POOL_H, 239, start>=last_end);

		last_end = start + count;
	}

	match_assert(HAVOK_MEMORY_POOL_H, 244, m_buffer_count-last_end-m_current_allocation_count*sizeof(s_allocation)>=0);
#endif
}

inline void *c_havok_memory_pool::alignedAllocateInSpace(s_allocation *allocation, long alignment, long nbytes, long start_address, long end_address)
{
	match_assert(HAVOK_MEMORY_POOL_H, 257, allocation!=NULL);

	void *result = NULL;

	if (end_address >= start_address)
	{
		switch (alignment)
		{
		case 1:
			if (end_address >= start_address + nbytes)
			{
				allocation->address = start_address;
				allocation->count = nbytes;
				result = &m_buffer[start_address];
			}
			break;
		case 2:
		case 4:
		case 8:
		case 16:
			{
				long const aligned_start_address = (start_address + 15) & ~15;

				if (end_address >= aligned_start_address + nbytes)
				{
					allocation->address = aligned_start_address;
					allocation->count = nbytes;
					result = &m_buffer[aligned_start_address];
				}
			}
			break;
		default:
			match_unreachable(HAVOK_MEMORY_POOL_H, 293);
			break;
		}
	}

	return result;
}

inline long c_havok_memory_pool::calculate_next_buffer_count()
{
	long count = m_buffer_count - (m_current_allocation_count + 1) * sizeof(s_allocation);

	match_assert(HAVOK_MEMORY_POOL_H, 306, count>0);

	return count;
}

inline long c_havok_memory_pool::calculate_buffer_count()
{
	long count = m_buffer_count - m_current_allocation_count * sizeof(s_allocation);

	match_assert(HAVOK_MEMORY_POOL_H, 316, count>0);

	return count;
}

/* ---------- inline functions */

inline unsigned long c_havok_memory_pool::get_total_bytes_allocated()
{
	unsigned long bytes = 0;

	for (long allocation_index = 0; allocation_index < m_current_allocation_count; allocation_index++)
	{
		bytes += get_allocation(allocation_index)->count;
	}

	return bytes;
}

#endif // __HAVOK_MEMORY_POOL_H__
